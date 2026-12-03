#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include "core/DataRepository.h"
#include "TcpServerWorker.h"

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    QDir().mkpath("data");
    DataRepository repo;


    if (!repo.loadFromFile("data/clinic.db")) {
        qCritical() << "Не удалось открыть базу данных SQLite!";
        return 1;
    }


    if (repo.doctors().isEmpty()) {
        repo.addPatient(Patient(1, "Иванов Иван Иванович",
                                QDate(1990, 5, 12), "1234567890", "+7-900-111-22-33"));
        repo.addPatient(Patient(2, "Петрова Анна Сергеевна",
                                QDate(1985, 9, 1), "0987654321", "+7-900-444-55-66"));

        Doctor d1(1, "Карпатко Алексей Петрович", "Хирург", "201");
        QDate base(2026, 11, 24);
        for (int h = 9; h < 12; ++h) {
            QDateTime s(base, QTime(h, 0)), e(base, QTime(h, 30));
            d1.addSlot(TimeSlot(s, e));
        }
        repo.addDoctor(d1);

        Doctor d2(2, "Кузнецова Мария Игоревна", "Кардиолог", "203");
        for (int h = 14; h < 17; ++h) {
            QDateTime s(base, QTime(h, 0)), e(base, QTime(h, 30));
            d2.addSlot(TimeSlot(s, e));
        }
        repo.addDoctor(d2);
    }

    TcpServerWorker server(&repo);
    QObject::connect(&server, &TcpServerWorker::logMessage,
                     [](const QString& m) { qInfo().noquote() << m; });
    if (!server.start(5555)) return 1;

    return app.exec();
}