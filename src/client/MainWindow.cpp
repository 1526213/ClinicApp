#include "client/MainWindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QJsonArray>
#include <QHeaderView>
#include <QDateTime>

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
    m_appointmentsTable = new QTableWidget(0, 5, appGroup);
    m_appointmentsTable->setHorizontalHeaderLabels(
        {"Id", "Врач", "Пациент", "Дата/время", "Статус"});

    QHeaderView* header = m_appointmentsTable->horizontalHeader();
    header->setStretchLastSection(false);

    m_appointmentsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_appointmentsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_appointmentsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_appointmentsTable->verticalHeader()->setVisible(false);

    header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(1, QHeaderView::Stretch);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    header->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(4, QHeaderView::ResizeToContents);



    m_cancelBtn = new QPushButton("Отменить запись", appGroup);
    appLay->addWidget(m_appointmentsTable);
    appLay->addWidget(m_cancelBtn);




    m_scheduleGroup = new QGroupBox("Панель — Открытие расписания", central);
    QVBoxLayout* scheduleMainLay = new QVBoxLayout(m_scheduleGroup);
    QHBoxLayout* scheduleControlsLay = new QHBoxLayout;

    m_scheduleDoctorCombo = new QComboBox(m_scheduleGroup);
    m_fromDateEdit = new QDateEdit(QDate::currentDate(), m_scheduleGroup);
    m_fromDateEdit->setCalendarPopup(true);
    m_fromDateEdit->setDisplayFormat("dd.MM.yyyy");

    m_toDateEdit = new QDateEdit(QDate::currentDate().addDays(7), m_scheduleGroup);
    m_toDateEdit->setCalendarPopup(true);
    m_toDateEdit->setDisplayFormat("dd.MM.yyyy");

    m_startTimeEdit = new QTimeEdit(QTime(9, 0), m_scheduleGroup);
    m_startTimeEdit->setDisplayFormat("HH:mm");
    m_endTimeEdit = new QTimeEdit(QTime(15, 0), m_scheduleGroup);
    m_endTimeEdit->setDisplayFormat("HH:mm");

    m_stepSpin = new QSpinBox(m_scheduleGroup);
    m_stepSpin->setRange(10, 120);
    m_stepSpin->setSingleStep(5);
    m_stepSpin->setValue(30);
    m_stepSpin->setSuffix(" мин");

    m_generateBtn = new QPushButton("Открыть запись", m_scheduleGroup);
    m_allAppsBtn = new QPushButton("Все записи клиники", m_scheduleGroup);

    scheduleControlsLay->addWidget(new QLabel("Врач:", m_scheduleGroup));
    scheduleControlsLay->addWidget(m_scheduleDoctorCombo, 1);
    scheduleControlsLay->addWidget(new QLabel("С:", m_scheduleGroup));
    scheduleControlsLay->addWidget(m_fromDateEdit);
    scheduleControlsLay->addWidget(new QLabel("По:", m_scheduleGroup));
    scheduleControlsLay->addWidget(m_toDateEdit);
    scheduleControlsLay->addWidget(new QLabel("Часы:", m_scheduleGroup));
    scheduleControlsLay->addWidget(m_startTimeEdit);
    scheduleControlsLay->addWidget(new QLabel("-", m_scheduleGroup));
    scheduleControlsLay->addWidget(m_endTimeEdit);
    scheduleControlsLay->addWidget(m_stepSpin);
    scheduleControlsLay->addWidget(m_generateBtn);
    scheduleControlsLay->addWidget(m_allAppsBtn);

    scheduleMainLay->addLayout(scheduleControlsLay);


    m_statusLabel = new QLabel("Готово", central);


    QHBoxLayout* row = new QHBoxLayout;
    row->addWidget(slotGroup, 2);
    row->addWidget(appGroup, 3);
    mainlay->addWidget(topGroup);
    mainlay->addLayout(row);
    mainlay->addWidget(m_scheduleGroup);
    mainlay->addWidget(m_statusLabel);

    setCentralWidget(central);
    setWindowTitle("Клиника - запись к врачу");
    resize(1050, 650);

    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::onRefreshDoctors);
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


    connect(m_generateBtn, &QPushButton::clicked, this, &MainWindow::onGenerateSlotsClicked);
    connect(m_allAppsBtn, &QPushButton::clicked, this, &MainWindow::onShowAllAppointmentsClicked);

    m_net = new NetworkClient(this);
    connect(m_net, &NetworkClient::connected, this, [this]() {
        updateStatus("Подключено к серверу");
        onRefreshDoctors();
        onRefreshPatients();
        onRefreshAppointments();
    });

    connect(m_net, &NetworkClient::responseReceived, this, [this](const QJsonObject& r){
        const QString t = r["type"].toString();
        if(t == "doctors") {
            onDoctorReceived(r);
        }
        else if(t == "slots") {
            onSlotsReceived(r);
        }
        else if(t == "appointments" || t == "all_appointments") {
            onAppointmentsReceived(r);
        }
        else if(t == "patients") {
            onPatientsReceived(r);
        }

        else if (t == "patient_added") {
            if (r["status"].toString() == "ok") {
                QJsonObject pat = r["patient"].toObject();
                m_pendingSelectPatientId = pat["id"].toInt();
                updateStatus("Пациент добавлен: " + pat["fullName"].toString());
                onRefreshPatients();
            } else {
                updateStatus("Ошибка: " + r["message"].toString());
            }
        }

        else {
            onResponse(r);
        }
    });

    connect(m_net, &NetworkClient::errorOccurred, this, [this](const QString& e){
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
    if(resp["status"].toString() != "ok") return;
    m_doctors = resp["doctors"].toArray();
    m_doctorCombo->clear();
    m_scheduleDoctorCombo->clear();
    for (const auto& v : m_doctors) {
        auto o = v.toObject();
        int id = o["id"].toInt();
        m_doctorCombo->addItem(QString("%1 - %2 (%3)").arg(
                                   o["fullName"].toString(), o["specialty"].toString(), o["cabinet"].toString()), id);
        m_scheduleDoctorCombo->addItem(o["fullName"].toString(), id);
    }
    updateStatus(QString("Загружено врачей: %1").arg(m_doctors.size()));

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

    bool filterEnabled = m_filterDateCheck->isChecked();
    QDate targetDate = m_slotDateEdit->date();

    for (int i = 0; i < m_currentSlots.size(); ++i) {
        QJsonObject o = m_currentSlots[i].toObject();
        QDateTime dt = QDateTime::fromString(o["start"].toString(), Qt::ISODate);

        if (filterEnabled && dt.date() != targetDate) {
            continue;
        }

        m_slotsList->addItem(dt.toString("dd.MM.yyyy HH:mm"));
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

    onRefreshAppointments();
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
    if(resp["status"].toString() != "ok") return;

    QJsonArray apps = resp["appointments"].toArray();
    m_appointmentsTable->setRowCount(0);

    for(int i=0; i < apps.size(); ++i) {
        QJsonObject a = apps[i].toObject();
        m_appointmentsTable->insertRow(i);
        m_appointmentsTable->setItem(i,0, new QTableWidgetItem(QString::number(a["id"].toInt())));

        int docId = a["doctorId"].toInt();
        QString docName = QString("Врач #%1").arg(docId);
        for(const auto& dv : m_doctors) {
            QJsonObject  dObj = dv.toObject();
            if(dObj["id"].toInt() == docId) {
                docName = dObj["fullName"].toString();
                break;
            }
        }

        m_appointmentsTable->setItem(i, 1, new QTableWidgetItem(docName));

        int patId = a["patientId"].toInt();
        QString patName = QString("Пациент #%1").arg(patId);
        for (const auto& pv : m_patients) {
            QJsonObject pObj = pv.toObject();
            if (pObj["id"].toInt() == patId) {
                patName = pObj["fullName"].toString();
                break;
            }
        }
        m_appointmentsTable->setItem(i, 2, new QTableWidgetItem(patName));


        QString startStr;
        if(a.contains("slot")) {
            startStr = a["slot"].toObject()["start"].toString();
        } else {
            startStr = a["start"].toString();
        }

        QString formattedDate = QDateTime::fromString(startStr, Qt::ISODate).toString("dd.MM.yyyy HH:mm");
        m_appointmentsTable->setItem(i, 3, new QTableWidgetItem(formattedDate));

        QString status;
        if(a.contains("status")) {
            status = a["status"].toString();
        } else {
            status = "Активна";
        }
        m_appointmentsTable->setItem(i, 4, new QTableWidgetItem(status));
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



void MainWindow::onShowAllAppointmentsClicked() {
    QJsonObject req;
    req["type"] = "get_all_appointments";
    m_net->sendRequest(req);
}

void MainWindow::onAddDoctorClicked() {
    QDialog dlg(this);
    dlg.setWindowTitle("Регистрация нового врача");
    dlg.setMinimumWidth(380);

    QFormLayout* form = new QFormLayout(&dlg);

    QLineEdit* nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText("Иванов Иван Иванович");

    QLineEdit* specialtyEdit = new QLineEdit(&dlg);
    specialtyEdit->setPlaceholderText("Хирург");

    QLineEdit* cabinetEdit = new QLineEdit(&dlg);
    cabinetEdit->setPlaceholderText("312");

    form->addRow("ФИО",nameEdit);
    form->addRow("Специальность",specialtyEdit);
    form->addRow("Кабинет",cabinetEdit);

    QDialogButtonBox* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    btns->button(QDialogButtonBox::Ok)->setText("Сохранить");
    btns->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(btns);

    connect(btns, &QDialogButtonBox::accepted, &dlg, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите ФИО врача");
            nameEdit->setFocus();
            return;
        }
        if (specialtyEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите специальность врача");
            specialtyEdit->setFocus();
            return;
        }
        if (cabinetEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите номер кабинета врача");
            cabinetEdit->setFocus();
            return;
        }
        dlg.accept();
    });

    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if(dlg.exec() == QDialog::Accepted) {
        QJsonObject req;
        req["type"] = "add_doctor";
        req["fullName"] = nameEdit->text().trimmed();
        req["specialty"] = specialtyEdit->text().trimmed();
        req["cabinet"] = cabinetEdit->text().trimmed();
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

    QDateEdit* birthEdit = new QDateEdit(&dlg);
    birthEdit->setDisplayFormat("dd.MM.yyyy");
    birthEdit->setCalendarPopup(true);
    birthEdit->setMaximumDate(QDate::currentDate());

    QLineEdit* policyEdit = new QLineEdit(&dlg);
    policyEdit->setPlaceholderText("16 цифр полиса ОМС");
    policyEdit->setMaxLength(16);

    QLineEdit* phoneEdit = new QLineEdit(&dlg);
    phoneEdit->setPlaceholderText("+7 (999) 123 44 33");

    form->addRow("ФИО:", nameEdit);
    form->addRow("Дата рождения:", birthEdit);
    form->addRow("Полис ОМС:", policyEdit);
    form->addRow("Телефон:", phoneEdit);

    QDialogButtonBox* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    btns->button(QDialogButtonBox::Ok)->setText("Сохранить");
    btns->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(btns);

    connect(btns, &QDialogButtonBox::accepted, &dlg, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите ФИО пациента");
            nameEdit->setFocus();
            return;
        }
        if (policyEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите номер полиса ОМС");
            policyEdit->setFocus();
            return;
        }
        if (birthEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите дату рождения");
            birthEdit->setFocus();
            return;
        }
        if (phoneEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, "Ошибка", "Введите номер телефона");
            phoneEdit->setFocus();
            return;
        }


        dlg.accept();
    });

    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if(dlg.exec() == QDialog::Accepted) {
        QJsonObject req;
        req["type"] = "add_patient";
        req["fullName"] = nameEdit->text().trimmed();
        req["birth"] = birthEdit->date().toString(Qt::ISODate);
        req["policy"] = policyEdit->text().trimmed();
        req["phone"] = phoneEdit->text().trimmed();
        m_net->sendRequest(req);
    }
}

void MainWindow::onGenerateSlotsClicked() {
    int docId = m_scheduleDoctorCombo->currentData().toInt();
    if (docId <= 0) return;

    QJsonObject req;
    req["type"] = "generate_slots";
    req["doctorId"] = docId;
    req["fromDate"] = m_fromDateEdit->date().toString(Qt::ISODate);
    req["toDate"] = m_toDateEdit->date().toString(Qt::ISODate);
    req["startTime"] = m_startTimeEdit->time().toString("HH:mm");
    req["endTime"] = m_endTimeEdit->time().toString("HH:mm");
    req["stepMinutes"] = m_stepSpin->value();
    m_net->sendRequest(req);
}




