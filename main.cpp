#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#include "httplib.h"
#include "json.hpp"

#include "Patient.h"
#include "PriorityQueue.h"
#include "PatientQueue.h"
#include "ActionStack.h"
#include "WardList.h"
#include "HistoryDLL.h"
#include "PatientBST.h"
#include "Graph.h"
#include "Database.h"

using json = nlohmann::json;
using namespace std;

// Global DSA instances protected by a mutex for thread-safe HTTP handling
mutex dsaMutex;
PriorityQueue emergencyQueue;
PatientQueue opdQueue;
ActionStack actionStack;
WardList wardList;
HistoryDLL historyManager;
PatientBST masterBST;
Graph cityGraph;
Database db("hospital.db");
int nextPatientId = 100;

json prescriptionToJson(const PrescriptionNode& node) {
    return {
        {"date", node.date},
        {"medicine", node.medicine},
        {"doctorNotes", node.doctorNotes}
    };
}

json patientToJson(const Patient& p) {
    json prescriptions = json::array();
    PrescriptionNode* curr = p.historyHead;
    while (curr != nullptr) {
        prescriptions.push_back(prescriptionToJson(*curr));
        curr = curr->next;
    }

    return {
        {"id", p.id},
        {"cnic", p.cnic},
        {"name", p.name},
        {"age", p.age},
        {"condition", p.condition},
        {"severity", p.severity},
        {"department", p.department},
        {"billAmount", p.billAmount},
        {"isAdmitted", p.isAdmitted},
        {"prescriptions", prescriptions}
    };
}

