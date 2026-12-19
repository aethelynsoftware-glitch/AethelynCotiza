#include "store.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <limits>

namespace cotiza {
namespace {
constexpr int MaxId = std::numeric_limits<int>::max();
constexpr qint64 MaxBackupSize = 128 * 1024 * 1024;
constexpr auto Format = "aethelyn-cotiza";

QSqlQuery run(const QSqlDatabase &db, const QString &sql, const QVariantList &args = {}) {
    QSqlQuery query(db);
    if (!query.prepare(sql))
        throw Error("No se pudo preparar la operación local. " + query.lastError().text());
    for (const auto &arg : args)
        query.addBindValue(arg);
    if (!query.exec())
        throw Error("No se pudo completar la operación local. " + query.lastError().text());
    return query;
}

bool nextRow(QSqlQuery &query) {
    if (query.next())
        return true;
    if (query.lastError().isValid())
        throw Error("No se pudo terminar la lectura de los datos. " + query.lastError().text());
    return false;
}

QVariant scalar(QSqlQuery query) {
    if (!nextRow(query))
        throw Error("No se encontró el registro solicitado.");
    return query.value(0);
}

class Transaction {
    QSqlDatabase db;
    bool committed = false;

  public:
    explicit Transaction(const QSqlDatabase &database) : db(database) {
        if (!db.transaction())
            throw Error("No se pudo iniciar la operación local.");
    }
    void commit() {
        if (!db.commit())
            throw Error("No se pudieron confirmar los cambios. " + db.lastError().text());
        committed = true;
    }
    ~Transaction() {
        if (!committed)
            db.rollback();
    }
};

void closeConnection(QSqlDatabase &db) {
    const auto name = db.connectionName();
    db.close();
    db = {};
    QSqlDatabase::removeDatabase(name);
}

void check(bool valid) {
    if (!valid)
        throw Error("Datos incompletos o incompatibles con Aethelyn Cotiza.");
}

// Logos use positive IDs so all snapshots share the same PNG bytes. Zero means no logo.
using Logos = QHash<int, QByteArray>;

Logos loadLogos(const QSqlDatabase &db) {
    Logos logos;
    auto rows = run(db, "SELECT id,data FROM logos");
    while (nextRow(rows))
        logos.insert(rows.value(0).toInt(), rows.value(1).toByteArray());
    return logos;
}

int storeLogo(const QSqlDatabase &db, const QByteArray &png) {
    if (png.isEmpty())
        return 0;
    auto found = run(db, "SELECT id FROM logos WHERE data=?", {png});
    if (nextRow(found))
        return found.value(0).toInt();
    return run(db, "INSERT INTO logos(data) VALUES(?)", {png}).lastInsertId().toInt();
}

QJsonObject encode(const Business &b, int logoId) {
    return {{"name", b.name}, {"contact", b.contact}, {"logo", logoId}};
}
QJsonObject encode(const Customer &c) {
    return {{"id", c.id}, {"name", c.name}, {"contact", c.contact}};
}
QJsonObject encode(const Quote &q, int logoId) {
    QJsonArray lines, payments;
    for (const Item &i : q.items)
        lines.append(QJsonObject{{"description", i.description},
                                 {"quantity", i.quantity},
                                 {"price", i.price},
                                 {"discount", i.discount}});
    for (const Payment &p : q.payments)
        payments.append(QJsonObject{{"date", p.date.toString(Qt::ISODate)}, {"amount", p.amount}});
    return {{"id", q.id},
            {"date", q.date.toString(Qt::ISODate)},
            {"business", encode(q.business, logoId)},
            {"customer", encode(q.customer)},
            {"items", lines},
            {"accepted", q.accepted},
            {"payments", payments}};
}

QByteArray pack(const QJsonObject &data) {
    return QJsonDocument(data).toJson(QJsonDocument::Compact);
}

QString text(const QJsonValue &value) {
    check(value.isString());
    return value.toString();
}
qint64 integer(const QJsonValue &value, qint64 max = MaxTotal) {
    const auto n = value.toInteger(-1);
    check(n >= 0 && n <= max);
    return n;
}
int identifier(const QJsonValue &value) {
    const int n = int(integer(value, MaxId));
    check(n > 0);
    return n;
}
QDate date(const QJsonValue &value) {
    const auto d = QDate::fromString(text(value), Qt::ISODate);
    check(d.isValid() && d.toString(Qt::ISODate) == value.toString());
    return d;
}

QByteArray decodePng(const QJsonValue &value) {
    const auto bytes = text(value).toLatin1();
    const auto png = QByteArray::fromBase64(bytes, QByteArray::AbortOnBase64DecodingErrors);
    check(png.toBase64() == bytes);
    return png;
}

Business decodeBusiness(const QJsonValue &v, const Logos &logos) {
    const auto ref = v["logo"];
    QByteArray png;
    if (ref.isString()) {
        // Earlier v1 snapshots embedded a base64 PNG per record.
        png = decodePng(ref);
    } else {
        const int id = int(integer(ref, MaxId));
        check(id == 0 || logos.contains(id));
        png = logos.value(id);
    }
    Business b{text(v["name"]), text(v["contact"]), png};
    validateBusiness(b);
    return b;
}
Customer decodeCustomer(const QJsonValue &v) {
    Customer c{identifier(v["id"]), text(v["name"]), text(v["contact"])};
    validateCustomer(c);
    return c;
}
Quote decodeQuote(const QJsonValue &v, const Logos &logos) {
    check(v["items"].isArray() && v["accepted"].isBool() && v["payments"].isArray());
    Quote q;
    q.id = identifier(v["id"]);
    q.date = date(v["date"]);
    q.business = decodeBusiness(v["business"], logos);
    q.customer = decodeCustomer(v["customer"]);
    q.accepted = v["accepted"].toBool();
    for (const QJsonValue &line : v["items"].toArray())
        q.items.append(Item{text(line["description"]), identifier(line["quantity"]),
                            integer(line["price"]), integer(line["discount"])});
    for (const QJsonValue &p : v["payments"].toArray())
        q.payments.append(Payment{date(p["date"]), integer(p["amount"])});
    q.validate();
    return q;
}

QJsonObject unpack(const QVariant &data) {
    return QJsonDocument::fromJson(data.toByteArray()).object();
}
void writeBusiness(const QSqlDatabase &db, const Business &b) {
    run(db, "INSERT OR REPLACE INTO business(id,data) VALUES(1,?)",
        {pack(encode(b, storeLogo(db, b.logo)))});
}
void insertCustomer(const QSqlDatabase &db, const Customer &c) {
    run(db, "INSERT INTO customers(id,data) VALUES(?,?)", {c.id, pack(encode(c))});
}
// La restauración puede sustituir registros, pero no debe repetir números ya impresos.
int lastNumber(const QSqlDatabase &db) {
    return scalar(run(db, "SELECT number FROM numbering WHERE id=1")).toInt();
}
void advanceNumber(const QSqlDatabase &db, int id) {
    run(db, "UPDATE numbering SET number=MAX(number,?) WHERE id=1", {id});
}
void insertQuote(const QSqlDatabase &db, const Quote &q) {
    run(db, "INSERT INTO quotes(id,customer,data) VALUES(?,?,?)",
        {q.id, q.customer.id, pack(encode(q, storeLogo(db, q.business.logo)))});
}
void updateQuote(const QSqlDatabase &db, const Quote &q) {
    q.validate();
    run(db, "UPDATE quotes SET data=? WHERE id=?",
        {pack(encode(q, storeLogo(db, q.business.logo))), q.id});
}
} // namespace

Store::Store(const QString &databasePath)
    : db(QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString())) {
    try {
        db.setDatabaseName(databasePath);
        if (!db.open())
            throw Error("No se pudo abrir la base de datos. " + db.lastError().text());
        run(db, "PRAGMA foreign_keys=ON");
        run(db, "PRAGMA trusted_schema=OFF");
        Transaction tx(db);
        const int version = scalar(run(db, "PRAGMA user_version")).toInt();
        if (version == 0) {
            check(
                scalar(run(db, "SELECT COUNT(*) FROM sqlite_master WHERE type='table'")).toInt() ==
                0);
            run(db,
                "CREATE TABLE business(id INTEGER PRIMARY KEY CHECK(id=1), data BLOB NOT NULL)");
            run(db, "CREATE TABLE customers(id INTEGER PRIMARY KEY, data BLOB NOT NULL)");
            run(db, "CREATE TABLE quotes(id INTEGER PRIMARY KEY, customer INTEGER NOT NULL "
                    "REFERENCES customers(id), data BLOB NOT NULL)");
            run(db, "PRAGMA user_version=1");
        } else {
            check(version == 1);
        }
        run(db, "CREATE TABLE IF NOT EXISTS numbering(id INTEGER PRIMARY KEY CHECK(id=1),number "
                "INTEGER NOT NULL)");
        run(db,
            "INSERT OR IGNORE INTO numbering(id,number) SELECT 1,COALESCE(MAX(id),0) FROM quotes");
        run(db, "CREATE TABLE IF NOT EXISTS logos(id INTEGER PRIMARY KEY, data BLOB NOT NULL)");
        tx.commit();
    } catch (...) {
        closeConnection(db);
        throw;
    }
}
Store::~Store() {
    closeConnection(db);
}

