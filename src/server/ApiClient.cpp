#include "ApiClient.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QUrl>

ApiClient::ApiClient(QObject* parent) : QObject(parent) {}

void ApiClient::fetchHolidays(const QDate& date) {
    QUrl url(QString("https://date.nager.at/api/v3/PublicHolidays/%1/RU")
                 .arg(date.year()));
    QNetworkRequest req(url);
    auto* reply = m_nam.get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(reply->errorString());
            reply->deleteLater();
            return;
        }
        auto doc = QJsonDocument::fromJson(reply->readAll());
        if (doc.isArray()) {
            emit holidaysReceived(doc.array());
        } else {
            emit errorOccurred("Bad JSON");
        }
        reply->deleteLater();
    });
}