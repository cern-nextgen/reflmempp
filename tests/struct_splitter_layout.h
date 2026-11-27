// Abstractors for PartitionedContainer, used by the tests in common/ and struct_splitter.cpp.
#ifndef TESTS_STRUCT_SPLITTER_LAYOUT_H
#define TESTS_STRUCT_SPLITTER_LAYOUT_H

#include "common.h"
#include "struct_splitter.h"

#include <cstddef>
#include <gtest/gtest.h>

// SplitOps index the top-level members of Point: x, y, z, inner. A nested struct is not split
// further, so `inner` is stored as one Inner per element.
template <size_t... Is>
struct SubPoint;

consteval {
  SplitStruct<Point, SubPoint>(SplitOp({1, 2, 0, 3}), SplitOp({0}), SplitOp({1}), SplitOp({2}), SplitOp({3}),
                               SplitOp({2, 1}));
}

// Each partition is allocated separately, aligned to `alignment`.
template <typename... Partitions>
struct SplitLayout {
  static constexpr size_t alignment = 64;
  explicit SplitLayout(size_t n) : c(n, alignment) {}
  PartitionedContainer<Point, Partitions...> c;
};

// Reordered AoS: y z x inner | y z x inner | ...
struct SplitAoS : SplitLayout<SubPoint<1, 2, 0, 3>> {
  using SplitLayout::SplitLayout;
  using P = SubPoint<1, 2, 0, 3>;
  static constexpr std::ptrdiff_t s = sizeof(P);
  static constexpr ExpectedLayout expected_layout = {{{s, false, 0, offsetof(P, x)},
                                                      {s, true, 0, offsetof(P, y)},
                                                      {s, false, 0, offsetof(P, z)},
                                                      {s, false, 0, offsetof(P, inner) + offsetof(Inner, a)},
                                                      {s, false, 0, offsetof(P, inner) + offsetof(Inner, b)}}};
};

// SoA of the top-level members: xxx | yyy | zzz | (a b)(a b)(a b)
struct SplitSoA : SplitLayout<SubPoint<0>, SubPoint<1>, SubPoint<2>, SubPoint<3>> {
  using SplitLayout::SplitLayout;
  static constexpr std::ptrdiff_t s = sizeof(SubPoint<3>);
  static constexpr ExpectedLayout expected_layout = {{{sizeof(float), true},
                                                      {sizeof(int), true},
                                                      {sizeof(double), true},
                                                      {s, true, 0, offsetof(Inner, a)},
                                                      {s, false, 0, offsetof(Inner, b)}}};
};

// SoAoS: xxx | zyzyzy | (a b)(a b)(a b)
struct SplitSoAoS : SplitLayout<SubPoint<0>, SubPoint<2, 1>, SubPoint<3>> {
  using SplitLayout::SplitLayout;
  using ZY = SubPoint<2, 1>;
  static constexpr std::ptrdiff_t zy = sizeof(ZY), s = sizeof(SubPoint<3>);
  static constexpr ExpectedLayout expected_layout = {{{sizeof(float), true},
                                                      {zy, false, 0, offsetof(ZY, y)},
                                                      {zy, true, 0, offsetof(ZY, z)},
                                                      {s, true, 1, offsetof(Inner, a)},
                                                      {s, false, 1, offsetof(Inner, b)}}};
};

#endif // TESTS_STRUCT_SPLITTER_LAYOUT_H
