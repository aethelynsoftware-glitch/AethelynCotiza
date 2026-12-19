#include "controls.h"
#include <QComboBox>
#include <QHeaderView>
#include <QRegularExpression>
#include <QTableWidget>

namespace cotiza {
int editCustomer(QWidget *parent, Store &store, Customer customer) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Clientes");
    dialog.setMinimumWidth(460);
    auto box = column(&dialog, 24);
    box->addWidget(label(customer.id ? "Editar cliente" : "Nuevo cliente", "title"));
    box->addWidget(label("Nombre o razón social"));
    auto name = field("customerName", "Nombre del cliente", 80);
    name->setText(customer.name);
    box->addWidget(name);
    box->addWidget(label("Contacto · opcional"));
    auto contact = field("customerContact", "Teléfono, correo o dirección", 140);
    contact->setText(customer.contact);
    box->addWidget(contact);
    int id = 0;
    dialogFooter(dialog, box, "Guardar cliente", [&] {
        id = store.saveCustomer({customer.id, name->text().trimmed(), contact->text().trimmed()});
    });
    return dialog.exec() ? id : 0;
}

namespace {
Item line(QTableWidget *table, int r) {
    auto text = [&](int col) {
        return static_cast<QLineEdit *>(table->cellWidget(r, col))->text().trimmed();
    };
    static const QRegularExpression quantity("^[1-9][0-9]{0,5}$");
    if (!quantity.match(text(1)).hasMatch())
        throw Error("Escribe una cantidad entera positiva de hasta seis dígitos.");
    Item item{text(0), text(1).toInt(), parseMoney(text(2)),
              text(3).isEmpty() ? 0 : parseMoney(text(3))};
    item.amount();
    return item;
}
QList<Item> entries(QTableWidget *table, bool saving) {
    QList<Item> items;
    for (int r = 0; r < table->rowCount(); ++r) {
        try {
            auto item = line(table, r);
            if (saving && item.description.isEmpty())
                throw Error("Falta el concepto.");
            items.append(item);
        } catch (const Error &e) {
            throw Error(QString("Línea %1 · %2").arg(r + 1).arg(QString::fromUtf8(e.what())));
        }
    }
    return items;
}
} // namespace

int editQuote(QWidget *parent, Store &store, const Quote &base) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Nueva cotización");
    dialog.setMinimumSize(860, 490);
    dialog.resize(930, 580);
    auto box = column(&dialog, 24, 14);
    box->addWidget(label(base.id ? "Reutilizar " + base.number() : "Nueva cotización", "title"));
    auto head = row(box);
    head->addWidget(label("Cliente"));
    auto customer = new QComboBox;
    customer->setObjectName("quoteCustomer");
    customer->setAccessibleName("Cliente de la cotización");
    customer->setMinimumWidth(230);
    auto populate = [&](int selected) {
        customer->clear();
        customer->addItem("Selecciona un cliente", 0);
        for (const auto &c : store.customers())
            customer->addItem(c.name + "  ·  #" + QString::number(c.id), c.id);
        customer->setCurrentIndex(qMax(0, customer->findData(selected)));
    };
    populate(base.customer.id);
    head->addWidget(customer, 1);
    auto addCustomer = button("+ Cliente", "addCustomer");
    head->addWidget(addCustomer);
    QObject::connect(addCustomer, &QPushButton::clicked, &dialog, [&] {
        attempt(&dialog, [&] {
            int selected = editCustomer(&dialog, store);
            if (selected)
                populate(selected);
        });
    });
    box->addWidget(
        label("Importes en Bs. El descuento se aplica una sola vez a cada línea.", "muted"));
    auto table = new QTableWidget(0, 6);
    table->setObjectName("items");
    table->setHorizontalHeaderLabels(
        {"Concepto", "Cantidad", "Precio unit.", "Descuento", "Importe", ""});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->setColumnWidth(1, 100);
    table->setColumnWidth(2, 146);
    table->setColumnWidth(3, 146);
    table->setColumnWidth(4, 148);
    table->setColumnWidth(5, 48);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(47);
    box->addWidget(table, 1);
    auto summary = row(box);
    auto add = button("+ Concepto", "addItem");
    summary->addWidget(add);
    summary->addStretch();
    summary->addWidget(label("Total", "muted"));
    auto total = label("", "amount");
    total->setObjectName("total");
    summary->addWidget(total);
    auto recalculate = [&] {
        for (int i = 0; i < table->rowCount(); ++i) {
            auto cell = static_cast<QLabel *>(table->cellWidget(i, 4));
            try {
                cell->setText(decimal(line(table, i).amount()));
            } catch (const Error &) {
                cell->setText("—");
            }
        }
        try {
            Quote q;
            q.items = entries(table, false);
            total->setText(money(q.total()));
        } catch (const Error &) {
            total->setText("—");
        }
        add->setEnabled(table->rowCount() < 100);
    };
    auto append = [&](const Item &item) {
        const int r = table->rowCount();
        table->insertRow(r);
        const QStringList values = {item.description, QString::number(item.quantity),
                                    !item.description.isEmpty() ? decimal(item.price) : QString(),
                                    item.discount ? decimal(item.discount) : QString()};
        for (int c = 0; c < 4; c++) {
            auto input = field(QString("cell%1").arg(c),
                               c == 0 ? "Producto o servicio" : (c == 1 ? "1" : "0,00"));
            input->setAccessibleName(table->horizontalHeaderItem(c)->text());
            input->setText(values[c]);
            if (c) {
                input->setClearButtonEnabled(false);
                input->setAlignment(Qt::AlignRight);
            }
            table->setCellWidget(r, c, input);
            QObject::connect(input, &QLineEdit::textChanged, &dialog, recalculate);
        }
        auto amount = label("", "strong");
        amount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        table->setCellWidget(r, 4, amount);
        auto remove = button("×", "removeItem", "quiet");
        remove->setAccessibleName("Eliminar concepto");
        table->setCellWidget(r, 5, remove);
        QObject::connect(remove, &QPushButton::clicked, &dialog, [&, remove] {
            for (int i = 0; i < table->rowCount(); ++i)
                if (table->cellWidget(i, 5) == remove) {
                    table->removeRow(i);
                    recalculate();
                    break;
                }
        });
        recalculate();
    };
    QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
        append({});
        table->scrollToBottom();
        table->cellWidget(table->rowCount() - 1, 0)->setFocus();
    });
    if (base.items.isEmpty())
        append({});
    else
        for (const auto &item : base.items)
            append(item);
    int id = 0;
    dialogFooter(dialog, box, "Guardar cotización", [&] {
        const auto customerId = customer->currentData().toInt();
        if (!customerId)
            throw Error("Selecciona un cliente o crea uno nuevo.");
        id = store.createQuote(customerId, entries(table, true));
    });
    return dialog.exec() ? id : 0;
}
} // namespace cotiza
