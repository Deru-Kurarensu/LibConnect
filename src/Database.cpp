#include "library/Database.hpp"

#include <sqlite3.h>

#include <stdexcept>

namespace library {
namespace {

// Wraps a prepared statement. Values are bound, never pasted into the SQL text,
// so user input cannot change the query (no SQL injection).
class Statement {
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
    int next_ = 1;

    void check(int rc) {
        if (rc != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db_));
    }

public:
    Statement(sqlite3* db, const char* sql) : db_(db) {
        check(sqlite3_prepare_v2(db_, sql, -1, &stmt_, nullptr));
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(const std::string& value) {
        check(sqlite3_bind_text(stmt_, next_++, value.c_str(), -1, SQLITE_TRANSIENT));
        return *this;
    }
    Statement& bind(int value) {
        check(sqlite3_bind_int(stmt_, next_++, value));
        return *this;
    }
    bool step() {  // true while there is a row to read
        int rc = sqlite3_step(stmt_);
        if (rc == SQLITE_ROW) return true;
        if (rc == SQLITE_DONE) return false;
        throw std::runtime_error(sqlite3_errmsg(db_));
    }
    std::string text(int column) {
        const unsigned char* t = sqlite3_column_text(stmt_, column);
        return t ? reinterpret_cast<const char*>(t) : "";
    }
    int number(int column) { return sqlite3_column_int(stmt_, column); }
};

}  // namespace

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        std::string error = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw std::runtime_error("Cannot open database: " + error);
    }
    try {
        exec("PRAGMA foreign_keys = ON;");
        exec("CREATE TABLE IF NOT EXISTS books ("
             "  code   TEXT PRIMARY KEY,"
             "  title  TEXT NOT NULL,"
             "  author TEXT NOT NULL,"
             "  copies INTEGER NOT NULL CHECK (copies > 0));"
             "CREATE TABLE IF NOT EXISTS reservations ("
             "  id           INTEGER PRIMARY KEY,"
             "  book_code    TEXT NOT NULL REFERENCES books(code),"
             "  student_id   TEXT NOT NULL,"
             "  student_name TEXT NOT NULL,"
             "  status       INTEGER NOT NULL CHECK (status IN (0, 1, 2)),"
             "  UNIQUE (book_code, student_id));"
             "CREATE TABLE IF NOT EXISTS activity_log ("
             "  id      INTEGER PRIMARY KEY AUTOINCREMENT,"
             "  at      TEXT NOT NULL DEFAULT (datetime('now', 'localtime')),"
             "  message TEXT NOT NULL);");
    } catch (...) {
        sqlite3_close(db_);
        throw;
    }
}

Database::~Database() { sqlite3_close(db_); }

void Database::exec(const char* sql) {
    char* error = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : "SQL error";
        sqlite3_free(error);
        throw std::runtime_error(message);
    }
}

std::vector<Book> Database::loadBooks() {
    Statement q(db_, "SELECT code, title, author, copies FROM books ORDER BY code");
    std::vector<Book> books;
    while (q.step()) books.push_back({q.text(0), q.text(1), q.text(2), q.number(3)});
    return books;
}

std::vector<Reservation> Database::loadReservations() {
    Statement q(db_,
                "SELECT id, book_code, student_id, student_name, status "
                "FROM reservations ORDER BY id");
    std::vector<Reservation> list;
    while (q.step())
        list.push_back({q.number(0), q.text(1), q.text(2), q.text(3),
                        static_cast<Status>(q.number(4))});
    return list;
}

std::vector<std::string> Database::loadLog(int limit) {
    Statement q(db_, "SELECT at, message FROM activity_log ORDER BY id DESC LIMIT ?");
    q.bind(limit);
    std::vector<std::string> lines;
    while (q.step()) lines.push_back(q.text(0) + "  " + q.text(1));
    return lines;
}

void Database::save(const BookState& state, const std::string& logMessage) {
    exec("BEGIN IMMEDIATE;");
    try {
        Statement(db_, "DELETE FROM reservations WHERE book_code = ?").bind(state.code).step();
        Statement(db_, "DELETE FROM books WHERE code = ?").bind(state.code).step();
        if (state.book) {
            const Book& b = *state.book;
            Statement(db_, "INSERT INTO books (code, title, author, copies) VALUES (?, ?, ?, ?)")
                .bind(b.code).bind(b.title).bind(b.author).bind(b.copies).step();
            for (const Reservation& r : state.reservations)
                Statement(db_,
                          "INSERT INTO reservations (id, book_code, student_id, student_name, status) "
                          "VALUES (?, ?, ?, ?, ?)")
                    .bind(r.id).bind(r.bookCode).bind(r.studentId).bind(r.studentName)
                    .bind(static_cast<int>(r.status)).step();
        }
        Statement(db_, "INSERT INTO activity_log (message) VALUES (?)").bind(logMessage).step();
        exec("COMMIT;");
    } catch (...) {
        sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr);
        throw;
    }
}

}  // namespace library
