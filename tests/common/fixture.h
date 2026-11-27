// Fixture for the tests in this directory. Each test file is compiled into its own executable
// for each abstractor (see add_common_tests in the top-level CMakeLists.txt), so a test that
// does not compile for an abstractor shows up as a failed build of only that test.
#ifndef TESTS_COMMON_FIXTURE_H
#define TESTS_COMMON_FIXTURE_H

#include "common.h"
#include TEST_LAYOUT

#include <gtest/gtest.h>

class Common : public ::testing::Test {
protected:
  using L = TEST_ABSTRACTOR;
  static constexpr size_t n = 4;
  L l{n};

  // Distinct values per element and member, so a mix-up between elements or members fails.
  void fill() {
    for (size_t i = 0; i < n; ++i) {
      auto p = l.c[i];
      p.x = 1.5f * i;
      p.y = static_cast<int>(10 + i);
      p.z = 100.0 + i;
      p.inner.a = static_cast<unsigned int>(1000 + i);
      p.inner.b = 10000 + i;
    }
  }
};

#endif // TESTS_COMMON_FIXTURE_H
