#include "library/Library.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include "library/Database.hpp"

namespace library {
namespace {

std::string trim(const std::string& s) {
    const char* spaces = " \t\r\n";
    std::size_t first = s.find_first_not_of(spaces);
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(spaces) - first + 1);
}

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

Result fail(std::string message) { return {false, std::move(message)}; }

}  // namespace

std::string normalizeCode(std::string code) { return upper(trim(code)); }

Library::Library(const std::string& dbPath)
    : store_(std::make_unique<Database>(dbPath)) {
    load();
}

Library::Library(std::unique_ptr<Store> store) : store_(std::move(store)) { load(); }

void Library::load() {
    // Rows arrive sorted. Inserting them in that order would turn the BST into
    // a straight line, so we insert the middle one first, then each half.
    std::vector<Book> books = store_->loadBooks();
    buildBalanced(books, 0, static_cast<int>(books.size()) - 1);

    for (const Reservation& r : store_->loadReservations()) {
        CatalogEntry* e = entry(r.bookCode);
        if (!e) continue;
        if (r.status == Status::Waiting) {
            e->waiting.enqueue(r);
        } else {
            active_.pushBack(r);
            ++e->held;
        }
        nextId_ = std::max(nextId_, r.id + 1);
    }
}

void Library::buildBalanced(const std::vector<Book>& sorted, int low, int high) {
    if (low > high) return;
    int mid = low + (high - low) / 2;
    auto e = std::make_unique<CatalogEntry>();
    e->book = sorted[mid];
    catalog_.insert(sorted[mid].code, std::move(e));
    buildBalanced(sorted, low, mid - 1);
    buildBalanced(sorted, mid + 1, high);
}

Library::CatalogEntry* Library::entry(const std::string& code) {
    std::unique_ptr<CatalogEntry>* found = catalog_.find(code);
    return found ? found->get() : nullptr;
}

// Copy of one book and its reservations.
BookState Library::capture(const std::string& code) {
    BookState state;
    state.code = code;
    CatalogEntry* e = entry(code);
    if (!e) return state;
    state.book = e->book;
    active_.forEach([&](const Reservation& r) {
        if (r.bookCode == code) state.reservations.push_back(r);
    });
    e->waiting.forEach([&](const Reservation& r) { state.reservations.push_back(r); });
    return state;
}

// Puts one book back exactly as described by the state (used by undo).
void Library::apply(const BookState& state) {
    active_.removeIf([&](const Reservation& r) { return r.bookCode == state.code; });
    if (!state.book) {
        catalog_.remove(state.code);
        return;
    }
    if (!entry(state.code)) catalog_.insert(state.code, std::make_unique<CatalogEntry>());
    CatalogEntry* e = entry(state.code);
    e->book = *state.book;
    e->held = 0;
    e->waiting.clear();

    std::vector<Reservation> ordered = state.reservations;
    std::sort(ordered.begin(), ordered.end(),
              [](const Reservation& a, const Reservation& b) { return a.id < b.id; });
    for (const Reservation& r : ordered) {
        if (r.status == Status::Waiting) {
            e->waiting.enqueue(r);
        } else {
            active_.pushBack(r);
            ++e->held;
        }
    }
}

// Saves a change and remembers how to undo it. If saving fails, memory is
// rolled back so it never disagrees with the database.
Result Library::commit(BookState before, const std::string& message) {
    try {
        store_->save(capture(before.code), message);
    } catch (const std::exception& ex) {
        apply(before);
        return fail(std::string("Not saved: ") + ex.what());
    }
    undoStack_.push({message, std::move(before)});
    return {true, message};
}

void Library::promoteNext(CatalogEntry& e, std::string& message) {
    while (e.held < e.book.copies && !e.waiting.empty()) {
        Reservation next = e.waiting.dequeue();  // first come, first served
        next.status = Status::Ready;
        message += " Next in line " + next.studentName + " (" + next.studentId +
                   ") can now pick it up.";
        active_.pushBack(std::move(next));
        ++e.held;
    }
}

Reservation* Library::findActive(const std::string& code, const std::string& studentId) {
    return active_.findIf([&](const Reservation& r) {
        return r.bookCode == code && r.studentId == studentId;
    });
}

