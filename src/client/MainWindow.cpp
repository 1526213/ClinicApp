#include "client/MainWindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QRegularExpressionValidator>
#include <QRegularExpression>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QJsonArray>
#include <QHeaderView>
#include <QDateTime>
#include <QBrush>
#include <QColor>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    QWidget* central = new QWidget(this);
    QVBoxLayout* mainlay = new QVBoxLayout(central);


    QGroupBox* topGroup = new QGroupBox("Регистратура",central);
    QHBoxLayout* topLay = new QHBoxLayout(topGroup);
    m_doctorCombo = new QComboBox(topGroup);
    m_patientCombo = new QComboBox(topGroup);
    m_refreshBtn = new QPushButton("Обновить", topGroup);

    m_addPatientBtn = new QPushButton("+", topGroup);
    m_addPatientBtn->setFixedWidth(32);
    m_addPatientBtn->setToolTip("Зарегистрировать нового пациента");

    m_addDoctorBtn = new QPushButton("+", topGroup);
    m_addDoctorBtn->setFixedWidth(32);
    m_addDoctorBtn->setToolTip("Зарегистрировать нового врача");



    topLay->addWidget(new QLabel("Врач", topGroup));
    topLay->addWidget(m_doctorCombo, 2);
    topLay->addWidget(m_addDoctorBtn);
    topLay->addWidget(new QLabel("Пациент:", topGroup));
    topLay->addWidget(m_patientCombo, 2);
    topLay->addWidget(m_addPatientBtn);
    topLay->addWidget(m_refreshBtn);



    QGroupBox* slotGroup = new QGroupBox("Свободные слоты", central);
    QVBoxLayout* slotLay = new QVBoxLayout(slotGroup);

    QHBoxLayout* filterLay = new QHBoxLayout;
    m_filterDateCheck = new QCheckBox("Фильтр по дате:", slotGroup);
    m_slotDateEdit = new QDateEdit(QDate::currentDate(), slotGroup);
    m_slotDateEdit->setCalendarPopup(true);
    m_slotDateEdit->setDisplayFormat("dd.MM.yyyy");
    m_slotDateEdit->setEnabled(false);
    filterLay->addWidget(m_filterDateCheck);
    filterLay->addWidget(m_slotDateEdit,1);

    m_slotsList = new QListWidget(slotGroup);
    m_bookBtn = new QPushButton("Записать", slotGroup);
    slotLay->addLayout(filterLay);
    slotLay->addWidget(m_slotsList);
    slotLay->addWidget(m_bookBtn);


    QGroupBox* appGroup = new QGroupBox("Записи на приём", central);
    QVBoxLayout* appLay = new QVBoxLayout(appGroup);
    m_appointmentsTable = new QTableWidget(0, 6, appGroup);
    m_appointmentsTable->setHorizontalHeaderLabels(
        {"Id", "Кабинет", "Врач", "Пациент", "Дата/время", "Статус"});

    QHeaderView* header = m_appointmentsTable->horizontalHeader();
    header->setStretchLastSection(false);

    m_appointmentsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_appointmentsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_appointmentsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_appointmentsTable->verticalHeader()->setVisible(false);

    header->setSectionResizeMode(0, QHeaderView::ResizeToContents); // Id
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents); // Кабинет
    header->setSectionResizeMode(2, QHeaderView::Stretch);          // Врач
    header->setSectionResizeMode(3, QHeaderView::Stretch);          // Пациент
    header->setSectionResizeMode(4, QHeaderView::ResizeToContents); // Дата/время
    header->setSectionResizeMode(5, QHeaderView::ResizeToContents); // Статус


    QHBoxLayout* appBtnLay = new QHBoxLayout;
    m_completeBtn = new QPushButton("Завершить приём", appGroup);
    m_cancelBtn = new QPushButton("Отменить запись", appGroup);
    appBtnLay->addWidget(m_completeBtn);
    appBtnLay->addWidget(m_cancelBtn);

    appLay->addWidget(m_appointmentsTable);
    appLay->addLayout(appBtnLay);

    m_showAllAppointmentsBtn = new QPushButton(tr("Все записи клиники"), topGroup);
    m_showAllAppointmentsBtn->setToolTip(tr("Показать записи по всем врачам и пациентам"));
    topLay->addWidget(m_showAllAppointmentsBtn);

    connect(m_showAllAppointmentsBtn, &QPushButton::clicked,
            this, &MainWindow::onShowAllAppointmentsClicked);


    m_statusLabel = new QLabel("Готово", central);


    QHBoxLayout* row = new QHBoxLayout;
    row->addWidget(slotGroup, 2);
    row->addWidget(appGroup, 3);
    mainlay->addWidget(topGroup);
    mainlay->addLayout(row);

    mainlay->addWidget(m_statusLabel);

    setCentralWidget(central);
    setWindowTitle("Клиника - запись к врачу");
    resize(1050, 650);

    connect(m_refreshBtn, &QPushButton::clicked, this, [this]() {
        onRefreshDoctors();
        onRefreshPatients();
    });
    connect(m_doctorCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onDoctorChanged);
    connect(m_patientCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onRefreshAppointments);
    connect(m_bookBtn, &QPushButton::clicked, this, &MainWindow::onBookClicked);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelClicked);
    connect(m_addDoctorBtn, &QPushButton::clicked, this, &MainWindow::onAddDoctorClicked);

    connect(m_addPatientBtn, &QPushButton::clicked, this, &MainWindow::onAddPatientClicked);

    connect(m_filterDateCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_slotDateEdit->setEnabled(checked);
        onFilterSlotsByDate();
    });
    connect(m_slotDateEdit, &QDateEdit::dateChanged, this, &MainWindow::onFilterSlotsByDate);

    connect(m_completeBtn, &QPushButton::clicked, this, &MainWindow::onCompleteClicked);



    m_net = new NetworkClient(this);
    connect(m_net, &NetworkClient::connected, this, [this]() {
        updateStatus("Подключено к серверу");
        onRefreshDoctors();
        onRefreshPatients();
        onRefreshAppointments();
        requestCatalogs();
    });

    connect(m_net, &NetworkClient::responseReceived, this, [this](const QJsonObject& r) {
        const QString t = r["type"].toString();
        const QString status = r["status"].toString();

        if (t == "doctors") {
            onDoctorReceived(r);
        }
        else if (t == "slots") {
            onSlotsReceived(r);
        }
        else if (t == "appointments" || t == "all_appointments") {
            onAppointmentsReceived(r);
        }
        else if (t == "patients") {
            onPatientsReceived(r);
        }
        else if (t == "patient_added") {
            if (status == "ok") {
                const QJsonObject pat = r["patient"].toObject();
                m_pendingSelectPatientId = pat["id"].toInt();
                updateStatus("Пациент добавлен: " + pat["fullName"].toString());
                onRefreshPatients();
            } else {
                updateStatus("Ошибка: " + r["message"].toString());
            }
        }
        else if (t == "doctor_added") {
            if (status == "ok") {
                const QJsonObject doc = r["doctor"].toObject();
                updateStatus("Врач добавлен: " + doc["fullName"].toString());
                onRefreshDoctors();
            } else {
                updateStatus("Ошибка: " + r["message"].toString());
            }
        }

        else if (t == "specialties") {
            onSpecialtiesReceived(r);
        }
        else if (t == "cabinets") {
            onCabinetsReceived(r);
        }

        else {
            if (status == "error") {
                updateStatus("Ошибка: " + r["message"].toString());
                return;
            }
            onResponse(r);
        }
    });

    connect(m_net, &NetworkClient::errorOccurred, this, [this](const QString& e) {
        updateStatus("Ошибка сети: " + e);
    });

    updateStatus("Подключение к серверу...");
    m_net->connectToServer("127.0.0.1", 5555);
}

