#pragma once
#include <QDateTime>
#include <QJsonObject>

class TimeSlot {
private:
    QDateTime m_start;
    QDateTime m_end;
    bool m_booked = false;
public:
    TimeSlot() = default;
    TimeSlot(const QDateTime& start, const QDateTime& end);

    QDateTime start() const {return m_start;}
    QDateTime end() const {return m_end;}
    bool isBooked() const {return m_booked;}
    void setBooked(bool b) {m_booked = b;}

    QJsonObject toJson() const;
    static TimeSlot fromJson(const QJsonObject& o);

    bool operator==(const TimeSlot& other) const;

};