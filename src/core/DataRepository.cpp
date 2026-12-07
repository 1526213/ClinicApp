#include "core/DataRepository.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QFileInfo>
#include <QDir>
#include <QUuid>
#include <QDateTime>
#include <QDebug>

DataRepository::DataRepository() {
    m_connectionName = "ClinicConn_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

DataRepository::~DataRepository() {
    if(m_db.isOpen()) {
        m_db.close();
    }

    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool DataRepository::loadFromFile(const QString& path) {
    QFileInfo fi(path);
    if(!fi.path().isEmpty() && fi.path() != ".") {
        QDir().mkpath(fi.path());
    }

    m_db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_db.setDatabaseName(path);

    if(!m_db.open()) {
        qCritical() << "Ошибка открытия БД:" << m_db.lastError().text();
        return false;
    }

    createTables();
    return true;
}

bool DataRepository::saveToFile(const QString& path) const {
    Q_UNUSED(path);
    return m_db.isOpen();
}



void DataRepository::createTables() {
    QSqlQuery q(m_db);

    q.exec("CREATE TABLE IF NOT EXISTS patients ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT, "
           "full_name TEXT NOT NULL, "
           "birth_date TEXT, "
           "policy TEXT, "
           "phone TEXT)");

    q.exec("CREATE TABLE IF NOT EXISTS doctors ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT, "
           "full_name TEXT NOT NULL, "
           "specialty TEXT, "
           "cabinet TEXT)");

    q.exec("CREATE TABLE IF NOT EXISTS time_slots ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT, "
           "doctor_id INTEGER NOT NULL, "
           "start_dt TEXT NOT NULL, "
           "end_dt TEXT NOT NULL, "
           "is_booked INTEGER DEFAULT 0, "
           "UNIQUE(doctor_id, start_dt, end_dt), "
           "FOREIGN KEY(doctor_id) REFERENCES doctors(id))");

    q.exec("CREATE TABLE IF NOT EXISTS appointments ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT, "
           "patient_id INTEGER NOT NULL, "
           "doctor_id INTEGER NOT NULL, "
           "start_dt TEXT NOT NULL, "
           "end_dt TEXT NOT NULL, "
           "status INTEGER DEFAULT 0, "
           "FOREIGN KEY(patient_id) REFERENCES patients(id), "
           "FOREIGN KEY(doctor_id) REFERENCES doctors(id))");
}




void DataRepository::addPatient(const Patient& p) {
    QSqlQuery q(m_db);
    if (p.id() > 0) {
        q.prepare("INSERT OR REPLACE INTO patients (id, full_name, birth_date, policy, phone) "
                  "VALUES (:id, :name, :birth, :policy, :phone)");
        q.bindValue(":id", p.id());
    } else {
        q.prepare("INSERT INTO patients (full_name, birth_date, policy, phone) "
                  "VALUES (:name, :birth, :policy, :phone)");
    }
    q.bindValue(":name", p.fullName());
    q.bindValue(":birth", p.birthDate().toString(Qt::ISODate));
    q.bindValue(":policy", p.policy());
    q.bindValue(":phone", p.phone());
    q.exec();
}

Patient DataRepository::addPatient(const QString& fullName, const QDate& birth, const QString& policy, const QString& phone) {
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO patients (full_name, birth_date, policy, phone) "
              "VALUES (:name, :birth, :policy, :phone)");
    q.bindValue(":name", fullName);
    q.bindValue(":birth", birth.toString(Qt::ISODate));
    q.bindValue(":policy", policy);
    q.bindValue(":phone", phone);
    q.exec();

    int newId = q.lastInsertId().toInt();
    return Patient(newId, fullName, birth, policy, phone);
}

QVector<Patient> DataRepository::patients() const {
    QVector<Patient> list;
    QSqlQuery q("SELECT id, full_name, birth_date, policy, phone FROM patients", m_db);
    while (q.next()) {
        list.push_back(Patient(
            q.value(0).toInt(),
            q.value(1).toString(),
            QDate::fromString(q.value(2).toString(), Qt::ISODate),
            q.value(3).toString(),
            q.value(4).toString()
            ));
    }
    return list;
}

std::optional<Patient> DataRepository::findPatient(int id) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT id, full_name, birth_date, policy, phone FROM patients WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        return Patient(
            q.value(0).toInt(),
            q.value(1).toString(),
            QDate::fromString(q.value(2).toString(), Qt::ISODate),
            q.value(3).toString(),
            q.value(4).toString()
            );
    }
    return std::nullopt;
}