MainWindow::~MainWindow() = default;

void MainWindow::updateStatus(const QString& msg) {
    m_statusLabel->setText(msg);
}

void MainWindow::onRefreshDoctors(){
    QJsonObject req;
    req["type"] = "get_doctors";
    m_net->sendRequest(req);
    updateStatus("Запрос списка врачей...");
}

void MainWindow::onDoctorReceived(const QJsonObject& resp) {
    if (resp["status"].toString() != "ok") {
        updateStatus("Ошибка загрузки врачей: " + resp["message"].toString());
        return;
    }

    m_doctors = resp["doctors"].toArray();

    const QSignalBlocker b1(m_doctorCombo);
    m_doctorCombo->clear();

    for (const auto& v : m_doctors) {
        const QJsonObject o = v.toObject();
        const int id = o["id"].toInt();
        m_doctorCombo->addItem(QString("%1 - %2 (%3)")
                                   .arg(o["fullName"].toString(), o["specialty"].toString(), o["cabinet"].toString()),
                               id);
    }

    updateStatus(QString("Загружено врачей: %1").arg(m_doctors.size()));

    if (!m_doctors.isEmpty()) {
        onDoctorChanged(m_doctorCombo->currentIndex());
    } else {
        m_currentSlots = QJsonArray();
        onFilterSlotsByDate();
    }
}

