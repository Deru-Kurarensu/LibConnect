# LibConnect

A library book reservation system written in C++17 with an SQLite database.
DSA culminating project (by pair).

## The problem

When every copy of a book is out, students have to keep coming back to ask, and
there is no fair record of who asked first. LibConnect holds a copy for pickup
when one is free, keeps a first-come, first-served waitlist when none is, and
passes a returned copy to the next student automatically.

## Setup on Windows (VS Code)

Pick **one** of the two options.

**Option A: MSYS2 (compiler and SQLite together)**

1. Install MSYS2 from <https://www.msys2.org>.
2. In the "MSYS2 UCRT64" terminal, run:
   `pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sqlite3`
3. Add `C:\msys64\ucrt64\bin` to your Windows PATH, then restart VS Code.

**Option B: you already have MinGW (`g++` and `gcc` work)**

1. Download the "amalgamation" zip from <https://www.sqlite.org/download.html>.
2. Copy `sqlite3.c` and `sqlite3.h` into the `third_party` folder.

Then open the project folder in VS Code and press **Ctrl+Shift+B**, or run:

```
.\build.bat
.\libconnect.exe
```

## Linux or macOS

Install a C++ compiler and the SQLite development package, then run `make run`.

## Web version (Render + Supabase)

The same C++ classes behind a web page (`src/web_main.cpp`, `web/index.html`).
It runs on Linux, including Codespaces and Render; it does not build on Windows.

Building it also needs the PostgreSQL client library (`libpq-dev`).

```
make web        # http://localhost:8080
```

Without `APP_PASSWORD` it accepts connections only from the same computer. To
open it to others, set `APP_PASSWORD`; sign in with the user name `admin`.
**Storage.** With `DATABASE_URL` set, the web version keeps its data in Supabase
(tables in `supabase/migrations`, schema `libconnect`). Without it, it uses a
local SQLite file. The console app always uses SQLite.

**Hosting.** Render builds it from the `Dockerfile`; `render.yaml` describes the
service. Set `DATABASE_URL` to the Supabase **session pooler** string for the
`libconnect_app` role, ending in `?sslmode=require`. Keep it out of Git.

The server loads the data when it starts. If you edit rows in the Supabase
dashboard, restart the service to see them.

## Tests

```
make test
```

On Windows without `make`:

```
g++ -std=c++17 -Iinclude tests/test_main.cpp src/Database.cpp src/Library.cpp src/Benchmark.cpp -o test_runner.exe -lsqlite3
.\test_runner.exe
```

(With Option B, add `-Ithird_party` and replace `-lsqlite3` with `third_party/sqlite3.o`
after running `build.bat` once.)

## Where each DSA concept is

| Concept | Code | Used for |
|---|---|---|
| ADTs | `include/library/Models.hpp`, classes `Library` and `Database` | Book, Reservation, encapsulated operations |
| Linked list | `include/dsa/LinkedList.hpp` | Active reservations (ready or borrowed) |
| Queue (FIFO) | `include/dsa/Queue.hpp` | One waitlist per book |
| Stack (LIFO) | `include/dsa/Stack.hpp` | Undo last action |
| Binary search tree | `include/dsa/BST.hpp` | Catalog by book code; sorted directory |
| Big-O | `docs/ANALYSIS.md`, menu option 14 | Analysis and measured comparison |

All four structures are written by hand. `std::vector` is only used to pass
lists between parts of the program and to prepare data.

## Rules

- A student may hold up to 3 reservations, and only one per book.
- Status goes `WAITING` → `READY` → `BORROWED`. A free copy skips straight to `READY`.
- Returning or cancelling a held copy promotes the first student in the queue.
- A book with reservations cannot be removed.
- Undo works on actions from the current session. The history is kept in the database.

## Files

```
include/dsa/       the data structures
include/library/   headers for the models, rules, database and speed test
src/               implementation and console menu
tests/             automated checks
docs/              analysis and presentation guide
```

The data is saved in `libconnect.db` in the folder you run the program from.
Delete that file to start over with the sample books.
