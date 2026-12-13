#pragma once
#include <optional>
#include <string>
#include <vector>

namespace library {

// Waiting: in the book's queue. Ready: a copy is held for pickup.
// Borrowed: the student has the copy.
enum class Status { Waiting = 0, Ready = 1, Borrowed = 2 };

inline const char* toString(Status s) {
    switch (s) {
        case Status::Waiting: return "WAITING";
        case Status::Ready: return "READY";
        case Status::Borrowed: return "BORROWED";
    }
    return "?";
}

struct Book {
    std::string code;  // primary key, e.g. CPE-201
    std::string title;
    std::string author;
    int copies = 1;
};

struct Reservation {
    int id = 0;  // increases with arrival time
    std::string bookCode;
    std::string studentId;
    std::string studentName;
    Status status = Status::Waiting;
};

// Everything about one book at one moment. Used for saving and for undo.
struct BookState {
    std::string code;
    std::optional<Book> book;  // empty: the book is not in the catalog
    std::vector<Reservation> reservations;
};

struct Result {
    bool ok = false;
    std::string message;
};

}  // namespace library
