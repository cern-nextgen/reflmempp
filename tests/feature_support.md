# Feature support of the abstractors

Results of the tests in `tests/common/`, run on 2026-12-10 on the working tree based on commit
`5003338`, including its uncommitted changes. The P2996 abstractors were built with GCC 16 and P4380 with Barry Revzin's experimental Clang  [branch](https://github.com/brevzin/llvm-project/tree/063353b4538b56efd08023c06b39aa30d0dbe76d) .

✅ passes · ❌ compiles but fails · 💥 crashes (segfault) · 🚫 does not compile

| Feature                       | SplitAoS | SplitSoA | SplitSoAoS | WrapperSoAVector | WrapperSoASpan | WrapperSoAPointer | P4380SoA |
| ----------------------------- | :------: | :------: | :--------: | :--------------: | :------------: | :---------------: | :------: |
| scalar_members                |    ✅    |    ✅    |     ✅     |        ✅        |       ✅       |        ✅         |    ✅    |
| nested_structs                |    💥    |    💥    |     💥     |        ✅        |       ✅       |        ✅         |    ✅    |
| member_functions              |    💥    |    💥    |     💥     |        ✅        |       ✅       |        ✅         |    ✅    |
| writes_through_view_persist   |    💥    |    💥    |     💥     |        ✅        |       ✅       |        ✅         |    ✅    |
| memory_layout                 |    ❌    |    ❌    |     ❌     |        ✅        |       ✅       |        ✅         |    ✅    |
| soa_access                    |    🚫    |    🚫    |     🚫     |        ✅        |       ✅       |        ✅         |    ✅    |
| const_access                  |    💥    |    💥    |     💥     |        🚫        |       ❌       |        ❌         |    ❌    |
| flattened_arrays              |    ✅    |    ✅    |     ✅     |        🚫        |       🚫       |        🚫         |    🚫    |
| single_external_buffer        |    🚫    |    🚫    |     🚫     |        🚫        |       🚫       |        🚫         |    ✅    |
| variable_length_members       |    🚫    |    🚫    |     🚫     |        🚫        |       🚫       |        🚫         |    ✅    |
| iterators                     |    🚫    |    🚫    |     🚫     |        🚫        |       🚫       |        🚫         |    🚫    |

## Causes

**Split\*** (`PartitionedContainer`)
- 💥 / ❌ for every test that uses `Point::inner`: the partitions store `Inner`, which has reference
  members, in uninitialised `std::aligned_alloc` memory. `memory_layout` reports a stride of 0 for
  `inner.a` and `inner.b`. The same crashes and failures occur at `5003338`.
- `soa_access`: no SoA-style members (`c.x[i]`).
- `single_external_buffer`: no `buffer` member.
- `variable_length_members`: no constructor from a list of values.
- `iterators`: no `begin`/`end`.

**Wrapper\***
- `const_access`: Span and Pointer allow writing `x` through a const container; Vector does not
  compile (`wrapper.h:79`, a `const_reference` wrapper cannot be built from the vector elements).
- `flattened_arrays`: `wrapper.h:172` throws `std::meta::exception` "not a complete class type".
- `single_external_buffer`, `variable_length_members`, `iterators`: same missing interface as
  Split\*.

**P4380SoA**
- `const_access`: `x` is writable through a const container.
- `flattened_arrays`: `detail.h:149` uses the undeclared identifier `ptrs_offsets`.
- `iterators`: `AoS2SoA` has no `begin`.
