# P2996: data layouts with reflection

Two approaches to change the memory layout of a struct while keeping its AoS-style interface, using *only* C++26 reflection.

Define the struct with reference members. Nested structs and member functions are supported:
```cpp
struct Inner {
  unsigned int &a;
  unsigned long &b;
};

struct Point {
  float &x;
  int &y;
  double &z;
  Inner inner;

  double sum() const { return x + y + z; }
};
```

## Wrapper (`wrapper.h`)
`MemLayout::Wrapper<S, F>` applies a template `F` to every member of `S`. With a container such as `std::vector` this gives an SoA, which can be indexed like an AoS:
```cpp
using PointSoA  = MemLayout::Wrapper<Point, std::vector>;
using PointSpan = MemLayout::Wrapper<Point, std::span>;

PointSoA soa = {{0.0f, 1.0f, 2.0f}, {5, 4, 3}, {12.0, 21.0, 2.0}};
soa.inner.a = {10, 11, 12};
soa.inner.b = {20, 21, 22};

soa[0].x = 3.0f;          // AoS-style access
double s = soa[2].sum();  // member functions work on SoA elements
int y = soa.y[1];         // SoA-style access

PointSpan span = soa;     // non-owning view of the same data
```
Other choices for `F` are `MemLayout::value` (a single struct), `MemLayout::reference` (a reference to one element) and `MemLayout::pointer` (a pointer per member). See `wrapper.cpp`.

## Struct splitter (`struct_splitter.h`)
Splits a struct into substructs with a chosen subset and order of members, and stores each substruct in its own array. This allows AoS, SoA and mixed layouts behind the same interface:
```cpp
template <size_t... Is>
struct SubPoint;

consteval {
  // Each SplitOp lists member indices of Point: x = 0, y = 1, z = 2
  SplitStruct<Point, SubPoint>(SplitOp({1, 2, 0}), SplitOp({0}), SplitOp({1}), SplitOp({2}), SplitOp({2, 1}));
}

using PointAoS   = PartitionedContainer<Point, SubPoint<1, 2, 0>>;                 // yzx yzx yzx
using PointSoA   = PartitionedContainer<Point, SubPoint<0>, SubPoint<1>, SubPoint<2>>; // xxx yyy zzz
using PointSoAoS = PartitionedContainer<Point, SubPoint<0>, SubPoint<2, 1>>;           // xxx zyzyzy

PointSoA q(n, 64);  // n elements, arrays aligned to 64 bytes
q[0].z = 42;
```
`PartitionedContainer` allocates each array separately. `PartitionedContainerContiguous` stores all arrays in one user-provided buffer of size `ComputeSize(n, alignment)`. See `struct_splitter.cpp` for an example and `../tests/struct_splitter_layout.h` for the layouts under test.

## Build
Requires a compiler supporting P2996 reflection. See the top-level [README](../README.md). The tests are in `../tests` (`wrapper_tests`, `struct_splitter_tests`).