void MainWindow::onDoctorChanged(int idx) {
    if(idx < 0 || idx >= m_doctors.size()) return;
    QJsonObject doc = m_doctors[idx].toObject();
    QJsonObject req;
    req["type"] = "get_free_slots";
    req["doctorId"] = doc["id"].toInt();
    m_net->sendRequest(req);
}

void MainWindow::onSlotsReceived(const QJsonObject& resp) {
    m_currentSlots = resp["slots"].toArray();
    onFilterSlotsByDate();
}

void MainWindow::onFilterSlotsByDate() {
    m_slotsList->clear();
    m_filteredSlotIndex.clear();

    const bool filterEnabled = m_filterDateCheck->isChecked();
    const QDate targetDate = m_slotDateEdit->date();
    const QDateTime now = QDateTime::currentDateTime();

    const QBrush availableBg(QColor(46, 160, 67, 55));   // Мягкий светло-зеленый фон
    const QBrush availableFg(QColor(180, 245, 195));     // Светло-зеленый текст

    for (int i = 0; i < m_currentSlots.size(); ++i) {
        const QJsonObject o = m_currentSlots[i].toObject();
        QDateTime dt = QDateTime::fromString(o["start"].toString(), Qt::ISODate);
        if (!dt.isValid()) continue;

        dt = dt.toLocalTime();
        if (dt < now) continue;
        if (filterEnabled && dt.date() != targetDate) continue;

        auto* item = new QListWidgetItem(dt.toString("dd.MM.yyyy HH:mm"));
        item->setBackground(availableBg);
        item->setForeground(availableFg);
        m_slotsList->addItem(item);

        m_filteredSlotIndex.push_back(i);
    }
    updateStatus(QString("Доступно слотов: %1").arg(m_filteredSlotIndex.size()));
}




void MainWindow::onBookClicked() {
    int listRow = m_slotsList->currentRow();
    if (listRow < 0 || listRow >= m_filteredSlotIndex.size()) return;


    int realSlotIdx = m_filteredSlotIndex[listRow];
    int docIdx = m_doctorCombo->currentIndex();
    if (docIdx < 0 || docIdx >= m_doctors.size()) return;

    int patientId = m_patientCombo->currentData().toInt();
    if (patientId <= 0) return;

    QJsonObject req;
    req["type"] = "book";
    req["doctorId"] = m_doctors[docIdx].toObject()["id"].toInt();
    req["patientId"] = patientId;
    req["slot"] = m_currentSlots[realSlotIdx];

    m_net->sendRequest(req);
}


void MainWindow::onCancelClicked() {
    int row = m_appointmentsTable->currentRow();
    if(row < 0) return;
    int id = m_appointmentsTable->item(row,0)->text().toInt();
    QJsonObject req;
    req["type"] = "cancel";
    req["appointmentId"] = id;
    m_net->sendRequest(req);
}

void MainWindow::onResponse(const QJsonObject& resp) {
    updateStatus(resp["message"].toString());

    onDoctorChanged(m_doctorCombo->currentIndex());

    if (m_patientCombo->currentIndex() < 0) {
        QJsonObject req;
        req["type"] = "get_all_appointments";
        m_net->sendRequest(req);
    } else {
        onRefreshAppointments();
    }
}

void MainWindow::onRefreshAppointments() {

    QJsonObject req;
    req["type"] = "get_appointments";

    int patientId = m_patientCombo->currentData().toInt();
    if(patientId <= 0) return;
    req["patientId"] = patientId;

    m_net->sendRequest(req);
}

