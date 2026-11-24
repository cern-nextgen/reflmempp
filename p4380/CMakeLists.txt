set(CMAKE_CXX_COMPILER ${P4380_CXX})
set(CMAKE_DEPFILE_FLAGS_CXX "")
message(STATUS "Compiling P4380 versions with ${P4380_CXX} (P4380_CXX)")

set(CMAKE_CXX_STANDARD 26)

set(P4380_SOURCES
    main
)
foreach(src ${P4380_SOURCES})
    add_executable(${src} ${src}.cpp)
    target_compile_options(${src} PUBLIC -std=c++29 -freflection -stdlib=libc++)
    target_link_options(${src} PUBLIC -stdlib=libc++)
    target_include_directories(${src} PUBLIC include include/kokkos/include/mdspan)
endforeach()

