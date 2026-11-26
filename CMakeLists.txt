cmake_minimum_required(VERSION 3.30)

project(
    mds
    LANGUAGES CXX
)

include(GoogleTest)

# Get the git remote URLs of the LLVM source tree that CMAKE_CXX_COMPILER was
# built from. Works for a clang run from its build tree (<build>/bin/clang++):
# <build>/CMakeCache.txt records the source directory, which is a git checkout.
# Sets ${out} to "" if this cannot be determined (e.g. an installed clang).
function(get_clang_git_remotes out)
    set(${out} "" PARENT_SCOPE)
    file(REAL_PATH "${CMAKE_CXX_COMPILER}" cxx_path)
    get_filename_component(build_dir "${cxx_path}" DIRECTORY)
    get_filename_component(build_dir "${build_dir}" DIRECTORY)
    if(NOT EXISTS "${build_dir}/CMakeCache.txt")
        return()
    endif()
    file(STRINGS "${build_dir}/CMakeCache.txt" src_dir REGEX "^CMAKE_HOME_DIRECTORY:")
    string(REGEX REPLACE "^[^=]*=" "" src_dir "${src_dir}")

    find_program(GIT_EXECUTABLE git)
    if(NOT GIT_EXECUTABLE OR NOT IS_DIRECTORY "${src_dir}")
        return()
    endif()
    execute_process(
        COMMAND ${GIT_EXECUTABLE} -C "${src_dir}" remote -v
        OUTPUT_VARIABLE remotes
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    set(${out} "${remotes}" PARENT_SCOPE)
endfunction()

# Set the reflection flags for the compiler in CMAKE_CXX_COMPILER, which the
# calling subdirectory sets. Sets REFLECTION_COMPILE_FLAGS and
# REFLECTION_LINK_FLAGS (and some EDG link settings) in the caller's scope.
function(set_reflection_flags)
    get_filename_component(cxx_name "${CMAKE_CXX_COMPILER}" NAME)
    get_filename_component(dir_name "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
    set(compile_flags "")
    set(link_flags "")

    if(cxx_name MATCHES "eccp|edg")
        message(STATUS "${dir_name}: EDG")
        set(compile_flags --c++26)
        # Do not add -Wl,-rpath flags to the linker command line (edg_prelink does not support them)
        set(CMAKE_SKIP_RPATH TRUE PARENT_SCOPE)
        # Do not add -Wl,--dependency-file to the edg_prelink command
        set(CMAKE_LINK_DEPENDS_USE_LINKER FALSE PARENT_SCOPE)
        # Do not add -MD -MT -MF depfile flags. They come from the top-level
        # (GNU) compiler detection and eccp does not support them.
        set(CMAKE_DEPFILE_FLAGS_CXX "" PARENT_SCOPE)
        # eccp spells -isystem as --sys_include= (e.g. for GTest's headers).
        set(CMAKE_INCLUDE_SYSTEM_FLAG_CXX "--sys_include=" PARENT_SCOPE)
    elseif(cxx_name MATCHES "^(g\\+\\+|gcc)")
        set(compile_flags -std=c++26 -freflection)
    elseif(cxx_name MATCHES "clang")
        get_clang_git_remotes(remotes)
        if(remotes MATCHES "bloomberg/clang-p2996")
            message(STATUS "${dir_name}: Clang (bloomberg/clang-p2996)")
            set(compile_flags -std=c++26 -freflection-latest -stdlib=libc++)
            set(link_flags -stdlib=libc++)
        elseif(remotes MATCHES "brevzin/llvm-project")
            message(STATUS "${dir_name}: Clang (brevzin/llvm-project)")
            set(compile_flags -std=c++29 -freflection -stdlib=libc++)
            set(link_flags -stdlib=libc++)
        else()
            message(WARNING "${dir_name}: could not identify the clang fork of '${CMAKE_CXX_COMPILER}' "
                            "(git remotes: '${remotes}'), not adding reflection flags")
        endif()
    else()
        message(WARNING "${dir_name}: unsupported compiler '${CMAKE_CXX_COMPILER}', not adding reflection flags")
    endif()

    set(REFLECTION_COMPILE_FLAGS ${compile_flags} PARENT_SCOPE)
    set(REFLECTION_LINK_FLAGS ${link_flags} PARENT_SCOPE)
endfunction()

option(AST "Generate ast/<src>_ast.cpp with clang -ast-print" OFF)

function(print_ast src)
    # The compiler ID is detected once at project() level, but subdirectories
    # override CMAKE_CXX_COMPILER, so check the compiler's name instead.
    get_filename_component(cxx_name "${CMAKE_CXX_COMPILER}" NAME)
    if(NOT AST)
        return()
    endif()
    if (NOT cxx_name MATCHES "clang")
        message(WARNING "Printing AST is not supported with ${cxx_name}")
        return()
    endif()

    # Use -ast-print to let the compiler write the printed AST into the ".cpp" file.
    # This shows how the reflection code is processed.
    # Compile options and include directories are taken from target ${src}.
    set(out ${PROJECT_SOURCE_DIR}/ast/${src}_ast.cpp)
    set(dep ${CMAKE_CURRENT_BINARY_DIR}/${src}_ast.d)
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_SOURCE_DIR}/ast
        COMMAND ${CMAKE_CXX_COMPILER}
                "$<TARGET_PROPERTY:${src},COMPILE_OPTIONS>"
                "$<LIST:TRANSFORM,$<TARGET_PROPERTY:${src},INCLUDE_DIRECTORIES>,PREPEND,-I>"
                -Xclang -ast-print -c ${CMAKE_CURRENT_SOURCE_DIR}/${src}.cpp -o ${out}
                -MD -MF ${dep} -MT ${out}
        DEPENDS ${src}.cpp
        DEPFILE ${dep}
        COMMENT "Writing AST-printed source ${src}_ast.cpp"
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
    add_custom_target(${src}_ast ALL DEPENDS ${out})
endfunction()

add_subdirectory(p4380)
add_subdirectory(p2996)

