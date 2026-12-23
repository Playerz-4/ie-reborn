#include <iostream>
#include <string>

#include "cef/CefLifecycleManager.h"

namespace {

int g_failures = 0;

#define EXPECT_TRUE(cond) do { \
  if (!(cond)) { \
    std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n"; \
    ++g_failures; \
  } \
} while (0)

#define EXPECT_EQ_STR(a, b) do { \
  std::string _a = (a); std::string _b = (b); \
  if (_a != _b) { \
    std::cerr << "FAIL: " << __FILE__ << ":" << __LINE__ << " expected '" << _b << "' got '" << _a << "'\n"; \
    ++g_failures; \
  } \
} while (0)

void TestInitialState() {
  phase73e::LifecycleStateMachine sm;
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kUninitialized);
  EXPECT_EQ_STR(phase73e::LifecycleStateName(sm.state()), "UNINITIALIZED");
}

void TestValidHappyPath() {
  phase73e::LifecycleStateMachine sm;
  std::string err;
  EXPECT_TRUE(sm.BeginConfigure(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kConfiguring);
  EXPECT_TRUE(sm.BeginInitialize(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kInitializing);
  EXPECT_TRUE(sm.MarkInitialized(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kInitialized);
  EXPECT_TRUE(sm.BeginShutdown(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kShuttingDown);
  EXPECT_TRUE(sm.MarkShutdown(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kShutdown);
}

void TestDuplicateInitializationRejected() {
  phase73e::LifecycleStateMachine sm;
  std::string err;
  EXPECT_TRUE(sm.BeginConfigure(&err));
  EXPECT_TRUE(sm.BeginInitialize(&err));
  EXPECT_TRUE(sm.MarkInitialized(&err));
  // duplicate configure/init from initialized
  std::string err2;
  EXPECT_TRUE(!sm.BeginConfigure(&err2));
  EXPECT_TRUE(err2.find("duplicate") != std::string::npos || err2.find("invalid transition") != std::string::npos);
  std::string err3;
  EXPECT_TRUE(!sm.BeginInitialize(&err3));
  EXPECT_TRUE(err3.find("duplicate") != std::string::npos || err3.find("invalid transition") != std::string::npos);
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kInitialized);
}

void TestShutdownBeforeInitRejected() {
  phase73e::LifecycleStateMachine sm;
  std::string err;
  EXPECT_TRUE(!sm.BeginShutdown(&err));
  EXPECT_TRUE(err.find("shutdown before initialization") != std::string::npos);
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kUninitialized);
}

void TestInvalidTransitions() {
  {
    phase73e::LifecycleStateMachine sm;
    std::string err;
    EXPECT_TRUE(!sm.BeginInitialize(&err)); // must configure first
    EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kUninitialized);
  }
  {
    phase73e::LifecycleStateMachine sm;
    std::string err;
    EXPECT_TRUE(sm.BeginConfigure(&err));
    EXPECT_TRUE(!sm.MarkInitialized(&err)); // skipped INITIALIZING
    EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kConfiguring);
  }
  {
    phase73e::LifecycleStateMachine sm;
    std::string err;
    EXPECT_TRUE(sm.BeginConfigure(&err));
    EXPECT_TRUE(sm.BeginInitialize(&err));
    EXPECT_TRUE(!sm.BeginShutdown(&err)); // not initialized yet
    EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kInitializing);
  }
}

void TestReinitAfterShutdownRejected() {
  phase73e::LifecycleStateMachine sm;
  std::string err;
  EXPECT_TRUE(sm.BeginConfigure(&err));
  EXPECT_TRUE(sm.BeginInitialize(&err));
  EXPECT_TRUE(sm.MarkInitialized(&err));
  EXPECT_TRUE(sm.BeginShutdown(&err));
  EXPECT_TRUE(sm.MarkShutdown(&err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kShutdown);
  std::string err2;
  EXPECT_TRUE(!sm.BeginConfigure(&err2));
  EXPECT_TRUE(err2.find("reinitialization") != std::string::npos || err2.find("invalid transition") != std::string::npos);
}

void TestErrorState() {
  phase73e::LifecycleStateMachine sm;
  std::string err;
  EXPECT_TRUE(sm.BeginConfigure(&err));
  EXPECT_TRUE(sm.Fail("boom", &err));
  EXPECT_TRUE(sm.state() == phase73e::LifecycleState::kError);
  EXPECT_EQ_STR(sm.last_error(), "boom");
  std::string err2;
  EXPECT_TRUE(!sm.BeginInitialize(&err2));
}

void TestConfigValidation() {
  phase73e::LifecycleConfig cfg = phase73e::MakeDefaultLifecycleConfig(L"C:\\test");
  EXPECT_TRUE(phase73e::ValidateLifecycleConfig(cfg).empty());

  phase73e::LifecycleConfig bad = cfg;
  bad.sandbox_enabled = false;
  EXPECT_TRUE(phase73e::ValidateLifecycleConfig(bad).find("sandbox") != std::string::npos);

  phase73e::LifecycleConfig bad2 = cfg;
  bad2.root_cache_path.clear();
  EXPECT_TRUE(!phase73e::ValidateLifecycleConfig(bad2).empty());

  phase73e::LifecycleConfig bad3 = cfg;
  bad3.cache_path.clear();
  EXPECT_TRUE(!phase73e::ValidateLifecycleConfig(bad3).empty());

  phase73e::LifecycleConfig bad4 = cfg;
  bad4.root_cache_path = L"C:\\a";
  bad4.cache_path = L"C:\\b";
  EXPECT_TRUE(phase73e::ValidateLifecycleConfig(bad4).find("child") != std::string::npos);

  // cache_path == root_cache_path is allowed
  phase73e::LifecycleConfig ok2 = cfg;
  ok2.cache_path = ok2.root_cache_path;
  EXPECT_TRUE(phase73e::ValidateLifecycleConfig(ok2).empty());
}

void TestDefaultConfigSandboxOn() {
  phase73e::LifecycleConfig cfg = phase73e::MakeDefaultLifecycleConfig(L"C:\\mod");
  EXPECT_TRUE(cfg.sandbox_enabled);
  EXPECT_TRUE(cfg.cache_path.find(L"IE-Reborn\\Phase73E") != std::wstring::npos);
}

}  // namespace

int main() {
  TestInitialState();
  TestValidHappyPath();
  TestDuplicateInitializationRejected();
  TestShutdownBeforeInitRejected();
  TestInvalidTransitions();
  TestReinitAfterShutdownRejected();
  TestErrorState();
  TestConfigValidation();
  TestDefaultConfigSandboxOn();

  if (g_failures != 0) {
    std::cerr << "lifecycle_state_tests: " << g_failures << " failure(s)\n";
    return 1;
  }
  std::cout << "lifecycle_state_tests: PASS\n";
  return 0;
}
