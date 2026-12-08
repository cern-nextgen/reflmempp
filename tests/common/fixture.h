// Fixture for the tests in this directory. Each test file is compiled into its own executable
// for each abstractor (see add_common_tests in the top-level CMakeLists.txt), so a test that
// does not compile for an abstractor shows up as a failed build of only that test.
#ifndef TESTS_COMMON_FIXTURE_H
#define TESTS_COMMON_FIXTURE_H

#include "common.h"
#include TEST_LAYOUT

#include <gtest/gtest.h>

#include <cstdint>

template <typename S>
using Abstractor = TEST_ABSTRACTOR<S>;

class Common : public ::testing::Test {
protected:
  using L = Abstractor<Point>;
  static constexpr size_t n = 4;
  // Parentheses, so that L(n) does not pick a constructor from a list of values.
  L l = L(n);

  void fill_scalar() {
    for (size_t i = 0; i < n; ++i) {
      auto p = l.c[i];
      p.x = 1.5f * i;
      p.y = static_cast<int>(10 + i);
      p.z = 100.0 + i;
    }

  }

  void fill_nested() {
    for (size_t i = 0; i < n; ++i) {
      auto p = l.c[i];
      p.inner.a = static_cast<unsigned int>(1000 + i);
      p.inner.b = 10000 + i;
    }
  }

  // Distinct values per element and member, so a mix-up between elements or members fails.
  void fill() {
    fill_scalar();
    fill_nested();
  }
};

// The byte distance between consecutive elements of each member, the order of the members
// stored in the same array, and the alignment of the first element of each array match the
// layout the abstractor declares in ExpectedLayout<S, TEST_ABSTRACTOR>.
template <typename S, typename C>
void expect_layout(C &c, size_t n) {  // non-const, as some abstractors lack const operator[]
  constexpr const auto &e = ExpectedLayout<S, TEST_ABSTRACTOR>::value;
  auto names = member_names<S>();

  for (size_t i = 0; i + 1 < n; ++i) {
    auto cur = member_addrs(c[i]), next = member_addrs(c[i + 1]);
    for (size_t m = 0; m < cur.size(); ++m) {
      EXPECT_EQ(next[m] - cur[m], e[m].stride) << names[m] << " stride wrong at index " << i;
    }
  }
  // Members of the same array are at their declared offsets from a common element start,
  // which fixes their order within the struct.
  for (size_t i = 0; i < n; ++i) {
    auto p = member_addrs(c[i]);
    for (size_t m = 0; m < p.size(); ++m) {
      for (size_t k = 0; k < m; ++k) {
        if (e[m].array >= 0 && e[m].array == e[k].array) {
          EXPECT_EQ(p[m] - p[k], e[m].offset - e[k].offset)
              << names[m] << " misplaced relative to " << names[k] << " at index " << i;
        }
      }
    }
  }
  auto first = member_addrs(c[0]);
  for (size_t m = 0; m < first.size(); ++m) {
    if (e[m].aligned) {
      EXPECT_EQ(reinterpret_cast<std::uintptr_t>(first[m]) % Abstractor<S>::alignment, 0u)
          << names[m] << " not aligned";
    }
  }
}

#endif // TESTS_COMMON_FIXTURE_H
