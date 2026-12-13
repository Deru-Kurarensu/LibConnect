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
	rm -f libconnect test_runner *.o
