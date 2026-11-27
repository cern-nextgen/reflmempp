// Abstractors for MemLayout::Wrapper, used by the tests in common/ and wrapper.cpp.
#ifndef TESTS_WRAPPER_LAYOUT_H
#define TESTS_WRAPPER_LAYOUT_H

#include "common.h"
#include "wrapper.h"

#include <gtest/gtest.h>
#include <span>
#include <vector>

using PointSoA = MemLayout::Wrapper<Point, std::vector>;
using PointSpan = MemLayout::Wrapper<Point, std::span>;
using PointSoP = MemLayout::Wrapper<Point, MemLayout::pointer>;

// Shared by all Wrapper abstractors: one array per scalar member. The arrays are allocated by
// std::vector, so no alignment is guaranteed beyond that of the element type.
struct WrapperAbstractor {
  static constexpr size_t alignment = 1;
  static constexpr ExpectedLayout expected_layout = {{{sizeof(float), false},
                                                      {sizeof(int), false},
                                                      {sizeof(double), false},
                                                      {sizeof(unsigned int), false},
                                                      {sizeof(unsigned long), false}}};
};

// Owning SoA: one std::vector per member.
struct WrapperVectorLayout : WrapperAbstractor {
  explicit WrapperVectorLayout(size_t n)
      : c{std::vector<float>(n), std::vector<int>(n), std::vector<double>(n)} {
    c.inner.a.resize(n);
    c.inner.b.resize(n);
  }

  PointSoA c;
};

// Non-owning views of an owning SoA. `storage` is declared first because c refers to it.
struct WrapperSpanLayout : WrapperAbstractor {
  explicit WrapperSpanLayout(size_t n) : storage(n), c(storage.c) {}

  WrapperVectorLayout storage;
  PointSpan c;
};

struct WrapperPointerLayout : WrapperAbstractor {
  explicit WrapperPointerLayout(size_t n)
      : storage(n), c{storage.c.x.data(), storage.c.y.data(), storage.c.z.data()} {
    c.inner = {storage.c.inner.a.data(), storage.c.inner.b.data()};
  }

  WrapperVectorLayout storage;
  PointSoP c;
};

#endif // TESTS_WRAPPER_LAYOUT_H
