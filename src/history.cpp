#include "controls.h"
#include "pdf.h"
#include "ui.h"
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QListWidget>
#include <QScrollArea>
#include <QSignalBlocker>

namespace cotiza {
namespace {
QLabel *badge(const Quote &q) {
    auto text = label(q.status());
    QString palette = !q.accepted   ? "background:#fff0cd;color:#845413;"
                      : q.balance() ? "background:#e1eaff;color:#28568a;"
                                    : "background:#d5f3e9;color:#0f6955;";
    text->setStyleSheet(palette +
                        "padding:3px 8px;border-radius:6px;font-weight:600;font-size:12px;");
    return text;
}
QWidget *summary(const Quote &q) {
    auto summary = new QWidget;
    auto box = column(summary, 12, 5);
    auto top = row(box);
    auto customer = label(q.customer.name, "strong");
    customer->setToolTip(q.customer.name.toHtmlEscaped());
    customer->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    top->addWidget(customer, 1);
    top->addWidget(badge(q));
    auto footer = row(box);
    footer->addWidget(label(q.number() + "  ·  " + QLocale().toString(q.date, "dd MMM"), "muted"));
    footer->addStretch();
    footer->addWidget(label(money(q.total()), "strong"));
    return summary;
}
void addLine(QVBoxLayout *box, const QString &caption, const QString &value,
             const QString &role = "strong") {
    auto line = row(box);
    auto left = label(caption, "muted");
    left->setWordWrap(true);
    left->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    line->addWidget(left, 1);
    line->addWidget(label(value, role));
}
} // namespace

QWidget *Window::quotesPage() {
    auto page = new QWidget;
    auto box = column(page, 0, 18);
    auto header = row(box);
    header->addWidget(label("Cotizaciones", "title"), 1);
    auto create = button("+ Nueva cotización", "newQuote", "primary");
    header->addWidget(create);
    auto body = row(box, 18);
    auto left = new QVBoxLayout;
    left->setSpacing(12);
    body->addLayout(left, 4);
    auto toolbar = row(left, 8);
    search = field("search", "Cliente o número");
    toolbar->addWidget(search, 1);
    filter = new QComboBox;
    filter->setObjectName("statusFilter");
    filter->setAccessibleName("Filtrar por estado");
    filter->addItems({"Todas", "Pendiente", "Aceptada", "Pagada"});
    toolbar->addWidget(filter);
    history = new QListWidget;
    history->setObjectName("history");
    history->setMinimumWidth(314);
    history->setResizeMode(QListView::Adjust);
    history->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    history->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    left->addWidget(history, 1);
    detail = card();
    column(detail, 20, 12);
    detail->setMinimumWidth(395);
    body->addWidget(detail, 6);
    box->setStretch(1, 1);
    connect(create, &QPushButton::clicked, this, [this] { newQuote(); });
    connect(history, &QListWidget::currentRowChanged, this,
            [this] { attempt(this, [&] { showQuote(); }); });
    connect(search, &QLineEdit::textChanged, this,
            [this] { attempt(this, [&] { refreshQuotes(); }); });
    connect(filter, &QComboBox::currentIndexChanged, this,
            [this] { attempt(this, [&] { refreshQuotes(); }); });
    return page;
}

void Window::refreshQuotes(int preferred) {
    if (!preferred && history->currentItem())
        preferred = history->currentItem()->data(Qt::UserRole).toInt();
    const auto all = store.quotes();
    QSignalBlocker block(history);
    history->clear();
    int selected = 0;
    for (const auto &q : all) {
        if (filter->currentIndex() && filter->currentText() != q.status())
            continue;
        if (!(q.number() + " " + q.customer.name)
                 .contains(search->text().trimmed(), Qt::CaseInsensitive))
            continue;
        auto entry = new QListWidgetItem(history);
        entry->setSizeHint({0, 92});
        entry->setData(Qt::UserRole, q.id);
        entry->setData(Qt::AccessibleTextRole,
                       q.number() + " " + q.customer.name + " " + q.status());
        history->setItemWidget(entry, summary(q));
        if (q.id == preferred)
            selected = history->count() - 1;
    }
    history->setCurrentRow(selected);
    showQuote();
}

void Window::showQuote() {
    if (auto old = detail->layout()->takeAt(0)) {
        old->widget()->hide();
        old->widget()->deleteLater();
        delete old;
    }
    auto panel = new QWidget;
    detail->layout()->addWidget(panel);
    auto box = column(panel, 0, 12);
    if (!history->currentItem()) {
        bool empty = search->text().isEmpty() && !filter->currentIndex();
        box->addStretch();
        box->addWidget(label(empty ? "Tu primera cotización" : "Sin resultados", "subtitle"), 0,
                       Qt::AlignCenter);
        auto hint =
            label(empty ? "Pulsa «Nueva cotización» para elegir un cliente y agregar conceptos."
                        : "Cambia la búsqueda o el filtro de estado.",
                  "muted");
        hint->setWordWrap(true);
        hint->setAlignment(Qt::AlignCenter);
        box->addWidget(hint);
        box->addStretch();
        return;
    }
    const auto q = store.quote(history->currentItem()->data(Qt::UserRole).toInt());
    auto header = row(box);
    header->addWidget(label(q.number() + "   /   " + q.date.toString("dd/MM/yyyy"), "eyebrow"), 1);
    header->addWidget(badge(q));
    auto area = new QScrollArea;
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto contents = new QWidget;
    auto lines = column(contents, 0, 7);
    lines->setContentsMargins(0, 0, 5, 0);
    auto name = label(q.customer.name, "subtitle");
    name->setWordWrap(true);
    lines->addWidget(name);
    if (!q.customer.contact.isEmpty()) {
        auto contact = label(q.customer.contact, "muted");
        contact->setWordWrap(true);
        lines->addWidget(contact);
    }
    lines->addSpacing(10);
    auto lineHeader = row(lines);
    lineHeader->addWidget(label("CONCEPTOS", "eyebrow"), 1);
    lineHeader->addWidget(label("IMPORTE", "eyebrow"));
    for (const auto &item : q.items) {
        auto text = label(item.description, "strong");
        text->setWordWrap(true);
        lines->addWidget(text);
        auto info = QString("%1 × %2").arg(item.quantity).arg(money(item.price));
        if (item.discount)
            info += "   − " + money(item.discount);
        addLine(lines, info, money(item.amount()));
    }
    if (!q.payments.isEmpty()) {
        lines->addSpacing(8);
        lines->addWidget(label("ANTICIPOS REGISTRADOS", "eyebrow"));
        for (auto p : q.payments)
            addLine(lines, p.date.toString("dd/MM/yyyy"), money(p.amount));
    }
    lines->addStretch();
    area->setWidget(contents);
    contents->setAutoFillBackground(false);
    box->addWidget(area, 1);
    auto total = new QWidget;
    total->setObjectName("sum");
    auto totals = column(total, 14, 5);
    if (q.accepted) {
        addLine(totals, "Total cotizado", money(q.total()));
        addLine(totals, "Anticipos", money(q.paid()));
    }
    addLine(totals, q.accepted ? "Saldo pendiente" : "Total cotizado", money(q.balance()),
            "amount");
    box->addWidget(total);
    auto bar = row(box);
    auto duplicate = button("Reutilizar", "reuse");
    auto pdf = button("Guardar PDF", "exportPdf");
    bar->addWidget(duplicate);
    bar->addWidget(pdf);
    connect(duplicate, &QPushButton::clicked, this, [this, q] { newQuote(q); });
    connect(pdf, &QPushButton::clicked, this, [this, q] {
        attempt(this, [&] {
            auto path = QFileDialog::getSaveFileName(this, "Guardar cotización",
                                                     QDir::home().filePath(q.number() + ".pdf"),
                                                     "Documento PDF (*.pdf)");
            if (path.isEmpty())
                return;
            if (!path.endsWith(".pdf", Qt::CaseInsensitive) || QFileInfo(path).isSymLink())
                throw Error("Selecciona un archivo con extensión .pdf que no sea un enlace.");
            exportPdf(q, path);
            report("PDF guardado en " + path);
        });
    });
    if (!q.accepted) {
        auto accept = button("Marcar como aceptada", "acceptQuote", "primary");
        box->addWidget(accept);
        connect(accept, &QPushButton::clicked, this, [this, q] {
            attempt(this, [&] {
                if (QMessageBox::question(this, "Confirmar aceptación",
                                          "¿El cliente aceptó la cotización " + q.number() + "?",
                                          QMessageBox::Yes | QMessageBox::No,
                                          QMessageBox::No) != QMessageBox::Yes)
                    return;
                store.accept(q.id);
                filter->setCurrentIndex(0);
                refreshQuotes(q.id);
                report("Cotización aceptada. Ya puedes registrar anticipos.");
            });
        });
    } else if (q.balance()) {
        auto pay = button("Registrar anticipo", "pay", "primary");
        box->addWidget(pay);
        connect(pay, &QPushButton::clicked, this,
                [this, q] { attempt(this, [&] { payment(q); }); });
    }
}

void Window::newQuote(const Quote &base) {
    attempt(this, [&] {
        if (store.business().name.isEmpty()) {
            navigate(2);
            report("Primero guarda el nombre del negocio.");
            return;
        }
        auto id = editQuote(this, store, base);
        if (id) {
            QSignalBlocker a(filter), b(search);
            filter->setCurrentIndex(0);
            search->clear();
            refreshQuotes(id);
            report("Cotización guardada. Usa «Reutilizar» para crear otra a partir de esta.");
        }
    });
}

void Window::payment(const Quote &q) {
    QDialog dialog(this);
    dialog.setMinimumWidth(460);
    dialog.setWindowTitle("Registrar anticipo");
    auto box = column(&dialog, 24);
    box->addWidget(label("Anticipo · " + q.number(), "title"));
    box->addWidget(label("Saldo pendiente   " + money(q.balance()), "strong"));
    box->addWidget(label("Importe recibido en Bs"));
    auto amount = field("payment", "Ej. 150,00");
    box->addWidget(amount);
    auto note = label("Registra solo importes ya recibidos. Esta acción no se puede deshacer desde "
                      "la cotización.",
                      "muted");
    note->setWordWrap(true);
    box->addWidget(note);
    dialogFooter(dialog, box, "Guardar anticipo",
                 [&] { store.addPayment(q.id, parseMoney(amount->text())); });
    if (dialog.exec()) {
        filter->setCurrentIndex(0);
        refreshQuotes(q.id);
        report("Anticipo registrado.");
    }
}
} // namespace cotiza
