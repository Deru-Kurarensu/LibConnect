#pragma once
#include <memory>
#include <string>
#include <vector>

#include "dsa/BST.hpp"
#include "dsa/LinkedList.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Stack.hpp"
#include "library/Models.hpp"
#include "library/Store.hpp"

namespace library {

constexpr int kMaxPerStudent = 3;

struct BookInfo {
    Book book;
    int available = 0;
    int waiting = 0;
};

// The library rules. Keeps the data in our own structures and saves every
// change to the store.
class Library {
public:
    explicit Library(const std::string& dbPath);  // SQLite file
    explicit Library(std::unique_ptr<Store> store);

    void seedIfNew();  // sample books for a brand new database
    Result addBook(Book book);
    Result removeBook(const std::string& code);
    Result reserve(const std::string& code, const std::string& studentId,
                   const std::string& studentName);
    Result checkout(const std::string& code, const std::string& studentId);
    Result returnBook(const std::string& code, const std::string& studentId);
    Result cancel(const std::string& code, const std::string& studentId);
    Result undo();

    bool findBook(const std::string& code, BookInfo& out, std::size_t* visited = nullptr);
    std::vector<BookInfo> directory();  // in-order traversal: sorted by code
    std::vector<BookInfo> searchTitle(const std::string& keyword);
    std::vector<Reservation> waitlist(const std::string& code);
    std::vector<Reservation> activeReservations();
    std::vector<std::string> history(int limit) { return store_->loadLog(limit); }

    std::string nextUndo() const;  // empty if there is nothing to undo
    void clearUndo() {
        while (!undoStack_.empty()) undoStack_.pop();
    }
    std::size_t bookCount() const { return catalog_.size(); }
    std::size_t treeHeight() const { return catalog_.height(); }

private:
    struct CatalogEntry {
        Book book;
        int held = 0;  // copies that are READY or BORROWED
        dsa::Queue<Reservation> waiting;
    };
    struct UndoAction {
        std::string description;
        BookState before;
    };

    std::unique_ptr<Store> store_;
    dsa::BST<std::string, std::unique_ptr<CatalogEntry>> catalog_;
    dsa::LinkedList<Reservation> active_;
    dsa::Stack<UndoAction> undoStack_;
    int nextId_ = 1;

    void load();
    CatalogEntry* entry(const std::string& code);
    BookState capture(const std::string& code);
    void apply(const BookState& state);
    Result commit(BookState before, const std::string& message);
    void promoteNext(CatalogEntry& e, std::string& message);
    Reservation* findActive(const std::string& code, const std::string& studentId);
    int countForStudent(const std::string& studentId);
    static BookInfo info(const CatalogEntry& e);
    void buildBalanced(const std::vector<Book>& sorted, int low, int high);
};

std::string normalizeCode(std::string code);  // trims and upper-cases

}  // namespace library