void DataRepository::addDoctor(const Doctor& d) {
    m_db.transaction();
    QSqlQuery q(m_db);
    int docId = d.id();

    if (docId > 0) {
        q.prepare("INSERT OR REPLACE INTO doctors (id, full_name, specialty, cabinet) "
                  "VALUES (:id, :name, :spec, :cab)");
        q.bindValue(":id", docId);
        q.bindValue(":name", d.fullName());
        q.bindValue(":spec", d.specialty());
        q.bindValue(":cab", d.cabinet());
    } else {
        q.prepare("INSERT INTO doctors (full_name, specialty, cabinet) "
                  "VALUES (:name, :spec, :cab)");
        q.bindValue(":name", d.fullName());
        q.bindValue(":spec", d.specialty());
        q.bindValue(":cab", d.cabinet());
    }

    if (!q.exec()) {
        qCritical() << "Ошибка вставки врача:" << q.lastError().text();
        m_db.rollback();
        return;
    }

    if (docId <= 0) {
        docId = q.lastInsertId().toInt();
    }

    for (const auto& s : d.getSlots()) {
        QSqlQuery sq(m_db);
        sq.prepare("INSERT OR IGNORE INTO time_slots (doctor_id, start_dt, end_dt, is_booked) "
                   "VALUES (:docId, :start, :end, :booked)");
        sq.bindValue(":docId", docId);
        sq.bindValue(":start", s.start().toString(Qt::ISODate));
        sq.bindValue(":end", s.end().toString(Qt::ISODate));
        sq.bindValue(":booked", s.isBooked() ? 1 : 0);
        if (!sq.exec()) {
            qCritical() << "Ошибка вставки слота:" << sq.lastError().text();
        }
    }
    m_db.commit();
}

Doctor DataRepository::addDoctor(const QString& fullName, const QString& specialty, const QString& cabinet) {

    QSqlQuery q(m_db);
    q.prepare("INSERT INTO doctors (full_name, specialty, cabinet) "
              "VALUES (:name, :spec, :cab)");
    q.bindValue(":name", fullName);
    q.bindValue(":spec", specialty);
    q.bindValue(":cab", cabinet);
    q.exec();

    int newId = q.lastInsertId().toInt();
    return Doctor(newId, fullName, specialty, cabinet);
}


QVector<Doctor> DataRepository::doctors() const {
    QVector<Doctor> list;
    QSqlQuery q("SELECT id, full_name, specialty, cabinet FROM doctors", m_db);
    while (q.next()) {
        int docId = q.value(0).toInt();
        Doctor d(docId, q.value(1).toString(), q.value(2).toString(), q.value(3).toString());

        QSqlQuery sq(m_db);
        sq.prepare("SELECT start_dt, end_dt, is_booked FROM time_slots WHERE doctor_id = :docId");
        sq.bindValue(":docId", docId);
        if (sq.exec()) {
            while (sq.next()) {
                TimeSlot ts(
                    QDateTime::fromString(sq.value(0).toString(), Qt::ISODate),
                    QDateTime::fromString(sq.value(1).toString(), Qt::ISODate)
                    );
                ts.setBooked(sq.value(2).toInt() != 0);
                d.addSlot(ts);
            }
        }
        list.push_back(d);
    }
    return list;
}

std::optional<Doctor> DataRepository::findDoctor(int id) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT id, full_name, specialty, cabinet FROM doctors WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        Doctor d(q.value(0).toInt(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString());

        QSqlQuery sq(m_db);
        sq.prepare("SELECT start_dt, end_dt, is_booked FROM time_slots WHERE doctor_id = :docId");
        sq.bindValue(":docId", id);
        if (sq.exec()) {
            while (sq.next()) {
                TimeSlot ts(
                    QDateTime::fromString(sq.value(0).toString(), Qt::ISODate),
                    QDateTime::fromString(sq.value(1).toString(), Qt::ISODate)
                    );
                ts.setBooked(sq.value(2).toInt() != 0);
                d.addSlot(ts);
            }
        }
        return d;
    }
    return std::nullopt;
}

int DataRepository::generateSlots(int doctorId, const QDate& fromDate, const QDate& toDate,
                                  const QTime& startTime, const QTime& endTime, int stepMinutes,
                                  const QSet<QDate>& holidays)
{
    if (!findDoctor(doctorId) || !fromDate.isValid() || !toDate.isValid() || fromDate > toDate || stepMinutes <= 0) {
        return 0;
    }

    int createdCount = 0;
    m_db.transaction();

    QSqlQuery q(m_db);
    q.prepare("INSERT OR IGNORE INTO time_slots (doctor_id, start_dt, end_dt, is_booked) "
              "VALUES (:docId, :start, :end, 0)");

    for (QDate d = fromDate; d <= toDate; d = d.addDays(1)) {

        if (d.dayOfWeek() == 6 || d.dayOfWeek() == 7 || holidays.contains(d)) {
            continue;
        }

        QTime cur = startTime;
        while (cur.addSecs(stepMinutes * 60) <= endTime) {
            QDateTime slotStart(d, cur);
            QDateTime slotEnd(d, cur.addSecs(stepMinutes * 60));

            q.bindValue(":docId", doctorId);
            q.bindValue(":start", slotStart.toString(Qt::ISODate));
            q.bindValue(":end", slotEnd.toString(Qt::ISODate));

            if (q.exec() && q.numRowsAffected() > 0) {
                createdCount++;
            }
            cur = cur.addSecs(stepMinutes * 60);
        }
    }

    m_db.commit();
    return createdCount;
}


