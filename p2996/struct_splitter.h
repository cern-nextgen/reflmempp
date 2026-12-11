// Requires P2996 reflection, e.g. clang-p2996 or GCC 16.
#ifndef STRUCT_SPLITTER_H
#define STRUCT_SPLITTER_H

#ifdef __clang__
#include <experimental/meta>
#else
#include <meta>
#endif

#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <new>
#include <ranges>
#include <memory>

#include "utils.h"

namespace struct_splitter {

////////////// Reflection utilities

consteval auto nsdms(std::meta::info type) {
  return define_static_array(nonstatic_data_members_of(type, std::meta::access_context::current()));
}

consteval bool has_annotation(std::meta::info member, std::meta::info annotation) {
  for (auto anno : annotations_of(member)) {
    if (remove_const(type_of(anno)) == annotation)
      return true;
  }
  return false;
}

// The arrays that can be flattened: std::array to declare the stored struct, ref_array for a
// view of it, e.g. a ProxyRef. Both have the template arguments <element type, size>.
consteval bool is_std_array(std::meta::info type) {
  type = remove_cvref(type);
  return has_template_arguments(type) && template_of(type) == ^^std::array;
}

consteval bool is_array_like(std::meta::info type) {
  type = remove_cvref(type);
  return is_std_array(type) || (has_template_arguments(type) && template_of(type) == ^^rmpp::ref_array);
}

namespace detail {
consteval std::meta::info array_element_type(std::meta::info type) {
  return remove_cv(template_arguments_of(remove_cvref(type))[0]);
}

consteval size_t array_size(std::meta::info type) {
  return extract<size_t>(template_arguments_of(remove_cvref(type))[1]);
}

/* A leaf is what an index in a layout group refers to: a whole member (elem == -1), or one element
 * of an array member annotated with [[= rmpp::flatten]], which can be placed in its own partition.
 */
struct Leaf {
  std::meta::info member;
  int elem;
};

consteval std::vector<Leaf> get_leaves(std::meta::info type) {
  std::vector<Leaf> leaves;
  for (auto m : nonstatic_data_members_of(type, std::meta::access_context::unchecked())) {
    if (!has_annotation(m, ^^rmpp::flatten_t)) {
      leaves.push_back({m, -1});
      continue;
    }
    // Uncaught in constant evaluation, so it is a compile error
    if (!is_array_like(type_of(m)))
      throw "flatten can only annotate std::array and ref_array members";
    for (size_t e = 0; e < array_size(type_of(m)); ++e)
      leaves.push_back({m, static_cast<int>(e)});
  }
  return leaves;
}

consteval size_t leaf_count(std::meta::info type) { return get_leaves(type).size(); }

// Index of the first leaf of `member` of `type`.
consteval size_t first_leaf(std::meta::info type, std::meta::info member) {
  auto leaves = get_leaves(type);
  for (size_t i = 0; i < leaves.size(); ++i) {
    if (leaves[i].member == member)
      return i;
  }
  throw "first_leaf: not a member of the type";
}

//////////////

/* Convert an integer to a string. Unlike std::to_string, this is usable in constant
   evaluation (std::to_chars is constexpr for integers since C++23) */
constexpr std::string to_str(size_t v) {
  char buf[20]{}; // Enough digits for any 64-bit value.
  auto r = std::to_chars(buf, buf + sizeof buf, v);
  return std::string(buf, r.ptr);
}

/* Name of the partition member that holds a leaf: the member's name, or `x_e` for element `e`
 * of a flattened array `x`. Leaves are matched to partition members by this name.
 */
consteval std::string leaf_name(Leaf leaf) {
  std::string name(identifier_of(leaf.member));
  return leaf.elem < 0 ? name : name + "_" + to_str(leaf.elem);
}

/* Helper method to get a list of data_member_specs for the leaves of the struct `in` at the
 * given leaf indices (see get_leaves).
 */
consteval auto get_member_specs(std::meta::info in, std::span<const int> indices) {
  auto leaves = get_leaves(in);

  std::vector<std::meta::info> specs;
  for (auto index : indices) {
    auto leaf = leaves[index];
    auto type = leaf.elem < 0 ? remove_cvref(type_of(leaf.member)) : array_element_type(type_of(leaf.member));
    specs.push_back(data_member_spec(type, {.name = leaf_name(leaf)}));
  }
  return specs;
}

// clang-format off
/* Define the specialization out<group...> of the class template `out`, with the leaves of
 * struct `in` (see get_leaves) at the indices in `group`, in that order. Returns it.
 */
consteval std::meta::info do_split(std::meta::info in, std::meta::info out, std::span<const int> group) {
  std::vector<std::meta::info> substitute_args;
  for (int index : group) {
    substitute_args.push_back(std::meta::reflect_constant(index));
  }

  return define_aggregate(substitute(out, substitute_args), get_member_specs(in, group));
};

// clang-format on

/* Convert a grouping of leaf indices to a string. */
constexpr std::string get_grouping_string(std::span<const int> indices) {
  std::string r = "";
  for (auto i : indices) {
    r += to_str(i);
  }
  return r;
}

/* Convert a layout (reflection of an array of groupings) to a string. Layout is a template
 * parameter because each grouping must be a constant expression to be spliced.
 */
template <std::meta::info Layout>
std::string get_layout_string() {
  std::string r = "";
  template for (constexpr auto group : [: Layout :]) {
    if (!r.empty())
      r += "_";
    r += get_grouping_string([: group :]);
  }
  return r;
}

/* Compute the aligned size for a given size and alignment. */
inline size_t align_size(size_t size, size_t alignment) {
  return (size + alignment - 1) / alignment * alignment;
}

///////////////////

/* The type stored in a partition, from a member of a Partitions struct: a pointer to it, a
 * span of it, or a storage_ptr to an array of it.
 */
consteval std::meta::info get_partition_type(std::meta::info partition) {
  auto t = type_of(partition);
  return is_pointer_type(t) ? remove_pointer(t) : remove_extent(template_arguments_of(t)[0]);
}

/* Get the mapping of the leaves of the original type (see get_leaves) to their locations in the
 * partitions. Returns a static array of pairs, where each pair contains the partition index
 * and the member index within that partition.
 */
#ifdef __clang__
#pragma clang diagnostic ignored "-Wreturn-type"
#endif
consteval auto find_in_partitions(std::meta::info original_type, std::meta::info partitioned_type) {
  auto leaves = get_leaves(original_type);
  auto partitions = nsdms(partitioned_type);
  std::vector<std::pair<size_t, size_t>> mapping(leaves.size());

  for (size_t ip = 0; ip < partitions.size(); ++ip) {
    auto partition_members = nsdms(get_partition_type(partitions[ip]));
    for (size_t im = 0; im < partition_members.size(); ++im) {
      for (size_t il = 0; il < leaves.size(); ++il) {
        if (leaf_name(leaves[il]) == identifier_of(partition_members[im])) {
          mapping[il] = {ip, im};
          break;
        }
      }
    }
  }

  return std::define_static_array(mapping);
}

// Reference to leaf L of ProxyRef in the element at `index` of the partitions p, a struct of
// pointers, spans or storage_ptrs.
template <size_t L, typename ProxyRef, typename Partitions>
decltype(auto) leaf_ref(const Partitions &p, size_t index) {
  constexpr auto location = find_in_partitions(^^ProxyRef, ^^Partitions)[L];
  constexpr auto partition = nsdms(^^Partitions)[location.first];
  constexpr auto member = nsdms(get_partition_type(partition))[location.second];
  return (p.[:partition:][index].[:member:]);
}

// Initializer of member I of ProxyRef: a reference to its leaf, or for a flattened member, a
// ref_array of the references to its element leaves, which may be in different partitions.
template <size_t I, typename ProxyRef, typename Partitions>
decltype(auto) member_ref(const Partitions &p, size_t index) {
  constexpr auto m = nsdms(^^ProxyRef)[I];
  constexpr auto first = first_leaf(^^ProxyRef, m);
  if constexpr (has_annotation(m, ^^rmpp::flatten_t)) {
    using R = [:remove_cvref(type_of(m)):];
    return [&]<size_t... Es>(std::index_sequence<Es...>) {
      return R{{&leaf_ref<first + Es, ProxyRef>(p, index)...}};
    }(std::make_index_sequence<array_size(type_of(m))>());
  } else {
    return leaf_ref<first, ProxyRef>(p, index);
  }
}

template <typename ProxyRef, typename Partitions>
ProxyRef make_proxy_ref(const Partitions &p, size_t index) {
  return [&]<size_t... Is>(std::index_sequence<Is...>) {
    return ProxyRef{member_ref<Is, ProxyRef>(p, index)...};
  }(std::make_index_sequence<nsdms(^^ProxyRef).size()>());
}

/* Deleter for an array of n elements constructed in memory obtained from std::aligned_alloc. */
template <typename T>
struct StorageDeleter {
  size_t n;
  void operator()(T *ptr) const {
    std::destroy_n(ptr, n);
    std::free(ptr);
  }
};

// Owning pointer to a partition's array; the array form provides operator[].
template <typename T>
using storage_ptr = std::unique_ptr<T[], StorageDeleter<T>>;
} // namespace detail

/// A container that stores the leaves of ProxyRef split into partitions as given by Layout (see
/// make_layout), each partition in a separate array, and gives AoS-style access through ProxyRef.
/// The partition arrays are constructed contiguously in a buffer owned by the caller, each aligned
/// to `alignment`. The buffer must outlive the container and be at least compute_size bytes.
template <typename ProxyRef, auto Layout>
struct PartitionedContainerContiguous {
  // The partition types, Sub<leaf indices...>.
  template <size_t... Is>
  struct Sub;

private:
  struct Partitions;
  consteval {
    std::vector<std::meta::info> partitions;
    template for (constexpr auto &group : [: Layout :]) {
      auto partition_type = detail::do_split(^^ProxyRef, ^^Sub, [: group :]);
      partitions.push_back(data_member_spec(
        substitute(^^std::span, { partition_type }),
                   { .name = std::string("p") + detail::get_grouping_string([: group :]) }));
    }

    define_aggregate(^^Partitions, partitions);
  }

