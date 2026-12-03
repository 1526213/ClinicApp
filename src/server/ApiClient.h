#pragma once
#include <QObject>
#include <QDate>
#include <QNetworkAccessManager>

class ApiClient : public QObject {
    Q_OBJECT
private:
    QNetworkAccessManager m_nam;

public:
    explicit ApiClient(QObject* parent = nullptr);
    void fetchHolidays(const QDate& date);

signals:
    void holidaysReceived(const QJsonArray& days);
    void errorOccurred(const QString& msg);

};