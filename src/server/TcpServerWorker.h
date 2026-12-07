#pragma once
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QPointer>
#include <QHash>
#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QDate>
#include "core/DataRepository.h"
#include "server/ApiClient.h"

class TcpServerWorker : public QObject {
    Q_OBJECT
public:
    explicit TcpServerWorker(DataRepository* repo, QObject* parent = nullptr);

    bool start(quint16 port);
    void stop();

signals:
    void logMessage(const QString& msg);

private slots:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();

private:
    QTcpServer m_tcpServer;
    QHash<QTcpSocket*, QByteArray> m_buffers;
    DataRepository* m_repo;
    ApiClient m_apiClient;

    void handleRequest(QTcpSocket* client, const QJsonObject& req);
    void sendJson(QPointer<QTcpSocket> client, const QJsonObject& resp);
    QSet<QDate> parseHolidays(const QJsonArray& arr) const;
};

struct SlotGenTask {
    QPointer<QTcpSocket> client;
    int doctorId = 0;
    QDate fromDate;
    QDate toDate;
    QTime startTime;
    QTime endTime;
    int step = 30;

    QSet<QDate> holidays;
    int neededYears = 1;
    int responsesCount = 0;
};
