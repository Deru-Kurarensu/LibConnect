#pragma once
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace dsa {

// LIFO stack built from linked nodes. Used for "Undo last action".
template <typename T>
class Stack {
    struct Node {
        T data;
        Node* next;
    };
    Node* top_ = nullptr;
    std::size_t size_ = 0;

public:
    Stack() = default;
    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;
    ~Stack() {
        while (!empty()) pop();
    }

    void push(T value) {  // O(1)
        top_ = new Node{std::move(value), top_};
        ++size_;
    }

    T pop() {  // O(1)
        if (!top_) throw std::underflow_error("pop from an empty stack");
        Node* node = top_;
        T value = std::move(node->data);
        top_ = node->next;
        delete node;
        --size_;
        return value;
    }

    const T& peek() const {  // O(1)
        if (!top_) throw std::underflow_error("peek at an empty stack");
        return top_->data;
    }

    bool empty() const { return top_ == nullptr; }
    std::size_t size() const { return size_; }
};

}  // namespace dsa
