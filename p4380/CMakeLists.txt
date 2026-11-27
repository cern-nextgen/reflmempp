set(CMAKE_CXX_COMPILER ${P4380_CXX})
set(CMAKE_DEPFILE_FLAGS_CXX "")
message(STATUS "Compiling P4380 versions with ${P4380_CXX} (P4380_CXX)")

set(P4380_SOURCES
    p4380
)

set_reflection_flags()

foreach(src ${P4380_SOURCES})
    add_executable(${src} ${src}.cpp)
    target_compile_options(${src} PUBLIC ${REFLECTION_COMPILE_FLAGS})
    target_link_options(${src} PUBLIC ${REFLECTION_LINK_FLAGS})
    target_include_directories(${src} PUBLIC include include/kokkos/include/mdspan)

    print_ast(${src})
endforeach()
 

set(P4380_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/include/kokkos/include/mdspan)
add_reflection_test(p4380 INCLUDE_DIRECTORIES ${P4380_TEST_INCLUDES})
add_common_tests(
    LAYOUT p4380_layout.h
    ABSTRACTORS P4380Layout
    INCLUDE_DIRECTORIES ${P4380_TEST_INCLUDES}
)
