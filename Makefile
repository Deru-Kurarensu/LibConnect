CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude
LDLIBS = -lsqlite3
CORE = src/Database.cpp src/Library.cpp src/Benchmark.cpp

libconnect: src/main.cpp $(CORE)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

test_runner: tests/test_main.cpp $(CORE)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

test: test_runner
	./test_runner

run: libconnect
	./libconnect

clean:
	rm -f libconnect libconnect_web test_runner *.o

# Needs the PostgreSQL client headers (libpq-dev) as well as SQLite.
PG_INCLUDE ?= $(shell pg_config --includedir 2>/dev/null)
libconnect_web: src/web_main.cpp src/PostgresStore.cpp $(CORE)
	$(CXX) $(CXXFLAGS) -I$(PG_INCLUDE) $^ -o $@ $(LDLIBS) -lpq -pthread

web: libconnect_web
	./libconnect_web
