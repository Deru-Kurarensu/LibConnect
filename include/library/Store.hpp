#pragma once
#include <string>
#include <vector>

#include "library/Models.hpp"

namespace library {

// Where the data is kept between runs (ADT). Library only knows this interface;
// Database (SQLite) and PostgresStore (Supabase) implement it.
class Store {
public:
    virtual ~Store() = default;
    virtual std::vector<Book> loadBooks() = 0;                // sorted by code
    virtual std::vector<Reservation> loadReservations() = 0;  // sorted by id
    virtual std::vector<std::string> loadLog(int limit) = 0;  // newest first

    // Replaces the stored rows of one book and adds a log line, all or nothing.
    virtual void save(const BookState& state, const std::string& logMessage) = 0;
};

}  // namespace library