void MainWindow::onAppointmentsReceived(const QJsonObject& resp) {
    if (resp["status"].toString() != "ok") return;

    const QJsonArray apps = resp["appointments"].toArray();
    m_appointmentsTable->setRowCount(0);

    const QBrush activeBg(QColor(56, 139, 253, 55));      // Голубой: активная запись
    const QBrush activeFg(QColor(185, 220, 255));

    const QBrush completedBg(QColor(139, 148, 158, 55));  // серый: приём выполнен
    const QBrush completedFg(QColor(210, 215, 220));

    const QBrush cancelledBg(QColor(248, 81, 73, 55));    // Красный: запись отменена
    const QBrush cancelledFg(QColor(255, 185, 185));

    for (int i = 0; i < apps.size(); ++i) {
        const QJsonObject a = apps[i].toObject();
        m_appointmentsTable->insertRow(i);
        m_appointmentsTable->setItem(i, 0, new QTableWidgetItem(QString::number(a["id"].toInt())));

        const int docId = a["doctorId"].toInt();
        QString docName = QString("Врач #%1").arg(docId);
        QString docCabinet = "—";
        for (const auto& dv : m_doctors) {
            const QJsonObject dObj = dv.toObject();
            if (dObj["id"].toInt() == docId) {
                docName = dObj["fullName"].toString();
                docCabinet = dObj["cabinet"].toString();
                break;
            }
        }
        m_appointmentsTable->setItem(i, 1, new QTableWidgetItem(docCabinet));
        m_appointmentsTable->setItem(i, 2, new QTableWidgetItem(docName));

        const int patId = a["patientId"].toInt();
        QString patName = QString("Пациент #%1").arg(patId);
        for (const auto& pv : m_patients) {
            const QJsonObject pObj = pv.toObject();
            if (pObj["id"].toInt() == patId) {
                patName = pObj["fullName"].toString();
                break;
            }
        }
        m_appointmentsTable->setItem(i, 3, new QTableWidgetItem(patName));

        const QString startStr = a.contains("slot")
                                     ? a["slot"].toObject()["start"].toString()
                                     : a["start"].toString();

        const QDateTime dt = QDateTime::fromString(startStr, Qt::ISODate).toLocalTime();
        m_appointmentsTable->setItem(i, 4, new QTableWidgetItem(dt.isValid() ? dt.toString("dd.MM.yyyy HH:mm") : startStr));

        // 0 = Активна, 1 = Выполнена, 2 = Отменена
        int statusCode = 0;
        QString statusText = "Активна";

        if (a.contains("status")) {
            if (a["status"].isString()) {
                statusText = a["status"].toString();
                if (statusText.compare("Отменена", Qt::CaseInsensitive) == 0 ||
                    statusText.compare("Cancelled", Qt::CaseInsensitive) == 0) {
                    statusCode = 2;
                    statusText = "Отменена";
                } else if (statusText.compare("Выполнена", Qt::CaseInsensitive) == 0 ||
                           statusText.compare("Done", Qt::CaseInsensitive) == 0 ||
                           statusText.compare("Completed", Qt::CaseInsensitive) == 0) {
                    statusCode = 1;
                    statusText = "Выполнена";
                } else {
                    statusCode = 0;
                    statusText = "Активна";
                }
            } else {
                statusCode = a["status"].toInt();
                if (statusCode == 2) {
                    statusText = "Отменена";
                } else if (statusCode == 1) {
                    statusText = "Выполнена";
                } else {
                    statusText = "Активна";
                }
            }
        }
        m_appointmentsTable->setItem(i, 5, new QTableWidgetItem(statusText));

        const QBrush* rowBg = &activeBg;
        const QBrush* rowFg = &activeFg;
        if (statusCode == 2) {
            rowBg = &cancelledBg;
            rowFg = &cancelledFg;
        } else if (statusCode == 1) {
            rowBg = &completedBg;
            rowFg = &completedFg;
        }

        for (int col = 0; col < m_appointmentsTable->columnCount(); ++col) {
            if (QTableWidgetItem* cell = m_appointmentsTable->item(i, col)) {
                cell->setBackground(*rowBg);
                cell->setForeground(*rowFg);
            }
        }
    }
}


void MainWindow::onRefreshPatients() {
    QJsonObject req;
    req["type"] = "get_patients";
    m_net->sendRequest(req);
}

void MainWindow::onPatientsReceived(const QJsonObject& resp) {
    if(resp["status"].toString() != "ok") return;
    m_patients = resp["patients"].toArray();
    m_patientCombo->clear();
    for(const auto& v : m_patients) {
        QJsonObject o = v.toObject();
        m_patientCombo->addItem(o["fullName"].toString(), o["id"].toInt());
    }

    if (m_pendingSelectPatientId > 0) {
        int idx = m_patientCombo->findData(m_pendingSelectPatientId);
        if (idx >= 0) {
            m_patientCombo->setCurrentIndex(idx);
        }
        m_pendingSelectPatientId = -1;
    }
}




