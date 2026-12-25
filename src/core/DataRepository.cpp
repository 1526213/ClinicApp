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

    m_db = QSqlDatabase::addDatabase("QPSQL", m_connectionName);

    QString host = "127.0.0.1";
    int port = 5432;
    QString dbName = "clinic_db";
    QString user = "postgres";
    QString password = "postgres";

    for (const QString& part : path.split(';', Qt::SkipEmptyParts)) {
        const int eq = part.indexOf('=');
        if (eq <= 0) continue;
        const QString k = part.left(eq).trimmed();
        const QString v = part.mid(eq + 1).trimmed();
        if (k == "host") host = v;
        else if (k == "port") port = v.toInt();
        else if (k == "dbname") dbName = v;
        else if (k == "user") user = v;
        else if (k == "password") password = v;
    }

    m_db.setHostName(host);
    m_db.setPort(port);
    m_db.setDatabaseName(dbName);
    m_db.setUserName(user);
    m_db.setPassword(password);

    if (!m_db.open()) {
        qCritical() << "Ошибка открытия PostgreSQL:" << m_db.lastError().text();
        return false;
    }

    const int addedSlots = generateSlotsForWeek(7, 30);
    if (addedSlots >= 0) {
        qInfo() << "Автогенерация слотов (7 дн.): добавлено" << addedSlots;
    } else {
        qWarning() << "Автогенерация слотов завершилась с ошибкой";
    }

    return true;
}

int DataRepository::generateSlotsForWeek(int daysAhead, int stepMinutes) {
    if (!m_db.isOpen()) {
        return -1;
    }

    QSqlQuery q(m_db);
    q.prepare("SELECT public.generate_slots_for_week(:days, :step)");
    q.bindValue(":days", daysAhead);
    q.bindValue(":step", stepMinutes);

    if (!q.exec() || !q.next()) {
        qWarning() << "generateSlotsForWeek error:" << q.lastError().text();
        return -1;
    }

    return q.value(0).toInt();
}

bool DataRepository::saveToFile(const QString& path) const {
    Q_UNUSED(path);
    return m_db.isOpen();
}


void DataRepository::addPatient(const Patient& p) {
    const QString name = p.fullName().trimmed();
    const QString policy = p.policy().trimmed();
    const QString phone = p.phone().trimmed();

    bool policyOk = (policy.size() == 16);
    for (QChar ch : policy) {
        if (!ch.isDigit()) {
            policyOk = false;
            break;
        }
    }

    if (name.isEmpty() || !p.birthDate().isValid() || p.birthDate() > QDate::currentDate() ||
        !policyOk || phone.isEmpty()) {
        qWarning() << "Некорректные данные пациента";
        return;
    }

    QSqlQuery q(m_db);
    if (p.id() > 0) {
        q.prepare("INSERT INTO patients (id, full_name, birth_date, policy, phone) "
                  "VALUES (:id, :name, :birth, :policy, :phone) "
                  "ON CONFLICT (id) DO UPDATE SET "
                  "full_name = EXCLUDED.full_name, "
                  "birth_date = EXCLUDED.birth_date, "
                  "policy = EXCLUDED.policy, "
                  "phone = EXCLUDED.phone");
        q.bindValue(":id", p.id());
    } else {
        q.prepare("INSERT INTO patients (full_name, birth_date, policy, phone) "
                  "VALUES (:name, :birth, :policy, :phone)");
    }
    q.bindValue(":name", name);
    q.bindValue(":birth", p.birthDate());
    q.bindValue(":policy", policy);
    q.bindValue(":phone", phone);
    if (!q.exec()) {
        qCritical() << "Ошибка сохранения пациента:" << q.lastError().text();
    }
}

