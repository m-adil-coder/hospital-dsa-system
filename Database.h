#ifndef DATABASE_H
#define DATABASE_H

#include <iostream>
#include <string>
#include "sqlite3.h"
#include "Patient.h"
#include "PriorityQueue.h"
#include "PatientQueue.h"
#include "WardList.h"
#include "HistoryDLL.h"
#include "PatientBST.h"

using namespace std;

class Database {
private:
    sqlite3* db;

    void execSQL(const string& sql) {
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            cerr << "SQL Error: " << (errMsg ? errMsg : "unknown") << endl;
            sqlite3_free(errMsg);
        }
    }

public:
    Database(const string& dbPath = "hospital.db") : db(nullptr) {
        if (sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK) {
            cerr << "Cannot open database: " << sqlite3_errmsg(db) << endl;
            return;
        }

        execSQL(
            "CREATE TABLE IF NOT EXISTS patients ("
            "id INTEGER PRIMARY KEY,"
            "cnic TEXT NOT NULL,"
            "name TEXT NOT NULL,"
            "age INTEGER,"
            "condition TEXT,"
            "severity INTEGER,"
            "department TEXT,"
            "bill_amount REAL,"
            "is_admitted INTEGER,"
            "queue_status TEXT,"
            "updated_at TEXT DEFAULT CURRENT_TIMESTAMP,"
            "synced INTEGER DEFAULT 0"
            ");"
        );

        execSQL(
            "CREATE TABLE IF NOT EXISTS prescriptions ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "patient_id INTEGER NOT NULL,"
            "date TEXT,"
            "medicine TEXT,"
            "doctor_notes TEXT,"
            "updated_at TEXT DEFAULT CURRENT_TIMESTAMP,"
            "synced INTEGER DEFAULT 0"
            ");"
        );

        // Safely add sync columns if upgrading an existing hospital.db
        sqlite3_exec(db, "ALTER TABLE patients ADD COLUMN updated_at TEXT DEFAULT CURRENT_TIMESTAMP;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE patients ADD COLUMN synced INTEGER DEFAULT 0;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE prescriptions ADD COLUMN updated_at TEXT DEFAULT CURRENT_TIMESTAMP;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE prescriptions ADD COLUMN synced INTEGER DEFAULT 0;", nullptr, nullptr, nullptr);
    }

    ~Database() {
        if (db) sqlite3_close(db);
    }

    void savePatient(const Patient& p, const string& queueStatus, int synced = 0) {
        if (!db) return;
        const char* sql =
            "INSERT OR REPLACE INTO patients "
            "(id, cnic, name, age, condition, severity, department, bill_amount, is_admitted, queue_status, updated_at, synced) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, CURRENT_TIMESTAMP, ?);";

        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, p.id);
            sqlite3_bind_text(stmt, 2, p.cnic.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, p.name.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 4, p.age);
            sqlite3_bind_text(stmt, 5, p.condition.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 6, p.severity);
            sqlite3_bind_text(stmt, 7, p.department.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_double(stmt, 8, p.billAmount);
            sqlite3_bind_int(stmt, 9, p.isAdmitted ? 1 : 0);
            sqlite3_bind_text(stmt, 10, queueStatus.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 11, synced);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
    }

    void updatePatientStatus(int id, bool isAdmitted, const string& queueStatus) {
        if (!db) return;
        const char* sql = "UPDATE patients SET is_admitted = ?, queue_status = ?, updated_at = CURRENT_TIMESTAMP, synced = 0 WHERE id = ?;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, isAdmitted ? 1 : 0);
            sqlite3_bind_text(stmt, 2, queueStatus.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 3, id);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
    }

    void savePrescription(int patientId, const string& date, const string& medicine, const string& notes, int synced = 0) {
        if (!db) return;
        const char* sql = "INSERT INTO prescriptions (patient_id, date, medicine, doctor_notes, updated_at, synced) VALUES (?, ?, ?, ?, CURRENT_TIMESTAMP, ?);";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, patientId);
            sqlite3_bind_text(stmt, 2, date.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, medicine.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, notes.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 5, synced);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
    }

    vector<pair<Patient, string>> getUnsyncedPatients() {
        vector<pair<Patient, string>> list;
        if (!db) return list;
        const char* sql =
            "SELECT id, cnic, name, age, condition, severity, department, bill_amount, is_admitted, queue_status "
            "FROM patients WHERE synced = 0;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                Patient p;
                p.id = sqlite3_column_int(stmt, 0);
                p.cnic = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                p.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                p.age = sqlite3_column_int(stmt, 3);
                p.condition = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
                p.severity = sqlite3_column_int(stmt, 5);
                p.department = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
                p.billAmount = sqlite3_column_double(stmt, 7);
                p.isAdmitted = sqlite3_column_int(stmt, 8) != 0;
                const char* qs = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
                p.historyHead = p.historyTail = nullptr;
                list.push_back({p, qs ? qs : "NONE"});
            }
            sqlite3_finalize(stmt);
        }
        return list;
    }

    struct SyncPresc { int rowId; int patientId; string date; string medicine; string notes; };
    vector<SyncPresc> getUnsyncedPrescriptions() {
        vector<SyncPresc> list;
        if (!db) return list;
        const char* sql = "SELECT id, patient_id, date, medicine, doctor_notes FROM prescriptions WHERE synced = 0;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                SyncPresc sp;
                sp.rowId = sqlite3_column_int(stmt, 0);
                sp.patientId = sqlite3_column_int(stmt, 1);
                sp.date = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                sp.medicine = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
                sp.notes = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
                list.push_back(sp);
            }
            sqlite3_finalize(stmt);
        }
        return list;
    }

    void markAllSynced(const vector<int>& patientIds, const vector<int>& prescRowIds) {
        if (!db) return;
        for (int id : patientIds) {
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(db, "UPDATE patients SET synced = 1 WHERE id = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(stmt, 1, id);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }
        for (int rid : prescRowIds) {
            sqlite3_stmt* stmt;
            if (sqlite3_prepare_v2(db, "UPDATE prescriptions SET synced = 1 WHERE id = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(stmt, 1, rid);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }
    }

    void loadAllData(PatientBST& masterBST,
                     PriorityQueue& emergencyQueue,
                     PatientQueue& opdQueue,
                     WardList& wardList,
                     HistoryDLL& historyManager,
                     int& nextPatientId) {
        if (!db) return;

        int maxId = 99;
        const char* sqlPatients =
            "SELECT id, cnic, name, age, condition, severity, department, bill_amount, is_admitted, queue_status "
            "FROM patients ORDER BY id ASC;";

        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sqlPatients, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                Patient p;
                p.id = sqlite3_column_int(stmt, 0);
                p.cnic = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                p.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                p.age = sqlite3_column_int(stmt, 3);
                p.condition = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
                p.severity = sqlite3_column_int(stmt, 5);
                p.department = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
                p.billAmount = sqlite3_column_double(stmt, 7);
                p.isAdmitted = sqlite3_column_int(stmt, 8) != 0;
                const char* qStatusPtr = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
                string queueStatus = qStatusPtr ? qStatusPtr : "NONE";

                p.historyHead = nullptr;
                p.historyTail = nullptr;

                if (p.id > maxId) maxId = p.id;
                masterBST.insertBST(p);

                if (queueStatus == "EMERGENCY") {
                    emergencyQueue.insertEmergency(p);
                } else if (queueStatus == "OPD") {
                    opdQueue.enqueueOPD(p);
                }

                if (p.isAdmitted) {
                    wardList.admitPatient(p);
                }
            }
            sqlite3_finalize(stmt);
        }
        nextPatientId = maxId + 1;

        // Load prescriptions into patient Doubly Linked Lists
        const char* sqlPresc =
            "SELECT patient_id, date, medicine, doctor_notes FROM prescriptions ORDER BY id ASC;";
        if (sqlite3_prepare_v2(db, sqlPresc, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                int pid = sqlite3_column_int(stmt, 0);
                string date = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                string med = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                string notes = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));

                Patient* p = masterBST.searchByID(pid);
                if (p != nullptr) {
                    historyManager.addPrescription(p, date, med, notes);
                    Patient* wardP = wardList.findAdmitted(pid);
                    if (wardP != nullptr) {
                        wardP->historyHead = p->historyHead;
                        wardP->historyTail = p->historyTail;
                    }
                }
            }
            sqlite3_finalize(stmt);
        }
    }
};

#endif
