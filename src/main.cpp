#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "library/Benchmark.hpp"
#include "library/Library.hpp"

using library::BookInfo;
using library::Library;
using library::Reservation;
using library::Result;

namespace {

std::string ask(const std::string& prompt) {
    std::cout << prompt << ": " << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) {  // input closed: leave cleanly
        std::cout << '\n';
        std::exit(0);
    }
    return line;
}

void show(const Result& r) {
    std::cout << (r.ok ? "[OK] " : "[!] ") << r.message << '\n';
}

std::string clip(const std::string& text, std::size_t width) {
    return text.size() <= width ? text : text.substr(0, width - 3) + "...";
}

void printBooks(const std::vector<BookInfo>& books) {
    if (books.empty()) {
        std::cout << "No books found.\n";
        return;
    }
    std::cout << std::left << std::setw(10) << "CODE" << std::setw(40) << "TITLE"
              << std::setw(22) << "AUTHOR" << "AVAILABLE  WAITING\n";
    for (const BookInfo& b : books)
        std::cout << std::setw(10) << b.book.code << std::setw(40) << clip(b.book.title, 38)
                  << std::setw(22) << clip(b.book.author, 20) << std::setw(11)
                  << (std::to_string(b.available) + "/" + std::to_string(b.book.copies))
                  << b.waiting << '\n';
}

void printReservations(const std::vector<Reservation>& list, const std::string& empty) {
    if (list.empty()) {
        std::cout << empty << '\n';
        return;
    }
    int position = 1;
    for (const Reservation& r : list)
        std::cout << std::right << std::setw(3) << position++ << ". " << std::left
                  << std::setw(10) << r.bookCode << std::setw(16) << r.studentId
                  << std::setw(28) << clip(r.studentName, 26) << library::toString(r.status)
                  << '\n';
}

void seed(Library& lib) {
    if (lib.bookCount() > 0 || !lib.history(1).empty()) return;
    // Sample data. Added in mixed order so the tree stays fairly balanced.
    lib.addBook({"CPE-201", "Data Structures and Algorithms in C++", "Goodrich", 2});
    lib.addBook({"CPE-101", "Introduction to Computing", "Sample Author", 3});
    lib.addBook({"ECE-110", "Fundamentals of Electric Circuits", "Alexander", 2});
    lib.addBook({"CPE-150", "The C++ Programming Language", "Stroustrup", 1});
    lib.addBook({"CPE-310", "Database System Concepts", "Silberschatz", 2});
    lib.addBook({"MAT-101", "Calculus: Early Transcendentals", "Stewart", 4});
    lib.addBook({"CPE-420", "Embedded Systems Design", "Sample Author", 1});
    lib.clearUndo();  // sample books are not the user's own actions
}

void addBook(Library& lib) {
    library::Book book;
    book.code = ask("Book code (e.g. CPE-500)");
    book.title = ask("Title");
    book.author = ask("Author");
    std::string copies = ask("Number of copies");
    try {
        std::size_t used = 0;
        book.copies = std::stoi(copies, &used);
        if (used != copies.size()) throw std::invalid_argument("extra text");
    } catch (const std::exception&) {
        std::cout << "[!] Copies must be a whole number.\n";
        return;
    }
    show(lib.addBook(book));
}

void findBook(Library& lib) {
    std::string code = ask("Book code");
    BookInfo info;
    std::size_t visited = 0;
    bool found = lib.findBook(code, info, &visited);
    if (found) printBooks({info});
    else std::cout << "[!] Not found.\n";
    std::cout << "(BST examined " << visited << " of " << lib.bookCount()
              << " books, tree height " << lib.treeHeight() << ")\n";
}

void menu(const Library& lib) {
    std::cout << "\n===== LibConnect: Library Book Reservation =====\n"
                 " BOOKS                         RESERVATIONS\n"
                 "  1. Directory (sorted)         6. Reserve a book\n"
                 "  2. Find by book code          7. Pick up (check out)\n"
                 "  3. Search by title            8. Return a book\n"
                 "  4. Add a book                 9. Cancel a reservation\n"
                 "  5. Remove a book             10. Active (ready / borrowed)\n"
                 "                               11. Waitlist of a book\n"
                 " SYSTEM\n"
                 " 12. Undo last action          13. Activity history\n"
                 " 14. Big-O speed test           0. Exit\n";
    std::string last = lib.nextUndo();
    if (!last.empty()) std::cout << "Undo would reverse: " << last << '\n';
}

// Returns false when the user chooses Exit.
bool handle(Library& lib, const std::string& choice) {
    if (choice == "1") printBooks(lib.directory());
    else if (choice == "2") findBook(lib);
    else if (choice == "3") printBooks(lib.searchTitle(ask("Word in the title")));
    else if (choice == "4") addBook(lib);
    else if (choice == "5") show(lib.removeBook(ask("Book code")));
    else if (choice == "6") {
        std::string code = ask("Book code");
        std::string id = ask("Student ID");
        std::string name = ask("Student name");
        show(lib.reserve(code, id, name));
    } else if (choice == "7" || choice == "8" || choice == "9") {
        std::string code = ask("Book code");
        std::string id = ask("Student ID");
        if (choice == "7") show(lib.checkout(code, id));
        else if (choice == "8") show(lib.returnBook(code, id));
        else show(lib.cancel(code, id));
    } else if (choice == "10") {
        printReservations(lib.activeReservations(), "No active reservations.");
    } else if (choice == "11") {
        printReservations(lib.waitlist(ask("Book code")), "Nobody is waiting.");
    } else if (choice == "12") {
        show(lib.undo());
    } else if (choice == "13") {
        for (const std::string& line : lib.history(20)) std::cout << line << '\n';
    } else if (choice == "14") {
        library::runBenchmark(std::cout);
    } else if (choice == "0") {
        return false;
    } else {
        std::cout << "[!] Choose a number from the menu.\n";
    }
    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        Library lib(argc > 1 ? argv[1] : "libconnect.db");
        seed(lib);
        while (true) {
            menu(lib);
            if (!handle(lib, ask("Choice"))) break;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
    return 0;
}
