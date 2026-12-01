#include "fixture.h"

#include <cstdint>

// The byte distance between consecutive elements of each member, the order of the members
// stored in the same array, and the alignment of the first element of each array match the
// layout the abstractor declares.
TEST_F(Common, MemoryLayout) {
  constexpr const auto &e = ExpectedLayout<Point, TEST_ABSTRACTOR>::value;
  auto point_member_names = member_names<Point>();

  auto &c = l.c;
  for (size_t i = 0; i + 1 < n; ++i) {
    auto cur = member_addrs(c[i]), next = member_addrs(c[i + 1]);
    for (size_t m = 0; m < cur.size(); ++m) {
      EXPECT_EQ(next[m] - cur[m], e[m].stride)
          << point_member_names[m] << " stride wrong at index " << i;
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
              << point_member_names[m] << " misplaced relative to " << point_member_names[k] << " at index " << i;
        }
      }
    }
  }
  auto first = member_addrs(c[0]);
  for (size_t m = 0; m < first.size(); ++m) {
    if (e[m].aligned) {
      EXPECT_EQ(reinterpret_cast<std::uintptr_t>(first[m]) % L::alignment, 0u)
          << point_member_names[m] << " not aligned";
    }
  }
}
