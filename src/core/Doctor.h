#pragma once
#include <QString>
#include <QJsonObject>
#include <QVector>
#include "core/TimeSlot.h"


class Doctor {
private:
    int m_id = 0;
    QString m_fullName;
    QString m_specialty;
    QString m_cabinet;
    QVector<TimeSlot> m_slots;
public:
    Doctor();
    Doctor(int id, const QString& fullName, const QString& specialty, const QString& cabinet);

    int id() const {return m_id;}
    void setId(int id) {m_id = id;}
    QString fullName() const {return m_fullName;}
    QString specialty() const {return m_specialty;}
    QString cabinet() const {return m_cabinet;}

    QVector<TimeSlot>& getSlots() {return m_slots;}
    const QVector<TimeSlot>& getSlots() const {return m_slots;}
    void addSlot(const TimeSlot& s) {m_slots.push_back(s);}

    QJsonObject toJson() const;
    static Doctor fromJson(const QJsonObject& o);



};