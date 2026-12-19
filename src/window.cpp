#include "controls.h"
#include "ui.h"
#include <QBuffer>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QListWidget>
#include <QPainter>
#include <QStackedWidget>
#include <QTimer>

namespace cotiza {
static QPixmap mark(bool demo = false) {
    QPixmap image(96, 96);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(demo ? "#3857a6" : "#66dec3"));
    p.drawRoundedRect(0, 0, 96, 96, 24, 24);
    p.setBrush(QColor(demo ? "#ffffff" : "#142339"));
    if (demo) {
        p.drawEllipse(19, 19, 40, 40);
        p.drawEllipse(45, 45, 32, 32);
    } else {
        p.drawPolygon(
            QPolygon{{14, 73}, {40, 21}, {56, 21}, {82, 73}, {64, 73}, {48, 40}, {32, 73}});
        p.drawEllipse(42, 60, 12, 12);
    }
    return image;
}

void seedDemo(Store &store) {
    QByteArray logo;
    QBuffer data(&logo);
    data.open(QIODevice::WriteOnly);
    mark(true).save(&data, "PNG");
    store.setBusiness({"Tinta Azul", "La Paz  ·  taller@example.invalid", logo});
    auto a = store.saveCustomer({0, "Estudio Horizonte", "Sofía  ·  La Paz"});
    auto b = store.saveCustomer({0, "Café Arrayán", "René  ·  Sopocachi"});
    auto c = store.saveCustomer({0, "Luna Textil", "Camila  ·  Miraflores"});
    auto first = store.createQuote(
        a, {{"Tarjetas de presentación", 2, 15000, 2000}, {"Diseño gráfico", 1, 8000, 0}});
    store.accept(first);
    store.addPayment(first, 36000);
    store.createQuote(c, {{"Etiquetas adhesivas", 500, 85, 2500}});
    store.createQuote(a,
                      {{"Impresión de afiches A3", 50, 750, 0}, {"Diseño de afiche", 1, 12500, 0}});
    auto last = store.createQuote(b, {{"Menús impresos a color", 35, 1850, 3500},
                                      {"Laminado mate", 35, 325, 0},
                                      {"Ajuste de diseño", 1, 9500, 0}});
    store.accept(last);
    store.addPayment(last, 30000);
}

static QIcon navIcon(int index) {
    QPixmap pic(40, 40);
    pic.fill(Qt::transparent);
    QPainter p(&pic);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#87e3cd"), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (index == 0) {
        p.drawRoundedRect(7, 4, 26, 32, 4, 4);
        p.drawLine(14, 13, 26, 13);
        p.drawLine(14, 20, 26, 20);
        p.drawLine(14, 27, 20, 27);
    } else if (index == 1) {
        p.drawEllipse(13, 4, 14, 14);
        p.drawArc(6, 22, 28, 23, 0, 180 * 16);
    } else if (index == 2) {
        p.drawPolyline(QPolygon{{4, 16}, {20, 4}, {36, 16}, {36, 19}, {4, 19}, {4, 16}});
        p.drawPolyline(QPolygon{{8, 19}, {8, 35}, {32, 35}, {32, 19}});
        p.drawRect(17, 25, 6, 10);
    } else {
        p.drawEllipse(5, 5, 30, 12);
        p.drawLine(5, 11, 5, 29);
        p.drawLine(35, 11, 35, 29);
        p.drawArc(5, 14, 30, 12, 0, -180 * 16);
        p.drawArc(5, 23, 30, 12, 0, -180 * 16);
    }
    return QIcon(pic);
}

Window::Window(Store &database, const QString &path, bool demo) : store(database), directory(path) {
    QFile style(":/style.qss");
    if (!style.open(QIODevice::ReadOnly))
        throw Error("No se pudo cargar el diseño de la aplicación.");
    setObjectName("window");
    setStyleSheet(QString::fromUtf8(style.readAll()));
    setWindowIcon(QIcon(mark()));
    setWindowTitle(demo ? "Aethelyn Cotiza · Demostración" : "Aethelyn Cotiza");
    setMinimumSize(998, 620);
    resize(1180, 750);
    auto root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto side = new QWidget;
    side->setObjectName("sidebar");
    side->setFixedWidth(212);
    root->addWidget(side);
    auto menu = column(side, 16, 6);
    menu->addSpacing(12);
    auto brand = row(menu);
    auto icon = label("");
    icon->setPixmap(mark().scaled(42, 42, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    brand->addWidget(icon);
    auto text = new QVBoxLayout;
    text->setSpacing(0);
    text->addWidget(label("AETHELYN", "kicker"));
    text->addWidget(label("Cotiza", "wordmark"));
    brand->addLayout(text, 1);
    menu->addSpacing(32);
    const QStringList names = {"Cotizaciones", "Clientes", "Mi negocio", "Respaldos"};
    for (int i = 0; i < names.size(); i++) {
        auto b = button("  " + names[i], QString("tab%1").arg(i), "nav");
        b->setIcon(navIcon(i));
        b->setIconSize({20, 20});
        b->setCheckable(true);
        tabs.append(b);
        menu->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, i] { attempt(this, [&] { navigate(i); }); });
    }
    menu->addStretch();
    if (demo)
        menu->addWidget(label("DEMOSTRACIÓN", "kicker"));
    menu->addSpacing(9);
    identity = label("");
    menu->addWidget(identity);
    businessName = label("", "light");
    businessName->setWordWrap(true);
    menu->addWidget(businessName);
    menu->addSpacing(5);
    auto content = new QVBoxLayout;
    content->setContentsMargins(26, 25, 26, 24);
    root->addLayout(content, 1);
    pages = new QStackedWidget;
    content->addWidget(pages, 1);
    pages->addWidget(quotesPage());
    pages->addWidget(customersPage());
    pages->addWidget(businessPage());
    pages->addWidget(backupsPage());
    notice = label("", "success");
    notice->setWordWrap(true);
    notice->setObjectName("notice");
    notice->hide();
    content->addWidget(notice);
    refreshIdentity();
    navigate(store.business().name.isEmpty() ? 2 : 0);
}

