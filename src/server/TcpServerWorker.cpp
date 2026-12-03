#include "server/TcpServerWorker.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QHostAddress>
#include <memory>

TcpServerWorker::TcpServerWorker(DataRepository* repo, QObject* parent)
    : QObject(parent), m_repo(repo)
{
    connect(&m_tcpServer, &QTcpServer::newConnection, this, &TcpServerWorker::onNewConnection);
}

bool TcpServerWorker::start(quint16 port) {
    if (!m_tcpServer.listen(QHostAddress::Any, port)) {
        emit logMessage(QString("Ошибка запуска TCP-сервера на порту %1: %2")
                            .arg(port).arg(m_tcpServer.errorString()));
        return false;
    }

    emit logMessage(QString("TCP-сервер запущен на порту %1").arg(port));
    return true;
}

void TcpServerWorker::stop() {
    if (m_tcpServer.isListening()) {
        m_tcpServer.close();
    }
    for (QTcpSocket* client : m_buffers.keys()) {
        client->disconnectFromHost();
    }
    emit logMessage("TCP-сервер остановлен");
}

void TcpServerWorker::onNewConnection() {
    while (m_tcpServer.hasPendingConnections()) {
        QTcpSocket* client = m_tcpServer.nextPendingConnection();
        m_buffers.insert(client, QByteArray());

        connect(client, &QTcpSocket::readyRead, this, &TcpServerWorker::onClientReadyRead);
        connect(client, &QTcpSocket::disconnected, this, &TcpServerWorker::onClientDisconnected);

        emit logMessage(QString("Клиент подключился: %1:%2")
                            .arg(client->peerAddress().toString())
                            .arg(client->peerPort()));
    }
}

void TcpServerWorker::onClientReadyRead() {
    auto* client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    QByteArray& buffer = m_buffers[client];
    buffer.append(client->readAll());

    while (true) {
        int lineEnd = buffer.indexOf('\n');
        if (lineEnd == -1) break;

        QByteArray line = buffer.left(lineEnd).trimmed();
        buffer.remove(0, lineEnd + 1);

        if (line.isEmpty()) continue;

        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isObject()) {
            handleRequest(client, doc.object());
        } else {
            QJsonObject err;
            err["status"] = "error";
            err["message"] = "Некорректный JSON-запрос";
            sendJson(client, err);
        }
    }
}

void TcpServerWorker::onClientDisconnected() {
    auto* client = qobject_cast<QTcpSocket*>(sender());
    if (!client) return;

    m_buffers.remove(client);
    client->deleteLater();
    emit logMessage("Клиент отключился");
}