QVector<TimeSlot> DataRepository::getFreeSlots(int doctorId) const {
    QVector<TimeSlot> result;
    QSqlQuery q(m_db);
    q.prepare("SELECT start_dt, end_dt FROM time_slots WHERE doctor_id = :docId AND is_booked = 0");
    q.bindValue(":docId", doctorId);
    if (q.exec()) {
        while (q.next()) {
            TimeSlot ts(
                QDateTime::fromString(q.value(0).toString(), Qt::ISODate),
                QDateTime::fromString(q.value(1).toString(), Qt::ISODate)
                );
            ts.setBooked(false);
            result.push_back(ts);
        }
    }
    return result;
}
bool DataRepository::addAppointment(int doctorId, int patientId, const TimeSlot& slot) {
    if (!findDoctor(doctorId) || !findPatient(patientId)) {
        return false;
    }
    m_db.transaction();
    QSqlQuery updateSlot(m_db);
    updateSlot.prepare("UPDATE time_slots SET is_booked = 1 "
                       "WHERE doctor_id = :docId AND start_dt = :start AND end_dt = :end AND is_booked = 0");
    updateSlot.bindValue(":docId", doctorId);
    updateSlot.bindValue(":start", slot.start().toString(Qt::ISODate));
    updateSlot.bindValue(":end", slot.end().toString(Qt::ISODate));
    if (!updateSlot.exec() || updateSlot.numRowsAffected() == 0) {
        m_db.rollback();
        return false;
    }
    QSqlQuery insertApp(m_db);
    insertApp.prepare("INSERT INTO appointments (patient_id, doctor_id, start_dt, end_dt, status) "
                      "VALUES (:patId, :docId, :start, :end, 0)");
    insertApp.bindValue(":patId", patientId);
    insertApp.bindValue(":docId", doctorId);
    insertApp.bindValue(":start", slot.start().toString(Qt::ISODate));
    insertApp.bindValue(":end", slot.end().toString(Qt::ISODate));
    if (!insertApp.exec()) {
        m_db.rollback();
        return false;
    }
    return m_db.commit();
}
bool DataRepository::cancelAppointment(int appointmentId) {
    auto appOpt = findAppointment(appointmentId);
    if (!appOpt || appOpt->status() == AppointmentStatus::Cancelled) {
        return false;
    }
    m_db.transaction();
    QSqlQuery updateApp(m_db);
    updateApp.prepare("UPDATE appointments SET status = :status WHERE id = :id");
    updateApp.bindValue(":status", static_cast<int>(AppointmentStatus::Cancelled));
    updateApp.bindValue(":id", appointmentId);
    if (!updateApp.exec()) {
        m_db.rollback();
        return false;
    }
    QSqlQuery updateSlot(m_db);
    updateSlot.prepare("UPDATE time_slots SET is_booked = 0 "
                       "WHERE doctor_id = :docId AND start_dt = :start AND end_dt = :end");
    updateSlot.bindValue(":docId", appOpt->doctorId());
    updateSlot.bindValue(":start", appOpt->getSlot().start().toString(Qt::ISODate));
    updateSlot.bindValue(":end", appOpt->getSlot().end().toString(Qt::ISODate));
    updateSlot.exec();
    return m_db.commit();
}
QVector<Appointment> DataRepository::appointments() const {
    QVector<Appointment> list;
    QSqlQuery q("SELECT id, patient_id, doctor_id, start_dt, end_dt, status FROM appointments", m_db);
    while (q.next()) {
        TimeSlot slot(
            QDateTime::fromString(q.value(3).toString(), Qt::ISODate),
            QDateTime::fromString(q.value(4).toString(), Qt::ISODate)
            );
        Appointment app(q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), slot);
        app.setStatus(static_cast<AppointmentStatus>(q.value(5).toInt()));
        list.push_back(app);
    }
    return list;
}

std::optional<Appointment> DataRepository::findAppointment(int id) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT id, patient_id, doctor_id, start_dt, end_dt, status FROM appointments WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        TimeSlot slot(
            QDateTime::fromString(q.value(3).toString(), Qt::ISODate),
            QDateTime::fromString(q.value(4).toString(), Qt::ISODate)
            );
        Appointment app(q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), slot);
        app.setStatus(static_cast<AppointmentStatus>(q.value(5).toInt()));
        return app;
    }
    return std::nullopt;
}
































