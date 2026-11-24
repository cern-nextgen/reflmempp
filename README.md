# ReflMem++

A research project that investigates the usage of [C++ reflection (P2996)](https://www.wg21.link/p2996) and [token injection (P4380)](https://www.wg21.link/p4380) in modifying the memory layout of a data structure, while keeping the same view.

The goal is to have a data structure with a user-friendly interface that is independent of its memory layout. This enables **fast prototyping** of memory access patterns to optimize memory performance on different architectures.

Currently we have only implemented conversion of an Array-of-Structures (AoS) with a struct `S` to a Struct-of-Arrays (SoA), but we plan to include other layouts (e.g., AoSoA) and data reordering.

# Project Structure
- `p2996`: contains different methods, compilable with Bloomberg's P2996 Clang [fork](https://github.com/bloomberg/clang-p2996) and [GCC 16](https://gcc.gnu.org/gcc-16/).
- `p4380`: contains a conversion method using token sequence injection and can be compiled using Barry Revzin's experimental Clang [branch](https://github.com/brevzin/llvm-project/tree/compiler-explorer/barry).
- `manual`: contains a manually written examples of what code is generated for each method in `p2996` and `p4380`. Compilable with a C++ compiler without reflection support. 

## Publications & Presentations
- *C++ Reflection for Data Layout Abstraction*. February 18, 2026. Kokkos tea-time. https://cexa-project.org/kokkos-tea-time/2026-02-18-tea-time-c++-reflection/
- Jolly Chen, Ana Lucia Varbanescu, and Axel Naumann. 2025. *Optimizing Memory Access Patterns through Automatic Data Layout Transformation (Work in Progress Paper)*. In Companion of the 16th ACM/SPEC International Conference on Performance Engineering (ICPE '25). Association for Computing Machinery, New York, NY, USA, 47–53. https://doi.org/10.1145/3680256.3722203