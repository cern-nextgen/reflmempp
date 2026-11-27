#include "fixture.h"

TEST_F(Common, SoaAccess) {
  fill();
  auto &c = l.c;
  for (size_t i = 0; i < n; ++i) {
    EXPECT_EQ(&c.x[i], &c[i].x);
    EXPECT_EQ(&c.y[i], &c[i].y);
    EXPECT_EQ(&c.z[i], &c[i].z);
    EXPECT_EQ(&c.inner.a[i], &c[i].inner.a);
    EXPECT_EQ(&c.inner.b[i], &c[i].inner.b);
  }
  c.y[2] = -7;
  EXPECT_EQ(c[2].y, -7);
}