void setCorsHeaders(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

int main() {
    db.loadAllData(masterBST, emergencyQueue, opdQueue, wardList, historyManager, nextPatientId);
    httplib::Server svr;

    // Serve static frontend files (supports both ./frontend subfolder and root directory)
    if (!svr.set_mount_point("/", "./frontend")) {
        svr.set_mount_point("/", ".");
    }

    // Handle CORS preflight requests
    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        res.status = 204;
    });

    // Health check & next auto-ID
    svr.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);
        res.set_content(json({{"status", "ok"}, {"database", db.getEngineName()}, {"nextId", nextPatientId}, {"message", "Hospital DSA C++ Server Running"}}).dump(), "application/json");
    });

    // 1. Register / Add Patient (Auto-increment ID starting at 100 + CNIC)
    svr.Post("/api/patient/add", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            lock_guard<mutex> lock(dsaMutex);

            Patient p;
            p.id = nextPatientId++;
            p.cnic = body.at("cnic").get<string>();
            p.name = body.at("name").get<string>();
            p.age = body.at("age").get<int>();
            p.condition = body.at("condition").get<string>();
            p.severity = body.at("severity").get<int>();
            p.department = body.value("department", "General OPD");
            p.billAmount = body.value("billAmount", 0.0);
            p.isAdmitted = false;
            p.historyHead = nullptr;
            p.historyTail = nullptr;

            masterBST.insertBST(p);

            string queueType;
            if (p.severity >= 2) {
                emergencyQueue.insertEmergency(p);
                queueType = "Emergency Queue";
                db.savePatient(p, "EMERGENCY");
            } else {
                opdQueue.enqueueOPD(p);
                queueType = "Normal OPD Queue";
                db.savePatient(p, "OPD");
            }

            res.set_content(json({
                {"success", true},
                {"nextId", nextPatientId},
                {"message", "Patient ID #" + to_string(p.id) + " registered into " + queueType},
                {"patient", patientToJson(p)}
            }).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    // 2. Get all live queues, ward list, and recent action logs
    svr.Get("/api/queues", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        json emergencyArr = json::array();
        for (const auto& p : emergencyQueue.getAllEmergencyPatients()) {
            emergencyArr.push_back(patientToJson(p));
        }

        json opdArr = json::array();
        for (const auto& p : opdQueue.getAllOPDPatients()) {
            opdArr.push_back(patientToJson(p));
        }

        json admittedArr = json::array();
        for (const auto& p : wardList.getAllAdmitted()) {
            admittedArr.push_back(patientToJson(p));
        }

        json logsArr = json::array();
        for (const auto& log : actionStack.getRecentLogs()) {
            logsArr.push_back({
                {"actionType", log.actionType},
                {"patientId", log.patientSnapshot.id},
                {"patientName", log.patientSnapshot.name}
            });
        }

        res.set_content(json({
            {"nextId", nextPatientId},
            {"emergency", emergencyArr},
            {"opd", opdArr},
            {"admitted", admittedArr},
            {"recentLogs", logsArr}
        }).dump(), "application/json");
    });

    // 3. Treat Next Emergency Patient (Max-Heap extractMax -> Admit to Ward -> Push to Undo Stack)
    svr.Post("/api/treat/next", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        Patient treated;
        if (!emergencyQueue.extractMax(treated)) {
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "Emergency queue is empty"}}).dump(), "application/json");
            return;
        }

        treated.isAdmitted = true;
        wardList.admitPatient(treated);
        masterBST.insertBST(treated);
        db.updatePatientStatus(treated.id, true, "NONE");
        actionStack.pushAction("TREATED_EMERGENCY", treated);

        res.set_content(json({
            {"success", true},
            {"message", "Treated and admitted emergency patient: " + treated.name},
            {"patient", patientToJson(treated)}
        }).dump(), "application/json");
    });

    // 4. Treat Next OPD Patient (FIFO dequeueOPD -> Push to Undo Stack)
    svr.Post("/api/treat/opd", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        Patient treated;
        if (!opdQueue.dequeueOPD(treated)) {
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "OPD queue is empty"}}).dump(), "application/json");
            return;
        }

        db.updatePatientStatus(treated.id, false, "NONE");
        actionStack.pushAction("TREATED_OPD", treated);

        res.set_content(json({
            {"success", true},
            {"message", "Treated OPD patient: " + treated.name},
            {"patient", patientToJson(treated)}
        }).dump(), "application/json");
    });

    // 5. Discharge Admitted Patient from Ward
    svr.Post("/api/ward/discharge", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            int id = body.at("id").get<int>();

            lock_guard<mutex> lock(dsaMutex);
            Patient* found = wardList.findAdmitted(id);
            if (found == nullptr) {
                res.status = 404;
                res.set_content(json({{"success", false}, {"error", "Patient not found in ward"}}).dump(), "application/json");
                return;
            }

            Patient snapshot = *found;
            wardList.dischargePatient(id);
            snapshot.isAdmitted = false;
            masterBST.insertBST(snapshot);
            db.updatePatientStatus(id, false, "NONE");
            actionStack.pushAction("DISCHARGED", snapshot);

            res.set_content(json({
                {"success", true},
                {"message", "Discharged patient: " + snapshot.name}
            }).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    // 5b. Directly Admit a Registered Patient to Ward by ID
    svr.Post("/api/ward/admit", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            int id = body.at("id").get<int>();

            lock_guard<mutex> lock(dsaMutex);
            Patient* p = masterBST.searchByID(id);
            if (p == nullptr) {
                res.status = 404;
                res.set_content(json({{"success", false}, {"error", "Patient ID not found"}}).dump(), "application/json");
                return;
            }
            if (wardList.findAdmitted(id) != nullptr) {
                res.status = 400;
                res.set_content(json({{"success", false}, {"error", "Patient is already admitted in ward"}}).dump(), "application/json");
                return;
            }

            p->isAdmitted = true;
            wardList.admitPatient(*p);
            db.updatePatientStatus(id, true, "NONE");
            actionStack.pushAction("ADMITTED", *p);

            res.set_content(json({
                {"success", true},
                {"message", "Admitted patient to ward: " + p->name}
            }).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    // 6. Undo Last Action (LIFO Stack)
    svr.Post("/api/undo", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        ActionRecord last;
        if (!actionStack.popUndo(last)) {
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "No actions to undo"}}).dump(), "application/json");
            return;
        }

        if (last.actionType == "TREATED_EMERGENCY") {
            wardList.dischargePatient(last.patientSnapshot.id);
            last.patientSnapshot.isAdmitted = false;
            emergencyQueue.insertEmergency(last.patientSnapshot);
            masterBST.insertBST(last.patientSnapshot);
        } else if (last.actionType == "TREATED_OPD") {
            opdQueue.enqueueOPD(last.patientSnapshot);
        } else if (last.actionType == "DISCHARGED") {
            last.patientSnapshot.isAdmitted = true;
            wardList.admitPatient(last.patientSnapshot);
            masterBST.insertBST(last.patientSnapshot);
        } else if (last.actionType == "ADMITTED") {
            wardList.dischargePatient(last.patientSnapshot.id);
            last.patientSnapshot.isAdmitted = false;
            masterBST.insertBST(last.patientSnapshot);
        }

        res.set_content(json({
            {"success", true},
            {"message", "Undid " + last.actionType + " for " + last.patientSnapshot.name}
        }).dump(), "application/json");
    });

    // 7. Add Prescription to Patient's Doubly Linked List
    svr.Post("/api/history/add", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            int id = body.at("id").get<int>();
            string date = body.value("date", "2026-12-17");
            string medicine = body.at("medicine").get<string>();
            string notes = body.value("doctorNotes", "");

            lock_guard<mutex> lock(dsaMutex);
            Patient* p = masterBST.searchByID(id);
            if (p == nullptr) {
                res.status = 404;
                res.set_content(json({{"success", false}, {"error", "Patient ID not found"}}).dump(), "application/json");
                return;
            }

            historyManager.addPrescription(p, date, medicine, notes);
            db.savePrescription(id, date, medicine, notes);

            // Sync head/tail to wardList if patient is currently admitted
            Patient* wardP = wardList.findAdmitted(id);
            if (wardP != nullptr) {
                wardP->historyHead = p->historyHead;
                wardP->historyTail = p->historyTail;
            }

            res.set_content(json({
                {"success", true},
                {"message", "Prescription added for " + p->name},
                {"patient", patientToJson(*p)}
            }).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    // 8. Search Patient by CNIC or ID (BST)
    svr.Get("/api/patient/search", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        if (req.has_param("cnic")) {
            string cnic = req.get_param_value("cnic");
            auto normalizeCnic = [](string s) {
                s.erase(remove(s.begin(), s.end(), '-'), s.end());
                return s;
            };
            string target = normalizeCnic(cnic);
            vector<Patient> all = masterBST.getInorderSortedByID();
            for (const auto& pat : all) {
                if (normalizeCnic(pat.cnic) == target) {
                    res.set_content(json({
                        {"success", true},
                        {"patient", patientToJson(pat)}
                    }).dump(), "application/json");
                    return;
                }
            }
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "No patient found with CNIC: " + cnic}}).dump(), "application/json");
            return;
        }

        if (!req.has_param("id")) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", "Missing cnic or id parameter"}}).dump(), "application/json");
            return;
        }

        int id = stoi(req.get_param_value("id"));
        Patient* p = masterBST.searchByID(id);
        if (p == nullptr) {
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "Patient not found"}}).dump(), "application/json");
            return;
        }

        res.set_content(json({
            {"success", true},
            {"patient", patientToJson(*p)}
        }).dump(), "application/json");
    });

    // 9. Get All Patients Sorted (BST Inorder + Custom Merge Sort)
    svr.Get("/api/patients/sorted", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        string sortBy = req.has_param("by") ? req.get_param_value("by") : "id";

        lock_guard<mutex> lock(dsaMutex);
        vector<Patient> list = masterBST.getInorderSortedByID();
        if (sortBy != "id") {
            masterBST.sortPatients(list, sortBy);
        }

        json arr = json::array();
        for (const auto& p : list) {
            arr.push_back(patientToJson(p));
        }

        res.set_content(json({
            {"success", true},
            {"sortBy", sortBy},
            {"patients", arr}
        }).dump(), "application/json");
    });

    // 10. Ambulance Shortest Route (Weighted Graph + Dijkstra)
    svr.Get("/api/ambulance/route", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        int dest = req.has_param("destination") ? stoi(req.get_param_value("destination")) : 0;

        lock_guard<mutex> lock(dsaMutex);
        RouteResult route = cityGraph.findShortestRoute(dest, 0);

        if (!route.found) {
            res.status = 404;
            res.set_content(json({{"success", false}, {"error", "Invalid destination"}}).dump(), "application/json");
            return;
        }

        res.set_content(json({
            {"success", true},
            {"totalDistanceKm", route.totalDistanceKm},
            {"pathIndices", route.pathIndices},
            {"pathNames", route.pathNames}
        }).dump(), "application/json");
    });

    // 11. Sync Endpoints (2-Way Offline SQLite <-> Online Cloud Server)
    svr.Get("/api/sync/pull", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);

        auto emList = emergencyQueue.getAllEmergencyPatients();
        auto opdList = opdQueue.getAllOPDPatients();
        auto allList = masterBST.getInorderSortedByID();

        json pArr = json::array();
        for (const auto& p : allList) {
            string qStatus = "NONE";
            for (const auto& e : emList) if (e.id == p.id) { qStatus = "EMERGENCY"; break; }
            if (qStatus == "NONE") {
                for (const auto& o : opdList) if (o.id == p.id) { qStatus = "OPD"; break; }
            }
            json pj = patientToJson(p);
            pj["queueStatus"] = qStatus;
            pArr.push_back(pj);
        }

        res.set_content(json({{"patients", pArr}}).dump(), "application/json");
    });

    svr.Get("/api/sync/pending", [](const httplib::Request&, httplib::Response& res) {
        setCorsHeaders(res);
        lock_guard<mutex> lock(dsaMutex);
        auto unsyncedP = db.getUnsyncedPatients();
        auto unsyncedPr = db.getUnsyncedPrescriptions();

        json pArr = json::array();
        for (const auto& item : unsyncedP) {
            json pj = patientToJson(item.first);
            pj["queueStatus"] = item.second;
            pArr.push_back(pj);
        }

        json prArr = json::array();
        for (const auto& pr : unsyncedPr) {
            prArr.push_back({
                {"rowId", pr.rowId},
                {"patientId", pr.patientId},
                {"date", pr.date},
                {"medicine", pr.medicine},
                {"doctorNotes", pr.notes}
            });
        }

        res.set_content(json({{"patients", pArr}, {"prescriptions", prArr}}).dump(), "application/json");
    });

    svr.Post("/api/sync/mark", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            vector<int> pIds = body.value("patientIds", vector<int>{});
            vector<int> prIds = body.value("prescRowIds", vector<int>{});
            lock_guard<mutex> lock(dsaMutex);
            db.markAllSynced(pIds, prIds);
            res.set_content(json({{"success", true}}).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    svr.Post("/api/sync/push", [](const httplib::Request& req, httplib::Response& res) {
        setCorsHeaders(res);
        try {
            auto body = json::parse(req.body);
            lock_guard<mutex> lock(dsaMutex);
            for (const auto& pj : body.value("patients", json::array())) {
                Patient p;
                p.id = pj.at("id").get<int>();
                p.cnic = pj.at("cnic").get<string>();
                p.name = pj.at("name").get<string>();
                p.age = pj.at("age").get<int>();
                p.condition = pj.at("condition").get<string>();
                p.severity = pj.at("severity").get<int>();
                p.department = pj.value("department", "General OPD");
                p.billAmount = pj.value("billAmount", 0.0);
                p.isAdmitted = pj.value("isAdmitted", false);
                p.historyHead = p.historyTail = nullptr;
                string qStatus = pj.value("queueStatus", "NONE");

                bool alreadyExists = (masterBST.searchByID(p.id) != nullptr);
                masterBST.insertBST(p);
                db.savePatient(p, qStatus, 1);
                if (!alreadyExists) {
                    if (qStatus == "EMERGENCY") emergencyQueue.insertEmergency(p);
                    else if (qStatus == "OPD") opdQueue.enqueueOPD(p);
                }
                if (p.isAdmitted && wardList.findAdmitted(p.id) == nullptr) wardList.admitPatient(p);
                if (p.id >= nextPatientId) nextPatientId = p.id + 1;

                // Also merge nested prescriptions if sent from /api/sync/pull
                for (const auto& pr : pj.value("prescriptions", json::array())) {
                    string d = pr.value("date", "");
                    string m = pr.value("medicine", "");
                    string n = pr.value("doctorNotes", "");
                    Patient* targetP = masterBST.searchByID(p.id);
                    bool dup = false;
                    if (targetP != nullptr) {
                        PrescriptionNode* cur = targetP->historyHead;
                        while (cur != nullptr) {
                            if (cur->date == d && cur->medicine == m && cur->doctorNotes == n) { dup = true; break; }
                            cur = cur->next;
                        }
                        if (!dup) {
                            historyManager.addPrescription(targetP, d, m, n);
                            db.savePrescription(p.id, d, m, n, 1);
                        }
                    }
                }
            }
            for (const auto& pr : body.value("prescriptions", json::array())) {
                int pid = pr.at("patientId").get<int>();
                string d = pr.value("date", "");
                string m = pr.value("medicine", "");
                string n = pr.value("doctorNotes", "");
                Patient* p = masterBST.searchByID(pid);
                bool dup = false;
                if (p != nullptr) {
                    PrescriptionNode* cur = p->historyHead;
                    while (cur != nullptr) {
                        if (cur->date == d && cur->medicine == m && cur->doctorNotes == n) { dup = true; break; }
                        cur = cur->next;
                    }
                    if (!dup) {
                        historyManager.addPrescription(p, d, m, n);
                        db.savePrescription(pid, d, m, n, 1);
                    }
                }
            }
            res.set_content(json({{"success", true}}).dump(), "application/json");
        } catch (const exception& e) {
            res.status = 400;
            res.set_content(json({{"success", false}, {"error", e.what()}}).dump(), "application/json");
        }
    });

    int port = 8080;
    if (const char* envPort = getenv("PORT")) {
        port = stoi(envPort);
    }

    cout << "Hospital DSA C++ Server listening on 0.0.0.0:" << port << endl;
    svr.listen("0.0.0.0", port);
    return 0;
}
