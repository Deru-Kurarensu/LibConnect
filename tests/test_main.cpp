#include <cstdio>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "dsa/BST.hpp"
#include "dsa/LinkedList.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Stack.hpp"
#include "library/Library.hpp"

static int checks = 0, failures = 0;
#define CHECK(x)                                                              \
    do {                                                                      \
        ++checks;                                                             \
        if (!(x)) {                                                           \
            ++failures;                                                       \
            std::cerr << "FAIL line " << __LINE__ << ": " #x "\n";            \
        }                                                                     \
    } while (0)

static void testStructures() {
    dsa::Stack<int> s;
    s.push(1);
    s.push(2);
    CHECK(s.peek() == 2 && s.pop() == 2 && s.pop() == 1 && s.empty());

    dsa::Queue<int> q;
    q.enqueue(1);
    q.enqueue(2);
    CHECK(q.front() == 1 && q.dequeue() == 1 && q.dequeue() == 2 && q.empty());
    q.enqueue(3);
    CHECK(q.front() == 3 && q.size() == 1);

    dsa::LinkedList<int> list;
    for (int i = 1; i <= 5; ++i) list.pushBack(i);
    CHECK(list.removeIf([](int x) { return x == 5; }) == 1);  // tail
    CHECK(list.removeIf([](int x) { return x == 1; }) == 1);  // head
    list.pushBack(6);
    std::vector<int> seen;
    list.forEach([&](int x) { seen.push_back(x); });
    CHECK((seen == std::vector<int>{2, 3, 4, 6}));

    // Random inserts and removes must match std::map exactly.
    dsa::BST<int, int> tree;
    std::map<int, int> expected;
    std::mt19937 random(7);
    for (int i = 0; i < 20000; ++i) {
        int key = static_cast<int>(random() % 300);
        if (random() % 2) CHECK(tree.insert(key, i) == expected.emplace(key, i).second);
        else CHECK(tree.remove(key) == (expected.erase(key) == 1));
    }
    std::vector<std::pair<int, int>> got;
    tree.forEachInOrder([&](int k, int v) { got.emplace_back(k, v); });
    CHECK((got == std::vector<std::pair<int, int>>(expected.begin(), expected.end())));
    CHECK(tree.size() == expected.size());
}

// Everything the library holds, as text, so two states can be compared.
static std::string snapshot(library::Library& lib) {
    std::ostringstream out;
    for (const auto& b : lib.directory()) {
        out << b.book.code << ' ' << b.available << ' ' << b.waiting << '\n';
        for (const auto& r : lib.waitlist(b.book.code)) out << "  w " << r.id << ' ' << r.studentId << '\n';
    }
    std::map<int, std::string> active;
    for (const auto& r : lib.activeReservations())
        active[r.id] = r.bookCode + " " + r.studentId + " " + library::toString(r.status);
    for (const auto& [id, text] : active) out << id << ' ' << text << '\n';
    return out.str();
}

static void testLibrary() {
    const char* path = "test_library.db";
    std::remove(path);
    {
        library::Library lib(path);
        CHECK(lib.addBook({"b-1", "Book One", "A", 1}).ok);
        CHECK(!lib.addBook({"B-1", "Again", "A", 1}).ok);
        CHECK(lib.reserve("B-1", "s1", "Ana").ok);
        CHECK(lib.reserve("B-1", "s2", "Ben").ok);
        CHECK(lib.reserve("B-1", "s3", "Cy").ok);
        CHECK(!lib.reserve("B-1", "s2", "Ben").ok);
        CHECK(!lib.removeBook("B-1").ok);
        CHECK(!lib.checkout("B-1", "s2").ok);  // not their turn
        CHECK(lib.checkout("B-1", "s1").ok);
        CHECK(!lib.cancel("B-1", "s1").ok);  // borrowed: must return
        CHECK(lib.returnBook("B-1", "s1").ok);
        auto active = lib.activeReservations();
        CHECK(active.size() == 1 && active[0].studentId == "S2");  // FIFO

        std::string before = snapshot(lib);
        CHECK(lib.cancel("B-1", "s2").ok);
        CHECK(lib.undo().ok);
        CHECK(snapshot(lib) == before);

        // Injection-looking text is stored as plain text.
        CHECK(lib.addBook({"X'); DROP TABLE books;--", "O'Brien", "A", 1}).ok);
    }
    {
        library::Library lib(path);  // data survives a restart
        CHECK(lib.bookCount() == 2);
        CHECK(lib.waitlist("B-1").size() == 1);

        // Random actions: database and memory must agree, and undo must rewind.
        std::mt19937 random(11);
        std::vector<std::string> states{snapshot(lib)};
        for (int i = 0; i < 1500; ++i) {
            std::string code = "R-" + std::to_string(random() % 6);
            std::string id = "S" + std::to_string(random() % 8);
            library::Result r;
            switch (random() % 7) {
                case 0: r = lib.addBook({code, "T", "A", 1 + static_cast<int>(random() % 3)}); break;
                case 1: r = lib.removeBook(code); break;
                case 2: r = lib.reserve(code, id, "N"); break;
                case 3: r = lib.checkout(code, id); break;
                case 4: r = lib.returnBook(code, id); break;
                case 5: r = lib.cancel(code, id); break;
                default: r = lib.reserve(code, id, "N"); break;
            }
            if (r.ok) states.push_back(snapshot(lib));
            if (i % 250 == 0) {
                library::Library reloaded(path);
                CHECK(snapshot(reloaded) == snapshot(lib));
            }
        }
        std::cout << "random actions applied: " << states.size() - 1 << "\n";
        CHECK(states.size() > 100);
        while (states.size() > 1) {
            states.pop_back();
            CHECK(lib.undo().ok);
            CHECK(snapshot(lib) == states.back());
        }
        library::Library reloaded(path);
        CHECK(snapshot(reloaded) == states.front());
    }
    std::remove(path);
}

int main() {
    testStructures();
    testLibrary();
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
