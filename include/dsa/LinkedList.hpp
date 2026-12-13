#pragma once
#include <cstddef>
#include <utility>

namespace dsa {

// Singly linked list with head and tail pointers.
// Used for the active reservations (held or borrowed copies).
template <typename T>
class LinkedList {
    struct Node {
        T data;
        Node* next;
    };
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;

public:
    LinkedList() = default;
    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;
    ~LinkedList() { clear(); }

    // O(1) because we keep a tail pointer.
    void pushBack(T value) {
        Node* node = new Node{std::move(value), nullptr};
        if (tail_) tail_->next = node;
        else head_ = node;
        tail_ = node;
        ++size_;
    }

    // O(n): walks the list until the predicate matches.
    template <typename Pred>
    T* findIf(Pred pred) {
        for (Node* n = head_; n; n = n->next)
            if (pred(n->data)) return &n->data;
        return nullptr;
    }

    // O(n): unlinks every node that matches; returns how many were removed.
    template <typename Pred>
    std::size_t removeIf(Pred pred) {
        std::size_t removed = 0;
        Node* prev = nullptr;
        Node* cur = head_;
        while (cur) {
            Node* next = cur->next;
            if (pred(cur->data)) {
                if (prev) prev->next = next;
                else head_ = next;
                if (cur == tail_) tail_ = prev;
                delete cur;
                --size_;
                ++removed;
            } else {
                prev = cur;
            }
            cur = next;
        }
        return removed;
    }

    // O(n) traversal from head to tail.
    template <typename Fn>
    void forEach(Fn fn) const {
        for (Node* n = head_; n; n = n->next) fn(n->data);
    }

    void clear() {
        while (head_) {
            Node* next = head_->next;
            delete head_;
            head_ = next;
        }
        tail_ = nullptr;
        size_ = 0;
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
};

}  // namespace dsa
