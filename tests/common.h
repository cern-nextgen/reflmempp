// Types and helpers shared by the tests of all layout abstractions.
#ifndef TESTS_COMMON_H
#define TESTS_COMMON_H

#include <array>
#include <cstddef>
#include <span>
#include <vector>

// Reference members, so that a Point can be a view of one element of any layout.
struct Inner {
  unsigned int &a;
  unsigned long &b;

  unsigned long total() const { return a + b; }
};

struct Point {
  float &x;
  int &y;
  double &z;
  Inner inner;

  double sum() const { return x + y + z; }
  void scale(int f) {
    x *= f;
    y *= f;
    z *= f;
  }
};

// A std::span member holds a variable number of values per element.
struct Track {
  int &id;
  std::span<float> hit_idxs;
};

struct TrackInit {
  int id;
  std::vector<float> hit_idxs;
};

/* Layout abstractors: each layout header (p4380_layout.h, ...) defines one struct L per layout
 * under test, listed as ABSTRACTORS in the CMakeLists.txt that calls add_common_tests. Every test
 * in common/ is built and run for every abstractor. A test fails to build if the abstractor
 * lacks a member the test uses, so the results show which abstraction supports what.
 *
 * Members used by the tests:
 *   L l(n);                                // creates l.c with n elements
 *   l.c[i]                                 // AoS-style access, returns a Point-like view
 *   l.c.x[i], l.c.inner.a[i]               // SoA-style access
 *   l.c.begin(), l.c.end()                 // iterators
 *   L::expected_layout, L::alignment       // memory layout the abstraction is meant to produce
 *   l.buffer()                             // the single external buffer holding all members
 *   L::Tracks t({TrackInit...});           // container t.c of Tracks (variable-length members)
 */

// Per scalar member, in the order of point_members(): the byte distance between consecutive
// elements, and whether the first element must be aligned to L::alignment. Members stored
// together in one array of structs share an `array` id >= 0, and `offset` is the member's byte
// offset within that struct; -1 means the member has an array of its own.
struct MemberLayout {
  std::ptrdiff_t stride;
  bool aligned;
  int array = -1;
  std::ptrdiff_t offset = 0;
};
using ExpectedLayout = std::array<MemberLayout, 5>;

inline constexpr std::array<const char *, 5> point_member_names = {"x", "y", "z", "inner.a", "inner.b"};

// Byte address of an object, so that distances between members of different types can be compared.
template <typename T>
const std::byte *addr(const T &v) {
  return reinterpret_cast<const std::byte *>(&v);
}

template <typename P>
std::array<const std::byte *, 5> point_members(const P &p) {
  return {addr(p.x), addr(p.y), addr(p.z), addr(p.inner.a), addr(p.inner.b)};
}

#endif // TESTS_COMMON_H