Patient DataRepository::addPatient(const QString& fullName,
                                   const QDate& birth,
                                   const QString& policy,
                                   const QString& phone) {
    const QString name = fullName.simplified();
    const QString pol = policy.trimmed();
    const QString ph = phone.trimmed();

    bool policyOk = (pol.size() == 16);
    for (QChar ch : pol) {
        if (!ch.isDigit()) {
            policyOk = false;
            break;
        }
    }

    if (name.isEmpty() || !birth.isValid() || birth > QDate::currentDate() ||
        !policyOk || ph.isEmpty() || !m_db.isOpen()) {
        return Patient(-1, QString(), QDate(), QString(), QString());
    }

    QSqlQuery checkQ(m_db);
    checkQ.prepare(
        "SELECT 1 FROM public.patients "
        "WHERE regexp_replace(policy, '\\D', '', 'g') = :policy "
        "   OR ( "
        "       lower(regexp_replace(btrim(full_name), '\\s+', ' ', 'g')) = "
        "       lower(regexp_replace(btrim(:name), '\\s+', ' ', 'g')) "
        "       AND birth_date = :birth "
        "   ) "
        "LIMIT 1"
        );
    checkQ.bindValue(":policy", pol);
    checkQ.bindValue(":name", name);
    checkQ.bindValue(":birth", birth);

    if (checkQ.exec() && checkQ.next()) {
        qInfo() << "Дубликат пациента отклонён до INSERT (полис ОМС или ФИО + дата рождения):" << pol << name;
        return Patient(-1, QString(), QDate(), QString(), QString());
    }

    QSqlQuery q(m_db);
    q.prepare(
        "INSERT INTO public.patients (full_name, birth_date, policy, phone) "
        "VALUES (:name, :birth, :policy, :phone) "
        "ON CONFLICT DO NOTHING "
        "RETURNING id"
        );
    q.bindValue(":name", name);
    q.bindValue(":birth", birth);
    q.bindValue(":policy", pol);
    q.bindValue(":phone", ph);

    if (!q.exec()) {
        const QSqlError err = q.lastError();
        const QString combined = err.nativeErrorCode() + " " + err.databaseText() + " " + err.driverText();
        if (combined.contains("23505") || combined.contains("duplicate key", Qt::CaseInsensitive)) {
            qInfo() << "Дубликат пациента отклонён индексом БД:" << pol << name;
            return Patient(-1, QString(), QDate(), QString(), QString());
        }
        qCritical() << "Ошибка добавления пациента:" << err.text();
        return Patient(-1, QString(), QDate(), QString(), QString());
    }

    if (!q.next()) {
        qInfo() << "Дубликат пациента отклонён через ON CONFLICT DO NOTHING:" << pol << name;
        return Patient(-1, QString(), QDate(), QString(), QString());
    }

    return Patient(q.value(0).toInt(), name, birth, pol, ph);
}

