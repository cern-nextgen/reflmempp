#include "fixture.h"

// All members of all elements live in one buffer allocated by the user.
TEST_F(Common, SingleExternalBuffer) {
  auto point_member_names = member_names<Point>();
  std::span<const std::byte> buf = l.buffer();
  auto &c = l.c;

  for (size_t i = 0; i < n; ++i) {
    auto members = member_addrs(c[i]);
    for (size_t m = 0; m < members.size(); ++m) {
      EXPECT_TRUE(members[m] >= buf.data() && members[m] < buf.data() + buf.size())
          << point_member_names[m] << " at index " << i << " outside the buffer";
    }
  }
}
