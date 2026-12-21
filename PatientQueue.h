#ifndef PATIENT_QUEUE_H
#define PATIENT_QUEUE_H

#include <vector>
#include "Patient.h"
using namespace std;

// Normal OPD queue: First-In, First-Out (FIFO), made with a linked list.
class PatientQueue {
private:
    struct Node {
        Patient data;
        Node* next;

        Node(const Patient& p) : data(p), next(nullptr) {}
    };

    Node* frontNode;
    Node* rearNode;
    int count;

public:
    PatientQueue() : frontNode(nullptr), rearNode(nullptr), count(0) {}

    // Free queue nodes. Patient history pointers are not owned by this queue.
    ~PatientQueue() {
        clear();
    }

    PatientQueue(const PatientQueue&) = delete;
    PatientQueue& operator=(const PatientQueue&) = delete;

    bool isEmpty() const {
        return frontNode == nullptr;
    }

    int size() const {
        return count;
    }

    // Adds a normal OPD patient at the rear (severity 1 to 3).
    // Time: O(1).
    bool enqueueOPD(const Patient& p) {
        if (p.severity < 1 || p.severity > 3)
            return false;

        Node* newNode = new Node(p);
        if (isEmpty()) {
            frontNode = rearNode = newNode;
        } else {
            rearNode->next = newNode;
            rearNode = newNode;
        }
        ++count;
        return true;
    }

    // Removes the patient at the front.
    // Time: O(1).
    bool dequeueOPD(Patient& removedPatient) {
        if (isEmpty())
            return false;

        Node* temp = frontNode;
        removedPatient = temp->data;
        frontNode = frontNode->next;
        delete temp;
        --count;

        if (frontNode == nullptr)
            rearNode = nullptr;
        return true;
    }

    // Convenient version: returns a default Patient if queue is empty.
    Patient dequeueOPD() {
        Patient result = {};
        dequeueOPD(result);
        return result;
    }

    // Copies queue data from front to rear. Time: O(n).
    vector<Patient> getAllOPDPatients() const {
        vector<Patient> result;
        result.reserve(count);
        Node* current = frontNode;
        while (current != nullptr) {
            result.push_back(current->data);
            current = current->next;
        }
        return result;
    }

    // Removes all queue nodes safely. Time: O(n).
    void clear() {
        while (frontNode != nullptr) {
            Node* temp = frontNode;
            frontNode = frontNode->next;
            delete temp;
        }
        rearNode = nullptr;
        count = 0;
    }
};

#endif