QVector<Patient> DataRepository::patients() const {
    QVector<Patient> list;
    QSqlQuery q("SELECT id, full_name, birth_date, policy, phone FROM patients ORDER BY id", m_db);
    while (q.next()) {
        list.push_back(Patient(
            q.value(0).toInt(),
            q.value(1).toString(),
            q.value(2).toDate(),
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
            q.value(2).toDate(),
            q.value(3).toString(),
            q.value(4).toString()
            );
    }
    return std::nullopt;
}

bool DataRepository::doctorExists(const QString& fullName,
                                  const QString& specialty,
                                  const QString& cabinet) const {
    if (!m_db.isOpen()) return false;

    QSqlQuery q(m_db);
    q.prepare(R"(
        SELECT 1
        FROM public.doctors
        WHERE lower(regexp_replace(btrim(full_name), '\s+', ' ', 'g')) =
              lower(regexp_replace(btrim(:full_name), '\s+', ' ', 'g'))
          AND lower(btrim(specialty)) = lower(btrim(:specialty))
          AND lower(btrim(cabinet)) = lower(btrim(:cabinet))
        LIMIT 1
    )");
    q.bindValue(":full_name", fullName);
    q.bindValue(":specialty", specialty);
    q.bindValue(":cabinet", cabinet);
    return q.exec() && q.next();
}



namespace {
QString normalizeDoctorKeyPart(const QString& raw) {
    QString s = raw.simplified().toLower();
    s.replace(QChar(u'ё'), QChar(u'е'));
    return s;
}
}

void DataRepository::addDoctor(const Doctor& d) {
    const QString name = d.fullName().simplified();
    const QString spec = d.specialty().trimmed();
    const QString cab = d.cabinet().trimmed();
    if (name.isEmpty() || spec.isEmpty() || cab.isEmpty()) {
        qWarning() << "Некорректные данные врача";
        return;
    }
    if (!m_db.isOpen() || !m_db.transaction()) {
        qWarning() << "Не удалось открыть транзакцию для добавления врача";
        return;
    }

    QSqlQuery q(m_db);
    int docId = d.id();

    if (docId > 0) {
        q.prepare(
            "INSERT INTO public.doctors (id, full_name, specialty, cabinet) "
            "VALUES (:id, :name, :spec, :cab) "
            "ON CONFLICT (id) DO UPDATE SET "
            "full_name = EXCLUDED.full_name, "
            "specialty = EXCLUDED.specialty, "
            "cabinet = EXCLUDED.cabinet "
            "RETURNING id"
            );
        q.bindValue(":id", docId);
    } else {

        QSqlQuery findQ(m_db);
        findQ.prepare(
            "SELECT id FROM public.doctors "
            "WHERE lower(regexp_replace(btrim(full_name), '\\s+', ' ', 'g')) = :nameKey "
            "  AND lower(regexp_replace(btrim(specialty), '\\s+', ' ', 'g')) = :specKey "
            "  AND lower(regexp_replace(btrim(cabinet), '\\s+', ' ', 'g')) = :cabKey "
            "LIMIT 1"
            );
        findQ.bindValue(":nameKey", normalizeDoctorKeyPart(name));
        findQ.bindValue(":specKey", normalizeDoctorKeyPart(spec));
        findQ.bindValue(":cabKey", normalizeDoctorKeyPart(cab));

        if (findQ.exec() && findQ.next()) {
            docId = findQ.value(0).toInt();
        } else {
            q.prepare(
                "INSERT INTO public.doctors (full_name, specialty, cabinet) "
                "VALUES (:name, :spec, :cab) "
                "ON CONFLICT (lower(regexp_replace(btrim(full_name), '\\s+', ' ', 'g')), "
                "             lower(btrim(specialty)), "
                "             lower(btrim(cabinet))) "
                "DO NOTHING "
                "RETURNING id"
                );
        }
    }

    if (docId <= 0) {
        q.bindValue(":name", name);
        q.bindValue(":spec", spec);
        q.bindValue(":cab", cab);

        if (!q.exec()) {
            qCritical() << "Ошибка вставки врача:" << q.lastError().text();
            m_db.rollback();
            return;
        }
        if (!q.next()) {

            m_db.rollback();
            return;
        }
        docId = q.value(0).toInt();
    }

    for (const auto& s : d.getSlots()) {
        if (!s.start().isValid() || !s.end().isValid() || s.start() >= s.end()) {
            continue;
        }
        QSqlQuery sq(m_db);
        sq.prepare(
            "INSERT INTO public.time_slots (doctor_id, start_dt, end_dt, is_booked) "
            "VALUES (:docId, :start, :end, :booked) "
            "ON CONFLICT (doctor_id, start_dt, end_dt) DO NOTHING"
            );
        sq.bindValue(":docId", docId);
        sq.bindValue(":start", s.start().toUTC());
        sq.bindValue(":end", s.end().toUTC());
        sq.bindValue(":booked", s.isBooked());
        if (!sq.exec()) {
            qCritical() << "Ошибка вставки слота:" << sq.lastError().text();
            m_db.rollback();
            return;
        }
    }

    if (!m_db.commit()) {
        qCritical() << "Ошибка коммита транзакции врача:" << m_db.lastError().text();
        m_db.rollback();
    }
}

Doctor DataRepository::addDoctor(const QString& fullName, const QString& specialty, const QString& cabinet) {
    const QString name = fullName.simplified();
    const QString spec = specialty.trimmed();
    const QString cab = cabinet.trimmed();
    if (name.isEmpty() || spec.isEmpty() || cab.isEmpty() || !m_db.isOpen()) {
        return Doctor(-1, QString(), QString(), QString());
    }

    if (doctorExists(name, spec, cab)) {
        qInfo() << "Дубликат врача отклонён до INSERT:" << name << spec << cab;
        return Doctor(-1, QString(), QString(), QString());
    }

    QSqlQuery q(m_db);
    q.prepare(
        "INSERT INTO public.doctors (full_name, specialty, cabinet) "
        "VALUES (:name, :spec, :cab) RETURNING id"
        );
    q.bindValue(":name", name);
    q.bindValue(":spec", spec);
    q.bindValue(":cab", cab);

    if (!q.exec()) {
        const QSqlError err = q.lastError();
        const QString combined = err.nativeErrorCode() + " " + err.databaseText() + " " + err.driverText();
        if (combined.contains("23505") || combined.contains("duplicate key", Qt::CaseInsensitive) ||
            combined.contains("uq_doctors_name_spec_cab", Qt::CaseInsensitive)) {
            qInfo() << "Дубликат врача отклонён индексом БД:" << name << spec << cab;
            return Doctor(-1, QString(), QString(), QString());
        }
        qCritical() << "Ошибка добавления врача:" << err.text();
        return Doctor(-1, QString(), QString(), QString());
    }

    if (!q.next()) {
        return Doctor(-1, QString(), QString(), QString());
    }
    return Doctor(q.value(0).toInt(), name, spec, cab);
}

QVector<Doctor> DataRepository::doctors() const {
    QVector<Doctor> list;
    QSqlQuery q("SELECT id, full_name, specialty, cabinet FROM doctors ORDER BY id", m_db);
    while (q.next()) {
        const int docId = q.value(0).toInt();
        Doctor d(docId, q.value(1).toString(), q.value(2).toString(), q.value(3).toString());

        QSqlQuery sq(m_db);
        sq.prepare("SELECT start_dt, end_dt, is_booked FROM time_slots "
                   "WHERE doctor_id = :docId ORDER BY start_dt ASC");
        sq.bindValue(":docId", docId);
        if (sq.exec()) {
            while (sq.next()) {
                TimeSlot ts(sq.value(0).toDateTime(), sq.value(1).toDateTime());
                ts.setBooked(sq.value(2).toBool());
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
        sq.prepare("SELECT start_dt, end_dt, is_booked FROM time_slots "
                   "WHERE doctor_id = :docId ORDER BY start_dt ASC");
        sq.bindValue(":docId", id);
        if (sq.exec()) {
            while (sq.next()) {
                TimeSlot ts(sq.value(0).toDateTime(), sq.value(1).toDateTime());
                ts.setBooked(sq.value(2).toBool());
                d.addSlot(ts);
            }
        }
        return d;
    }
    return std::nullopt;
}



QVector<TimeSlot> DataRepository::getFreeSlots(int doctorId) const {
    QVector<TimeSlot> result;
    if (!m_db.isOpen() || doctorId <= 0) {
        return result;
    }

    QSqlQuery q(m_db);
    q.prepare(
        "SELECT start_dt, end_dt FROM public.time_slots "
        "WHERE doctor_id = :docId "
        "  AND is_booked = FALSE "
        "  AND is_closed = FALSE "
        "  AND start_dt >= NOW() "
        "  AND end_dt > NOW() "
        "ORDER BY start_dt ASC"
        );
    q.bindValue(":docId", doctorId);
    if (q.exec()) {
        while (q.next()) {
            TimeSlot ts(q.value(0).toDateTime(), q.value(1).toDateTime());
            ts.setBooked(false);
            result.push_back(ts);
        }
    }
    return result;
}

bool DataRepository::addAppointment(int doctorId, int patientId, const TimeSlot& slot) {
    if (!slot.start().isValid() || !slot.end().isValid() || slot.start() >= slot.end() ||
        slot.start() < QDateTime::currentDateTime()) {
        return false;
    }

    if (!findDoctor(doctorId) || !findPatient(patientId) || !m_db.transaction()) {
        return false;
    }

    QSqlQuery updateSlot(m_db);
    updateSlot.prepare("UPDATE time_slots SET is_booked = TRUE "
                       "WHERE doctor_id = :docId AND start_dt = :start AND end_dt = :end "
                       "AND is_booked = FALSE AND start_dt >= NOW()");
    updateSlot.bindValue(":docId", doctorId);
    updateSlot.bindValue(":start", slot.start().toUTC());
    updateSlot.bindValue(":end", slot.end().toUTC());
    if (!updateSlot.exec() || updateSlot.numRowsAffected() == 0) {
        m_db.rollback();
        return false;
    }

    QSqlQuery insertApp(m_db);
    insertApp.prepare("INSERT INTO appointments (patient_id, doctor_id, start_dt, end_dt, status) "
                      "VALUES (:patId, :docId, :start, :end, 0)");
    insertApp.bindValue(":patId", patientId);
    insertApp.bindValue(":docId", doctorId);
    insertApp.bindValue(":start", slot.start().toUTC());
    insertApp.bindValue(":end", slot.end().toUTC());
    if (!insertApp.exec()) {
        m_db.rollback();
        return false;
    }
    return m_db.commit();
}

bool DataRepository::cancelAppointment(int appointmentId) {
    const auto appOpt = findAppointment(appointmentId);
    if (!appOpt || appOpt->status() == AppointmentStatus::Cancelled || !m_db.transaction()) {
        return false;
    }

    QSqlQuery updateApp(m_db);
    updateApp.prepare("UPDATE appointments SET status = :status WHERE id = :id");
    updateApp.bindValue(":status", static_cast<int>(AppointmentStatus::Cancelled));
    updateApp.bindValue(":id", appointmentId);
    if (!updateApp.exec()) {
        m_db.rollback();
        return false;
    }

    QSqlQuery updateSlot(m_db);
    updateSlot.prepare("UPDATE time_slots SET is_booked = FALSE "
                       "WHERE doctor_id = :docId AND start_dt = :start AND end_dt = :end");
    updateSlot.bindValue(":docId", appOpt->doctorId());
    updateSlot.bindValue(":start", appOpt->getSlot().start().toUTC());
    updateSlot.bindValue(":end", appOpt->getSlot().end().toUTC());
    if (!updateSlot.exec()) {
        m_db.rollback();
        return false;
    }
    return m_db.commit();
}

QVector<Appointment> DataRepository::appointments() const {
    if (m_db.isOpen()) {
        QSqlQuery autoComplete(m_db);
        autoComplete.exec(
            "UPDATE public.appointments "
            "SET status = 1 "
            "WHERE end_dt < NOW() AND status = 0"
            );
    }

    QVector<Appointment> list;
    QSqlQuery q("SELECT id, patient_id, doctor_id, start_dt, end_dt, status "
                "FROM appointments ORDER BY start_dt DESC", m_db);
    while (q.next()) {
        TimeSlot slot(q.value(3).toDateTime(), q.value(4).toDateTime());
        Appointment app(q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), slot);
        app.setStatus(static_cast<AppointmentStatus>(q.value(5).toInt()));
        list.push_back(app);
    }
    return list;
}

std::optional<Appointment> DataRepository::findAppointment(int id) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT id, patient_id, doctor_id, start_dt, end_dt, status "
              "FROM appointments WHERE id = :id");
    q.bindValue(":id", id);
    if (q.exec() && q.next()) {
        TimeSlot slot(q.value(3).toDateTime(), q.value(4).toDateTime());
        Appointment app(q.value(0).toInt(), q.value(1).toInt(), q.value(2).toInt(), slot);
        app.setStatus(static_cast<AppointmentStatus>(q.value(5).toInt()));
        return app;
    }
    return std::nullopt;
}

