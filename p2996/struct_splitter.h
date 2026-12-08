// Compile with clang-p2996
#ifndef STRUCT_SPLITTER_H
#define STRUCT_SPLITTER_H

#ifdef __clang__
#include <experimental/meta>
#else
#include <meta>
#endif

#include <array>
#include <cassert>
#include <charconv>
#include <iostream>
#include <new>
#include <ranges>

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

consteval std::meta::info array_element_type(std::meta::info type) {
  return remove_cv(template_arguments_of(remove_cvref(type))[0]);
}

consteval size_t array_size(std::meta::info type) {
  return extract<size_t>(template_arguments_of(remove_cvref(type))[1]);
}

/* A leaf is what a SplitOp index refers to: a whole member (elem == -1), or one element of an
 * array member annotated with [[= rmpp::flatten]], which a SplitOp can place in its own partition.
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

consteval auto SplitOp(std::vector<int> indices) {
  return define_static_array(indices);
}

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

/* Helper method to get a list of data_member_specs for the leaves of the struct S at the
 * given leaf indices (see get_leaves). An element leaf is a member of the array's element type.
 */
template <typename S>
consteval auto get_member_specs(std::span<const int> indices) {
  auto leaves = get_leaves(^^S);

  std::vector<std::meta::info> specs;
  for (auto index : indices) {
    auto leaf = leaves[index];
    auto type = leaf.elem < 0 ? remove_cvref(type_of(leaf.member)) : array_element_type(type_of(leaf.member));
    specs.push_back(data_member_spec(type, {.name = leaf_name(leaf)}));
  }
  return specs;
}

// clang-format off
/* Takes a struct In and generate a template specialization of struct Out
 * for each SplitOp provided, containing only the leaves of struct In (see get_leaves), in the
 * order specified by the SplitOp.
 */
template <typename In, template <size_t> typename Out, typename... SplitOps>
consteval void do_split(SplitOps... ops) {
  auto unpack_op = [](std::span<const int> op) {
    std::vector<std::meta::info> unpacked;
    for (size_t i : op) {
      unpacked.push_back(std::meta::reflect_constant(i));
    }
    return unpacked;
  };

  (define_aggregate(substitute(^^Out, unpack_op(ops)), get_member_specs<In>(ops)), ...);
};

// clang-format on

/* Convert a list of SplitOps to a string. */
template <typename... Ops>
constexpr std::string get_split_ops_string() {
  auto template_args_string = []<std::meta::info R, size_t I>() {
    static constexpr auto indices = define_static_array(
        template_arguments_of(R) |
        std::views::transform([](std::meta::info a) consteval { return extract<size_t>(a); }));

    std::string r = "";

    if (I != 0)
      r += "_";

    for (size_t idx : indices) {
      r += to_str(idx);
    }
    return r;
  };

  return [&]<size_t... Is>(std::index_sequence<Is...>) {
    return (template_args_string.template operator()<^^Ops, Is>() + ...);
  }(std::make_index_sequence<sizeof...(Ops)>());
}

/* Compute the aligned size for a given size and alignment. */
inline size_t align_size(size_t size, size_t alignment) {
  return (size + alignment - 1) / alignment * alignment;
}

///////////////////

/* The type stored in a partition, from a member of a Partitions struct: a pointer to it or a
 * span of it.
 */
