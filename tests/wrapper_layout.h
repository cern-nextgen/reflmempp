// Abstractors for MemLayout::Wrapper, used by the tests in common/ and wrapper.cpp.
#ifndef TESTS_WRAPPER_LAYOUT_H
#define TESTS_WRAPPER_LAYOUT_H

#include "common.h"
#include "wrapper.h"

#include <gtest/gtest.h>
#include <span>
#include <vector>

// Resizes every member vector of a Wrapper<S, std::vector>, recursing into nested structs.
template <typename W>
void resize_members(W &w, size_t n) {
  w.apply([n](auto &...m) {
    ([&] {
      if constexpr (requires { m.resize(n); })
        m.resize(n);
      else
        resize_members(m, n);
    }(), ...);
  });
}

// Points every member of a Wrapper<S, pointer> to the data of the matching member of a
// Wrapper<S, std::vector>, recursing into nested structs.
template <typename P, typename V>
void point_members_to(P &p, V &v) {
  p.apply([&](auto &...pm) {
    v.apply([&](auto &...vm) {
      ([&] {
        if constexpr (requires { vm.data(); })
          pm = vm.data();
        else
          point_members_to(pm, vm);
      }(), ...);
    });
  });
}

// One array per scalar member. The arrays are allocated by std::vector, so no alignment is
// guaranteed beyond that of the element type.
struct WrapperAbstractor {
  static constexpr size_t alignment = 1;
};

// Owning SoA: one std::vector per member.
template <typename S>
struct WrapperSoAVector : WrapperAbstractor {
  explicit WrapperSoAVector(size_t n) { resize_members(c, n); }

  MemLayout::Wrapper<S, std::vector> c;
};

// Non-owning views of an owning SoA. `storage` is declared first because c refers to it.
template <typename S>
struct WrapperSoASpan : WrapperAbstractor {
  explicit WrapperSoASpan(size_t n) : storage(n), c(storage.c) {}

  WrapperSoAVector<S> storage;
  MemLayout::Wrapper<S, std::span> c;
};

template <typename S>
struct WrapperSoAPointer : WrapperAbstractor {
  explicit WrapperSoAPointer(size_t n) : storage(n) { point_members_to(c, storage.c); }

  WrapperSoAVector<S> storage;
  MemLayout::Wrapper<S, MemLayout::pointer> c;
};

inline constexpr PointMemberLayouts wrapper_point_layout = {{{sizeof(float), false},
                                                             {sizeof(int), false},
                                                             {sizeof(double), false},
                                                             {sizeof(unsigned int), false},
                                                             {sizeof(unsigned long), false}}};
template <>
struct ExpectedLayout<Point, WrapperSoAVector> {
  static constexpr PointMemberLayouts value = wrapper_point_layout;
};
template <>
struct ExpectedLayout<Point, WrapperSoASpan> {
  static constexpr PointMemberLayouts value = wrapper_point_layout;
};
template <>
struct ExpectedLayout<Point, WrapperSoAPointer> {
  static constexpr PointMemberLayouts value = wrapper_point_layout;
};

#endif // TESTS_WRAPPER_LAYOUT_H
