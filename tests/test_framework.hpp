// test_framework.hpp - a tiny dependency-free unit test framework.
//
//   TEST(lexer_keywords) { CHECK_EQ(kinds("if"), "KW_IF EOF"); }
//
// Every TEST registers itself in a global list; tests/test_main.cpp runs them
// all (or only those whose name contains argv[1]) and reports failures.
#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testing {

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures() {
    static int n = 0;
    return n;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline void reportFailure(const char* file, int line, const std::string& what) {
    ++failures();
    std::cerr << "  FAILED " << file << ':' << line << ": " << what << '\n';
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const char* exprA, const char* exprB, const char* file,
                int line) {
    if (actual == expected) return;
    std::ostringstream os;
    os << exprA << " == " << exprB << "\n    actual:   " << actual << "\n    expected: " << expected;
    reportFailure(file, line, os.str());
}

}  // namespace testing

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)
#define TEST(name)                                                                     \
    static void TEST_CONCAT(test_, name)();                                            \
    static ::testing::Registrar TEST_CONCAT(registrar_, name)(#name, TEST_CONCAT(test_, name)); \
    static void TEST_CONCAT(test_, name)()

#define CHECK(cond) \
    ((cond) ? (void)0 : ::testing::reportFailure(__FILE__, __LINE__, "CHECK(" #cond ")"))
#define CHECK_EQ(actual, expected) \
    ::testing::checkEqual((actual), (expected), #actual, #expected, __FILE__, __LINE__)
