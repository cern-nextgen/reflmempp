#ifndef REFLMEMPP_H
#define REFLMEMPP_H

#include "detail.h"
#include "utils.h"
#include <meta>
#include <iostream>
#include <memory>
#include <memory_resource>
#include <span>
#include <type_traits>

using std::meta::id;

namespace rmpp {
constexpr auto member_prefix = "";

static size_t max_inner_array_elem = 8; // max elements for inner array per data element  

template <typename T> 
struct ValHelper {
  struct SVal;
};

template <typename S, size_t Alignment>
class AoS2SoA {
  static_assert(is_struct(^^S));

private:
  std::span<std::byte> storage;
  size_t m_size, m_capacity;

  constexpr static inline size_t align_size(size_t size) { return ((size + Alignment - 1) / Alignment) * Alignment; }

  /// -------------------------------------------------------------------------------------
  /// Compute the size in bytes for a SoA member. If the member is a
  /// struct, the size is computed recursively by summing the sizes of the
  /// scalar submembers.
  /// -------
  /// Params:
  /// -------
  /// Member: member to compute the size for
  /// size: in bytes
  template <std::meta::info Member>
  constexpr static size_t compute_member_size(size_t n) {
    constexpr auto id = identifier_of(Member);
    constexpr auto type = remove_cvref(type_of(Member));

    if constexpr (is_container(type)) {
      constexpr auto value_type = get_scalar_type(type);
      return align_size(n * max_inner_array_elem * sizeof(typename[: value_type :]));
    } else if constexpr (is_struct(type)) {
      size_t struct_size = 0;
      template for (constexpr auto &m : std::define_static_array(nsdms(type))) {
        struct_size += compute_member_size<m>(n);
      }
      return struct_size;
    }

    return align_size(n * sizeof(typename[:type_of(Member):]));
  }

  /// -------------------------------------------------------------------------------------
  /// Generate a view of a given AoS element.
  /// -------
  /// Params:
  /// -------
  /// ViewType: type of the view (e.g., AoS or AoS const)
  /// idx: index of the element in the AoS
  /// Return: view of the element
  template <typename ViewType>
  ViewType generate_view(const size_t idx) const {
    consteval {
      std::meta::list_builder member_data_tokens(^^{ , });
      for (auto member : nsdms(^^S)) {
        member_data_tokens += detail::views::generate_view_tokens(member, ^^{ \(id(identifier_of(member))) });
      }

      print_and_inject(^^{ return ViewType{\(member_data_tokens)}; });
    }
  }

  /// -------------------------------------------------------------------------------------
  /// Initialize the spans for each member in the SoA to offsets into the storage
  /// container. Lives in a separate function because injecting member accesses directly
  /// into a class-template constructor crashes clang (Sema::BuildMemberReferenceExpr).
  void init_spans() {
    consteval {
      std::meta::token_sequence offset_tokens = ^^{ 0 };
      for (auto member : nsdms(^^S)) {
        offset_tokens = detail::gen_soa_init(member, ^^{ \(id(identifier_of(member))) }, offset_tokens);
      }
    }
  }

public:
  consteval { print_and_inject(detail::gen_soa_members(^^S)); }

  using aos_view = S;
  using aos_cview = const S;
   
  /// -------------------------------------------------------------------------------------
  /// Generate the value type version of the proxy struct S. 

  // // Crashes due to a compiler bug if there are std::vector members.
  struct SVal {
    consteval {
      print_and_inject(^^{ \(detail::gen_value_type(^^S)) });
    }
  };
  using value_type = SVal;

  /// -------------------------------------------------------------------------------------
  /// Computes the total size needed for the storage buffer in bytes, to store n data
  /// elements in each SoA member. 
  static size_t compute_size(size_t n) {
    size_t size = 0;
    template for (constexpr auto &m : std::define_static_array(nsdms(^^S))) {
      size += compute_member_size<m>(n);
    }
    return size;
  }

  AoS2SoA() : m_size(0), m_capacity(0) {}

  /// -------------------------------------------------------------------------------------
  /// Constructor for that takes the number of data elements. Uses `max_inner_array_elem`
  /// as the size allocated to each vector data member.
  AoS2SoA(std::byte *buf, const size_t buf_size, const size_t capacity) {
    std::cout << "storage at " << (long long) static_cast<void *>(buf) << " with capacity " << capacity
              << " and size " << buf_size << " bytes\n"; 
    storage = std::span<std::byte>(buf, buf_size);
    m_size = 0;
    m_capacity = capacity;
    init_spans();
  }

  size_t size() const { return m_size; }

  aos_view operator[](const size_t idx) { return generate_view<aos_view>(idx); }

  aos_cview operator[](const size_t idx) const { return generate_view<aos_cview>(idx); }

  void push_back() {
    m_size++;
  }

  void push_back(const value_type obj) {
    if (m_size == m_capacity) {
        // todo: reallocate?
        std::cerr << "Capacity reached" << std::endl;
        return; 
    }

    consteval {
      for (auto member : nsdms(^^S)) {
        detail::gen_push_back(member, ^^{ \(id(identifier_of(member))) });
      }
    }

    m_size++;
  }
};
} // namespace rmpp
#endif
