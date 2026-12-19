#include <QtTest>
#include <QtWidgets>

// This file is linked only into the test executable, alongside the real main().
namespace {
const QString dir = qEnvironmentVariable("FLOW_DIR");
QWidget *window = nullptr;

template <typename T> T *find(QString name) {
    auto root = QApplication::activeModalWidget();
    if (!root)
        root = window;
    for (auto w : root->findChildren<T *>(name))
        if (w->isVisible())
            return w;
    qFatal("No se encuentra %s", qPrintable(name));
}
void click(const QString &id) {

    auto w = find<QPushButton>(id);
    QVERIFY(w->isEnabled());
    QTest::mouseClick(w, Qt::LeftButton);
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}
void type(const QString &id, const QString &value) {
    find<QLineEdit>(id)->setText(value);
}
void next(const std::function<void()> &fn) {
    QTimer::singleShot(50, qApp, fn);
}
void chooseFile(const QString &name, bool save = true) {
    next([=] {
        auto d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        QVERIFY(d);
        d->setDirectory(dir);
        auto input = d->findChild<QLineEdit *>("fileNameEdit");
        QVERIFY(input);
        input->setText(dir + "/" + name);
        if (save)
            d->setOption(QFileDialog::DontConfirmOverwrite);

        QTimer::singleShot(15, d, [d] { QMetaObject::invokeMethod(d, "accept"); });
    });
}
void yes() {
    auto d = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
    QVERIFY(d);
    d->button(QMessageBox::Yes)->click();
}
void shot(const QString &file) {
    QTest::qWait(60);
    auto modal = QApplication::activeModalWidget();
    QVERIFY((modal ? modal : window)->grab().save(dir + "/" + file + ".png"));
}
void checkBalance(const QString &amount) {
    QCoreApplication::processEvents();
    for (auto l : window->findChildren<QLabel *>())
        if (l->isVisible() && l->property("role") == "amount" && l->text() == amount)
            return;
    QFAIL(qPrintable("No aparece el saldo " + amount));
}
} // namespace

class FlowTest : public QObject {
    Q_OBJECT
  private slots:
    void create() {
        type("businessName", "Gráfica Coral");
        type("businessContact", "Pruebas · La Paz");
        QImage logo(80, 64, QImage::Format_RGB32);
        logo.fill(Qt::darkCyan);
        QVERIFY(logo.save(dir + "/logo.png"));
        chooseFile("logo.png", false);
        click("chooseLogo");
        click("saveBusiness");
        click("tab1");
        next([] {
            type("customerName", "Julia");
            type("customerContact", "julia@example.invalid");
            click("confirm");
        });
        click("newCustomer");
        type("customerSearch", "Juli");
        QCOMPARE(find<QListWidget>("clients")->count(), 1);
        next([] {
            type("customerName", "Julia Peña");
            click("confirm");
        });
        click("editCustomer");
        type("customerSearch", "nada");
        QCOMPARE(find<QListWidget>("clients")->count(), 0);
        click("tab0");
        next([] {
            find<QComboBox>("quoteCustomer")->setCurrentIndex(1);
            auto table = find<QTableWidget>("items");
            auto fill = [&](int r, int c, QString text) {
                static_cast<QLineEdit *>(table->cellWidget(r, c))->setText(text);
            };
            fill(0, 0, "Tarjetas personalizadas");
            fill(0, 1, "2");
            fill(0, 2, "150abc");
            click("confirm");
            QVERIFY(find<QLabel>("problem")->text().contains("inválido"));
            fill(0, 2, "150,25");
            fill(0, 3, "20");
            click("addItem");
            fill(1, 0, "Prueba de color sin cargo");
            fill(1, 2, "0");
            click("addItem");
            fill(2, 0, "Diseño gráfico");
            fill(2, 2, "80.01");
            QCOMPARE(find<QLabel>("total")->text(), "Bs 360,51");
            click("confirm");
        });
        click("newQuote");
        checkBalance("Bs 360,51");
        chooseFile("presupuesto.pdf");
        click("exportPdf");
        QVERIFY(QFileInfo(dir + "/presupuesto.pdf").size() > 1000);
        next(yes);
        click("acceptQuote");
        next([] {
            type("payment", "360,52");
            click("confirm");
            QVERIFY(find<QLabel>("problem")->text().contains("saldo"));
            type("payment", "150,30");
            click("confirm");
        });
        click("pay");
        checkBalance("Bs 210,21");
        shot("anticipo");
        click("tab3");
        chooseFile("copia.cotiza");
        click("backup");
        QVERIFY(QFileInfo(dir + "/copia.cotiza").size() > 100);
    }
    void reopen() {
        checkBalance("Bs 210,21");
        QCOMPARE(find<QListWidget>("history")->count(), 1);
        next([] {
            QCOMPARE(find<QLabel>("total")->text(), "Bs 360,51");
            shot("editor");
            click("confirm");
        });
        click("reuse");
        checkBalance("Bs 360,51");
        QCOMPARE(find<QListWidget>("history")->count(), 2);
        type("search", "C-00001");
        checkBalance("Bs 210,21");
        type("search", "");
        click("tab3");
        chooseFile("copia.cotiza", false);
        QTimer::singleShot(160, qApp, yes);
        click("restore");
        QVERIFY(find<QLabel>("notice")->text().contains("Restauración"));
        click("tab0");
        QCOMPARE(find<QListWidget>("history")->count(), 1);
        checkBalance("Bs 210,21");
        next([] {
            type("payment", "210,21");
            click("confirm");
        });
        click("pay");
        checkBalance("Bs 0,00");
        find<QComboBox>("statusFilter")->setCurrentIndex(3);
        QCOMPARE(find<QListWidget>("history")->count(), 1);
    }
    void demo() {
        QCOMPARE(find<QListWidget>("history")->count(), 4);
        shot("demo");
        chooseFile("demo.pdf");
        click("exportPdf");
        QVERIFY(QFileInfo(dir + "/demo.pdf").size() > 1000);
        window->resize(998, 620);
        shot("compacta");
        auto list = find<QListWidget>("history");
        auto item = list->itemWidget(list->item(0));
        QVERIFY(item->geometry().right() < list->viewport()->width());
        click("tab1");
        shot("clientes");
        click("tab2");
        shot("negocio");
        click("tab3");
        shot("respaldos");
    }
};

static void startFlow() {
    QTimer::singleShot(100, [] {
        QApplication::setQuitOnLastWindowClosed(false);
        window = QApplication::activeWindow();
        if (!window || window->objectName() != "window") {
            startFlow();
            return;
        }
        QTimer::singleShot(12000, [] {
            shot("stalled");
            qFatal("No se completó el diálogo");
        });

        FlowTest test;
        int result =
            QTest::qExec(&test, QStringList{"flow_test", qEnvironmentVariable("FLOW_PHASE")});
        window->close();
        QCoreApplication::exit(result);
    });
}
Q_COREAPP_STARTUP_FUNCTION(startFlow)
#include "flow_test.moc"
