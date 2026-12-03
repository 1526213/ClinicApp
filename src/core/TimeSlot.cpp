#include "core/TimeSlot.h"

TimeSlot::TimeSlot(const QDateTime& start, const QDateTime& end) : m_start(start), m_end(end){}

QJsonObject TimeSlot::toJson() const {
    QJsonObject o;
    o["start"] = m_start.toString(Qt::ISODate);
    o["end"] = m_end.toString(Qt::ISODate);
    o["isBooked"] = m_booked;
    return o;
}

TimeSlot TimeSlot::fromJson(const QJsonObject& o) {
    TimeSlot s;
    s.m_start = QDateTime::fromString(o["start"].toString(), Qt::ISODate);
    s.m_end = QDateTime::fromString(o["end"].toString(), Qt::ISODate);
    s.m_booked = o["isBooked"].toBool();
    return s;
}

bool TimeSlot::operator==(const TimeSlot& other) const {
    return m_start == other.m_start && m_end == other.m_end;
}