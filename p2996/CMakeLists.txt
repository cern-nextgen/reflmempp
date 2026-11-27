cmake_minimum_required(VERSION 3.30)

set(CMAKE_CXX_COMPILER ${P2996_CXX})
message(STATUS "Compiling 2996 versions with ${P2996_CXX} (P2996_CXX)")

set(P2996_SOURCES
    wrapper
    struct_splitter
)

set_reflection_flags()

foreach(src ${P2996_SOURCES})
add_executable(${src} ${src}.cpp)
    target_compile_options(${src} PUBLIC ${REFLECTION_COMPILE_FLAGS})
    target_link_options(${src} PUBLIC ${REFLECTION_LINK_FLAGS})
    target_include_directories(${src} PUBLIC include include/kokkos/include/mdspan)
    print_ast(${src})
endforeach()

add_reflection_test(wrapper INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR})
add_common_tests(
    LAYOUT wrapper_layout.h
    ABSTRACTORS WrapperVectorLayout WrapperSpanLayout WrapperPointerLayout
    INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}
)

add_reflection_test(struct_splitter INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR})
add_common_tests(
    LAYOUT struct_splitter_layout.h
    ABSTRACTORS SplitAoS SplitSoA SplitSoAoS
    INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}
)
