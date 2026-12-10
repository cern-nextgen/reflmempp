// Store the members of a struct in different groupings and orders, while keeping the same
// AoS-style interface. See ../tests/struct_splitter.cpp for the layout checks.
#include "struct_splitter.h"

#include <print>

using struct_splitter::PartitionedContainer;
using struct_splitter::make_layout;
struct Point {
  float &x;
  int &y;
  double &z;
};

using PointAoS = PartitionedContainer<Point, make_layout({{0, 1, 2}})>;     // yzx yzx yzx
using PointSoA = PartitionedContainer<Point, make_layout({{0}, {1}, {2}})>; // xxx yyy zzz
using PointSoAoS = PartitionedContainer<Point, make_layout({{0}, {2, 1}})>; // xxx zyzyzy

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
