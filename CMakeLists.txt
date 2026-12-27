cmake_minimum_required(VERSION 3.10)
project(huffman_compressor CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(huff STATIC huffman.cpp)

add_executable(huffman main.cpp)
target_link_libraries(huffman huff)

add_executable(test_huffman tests/test_huffman.cpp)
target_link_libraries(test_huffman huff)

add_executable(bench_huffman bench/bench.cpp)
target_link_libraries(bench_huffman huff)

enable_testing()
add_test(NAME huffman_tests COMMAND test_huffman)