Business Store::business() const {
    auto query = run(db, "SELECT data FROM business");
    return nextRow(query) ? decodeBusiness(unpack(query.value(0)), loadLogos(db)) : Business{};
}
void Store::setBusiness(const Business &b) {
    validateBusiness(b);
    Transaction tx(db);
    writeBusiness(db, b);
    tx.commit();
}

QList<Customer> Store::customers() const {
    QList<Customer> result;
    auto query = run(db, "SELECT data FROM customers ORDER BY id");
    while (nextRow(query))
        result.append(decodeCustomer(unpack(query.value(0))));
    std::sort(result.begin(), result.end(), [](const Customer &a, const Customer &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    return result;
}
int Store::saveCustomer(const Customer &customer) {
    auto c = customer;
    Transaction tx(db);
    if (c.id == 0) {
        c.id =
            identifier(scalar(run(db, "SELECT COALESCE(MAX(id),0)+1 FROM customers")).toLongLong());
        validateCustomer(c);
        insertCustomer(db, c);
    } else {
        validateCustomer(c);
        auto result = run(db, "UPDATE customers SET data=? WHERE id=?", {pack(encode(c)), c.id});
        if (result.numRowsAffected() != 1)
            throw Error("No se encontró el cliente a editar.");
    }
    tx.commit();
    return c.id;
}

QList<Quote> Store::quotes() const {
    QList<Quote> result;
    const auto logos = loadLogos(db);
    auto query = run(db, "SELECT data FROM quotes ORDER BY id DESC");
    while (nextRow(query))
        result.append(decodeQuote(unpack(query.value(0)), logos));
    return result;
}
Quote Store::quote(int id) const {
    return decodeQuote(unpack(scalar(run(db, "SELECT data FROM quotes WHERE id=?", {id}))),
                       loadLogos(db));
}
int Store::createQuote(int customerId, const QList<Item> &items) {
    Transaction tx(db);
    Quote q;
    if (lastNumber(db) == MaxId)
        throw Error("Se agotó la numeración disponible.");
    q.id = lastNumber(db) + 1;
    advanceNumber(db, q.id);
    q.date = QDate::currentDate();
    q.business = business();
    q.customer = decodeCustomer(
        unpack(scalar(run(db, "SELECT data FROM customers WHERE id=?", {customerId}))));
    q.items = items;
    q.validate();
    insertQuote(db, q);
    tx.commit();
    return q.id;
}
void Store::accept(int id) {
    Transaction tx(db);
    auto q = quote(id);
    q.accepted = true;
    updateQuote(db, q);
    tx.commit();
}
void Store::addPayment(int id, Cents amount) {
    Transaction tx(db);
    auto q = quote(id);
    q.payments.append(Payment{QDate::currentDate(), amount});
    updateQuote(db, q);
    tx.commit();
}

void Store::backup(const QString &fileName) const {
    const QFileInfo destination(fileName);
    const auto path = QFileInfo(db.databaseName()).canonicalFilePath();
    if (destination.isSymLink() ||
        (!path.isEmpty() && (destination.canonicalFilePath() == path ||
                             destination.absoluteFilePath().startsWith(path + "-"))))
        throw Error("Selecciona un archivo de copia distinto de la base de datos.");
    Transaction tx(db);
    QJsonArray people, records, logos;
    QHash<QByteArray, int> refs;
    auto ref = [&](const QByteArray &png) {
        if (png.isEmpty())
            return 0;
        if (!refs.contains(png)) {
            logos.append(QString::fromLatin1(png.toBase64()));
            refs.insert(png, int(logos.size()));
        }
        return refs.value(png);
    };
    for (const auto &c : customers())
        people.append(encode(c));
    for (const auto &q : quotes())
        records.append(encode(q, ref(q.business.logo)));
    const auto b = business();
    const QJsonValue profile =
        b.name.isEmpty() ? QJsonValue::Null : QJsonValue(encode(b, ref(b.logo)));
    const auto bytes = pack({{"format", Format},
                             {"version", 1},
                             {"lastNumber", lastNumber(db)},
                             {"customers", people},
                             {"business", profile},
                             {"logos", logos},
                             {"quotes", records}});
    tx.commit();
    if (bytes.size() > MaxBackupSize)
        throw Error("La copia supera el máximo de 128 MiB.");
    QSaveFile file(fileName);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        throw Error("No se pudo guardar la copia. " + file.errorString());
}

void Store::restore(const QString &fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("No se pudo abrir la copia. " + file.errorString());
    const auto bytes = file.read(MaxBackupSize + 1);
    check(file.error() == QFileDevice::NoError && bytes.size() <= MaxBackupSize);
    const auto data = QJsonDocument::fromJson(bytes).object();
    check(data["format"] == Format && data["version"].toInt() == 1 && data["customers"].isArray() &&
          data["quotes"].isArray());

    Logos logos;
    check(!data.contains("logos") || data["logos"].isArray());
    for (const QJsonValue &value : data["logos"].toArray()) {
        const auto png = decodePng(value);
        check(!png.isEmpty());
        validateBusiness({"Copia", {}, png});
        logos.insert(int(logos.size() + 1), png);
    }

    // Rebuild in one transaction. Primary and foreign keys reject repeated IDs and orphan quotes.
    Transaction tx(db);
    if (data.contains("lastNumber"))
        advanceNumber(db, int(integer(data["lastNumber"], MaxId)));
    run(db, "DELETE FROM quotes");
    run(db, "DELETE FROM customers");
    run(db, "DELETE FROM business");
    run(db, "DELETE FROM logos");
    if (!data["business"].isNull())
        writeBusiness(db, decodeBusiness(data["business"], logos));
    for (const QJsonValue &v : data["customers"].toArray())
        insertCustomer(db, decodeCustomer(v));
    for (const QJsonValue &v : data["quotes"].toArray()) {
        check(!data["business"].isNull());
        insertQuote(db, decodeQuote(v, logos));
    }
    advanceNumber(db, scalar(run(db, "SELECT COALESCE(MAX(id),0) FROM quotes")).toInt());
    tx.commit();
}
} // namespace cotiza
