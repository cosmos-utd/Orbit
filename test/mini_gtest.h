// Copyright 2026 The Orbit Authors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef ORBIT_TEST_MINI_GTEST_H_
#define ORBIT_TEST_MINI_GTEST_H_

// A tiny subset of the googletest API, so Chromium-independent Orbit code can
// be tested without a Chromium checkout (tools/test_model.sh). Inside a
// Chromium build the same test files use the real googletest.

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace mini_gtest {

struct Registry {
  struct Test {
    const char* name;
    std::function<void()> fn;
  };
  static std::vector<Test>& tests() {
    static std::vector<Test> t;
    return t;
  }
  static bool& failed() {
    static bool f = false;
    return f;
  }
};

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) {
    Registry::tests().push_back({name, std::move(fn)});
  }
};

struct AssertionAbort {};

inline void Fail(const char* file, int line, const std::string& what) {
  std::fprintf(stderr, "  %s:%d: %s\n", file, line, what.c_str());
  Registry::failed() = true;
}

}  // namespace mini_gtest

#define TEST(suite, name)                                               \
  static void suite##_##name##_Test();                                  \
  static ::mini_gtest::Registrar suite##_##name##_registrar(            \
      #suite "." #name, suite##_##name##_Test);                         \
  static void suite##_##name##_Test()

#define MINI_CHECK(cond, text, fatal)                                   \
  do {                                                                  \
    if (!(cond)) {                                                      \
      ::mini_gtest::Fail(__FILE__, __LINE__, text);                     \
      if (fatal)                                                        \
        throw ::mini_gtest::AssertionAbort();                           \
    }                                                                   \
  } while (0)

#define EXPECT_TRUE(c) MINI_CHECK((c), "EXPECT_TRUE(" #c ")", false)
#define EXPECT_FALSE(c) MINI_CHECK(!(c), "EXPECT_FALSE(" #c ")", false)
#define EXPECT_EQ(a, b) MINI_CHECK((a) == (b), "EXPECT_EQ(" #a ", " #b ")", false)
#define EXPECT_NE(a, b) MINI_CHECK((a) != (b), "EXPECT_NE(" #a ", " #b ")", false)
#define ASSERT_TRUE(c) MINI_CHECK((c), "ASSERT_TRUE(" #c ")", true)
#define ASSERT_FALSE(c) MINI_CHECK(!(c), "ASSERT_FALSE(" #c ")", true)
#define ASSERT_EQ(a, b) MINI_CHECK((a) == (b), "ASSERT_EQ(" #a ", " #b ")", true)

int main() {
  int failures = 0;
  for (auto& t : ::mini_gtest::Registry::tests()) {
    ::mini_gtest::Registry::failed() = false;
    try {
      t.fn();
    } catch (const ::mini_gtest::AssertionAbort&) {
    }
    bool ok = !::mini_gtest::Registry::failed();
    std::printf("[%s] %s\n", ok ? "  OK  " : " FAIL ", t.name);
    failures += ok ? 0 : 1;
  }
  std::printf("%zu tests, %d failed\n", ::mini_gtest::Registry::tests().size(),
              failures);
  return failures ? 1 : 0;
}

#endif  // ORBIT_TEST_MINI_GTEST_H_
