#ifndef ACTION_STACK_H
#define ACTION_STACK_H

#include <string>
#include <vector>
#include "Patient.h"
using namespace std;

struct ActionRecord {
    string actionType;
    Patient patientSnapshot;

    ActionRecord() : actionType(""), patientSnapshot{} {}
    ActionRecord(const string& type, const Patient& patient)
        : actionType(type), patientSnapshot(patient) {}
};

// Custom linked-list stack: Last-In, First-Out (LIFO).
class ActionStack {
private:
    struct Node {
        ActionRecord data;
        Node* next;

        Node(const string& type, const Patient& patient)
            : data(type, patient), next(nullptr) {}
    };

    Node* topNode;
    int count;

public:
    ActionStack() : topNode(nullptr), count(0) {}

    ~ActionStack() {
        clear();
    }

    ActionStack(const ActionStack&) = delete;
    ActionStack& operator=(const ActionStack&) = delete;

    bool isEmpty() const {
        return topNode == nullptr;
    }

    int size() const {
        return count;
    }

    // Saves the latest action at the top of the stack.
    // Time: O(1).
    void pushAction(const string& actionType, const Patient& patientSnapshot) {
        Node* newNode = new Node(actionType, patientSnapshot);
        newNode->next = topNode;
        topNode = newNode;
        ++count;
    }

    // Removes and returns the most recent action for the caller to undo.
    // Time: O(1).
    bool popUndo(ActionRecord& undoneAction) {
        if (isEmpty())
            return false;

        Node* temp = topNode;
        undoneAction = temp->data;
        topNode = topNode->next;
        delete temp;
        --count;
        return true;
    }

    // Convenient version: returns an empty record if the stack is empty.
    ActionRecord popUndo() {
        ActionRecord result;
        popUndo(result);
        return result;
    }

    // Reads the latest action without removing it. Time: O(1).
    bool peekLastAction(ActionRecord& lastAction) const {
        if (isEmpty())
            return false;
        lastAction = topNode->data;
        return true;
    }

    ActionRecord peekLastAction() const {
        ActionRecord result;
        peekLastAction(result);
        return result;
    }

    // Returns at most the 5 newest actions, newest first. Time: O(1) for at most 5.
    vector<ActionRecord> getRecentLogs() const {
        vector<ActionRecord> result;
        Node* current = topNode;
        int returned = 0;
        while (current != nullptr && returned < 5) {
            result.push_back(current->data);
            current = current->next;
            ++returned;
        }
        return result;
    }

    void clear() {
        while (topNode != nullptr) {
            Node* temp = topNode;
            topNode = topNode->next;
            delete temp;
        }
        count = 0;
    }
};

#endif