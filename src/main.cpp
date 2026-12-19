#include "ui.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QLibraryInfo>
#include <QLocale>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTranslator>
#ifdef Q_OS_UNIX
#include <sys/stat.h>
#endif

int main(int argc, char **argv) {
#ifdef Q_OS_UNIX
    umask(0077);
#endif
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Bolivia));
    QTranslator spanish;
    if (spanish.load("qtbase_es", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&spanish);
    app.setApplicationName("aethelynCotiza");
    app.setApplicationDisplayName("Aethelyn Cotiza");
    app.setApplicationVersion("0.1.0");
    app.setStyle(QStyleFactory::create("Fusion"));
    QCommandLineParser args;
    args.setApplicationDescription("Cotizaciones y anticipos locales en bolivianos.");
    args.addHelpOption();
    args.addVersionOption();
    args.addOption({"demo", "Abrir el entorno de demostración con datos ficticios separados."});
    args.addOption({"data-dir", "Directorio raíz de los datos locales.", "ruta"});
    args.process(app);
    try {
        const auto root = args.isSet("data-dir")
                              ? args.value("data-dir")
                              : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        bool demo = args.isSet("demo");
        const auto directory = QDir(root).absoluteFilePath(demo ? "demo" : "negocio");
        if (root.isEmpty() || !QDir().mkpath(directory))
            throw cotiza::Error("No se puede crear la carpeta de datos.");
        QLockFile lock(directory + "/cotiza.lock");
        lock.setStaleLockTime(0);
        if (!lock.tryLock(0))
            throw cotiza::Error("La carpeta de datos está ocupada o no permite escribir. Cierra la "
                                "otra ventana antes de continuar.");
        const auto path = directory + "/cotiza.sqlite";
        const bool initialize = demo && !QFile::exists(path);
        cotiza::Store store(path);
        if (initialize)
            cotiza::seedDemo(store);
        cotiza::Window window(store, directory, demo);
        window.show();
        return app.exec();
    } catch (const std::exception &e) {
        qCritical("%s", e.what());
        if (app.platformName() != "offscreen")
            QMessageBox::critical(nullptr, "No se pudo iniciar Aethelyn Cotiza",
                                  QString::fromUtf8(e.what()));
        return 1;
    }
}
