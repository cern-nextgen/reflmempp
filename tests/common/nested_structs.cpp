#include "fixture.h"

// Tests AoS-style access syntax
TEST_F(Common, NestedStructs) {
  fill_nested();
  auto &c = l.c;
  for (size_t i = 0; i < n; ++i) {
    EXPECT_EQ(c[i].inner.a, 1000 + i);
    EXPECT_EQ(c[i].inner.b, 10000 + i);
  }
}
