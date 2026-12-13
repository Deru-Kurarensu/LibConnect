#include "library/Benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <numeric>
#include <ostream>
#include <random>
#include <vector>

#include "dsa/BST.hpp"
#include "dsa/LinkedList.hpp"

namespace library {
namespace {

struct Measure {
    double comparisons;  // average per search
    double microseconds;
};

template <typename Search>
Measure measure(int n, Search search) {
    std::size_t total = 0;
    auto start = std::chrono::steady_clock::now();
    for (int key = 0; key < n; ++key) search(key, total);  // every key once
    auto end = std::chrono::steady_clock::now();
    double us = std::chrono::duration<double, std::micro>(end - start).count();
    return {static_cast<double>(total) / n, us / n};
}

void row(std::ostream& out, int n, const char* structure, std::size_t height, Measure m) {
    out << std::left << std::setw(8) << n << std::setw(28) << structure << std::right
        << std::setw(8) << height << std::setw(16) << std::fixed << std::setprecision(1)
        << m.comparisons << std::setw(14) << std::setprecision(3) << m.microseconds << '\n';
}

}  // namespace

void runBenchmark(std::ostream& out) {
    out << std::left << std::setw(8) << "n" << std::setw(28) << "structure" << std::right
        << std::setw(8) << "height" << std::setw(16) << "avg compares" << std::setw(14)
        << "avg us" << '\n';

    for (int n : {1000, 10000}) {
        std::vector<int> keys(n);
        std::iota(keys.begin(), keys.end(), 0);

        dsa::LinkedList<int> list;
        dsa::BST<int, int> sorted, shuffled;
        for (int k : keys) {
            list.pushBack(k);
            sorted.insert(k, k);  // worst case: sorted input
        }
        std::mt19937 random(42);  // fixed seed: same result every run
        std::shuffle(keys.begin(), keys.end(), random);
        for (int k : keys) shuffled.insert(k, k);

        row(out, n, "Linked list", list.size(), measure(n, [&](int key, std::size_t& count) {
                list.findIf([&](int x) {
                    ++count;
                    return x == key;
                });
            }));
        row(out, n, "BST, shuffled input", shuffled.height(),
            measure(n, [&](int key, std::size_t& count) { shuffled.find(key, &count); }));
        row(out, n, "BST, sorted input (worst)", sorted.height(),
            measure(n, [&](int key, std::size_t& count) { sorted.find(key, &count); }));
    }
    out << "Times differ between computers; comparisons and heights do not change much.\n";
}

}  // namespace library
