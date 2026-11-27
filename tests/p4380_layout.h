// Abstractor for rmpp::AoS2SoA, used by the tests in common/ and p4380.cpp.
#ifndef TESTS_P4380_LAYOUT_H
#define TESTS_P4380_LAYOUT_H

#include "common.h"
#include "rmpp.h"

#include <gtest/gtest.h>
#include <initializer_list>
#include <memory>
#include <new>

// AoS2SoA aligns each array relative to the start of the buffer, so the buffer itself must be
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

struct P4380Layout {
  static constexpr size_t alignment = 64;
  using SoA = rmpp::AoS2SoA<Point, alignment>;

  // One aligned array per scalar member.
  static constexpr ExpectedLayout expected_layout = {{{sizeof(float), true},
                                                      {sizeof(int), true},
                                                      {sizeof(double), true},
                                                      {sizeof(unsigned int), true},
                                                      {sizeof(unsigned long), true}}};

  explicit P4380Layout(size_t n) : buf(SoA::ComputeSize(n)), c(buf.data.get(), buf.size, n) {
    for (size_t i = 0; i < n; ++i) {
      c.push_back({0.0f, 0, 0.0, {0u, 0ul}});
    }
  }

  std::span<const std::byte> buffer() const { return {buf.data.get(), buf.size}; }

  AlignedBuffer<alignment> buf; // declared before c, which points into it
  SoA c;

  // All values of a span member are stored back to back in one array, with up to
  // rmpp::max_inner_array_elem values per element.
  struct Tracks {
    using SoA = rmpp::AoS2SoA<Track, alignment>;

    Tracks(std::initializer_list<TrackInit> init)
        : buf(SoA::ComputeSize(init.size())), c(buf.data.get(), buf.size, init.size()) {
      for (const auto &t : init) {
        c.push_back({t.id, t.hit_idxs});
      }
    }

    AlignedBuffer<alignment> buf;
    SoA c;
  };
};


#endif // TESTS_P4380_LAYOUT_H
