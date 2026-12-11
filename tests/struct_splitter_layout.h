// Abstractors for PartitionedContainer, used by the tests in common/ and struct_splitter.cpp.
#ifndef TESTS_STRUCT_SPLITTER_LAYOUT_H
#define TESTS_STRUCT_SPLITTER_LAYOUT_H

#include "common.h"
#include "struct_splitter.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <vector>

using struct_splitter::PartitionedContainerContiguous;
using struct_splitter::make_layout;

// Partitionings of a struct with n leaves (members, or elements of [[= flatten]] arrays, see
// struct_splitter::detail::get_leaves), as lists of leaf indices per partition. A nested struct
// is not split further, so e.g. Point::inner is stored as one Inner per element.

// They are defined in terms of n so that they apply to any struct.
// Reordered AoS, one array of structs with the members rotated by one. Point: y z inner x.
consteval std::vector<std::vector<int>> rotated(int n) {
  std::vector<int> p;
  for (int i = 1; i <= n; ++i)
    p.push_back(i % n);
  return {p};
}

// SoA, one array per member. Point: x | y | z | inner.
consteval std::vector<std::vector<int>> per_member(int n) {
  std::vector<std::vector<int>> ps;
  for (int i = 0; i < n; ++i)
    ps.push_back({i});
  return ps;
}

// SoAoS, the first member in its own array and the others reversed in one array of structs.
// Point: x | inner z y.
consteval std::vector<std::vector<int>> first_apart(int n) {
  std::vector<int> rest;
  for (int i = n - 1; i > 0; --i)
    rest.push_back(i);
  return {{0}, rest};
}

template <typename S>
consteval int leaf_count() {
  return struct_splitter::detail::leaf_count(^^S);
}

// The partitions are constructed one after another in a user-allocated buffer, each aligned to
// `alignment`. buf is declared before c, so that it is destroyed after the elements in it.
template <typename S>
struct SplitAoS {
  static constexpr size_t alignment = 64;
  using C = PartitionedContainerContiguous<S, make_layout(rotated(leaf_count<S>()))>;
  explicit SplitAoS(size_t n) : buf(C::compute_size(n, alignment)), c({buf.data.get(), buf.size}, n, alignment) {}
  std::span<const std::byte> buffer() const { return {buf.data.get(), buf.size}; }
  AlignedBuffer<alignment> buf;
  C c;
};
template <typename S>
struct SplitSoA {
  static constexpr size_t alignment = 64;
  using C = PartitionedContainerContiguous<S, make_layout(per_member(leaf_count<S>()))>;
  explicit SplitSoA(size_t n) : buf(C::compute_size(n, alignment)), c({buf.data.get(), buf.size}, n, alignment) {}
  std::span<const std::byte> buffer() const { return {buf.data.get(), buf.size}; }
  AlignedBuffer<alignment> buf;
  C c;
};
template <typename S>
struct SplitSoAoS {
  static constexpr size_t alignment = 64;
  using C = PartitionedContainerContiguous<S, make_layout(first_apart(leaf_count<S>()))>;
  explicit SplitSoAoS(size_t n) : buf(C::compute_size(n, alignment)), c({buf.data.get(), buf.size}, n, alignment) {}
  std::span<const std::byte> buffer() const { return {buf.data.get(), buf.size}; }
  AlignedBuffer<alignment> buf;
  C c;
};

// Inner and the Subs containing it are not standard-layout (they have reference members), so
// offsetof on them is only conditionally supported. GCC and Clang support it for these types.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

template <>
struct ExpectedLayout<Point, SplitAoS> {
  using P = SplitAoS<Point>::C::Sub<1, 2, 3, 0>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr PointMemberLayouts value = {{{stride, false, 0, offsetof(P, x)},
                                                {stride, true, 0, offsetof(P, y)},
                                                {stride, false, 0, offsetof(P, z)},
                                                {stride, false, 0, offsetof(P, inner) + offsetof(Inner, a)},
                                                {stride, false, 0, offsetof(P, inner) + offsetof(Inner, b)}}};
};

template <>
struct ExpectedLayout<Point, SplitSoA> {
  static constexpr std::ptrdiff_t stride = sizeof(SplitSoA<Point>::C::Sub<3>);
  static constexpr PointMemberLayouts value = {{{sizeof(float), true},
                                                {sizeof(int), true},
                                                {sizeof(double), true},
                                                {stride, true, 0, offsetof(Inner, a)},
                                                {stride, false, 0, offsetof(Inner, b)}}};
};

template <>
struct ExpectedLayout<Point, SplitSoAoS> {
  using P = SplitSoAoS<Point>::C::Sub<3, 2, 1>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr PointMemberLayouts value = {{{sizeof(float), true},
                                                {stride, false, 0, offsetof(P, y)},
                                                {stride, false, 0, offsetof(P, z)},
                                                {stride, true, 0, offsetof(P, inner) + offsetof(Inner, a)},
                                                {stride, false, 0, offsetof(P, inner) + offsetof(Inner, b)}}};
};

// Hit has the leaves pos_0, pos_1, pos_2 and layer, see the partitionings above.
// AoS: pos_1 pos_2 layer pos_0.
template <>
struct ExpectedLayout<Hit, SplitAoS> {
  using P = SplitAoS<Hit>::C::Sub<1, 2, 3, 0>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr HitMemberLayouts value = {{{stride, false, 0, offsetof(P, pos_0)},
                                              {stride, true, 0, offsetof(P, pos_1)},
                                              {stride, false, 0, offsetof(P, pos_2)},
                                              {stride, false, 0, offsetof(P, layer)}}};
};

// SoA: pos_0 | pos_1 | pos_2 | layer.
template <>
struct ExpectedLayout<Hit, SplitSoA> {
  static constexpr HitMemberLayouts value = {
      {{sizeof(float), true}, {sizeof(float), true}, {sizeof(float), true}, {sizeof(int), true}}};
};

// SoAoS: pos_0 | layer pos_2 pos_1.
template <>
struct ExpectedLayout<Hit, SplitSoAoS> {
  using P = SplitSoAoS<Hit>::C::Sub<3, 2, 1>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr HitMemberLayouts value = {{{sizeof(float), true},
                                              {stride, false, 0, offsetof(P, pos_1)},
                                              {stride, false, 0, offsetof(P, pos_2)},
                                              {stride, true, 0, offsetof(P, layer)}}};
};

#pragma GCC diagnostic pop

#endif // TESTS_STRUCT_SPLITTER_LAYOUT_H
