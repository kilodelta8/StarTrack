/**
 * @file test_framework.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Lightweight zero-dependency C++20 unit testing harness for offline OrdnanceOS builds.
 * @details Provides assertion macros (STARTRACK_EXPECT_TRUE, STARTRACK_EXPECT_EQ,
 *          STARTRACK_EXPECT_NEAR, STARTRACK_EXPECT_THROW) and clean CTest exit-code reporting.
 */

#pragma once

#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace startrack::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

class TestRunner {
public:
    void add(std::string name, std::function<void()> fn) {
        tests_.push_back({std::move(name), std::move(fn)});
    }

    [[nodiscard]] int run() const {
        int passed = 0;
        int failed = 0;
        for (const auto& tc : tests_) {
            try {
                tc.fn();
                std::cout << "[  PASS  ] " << tc.name << "\n";
                ++passed;
            } catch (const std::exception& ex) {
                std::cerr << "[  FAIL  ] " << tc.name << " -> " << ex.what() << "\n";
                ++failed;
            } catch (...) {
                std::cerr << "[  FAIL  ] " << tc.name << " -> Unknown exception\n";
                ++failed;
            }
        }
        std::cout << "Summary: " << passed << " passed, " << failed << " failed.\n";
        return (failed == 0) ? 0 : 1;
    }

private:
    std::vector<TestCase> tests_{};
};

inline void fail_at(const char* file, int line, const std::string& message) {
    std::ostringstream oss;
    oss << file << ":" << line << ": " << message;
    throw std::runtime_error(oss.str());
}

}  // namespace startrack::test

#define STARTRACK_EXPECT_TRUE(cond)                                                     \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            startrack::test::fail_at(__FILE__, __LINE__,                                \
                                     "Expected true: " #cond);                          \
        }                                                                               \
    } while (false)

#define STARTRACK_EXPECT_FALSE(cond)                                                    \
    do {                                                                                \
        if ((cond)) {                                                                   \
            startrack::test::fail_at(__FILE__, __LINE__,                                \
                                     "Expected false: " #cond);                         \
        }                                                                               \
    } while (false)

#define STARTRACK_EXPECT_EQ(lhs, rhs)                                                   \
    do {                                                                                \
        const auto& _lhs = (lhs);                                                       \
        const auto& _rhs = (rhs);                                                       \
        if (!(_lhs == _rhs)) {                                                          \
            std::ostringstream _oss;                                                    \
            _oss << "Expected equality (" #lhs " == " #rhs "), got [" << _lhs           \
                 << "] vs [" << _rhs << "]";                                            \
            startrack::test::fail_at(__FILE__, __LINE__, _oss.str());                   \
        }                                                                               \
    } while (false)

#define STARTRACK_EXPECT_NEAR(lhs, rhs, tol)                                            \
    do {                                                                                \
        const double _lhs = static_cast<double>(lhs);                                   \
        const double _rhs = static_cast<double>(rhs);                                   \
        const double _tol = static_cast<double>(tol);                                   \
        if (std::abs(_lhs - _rhs) > _tol || !std::isfinite(_lhs) || !std::isfinite(_rhs)) { \
            std::ostringstream _oss;                                                    \
            _oss << "Expected |" #lhs " - " #rhs "| <= " << _tol << ", got |"           \
                 << _lhs << " - " << _rhs << "| = " << std::abs(_lhs - _rhs);           \
            startrack::test::fail_at(__FILE__, __LINE__, _oss.str());                   \
        }                                                                               \
    } while (false)

#define STARTRACK_EXPECT_THROW(expr, exc_type)                                          \
    do {                                                                                \
        bool _caught = false;                                                           \
        try {                                                                           \
            (void)(expr);                                                               \
        } catch (const exc_type&) {                                                     \
            _caught = true;                                                             \
        }                                                                               \
        if (!_caught) {                                                                 \
            startrack::test::fail_at(__FILE__, __LINE__,                                \
                                     "Expected exception " #exc_type " from: " #expr);  \
        }                                                                               \
    } while (false)
