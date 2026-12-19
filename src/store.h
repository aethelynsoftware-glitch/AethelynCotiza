#pragma once
#include "domain.h"
#include <QSqlDatabase>

namespace cotiza {
class Store {
  public:
    explicit Store(const QString &databasePath);
    ~Store();
    Q_DISABLE_COPY_MOVE(Store)
    Business business() const;
    void setBusiness(const Business &business);
    QList<Customer> customers() const;
    int saveCustomer(const Customer &customer); // id zero for new
    QList<Quote> quotes() const;                // newest first
    Quote quote(int id) const;
    int createQuote(int customerId, const QList<Item> &items);
    void accept(int id);
    void addPayment(int id, Cents amount);
    void backup(const QString &fileName) const;
    void restore(const QString &fileName);

  private:
    QSqlDatabase db;
};
} // namespace cotiza
