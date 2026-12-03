#include "core/Appointment.h"

Appointment::Appointment(int id, int patientId, int doctorId, const TimeSlot& slot, AppointmentStatus st)
    : m_id(id), m_patientId(patientId), m_doctorId(doctorId), m_slot(slot), m_status(st)
{}

QString Appointment::statusToString(AppointmentStatus s) {
    switch (s) {
    case AppointmentStatus::Planned: return "Запланирована";
    case AppointmentStatus::Done: return "Выполнена";
    case AppointmentStatus::Cancelled: return "Отменена";
    }

    return "Запланирована";
}

QJsonObject Appointment::toJson() const {
    QJsonObject o;
    o["id"] = m_id;
    o["patientId"] = m_patientId;
    o["doctorId"] = m_doctorId;
    o["slot"] = m_slot.toJson();
    o["status"] = statusToString(m_status);
    return o;
}

Appointment Appointment::fromJson(const QJsonObject& o) {
    AppointmentStatus st = AppointmentStatus::Planned;
    const QString s = o["status"].toString();

    if(s == "Выполнена") {
        st = AppointmentStatus::Done;
    }
    else if(s == "Отменена") {
        st = AppointmentStatus::Cancelled;
    }
    return Appointment(
        o["id"].toInt(),
        o["patientId"].toInt(),
        o["doctorId"].toInt(),
        TimeSlot::fromJson(o["slot"].toObject()),
        st
        );

}