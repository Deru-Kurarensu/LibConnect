#pragma once
#include <string>
#include <vector>

#include "library/Store.hpp"

struct sqlite3;

namespace library {

// The only part of the program that talks to SQLite.
class Database : public Store {
public:
    explicit Database(const std::string& path);  // throws std::runtime_error
    ~Database() override;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    std::vector<Book> loadBooks() override;
    std::vector<Reservation> loadReservations() override;
    std::vector<std::string> loadLog(int limit) override;
    void save(const BookState& state, const std::string& logMessage) override;

private:
    sqlite3* db_ = nullptr;
    void exec(const char* sql);
};

}  // namespace library
