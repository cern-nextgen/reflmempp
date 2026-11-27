#include "fixture.h"

// Tests AoS-style access syntax
TEST_F(Common, AosWriteRead) {
  fill();
  auto &c = l.c;
  for (size_t i = 0; i < n; ++i) {
    EXPECT_EQ(c[i].x, 1.5f * i);
    EXPECT_EQ(c[i].y, static_cast<int>(10 + i));
    EXPECT_EQ(c[i].z, 100.0 + i);
    EXPECT_EQ(c[i].inner.a, 1000 + i);
    EXPECT_EQ(c[i].inner.b, 10000 + i);
  }
}
