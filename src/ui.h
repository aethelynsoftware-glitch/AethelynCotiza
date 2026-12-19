#pragma once
#include "store.h"
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

namespace cotiza {
class Window : public QWidget {
  public:
    Window(Store &store, const QString &directory, bool demo);

  private:
    Store &store;
    QString directory;
    QStackedWidget *pages;
    QList<QPushButton *> tabs;
    QLabel *identity, *businessName, *notice;
    QLineEdit *search, *customerSearch;
    QComboBox *filter;
    QListWidget *history, *clients;
    QWidget *detail;
    QLineEdit *nameField, *contactField;
    QByteArray logo;
    QLabel *logoView;
    void navigate(int page);
    QWidget *quotesPage();
    QWidget *customersPage();
    QWidget *businessPage();
    QWidget *backupsPage();
    void refreshIdentity();
    void refreshQuotes(int preferred = 0);
    void showQuote();
    void refreshCustomers();
    void newQuote(const Quote &base = {});
    void payment(const Quote &quote);
    void report(const QString &message);
    void restoreCopy();
};
void seedDemo(Store &store);
} // namespace cotiza
