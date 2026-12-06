#pragma once
// Minimal self-contained test framework (no external dependency).

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace cgrtest {

struct TestCase { std::string name; std::function<void()> fn; };

inline std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
inline int& failures() { static int f = 0; return f; }

struct Registrar {
    Registrar(std::string name, std::function<void()> fn) { registry().push_back({std::move(name), std::move(fn)}); }
};

inline void report(bool ok, const char* expr, const char* file, int line, const std::string& extra = {}) {
    if (ok) return;
    ++failures();
    std::cerr << "    FAILED: " << expr << "  (" << file << ":" << line << ")" << extra << "\n";
}

} // namespace cgrtest

#define CGR_CAT2(a, b) a##b
#define CGR_CAT(a, b) CGR_CAT2(a, b)
#define TEST_CASE(name)                                                                         \
    static void CGR_CAT(test_fn_, __LINE__)();                                                  \
    static cgrtest::Registrar CGR_CAT(test_reg_, __LINE__)(name, &CGR_CAT(test_fn_, __LINE__)); \
    static void CGR_CAT(test_fn_, __LINE__)()

#define CHECK(expr) cgrtest::report(static_cast<bool>(expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b)                                                                            \
    do {                                                                                          \
        auto&& va_ = (a); auto&& vb_ = (b);                                                       \
        std::ostringstream os_; os_ << "  [" << va_ << " vs " << vb_ << "]";                      \
        cgrtest::report(va_ == vb_, #a " == " #b, __FILE__, __LINE__, os_.str());                 \
    } while (0)
#define CHECK_NEAR(a, b, tol)                                                                     \
    do {                                                                                          \
        double va_ = (a), vb_ = (b);                                                              \
        std::ostringstream os_; os_ << "  [" << va_ << " vs " << vb_ << "]";                      \
        cgrtest::report(std::fabs(va_ - vb_) <= (tol), #a " ~= " #b, __FILE__, __LINE__, os_.str()); \
    } while (0)
#define CHECK_THROWS(expr)                                                                        \
    do {                                                                                          \
        bool thrown_ = false;                                                                     \
        try { (void)(expr); } catch (...) { thrown_ = true; }                                     \
        cgrtest::report(thrown_, "throws: " #expr, __FILE__, __LINE__);                           \
    } while (0)
