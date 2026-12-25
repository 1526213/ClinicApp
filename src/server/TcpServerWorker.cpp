#include "server/TcpServerWorker.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QHostAddress>
#include <QTimer>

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

    ApiClient* apiClient = new ApiClient(this);

    connect(apiClient, &ApiClient::holidaysReceived, this, [this](const QJsonArray& arr) {
        const QSet<QDate> holidays = parseHolidays(arr);
        if (m_repo && m_repo->syncHolidays(holidays)) {
            const int added = m_repo->generateSlotsForWeek(7, 30);
            emit logMessage(QString("Праздники из API синхронизированы (%1 шт.), догенерировано слотов: %2")
                                .arg(holidays.size())
                                .arg(added));
        }
    });

    connect(apiClient, &ApiClient::errorOccurred, this, [this](const QString& err) {
        emit logMessage("Ошибка загрузки праздников из API: " + err);
    });

    const QDate today = QDate::currentDate();
    apiClient->fetchHolidays(today);
    apiClient->fetchHolidays(today.addYears(1));

    QTimer* slotTimer = new QTimer(this);
    connect(slotTimer, &QTimer::timeout, this, [this]() {
        if (m_repo) {
            const int added = m_repo->generateSlotsForWeek(7, 30);
            emit logMessage(QString("Плановое обновление расписания: добавлено слотов = %1").arg(added));
        }
    });
    slotTimer->start(30 * 60 * 1000);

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

namespace {
bool hasMixedScripts(const QString& text) {
    bool hasCyrillic = false;
    bool hasLatin = false;
    for (QChar ch : text) {
        if (!ch.isLetter()) continue;
        switch (ch.script()) {
        case QChar::Script_Cyrillic:
            hasCyrillic = true;
            break;
        case QChar::Script_Latin:
            hasLatin = true;
            break;
        default:
            return true;
        }
        if (hasCyrillic && hasLatin) {
            return true;
        }
    }
    return false;
}

bool isSuspiciousName(const QString& normalized) {
    const QString lower = normalized.toLower();
    static const QStringList blockedPhrases = {
        "доктор кто", "doctor who", "тест тест", "test test",
        "admin admin", "user user", "аабв ггдеж"
    };
    for (const QString& p : blockedPhrases) {
        if (lower.contains(p)) return true;
    }
    return false;
}
}

namespace {

bool isRepeatedCharsSpam(const QString& word) {
    if (word.size() < 3) return false;
    int run = 1;
    for (int i = 1; i < word.size(); ++i) {
        if (word[i].toLower() == word[i - 1].toLower()) {
            if (++run >= 3) return true;
        } else {
            run = 1;
        }
    }
    return false;
}

bool isValidFullName(const QString& raw) {
    const QString s = raw.simplified().normalized(QString::NormalizationForm_C);
    if (s.size() < 5 || s.size() > 120) {
        return false;
    }


    if (hasMixedScripts(s) || isSuspiciousName(s)) {
        return false;
    }


    for (QChar ch : s) {
        if (ch.isSpace()) continue;
        if (ch == '<' || ch == '>' || ch == '"' || ch == '\'' ||
            ch == ';' || ch == '=' || ch == '(' || ch == ')' ||
            ch == '{' || ch == '}' || ch == '[' || ch == ']' ||
            ch == '\\' || ch == '/' || ch == '@' || ch == '#' ||
            ch == '$' || ch == '%' || ch == '^' || ch == '&' ||
            ch == '*' || ch == '_' || ch == '+' || ch == '~' ||
            ch == '`' || ch == '|' || ch == '?' || ch == '!' ||
            ch.category() == QChar::Other_Control) {
            return false;
        }
    }

    const QStringList parts = s.split(' ', Qt::SkipEmptyParts);
    if (parts.size() < 2 || parts.size() > 5) {
        return false;
    }

    for (int i = 1; i < parts.size(); ++i) {
        if (parts[i - 1].compare(parts[i], Qt::CaseInsensitive) == 0) {
            return false;
        }
    }

    int fullWords = 0;
    int validParts = 0;

    for (const QString& part : parts) {
        const QString lower = part.toLower();
        if (lower == "тест" || lower == "test" || lower == "admin" || lower == "user") {
            return false;
        }

        if ((lower == "ван" || lower == "де" || lower == "фон" || lower == "аль") &&
            part != parts.first() && part != parts.last()) {
            ++validParts;
            continue;
        }

        if (part.size() == 2 && part.endsWith('.') && part.at(0).isLetter()) {
            ++validParts;
            continue;
        }

        const QStringList hyphenParts = part.split('-', Qt::KeepEmptyParts);
        if (hyphenParts.isEmpty() || hyphenParts.size() > 2) {
            return false;
        }

        for (const QString& hp : hyphenParts) {
            if (hp.size() < 2 || isRepeatedCharsSpam(hp)) {
                return false;
            }
            for (QChar ch : hp) {
                if (!ch.isLetter()) {
                    return false;
                }
            }
        }
        ++fullWords;
        ++validParts;
    }


    return validParts >= 2 && fullWords >= 1;
}

bool isValidBirthDate(const QString& rawDate) {
    const QString s = rawDate.trimmed();
    QDate d = QDate::fromString(s, Qt::ISODate);
    if (!d.isValid()) {
        d = QDate::fromString(s, "dd.MM.yyyy");
    }
    if (!d.isValid()) return false;

    const QDate today = QDate::currentDate();
    return d <= today && d >= today.addYears(-120);
}

bool isValidOmsPolicy(const QString& raw) {
    QString digits;
    for (QChar ch : raw) {
        if (ch.isDigit()) digits.append(ch);
        else if (!ch.isSpace()) return false;
    }
    if (digits.size() != 16) return false;


    bool allSame = true;
    for (int i = 1; i < digits.size(); ++i) {
        if (digits[i] != digits[0]) {
            allSame = false;
            break;
        }
    }
    return !allSame;
}

QString normalizePhone(const QString& raw) {
    QString digits;
    for (QChar ch : raw) {
        if (ch.isDigit()) digits.append(ch);
    }
    if (digits.size() == 11 && digits.startsWith('8')) {
        digits[0] = '7';
    }
    return digits;
}

bool isValidPhone(const QString& raw) {
    const QString digits = normalizePhone(raw);
    if (digits.size() != 11 || !digits.startsWith('7')) return false;

    const QString body = digits.mid(1);
    bool allSame = true;
    for (int i = 1; i < body.size(); ++i) {
        if (body[i] != body[0]) {
            allSame = false;
            break;
        }
    }
    return !allSame;
}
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
        const int doctorId = req["doctorId"].toInt();
        if (doctorId <= 0) {
            resp["status"] = "error";
            resp["message"] = "Некорректный ID врача";
            sendJson(client, resp);
            return;
        }
        if (!m_repo) {
            resp["status"] = "error";
            resp["message"] = "Репозиторий БД недоступен";
            sendJson(client, resp);
            return;
        }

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
        const int doctorId = req["doctorId"].toInt();
        const int patientId = req["patientId"].toInt();
        const TimeSlot slot = TimeSlot::fromJson(req["slot"].toObject());

