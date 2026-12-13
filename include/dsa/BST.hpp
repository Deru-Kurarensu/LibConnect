#pragma once
#include <cstddef>
#include <utility>

namespace dsa {

// Binary search tree (not self-balancing). Smaller keys go left, larger right.
// Used for the book catalog, keyed by book code.
// h = height of the tree: about log2(n) when balanced, n in the worst case.
template <typename Key, typename Value>
class BST {
    struct Node {
        Key key;
        Value value;
        Node* left = nullptr;
        Node* right = nullptr;
    };
    Node* root_ = nullptr;
    std::size_t size_ = 0;

    // Returns the pointer (link) that holds the key, or the empty link
    // where the key would be inserted.
    Node** locate(const Key& key, std::size_t* visited) {
        Node** link = &root_;
        while (*link) {
            if (visited) ++*visited;
            if (key < (*link)->key) link = &(*link)->left;
            else if ((*link)->key < key) link = &(*link)->right;
            else break;
        }
        return link;
    }

    template <typename Fn>
    static void inOrder(Node* n, Fn& fn) {
        if (!n) return;
        inOrder(n->left, fn);
        fn(n->key, n->value);
        inOrder(n->right, fn);
    }

    static std::size_t height(Node* n) {
        if (!n) return 0;
        std::size_t l = height(n->left), r = height(n->right);
        return 1 + (l > r ? l : r);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

public:
    BST() = default;
    BST(const BST&) = delete;
    BST& operator=(const BST&) = delete;
    ~BST() { clear(); }

    // O(h). Returns false if the key already exists.
    bool insert(Key key, Value value) {
        Node** link = locate(key, nullptr);
        if (*link) return false;
        *link = new Node{std::move(key), std::move(value)};
        ++size_;
        return true;
    }

    // O(h). If visited is given, it counts the nodes examined.
    Value* find(const Key& key, std::size_t* visited = nullptr) {
        Node* node = *locate(key, visited);
        return node ? &node->value : nullptr;
    }

    // O(h). Handles leaf, one child, and two children.
    bool remove(const Key& key) {
        Node** link = locate(key, nullptr);
        Node* node = *link;
        if (!node) return false;
        if (node->left && node->right) {
            // Two children: take the in-order successor (smallest on the right).
            Node** succ = &node->right;
            while ((*succ)->left) succ = &(*succ)->left;
            Node* s = *succ;
            node->key = std::move(s->key);
            node->value = std::move(s->value);
            *succ = s->right;
            delete s;
        } else {
            *link = node->left ? node->left : node->right;
            delete node;
        }
        --size_;
        return true;
    }

    // O(n): visits keys in ascending order.
    template <typename Fn>
    void forEachInOrder(Fn fn) const {
        inOrder(root_, fn);
    }

    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
    }

    std::size_t height() const { return height(root_); }
    std::size_t size() const { return size_; }
};

}  // namespace dsa
