cmake_minimum_required(VERSION 3.8)

project(dabu_cli C)

set(DABU_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

option(FUZZ "Enable AFL++ fuzzing instrumentation" OFF)

set(name "dabu_cli")

if(FUZZ)
    message(STATUS "Fuzzing enabled: using AFL++ compilers")
    set(CMAKE_C_COMPILER "afl-clang-fast")
    set(CMAKE_CXX_COMPILER "afl-clang-fast++")
    set(name "fuzz_dabu_cli")
endif()

add_library(lz4 STATIC
    "${DABU_ROOT}/thirdparty/lz4/lz4.c"
    )

target_compile_options(lz4 PRIVATE -w)

target_include_directories(lz4 SYSTEM PUBLIC
    "${DABU_ROOT}/thirdparty/lz4"
    )

add_executable(${name}
    main.c
    "${DABU_ROOT}/src/dabu_lz4.c"
    "${DABU_ROOT}/src/dabu.c"
    )

target_include_directories(${name} PRIVATE
    "${DABU_ROOT}/include"
    )

target_link_libraries(${name} PRIVATE lz4)

if(MSVC)
    target_compile_options(${name} PRIVATE /Wall)
else()
    target_compile_options(${name} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wuninitialized
        -Wconversion
        -Wunused-variable
        -Wunused-macros
        -Werror
    )
endif()