QStringList DataRepository::specialties() const {
    QStringList result;
    if (!m_db.isOpen()) {
        return result;
    }

    QSqlQuery query(m_db);
    if (!query.exec("SELECT name FROM public.specialties ORDER BY name ASC")) {
        return result;
    }

    while (query.next()) {
        const QString name = query.value(0).toString().trimmed();
        if (!name.isEmpty()) {
            result.append(name);
        }
    }
    return result;
}

QStringList DataRepository::cabinets() const {
    QStringList result;
    if (!m_db.isOpen()) {
        return result;
    }

    QSqlQuery query(m_db);
    if (!query.exec("SELECT code FROM public.cabinets ORDER BY code ASC")) {
        return result;
    }

    while (query.next()) {
        const QString code = query.value(0).toString().trimmed();
        if (!code.isEmpty()) {
            result.append(code);
        }
    }
    return result;
}

bool DataRepository::hasSpecialty(const QString& specialty) const {
    const QString target = specialty.trimmed();
    if (target.isEmpty() || !m_db.isOpen()) {
        return false;
    }

    QSqlQuery query(m_db);
    query.prepare("SELECT 1 FROM public.specialties WHERE name = :name LIMIT 1");
    query.bindValue(":name", target);
    if (!query.exec()) {
        return false;
    }
    return query.next();
}

