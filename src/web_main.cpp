// Web version of LibConnect (Linux only; used for hosting on Render).
// A small HTTP server that calls the same Library class as the console app.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "library/Benchmark.hpp"
#include "library/Database.hpp"
#include "library/Library.hpp"
#include "library/PostgresStore.hpp"

using library::BookInfo;
using library::Library;
using library::Reservation;

namespace {

struct Request {
    std::string method, path;
    std::map<std::string, std::string> headers;  // names in lower case
    std::map<std::string, std::string> params;   // from the query or form body
};

std::string urlDecode(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])) &&
                   std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            out += static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

void parseParams(const std::string& text, std::map<std::string, std::string>& params) {
    std::istringstream in(text);
    std::string pair;
    while (std::getline(in, pair, '&')) {
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos)
            params[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
    }
}

constexpr std::size_t kMaxRequest = 16 * 1024;

bool readRequest(int client, Request& req) {
    std::string data;
    char buffer[2048];
    std::size_t headerEnd;
    while ((headerEnd = data.find("\r\n\r\n")) == std::string::npos) {
        ssize_t n = recv(client, buffer, sizeof buffer, 0);
        if (n <= 0 || data.size() > kMaxRequest) return false;
        data.append(buffer, static_cast<std::size_t>(n));
    }

    std::istringstream head(data.substr(0, headerEnd));
    std::string line, target;
    std::getline(head, line);
    std::istringstream(line) >> req.method >> target;
    while (std::getline(head, line)) {
        std::size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string name = line.substr(0, colon);
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        std::string value = line.substr(colon + 1);
        value.erase(0, value.find_first_not_of(' '));
        if (!value.empty() && value.back() == '\r') value.pop_back();
        req.headers[name] = value;
    }

    std::size_t length = std::strtoul(req.headers["content-length"].c_str(), nullptr, 10);
    if (length > kMaxRequest) return false;
    std::string body = data.substr(headerEnd + 4);
    while (body.size() < length) {
        ssize_t n = recv(client, buffer, sizeof buffer, 0);
        if (n <= 0) return false;
        body.append(buffer, static_cast<std::size_t>(n));
    }

    std::size_t question = target.find('?');
    req.path = target.substr(0, question);
    if (question != std::string::npos) parseParams(target.substr(question + 1), req.params);
    parseParams(body, req.params);
    return true;
}

void respond(int client, const std::string& status, const std::string& type,
             const std::string& body, const std::string& extra = "") {
    std::string reply = "HTTP/1.1 " + status + "\r\nContent-Type: " + type +
                        "\r\nContent-Length: " + std::to_string(body.size()) +
                        "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff"
                        "\r\nX-Frame-Options: DENY\r\nConnection: close\r\n" +
                        extra + "\r\n" + body;
    std::size_t sent = 0;
    while (sent < reply.size()) {
        ssize_t n = send(client, reply.data() + sent, reply.size() - sent, 0);
        if (n <= 0) return;
        sent += static_cast<std::size_t>(n);
    }
}

std::string base64(const std::string& in) {
    static const char* table =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int bits = 0, count = 0;
    for (unsigned char c : in) {
        bits = ((bits << 8) | c) & 0xFFFF;
        count += 8;
        while (count >= 6) out += table[(bits >> (count -= 6)) & 63];
    }
    if (count) out += table[(bits << (6 - count)) & 63];
    while (out.size() % 4) out += '=';
    return out;
}

