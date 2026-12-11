// Types and helpers shared by the tests of all layout abstractions.
#ifndef TESTS_COMMON_H
#define TESTS_COMMON_H

#include <array>
#include <cstddef>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <vector>
#include "utils.h"

// The utilities used by the tests and the test structs
using rmpp::flatten;
using rmpp::nsdms;
using rmpp::ref_array;
using rmpp::is_struct;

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

// A flattened array member: its elements may be stored apart, e.g. each in its own array, so the
// view holds a ref_array of references to them rather than a reference to a std::array.
struct Hit {
  [[= flatten]] ref_array<float, 3> pos;
  int &layer;
};

/* Layout abstractors: each layout header (p4380_layout.h, ...) defines one class template L<S>
 * per layout under test, holding a container of S in that layout, and lists them as ABSTRACTORS in
 * the CMakeLists.txt that calls add_common_tests. Every test in common/ is built and run for every
 * abstractor. A test fails to build if the abstractor lacks a member the test uses, so the results
 * show which abstraction supports what.
 *
 * Members used by the tests:
 *   L<S> l(n);                             // creates l.c with n uninitialized elements
 *   L<S> l({v...});                        // creates l.c from values, e.g. for S = Track
 *   l.c[i]                                 // AoS-style access, returns an S-like view
 *   l.c.x[i], l.c.inner.a[i]               // SoA-style access
 *   l.c.begin(), l.c.end()                 // iterators
 *   L<S>::alignment, ExpectedLayout<S, L>  // memory layout the abstraction is meant to produce
 *   l.buffer()                             // the single external buffer holding all members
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
using PointMemberLayouts = std::array<MemberLayout, 5>;
using HitMemberLayouts = std::array<MemberLayout, 4>;  // pos[0], pos[1], pos[2], layer

// Expected layout of the members of L<S>, as `static constexpr value`, an array of MemberLayout
// (PointMemberLayouts for S = Point, HitMemberLayouts for S = Hit). Specialized by the layout
// headers.
template <typename S, template <typename> class L>
struct ExpectedLayout;

// A user-allocated buffer, for abstractors that construct their arrays in external storage.
// They align each array relative to the start of the buffer, so the buffer itself must be
// aligned for the arrays to be aligned. std::vector<std::byte> does not guarantee that.
template <size_t Alignment>
struct AlignedBuffer {
  struct Deleter {
    void operator()(std::byte *p) const { ::operator delete(p, std::align_val_t{Alignment}); }
  };

  explicit AlignedBuffer(size_t size)
      : size(size), data(static_cast<std::byte *>(::operator new(size, std::align_val_t{Alignment}))) {}

  size_t size;
  std::unique_ptr<std::byte, Deleter> data;
};

// Byte address of an object, so that distances between members of different types can be compared.
template <typename T>
const std::byte *addr(const T &v) {
  return reinterpret_cast<const std::byte *>(&v);
}

// The elements of a flattened array are separate leaves, so it is checked before is_struct,
// which a ref_array also satisfies.
consteval bool is_ref_array(std::meta::info type) {
  type = remove_cvref(type);
  return has_template_arguments(type) && template_of(type) == ^^rmpp::ref_array;
}

// Addresses of the leaf members of s, in the order of member_names<S>().
template <typename S>
std::vector<const std::byte *> member_addrs(const S &s) {
  std::vector<const std::byte *> r;
  template for (constexpr auto m : std::define_static_array(nsdms(^^S))) {
    if constexpr (is_ref_array(type_of(m))) {
      for (size_t d = 0; d < s.[:m:].size(); ++d)
        r.push_back(addr(s.[:m:][d]));
    } else if constexpr (is_struct(type_of(m))) {
      auto nested = member_addrs(s.[:m:]);
      r.insert(r.end(), nested.begin(), nested.end());
    } else {
      r.push_back(addr(s.[:m:]));
    }
  }
  return r;
}

// Names of the leaf members of S in declaration order, nested ones as "outer.inner" and the
// elements of a flattened array as "array[d]".
template <typename S>
std::vector<std::string> member_names(const std::string &prefix = "") {
  std::vector<std::string> r;
  template for (constexpr auto m : std::define_static_array(nsdms(^^S))) {
    std::string name = prefix + std::string(identifier_of(m));
    if constexpr (is_ref_array(type_of(m))) {
      for (size_t d = 0; d < [:type_of(m):]::size(); ++d)
        r.push_back(name + "[" + std::to_string(d) + "]");
    } else if constexpr (is_struct(type_of(m))) {
      auto nested = member_names<typename[: type_of(m) :]>(name + ".");
      r.insert(r.end(), nested.begin(), nested.end());
    } else {
      r.push_back(name);
    }
  }
  return r;
}

#endif // TESTS_COMMON_H