bool DataRepository::hasCabinet(const QString& cabinet) const {
    const QString target = cabinet.trimmed();
    if (target.isEmpty() || !m_db.isOpen()) {
        return false;
    }

    QSqlQuery query(m_db);
    query.prepare("SELECT 1 FROM public.cabinets WHERE code = :code LIMIT 1");
    query.bindValue(":code", target);
    if (!query.exec()) {
        return false;
    }
    return query.next();
}


bool DataRepository::patientExists(const QString& policy,
                                   const QString& fullName,
                                   const QDate& birth) const {
    if (!m_db.isOpen()) return false;

    QSqlQuery q(m_db);
    q.prepare(R"(
        SELECT 1
        FROM public.patients
        WHERE btrim(policy) = btrim(:policy)
           OR (
               lower(regexp_replace(btrim(full_name), '\s+', ' ', 'g')) =
               lower(regexp_replace(btrim(:full_name), '\s+', ' ', 'g'))
               AND birth_date = :birth
           )
        LIMIT 1
    )");
    q.bindValue(":policy", policy);
    q.bindValue(":full_name", fullName);
    q.bindValue(":birth", birth);
    return q.exec() && q.next();
}


bool DataRepository::completeAppointment(int appointmentId) {
    const auto appOpt = findAppointment(appointmentId);

    if (!appOpt || static_cast<int>(appOpt->status()) != 0 || !m_db.transaction()) {
        return false;
    }

    QSqlQuery updateApp(m_db);
    updateApp.prepare("UPDATE public.appointments SET status = 1 WHERE id = :id");
    updateApp.bindValue(":id", appointmentId);
    if (!updateApp.exec()) {
        m_db.rollback();
        return false;
    }
    return m_db.commit();
}

