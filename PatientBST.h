#ifndef PATIENTBST_H
#define PATIENTBST_H

#include <vector>
#include <string>
#include "Patient.h"

using namespace std;

// Permanent patient directory, ordered by Patient ID.
class PatientBST {
private:
    struct TreeNode {
        Patient data;
        TreeNode* left;
        TreeNode* right;

        TreeNode(const Patient& p)
            : data(p), left(nullptr), right(nullptr) {}
    };

    TreeNode* root;

    void insertNode(TreeNode*& node, const Patient& p) {
        if (node == nullptr) {
            node = new TreeNode(p);
            return;
        }

        if (p.id < node->data.id) {
            insertNode(node->left, p);
        } else if (p.id > node->data.id) {
            insertNode(node->right, p);
        } else {
            // If the ID already exists, update its stored patient record.
            node->data = p;
        }
    }

    void inorder(TreeNode* node, vector<Patient>& result) const {
        if (node == nullptr) {
            return;
        }

        inorder(node->left, result);
        result.push_back(node->data);
        inorder(node->right, result);
    }

    void destroy(TreeNode* node) {
        if (node == nullptr) {
            return;
        }

        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    // The project guide asks for a custom sorting algorithm, not std::sort.
    // This implementation uses Merge Sort.
    static bool comesBefore(const Patient& a, const Patient& b,
                            const string& sortBy) {
        if (sortBy == "age") {
            return a.age < b.age;
        }

        if (sortBy == "id") {
            return a.id < b.id;
        }

        // Default sorting field is billAmount.
        return a.billAmount < b.billAmount;
    }

    static void merge(vector<Patient>& list, vector<Patient>& temp,
                      int left, int mid, int right,
                      const string& sortBy) {
        int i = left;
        int j = mid + 1;
        int k = left;

        while (i <= mid && j <= right) {
            if (comesBefore(list[i], list[j], sortBy) ||
                (!comesBefore(list[j], list[i], sortBy))) {
                temp[k++] = list[i++];
            } else {
                temp[k++] = list[j++];
            }
        }

        while (i <= mid) {
            temp[k++] = list[i++];
        }

        while (j <= right) {
            temp[k++] = list[j++];
        }

        for (int index = left; index <= right; ++index) {
            list[index] = temp[index];
        }
    }

    static void mergeSort(vector<Patient>& list, vector<Patient>& temp,
                          int left, int right, const string& sortBy) {
        if (left >= right) {
            return;
        }

        int mid = left + (right - left) / 2;

        mergeSort(list, temp, left, mid, sortBy);
        mergeSort(list, temp, mid + 1, right, sortBy);
        merge(list, temp, left, mid, right, sortBy);
    }

public:
    PatientBST() : root(nullptr) {}

    ~PatientBST() {
        destroy(root);
    }

    PatientBST(const PatientBST&) = delete;
    PatientBST& operator=(const PatientBST&) = delete;

    // Insert a patient according to ID: smaller IDs go left,
    // larger IDs go right.
    void insertBST(Patient p) {
        insertNode(root, p);
    }

    // Search by ID. Average/balanced-tree time is O(log n);
    // worst case for an unbalanced BST is O(n).
    Patient* searchByID(int id) {
        TreeNode* current = root;

        while (current != nullptr) {
            if (id == current->data.id) {
                return &(current->data);
            }

            if (id < current->data.id) {
                current = current->left;
            } else {
                current = current->right;
            }
        }

        return nullptr;
    }

    // Inorder traversal (Left, Root, Right) returns patients sorted by ID.
    vector<Patient> getInorderSortedByID() const {
        vector<Patient> result;
        inorder(root, result);
        return result;
    }

    // Custom Merge Sort. Supported values: "billAmount", "age", or "id".
    // If sortBy is not recognized, billAmount is used.
    void sortPatients(vector<Patient>& list, string sortBy) {
        if (list.size() < 2) {
            return;
        }

        vector<Patient> temp(list.size());
        mergeSort(list, temp, 0, static_cast<int>(list.size()) - 1, sortBy);
    }

    bool isEmpty() const {
        return root == nullptr;
    }

    void clear() {
        destroy(root);
        root = nullptr;
    }
};

#endif
