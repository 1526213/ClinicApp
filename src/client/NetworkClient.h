#pragma once
#include <QObject>
#include <QTcpSocket>
#include <QJsonObject>
#include <QByteArray>
#include <QString>

class NetworkClient : public QObject {
    Q_OBJECT
public:
    explicit NetworkClient(QObject* parent = nullptr);

    void connectToServer(const QString& host, quint16 port);
    void sendRequest(const QJsonObject& req);

signals:
    void connected();
    void responseReceived(const QJsonObject& resp);
    void errorOccurred(const QString& msg);

private slots:
    void onReadyRead();

private:
    QTcpSocket m_socket;
    QByteArray m_buffer;
};