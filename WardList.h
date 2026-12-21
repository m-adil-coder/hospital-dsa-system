#ifndef WARDLIST_H
#define WARDLIST_H

#include <vector>
#include "Patient.h"

using namespace std;

// Stores only patients who are currently admitted in the ward.
class WardList {
private:
    struct Node {
        Patient data;
        Node* next;

        Node(const Patient& p) : data(p), next(nullptr) {}
    };

    Node* head;
    Node* tail;
    int count;

public:
    WardList() : head(nullptr), tail(nullptr), count(0) {}

    // Release all dynamically allocated nodes.
    ~WardList() {
        clear();
    }

    // Prevent accidental shallow copies of the linked list.
    WardList(const WardList&) = delete;
    WardList& operator=(const WardList&) = delete;

    // Insert a patient at the end of the singly linked list.
    void admitPatient(Patient p) {
        p.isAdmitted = true;

        Node* newNode = new Node(p);

        if (head == nullptr) {
            head = tail = newNode;
        } else {
            tail->next = newNode;
            tail = newNode;
        }

        ++count;
    }

    // Find a patient by ID, remove that node, and free its memory.
    bool dischargePatient(int patientId) {
        if (head == nullptr) {
            return false;
        }

        Node* current = head;
        Node* previous = nullptr;

        while (current != nullptr) {
            if (current->data.id == patientId) {
                if (previous == nullptr) {
                    head = current->next;
                } else {
                    previous->next = current->next;
                }

                if (current == tail) {
                    tail = previous;
                }

                delete current;
                --count;

                if (head == nullptr) {
                    tail = nullptr;
                }

                return true;
            }

            previous = current;
            current = current->next;
        }

        return false; // Patient ID was not found.
    }

    // Return a pointer to the admitted patient, or nullptr if not found.
    Patient* findAdmitted(int patientId) {
        Node* current = head;

        while (current != nullptr) {
            if (current->data.id == patientId) {
                return &(current->data);
            }
            current = current->next;
        }

        return nullptr;
    }

    // Return all admitted patients as a vector of copies.
    vector<Patient> getAllAdmitted() const {
        vector<Patient> patients;
        Node* current = head;

        while (current != nullptr) {
            patients.push_back(current->data);
            current = current->next;
        }

        return patients;
    }

    int size() const {
        return count;
    }

    bool isEmpty() const {
        return head == nullptr;
    }

    void clear() {
        Node* current = head;

        while (current != nullptr) {
            Node* nextNode = current->next;
            delete current;
            current = nextNode;
        }

        head = nullptr;
        tail = nullptr;
        count = 0;
    }
};

#endif
