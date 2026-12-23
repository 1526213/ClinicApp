#pragma once
#include <QMainWindow>
#include <QTableWidget>
#include <QComboBox>
#include <QListWidget>
#include <QStringList>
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
    void onShowAllAppointmentsClicked();

    void onSpecialtiesReceived(const QJsonObject& resp);
    void onCabinetsReceived(const QJsonObject& resp);

    void onCompleteClicked();



private:
    void updateStatus(const QString& msg);

    NetworkClient* m_net = nullptr;


    QComboBox* m_doctorCombo = nullptr;
    QComboBox* m_patientCombo = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_addPatientBtn = nullptr;
    QPushButton* m_addDoctorBtn = nullptr;
    QPushButton* m_showAllAppointmentsBtn = nullptr;


    QCheckBox* m_filterDateCheck = nullptr;
    QDateEdit* m_slotDateEdit = nullptr;
    QListWidget* m_slotsList = nullptr;
    QPushButton* m_bookBtn = nullptr;


    QTableWidget* m_appointmentsTable = nullptr;
    QPushButton* m_cancelBtn = nullptr;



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

    void requestCatalogs();
    QStringList m_specialties;
    QStringList m_cabinets;

    QPushButton* m_completeBtn = nullptr;
};




