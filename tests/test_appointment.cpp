#include <QtTest>
#include "core/Appointment.h"

class TestAppointment : public QObject {
    Q_OBJECT

private slots:
    void testStatusAndCreation() {
        TimeSlot slot(QDateTime(QDate(2026, 12, 1), QTime(11, 0)),
                      QDateTime(QDate(2026, 12, 1), QTime(11, 30)));
        Appointment app(1, 10, 20, slot, AppointmentStatus::Planned);

        QCOMPARE(app.id(), 1);
        QCOMPARE(app.patientId(), 10);
        QCOMPARE(app.doctorId(), 20);
        QCOMPARE(Appointment::statusToString(app.status()), QString("Запланирована"));

        app.setStatus(AppointmentStatus::Done);
        QCOMPARE(app.status(), AppointmentStatus::Done);
        QCOMPARE(Appointment::statusToString(app.status()), QString("Выполнена"));
    }
};

int runTestAppointment(int argc, char** argv) {
    TestAppointment tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_appointment.moc"
