// Tests specific to PartitionedContainer (P2996 struct splitting).
#include "struct_splitter_layout.h"

#include <gtest/gtest.h>

TEST(StructSplitter, to_string) {
  EXPECT_EQ(SplitAoS<Point>::C::to_string(), "PartitionedContainerContiguous1230");
  EXPECT_EQ(SplitSoA<Point>::C::to_string(), "PartitionedContainerContiguous0_1_2_3");
  EXPECT_EQ(SplitSoAoS<Point>::C::to_string(), "PartitionedContainerContiguous0_321");
}

// Each element of a [[= flatten]] std::array is a separate leaf, e.g. c is split into leaves 0, 1
// and 2. A std::array without the annotation is a single leaf.
namespace flatten_test {
  struct S {
    [[= rmpp::flatten]] std::array<const float, 3> c;
    std::array<int, 2> a;
    int w;
  };

  template <size_t... Is>
  struct Sub;
  consteval {
    for (std::vector<int> g : std::vector<std::vector<int>>{{1}, {3}, {4}, {0, 1, 2}, {4, 2}})
      struct_splitter::detail::do_split(^^S, ^^Sub, g);
  }

  consteval std::string_view name(std::meta::info type, size_t i) {
    return identifier_of(struct_splitter::nsdms(type)[i]);
  }
  consteval std::meta::info type(std::meta::info type, size_t i) {
    return type_of(struct_splitter::nsdms(type)[i]);
  }
} // namespace flatten_test

TEST(StructSplitter, flatten_arrays) {
  using namespace flatten_test;
  static_assert(struct_splitter::detail::leaf_count(^^S) == 5);

  // An element leaf is named <member>_<index> and has the element type without const
  static_assert(name(^^Sub<1>, 0) == "c_1");
  static_assert(type(^^Sub<1>, 0) == ^^float);
  static_assert(name(^^Sub<3>, 0) == "a");
  static_assert(type(^^Sub<3>, 0) == ^^std::array<int, 2>);
  static_assert(name(^^Sub<4>, 0) == "w");

  // The elements of a flattened array can be regrouped, or mixed with other members
  static_assert(struct_splitter::nsdms(^^Sub<0, 1, 2>).size() == 3);
  static_assert(sizeof(Sub<0, 1, 2>) == 3 * sizeof(float));
  static_assert(name(^^Sub<4, 2>, 0) == "w" && name(^^Sub<4, 2>, 1) == "c_2");

  Sub<4, 2> sub{.w = 1, .c_2 = 2.0f};
  EXPECT_EQ(sub.w, 1);
  EXPECT_EQ(sub.c_2, 2.0f);
}
