#pragma once
#include <QString>
#include <QJsonObject>
#include "core/TimeSlot.h"

enum class AppointmentStatus {
    Planned,
    Done,
    Cancelled
};

class Appointment {
private:
    int m_id = 0;
    int m_patientId = 0;
    int m_doctorId = 0;
    TimeSlot m_slot;
    AppointmentStatus m_status = AppointmentStatus::Planned;


public:
    Appointment();
    Appointment(int id, int patientId, int doctorId, const TimeSlot& slot, AppointmentStatus st = AppointmentStatus::Planned);

    int id() const {return m_id;}
    int patientId() const {return m_patientId;}
    int doctorId() const {return m_doctorId;}
    TimeSlot getSlot() const {return m_slot;}
    AppointmentStatus status() const {return m_status;}
    void setStatus(AppointmentStatus s) {m_status = s;}

    QJsonObject toJson() const;
    static Appointment fromJson(const QJsonObject& o);
    static QString statusToString(AppointmentStatus s);

};