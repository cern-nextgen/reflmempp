#include "fixture.h"

#include <iterator>
#include <ranges>

TEST_F(Common, Iterators) {
  fill();
  auto &c = l.c;
  size_t i = 0;
  for (auto p : c) {
    EXPECT_EQ(&p.y, &c[i].y);
    ++i;
  }
  EXPECT_EQ(i, n);

  using C = decltype(l.c);
  EXPECT_TRUE(std::ranges::random_access_range<C>);
  EXPECT_TRUE(std::ranges::random_access_range<const C>);
  auto it = c.begin() + 2;
  EXPECT_EQ((*it).y, 12);
  EXPECT_EQ(c.end() - c.begin(), static_cast<std::ptrdiff_t>(n));
}
