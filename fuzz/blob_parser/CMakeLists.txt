cmake_minimum_required(VERSION 3.16)
project(dabu_blob_parser_fuzz C)

if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "use clang: -DCMAKE_C_COMPILER=clang")
endif()

set(FLAGS -g -O1 -fno-omit-frame-pointer
          -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined)

add_executable(fuzz_blob_parse fuzz_parse_blob.c ../../dabu.c ../../dabu_lz4.c ../../lib/lz4.c)
target_include_directories(fuzz_blob_parse PRIVATE ..)
target_compile_options(fuzz_blob_parse PRIVATE ${FLAGS})
target_link_options(fuzz_blob_parse PRIVATE ${FLAGS})
