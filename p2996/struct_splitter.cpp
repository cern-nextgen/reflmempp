// Store the members of a struct in different groupings and orders, while keeping the same
// AoS-style interface. See ../tests/struct_splitter.cpp for the layout checks.
#include "struct_splitter.h"

#include <print>

using struct_splitter::PartitionedContainer;
using struct_splitter::SplitStruct;
using struct_splitter::SplitOp;

struct Point {
  float &x;
  int &y;
  double &z;
};

template <size_t... Is>
struct SubPoint;

// Each SplitOp lists member indices of Point (x = 0, y = 1, z = 2) and defines a
// specialization SubPoint<Is...> holding only those members, in that order.
consteval { SplitStruct<Point, SubPoint>(SplitOp({1, 2, 0}), SplitOp({0}), SplitOp({1}), SplitOp({2}), SplitOp({2, 1})); }

using PointAoS = PartitionedContainer<Point, SubPoint<1, 2, 0>>;                     // yzx yzx yzx
using PointSoA = PartitionedContainer<Point, SubPoint<0>, SubPoint<1>, SubPoint<2>>; // xxx yyy zzz
using PointSoAoS = PartitionedContainer<Point, SubPoint<0>, SubPoint<2, 1>>;         // xxx zyzyzy

// The kernel only depends on the AoS-style interface, not on the layout.
template <typename C>
void kernel(C &c) {
  for (size_t i = 0; i < c.size(); ++i) {
    c[i].x = static_cast<float>(i);
    c[i].y = static_cast<int>(2 * i);
    c[i].z = c[i].x + c[i].y;
  }
}

template <typename C>
void print(const C &c) {
  std::println("{}:", C::to_string());
  for (size_t i = 0; i < c.size(); ++i) {
    std::println("  [{}] x = {}, y = {}, z = {}", i, c[i].x, c[i].y, c[i].z);
  }
}

int main() {
  constexpr size_t n = 3, alignment = 64;

  // Each partition is stored in its own aligned array.
  PointAoS aos(n, alignment);
  kernel(aos);
  print(aos);

  PointSoA soa(n, alignment);
  kernel(soa);
  print(soa);

  PointSoAoS soaos(n, alignment);
  kernel(soaos);
  print(soaos);
}
