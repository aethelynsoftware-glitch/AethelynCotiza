#include "pdf.h"
#include <QBuffer>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace cotiza;

class PdfTest : public QObject {
    Q_OBJECT

    static Quote example() {
        Quote q;
        q.id = 74;
        q.date = QDate(2026, 12, 19);
        q.business = {"Rotulación Sur", "hola@example.invalid", {}};
        q.customer = {13, "Ana Pérez", "Cliente de prueba"};
        q.items = {{"Diseño de rótulo", 2, 15051, 101}};
        q.accepted = true;
        q.payments = {{q.date, 10007}};
        return q;
    }

    static QString readText(const QString &path) {
        QProcess reader;
        reader.start("pdftotext", {"-layout", "-enc", "UTF-8", path, "-"});
        if (!reader.waitForFinished(15000) || reader.exitCode() != 0)
            return {};
        return QString::fromUtf8(reader.readAllStandardOutput());
    }

  private slots:
    void brandedDocument() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto quote = example();
        QImage image(64, 48, QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        QBuffer logo(&quote.business.logo);
        QVERIFY(logo.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&logo, "PNG"));
        logo.close();
        const auto path = dir.filePath("prueba.pdf");
        exportPdf(quote, path);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto bytes = file.readAll();
        QVERIFY(bytes.startsWith("%PDF-"));
        QVERIFY(bytes.contains("/Subtype /Image"));
        if (QStandardPaths::findExecutable("pdftotext").isEmpty())
            QSKIP("No se encontró pdftotext.");
        const auto text = readText(path).simplified();
        for (const QString &value :
             QStringList{quote.business.name, quote.business.contact, quote.customer.name,
                         quote.customer.contact, quote.number(), "19/12/2026", "COTIZACIÓN",
                         "No constituye una factura fiscal", "Diseño de rótulo", "Bs 300,01",
                         "Bs 100,07", "Bs 199,94", "Aceptada"})
            QVERIFY2(text.contains(value), qPrintable(value + " | " + text));
    }

    void multiplePages() {
        if (QStandardPaths::findExecutable("pdftotext").isEmpty())
            QSKIP("No se encontró pdftotext.");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto quote = example();
        quote.business.name = QString(80, 'W');
        quote.business.contact = QString(140, 'W');
        quote.customer.name = QString(80, 'W');
        quote.customer.contact = QString(140, 'W');
        quote.items.clear();
        for (int i = 0; i < 100; ++i)
            quote.items.append({QString("Fila%1 ").arg(i, 3, 10, QChar('0')) + QString(152, 'W'), 1,
                                900000000, 1});
        const auto path = dir.filePath("larga.pdf");
        exportPdf(quote, path);
        const auto text = readText(path);
        auto pages = text.trimmed().split(QChar(12), Qt::SkipEmptyParts);
        QVERIFY(pages.size() > 1);
        for (const auto &page : pages) {
            QVERIFY(page.contains("Concepto"));
            QVERIFY(page.contains("No constituye una factura fiscal"));
            QVERIFY(page.contains("Fila"));
        }
        QCOMPARE(text.count("Fila"), 100);
        QVERIFY(pages.last().simplified().contains(money(quote.balance())));
    }

    void failedExport() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY_EXCEPTION_THROWN(exportPdf(example(), dir.filePath("ausente/salida.pdf")), Error);
        const auto path = dir.filePath("original.pdf");
        exportPdf(example(), path);
        auto quote = example();
        quote.items.clear();
        QVERIFY_EXCEPTION_THROWN(exportPdf(quote, path), Error);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().startsWith("%PDF-"));
    }
};
QTEST_MAIN(PdfTest)
#include "pdf_test.moc"
