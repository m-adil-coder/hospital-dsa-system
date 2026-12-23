#ifndef DATABASE_H
#define DATABASE_H

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <utility>
#include "sqlite3.h"
#ifdef USE_POSTGRES
#include <libpq-fe.h>
#endif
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
#ifdef USE_POSTGRES
    PGconn* pg;
#endif
    bool usePg;

    void execSQL(const string& sql) {
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            cerr << "SQLite Error: " << (errMsg ? errMsg : "unknown") << endl;
            sqlite3_free(errMsg);
        }
    }

#ifdef USE_POSTGRES
    void execPG(const string& sql) {
        PGresult* res = PQexec(pg, sql.c_str());
        if (PQresultStatus(res) != PGRES_COMMAND_OK) {
            cerr << "PostgreSQL Error: " << PQerrorMessage(pg) << endl;
        }
        PQclear(res);
    }

    bool ensurePgConnected() {
        if (!usePg) return false;
        if (pg && PQstatus(pg) == CONNECTION_OK) return true;
        const char* url = getenv("DATABASE_URL");
        if (!url || !*url) return false;
        if (pg) PQfinish(pg);
        pg = PQconnectdb(url);
        return pg && PQstatus(pg) == CONNECTION_OK;
    }
#endif

public:
    Database(const string& dbPath = "hospital.db") : db(nullptr), usePg(false) {
#ifdef USE_POSTGRES
        pg = nullptr;
        const char* pgUrl = getenv("DATABASE_URL");
        if (pgUrl && *pgUrl) {
            pg = PQconnectdb(pgUrl);
            if (PQstatus(pg) == CONNECTION_OK) {
                usePg = true;
                cout << "Connected to PostgreSQL Cloud Database!" << endl;
                execPG(
                    "CREATE TABLE IF NOT EXISTS patients ("
                    "id INTEGER PRIMARY KEY,"
                    "cnic TEXT NOT NULL,"
                    "name TEXT NOT NULL,"
                    "age INTEGER,"
                    "condition TEXT,"
                    "severity INTEGER,"
                    "department TEXT,"
                    "bill_amount DOUBLE PRECISION,"
                    "is_admitted INTEGER,"
                    "queue_status TEXT,"
                    "updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
                    "synced INTEGER DEFAULT 1"
                    ");"
                );
                execPG(
                    "CREATE TABLE IF NOT EXISTS prescriptions ("
                    "id SERIAL PRIMARY KEY,"
                    "patient_id INTEGER NOT NULL,"
                    "date TEXT,"
                    "medicine TEXT,"
                    "doctor_notes TEXT,"
                    "updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
                    "synced INTEGER DEFAULT 1"
                    ");"
                );
                return;
            } else {
                cerr << "PostgreSQL connection failed, falling back to SQLite: "
                     << PQerrorMessage(pg) << endl;
                PQfinish(pg);
                pg = nullptr;
            }
        }
#endif
        if (sqlite3_open(dbPath.c_str(), &db) != SQLITE_OK) {
            cerr << "Cannot open SQLite database: " << sqlite3_errmsg(db) << endl;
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

        sqlite3_exec(db, "ALTER TABLE patients ADD COLUMN updated_at TEXT DEFAULT CURRENT_TIMESTAMP;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE patients ADD COLUMN synced INTEGER DEFAULT 0;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE prescriptions ADD COLUMN updated_at TEXT DEFAULT CURRENT_TIMESTAMP;", nullptr, nullptr, nullptr);
        sqlite3_exec(db, "ALTER TABLE prescriptions ADD COLUMN synced INTEGER DEFAULT 0;", nullptr, nullptr, nullptr);
    }

    ~Database() {
#ifdef USE_POSTGRES
        if (pg) PQfinish(pg);
#endif
        if (db) sqlite3_close(db);
    }

    string getEngineName() const {
        return usePg ? "postgresql" : "sqlite";
    }

    void savePatient(const Patient& p, const string& queueStatus, int synced = 0) {
#ifdef USE_POSTGRES
        if (ensurePgConnected()) {
            string idS = to_string(p.id);
            string ageS = to_string(p.age);
            string sevS = to_string(p.severity);
            string billS = to_string(p.billAmount);
            string admS = p.isAdmitted ? "1" : "0";
            string syncS = to_string(synced);
            const char* params[11] = {
                idS.c_str(), p.cnic.c_str(), p.name.c_str(), ageS.c_str(),
                p.condition.c_str(), sevS.c_str(), p.department.c_str(),
                billS.c_str(), admS.c_str(), queueStatus.c_str(), syncS.c_str()
            };
            const char* sql =
                "INSERT INTO patients "
                "(id, cnic, name, age, condition, severity, department, bill_amount, is_admitted, queue_status, updated_at, synced) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, CURRENT_TIMESTAMP, $11) "
                "ON CONFLICT (id) DO UPDATE SET "
                "cnic=EXCLUDED.cnic, name=EXCLUDED.name, age=EXCLUDED.age, condition=EXCLUDED.condition, "
                "severity=EXCLUDED.severity, department=EXCLUDED.department, bill_amount=EXCLUDED.bill_amount, "
                "is_admitted=EXCLUDED.is_admitted, queue_status=EXCLUDED.queue_status, "
                "updated_at=CURRENT_TIMESTAMP, synced=EXCLUDED.synced;";
            PGresult* res = PQexecParams(pg, sql, 11, nullptr, params, nullptr, nullptr, 0);
            PQclear(res);
            return;
        }
#endif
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
#ifdef USE_POSTGRES
        if (ensurePgConnected()) {
            string admS = isAdmitted ? "1" : "0";
            string idS = to_string(id);
            const char* params[3] = { admS.c_str(), queueStatus.c_str(), idS.c_str() };
            const char* sql = "UPDATE patients SET is_admitted = $1, queue_status = $2, updated_at = CURRENT_TIMESTAMP WHERE id = $3;";
            PGresult* res = PQexecParams(pg, sql, 3, nullptr, params, nullptr, nullptr, 0);
            PQclear(res);
            return;
        }
#endif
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
#ifdef USE_POSTGRES
        if (ensurePgConnected()) {
            string pidS = to_string(patientId);
            string syncS = to_string(synced);
            const char* params[5] = { pidS.c_str(), date.c_str(), medicine.c_str(), notes.c_str(), syncS.c_str() };
            const char* sql = "INSERT INTO prescriptions (patient_id, date, medicine, doctor_notes, updated_at, synced) VALUES ($1, $2, $3, $4, CURRENT_TIMESTAMP, $5);";
            PGresult* res = PQexecParams(pg, sql, 5, nullptr, params, nullptr, nullptr, 0);
            PQclear(res);
            return;
        }
#endif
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
        int maxId = 99;

#ifdef USE_POSTGRES
        if (ensurePgConnected()) {
            PGresult* resP = PQexec(pg,
                "SELECT id, cnic, name, age, condition, severity, department, bill_amount, is_admitted, queue_status "
                "FROM patients ORDER BY id ASC;");
            if (PQresultStatus(resP) == PGRES_TUPLES_OK) {
                int rows = PQntuples(resP);
                for (int i = 0; i < rows; ++i) {
                    Patient p;
                    p.id = stoi(PQgetvalue(resP, i, 0));
                    p.cnic = PQgetvalue(resP, i, 1);
                    p.name = PQgetvalue(resP, i, 2);
                    p.age = stoi(PQgetvalue(resP, i, 3));
                    p.condition = PQgetvalue(resP, i, 4);
                    p.severity = stoi(PQgetvalue(resP, i, 5));
                    p.department = PQgetvalue(resP, i, 6);
                    p.billAmount = stod(PQgetvalue(resP, i, 7));
                    p.isAdmitted = stoi(PQgetvalue(resP, i, 8)) != 0;
                    string queueStatus = PQgetvalue(resP, i, 9);
                    p.historyHead = p.historyTail = nullptr;

                    if (p.id > maxId) maxId = p.id;
                    masterBST.insertBST(p);
                    if (queueStatus == "EMERGENCY") emergencyQueue.insertEmergency(p);
                    else if (queueStatus == "OPD") opdQueue.enqueueOPD(p);
                    if (p.isAdmitted) wardList.admitPatient(p);
                }
            }
            PQclear(resP);
            nextPatientId = maxId + 1;

            PGresult* resPr = PQexec(pg,
                "SELECT patient_id, date, medicine, doctor_notes FROM prescriptions ORDER BY id ASC;");
            if (PQresultStatus(resPr) == PGRES_TUPLES_OK) {
                int rows = PQntuples(resPr);
                for (int i = 0; i < rows; ++i) {
                    int pid = stoi(PQgetvalue(resPr, i, 0));
                    string date = PQgetvalue(resPr, i, 1);
                    string med = PQgetvalue(resPr, i, 2);
                    string notes = PQgetvalue(resPr, i, 3);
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
            }
            PQclear(resPr);
            return;
        }
#endif

        if (!db) return;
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
