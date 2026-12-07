#pragma once
#include <QMainWindow>
#include <QTableWidget>
#include <QComboBox>
#include <QListWidget>
#include <QPushButton>
#include <QGroupBox>
#include <QLabel>
#include <QDateEdit>
#include <QTimeEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QJsonArray>
#include <QJsonObject>
#include "client/NetworkClient.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
private slots:
    void onDoctorReceived(const QJsonObject& resp);
    void onPatientsReceived(const QJsonObject& resp);
    void onSlotsReceived(const QJsonObject& resp);
    void onAppointmentsReceived(const QJsonObject& resp);
    void onResponse(const QJsonObject& resp);

    void onRefreshDoctors();
    void onRefreshPatients();
    void onRefreshAppointments();
    void onDoctorChanged(int idx);
    void onFilterSlotsByDate();
    void onBookClicked();
    void onCancelClicked();
    void onAddDoctorClicked();
    void onAddPatientClicked();


    void onGenerateSlotsClicked();
    void onShowAllAppointmentsClicked();

private:
    void updateStatus(const QString& msg);

    NetworkClient* m_net = nullptr;


    QComboBox* m_doctorCombo = nullptr;
    QComboBox* m_patientCombo = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_addPatientBtn = nullptr;
    QPushButton* m_addDoctorBtn = nullptr;


    QCheckBox* m_filterDateCheck = nullptr;
    QDateEdit* m_slotDateEdit = nullptr;
    QListWidget* m_slotsList = nullptr;
    QPushButton* m_bookBtn = nullptr;


    QTableWidget* m_appointmentsTable = nullptr;
    QPushButton* m_cancelBtn = nullptr;


    QGroupBox* m_scheduleGroup = nullptr;
    QComboBox* m_scheduleDoctorCombo = nullptr;
    QDateEdit* m_fromDateEdit = nullptr;
    QDateEdit* m_toDateEdit = nullptr;
    QTimeEdit* m_startTimeEdit = nullptr;
    QTimeEdit* m_endTimeEdit = nullptr;
    QSpinBox* m_stepSpin = nullptr;
    QPushButton* m_generateBtn = nullptr;
    QPushButton* m_allAppsBtn = nullptr;

    QLabel* m_statusLabel = nullptr;

    QJsonArray m_doctors;
    QJsonArray m_patients;
    QJsonArray m_currentSlots;
    QVector<int> m_filteredSlotIndex;

    int m_pendingSelectPatientId = -1;
};