void Window::navigate(int page) {
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setChecked(i == page);
    pages->setCurrentIndex(page);
    notice->hide();
    if (page == 0)
        refreshQuotes();
    if (page == 1)
        refreshCustomers();
}

void Window::refreshIdentity() {
    auto business = store.business();
    businessName->setText(business.name.isEmpty() ? "Configura tu negocio" : business.name);
    nameField->setText(business.name);
    contactField->setText(business.contact);
    logo = business.logo;
    QPixmap pix;
    pix.loadFromData(logo);
    identity->setVisible(!pix.isNull());
    if (!pix.isNull()) {
        identity->setPixmap(pix.scaled(114, 42, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        logoView->setPixmap(pix.scaled(144, 65, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else
        logoView->setText("Sin logo");
}

void Window::report(const QString &message) {
    notice->setText(message);
    notice->show();
    QTimer::singleShot(5500, notice, [this, message] {
        if (notice->text() == message)
            notice->hide();
    });
}

QWidget *Window::customersPage() {
    auto page = new QWidget;
    auto box = column(page, 0, 16);
    auto header = row(box);
    header->addWidget(label("Clientes", "title"), 1);
    auto create = button("+ Nuevo cliente", "newCustomer", "primary");
    header->addWidget(create);
    customerSearch = field("customerSearch", "Buscar por nombre o contacto");
    box->addWidget(customerSearch);
    clients = new QListWidget;
    clients->setObjectName("clients");
    clients->setSpacing(1);
    clients->setResizeMode(QListView::Adjust);
    clients->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    box->addWidget(clients, 1);
    auto edit = button("Editar cliente", "editCustomer");
    box->addWidget(edit, 0, Qt::AlignRight);
    connect(create, &QPushButton::clicked, this, [this] {
        attempt(this, [&] {
            if (editCustomer(this, store)) {
                customerSearch->clear();
                refreshCustomers();
                report("Cliente registrado.");
            }
        });
    });
    auto open = [this] {
        attempt(this, [&] {
            auto selected = clients->currentItem();
            if (!selected)
                return;
            for (auto c : store.customers())
                if (c.id == selected->data(Qt::UserRole).toInt()) {
                    if (editCustomer(this, store, c)) {
                        refreshCustomers();
                        report("Cliente actualizado. Las cotizaciones anteriores conservan sus "
                               "datos.");
                    }
                    break;
                }
        });
    };
    connect(edit, &QPushButton::clicked, this, open);
    connect(clients, &QListWidget::itemActivated, this, open);
    connect(clients, &QListWidget::currentItemChanged, this,
            [edit](QListWidgetItem *item) { edit->setEnabled(item); });
    connect(customerSearch, &QLineEdit::textChanged, this,
            [this] { attempt(this, [&] { refreshCustomers(); }); });
    return page;
}

void Window::refreshCustomers() {
    clients->clear();
    for (const auto &c : store.customers()) {
        if (!(c.name + " " + c.contact)
                 .contains(customerSearch->text().trimmed(), Qt::CaseInsensitive))
            continue;
        auto item =
            new QListWidgetItem("    " + c.name + "    ·    #" + QString::number(c.id) + "\n    " +
                                    (c.contact.isEmpty() ? "Sin contacto" : c.contact),
                                clients);
        item->setData(Qt::UserRole, c.id);
        item->setSizeHint({0, 76});
        item->setToolTip(c.name.toHtmlEscaped() + "   " + c.contact.toHtmlEscaped());
    }
    clients->setCurrentRow(0);
    pages->findChild<QPushButton *>("editCustomer")->setEnabled(clients->count() > 0);
}

QWidget *Window::businessPage() {
    auto page = new QWidget;
    auto box = column(page, 0, 18);
    box->addWidget(label("Mi negocio", "title"));
    auto form = card();
    box->addWidget(form);
    box->addStretch();
    auto layout = column(form, 24, 12);
    layout->addWidget(label("Identidad de las cotizaciones", "subtitle"));
    layout->addWidget(label(
        "Estos datos aparecerán en los nuevos PDF. Los documentos guardados no cambian.", "muted"));
    auto images = row(layout);
    logoView = label("Sin logo", "muted");
    logoView->setMinimumSize(155, 72);
    images->addWidget(logoView);
    auto choose = button("Seleccionar logo", "chooseLogo");
    auto clear = button("Quitar", "removeLogo");
    images->addWidget(choose);
    images->addWidget(clear);
    images->addStretch();
    layout->addWidget(label("Nombre del negocio"));
    nameField = field("businessName", "Ej. Imprenta Central", 80);
    layout->addWidget(nameField);
    layout->addWidget(label("Datos de contacto"));
    contactField = field("businessContact", "Teléfono, correo y dirección", 140);
    layout->addWidget(contactField);
    auto save = button("Guardar negocio", "saveBusiness", "primary");
    layout->addSpacing(4);
    layout->addWidget(save, 0, Qt::AlignRight);
    connect(choose, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(
            this, "Logo del negocio", {}, "Imágenes (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)");
        if (path.isEmpty())
            return;
        attempt(this, [&] {
            logo = readLogo(path);
            QPixmap pix;
            pix.loadFromData(logo);
            logoView->setPixmap(pix.scaled(144, 65, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        });
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        logo.clear();
        logoView->setText("Sin logo");
    });
    connect(save, &QPushButton::clicked, this, [this] {
        attempt(this, [&] {
            bool first = store.business().name.isEmpty();
            store.setBusiness({nameField->text().trimmed(), contactField->text().trimmed(), logo});
            refreshIdentity();
            if (first)
                navigate(0);
            report("Datos del negocio guardados.");
        });
    });
    return page;
}

QWidget *Window::backupsPage() {
    auto page = new QWidget;
    auto box = column(page, 0, 16);
    box->addWidget(label("Respaldos", "title"));
    auto panel = card();
    auto form = column(panel, 24, 14);
    form->addWidget(label("Copia de seguridad", "subtitle"));
    auto explain = label(
        "Guarda el negocio, logo, clientes, cotizaciones y anticipos en un archivo .cotiza. La "
        "copia no está cifrada. Consérvala en un lugar privado, preferiblemente en otra unidad.",
        "muted");
    explain->setWordWrap(true);
    form->addWidget(explain);
    auto bar = row(form);
    auto backup = button("Crear copia", "backup", "primary");
    auto restore = button("Restaurar copia", "restore");
    bar->addWidget(backup);
    bar->addWidget(restore);
    bar->addStretch();
    form->addSpacing(12);
    form->addWidget(label("Carpeta de datos de esta sesión", "strong"));
    auto path = label(directory, "muted");
    path->setWordWrap(true);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addWidget(path);
    box->addWidget(panel);
    box->addStretch();
    connect(backup, &QPushButton::clicked, this, [this] {
        auto file = QFileDialog::getSaveFileName(
            this, "Crear copia",
            QDir::home().filePath("Cotiza-" + QDate::currentDate().toString(Qt::ISODate) +
                                  ".cotiza"),
            "Copia (*.cotiza)");
        if (file.isEmpty())
            return;
        attempt(this, [&] {
            if (!file.endsWith(".cotiza", Qt::CaseInsensitive))
                throw Error("Usa la extensión .cotiza para la copia.");
            store.backup(file);
            report("Copia creada en " + file);
        });
    });
    connect(restore, &QPushButton::clicked, this,
            [this] { attempt(this, [&] { restoreCopy(); }); });
    return page;
}

void Window::restoreCopy() {
    const auto path = QFileDialog::getOpenFileName(this, "Restaurar copia", {}, "Copia (*.cotiza)");
    if (path.isEmpty())
        return;
    if (QMessageBox::question(
            this, "Restaurar copia",
            "Se reemplazarán todos los datos actuales por los de la copia. La numeración también "
            "volverá a la fecha de la copia. Se guardará antes una "
            "copia de seguridad en la carpeta de datos. ¿Continuar?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    const auto safety = QDir(directory).filePath(
        "antes-de-restaurar-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") +
        ".cotiza");
    if (QFile::exists(safety))
        throw Error("Ya existe una copia con la misma fecha. Vuelve a intentar.");
    store.backup(safety);
    store.restore(path);
    refreshIdentity();
    refreshCustomers();
    refreshQuotes();
    report("Restauración completada. Copia anterior en " + safety);
}
} // namespace cotiza
