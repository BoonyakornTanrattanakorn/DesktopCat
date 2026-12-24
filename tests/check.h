// Minimal test support. TEST(name) { CHECK(cond); } then TEST_MAIN()
#pragma once
#include <cstdio>
#include <cstring>
#include <vector>
struct TestCase { const char* name; void (*fn)(); };
inline std::vector<TestCase>& testCases() { static std::vector<TestCase> v; return v; }
inline int& testFailures() { static int n = 0; return n; }
struct TestReg { TestReg(const char* n, void (*f)()) { testCases().push_back({n, f}); } };
#define TEST(name) static void test_##name(); static TestReg reg_##name(#name, test_##name); static void test_##name()
#define CHECK(c) do { if (!(c)) { ++testFailures(); std::printf("    FAILED %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define TEST_MAIN() int main(int argc, char** argv) { \
    int run = 0; \
    for (auto& t : testCases()) { if (argc > 1 && !std::strstr(t.name, argv[1])) continue; \
        int before = testFailures(); t.fn(); ++run; \
        std::printf("%s %s\n", testFailures() == before ? "ok  " : "FAIL", t.name); } \
    std::printf("%d tests, %d failed checks\n", run, testFailures()); return testFailures() ? 1 : 0; }
