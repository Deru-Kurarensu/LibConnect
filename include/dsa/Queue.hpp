#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace dsa {

// FIFO queue built from linked nodes. Each book has one as its waitlist.
template <typename T>
class Queue {
    struct Node {
        T data;
        Node* next;
    };
    Node* front_ = nullptr;
    Node* rear_ = nullptr;
    std::size_t size_ = 0;

public:
    Queue() = default;
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;
    ~Queue() { clear(); }

    void enqueue(T value) {  // O(1): join at the rear
        Node* node = new Node{std::move(value), nullptr};
        if (rear_) rear_->next = node;
        else front_ = node;
        rear_ = node;
        ++size_;
    }

    T dequeue() {  // O(1): leave from the front
        if (!front_) throw std::underflow_error("dequeue from an empty queue");
        Node* node = front_;
        T value = std::move(node->data);
        front_ = node->next;
        if (!front_) rear_ = nullptr;
        delete node;
        --size_;
        return value;
    }

    const T& front() const {  // O(1)
        if (!front_) throw std::underflow_error("front of an empty queue");
        return front_->data;
    }

    // O(n): visit from first in line to last.
    template <typename Fn>
    void forEach(Fn fn) const {
        for (Node* n = front_; n; n = n->next) fn(n->data);
    }

    void clear() {
        while (!empty()) dequeue();
    }

    bool empty() const { return front_ == nullptr; }
    std::size_t size() const { return size_; }
};

}  // namespace dsa
