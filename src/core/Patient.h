#pragma once
#include <QString>
#include <QDate>
#include <QJsonObject>

class Patient {
private:
    int m_id = 0;
    QString m_fullName;
    QDate m_birth;
    QString m_policy;
    QString m_phone;

public:
    Patient();
    Patient(int id, const QString& fullName, const QDate& birth, const QString& policy, const QString& phone);

    int id() const {return m_id;}
    void setId(int id)  {m_id = id;}
    QString fullName() const {return m_fullName;}
    QDate birthDate() const {return m_birth;}
    QString policy() const {return m_policy;}
    QString phone() const {return m_phone;}

    QJsonObject toJson() const;
    static Patient fromJson(const QJsonObject& o);

};