void MainWindow::onAddDoctorClicked() {
    if (m_specialties.isEmpty() || m_cabinets.isEmpty()) {
        requestCatalogs();
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Регистрация нового врача");
    dlg.setMinimumWidth(380);

    QFormLayout* form = new QFormLayout(&dlg);

    QLineEdit* nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText("Иванов Иван Иванович");
    nameEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(R"(^[А-Яа-яЁёA-Za-z]([А-Яа-яЁёA-Za-z\s\-]*)$)"), &dlg));


    QComboBox* specialtyCombo = new QComboBox(&dlg);
    specialtyCombo->setEditable(false);
    specialtyCombo->addItems(m_specialties);

    QComboBox* cabinetCombo = new QComboBox(&dlg);
    cabinetCombo->setEditable(false);
    cabinetCombo->addItems(m_cabinets);

    form->addRow("ФИО", nameEdit);
    form->addRow("Специальность", specialtyCombo);
    form->addRow("Кабинет", cabinetCombo);

    QDialogButtonBox* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    btns->button(QDialogButtonBox::Ok)->setText("Сохранить");
    btns->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(btns);

    auto isValidFullName = [](const QString& s) {
        const QStringList parts = s.split(' ', Qt::SkipEmptyParts);
        if (parts.size() < 2 || parts.size() > 4) return false;
        for (const QString& part : parts) {
            int letters = 0;
            for (QChar ch : part) {
                if (ch.isLetter()) {
                    ++letters;
                } else if (ch != '-' && ch != '.') {
                    return false;
                }
            }
            if (letters < 2 && !(part.size() == 2 && part.endsWith('.') && letters == 1)) {
                return false;
            }
        }
        return true;
    };

    connect(btns, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString name = nameEdit->text().simplified();
        const QString spec = specialtyCombo->currentText().trimmed();
        const QString cab = cabinetCombo->currentText().trimmed();

        if (!isValidFullName(name)) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите корректное ФИО (минимум фамилию и имя, без цифр)");
            nameEdit->setFocus();
            return;
        }
        if (spec.isEmpty() || cab.isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Справочники специальностей или кабинетов пусты. Попробуйте ещё раз.");
            requestCatalogs();
            return;
        }
        btns->button(QDialogButtonBox::Ok)->setEnabled(false);
        dlg.accept();
    });

    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        QJsonObject req;
        req["type"] = "add_doctor";
        req["fullName"] = nameEdit->text().simplified();
        req["specialty"] = specialtyCombo->currentText().trimmed();
        req["cabinet"] = cabinetCombo->currentText().trimmed();
        m_net->sendRequest(req);
    }
}



