#pragma once
#include <string>
#include <vector>

#include "library/Models.hpp"

struct sqlite3;

namespace library {

// The only part of the program that talks to SQLite.
class Database {
public:
    explicit Database(const std::string& path);  // throws std::runtime_error
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    std::vector<Book> loadBooks();                // sorted by code
    std::vector<Reservation> loadReservations();  // sorted by id (arrival order)
    std::vector<std::string> loadLog(int limit);  // newest first

    // Replaces the stored rows of one book and adds a log line, all or nothing.
    void save(const BookState& state, const std::string& logMessage);

private:
    sqlite3* db_ = nullptr;
    void exec(const char* sql);
};

}  // namespace library
