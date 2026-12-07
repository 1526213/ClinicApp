#pragma once
#include <QVector>
#include <QString>
#include <QDate>
#include <QTime>
#include <QSet>
#include <QSqlDatabase>
#include "core/Patient.h"
#include "core/Doctor.h"
#include "core/Appointment.h"


class DataRepository {

private:
    QSqlDatabase m_db;
    QString m_connectionName;

    void createTables();

public:
    DataRepository();
    ~DataRepository();

    bool loadFromFile(const QString& path);
    bool saveToFile(const QString& path) const;


    void addPatient(const Patient& p);
    Patient addPatient(const QString& fullName, const QDate& birth, const QString& policy, const QString& phone);
    void addDoctor(const Doctor& d);
    Doctor addDoctor(const QString& fullName, const QString& specialty, const QString& cabinet);
    bool addAppointment(int doctorId, int patientId, const TimeSlot& slot);
    bool cancelAppointment(int appointmentId);

    QVector<Patient> patients() const;
    QVector<Doctor> doctors() const;
    QVector<Appointment> appointments() const;

    std::optional<Patient> findPatient(int id) const;
    std::optional<Doctor> findDoctor(int id) const;
    std::optional<Appointment> findAppointment(int id) const;

    QVector<TimeSlot> getFreeSlots(int doctorId) const;
    int generateSlots(int doctorId, const QDate& fromDate, const QDate& toDate, const QTime& startTime, const QTime& endTime, int stepMinutes, const QSet<QDate>& holidays = {});



};