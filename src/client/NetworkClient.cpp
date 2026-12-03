#include "client/NetworkClient.h"
#include <QJsonDocument>

NetworkClient::NetworkClient(QObject* parent)
    : QObject(parent)
{
    connect(&m_socket, &QTcpSocket::connected, this, &NetworkClient::connected);
    connect(&m_socket, &QTcpSocket::readyRead, this, &NetworkClient::onReadyRead);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(m_socket.errorString());
    });
}

void NetworkClient::connectToServer(const QString& host, quint16 port) {
    m_buffer.clear();
    m_socket.connectToHost(host, port);
}

void NetworkClient::sendRequest(const QJsonObject& req) {
    if (m_socket.state() != QAbstractSocket::ConnectedState) {
        emit errorOccurred("Нет соединения с сервером");
        return;
    }

    QByteArray payload = QJsonDocument(req).toJson(QJsonDocument::Compact);
    payload.append('\n');
    m_socket.write(payload);
}

void NetworkClient::onReadyRead() {
    m_buffer.append(m_socket.readAll());


    while (true) {
        int lineEnd = m_buffer.indexOf('\n');
        if (lineEnd == -1) {
            break;
        }

        QByteArray line = m_buffer.left(lineEnd).trimmed();
        m_buffer.remove(0, lineEnd + 1);

        if (line.isEmpty()) continue;

        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isObject()) {
            emit responseReceived(doc.object());
        } else {
            emit errorOccurred("Некорректный JSON-ответ от сервера");
        }
    }
}