int Library::countForStudent(const std::string& studentId) {
    int count = 0;
    active_.forEach([&](const Reservation& r) {
        if (r.studentId == studentId) ++count;
    });
    catalog_.forEachInOrder([&](const std::string&, const std::unique_ptr<CatalogEntry>& e) {
        e->waiting.forEach([&](const Reservation& r) {
            if (r.studentId == studentId) ++count;
        });
    });
    return count;
}

void Library::seedIfNew() {
    if (bookCount() > 0 || !history(1).empty()) return;
    // Sample data. Added in mixed order so the tree stays fairly balanced.
    addBook({"CPE-201", "Data Structures and Algorithms in C++", "Goodrich", 2});
    addBook({"CPE-101", "Introduction to Computing", "Sample Author", 3});
    addBook({"ECE-110", "Fundamentals of Electric Circuits", "Alexander", 2});
    addBook({"CPE-150", "The C++ Programming Language", "Stroustrup", 1});
    addBook({"CPE-310", "Database System Concepts", "Silberschatz", 2});
    addBook({"MAT-101", "Calculus: Early Transcendentals", "Stewart", 4});
    addBook({"CPE-420", "Embedded Systems Design", "Sample Author", 1});
    clearUndo();  // sample books are not the user's own actions
}

Result Library::addBook(Book book) {
    book.code = normalizeCode(book.code);
    book.title = trim(book.title);
    book.author = trim(book.author);
    if (book.code.empty() || book.title.empty() || book.author.empty())
        return fail("Code, title and author are required.");
    if (book.copies < 1 || book.copies > 1000) return fail("Copies must be from 1 to 1000.");
    if (entry(book.code)) return fail("Book code " + book.code + " already exists.");

    BookState before = capture(book.code);
    auto e = std::make_unique<CatalogEntry>();
    e->book = book;
    catalog_.insert(book.code, std::move(e));
    return commit(std::move(before), "Added " + book.code + " \"" + book.title + "\".");
}

Result Library::removeBook(const std::string& rawCode) {
    std::string code = normalizeCode(rawCode);
    CatalogEntry* e = entry(code);
    if (!e) return fail("No book with code " + code + ".");
    if (e->held > 0 || !e->waiting.empty())
        return fail("Cannot remove: the book still has reservations.");

    BookState before = capture(code);
    std::string title = e->book.title;
    catalog_.remove(code);
    return commit(std::move(before), "Removed " + code + " \"" + title + "\".");
}

Result Library::reserve(const std::string& rawCode, const std::string& rawId,
                        const std::string& rawName) {
    std::string code = normalizeCode(rawCode);
    std::string id = upper(trim(rawId));
    std::string name = trim(rawName);
    if (id.empty() || name.empty()) return fail("Student ID and name are required.");
    CatalogEntry* e = entry(code);
    if (!e) return fail("No book with code " + code + ".");

    bool already = findActive(code, id) != nullptr;
    e->waiting.forEach([&](const Reservation& r) { already = already || r.studentId == id; });
    if (already) return fail(id + " already has a reservation for this book.");
    if (countForStudent(id) >= kMaxPerStudent)
        return fail(id + " already has " + std::to_string(kMaxPerStudent) + " reservations.");

    BookState before = capture(code);
    Reservation r{nextId_++, code, id, name, Status::Waiting};
    std::string message = name + " (" + id + ") reserved " + code + ".";
    if (e->held < e->book.copies && e->waiting.empty()) {
        r.status = Status::Ready;
        message += " A copy is ready for pickup.";
        active_.pushBack(std::move(r));
        ++e->held;
    } else {
        e->waiting.enqueue(std::move(r));
        message += " Waitlist position " + std::to_string(e->waiting.size()) + ".";
    }
    return commit(std::move(before), message);
}

Result Library::checkout(const std::string& rawCode, const std::string& rawId) {
    std::string code = normalizeCode(rawCode);
    std::string id = upper(trim(rawId));
    Reservation* r = findActive(code, id);
    if (!r || r->status != Status::Ready)
        return fail("No copy of " + code + " is waiting for pickup by " + id + ".");

    BookState before = capture(code);
    r->status = Status::Borrowed;
    return commit(std::move(before), r->studentName + " (" + id + ") borrowed " + code + ".");
}

