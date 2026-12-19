#pragma once
#include "store.h"
#include <QBoxLayout>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <functional>

namespace cotiza {
inline QLabel *label(const QString &text, const QString &role = {}) {
    auto w = new QLabel;
    w->setTextFormat(Qt::PlainText);
    w->setText(text);
    w->setProperty("role", role);
    return w;
}
inline QPushButton *button(const QString &text, const QString &id, const QString &role = {}) {
    auto b = new QPushButton(text);
    b->setObjectName(id);
    b->setProperty("role", role);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    return b;
}
inline QLineEdit *field(const QString &id, const QString &placeholder, int maxLength = 160) {
    auto w = new QLineEdit;
    w->setObjectName(id);
    w->setPlaceholderText(placeholder);
    w->setAccessibleName(placeholder);
    w->setMaxLength(maxLength);
    w->setClearButtonEnabled(true);
    return w;
}
inline QVBoxLayout *column(QWidget *widget, int padding = 0, int space = 12) {
    auto box = new QVBoxLayout(widget);
    box->setContentsMargins(padding, padding, padding, padding);
    box->setSpacing(space);
    return box;
}
inline QHBoxLayout *row(QBoxLayout *parent, int space = 10) {
    auto line = new QHBoxLayout;
    line->setSpacing(space);
    parent->addLayout(line);
    return line;
}
inline QWidget *card() {
    auto w = new QWidget;
    w->setObjectName("card");
    w->setAttribute(Qt::WA_StyledBackground);
    return w;
}
inline void attempt(QWidget *parent, const std::function<void()> &fn, QLabel *error = nullptr) {
    try {
        fn();
    } catch (const std::exception &e) {
        if (error) {
            error->setText(QString::fromUtf8(e.what()));
            error->show();
        } else {
            QMessageBox box(QMessageBox::Warning, "Aethelyn Cotiza", {}, QMessageBox::Ok, parent);
            box.setTextFormat(Qt::PlainText);
            box.setText(QString::fromUtf8(e.what()));
            box.exec();
        }
    }
}
inline QLabel *dialogFooter(QDialog &dialog, QVBoxLayout *box, const QString &caption,
                            const std::function<void()> &save) {
    auto problem = label("", "error");
    problem->setObjectName("problem");
    problem->setWordWrap(true);
    problem->hide();
    box->addWidget(problem);
    auto actions = row(box);
    actions->addStretch();
    auto cancel = button("Cancelar", "cancel");
    auto confirm = button(caption, "confirm", "primary");
    actions->addWidget(cancel);
    actions->addWidget(confirm);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(confirm, &QPushButton::clicked, &dialog, [&dialog, save, problem] {
        attempt(
            &dialog,
            [&] {
                save();
                dialog.accept();
            },
            problem);
    });
    return problem;
}
int editCustomer(QWidget *parent, Store &store, Customer customer = {});
int editQuote(QWidget *parent, Store &store, const Quote &base);
} // namespace cotiza
