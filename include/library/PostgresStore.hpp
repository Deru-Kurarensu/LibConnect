#pragma once
#include <string>
#include <vector>

#include "library/Store.hpp"

typedef struct pg_conn PGconn;

namespace library {

// Keeps the data in Supabase (PostgreSQL). Only the web version uses this.
// The tables are created by the SQL in supabase/migrations.
class PostgresStore : public Store {
public:
    explicit PostgresStore(const std::string& url);  // throws std::runtime_error
    ~PostgresStore() override;
    PostgresStore(const PostgresStore&) = delete;
    PostgresStore& operator=(const PostgresStore&) = delete;

    std::vector<Book> loadBooks() override;
    std::vector<Reservation> loadReservations() override;
    std::vector<std::string> loadLog(int limit) override;
    void save(const BookState& state, const std::string& logMessage) override;

private:
    PGconn* connection_ = nullptr;

    using Rows = std::vector<std::vector<std::string>>;
    // Values are sent separately from the SQL text (no SQL injection).
    Rows run(const char* sql, const std::vector<std::string>& values = {});
    Rows read(const char* sql, const std::vector<std::string>& values = {});
    void reconnectIfDropped();
};

}  // namespace library
