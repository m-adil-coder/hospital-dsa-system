#ifndef PRIORITY_QUEUE_H
#define PRIORITY_QUEUE_H

#include <vector>
#include "Patient.h"
using namespace std;

// Emergency patients are stored in a custom Max-Heap.
// Higher severity gets higher priority. For equal severity, earlier arrival wins.
class PriorityQueue {
private:
    struct HeapItem {
        Patient patient;
        unsigned long long arrivalOrder;
    };

    vector<HeapItem> heap;
    unsigned long long nextOrder;

    bool hasHigherPriority(const HeapItem& a, const HeapItem& b) const {
        if (a.patient.severity != b.patient.severity)
            return a.patient.severity > b.patient.severity;
        return a.arrivalOrder < b.arrivalOrder;
    }

    void heapifyUp(int index) {
        while (index > 0) {
            int parent = (index - 1) / 2;
            if (!hasHigherPriority(heap[index], heap[parent]))
                break;
            HeapItem temp = heap[index];
            heap[index] = heap[parent];
            heap[parent] = temp;
            index = parent;
        }
    }

    void heapifyDown(int index) {
        int count = static_cast<int>(heap.size());
        while (true) {
            int left = 2 * index + 1;
            int right = 2 * index + 2;
            int best = index;

            if (left < count && hasHigherPriority(heap[left], heap[best]))
                best = left;
            if (right < count && hasHigherPriority(heap[right], heap[best]))
                best = right;

            if (best == index)
                break;

            HeapItem temp = heap[index];
            heap[index] = heap[best];
            heap[best] = temp;
            index = best;
        }
    }

public:
    PriorityQueue() : nextOrder(0) {}

    bool isEmpty() const {
        return heap.empty();
    }

    int size() const {
        return static_cast<int>(heap.size());
    }

    // Adds an emergency patient (Priority 2; >= 2 supported for backward compatibility).
    // Time: O(log n) (amortized for vector growth).
    bool insertEmergency(Patient p) {
        if (p.severity < 2 || p.severity > 10)
            return false;

        HeapItem item;
        item.patient = p;
        item.arrivalOrder = nextOrder++;
        heap.push_back(item);
        heapifyUp(static_cast<int>(heap.size()) - 1);
        return true;
    }

    // Removes the highest-priority patient.
    // Time: O(log n).
    bool extractMax(Patient& removedPatient) {
        if (heap.empty())
            return false;

        removedPatient = heap[0].patient;
        if (heap.size() == 1) {
            heap.pop_back();
            return true;
        }

        heap[0] = heap.back();
        heap.pop_back();
        heapifyDown(0);
        return true;
    }

    // Convenient version: returns a default Patient if the heap is empty.
    Patient extractMax() {
        Patient result = {};
        extractMax(result);
        return result;
    }

    // Returns the highest-priority patient without removing it.
    // Time: O(1).
    bool peekTop(Patient& topPatient) const {
        if (heap.empty())
            return false;
        topPatient = heap[0].patient;
        return true;
    }

    Patient peekTop() const {
        Patient result = {};
        peekTop(result);
        return result;
    }

    // Returns patients in current heap order (not fully sorted order).
    // Time: O(n).
    vector<Patient> getAllEmergencyPatients() const {
        vector<Patient> result;
        result.reserve(heap.size());
        for (size_t i = 0; i < heap.size(); ++i)
            result.push_back(heap[i].patient);
        return result;
    }
};

#endif