#include "store.h"
#include <QBuffer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace cotiza;

class StoreTest : public QObject {
    Q_OBJECT

    static int seed(Store &store) {
        store.setBusiness({"Tinta de prueba", "La Paz", {}});
        const int customer = store.saveCustomer({0, "María", "Contacto ficticio"});
        return store.createQuote(customer, {{"Agenda", 2, 15025, 2000}});
    }

  private slots:
    void lifecycle() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("datos.sqlite");
        const auto copy = dir.filePath("copia.cotiza");
        int id;
        {
            Store store(path);
            QVERIFY(store.business().name.isEmpty());
            id = seed(store);
            QCOMPARE(store.quote(id).total(), 28050);
            QVERIFY_THROWS_EXCEPTION(Error, store.createQuote(999, {{"Pieza", 1, 100, 0}}));
            QVERIFY_THROWS_EXCEPTION(Error, store.addPayment(id, 10));
            store.accept(id);
            store.addPayment(id, 10012);
            QVERIFY_THROWS_EXCEPTION(Error, store.addPayment(id, 18039));
            QVERIFY_THROWS_EXCEPTION(Error, store.addPayment(id, 0));
            QCOMPARE(store.quote(id).balance(), 18038);
            store.saveCustomer({store.quote(id).customer.id, "María Sol", ""});
            store.setBusiness({"Tinta nueva", "", {}});
            store.backup(copy);
            QVERIFY_THROWS_EXCEPTION(Error, store.backup(path));
        }
        {
            Store store(path);
            const auto q = store.quote(id);
            QCOMPARE(q.customer.name, "María");
            QCOMPARE(q.business.name, "Tinta de prueba");
            QCOMPARE(q.balance(), 18038);
            QCOMPARE(q.payments.size(), 1);
            store.addPayment(id, 18038);
            QCOMPARE(store.quote(id).balance(), 0);
            const auto other = store.createQuote(q.customer.id, q.items);
            QCOMPARE(store.quotes().first().id, other);
            QCOMPARE(store.quote(other).customer.name, "María Sol");
            QCOMPARE(store.quote(other).business.name, "Tinta nueva");
            QCOMPARE(store.quote(other).paid(), 0);
            QVERIFY(!store.quote(other).accepted);
            store.restore(copy);
            QCOMPARE(store.quotes().size(), 1);
            QCOMPARE(store.quote(id).balance(), 18038);
            QCOMPARE(store.customers().first().name, "María Sol");
        }
    }

    void sharedLogosRoundTrip() {
        QTemporaryDir dir;
        Store store(dir.filePath("datos.sqlite"));
        auto makeLogo = [](Qt::GlobalColor color) {
            QImage image(16, 16, QImage::Format_RGB32);
            image.fill(color);
            QBuffer buffer;
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
            return buffer.data();
        };
        const auto oldLogo = makeLogo(Qt::red);
        const auto currentLogo = makeLogo(Qt::blue);
        QVERIFY(!oldLogo.isEmpty() && !currentLogo.isEmpty());
        store.setBusiness({"Prueba", {}, oldLogo});
        const auto customer = store.saveCustomer({0, "Ana", {}});
        const auto first = store.createQuote(customer, {{"Taza", 2, 1000, 0}});
        const auto second = store.createQuote(customer, {{"Taza", 3, 1000, 0}});
        store.setBusiness({"Nueva marca", {}, currentLogo});
        const auto last = store.createQuote(customer, {{"Taza", 4, 1000, 0}});
        QFile file(dir.filePath("logos.cotiza"));
        store.backup(file.fileName());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        file.close();
        QCOMPARE(bytes.count(oldLogo.toBase64()), 1);
        QCOMPARE(bytes.count(currentLogo.toBase64()), 1);

        Store restored(dir.filePath("nuevo.sqlite"));
        restored.restore(file.fileName());
        QCOMPARE(restored.business().logo, currentLogo);
        QCOMPARE(restored.quote(first).business.logo, oldLogo);
        QCOMPARE(restored.quote(second).business.logo, oldLogo);
        QCOMPARE(restored.quote(last).business.logo, currentLogo);
        const auto history = restored.quotes();
        QCOMPARE(history.size(), 3);
        QVERIFY(history[1].business.logo.constData() == history[2].business.logo.constData());

        auto damaged = QJsonDocument::fromJson(bytes).object();
        damaged["logos"] = QJsonArray{};
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(damaged).toJson());
        file.close();
        QVERIFY_THROWS_EXCEPTION(Error, restored.restore(file.fileName()));
        QCOMPARE(restored.business().logo, currentLogo);
        QCOMPARE(restored.quote(first).business.logo, oldLogo);
    }

    void restorePreservesIssuedNumbers() {
        QTemporaryDir dir;
        Store db(dir.filePath("local.sqlite"));
        auto first = seed(db);
        auto original = db.quote(first);
        auto old = dir.filePath("anterior.cotiza");
        auto recent = dir.filePath("reciente.cotiza");
        db.backup(old);
        auto second = db.createQuote(original.customer.id, original.items);
        db.restore(old);
        QCOMPARE(db.quotes().size(), 1);
        db.backup(recent);
        QCOMPARE(db.createQuote(original.customer.id, original.items), second + 1);
        Store newMachine(dir.filePath("otra.sqlite"));
        newMachine.restore(recent);
        QCOMPARE(newMachine.createQuote(original.customer.id, original.items), second + 1);
    }

    void emptyBackup() {
        QTemporaryDir dir;
        Store store(dir.filePath("datos.sqlite"));
        const auto path = dir.filePath("vacia.cotiza");
        store.backup(path);
        seed(store);
        store.restore(path);
        QVERIFY(store.business().name.isEmpty());
        QVERIFY(store.customers().isEmpty());
        QVERIFY(store.quotes().isEmpty());
    }

    void invalidBackupLeavesOriginalIntact() {
        QTemporaryDir dir;
        Store store(dir.filePath("datos.sqlite"));
        const auto id = seed(store);
        QFile file(dir.filePath("invalida.cotiza"));
        store.backup(file.fileName());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        file.close();
        const auto original = QJsonDocument::fromJson(bytes).object();
        const auto quote = original["quotes"].toArray().first().toObject();
        const auto customer = original["customers"].toArray().first().toObject();
        store.accept(id);
        store.addPayment(id, 100);
        auto tryRestore = [&](const QByteArray &content) {
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(content), content.size());
            file.close();
            QVERIFY_THROWS_EXCEPTION(Error, store.restore(file.fileName()));
            QCOMPARE(store.quote(id).paid(), 100);
            QCOMPARE(store.customers().size(), 1);
        };
        tryRestore(bytes.chopped(3));
        auto tamper = [&](const QString &key, const QJsonValue &value) {
            auto changed = original;
            changed[key] = value;
            tryRestore(QJsonDocument(changed).toJson());
        };
        tamper("version", 2);
        tamper("customers", QJsonArray{});
        tamper("customers", QJsonArray{customer, customer});
        tamper("quotes", QJsonArray{quote, quote});
        auto damagedQuote = quote;
        damagedQuote["accepted"] = "false";
        tamper("quotes", QJsonArray{damagedQuote});
        damagedQuote = quote;
        damagedQuote["id"] = 0;
        tamper("quotes", QJsonArray{damagedQuote});
        auto line = quote["items"].toArray().first().toObject();
        line["price"] = 1.5;
        damagedQuote = quote;
        damagedQuote["items"] = QJsonArray{line};
        tamper("quotes", QJsonArray{damagedQuote});
        damagedQuote = quote;
        damagedQuote["accepted"] = true;
        damagedQuote["payments"] =
            QJsonArray{QJsonObject{{"amount", 999999}, {"date", quote["date"]}}};
        tamper("quotes", QJsonArray{damagedQuote});
    }
};

QTEST_GUILESS_MAIN(StoreTest)
#include "store_test.moc"
