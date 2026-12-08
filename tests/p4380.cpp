// Tests specific to rmpp::AoS2SoA (P4380 token injection).
#include "p4380_layout.h"

#include <cstdint>
#include <gtest/gtest.h>

TEST(P4380, compute_size) {
  // One array per scalar member (x, y, z, inner.a, inner.b), each rounded up to 64 bytes.
  EXPECT_EQ(P4380SoA<Point>::SoA::compute_size(3), 5 * 64u);
  // float, int, unsigned int: 16 * 4 = 64 bytes; double, unsigned long: 16 * 8 = 128 bytes.
  EXPECT_EQ(P4380SoA<Point>::SoA::compute_size(16), 3 * 64u + 2 * 128u);
}

// Arrays follow the member declaration order (nested members in place), each starting at a
// multiple of the alignment from the start of the buffer.
TEST(P4380, ArraysInDeclarationOrderAndAligned) {
  P4380SoA<Point> l(3);
  const std::byte *buf = l.buf.data.get();
  EXPECT_EQ(addr(l.c.x[0]), buf);
  EXPECT_EQ(addr(l.c.y[0]), buf + 64);
  EXPECT_EQ(addr(l.c.z[0]), buf + 128);
  EXPECT_EQ(addr(l.c.inner.a[0]), buf + 192);
  EXPECT_EQ(addr(l.c.inner.b[0]), buf + 256);
  EXPECT_EQ(reinterpret_cast<std::uintptr_t>(buf) % 64, 0u);
}

TEST(P4380, PushBack) {
  AlignedBuffer<64> buf{P4380SoA<Point>::SoA::compute_size(2)};
  P4380SoA<Point>::SoA c(buf.data.get(), buf.size, 2);
  EXPECT_EQ(c.size(), 0u);

  c.push_back({1.0f, 2, 3.0, {4u, 5ul}});
  EXPECT_EQ(c.size(), 1u);
  EXPECT_EQ(c[0].x, 1.0f);
  EXPECT_EQ(c[0].y, 2);
  EXPECT_EQ(c[0].z, 3.0);
  EXPECT_EQ(c[0].inner.a, 4u);
  EXPECT_EQ(c[0].inner.b, 5ul);

  c.push_back({6.0f, 7, 8.0, {9u, 10ul}});
  EXPECT_EQ(c.size(), 2u);
  EXPECT_EQ(c[1].sum(), 6.0f + 7 + 8.0);
  EXPECT_EQ(c[0].x, 1.0f); // earlier elements are unchanged

  // The buffer is not reallocated: pushing beyond the capacity is ignored.
  c.push_back({0.0f, 0, 0.0, {0u, 0ul}});
  EXPECT_EQ(c.size(), 2u);
}
