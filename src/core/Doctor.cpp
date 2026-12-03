#include "core/Doctor.h"
#include <QJsonArray>

Doctor::Doctor(int id, const QString& fullName, const QString& specialty, const QString& cabinet)
    : m_id(id), m_fullName(fullName), m_specialty(specialty) , m_cabinet(cabinet)
{}

QJsonObject Doctor::toJson() const {
    QJsonObject o;
    o["id"] = m_id;
    o["fullName"] = m_fullName;
    o["specialty"] = m_specialty;
    o["cabinet"] = m_cabinet;
    QJsonArray arr;
    for(const auto& s : m_slots) {
        arr.append(s.toJson());
    }
    o["slots"] = arr;
    return o;
}

Doctor Doctor::fromJson(const QJsonObject& o) {
    Doctor d(
        o["id"].toInt(),
        o["fullName"].toString(),
        o["specialty"].toString(),
        o["cabinet"].toString()
    );

    for(const auto& v : o["slots"].toArray())
        d.m_slots.push_back(TimeSlot::fromJson(v.toObject()));
    return d;
}