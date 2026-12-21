#ifndef HISTORYDLL_H
#define HISTORYDLL_H

#include <vector>
#include "Patient.h"

using namespace std;

// Manages each patient's prescription history using the
// historyHead and historyTail pointers in Patient.
class HistoryDLL {
private:
    // Used by the frontend's Next/Previous history controls.
    Patient* selectedPatient;
    PrescriptionNode* currentPrescription;

public:
    HistoryDLL()
        : selectedPatient(nullptr), currentPrescription(nullptr) {}

    // Add a new prescription at the tail of a patient's doubly linked list.
    void addPrescription(Patient* p, string date, string med, string notes) {
        if (p == nullptr) {
            return;
        }

        PrescriptionNode* newNode =
            new PrescriptionNode(date, med, notes);

        if (p->historyHead == nullptr) {
            p->historyHead = p->historyTail = newNode;
        } else {
            newNode->prev = p->historyTail;
            p->historyTail->next = newNode;
            p->historyTail = newNode;
        }

        // Keep the navigation cursor on the newly added prescription
        // when this is the currently selected patient.
        if (selectedPatient == p) {
            currentPrescription = newNode;
        }
    }

    // Return all prescriptions in oldest-to-newest order.
    // The returned vector contains copies, not the original linked-list nodes.
    vector<PrescriptionNode> getAllPrescriptions(Patient* p) const {
        vector<PrescriptionNode> result;

        if (p == nullptr) {
            return result;
        }

        PrescriptionNode* current = p->historyHead;

        while (current != nullptr) {
            result.push_back(*current);
            current = current->next;
        }

        return result;
    }

    // Select a patient before using the Next/Previous navigation functions.
    void selectPatient(Patient* p) {
        selectedPatient = p;
        currentPrescription = (p == nullptr) ? nullptr : p->historyHead;
    }

    // Move to the next prescription. Returns nullptr if no next node exists.
    PrescriptionNode* nextPrescription() {
        if (currentPrescription != nullptr &&
            currentPrescription->next != nullptr) {
            currentPrescription = currentPrescription->next;
        }

        return currentPrescription;
    }

    // Move to the previous prescription. Returns nullptr if no previous
    // node exists or no patient has been selected.
    PrescriptionNode* previousPrescription() {
        if (currentPrescription != nullptr &&
            currentPrescription->prev != nullptr) {
            currentPrescription = currentPrescription->prev;
        }

        return currentPrescription;
    }

    // Set the cursor to the newest prescription and return the history
    // in forward order. This provides a convenient full-history traversal.
    vector<PrescriptionNode> traverseForwardBackward(Patient* p) {
        vector<PrescriptionNode> result;

        if (p == nullptr) {
            return result;
        }

        PrescriptionNode* current = p->historyHead;
        while (current != nullptr) {
            result.push_back(*current);
            current = current->next;
        }

        selectedPatient = p;
        currentPrescription = p->historyTail;

        return result;
    }

    // Return the currently selected prescription, if any.
    PrescriptionNode* getCurrentPrescription() const {
        return currentPrescription;
    }
};

#endif
