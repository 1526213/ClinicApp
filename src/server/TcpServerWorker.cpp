#include "server/TcpServerWorker.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QHostAddress>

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
        auto* task = new SlotGenTask();
        task->client = client;
        task->doctorId = req["doctorId"].toInt();
        task->fromDate = QDate::fromString(req["fromDate"].toString(), Qt::ISODate);
        task->toDate = QDate::fromString(req["toDate"].toString(), Qt::ISODate);
        task->startTime = QTime::fromString(req["startTime"].toString(), "HH:mm");
        task->endTime = QTime::fromString(req["endTime"].toString(), "HH:mm");
        task->step = req["stepMinutes"].toInt(30);
        task->neededYears = (task->fromDate.isValid() && task->toDate.isValid() && task->fromDate.year() != task->toDate.year()) ? 2 : 1;

        auto* api = new ApiClient(this);

        auto checkAndFinish = [this, api, task]() {
            if (task->responsesCount < task->neededYears) {
                return;
            }

            int count = m_repo->generateSlots(task->doctorId, task->fromDate, task->toDate,
                                              task->startTime, task->endTime, task->step, task->holidays);

            emit logMessage(QString("Результат generateSlots: создано %1 слотов (с %2 по %3)")
                                .arg(count)
                                .arg(task->fromDate.toString("dd.MM.yyyy"))
                                .arg(task->toDate.toString("dd.MM.yyyy")));

            QJsonObject asyncResp;
            if (count > 0) {
                asyncResp["type"] = "generateSlots";
                asyncResp["status"] = "ok";
                asyncResp["message"] = QString("Открыто новых слотов (без выходных и праздников): %1").arg(count);
            } else {
                asyncResp["status"] = "error";
                asyncResp["message"] = "Слоты не созданы (выбранные дни — выходные/праздники или слоты уже открыты)";
            }

            sendJson(task->client, asyncResp);

            delete task;
            api->deleteLater();
        };

        connect(api, &ApiClient::holidaysReceived, this, [this, task, checkAndFinish](const QJsonArray& arr) {
            task->holidays.unite(parseHolidays(arr));
            task->responsesCount++;
            checkAndFinish();
        });

        connect(api, &ApiClient::errorOccurred, this, [this, task, checkAndFinish](const QString& err) {
            emit logMessage("Ошибка загрузки части праздников: " + err);
            task->responsesCount++;
            checkAndFinish();
        });

        api->fetchHolidays(task->fromDate.isValid() ? task->fromDate : QDate::currentDate());
        if (task->neededYears == 2) {
            api->fetchHolidays(task->toDate);
        }
    }



    else if(type == "add_doctor") {
        QString fullName = req["fullName"].toString().trimmed();
        QString specialty = req["specialty"].toString().trimmed();
        QString cabinet = req["cabinet"].toString().trimmed();
        if(fullName.isEmpty() || specialty.isEmpty() || cabinet.isEmpty()) {
            resp["status"] = "error";
            resp["message"] = "Заполните ФИО, специальность и номер кабинета";
        } else {
            Doctor d = m_repo->addDoctor(fullName, specialty, cabinet);
            resp["type"] = "doctor_added";
            resp["status"] = "ok";
            resp["doctor"] = d.toJson();
            resp["message"] = "Доктор зарегистрирован";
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