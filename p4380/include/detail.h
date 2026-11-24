#ifndef DETAIL_H
#define DETAIL_H

#include "utils.h"
#include <meta>
#include <iostream>
#include <span>
#include <type_traits>

using std::meta::id;

namespace rmpp {
namespace detail {
/// -------------------------------------------------------------------------------------
/// Check if a given reflection is in a vector of reflections.
/// -------
/// Params:
/// -------
/// vec: vector of reflections
/// refl: reflection to check
/// -------
/// Return:
/// -------
/// true if the reflection is in the vector, false otherwise
consteval bool contains_refl(std::vector<std::meta::info> vec, std::meta::info refl) {
  for (auto r : vec) {
    if (r == refl) return true;
  }
  return false;
}

/// -------------------------------------------------------------------------------------
/// Get declarations of value type versions of each data member in S
consteval std::meta::token_sequence gen_value_type(std::meta::info S) {
  // List of tokens for SoA member declarations.
  std::meta::token_sequence decl_tokens;

  // List of already declared structs in the current scope.
  std::vector<std::meta::info> visited_structs;

  for (auto member : nsdms(S)) {
    auto type = remove_cvref(type_of(member));
    auto name = identifier_of(member);

    if (type_is_container(type)) {
      auto value_type = get_scalar_type(type);
      decl_tokens += ^^{ std::vector<\(value_type)> \(id(name)); };
    } else if (type_is_struct(type) && nsdms(type).size() > 0) {
      // Get tokens for declaring a version of the nested struct
      // with span members. Skip the declaration if the struct
      // has already been declared in the current scope.
      if (!contains_refl(visited_structs, type)) {
        visited_structs.push_back(type);

        // Build declaration of nested struct.
        auto subdecl_tokens = gen_value_type(type);
        decl_tokens += ^^{ struct \(id(name, "_SoA")){ \(subdecl_tokens)}; };
      }

      decl_tokens += ^^{ \(id(name, "_SoA")) \(id(name)); };

    } else { // Basic data member.
      decl_tokens += ^^{ \(type) \(id(name)); };
    }
  }

  return decl_tokens;
}

/// -------------------------------------------------------------------------------------
/// Injects declarations for a Structure of Arrays (SoA) version of the AoS
/// members. If a member is a struct, it recursively generates a nested struct
/// containing the span versions of the submembers. The nested struct has the
/// same name as the original struct with "_SoA" appended.
/// -------
/// Params:
/// -------
/// S: Struct used for AoS
/// inject: If true, inject the declarations into the current scope
/// -------
/// Return:
/// -------
/// Tokens for declarations of SoA members in the current scope.
consteval std::meta::token_sequence gen_soa_members(std::meta::info S) {
  // List of tokens for SoA member declarations.
  std::meta::token_sequence decl_tokens;

  // List of already declared structs in the current scope.
  std::vector<std::meta::info> visited_structs;

  for (auto member : nsdms(S)) {
    auto type = dealias(remove_cvref(type_of(member)));
    auto name = identifier_of(member);

    if (type_is_container(type)) {
      auto value_type = get_scalar_type(type);
      decl_tokens += ^^{ std::span<\(value_type)> \(id(name)); };
      decl_tokens += ^^{ std::vector<size_t> \(id(name, "_offsets")); };
    } else if (type_is_struct(type) && nsdms(type).size() > 0) {
      // Get tokens for declaring a version of the nested struct
      // with span members. Skip the declaration if the struct
      // has already been declared in the current scope.
      if (!contains_refl(visited_structs, type)) {
        visited_structs.push_back(type);

        // Build declaration of nested struct.
        auto subdecl_tokens = gen_soa_members(type);
        decl_tokens += ^^{ struct \(id(name, "_SoA")) { \(subdecl_tokens) }; };
      }

      decl_tokens += ^^{ \(id(name, "_SoA")) \(id(name)); };

    } else { // Basic data member.
      decl_tokens += ^^{ std::span<\(type)> \(id(name)); };
    }
  }

  return decl_tokens;
}

/// -------------------------------------------------------------------------------------
/// Generate initialization of a given SoA member.
/// -------
/// Params:
/// -------
/// member: reflection of the corresponding AoS member
/// id_tokens: tokens for the identifier of the current member
/// offset_tokens: tokens for the offset into the storage for the current span
/// -------
/// Return:
/// -------
/// current total offset into the storage
consteval std::meta::token_sequence gen_soa_init(std::meta::info member, std::meta::token_sequence id_tokens,
                                                 std::meta::token_sequence offset_tokens) {
  auto soa_member = identifier_of(member);
  auto type = remove_cvref(type_of(member));

  if (type_is_container(type)) {
    auto value_type = get_scalar_type(type);

    // Inject span initialization for the current vector member.
    print_and_inject(^^{
      \(id_tokens) =
          std::span(reinterpret_cast<\(value_type)*>(storage.data() + \(offset_tokens)), max_inner_array_elem);
    });

    // +1 to be able to calculate the size of the last data element based on the difference
    // in the offset of the next element and the current element.
    print_and_inject(^^{ \(id(soa_member, "_offsets")).resize(m_capacity + 1); });

    // Tokens for computing the offset into the storage for the next member.
    offset_tokens += ^^{ + align_size(\(id_tokens).size_bytes()) };
  } else if (type_is_struct(type) && nsdms(type).size() > 0) {
    // Recursively initialize nested struct members. Add the identifier of
    // the current member to the id_tokens to access the members of the
    // nested struct.
    for (auto submember : nsdms(type)) {
      offset_tokens = gen_soa_init(submember, ^^{ \(id_tokens).\(id(identifier_of(submember))) }, offset_tokens);
    }
  } else { // Scalar members
    // Inject span initialization for the current member.
    print_and_inject(^^{
      \(id_tokens) =
          std::span(reinterpret_cast<\(type)*>(storage.data() + \(offset_tokens)), m_capacity);
    });

    // Tokens for computing the offset into the storage for the next member.
    offset_tokens += ^^{ + align_size(\(id_tokens).size_bytes()) };
  }

  return offset_tokens;
}

consteval void gen_push_back(std::meta::info member, std::meta::token_sequence id_tokens) {
  auto type = remove_cvref(type_of(member));

  if (type_is_container(type)) {
    auto name = identifier_of(member);
    auto value_type = get_scalar_type(type);

    queue_injection(^^{
      for (size_t i = 0; i < obj.\(id(name)).size(); i++) {
        new (&\(id_tokens)[\(id(name, "_offsets"))[m_size] + i])
            \(value_type)(obj.\(id_tokens)[i]);
      }
    });

    queue_injection(
        ^^{ \(id(name, "_offsets"))[m_size + 1] = \(id(name, "_offsets"))[m_size] + obj.\(id_tokens).size(); });
  } else if (type_is_struct(type) && nsdms(type).size() > 0) {
    for (auto submember : nsdms(type)) {
      gen_push_back(submember, ^^{ \(id_tokens).\(id(identifier_of(submember)))});
    }
  } else {
    queue_injection(^^{ new (&\(id_tokens)[m_size]) \(type)(obj.\(id_tokens)); });
  }
}

namespace views {

/// -------------------------------------------------------------------------------------
/// Get the tokens needed to initialize the view of a given AoS member.
/// -------
/// Params:
/// -------
/// member: member to generate view for
/// id_tokens: tokens for the identifier of the current (nested) member
///            tokens for initializing the view of the current member
consteval std::meta::token_sequence generate_view_tokens(std::meta::info member, std::meta::token_sequence id_tokens) {
  auto name = identifier_of(member);
  auto type = type_of(member);

  if (type_is_container(type)) {
    auto offset = ^^{ \(id(name, "_offsets"))[idx] };
    auto size = ^^{ \(id(name, "_offsets"))[idx + 1] - \(offset) };
    return ^^{ \(id_tokens).subspan(\(offset), \(size)) };
  } else if (type_is_struct(type) && nsdms(type).size() > 0) {
    // Recursively initialize nested struct members. Add the identifier of
    // the current member to the id_tokens to access the members of the
    // nested struct.
    std::meta::list_builder substruct_tokens{^^{ , }};
    for (auto submember : nsdms(type)) {
      auto submember_id = ^^{ \(id_tokens).\(id(identifier_of(submember))) };
      substruct_tokens += generate_view_tokens(submember, submember_id);
    }

    // Nested struct members. e.g., .vecs = { .a = a[idx], .b = b[idx] }
    return ^^{
      { \(substruct_tokens) }
    };
  }

  // Scalar members. e.g., .x = x[idx]
  return ^^{ \(id_tokens)[idx] };
}

} // namespace views
} // namespace detail
} // namespace rmpp

#endif
