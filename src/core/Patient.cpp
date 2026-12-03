#include "core/Patient.h"

Patient::Patient(int id, const QString& fullName, const QDate& birth, const QString& policy, const QString& phone)
    : m_id(id), m_fullName(fullName), m_birth(birth), m_policy(policy), m_phone(phone)
{}

QJsonObject Patient::toJson() const {
    QJsonObject o;
    o["id"] = m_id;
    o["fullName"] = m_fullName;
    o["birth"] = m_birth.toString(Qt::ISODate);
    o["policy"] = m_policy;
    o["phone"] = m_phone;
    return o;
}

Patient Patient::fromJson(const QJsonObject& o) {

    return Patient(

        o["id"].toInt(),
        o["fullName"].toString(),
        QDate::fromString(o["birth"].toString(), Qt::ISODate),
        o["policy"].toString(),
        o["phone"].toString()

        );

}