  Partitions p;
  size_t n;

public:
  static size_t compute_size(size_t n, size_t alignment) {
    size_t size = 0;
    template for (constexpr auto p : nsdms(^^Partitions)) {
      using p_type = typename[:detail::get_partition_type(p):];
      size += detail::align_size(n * sizeof(p_type), alignment);
    }
    return size;
  }

  PartitionedContainerContiguous(std::span<std::byte> buf, size_t n, size_t alignment) : n(n) {
    // Partition offsets are multiples of `alignment` from the start of buf, so buf must be aligned too
    assert(std::has_single_bit(alignment)); // check that alignment is a power of two
    assert(reinterpret_cast<std::uintptr_t>(buf.data()) % alignment == 0);
    assert(buf.size() >= compute_size(n, alignment));

    // Construct each partition at its location in the buffer
    size_t offset = 0;
    template for (constexpr auto &part: nsdms(^^Partitions)) {
      using p_type = typename[:detail::get_partition_type(part):];
      assert(alignment % alignof(p_type) == 0);

      p.[:part:] = std::span<p_type>(new (buf.data() + offset) p_type[n], n);
      offset += detail::align_size(p.[:part:].size_bytes(), alignment);
    }
  }

  // Copies would destroy the same elements twice. Moves would need to empty the source.
  PartitionedContainerContiguous(const PartitionedContainerContiguous &) = delete;
  PartitionedContainerContiguous &operator=(const PartitionedContainerContiguous &) = delete;