// Text as a JSON string.
std::string quote(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", c);
            out += escaped;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

template <typename T, typename Fn>
std::string array(const std::vector<T>& items, Fn toJson) {
    std::string out = "[";
    for (std::size_t i = 0; i < items.size(); ++i) out += (i ? "," : "") + toJson(items[i]);
    return out + "]";
}

std::string bookJson(const BookInfo& b) {
    return "{\"code\":" + quote(b.book.code) + ",\"title\":" + quote(b.book.title) +
           ",\"author\":" + quote(b.book.author) + ",\"copies\":" + std::to_string(b.book.copies) +
           ",\"available\":" + std::to_string(b.available) +
           ",\"waiting\":" + std::to_string(b.waiting) + "}";
}

std::string reservationJson(const Reservation& r) {
    return "{\"code\":" + quote(r.bookCode) + ",\"studentId\":" + quote(r.studentId) +
           ",\"name\":" + quote(r.studentName) + ",\"status\":" + quote(library::toString(r.status)) + "}";
}

std::string stateJson(Library& lib) {
    std::vector<BookInfo> books = lib.directory();
    std::vector<Reservation> waiting;
    for (const BookInfo& b : books)
        for (const Reservation& r : lib.waitlist(b.book.code)) waiting.push_back(r);
    return "{\"books\":" + array(books, bookJson) +
           ",\"active\":" + array(lib.activeReservations(), reservationJson) +
           ",\"waiting\":" + array(waiting, reservationJson) +
           ",\"history\":" + array(lib.history(20), quote) +
           ",\"undo\":" + quote(lib.nextUndo()) +
           ",\"treeHeight\":" + std::to_string(lib.treeHeight()) + "}";
}

library::Result act(Library& lib, const std::string& action, std::map<std::string, std::string>& p) {
    if (action == "reserve") return lib.reserve(p["code"], p["studentId"], p["name"]);
    if (action == "checkout") return lib.checkout(p["code"], p["studentId"]);
    if (action == "return") return lib.returnBook(p["code"], p["studentId"]);
    if (action == "cancel") return lib.cancel(p["code"], p["studentId"]);
    if (action == "remove") return lib.removeBook(p["code"]);
    if (action == "undo") return lib.undo();
    if (action == "add") {
        int copies = static_cast<int>(std::strtol(p["copies"].c_str(), nullptr, 10));
        return lib.addBook({p["code"], p["title"], p["author"], copies});
    }
    return {false, "Unknown action."};
}

const std::string kJson = "application/json; charset=utf-8";

void handle(int client, Library& lib, std::mutex& lock, const std::string& page,
            const std::string& expectedAuth) {
    Request req;
    if (!readRequest(client, req)) return;

    if (req.path == "/health") return respond(client, "200 OK", "text/plain", "ok");
    if (!expectedAuth.empty() && req.headers["authorization"] != expectedAuth)
        return respond(client, "401 Unauthorized", "text/plain", "Password required.",
                       "WWW-Authenticate: Basic realm=\"LibConnect\", charset=\"UTF-8\"\r\n");
    if (req.method == "GET" && req.path == "/")
        return respond(client, "200 OK", "text/html; charset=utf-8", page);

    std::lock_guard<std::mutex> guard(lock);  // one request uses the library at a time
    if (req.method == "GET" && req.path == "/api/state")
        return respond(client, "200 OK", kJson, stateJson(lib));
    if (req.method == "GET" && req.path == "/api/find") {
        BookInfo info;
        std::size_t visited = 0;
        bool found = lib.findBook(req.params["code"], info, &visited);
        return respond(client, "200 OK", kJson,
                       "{\"book\":" + (found ? bookJson(info) : "null") +
                           ",\"visited\":" + std::to_string(visited) + "}");
    }
    if (req.method == "GET" && req.path == "/api/search")
        return respond(client, "200 OK", kJson, array(lib.searchTitle(req.params["q"]), bookJson));
    if (req.method == "GET" && req.path == "/api/benchmark") {
        std::ostringstream out;
        library::runBenchmark(out);
        return respond(client, "200 OK", "text/plain; charset=utf-8", out.str());
    }
    if (req.method == "POST" && req.path.rfind("/api/", 0) == 0) {
        // Other websites cannot add this header, so they cannot act as a
        // logged-in user.
        if (req.headers["x-libconnect"] != "1")
            return respond(client, "403 Forbidden", "text/plain", "Forbidden.");
        library::Result result = act(lib, req.path.substr(5), req.params);
        return respond(client, "200 OK", kJson,
                       std::string("{\"ok\":") + (result.ok ? "true" : "false") +
                           ",\"message\":" + quote(result.message) + "}");
    }
    respond(client, "404 Not Found", "text/plain", "Not found.");
}

std::string env(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return value && *value ? value : fallback;
}

}  // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);  // a closed browser tab must not stop the server
    try {
        // Supabase when DATABASE_URL is set, otherwise a local SQLite file.
        std::string url = env("DATABASE_URL", "");
        std::unique_ptr<library::Store> store;
        if (url.empty()) store = std::make_unique<library::Database>(env("DB_PATH", "libconnect.db"));
        else store = std::make_unique<library::PostgresStore>(url);
        std::cout << "Storage: " << (url.empty() ? "SQLite" : "Supabase") << std::endl;
        Library lib(std::move(store));
        lib.seedIfNew();

        std::ifstream file("web/index.html");
        if (!file) throw std::runtime_error("web/index.html not found; run from the project folder");
        std::stringstream page;
        page << file.rdbuf();

        std::string password = env("APP_PASSWORD", "");
        std::string auth = password.empty() ? "" : "Basic " + base64("admin:" + password);
        int port = std::stoi(env("PORT", "8080"));

        int server = socket(AF_INET, SOCK_STREAM, 0);
        int yes = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<uint16_t>(port));
        // Without a password, only this computer can connect.
        address.sin_addr.s_addr = htonl(password.empty() ? INADDR_LOOPBACK : INADDR_ANY);
        if (server < 0 || bind(server, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 ||
            listen(server, 32) != 0)
            throw std::runtime_error("cannot listen on port " + std::to_string(port));
        std::cout << "LibConnect web on port " << port << std::endl;

        std::mutex lock;
        const std::string html = page.str();
        while (true) {
            int client = accept(server, nullptr, nullptr);
            if (client < 0) continue;
            timeval timeout{10, 0};
            setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
            setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
            std::thread([client, &lib, &lock, &html, &auth] {
                try {
                    handle(client, lib, lock, html, auth);
                } catch (const std::exception& ex) {
                    std::cerr << "Request failed: " << ex.what() << std::endl;
                }
                close(client);
            }).detach();
        }
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << '\n';
        return 1;
    }
}
