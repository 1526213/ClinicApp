#include <QtTest>
#include <QCoreApplication>
#include "core/DataRepository.h"

class TestDataRepository : public QObject {
    Q_OBJECT

private slots:
    void testPatientsAndOptionalFind() {
        DataRepository repo;
        QVERIFY(repo.loadFromFile(":memory:"));

        Patient p = repo.addPatient("Смирнов Алексей", QDate(1992, 3, 15), "1122334455", "+7-900-000-00-01");
        QVERIFY(p.id() > 0);
        QCOMPARE(repo.patients().size(), 1);

        auto found = repo.findPatient(p.id());
        QVERIFY(found.has_value());
        QCOMPARE(found->fullName(), QString("Смирнов Алексей"));

        auto notFound = repo.findPatient(9999);
        QVERIFY(!notFound.has_value());
    }

    void testGenerateSlotsWithWeekendsAndHolidays() {
        DataRepository repo;
        QVERIFY(repo.loadFromFile(":memory:"));

        repo.addDoctor(Doctor(1, "Петров П.П.", "Терапевт", "101"));

        QDate fromDate(2026, 2, 20);
        QDate toDate(2026, 2, 24);
        QSet<QDate> holidays = { QDate(2026, 2, 23) };

        int created = repo.generateSlots(1, fromDate, toDate, QTime(9, 0), QTime(10, 0), 30, holidays);
        QCOMPARE(created, 4);
        QCOMPARE(repo.getFreeSlots(1).size(), 4);

        QCOMPARE(repo.generateSlots(1, fromDate, toDate, QTime(9, 0), QTime(10, 0), 30, holidays), 0);
    }

    void testBookAndCancelAppointment() {
        DataRepository repo;
        QVERIFY(repo.loadFromFile(":memory:"));

        Patient p = repo.addPatient("Иванова Мария", QDate(1995, 7, 10), "5544332211", "+7-911-222-33-44");
        repo.addDoctor(Doctor(1, "Сидоров С.С.", "Хирург", "202"));
        repo.generateSlots(1, QDate(2026, 12, 1), QDate(2026, 12, 1), QTime(10, 0), QTime(11, 0), 30);

        auto freeSlots = repo.getFreeSlots(1);
        QCOMPARE(freeSlots.size(), 2);

        QVERIFY(repo.addAppointment(1, p.id(), freeSlots.first()));
        QCOMPARE(repo.getFreeSlots(1).size(), 1);

        QVERIFY(!repo.addAppointment(1, p.id(), freeSlots.first()));

        int appId = repo.appointments().first().id();
        QVERIFY(repo.cancelAppointment(appId));
        QCOMPARE(repo.getFreeSlots(1).size(), 2);
        QCOMPARE(repo.appointments().first().status(), AppointmentStatus::Cancelled);
    }

    void testJsonSerializationAndGetters() {

        Patient p(10, "Орлов Дмитрий", QDate(1988, 4, 20), "9988776655", "+7-999-123-45-67");
        QCOMPARE(p.id(), 10);
        QCOMPARE(p.fullName(), QString("Орлов Дмитрий"));
        QCOMPARE(p.birthDate(), QDate(1988, 4, 20));
        QCOMPARE(p.phone(), QString("+7-999-123-45-67"));

        QJsonObject pJson = p.toJson();
        Patient pRestored = Patient::fromJson(pJson);
        QCOMPARE(pRestored.id(), p.id());
        QCOMPARE(pRestored.fullName(), p.fullName());


        Doctor d(5, "Белова Елена", "Невролог", "305");
        QCOMPARE(d.id(), 5);
        QCOMPARE(d.fullName(), QString("Белова Елена"));
        QCOMPARE(d.specialty(), QString("Невролог"));

        QDateTime start(QDate(2026, 12, 10), QTime(11, 0));
        QDateTime end(QDate(2026, 12, 10), QTime(11, 30));
        TimeSlot slot(start, end);
        d.addSlot(slot);

        QJsonObject dJson = d.toJson();
        Doctor dRestored = Doctor::fromJson(dJson);
        QCOMPARE(dRestored.id(), 5);

        QJsonObject sJson = slot.toJson();
        TimeSlot sRestored = TimeSlot::fromJson(sJson);
        QCOMPARE(sRestored.start(), start);


        DataRepository repo;
        QVERIFY(repo.loadFromFile(":memory:"));
        Patient p2 = repo.addPatient("Тестов Иван", QDate(1990, 1, 1), "1112223334", "+7-900-111-11-11");
        repo.addDoctor(d);
        QVERIFY(repo.addAppointment(5, p2.id(), slot));

        Appointment app = repo.appointments().first();
        QCOMPARE(app.doctorId(), 5);
        QCOMPARE(app.patientId(), p2.id());
        QJsonObject aJson = app.toJson();
        Appointment aRestored = Appointment::fromJson(aJson);
        QCOMPARE(aRestored.id(), app.id());
    }
};


int runTestTimeSlot(int argc, char** argv);
int runTestAppointment(int argc, char** argv);


int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    int status = 0;

    status |= runTestTimeSlot(argc, argv);
    status |= runTestAppointment(argc, argv);

    TestDataRepository repoTest;
    status |= QTest::qExec(&repoTest, argc, argv);

    return status;
}

#include "test_datarepository.moc"