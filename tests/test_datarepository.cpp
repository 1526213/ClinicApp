#include <QtTest>
#include <QCoreApplication>
#include <QJsonObject>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include "core/DataRepository.h"

class TestDataRepository : public QObject {
    Q_OBJECT

private:
    QString m_testConnStr;
    bool m_dbReady = false;
    QString m_skipReason;

    QString buildTestConnString(QString& host, int& port, QString& user, QString& password, QString& testDbName) const {
        host = qEnvironmentVariable("PGHOST", "127.0.0.1");
        port = qEnvironmentVariableIntValue("PGPORT");
        if (port <= 0) port = 5432;
        user = qEnvironmentVariable("PGUSER", "postgres");
        password = qEnvironmentVariable("PGPASSWORD", "postgres");
        testDbName = "clinic_test_db";

        const QByteArray envConn = qgetenv("CLINIC_TEST_DB");
        if (!envConn.isEmpty()) {
            const QString conn = QString::fromUtf8(envConn);
            for (const QString& part : conn.split(';', Qt::SkipEmptyParts)) {
                const int eq = part.indexOf('=');
                if (eq <= 0) continue;
                const QString k = part.left(eq).trimmed().toLower();
                const QString v = part.mid(eq + 1).trimmed();
                if (k == "host") host = v;
                else if (k == "port") port = v.toInt();
                else if (k == "dbname") testDbName = v;
                else if (k == "user") user = v;
                else if (k == "password") password = v;
            }
        }

        if (testDbName.compare("clinic_db", Qt::CaseInsensitive) == 0 &&
            !qEnvironmentVariableIsSet("ALLOW_CLINIC_DB_TESTS")) {
            return QString();
        }

        return QString("host=%1;port=%2;dbname=%3;user=%4;password=%5")
            .arg(host).arg(port).arg(testDbName).arg(user).arg(password);
    }

    bool ensureTestDatabaseExists(const QString& host, int port,
                                  const QString& user, const QString& password,
                                  const QString& testDbName, QString& errorOut) {
        const QString adminConn = "TestBootstrap_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        bool ok = false;

        {
            QSqlDatabase sysDb = QSqlDatabase::addDatabase("QPSQL", adminConn);
            sysDb.setHostName(host);
            sysDb.setPort(port);
            sysDb.setDatabaseName("postgres");
            sysDb.setUserName(user);
            sysDb.setPassword(password);

            if (!sysDb.open()) {
                errorOut = "Не удалось подключиться к служебной БД postgres: " + sysDb.lastError().text();
            } else {
                QSqlQuery checkQ(sysDb);
                checkQ.prepare("SELECT 1 FROM pg_database WHERE datname = :db");
                checkQ.bindValue(":db", testDbName);

                if (checkQ.exec() && checkQ.next()) {
                    ok = true;
                } else {
                    QSqlQuery createQ(sysDb);
                    if (createQ.exec(QString("CREATE DATABASE \"%1\"").arg(testDbName))) {
                        ok = true;
                    } else {
                        errorOut = QString("Не удалось создать тестовую БД %1: %2")
                                       .arg(testDbName, createQ.lastError().text());
                    }
                }
                sysDb.close();
            }
        }

        QSqlDatabase::removeDatabase(adminConn);
        return ok;
    }

