#include "fixture.h"

TEST_F(Common, VariableLengthMembers) {
  Abstractor<Track> t({{1, {1.0f, 2.0f}}, {2, {3.0f, 4.0f, 5.0f}}, {3, {}}});
  auto &c = t.c;

  ASSERT_EQ(c[0].hit_idxs.size(), 2u);
  ASSERT_EQ(c[1].hit_idxs.size(), 3u);
  EXPECT_EQ(c[2].hit_idxs.size(), 0u);
  EXPECT_EQ(c[0].hit_idxs[1], 2.0f);
  EXPECT_EQ(c[1].hit_idxs[2], 5.0f);
  EXPECT_EQ(c[1].id, 2);

  // The hit_idxs of all tracks are stored back to back in one flat array.
  EXPECT_EQ(&c[1].hit_idxs[0], &c[0].hit_idxs[1] + 1);

  c[1].hit_idxs[0] = 9.0f;
  EXPECT_EQ(c[1].hit_idxs[0], 9.0f); // AoS-style access
  EXPECT_EQ(c.hit_idxs[2], 9.0f);    // SoA-style access to the flattened array
}