Result Library::returnBook(const std::string& rawCode, const std::string& rawId) {
    std::string code = normalizeCode(rawCode);
    std::string id = upper(trim(rawId));
    Reservation* r = findActive(code, id);
    if (!r || r->status != Status::Borrowed)
        return fail(id + " has not borrowed " + code + ".");

    BookState before = capture(code);
    CatalogEntry* e = entry(code);
    std::string message = r->studentName + " (" + id + ") returned " + code + ".";
    active_.removeIf([&](const Reservation& x) { return x.bookCode == code && x.studentId == id; });
    --e->held;
    promoteNext(*e, message);
    return commit(std::move(before), message);
}

Result Library::cancel(const std::string& rawCode, const std::string& rawId) {
    std::string code = normalizeCode(rawCode);
    std::string id = upper(trim(rawId));
    CatalogEntry* e = entry(code);
    if (!e) return fail("No book with code " + code + ".");

    BookState before = capture(code);
    std::string message = id + " cancelled the reservation for " + code + ".";
    Reservation* r = findActive(code, id);
    if (r) {
        if (r->status == Status::Borrowed)
            return fail("The book is already borrowed. Use Return instead.");
        active_.removeIf([&](const Reservation& x) { return x.bookCode == code && x.studentId == id; });
        --e->held;
        promoteNext(*e, message);
        return commit(std::move(before), message);
    }

    // A queue only removes from the front, so rotate it once and skip the
    // student who is leaving. Everyone else keeps their order.
    bool found = false;
    for (std::size_t i = e->waiting.size(); i > 0; --i) {
        Reservation next = e->waiting.dequeue();
        if (next.studentId == id) found = true;
        else e->waiting.enqueue(std::move(next));
    }
    if (!found) return fail(id + " has no reservation for " + code + ".");
    return commit(std::move(before), message);
}

Result Library::undo() {
    if (undoStack_.empty()) return fail("Nothing to undo.");
    const UndoAction& action = undoStack_.peek();
    std::string message = "Undid: " + action.description;
    try {
        store_->save(action.before, message);
    } catch (const std::exception& ex) {
        return fail(std::string("Not saved: ") + ex.what());
    }
    apply(undoStack_.pop().before);
    return {true, message};
}

std::string Library::nextUndo() const {
    return undoStack_.empty() ? "" : undoStack_.peek().description;
}

BookInfo Library::info(const CatalogEntry& e) {
    return {e.book, e.book.copies - e.held, static_cast<int>(e.waiting.size())};
}

bool Library::findBook(const std::string& code, BookInfo& out, std::size_t* visited) {
    std::unique_ptr<CatalogEntry>* found = catalog_.find(normalizeCode(code), visited);
    if (!found) return false;
    out = info(**found);
    return true;
}

std::vector<BookInfo> Library::directory() {
    std::vector<BookInfo> list;
    catalog_.forEachInOrder([&](const std::string&, const std::unique_ptr<CatalogEntry>& e) {
        list.push_back(info(*e));
    });
    return list;
}

std::vector<BookInfo> Library::searchTitle(const std::string& keyword) {
    // The tree is ordered by code, not title, so every book must be checked: O(n).
    std::string wanted = upper(trim(keyword));
    std::vector<BookInfo> matches;
    if (wanted.empty()) return matches;
    for (BookInfo& b : directory())
        if (upper(b.book.title).find(wanted) != std::string::npos) matches.push_back(b);
    return matches;
}

std::vector<Reservation> Library::waitlist(const std::string& code) {
    std::vector<Reservation> list;
    if (CatalogEntry* e = entry(normalizeCode(code)))
        e->waiting.forEach([&](const Reservation& r) { list.push_back(r); });
    return list;
}

std::vector<Reservation> Library::activeReservations() {
    std::vector<Reservation> list;
    active_.forEach([&](const Reservation& r) { list.push_back(r); });
    return list;
}

}  // namespace library
