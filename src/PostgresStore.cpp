#include "library/PostgresStore.hpp"

#include <libpq-fe.h>

#include <memory>
#include <stdexcept>

namespace library {

PostgresStore::PostgresStore(const std::string& url) : connection_(PQconnectdb(url.c_str())) {
    if (PQstatus(connection_) != CONNECTION_OK) {
        std::string error = PQerrorMessage(connection_);
        PQfinish(connection_);
        throw std::runtime_error("Cannot connect to Supabase: " + error);
    }
}

PostgresStore::~PostgresStore() { PQfinish(connection_); }

PostgresStore::Rows PostgresStore::run(const char* sql, const std::vector<std::string>& values) {
    std::vector<const char*> pointers;
    for (const std::string& v : values) pointers.push_back(v.c_str());
    std::unique_ptr<PGresult, decltype(&PQclear)> result(
        PQexecParams(connection_, sql, static_cast<int>(values.size()), nullptr, pointers.data(),
                     nullptr, nullptr, 0),
        &PQclear);
    ExecStatusType status = PQresultStatus(result.get());
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK)
        throw std::runtime_error(PQerrorMessage(connection_));

    Rows rows(PQntuples(result.get()));
    for (std::size_t r = 0; r < rows.size(); ++r)
        for (int c = 0; c < PQnfields(result.get()); ++c)
            rows[r].push_back(PQgetvalue(result.get(), static_cast<int>(r), c));
    return rows;
}

// An idle connection can be closed by the server. Open it again if so.
void PostgresStore::reconnectIfDropped() {
    PGresult* ping = PQexec(connection_, "");
    PQclear(ping);
    if (PQstatus(connection_) != CONNECTION_OK) PQreset(connection_);
}

PostgresStore::Rows PostgresStore::read(const char* sql, const std::vector<std::string>& values) {
    reconnectIfDropped();
    return run(sql, values);
}

std::vector<Book> PostgresStore::loadBooks() {
    std::vector<Book> books;
    for (const auto& row :
         read("SELECT code, title, author, copies FROM libconnect.books ORDER BY code"))
        books.push_back({row[0], row[1], row[2], std::stoi(row[3])});
    return books;
}

std::vector<Reservation> PostgresStore::loadReservations() {
    std::vector<Reservation> list;
    for (const auto& row : read("SELECT id, book_code, student_id, student_name, status "
                                "FROM libconnect.reservations ORDER BY id"))
        list.push_back({std::stoi(row[0]), row[1], row[2], row[3],
                        static_cast<Status>(std::stoi(row[4]))});
    return list;
}

std::vector<std::string> PostgresStore::loadLog(int limit) {
    std::vector<std::string> lines;
    for (const auto& row :
         read("SELECT to_char(at AT TIME ZONE 'Asia/Manila', 'YYYY-MM-DD HH24:MI:SS'), message "
              "FROM libconnect.activity_log ORDER BY id DESC LIMIT $1",
              {std::to_string(limit)}))
        lines.push_back(row[0] + "  " + row[1]);
    return lines;
}

void PostgresStore::save(const BookState& state, const std::string& logMessage) {
    reconnectIfDropped();
    run("BEGIN");
    try {
        run("DELETE FROM libconnect.reservations WHERE book_code = $1", {state.code});
        run("DELETE FROM libconnect.books WHERE code = $1", {state.code});
        if (state.book) {
            const Book& b = *state.book;
            run("INSERT INTO libconnect.books (code, title, author, copies) VALUES ($1, $2, $3, $4)",
                {b.code, b.title, b.author, std::to_string(b.copies)});
            for (const Reservation& r : state.reservations)
                run("INSERT INTO libconnect.reservations "
                    "(id, book_code, student_id, student_name, status) VALUES ($1, $2, $3, $4, $5)",
                    {std::to_string(r.id), r.bookCode, r.studentId, r.studentName,
                     std::to_string(static_cast<int>(r.status))});
        }
        run("INSERT INTO libconnect.activity_log (message) VALUES ($1)", {logMessage});
        run("COMMIT");
    } catch (...) {
        PQclear(PQexec(connection_, "ROLLBACK"));
        throw;
    }
}

}  // namespace library
