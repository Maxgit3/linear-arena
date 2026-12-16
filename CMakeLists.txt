cmake_minimum_required(VERSION 3.20)
project(LinearArena VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(fast_ds INTERFACE)
target_include_directories(fast_ds INTERFACE include)

if(MSVC)
    target_compile_options(fast_ds INTERFACE /W4)
else()
    target_compile_options(fast_ds INTERFACE -Wall -Wextra -Wpedantic)
endif()

include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    googlebenchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG        v1.9.0
)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest googlebenchmark)

# --- Unit Tests Target ---
enable_testing()
add_executable(run_tests tests/arena_test.cpp)
target_link_libraries(run_tests PRIVATE fast_ds GTest::gtest_main)

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT MSVC)
    target_compile_options(run_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(run_tests PRIVATE -fsanitize=address,undefined)
endif()

include(GoogleTest)
gtest_discover_tests(run_tests)

# --- Benchmarks Target ---
add_executable(run_benchmarks benchmarks/arena_benchmark.cpp)
target_link_libraries(run_benchmarks PRIVATE fast_ds benchmark::benchmark_main)

if(NOT MSVC)
    target_compile_options(run_benchmarks PRIVATE -O3 -march=native)
endif()
