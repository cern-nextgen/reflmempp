#include "fixture.h"

// Templates, because outside a template a requires-expression with an invalid
// expression makes the program ill-formed instead of evaluating to false.
template <typename C>
constexpr bool x_writable = requires(const C &c) { c[0].x = 1.0f; };
template <typename C>
constexpr bool inner_writable = requires(const C &c) { c[0].inner.a = 1u; };
template <typename C>
constexpr bool non_const_callable = requires(const C &c) { c[0].scale(2); };

TEST_F(Common, ConstAccess) {
  fill();
  const auto &cc = l.c;
  EXPECT_EQ(cc[1].y, 11);
  EXPECT_EQ(cc[1].inner.a, 1001u);
  EXPECT_EQ(&cc[1].y, &l.c[1].y);
  EXPECT_EQ(cc[1].sum(), 1.5f + 11 + 101.0);

  // The members of a const container must not be writable through its views. A const view
  // of a struct with reference members is not enough: the referenced data stays mutable.
  using C = decltype(l.c);
  EXPECT_FALSE(x_writable<C>) << "x writable through a const container";
  EXPECT_FALSE(inner_writable<C>) << "inner.a writable through a const container";
  EXPECT_FALSE(non_const_callable<C>) << "non-const member function callable";
}
