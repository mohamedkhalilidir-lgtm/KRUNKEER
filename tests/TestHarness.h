#pragma once
//
// tests/TestHarness.h
//
// Tiny single-header assertion + test-runner. No external deps.
// Drag-and-drop replacement for Catch2 if you want zero third-party footprint.
//

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <functional>
#include <utility>
#include <cmath>

namespace krk::test {

struct Case {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

struct Registrar {
    Registrar(std::string n, std::function<void()> f) {
        registry().push_back({ std::move(n), std::move(f) });
    }
};

struct AssertionFailed {
    std::string file; int line; std::string expr;
};

inline thread_local AssertionFailed g_lastFailure{};

#define KRK_REQUIRE(cond) \
    do { if (!(cond)) { krk::test::g_lastFailure = {__FILE__, __LINE__, #cond}; throw krk::test::g_lastFailure; } } while(0)

#define KRK_REQUIRE_EQ(a, b) KRK_REQUIRE((a) == (b))
#define KRK_REQUIRE_NEAR(a, b, eps) KRK_REQUIRE(std::fabs((a) - (b)) <= (eps))

inline int runAll() {
    std::size_t passed = 0, failed = 0;
    std::printf("[test] Running %zu cases.\n", krk::test::registry().size());
    for (auto& c : krk::test::registry()) {
        try {
            c.fn();
            std::printf("  [ OK ] %s\n", c.name.c_str());
            ++passed;
        } catch (const AssertionFailed& f) {
            std::printf("  [FAIL] %s\n          %s:%d  (%s)\n",
                        c.name.c_str(), f.file.c_str(), f.line, f.expr.c_str());
            ++failed;
        } catch (const std::exception& e) {
            std::printf("  [FAIL] %s\n          exception: %s\n",
                        c.name.c_str(), e.what());
            ++failed;
        }
    }
    std::printf("[test] %zu passed, %zu failed.\n", passed, failed);
    return failed == 0 ? 0 : 1;
}

} // namespace krk::test

#define KRK_TEST(name) \
    static void krk_test_##name(); \
    static krk::test::Registrar krk_reg_##name(#name, &krk_test_##name); \
    static void krk_test_##name()
