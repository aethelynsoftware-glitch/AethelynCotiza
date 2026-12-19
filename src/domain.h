#pragma once

#include <QByteArray>
#include <QDate>
#include <QList>
#include <QString>
#include <stdexcept>

namespace cotiza {
using Cents = qint64;
constexpr Cents MaxTotal = 99999999999;
struct Error : std::runtime_error {
    explicit Error(const QString &message) : std::runtime_error(message.toStdString()) {}
};
struct Business {
    QString name;
    QString contact;
    QByteArray logo; // PNG
};
struct Customer {
    int id = 0;
    QString name;
    QString contact;
};
struct Item {
    QString description;
    int quantity = 1;
    Cents price = 0;
    Cents discount = 0; // fixed discount for the entire line
    Cents amount() const;
};
struct Payment {
    QDate date;
    Cents amount = 0;
};
struct Quote {
    int id = 0;
    QDate date;
    Business business;
    Customer customer;
    QList<Item> items;
    bool accepted = false;
    QList<Payment> payments;
    Cents total() const;
    Cents paid() const;
    Cents balance() const { return total() - paid(); }
    QString number() const;
    QString status() const;
    void validate() const;
};
Cents parseMoney(const QString &text);
QString decimal(Cents value); // 1234,56
QString money(Cents value);   // Bs 1.234,56
void validateBusiness(const Business &business);
void validateCustomer(const Customer &customer);
QByteArray readLogo(const QString &path);
} // namespace cotiza
