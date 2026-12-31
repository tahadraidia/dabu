cmake_minimum_required(VERSION 3.8)

project(dabu_cli C)

set(DABU_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

option(FUZZ "Enable AFL++ fuzzing instrumentation" OFF)

if (MSVC)
    add_compile_options(-Wall /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wuninitialized -Wconversion)
endif()

set(name "dabu_cli")

if(FUZZ)
    message(STATUS "Fuzzing enabled: using AFL++ compilers")
    set(CMAKE_C_COMPILER "afl-clang-fast")
    set(CMAKE_CXX_COMPILER "afl-clang-fast++")
    set(name "fuzz_dabu_cli")
endif()

set(src
        main.c
        "${DABU_ROOT}/thirdparty/lz4/lz4.c"
        "${DABU_ROOT}/src/dabu_lz4.c"
        "${DABU_ROOT}/src/dabu.c"
        )

add_executable(${name} ${src})

target_include_directories(${name} PRIVATE
        "${DABU_ROOT}/include"
        "${DABU_ROOT}/thirdparty/lz4"
        )