consteval std::meta::info partition_type(std::meta::info partition) {
  auto t = type_of(partition);
  return is_pointer_type(t) ? remove_pointer(t) : template_arguments_of(t)[0];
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
    auto partition_members = nsdms(partition_type(partitions[ip]));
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
// pointers or spans.
template <size_t L, typename ProxyRef, typename Partitions>
decltype(auto) leaf_ref(const Partitions &p, size_t index) {
  constexpr auto location = find_in_partitions(^^ProxyRef, ^^Partitions)[L];
  constexpr auto partition = nsdms(^^Partitions)[location.first];
  constexpr auto member = nsdms(partition_type(partition))[location.second];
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

/// A container that takes substructures with a subset of the members of ProxyRef in its
/// template parameters T..., and stores each substructure in a separate array.
/// The substructure arrays are stored contiguously in memory, aligned to the size of a cacheline.
template <typename ProxyRef, typename... T>
struct PartitionedContainerContiguous {
private:
  static_assert(leaf_count(^^ProxyRef) == (... + nsdms(^^T).size()),
                "PartitionedContainerContiguous: Total number of members in substructures "
                "must equal number of leaves in ProxyRef");
  struct Partitions;
  consteval { define_aggregate(^^Partitions, {data_member_spec(substitute(^^std::span, {^^T}), { .name=std::string("p") + get_split_ops_string<T>() })...}); }

  Partitions p;
  std::byte *storage;
  size_t n;

public:
  static size_t compute_size(size_t n, size_t alignment) { return (0 + ... + align_size(n * sizeof(T), alignment)); }

  PartitionedContainerContiguous(std::byte *buf, size_t n, size_t alignment) : storage(buf), n(n) {
    // Assign each partition to its location in the storage vector
    size_t offset = 0;
    template for (constexpr auto I : std::views::iota(0zu, sizeof...(T))) {
      using MemType = T...[I];
      constexpr auto m = nsdms(^^Partitions)[I];

      // https://learn.microsoft.com/en-us/cpp/standard-library/new-operators?view=msvc-170#op_new_arr
      p.[:m:] = std::span<MemType>(std::launder(reinterpret_cast<MemType *>(new (&storage[offset]) MemType[n])), n);
      offset += align_size(p.[:m:].size_bytes(), alignment);
    }
  }

  inline ProxyRef operator[](const size_t index) const { return make_proxy_ref<ProxyRef>(p, index); }

  size_t size() const { return n; }

  static std::string to_string() { return std::string("PartitionedContainerContiguous") + get_split_ops_string<T...>(); }

  ~PartitionedContainerContiguous() {
    // Deallocate each partition
    template for (constexpr auto I : std::views::iota(0zu, sizeof...(T))) {
      using MemType = T...[I];
      constexpr auto m = nsdms(^^Partitions)[I];

      // Need to deallocate each element individually because it is constructed using placement new.
      for (size_t i = n - 1; i >= 0; --i) {
        p.[:m:][i].~MemType();
      }
    }
  }
};

/// A container that takes substructures with a subset of the members of ProxyRef in its
/// template parameters T..., and stores each substructure in a separate array.
/// The substructures are stored in separate arrays aligned to cacheline size,
/// in different memory locations.
template <typename ProxyRef, typename... T>
struct PartitionedContainer {
private:
  static_assert(leaf_count(^^ProxyRef) == (... + nsdms(^^T).size()),
                "PartitionedContainer: Total number of members in partitions "
                "must equal number of leaves in ProxyRef");
  struct Partitions;
  consteval { define_aggregate(^^Partitions, { data_member_spec(add_pointer(^^T), { .name=std::string("p") + get_split_ops_string<T>() })... }); }

  Partitions p;
  size_t n;

public:
  PartitionedContainer(size_t n, size_t alignment) : n(n) {
    // Allocate each partition
    template for (constexpr auto m : nsdms(^^Partitions)) {
      p.[:m:] = static_cast<typename[:type_of(m):]>(std::aligned_alloc(
                  alignment, align_size(n * sizeof(typename[:remove_pointer(type_of(m)):]), alignment)));
    }
  }

  inline ProxyRef operator[](const size_t index) const { return make_proxy_ref<ProxyRef>(p, index); }

  size_t size() const { return n; }

  static std::string to_string() { return std::string("PartitionedContainer") + get_split_ops_string<T...>(); }

  ~PartitionedContainer() {
    // Deallocate each partition
    template for (constexpr auto m : nsdms(^^Partitions)) {
      std::free(p.[:m:]);
    }
  }
};

consteval std::meta::info make_layout(std::vector<std::vector<int>> groups) {
  std::vector<std::meta::info> gs;
  for (const auto& g : groups)
    gs.push_back(std::meta::reflect_constant_array(g));  // reflects a const int[]
  return std::meta::reflect_constant_array(gs);          // reflects a const info[]
}

} // namespace struct_splitter

#endif // STRUCT_SPLITTER_H