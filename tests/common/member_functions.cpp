#include "fixture.h"

TEST_F(Common, MemberFunctions) {
  fill();
  auto &c = l.c;
  EXPECT_EQ(c[3].sum(), 1.5f * 3 + 13 + 103.0);
  EXPECT_EQ(c[3].inner.total(), 1003u + 10003u);

  c[2].scale(2);
  EXPECT_EQ(c[2].x, 2 * 1.5f * 2);
  EXPECT_EQ(c[2].y, 2 * 12);
  EXPECT_EQ(c[2].z, 2 * 102.0);
  EXPECT_EQ(c[1].y, 11); // other elements are unchanged
}
