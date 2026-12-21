#ifndef PATIENT_H
#define PATIENT_H

#include <string>
using namespace std;

struct PrescriptionNode {
    string date;
    string medicine;
    string doctorNotes;

    PrescriptionNode* prev;
    PrescriptionNode* next;

    PrescriptionNode(string d, string m, string n)
        : date(d), medicine(m), doctorNotes(n),
          prev(nullptr), next(nullptr) {}
};

struct Patient {
    int id;
    string cnic;
    string name;
    int age;
    string condition;
    int severity;
    string department;
    double billAmount;
    bool isAdmitted;

    PrescriptionNode* historyHead;
    PrescriptionNode* historyTail;
};

#endif