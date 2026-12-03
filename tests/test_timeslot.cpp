#include <QtTest>
#include "core/TimeSlot.h"

class TestTimeSlot : public QObject
{
    Q_OBJECT

private slots:
    void testCreationAndBooking() {
        QDateTime start(QDate(2026, 12, 1), QTime(9, 0));
        QDateTime end(QDate(2026, 12, 1), QTime(9, 30));
        TimeSlot slot(start, end);

        QCOMPARE(slot.start(), start);
        QCOMPARE(slot.end(), end);
        QVERIFY(!slot.isBooked());

        slot.setBooked(true);
        QVERIFY(slot.isBooked());

        TimeSlot otherSlot(start,end);
        QCOMPARE(slot,otherSlot);
    }
};

int runTestTimeSlot(int argc, char** argv) {
    TestTimeSlot tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_timeslot.moc"