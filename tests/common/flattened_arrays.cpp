#include "fixture.h"

// Tests AoS-style access to the elements of a [[= flatten]] array member
TEST_F(Common, FlattenedArrays) {
  Abstractor<Hit> h(n);
  auto &c = h.c;
  for (size_t i = 0; i < n; ++i) {
    auto hit = c[i];
    for (size_t d = 0; d < hit.pos.size(); ++d)
      hit.pos[d] = 10.0f * i + d;
    hit.layer = static_cast<int>(i);
  }

  for (size_t i = 0; i < n; ++i) {
    for (size_t d = 0; d < 3; ++d)
      EXPECT_EQ(c[i].pos[d], 10.0f * i + d);
    EXPECT_EQ(c[i].layer, static_cast<int>(i));
  }
}

// Each element of a [[= flatten]] array is laid out as a member of its own
TEST_F(Common, FlattenedMemoryLayout) {
  Abstractor<Hit> h(n);
  expect_layout<Hit>(h.c, n);
}