bool DataRepository::syncHolidays(const QSet<QDate>& holidays) {
    if (!m_db.isOpen() || holidays.isEmpty()) {
        return false;
    }

    if (!m_db.transaction()) {
        return false;
    }

    QSqlQuery q(m_db);
    q.prepare("INSERT INTO public.holidays (holiday_date) VALUES (:d) ON CONFLICT DO NOTHING");

    for (const QDate& date : holidays) {
        if (!date.isValid()) continue;
        q.bindValue(":d", date);
        if (!q.exec()) {
            m_db.rollback();
            return false;
        }
    }


    QSqlQuery cleanSlots(m_db);
    cleanSlots.exec(
        "DELETE FROM public.time_slots "
        "WHERE is_booked = FALSE "
        "  AND (start_dt AT TIME ZONE 'Europe/Moscow')::date IN (SELECT holiday_date FROM public.holidays)"
        );

    return m_db.commit();
}

int DataRepository::generateSlots(int doctorId,
                                  const QDate& fromDate,
                                  const QDate& toDate,
                                  const QTime& startTime,
                                  const QTime& endTime,
                                  int stepMinutes,
                                  const QSet<QDate>& holidays) {
    if (doctorId <= 0 || !fromDate.isValid() || !toDate.isValid() || fromDate > toDate ||
        !startTime.isValid() || !endTime.isValid() || startTime >= endTime || stepMinutes <= 0) {
        return 0;
    }

    int created = 0;

    for (QDate d = fromDate; d <= toDate; d = d.addDays(1)) {
        const int dayOfWeek = d.dayOfWeek();
        if (dayOfWeek == 6 || dayOfWeek == 7 || holidays.contains(d)) {
            continue;
        }

        QDateTime curStart(d, startTime);
        const QDateTime dayEnd(d, endTime);

        while (curStart.addSecs(stepMinutes * 60) <= dayEnd) {
            const QDateTime curEnd = curStart.addSecs(stepMinutes * 60);

            if (m_db.isOpen()) {
                QSqlQuery sq(m_db);
                sq.prepare(
                    "INSERT INTO public.time_slots (doctor_id, start_dt, end_dt, is_booked) "
                    "VALUES (:docId, :start, :end, FALSE) "
                    "ON CONFLICT (doctor_id, start_dt, end_dt) DO NOTHING"
                    );
                sq.bindValue(":docId", doctorId);
                sq.bindValue(":start", curStart.toUTC());
                sq.bindValue(":end", curEnd.toUTC());
                if (sq.exec() && sq.numRowsAffected() > 0) {
                    ++created;
                }
            } else {
                ++created;
            }

            curStart = curEnd;
        }
    }

    return created;
}


























