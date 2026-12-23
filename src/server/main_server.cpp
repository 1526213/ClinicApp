#include <QCoreApplication>
#include <QDebug>
#include <QProcessEnvironment>

#include "core/DataRepository.h"
#include "server/TcpServerWorker.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString host = env.value("PGHOST", "127.0.0.1");
    const QString port = env.value("PGPORT", "5432");
    const QString dbName = env.value("PGDATABASE", "clinic_db");
    const QString user = env.value("PGUSER", "postgres");
    const QString password = env.value("PGPASSWORD", "postgres");

    const QString connStr = QString("host=%1;port=%2;dbname=%3;user=%4;password=%5")
                                .arg(host, port, dbName, user, password);

    DataRepository repo;
    if (!repo.loadFromFile(connStr)) {
        qCritical() << "Не удалось подключиться к базе данных PostgreSQL!";
        return 1;
    }

    TcpServerWorker server(&repo);
    QObject::connect(&server, &TcpServerWorker::logMessage,
                     [](const QString& m) { qInfo().noquote() << m; });
    if (!server.start(5555)) {
        return 1;
    }

    return app.exec();
}