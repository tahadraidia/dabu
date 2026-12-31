cmake_minimum_required(VERSION 3.16)
project(dabu_manifest_parser_fuzz C)

if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "use clang: -DCMAKE_C_COMPILER=clang")
endif()

if(WIN32)
    # Default to RelWithDebInfo for single-config generators (Ninja, NMake)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
    endif()

    # Use static Release CRT (/MT) to match Clang's ASan/libFuzzer runtimes
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

set(FLAGS
	-g
	-O1
	-fno-omit-frame-pointer
        -fsanitize=fuzzer,address,undefined
	-fno-sanitize-recover=undefined
	)

add_executable(fuzz_manifest_parse
	fuzz_parse_manifest.c
	../../src/dabu.c
	../../src/dabu_lz4.c
	../../thirdparty/lz4/lz4.c
	)

target_include_directories(fuzz_manifest_parse
	PRIVATE
	..
	../../include
	../../thirdparty/lz4
	)

target_compile_options(fuzz_manifest_parse PRIVATE ${FLAGS})
target_link_options(fuzz_manifest_parse PRIVATE ${FLAGS})
