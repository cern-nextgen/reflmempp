#include "fixture.h"

// The views returned by operator[] are temporaries, so writes must go to the underlying storage.
TEST_F(Common, WritesThroughViewPersist) {
  fill();
  auto &c = l.c;
  auto p = c[1];
  p.z = -1.0;
  p.inner.b = 42;
  EXPECT_EQ(c[1].z, -1.0);
  EXPECT_EQ(c[1].inner.b, 42u);
  EXPECT_EQ(c[0].z, 100.0);
  EXPECT_EQ(c[2].z, 102.0);
}
