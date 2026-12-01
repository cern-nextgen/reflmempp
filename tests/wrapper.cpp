// Tests specific to MemLayout::Wrapper (P2996 reflection).
#include "wrapper_layout.h"

#include <gtest/gtest.h>

using PointSoA = MemLayout::Wrapper<Point, std::vector>;
using PointSpan = MemLayout::Wrapper<Point, std::span>;
using PointVal = MemLayout::Wrapper<Point, MemLayout::value>;
using PointRef = MemLayout::Wrapper<Point, MemLayout::reference>;

TEST(Wrapper, Value) {
  PointVal p = {0.5f, 1, 2.0};
  EXPECT_EQ(p.x, 0.5f);
  EXPECT_EQ(p.y, 1);
  EXPECT_EQ(p.z, 2.0);
}

TEST(Wrapper, InitializerLists) {
  PointSoA soa = {{0.0f, 1.0f, 2.0f}, {5, 4, 3}, {12.0, 21.0, 2.0}};
  soa.inner.a = {10, 11, 12};
  soa.inner.b = {20, 21, 22};
  EXPECT_EQ(soa[1].x, 1.0f);
  EXPECT_EQ(soa[2].y, 3);
  EXPECT_EQ(soa[0].z, 12.0);
  EXPECT_EQ(soa[2].inner.b, 22u);
}

TEST(Wrapper, SpanViewSharesStorage) {
  WrapperSoAVector<Point> l(3);
  PointSpan span = l.c;
  span[1].x = 3.0f;
  EXPECT_EQ(l.c[1].x, 3.0f);
  EXPECT_EQ(span.x.data(), l.c.x.data());
  EXPECT_EQ(span.inner.a.data(), l.c.inner.a.data());
}

TEST(Wrapper, ReferenceToElement) {
  WrapperSoAVector<Point> l(3);
  PointRef ref = l.c[2];
  ref.y = 8;
  EXPECT_EQ(l.c[2].y, 8);
  EXPECT_EQ(&ref.y, &l.c.y[2]);
}