void TcpServerWorker::sendJson(QPointer<QTcpSocket> client, const QJsonObject& resp) {
    if (!client || client->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    QByteArray data = QJsonDocument(resp).toJson(QJsonDocument::Compact);
    data.append('\n');
    client->write(data);
}

QSet<QDate> TcpServerWorker::parseHolidays(const QJsonArray& arr) const {
    QSet<QDate> result;
    for (const auto& val : arr) {
        QJsonObject obj = val.toObject();
        QDate d = QDate::fromString(obj["date"].toString(), Qt::ISODate);
        if (d.isValid()) {
            result.insert(d);
        }
    }
    return result;
}

void TcpServerWorker::handleRequest(QTcpSocket* client, const QJsonObject& req) {
    const QString type = req["type"].toString();
    QJsonObject resp;


    if (type == "get_doctors") {
        auto docs = m_repo->doctors();
        emit logMessage(QString("Запрос get_doctors: найдено врачей в БД = %1").arg(docs.size()));

        QJsonArray arr;
        for (const auto& d : docs) {
            arr.append(d.toJson());
        }
        resp["type"] = "doctors";
        resp["status"] = "ok";
        resp["doctors"] = arr;
        sendJson(client, resp);
    }

    else if (type == "get_patients") {
        QJsonArray arr;
        for (const auto& p : m_repo->patients()) {
            arr.append(p.toJson());
        }
        resp["type"] = "patients";
        resp["status"] = "ok";
        resp["patients"] = arr;
        sendJson(client, resp);
    }

    else if (type == "get_free_slots") {
        int doctorId = req["doctorId"].toInt();
        QJsonArray arr;
        for (const auto& s : m_repo->getFreeSlots(doctorId)) {
            arr.append(s.toJson());
        }
        resp["type"] = "slots";
        resp["status"] = "ok";
        resp["slots"] = arr;
        sendJson(client, resp);
    }

    else if (type == "book") {
        int doctorId = req["doctorId"].toInt();
        int patientId = req["patientId"].toInt();
        TimeSlot slot = TimeSlot::fromJson(req["slot"].toObject());

        if (m_repo->addAppointment(doctorId, patientId, slot)) {
            resp["status"] = "ok";
            resp["message"] = "Запись создана";
        } else {
            resp["status"] = "error";
            resp["message"] = "Слот занят или не найден";
        }
        sendJson(client, resp);
    }

    else if (type == "cancel") {
        int id = req["appointmentId"].toInt();

        if (m_repo->cancelAppointment(id)) {
            resp["status"] = "ok";
            resp["message"] = "Запись отменена";
        } else {
            resp["status"] = "error";
            resp["message"] = "Запись не найдена";
        }
        sendJson(client, resp);
    }

    else if (type == "get_appointments") {
        int patientId = req["patientId"].toInt();
        QJsonArray arr;
        for (const auto& a : m_repo->appointments()) {
            if (a.patientId() == patientId) {
                arr.append(a.toJson());
            }
        }
        resp["type"] = "appointments";
        resp["status"] = "ok";
        resp["appointments"] = arr;
        sendJson(client, resp);
    }

    else if (type == "get_all_appointments") {
        QJsonArray arr;
        for (const auto& a : m_repo->appointments()) {
            arr.append(a.toJson());
        }
        resp["type"] = "all_appointments";
        resp["status"] = "ok";
        resp["appointments"] = arr;
        sendJson(client, resp);
    }


    else if (type == "generate_slots") {
        int doctorId = req["doctorId"].toInt();
        QDate fromDate = QDate::fromString(req["fromDate"].toString(), Qt::ISODate);
        QDate toDate = QDate::fromString(req["toDate"].toString(), Qt::ISODate);
        QTime startTime = QTime::fromString(req["startTime"].toString(), "HH:mm");
        QTime endTime = QTime::fromString(req["endTime"].toString(), "HH:mm");
        int step = req["stepMinutes"].toInt(30);

        QPointer<QTcpSocket> clientPtr(client);
        auto allHolidays = std::make_shared<QSet<QDate>>();
        int neededYears = (fromDate.isValid() && toDate.isValid() && fromDate.year() != toDate.year()) ? 2 : 1;
        auto responsesCount = std::make_shared<int>(0);

        auto finishGeneration = [this, clientPtr, allHolidays, doctorId, fromDate, toDate, startTime, endTime, step]() {
            int count = m_repo->generateSlots(doctorId, fromDate, toDate, startTime, endTime, step, *allHolidays);
            emit logMessage(QString("Результат generateSlots: создано %1 слотов (с %2 по %3)")
                                .arg(count)
                                .arg(fromDate.toString("dd.MM.yyyy"))
                                .arg(toDate.toString("dd.MM.yyyy")));
            QJsonObject asyncResp;
            if (count > 0) {
                asyncResp["type"] = "generateSlots";
                asyncResp["status"] = "ok";
                asyncResp["message"] = QString("Открыто новых слотов (без выходных и праздников): %1").arg(count);
            } else {
                asyncResp["status"] = "error";
                asyncResp["message"] = "Слоты не созданы (выбранные дни — выходные/праздники или слоты уже открыты)";
            }
            sendJson(clientPtr, asyncResp);
        };

        auto connOk = std::make_shared<QMetaObject::Connection>();
        auto connErr = std::make_shared<QMetaObject::Connection>();

        *connOk = connect(&m_apiClient, &ApiClient::holidaysReceived, this,
                          [this, connOk, connErr, allHolidays, responsesCount, neededYears, finishGeneration](const QJsonArray& arr) {
                              allHolidays->unite(parseHolidays(arr));
                              (*responsesCount)++;

                              if (*responsesCount >= neededYears) {
                                  QObject::disconnect(*connOk);
                                  QObject::disconnect(*connErr);
                                  emit logMessage(QString("Загружено праздников за период: %1 дн.").arg(allHolidays->size()));
                                  finishGeneration();
                              }
                          });

        *connErr = connect(&m_apiClient, &ApiClient::errorOccurred, this,
                           [this, connOk, connErr, responsesCount, neededYears, finishGeneration](const QString& err) {
                               emit logMessage("Ошибка загрузки части праздников: " + err);
                               (*responsesCount)++;

                               if (*responsesCount >= neededYears) {
                                   QObject::disconnect(*connOk);
                                   QObject::disconnect(*connErr);
                                   finishGeneration();
                               }
                           });
        m_apiClient.fetchHolidays(fromDate.isValid() ? fromDate : QDate::currentDate());
        if (neededYears == 2) {
            m_apiClient.fetchHolidays(toDate);
        }
    }

    else if (type == "add_patient") {
        QString fullName = req["fullName"].toString().trimmed();
        QDate birth = QDate::fromString(req["birth"].toString(), Qt::ISODate);
        QString policy = req["policy"].toString().trimmed();
        QString phone = req["phone"].toString().trimmed();
        if (fullName.isEmpty() || !birth.isValid() || policy.isEmpty()) {
            resp["status"] = "error";
            resp["message"] = "Заполните ФИО, дату рождения и номер полиса";
        } else {
            Patient p = m_repo->addPatient(fullName, birth, policy, phone);
            resp["type"] = "patient_added";
            resp["status"] = "ok";
            resp["patient"] = p.toJson();
            resp["message"] = "Пациент зарегистрирован";
        }
        sendJson(client, resp);
    }
    else {
        resp["status"] = "error";
        resp["message"] = "Неизвестная команда: " + type;
        sendJson(client, resp);
    }
}