        if (doctorId <= 0 || patientId <= 0 ||
            !slot.start().isValid() || !slot.end().isValid() ||
            slot.start() >= slot.end() || slot.start() < QDateTime::currentDateTime()) {
            resp["status"] = "error";
            resp["message"] = "Некорректные данные записи или слот уже в прошлом";
            sendJson(client, resp);
            return;
        }

        if (m_repo->addAppointment(doctorId, patientId, slot)) {
            resp["type"] = "book";
            resp["status"] = "ok";
            resp["message"] = "Запись создана";
        } else {
            resp["status"] = "error";
            resp["message"] = "Слот занят, недоступен или не найден";
        }
        sendJson(client, resp);
    }

    else if (type == "cancel") {
        const int id = req["appointmentId"].toInt();
        if (id <= 0) {
            resp["status"] = "error";
            resp["message"] = "Некорректный ID записи";
            sendJson(client, resp);
            return;
        }

        if (m_repo->cancelAppointment(id)) {
            resp["type"] = "cancel";
            resp["status"] = "ok";
            resp["message"] = "Запись отменена";
        } else {
            resp["status"] = "error";
            resp["message"] = "Запись не найдена или уже отменена";
        }
        sendJson(client, resp);
    }

    else if (type == "get_appointments") {
        const int patientId = req["patientId"].toInt();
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

    else if (type == "add_doctor") {
        const QString fullName = req["fullName"].toString().simplified();
        const QString specialty = req["specialty"].toString().trimmed();
        const QString cabinet = req["cabinet"].toString().trimmed();

        if (fullName.isEmpty() || specialty.isEmpty() || cabinet.isEmpty()) {
            resp["status"] = "error";
            resp["message"] = "Заполните ФИО, специальность и номер кабинета";
            sendJson(client, resp);
            return;
        }

        if (!isValidFullName(fullName)) {
            resp["status"] = "error";
            resp["message"] = "Введите корректное ФИО врача (без мусора, повторов и цифр)";
            sendJson(client, resp);
            return;
        }

        if (!m_repo || !m_repo->hasSpecialty(specialty)) {
            resp["status"] = "error";
            resp["message"] = "Выбранная специальность отсутствует в справочнике БД";
            sendJson(client, resp);
            return;
        }

        if (!m_repo || !m_repo->hasCabinet(cabinet)) {
            resp["status"] = "error";
            resp["message"] = "Выбранный кабинет отсутствует в справочнике БД";
            sendJson(client, resp);
            return;
        }

        if (m_repo->doctorExists(fullName, specialty, cabinet)) {
            resp["status"] = "error";
            resp["message"] = "Такой врач уже зарегистрирован в этом кабинете и по этой специальности";
            sendJson(client, resp);
            return;
        }

        const Doctor d = m_repo->addDoctor(fullName, specialty, cabinet);
        if (d.id() <= 0) {
            resp["status"] = "error";
            resp["message"] = "Не удалось зарегистрировать врача в БД";
        } else {
            m_repo->generateSlotsForWeek(7, 30);
            resp["type"] = "doctor_added";
            resp["status"] = "ok";
            resp["doctor"] = d.toJson();
            resp["message"] = "Доктор зарегистрирован";
        }
        sendJson(client, resp);
    }

    else if (type == "add_patient") {
        const QString fullName = req["fullName"].toString().simplified();
        const QString birthRaw = req["birth"].toString().trimmed();
        const QString policyRaw = req["policy"].toString().trimmed();
        const QString phoneRaw = req["phone"].toString().trimmed();

        if (fullName.isEmpty() || birthRaw.isEmpty() || policyRaw.isEmpty() || phoneRaw.isEmpty()) {
            resp["status"] = "error";
            resp["message"] = "Проверьте ФИО, дату рождения, телефон и 16 цифр полиса ОМС";
            sendJson(client, resp);
            return;
        }

        if (!isValidFullName(fullName)) {
            resp["status"] = "error";
            resp["message"] = "Введите корректное ФИО пациента (без мусора, повторов и цифр)";
            sendJson(client, resp);
            return;
        }

        if (!isValidBirthDate(birthRaw)) {
            resp["status"] = "error";
            resp["message"] = "Некорректная дата рождения";
            sendJson(client, resp);
            return;
        }

        if (!isValidOmsPolicy(policyRaw)) {
            resp["status"] = "error";
            resp["message"] = "Полис ОМС должен содержать 16 цифр без повторов и посторонних символов";
            sendJson(client, resp);
            return;
        }

        if (!isValidPhone(phoneRaw)) {
            resp["status"] = "error";
            resp["message"] = "Введите корректный номер телефона (11 цифр, без повторяющихся серий)";
            sendJson(client, resp);
            return;
        }

        if (!m_repo) {
            resp["status"] = "error";
            resp["message"] = "Репозиторий БД недоступен";
            sendJson(client, resp);
            return;
        }

        QDate birth = QDate::fromString(birthRaw, Qt::ISODate);
        if (!birth.isValid()) {
            birth = QDate::fromString(birthRaw, "dd.MM.yyyy");
        }

        QString policy;
        for (QChar ch : policyRaw) {
            if (ch.isDigit()) policy.append(ch);
        }
        const QString phone = normalizePhone(phoneRaw);

        if (m_repo->patientExists(policy, fullName, birth)) {
            resp["status"] = "error";
            resp["message"] = "Пациент с таким полисом ОМС или ФИО и датой рождения уже зарегистрирован";
            sendJson(client, resp);
            return;
        }

        const Patient p = m_repo->addPatient(fullName, birth, policy, phone);
        if (p.id() <= 0) {
            resp["status"] = "error";
            resp["message"] = "Такой пациент уже зарегистрирован в БД (совпадает полис ОМС или ФИО с датой рождения)";
        } else {
            resp["type"] = "patient_added";
            resp["status"] = "ok";
            resp["patient"] = p.toJson();
            resp["message"] = "Пациент зарегистрирован";
        }
        sendJson(client, resp);
    }

    else if (type == "get_specialties") {
        QJsonArray arr;
        for (const auto& s : m_repo->specialties()) {
            arr.append(s);
        }
        resp["type"] = "specialties";
        resp["status"] = "ok";
        resp["specialties"] = arr;
        sendJson(client, resp);
    }
    else if (type == "get_cabinets") {
        QJsonArray arr;
        for (const auto& c : m_repo->cabinets()) {
            arr.append(c);
        }
        resp["type"] = "cabinets";
        resp["status"] = "ok";
        resp["cabinets"] = arr;
        sendJson(client, resp);
    }

    else if (type == "complete") {
        const int id = req["appointmentId"].toInt();
        if (id <= 0) {
            resp["status"] = "error";
            resp["message"] = "Некорректный ID записи";
            sendJson(client, resp);
            return;
        }

        if (m_repo->completeAppointment(id)) {
            resp["type"] = "complete";
            resp["status"] = "ok";
            resp["message"] = "Приём завершён";
        } else {
            resp["status"] = "error";
            resp["message"] = "Запись не найдена, уже завершена или отменена";
        }
        sendJson(client, resp);
    }

    else {
        resp["status"] = "error";
        resp["message"] = "Неизвестная команда: " + type;
        sendJson(client, resp);
    }
}