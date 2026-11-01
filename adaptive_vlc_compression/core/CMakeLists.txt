cmake_minimum_required(VERSION 3.16)
project(lifod_core CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(lifod_core STATIC
  lifod-channel.cc
  lifod-types.cc
  lifod-codec.cc
  lifod-miner.cc
  lifod-length.cc
  lifod-experiment.cc)
target_include_directories(lifod_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(lifod_core PRIVATE -Wall -Wextra)

add_executable(lifod_bench bench/lifod_bench.cc)
target_link_libraries(lifod_bench PRIVATE lifod_core)

add_executable(lifod_tests tests/test_core.cc)
target_link_libraries(lifod_tests PRIVATE lifod_core)

enable_testing()
add_test(NAME core COMMAND lifod_tests)
