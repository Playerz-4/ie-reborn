// Minimal, dependency-free unit test harness for IE Reborn.
//
// The same sources are compiled by the Linux/macOS developer loop and by the
// Windows GitHub Actions runner, so a test that passes locally passes in CI.
//
// Usage:
//   IERebornTests                 run every registered test
//   IERebornTests --list          list registered test names
//   IERebornTests <filter>        run tests whose name contains <filter>

#pragma once

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace ierb::test {

struct TestCase {
    const char* suite;
    const char* name;
    std::function<void()> fn;
};

class Registry {
public:
    static Registry& Instance() {
        static Registry instance;
        return instance;
    }

    void Add(TestCase test) { tests_.push_back(std::move(test)); }
    const std::vector<TestCase>& tests() const { return tests_; }

private:
    std::vector<TestCase> tests_;
};

// Thrown by a failed assertion to abort the current test only.
struct AssertionFailure {
    std::string message;
};

inline void ReportFailure(const char* file, int line, const std::string& message) {
    throw AssertionFailure{std::string(file) + ":" + std::to_string(line) + ": " + message};
}

// Builds a unique path below the system temporary directory.  Used by the
// tests that need to touch the file system.
inline std::wstring TempPath(const wchar_t* prefix) {
    static unsigned long counter = 0;
    const long long stamp = static_cast<long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::wostringstream name;
    name << prefix << L"_" << stamp << L"_" << counter++;

    // The files go into the system temporary directory, so that a test run
    // never leaves anything behind in the working copy.
    std::error_code ec;
    std::filesystem::path directory = std::filesystem::temp_directory_path(ec);
    if (ec) directory = std::filesystem::current_path(ec);
    return (directory / name.str()).wstring();
}

inline int RunAll(int argc, char** argv) {    std::string filter;
    bool list_only = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--list") == 0) {
            list_only = true;
        } else {
            filter = argv[i];
        }
    }

    const auto& tests = Registry::Instance().tests();
    int passed = 0, failed = 0, skipped = 0, selected = 0;

    for (const TestCase& test : tests) {
        std::string full = std::string(test.suite) + "." + test.name;
        if (!filter.empty() && full.find(filter) == std::string::npos) {
            ++skipped;
            continue;
        }
        if (list_only) {
            std::printf("%s\n", full.c_str());
            continue;
        }
        ++selected;
        std::printf("[ RUN      ] %s\n", full.c_str());
        std::fflush(stdout);
        try {
            test.fn();
            ++passed;
            std::printf("[       OK ] %s\n", full.c_str());
        } catch (const AssertionFailure& failure) {
            ++failed;
            std::printf("[  FAILED  ] %s\n             %s\n", full.c_str(),
                        failure.message.c_str());
        } catch (const std::exception& ex) {
            ++failed;
            std::printf("[  FAILED  ] %s\n             unexpected exception: %s\n",
                        full.c_str(), ex.what());
        } catch (...) {
            ++failed;
            std::printf("[  FAILED  ] %s\n             unexpected unknown exception\n",
                        full.c_str());
        }
        std::fflush(stdout);
    }

    if (list_only) {
        std::printf("%d test(s) registered\n", static_cast<int>(tests.size()));
        return 0;
    }

    std::printf("\n========================================\n");
    std::printf("tests selected : %d\n", selected);
    std::printf("passed         : %d\n", passed);
    std::printf("failed         : %d\n", failed);
    std::printf("skipped        : %d\n", skipped);
    std::printf("========================================\n");
    if (failed > 0) {
        std::printf("RESULT: FAILED\n");
        return 1;
    }
    std::printf("RESULT: PASSED\n");
    return 0;
}

} // namespace ierb::test

// ---------------------------------------------------------------------------
// Registration helpers
// ---------------------------------------------------------------------------

#define IERB_TEST_CONCAT_INNER(a, b) a##b
#define IERB_TEST_CONCAT(a, b) IERB_TEST_CONCAT_INNER(a, b)

#define TEST(suite, name)                                                        \
    static void IERB_TEST_CONCAT(IerbTest_, __LINE__)();                          \
    namespace {                                                                   \
    struct IERB_TEST_CONCAT(IerbTestRegistrar_, __LINE__) {                      \
        IERB_TEST_CONCAT(IerbTestRegistrar_, __LINE__)() {                        \
            ::ierb::test::Registry::Instance().Add(                              \
                ::ierb::test::TestCase{#suite, #name,                            \
                                       &IERB_TEST_CONCAT(IerbTest_, __LINE__)});  \
        }                                                                         \
    } IERB_TEST_CONCAT(IerbTestRegistrarInstance_, __LINE__);                    \
    }                                                                             \
    static void IERB_TEST_CONCAT(IerbTest_, __LINE__)()

#define EXPECT_TRUE(expr)                                                        \
    do {                                                                          \
        if (!(expr)) {                                                            \
            ::ierb::test::ReportFailure(__FILE__, __LINE__,                      \
                                        "expected true: " #expr);                 \
        }                                                                         \
    } while (0)

#define EXPECT_FALSE(expr)                                                       \
    do {                                                                          \
        if ((expr)) {                                                             \
            ::ierb::test::ReportFailure(__FILE__, __LINE__,                      \
                                        "expected false: " #expr);                \
        }                                                                         \
    } while (0)

// NOTE: the operands are copied on purpose.  Binding a reference to a
// subobject of a temporary (for example store.List()[0].id) would leave a
// dangling reference once the declaration statement ended.
#define EXPECT_EQ(actual, expected)                                              \
    do {                                                                          \
        auto ierb_actual = (actual);                                             \
        auto ierb_expected = (expected);                                         \
        if (!(ierb_actual == ierb_expected)) {                                   \
            ::ierb::test::ReportFailure(                                         \
                __FILE__, __LINE__,                                              \
                std::string("expected ") + #actual + " == " + #expected);        \
        }                                                                         \
    } while (0)

#define EXPECT_NE(actual, unexpected)                                            \
    do {                                                                          \
        auto ierb_actual = (actual);                                             \
        auto ierb_unexpected = (unexpected);                                     \
        if (ierb_actual == ierb_unexpected) {                                    \
            ::ierb::test::ReportFailure(                                         \
                __FILE__, __LINE__,                                              \
                std::string("expected ") + #actual + " != " + #unexpected);      \
        }                                                                         \
    } while (0)