    void resetTestTables() {
        const QString cleanConn = "TestClean_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QString host, user, password, dbName;
            int port = 5432;
            buildTestConnString(host, port, user, password, dbName);

            QSqlDatabase db = QSqlDatabase::addDatabase("QPSQL", cleanConn);
            db.setHostName(host);
            db.setPort(port);
            db.setDatabaseName(dbName);
            db.setUserName(user);
            db.setPassword(password);

            if (db.open()) {
                QSqlQuery q(db);
                q.exec("TRUNCATE TABLE public.appointments, public.time_slots, public.patients, public.doctors RESTART IDENTITY CASCADE");
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(cleanConn);
    }

private slots:
    void initTestCase() {
        QString host, user, password, testDbName;
        int port = 5432;
        m_testConnStr = buildTestConnString(host, port, user, password, testDbName);

        if (m_testConnStr.isEmpty()) {
            m_skipReason = "Тесты заблокированы: попытка запуска на основной БД clinic_db";
            m_dbReady = false;
            return;
        }

        QString err;
        if (!ensureTestDatabaseExists(host, port, user, password, testDbName, err)) {
            m_skipReason = err;
            m_dbReady = false;
            return;
        }


        DataRepository initRepo;
        if (!initRepo.loadFromFile(m_testConnStr)) {
            m_skipReason = "Не удалось инициализировать схему в тестовой БД " + testDbName;
            m_dbReady = false;
            return;
        }

        m_dbReady = true;
    }

    void init() {
        if (m_dbReady) {
            resetTestTables();
        }
    }

    void testPatientsAndOptionalFind() {
        if (!m_dbReady) QSKIP(qPrintable(m_skipReason));

        DataRepository repo;
        QVERIFY(repo.loadFromFile(m_testConnStr));
        resetTestTables();

        const QString policy = "1122334455667788";
        const QString name = "Смирнов Алексей Петрович";

        Patient p = repo.addPatient(name, QDate(1992, 3, 15), policy, "+79000000001");
        QVERIFY(p.id() > 0);
        QCOMPARE(repo.patients().size(), 1);

        auto found = repo.findPatient(p.id());
        QVERIFY(found.has_value());
        QCOMPARE(found->fullName(), name);

        auto notFound = repo.findPatient(99999999);
        QVERIFY(!notFound.has_value());
    }

    void testGenerateSlotsWithWeekendsAndHolidays() {
        if (!m_dbReady) QSKIP(qPrintable(m_skipReason));

        DataRepository repo;
        QVERIFY(repo.loadFromFile(m_testConnStr));
        resetTestTables();

        Doctor doc = repo.addDoctor("Петров Пётр Петрович", "Терапевт", "101");
        QVERIFY(doc.id() > 0);


        QDate monday = QDate::currentDate().addDays(7);
        while (monday.dayOfWeek() != 1) {
            monday = monday.addDays(1);
        }
        const QDate friday = monday.addDays(4);
        const QSet<QDate> holidays = { monday.addDays(2) };

        const int created = repo.generateSlots(doc.id(), monday, friday, QTime(9, 0), QTime(10, 0), 30, holidays);

        QCOMPARE(created, 8);
        QCOMPARE(repo.getFreeSlots(doc.id()).size(), 8);


        QCOMPARE(repo.generateSlots(doc.id(), monday, friday, QTime(9, 0), QTime(10, 0), 30, holidays), 0);
    }

    void testBookAndCancelAppointment() {
        if (!m_dbReady) QSKIP(qPrintable(m_skipReason));

        DataRepository repo;
        QVERIFY(repo.loadFromFile(m_testConnStr));
        resetTestTables();

        Patient p = repo.addPatient("Иванова Мария Сергеевна", QDate(1995, 7, 10), "5544332211009988", "+79112223344");
        QVERIFY(p.id() > 0);

        Doctor doc = repo.addDoctor("Сидоров Сергей Сергеевич", "Хирург", "202");
        QVERIFY(doc.id() > 0);

        QDate slotDate = QDate::currentDate().addDays(1);
        while (slotDate.dayOfWeek() == 6 || slotDate.dayOfWeek() == 7) {
            slotDate = slotDate.addDays(1);
        }

        repo.generateSlots(doc.id(), slotDate, slotDate, QTime(10, 0), QTime(11, 0), 30);

        auto freeSlots = repo.getFreeSlots(doc.id());
        QCOMPARE(freeSlots.size(), 2);

        QVERIFY(repo.addAppointment(doc.id(), p.id(), freeSlots.first()));
        QCOMPARE(repo.getFreeSlots(doc.id()).size(), 1);


        QVERIFY(!repo.addAppointment(doc.id(), p.id(), freeSlots.first()));

        const int appId = repo.appointments().first().id();
        QVERIFY(repo.cancelAppointment(appId));
        QCOMPARE(repo.getFreeSlots(doc.id()).size(), 2);
        QCOMPARE(repo.appointments().first().status(), AppointmentStatus::Cancelled);
    }

    void testJsonSerializationAndGetters() {
        Patient p(10, "Орлов Дмитрий Иванович", QDate(1988, 4, 20), "9988776655443322", "+79991234567");
        QCOMPARE(p.id(), 10);
        QCOMPARE(p.fullName(), QString("Орлов Дмитрий Иванович"));
        QCOMPARE(p.birthDate(), QDate(1988, 4, 20));
        QCOMPARE(p.phone(), QString("+79991234567"));

        const QJsonObject pJson = p.toJson();
        const Patient pRestored = Patient::fromJson(pJson);
        QCOMPARE(pRestored.id(), p.id());
        QCOMPARE(pRestored.fullName(), p.fullName());

        Doctor d(5, "Белова Елена Викторовна", "Невролог", "305");
        QCOMPARE(d.id(), 5);
        QCOMPARE(d.fullName(), QString("Белова Елена Викторовна"));
        QCOMPARE(d.specialty(), QString("Невролог"));

        QDate futureDay = QDate::currentDate().addDays(2);
        while (futureDay.dayOfWeek() == 6 || futureDay.dayOfWeek() == 7) {
            futureDay = futureDay.addDays(1);
        }
        const QDateTime start(futureDay, QTime(11, 0));
        const QDateTime end = start.addSecs(30 * 60);
        TimeSlot slot(start, end);
        d.addSlot(slot);

        const QJsonObject dJson = d.toJson();
        const Doctor dRestored = Doctor::fromJson(dJson);
        QCOMPARE(dRestored.id(), 5);


        const QJsonObject sJson = slot.toJson();
        const TimeSlot sRestored = TimeSlot::fromJson(sJson);
        QCOMPARE(sRestored.start(), start);
        if (!m_dbReady) QSKIP(qPrintable(m_skipReason));
        DataRepository repo;
        QVERIFY(repo.loadFromFile(m_testConnStr));
        resetTestTables();
        Patient p2 = repo.addPatient("Тестов Иван Иванович", QDate(1990, 1, 1), "1112223334445556", "+79001111111");
        QVERIFY(p2.id() > 0);
        Doctor doc = repo.addDoctor(d.fullName(), d.specialty(), d.cabinet());
        QVERIFY(doc.id() > 0);
        repo.generateSlots(doc.id(), start.date(), start.date(), QTime(11, 0), QTime(12, 0), 30);
        QVERIFY(repo.addAppointment(doc.id(), p2.id(), slot));
        const Appointment app = repo.appointments().first();
        QCOMPARE(app.doctorId(), doc.id());
        QCOMPARE(app.patientId(), p2.id());
        const QJsonObject aJson = app.toJson();
        const Appointment aRestored = Appointment::fromJson(aJson);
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