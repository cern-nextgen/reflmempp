cmake_minimum_required(VERSION 3.30)

project(
    mds
    LANGUAGES CXX
)

include(GoogleTest)

add_subdirectory(manual)
add_subdirectory(p4380)
add_subdirectory(p2996)

