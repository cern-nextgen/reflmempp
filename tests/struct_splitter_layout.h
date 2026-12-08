// Abstractors for PartitionedContainer, used by the tests in common/ and struct_splitter.cpp.
#ifndef TESTS_STRUCT_SPLITTER_LAYOUT_H
#define TESTS_STRUCT_SPLITTER_LAYOUT_H

#include "common.h"
#include "struct_splitter.h"

#include <cstddef>
#include <gtest/gtest.h>
#include <vector>

using struct_splitter::PartitionedContainer;
using struct_splitter::do_split;
using struct_splitter::SplitOp;

// Partitionings of a struct with n leaves (members, or elements of [[= flatten]] arrays, see
// struct_splitter::get_leaves), as lists of leaf indices per partition.
// They are defined in terms of n so that they apply to any struct. A nested struct is not split
// further, so e.g. Point::inner is stored as one Inner per element.

// Reordered AoS, one array of structs with the members rotated by one. Point: y z inner x.
struct Rotated {
  static consteval std::vector<std::vector<int>> of(int n) {
    std::vector<int> p;
    for (int i = 1; i <= n; ++i)
      p.push_back(i % n);
    return {p};
  }
};

// SoA, one array per member. Point: x | y | z | inner.
struct PerMember {
  static consteval std::vector<std::vector<int>> of(int n) {
    std::vector<std::vector<int>> ps;
    for (int i = 0; i < n; ++i)
      ps.push_back({i});
    return ps;
  }
};

// SoAoS, the first member in its own array and the others reversed in one array of structs.
// Point: x | inner z y.
struct FirstApart {
  static consteval std::vector<std::vector<int>> of(int n) {
    std::vector<int> rest;
    for (int i = n - 1; i > 0; --i)
      rest.push_back(i);
    return {{0}, rest};
  }
};

// Each partition is allocated separately, aligned to `alignment`.
template <typename S, typename Partitioning>
struct SplitLayout {
  static constexpr size_t alignment = 64;

  // The partition types, Sub<member indices...>. Declared in this class because a consteval
  // block in a class template can only define types nested in that class.
  template <size_t... Is>
  struct Sub;

private:
  static consteval int leaf_count() {
    return struct_splitter::leaf_count(^^S);
  }

  consteval {
    for (const auto &p : Partitioning::of(leaf_count()))
      do_split<S, Sub>(SplitOp(p));
  }

  // PartitionedContainer<S, Sub<p0...>, Sub<p1...>, ...>
  static consteval std::meta::info container() {
    std::vector<std::meta::info> args{^^S};
    for (const auto &p : Partitioning::of(leaf_count())) {
      std::vector<std::meta::info> indices;
      for (int i : p)
        indices.push_back(std::meta::reflect_constant(static_cast<size_t>(i)));
      args.push_back(substitute(^^Sub, indices));
    }
    // Qualified, as reflecting the using-declaration of PartitionedContainer is ill-formed
    return substitute(^^struct_splitter::PartitionedContainer, args);
  }

public:
  explicit SplitLayout(size_t n) : c(n, alignment) {}
  typename[: container() :] c;
};

template <typename S>
struct SplitAoS : SplitLayout<S, Rotated> {
  using SplitLayout<S, Rotated>::SplitLayout;
};
template <typename S>
struct SplitSoA : SplitLayout<S, PerMember> {
  using SplitLayout<S, PerMember>::SplitLayout;
};
template <typename S>
struct SplitSoAoS : SplitLayout<S, FirstApart> {
  using SplitLayout<S, FirstApart>::SplitLayout;
};

// Inner and the Subs containing it are not standard-layout (they have reference members), so
// offsetof on them is only conditionally supported. GCC and Clang support it for these types.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

template <>
struct ExpectedLayout<Point, SplitAoS> {
  using P = SplitAoS<Point>::Sub<1, 2, 3, 0>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr PointMemberLayouts value = {{{stride, false, 0, offsetof(P, x)},
                                                {stride, true, 0, offsetof(P, y)},
                                                {stride, false, 0, offsetof(P, z)},
                                                {stride, false, 0, offsetof(P, inner) + offsetof(Inner, a)},
                                                {stride, false, 0, offsetof(P, inner) + offsetof(Inner, b)}}};
};

template <>
struct ExpectedLayout<Point, SplitSoA> {
  static constexpr std::ptrdiff_t stride = sizeof(SplitSoA<Point>::Sub<3>);
  static constexpr PointMemberLayouts value = {{{sizeof(float), true},
                                                {sizeof(int), true},
                                                {sizeof(double), true},
                                                {stride, true, 0, offsetof(Inner, a)},
                                                {stride, false, 0, offsetof(Inner, b)}}};
};

template <>
struct ExpectedLayout<Point, SplitSoAoS> {
  using P = SplitSoAoS<Point>::Sub<3, 2, 1>;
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
  using P = SplitAoS<Hit>::Sub<1, 2, 3, 0>;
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
  using P = SplitSoAoS<Hit>::Sub<3, 2, 1>;
  static constexpr std::ptrdiff_t stride = sizeof(P);
  static constexpr HitMemberLayouts value = {{{sizeof(float), true},
                                              {stride, false, 0, offsetof(P, pos_1)},
                                              {stride, false, 0, offsetof(P, pos_2)},
                                              {stride, true, 0, offsetof(P, layer)}}};
};

#pragma GCC diagnostic pop

#endif // TESTS_STRUCT_SPLITTER_LAYOUT_H