void MainWindow::onAddPatientClicked() {
    QDialog dlg(this);
    dlg.setWindowTitle("Регистрация нового пациента");
    dlg.setMinimumWidth(380);

    QFormLayout* form = new QFormLayout(&dlg);

    QLineEdit* nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText("Иванов Иван Иванович");
    nameEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(R"(^[А-Яа-яЁёA-Za-z]([А-Яа-яЁёA-Za-z\s\-]*)$)"), &dlg));

    QDateEdit* birthEdit = new QDateEdit(&dlg);
    birthEdit->setDisplayFormat("dd.MM.yyyy");
    birthEdit->setCalendarPopup(true);
    const QDate today = QDate::currentDate();
    birthEdit->setMinimumDate(today.addYears(-120));
    birthEdit->setMaximumDate(today);

    QLineEdit* policyEdit = new QLineEdit(&dlg);
    policyEdit->setPlaceholderText("16 цифр полиса ОМС");
    policyEdit->setMaxLength(16);
    policyEdit->setValidator(
        new QRegularExpressionValidator(QRegularExpression(R"(\d{0,16})"), &dlg));

    QLineEdit* phoneEdit = new QLineEdit(&dlg);
    phoneEdit->setPlaceholderText("+7 (999) 123 44 33");
    phoneEdit->setInputMask("+7 (999) 999-99-99;_");

    form->addRow("ФИО:", nameEdit);
    form->addRow("Дата рождения:", birthEdit);
    form->addRow("Полис ОМС:", policyEdit);
    form->addRow("Телефон:", phoneEdit);

    QDialogButtonBox* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    btns->button(QDialogButtonBox::Ok)->setText("Сохранить");
    btns->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(btns);

    auto digitsOnly = [](const QString& s) {
        QString out;
        for (QChar ch : s) {
            if (ch.isDigit()) out.append(ch);
        }
        return out;
    };

    auto hasAllSameDigits = [](const QString& s) {
        if (s.isEmpty()) return true;
        for (int i = 1; i < s.size(); ++i) {
            if (s[i] != s[0]) return false;
        }
        return true;
    };

    connect(btns, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString name = nameEdit->text().simplified();
        const QDate birth = birthEdit->date();
        const QString policy = digitsOnly(policyEdit->text());
        QString phoneDigits = digitsOnly(phoneEdit->text());
        if (phoneDigits.size() == 11 && phoneDigits.startsWith('8')) {
            phoneDigits[0] = '7';
        }

        const QStringList parts = name.split(' ', Qt::SkipEmptyParts);
        if (name.isEmpty() || parts.size() < 2) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите корректное ФИО пациента (минимум фамилию и имя)");
            nameEdit->setFocus();
            return;
        }
        if (!birth.isValid() || birth > QDate::currentDate() ||
            birth < QDate::currentDate().addYears(-120)) {
            QMessageBox::warning(&dlg, "Ошибка", "Укажите корректную дату рождения");
            birthEdit->setFocus();
            return;
        }
        if (policy.size() != 16 || hasAllSameDigits(policy)) {
            QMessageBox::warning(&dlg, "Ошибка", "Полис ОМС должен содержать 16 цифр без повторов");
            policyEdit->setFocus();
            return;
        }
        if (phoneDigits.size() != 11 || !phoneDigits.startsWith('7') ||
            hasAllSameDigits(phoneDigits.mid(1))) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите корректный 11-значный номер телефона");
            phoneEdit->setFocus();
            return;
        }
        btns->button(QDialogButtonBox::Ok)->setEnabled(false);
        dlg.accept();
    });

    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        if (!m_net) {
            QMessageBox::warning(this, "Ошибка", "Нет подключения к серверу");
            return;
        }
        QString phoneDigits = digitsOnly(phoneEdit->text());
        if (phoneDigits.size() == 11 && phoneDigits.startsWith('8')) {
            phoneDigits[0] = '7';
        }

        QJsonObject req;
        req["type"] = "add_patient";
        req["fullName"] = nameEdit->text().simplified();
        req["birth"] = birthEdit->date().toString(Qt::ISODate);
        req["policy"] = digitsOnly(policyEdit->text());
        req["phone"] = phoneDigits;
        m_net->sendRequest(req);
    }
}

void MainWindow::onShowAllAppointmentsClicked() {
    if (!m_net) {
        return;
    }

    if (m_patientCombo) {
        const QSignalBlocker blocker(m_patientCombo);
        m_patientCombo->setCurrentIndex(-1);
    }

    QJsonObject req;
    req["type"] = "get_all_appointments";
    m_net->sendRequest(req);
    updateStatus("Запрос всех записей клиники...");
}

void MainWindow::requestCatalogs() {
    if (!m_net) return;

    QJsonObject reqSpec;
    reqSpec["type"] = "get_specialties";
    m_net->sendRequest(reqSpec);

    QJsonObject reqCab;
    reqCab["type"] = "get_cabinets";
    m_net->sendRequest(reqCab);
}

void MainWindow::onSpecialtiesReceived(const QJsonObject& resp) {
    if (resp["status"].toString() != "ok") return;

    m_specialties.clear();
    const QJsonArray arr = resp["specialties"].toArray();
    for (const auto& v : arr) {
        const QString s = v.isObject()
        ? v.toObject()["name"].toString().trimmed()
        : v.toString().trimmed();
        if (!s.isEmpty() && !m_specialties.contains(s)) {
            m_specialties.append(s);
        }
    }
    m_specialties.sort(Qt::CaseInsensitive);
}

void MainWindow::onCabinetsReceived(const QJsonObject& resp) {
    if (resp["status"].toString() != "ok") return;

    m_cabinets.clear();
    const QJsonArray arr = resp["cabinets"].toArray();
    for (const auto& v : arr) {
        const QString c = v.isObject()
        ? v.toObject()["code"].toString().trimmed()
        : v.toString().trimmed();
        if (!c.isEmpty() && !m_cabinets.contains(c)) {
            m_cabinets.append(c);
        }
    }
    m_cabinets.sort(Qt::CaseInsensitive);
}

void MainWindow::onCompleteClicked() {
    int row = m_appointmentsTable->currentRow();
    if (row < 0) return;
    int id = m_appointmentsTable->item(row, 0)->text().toInt();
    QJsonObject req;
    req["type"] = "complete";
    req["appointmentId"] = id;
    m_net->sendRequest(req);
}