  inline ProxyRef operator[](const size_t index) const { return detail::make_proxy_ref<ProxyRef>(p, index); }

  size_t size() const { return n; }

  static std::string to_string() {
    return std::string("PartitionedContainerContiguous") + detail::get_layout_string<Layout>();
  }

  // Ends the lifetime of the elements; the buffer is freed or reused by the caller.
  ~PartitionedContainerContiguous() {
    template for (constexpr auto &part: nsdms(^^Partitions)) {
      std::destroy_n(p.[:part:].data(), p.[:part:].size());
    }
  }
};

/// A container that stores the leaves of ProxyRef split into partitions as given by Layout (see
/// make_layout), each partition in a separate array, and gives AoS-style access through ProxyRef.
/// Each partition array is allocated separately, aligned to `alignment`.
template <typename ProxyRef, auto Layout>
struct PartitionedContainer {
  // The partition types, Sub<leaf indices...>. Public so that users can inspect their layout.
  template <size_t... Is>
  struct Sub;

private:
  struct Partitions;
  consteval {
    std::vector<std::meta::info> partitions;
    template for (constexpr auto &group : [: Layout :]) {
      auto p_type = detail::do_split(^^ProxyRef, ^^Sub, [: group :]);
      partitions.push_back(data_member_spec(
        dealias(substitute(^^detail::storage_ptr, { p_type })),
        { .name = std::string("p") + detail::get_grouping_string([: group :]) }));
    }

    define_aggregate(^^Partitions, partitions);
  }

  Partitions p;
  size_t n;

public:
  PartitionedContainer(size_t n, size_t alignment) : n(n) {
    assert(std::has_single_bit(alignment)); // check that alignment is a power of two

    // Allocate each partition and default-initialise its elements
    template for (constexpr auto &part: nsdms(^^Partitions)) {
      using p_type = typename[:type_of(part):];
      using element_type = typename p_type::element_type;
      assert(alignment % alignof(element_type) == 0);

      p.[:part:] = p_type(static_cast<element_type *>(std::aligned_alloc(
                              alignment, detail::align_size(n * sizeof(element_type), alignment))),
                          detail::StorageDeleter<element_type>{0});
      if (!p.[:part:] && n != 0) { throw std::bad_alloc(); }
      std::uninitialized_default_construct_n(p.[:part:].get(), n);
      p.[:part:].get_deleter().n = n;
    }
  }

  inline ProxyRef operator[](const size_t index) const { return detail::make_proxy_ref<ProxyRef>(p, index); }

  size_t size() const { return n; }

  static std::string to_string() {
    return std::string("PartitionedContainer") + detail::get_layout_string<Layout>();
  }
};

/// A layout for PartitionedContainer(Contiguous): a list of groups of leaf indices of ProxyRef
/// (see detail::get_leaves), one group per partition, e.g. make_layout({{0}, {2, 1}}).
consteval std::meta::info make_layout(std::vector<std::vector<int>> groups) {
  std::vector<std::meta::info> gs;
  for (const auto& g : groups)
    gs.push_back(std::meta::reflect_constant_array(g));  // reflects a const int[]
  return std::meta::reflect_constant_array(gs);          // reflects a const info[]
}

} // namespace struct_splitter

#endif // STRUCT_SPLITTER_H