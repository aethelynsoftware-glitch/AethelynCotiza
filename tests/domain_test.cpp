#include "domain.h"
#include <QtTest>
using namespace cotiza;

class DomainTest : public QObject {
    Q_OBJECT
  private slots:
    void exactAmounts() {
        QCOMPARE(parseMoney("0,01"), 1);
        QCOMPARE(parseMoney("1.1"), 110);
        QCOMPARE(parseMoney("999999999,99"), MaxTotal);
        QCOMPARE(money(MaxTotal), "Bs 999.999.999,99");
        QCOMPARE(money(12345), "Bs 123,45");
        for (auto invalid :
             {"", "  ", "150abc", "1,001", "-2", "1.000,40", "1e2", "1000000000", "0."})
            QVERIFY_EXCEPTION_THROWN(parseMoney(invalid), Error);
    }
    void quote() {
        Quote q;
        q.date = QDate(2026, 12, 1);
        q.business.name = "Imprenta de prueba";
        q.customer = {1, "Sol", {}};
        q.items = {{"Tarjetas", 2, 15000, 2000}, {"Diseño", 1, 8001, 0}};
        q.validate();
        QCOMPARE(q.total(), 36001);
        q.payments = {{q.date, 15000}, {q.date, 21000}};
        QVERIFY_EXCEPTION_THROWN(q.validate(), Error);
        q.accepted = true;
        q.validate();
        QCOMPARE(q.balance(), 1);
        q.payments.append({q.date, 1});
        QCOMPARE(q.status(), "Pagada");
        q.payments.append({q.date, 1});
        QVERIFY_EXCEPTION_THROWN(q.validate(), Error);
    }
    void bounds() {
        for (auto item : QList<Item>{{"x", 1, 10, 11},
                                     {"x", 0, 100, 0},
                                     {"x", 2, MaxTotal, 0},
                                     {"x", 999999, std::numeric_limits<qint64>::max(), 0},
                                     {"x", 1, -1, 0},
                                     {"x", 1, 1, -2}})
            QVERIFY_EXCEPTION_THROWN(item.amount(), Error);
        Quote q;
        q.items = {{"x", 1, MaxTotal, 0}, {"y", 1, 1, 0}};
        QVERIFY_EXCEPTION_THROWN(q.total(), Error);
    }
};
QTEST_GUILESS_MAIN(DomainTest)
#include "domain_test.moc"
