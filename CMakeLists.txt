cmake_minimum_required(VERSION 3.20)

project(lockfree_mpmc_job_system VERSION 1.0.0 LANGUAGES CXX)

option(LOCKFREE_BUILD_EXAMPLES "Build example applications" ON)
option(LOCKFREE_BUILD_TESTS "Build tests" ON)
option(LOCKFREE_BUILD_BENCHMARKS "Build Google Benchmark targets" OFF)
option(LOCKFREE_FETCH_BENCHMARK "Download Google Benchmark when it is not installed" OFF)

find_package(Threads REQUIRED)

add_library(lockfree_job_system STATIC
    src/image.cpp
)
add_library(lockfree::job_system ALIAS lockfree_job_system)

target_compile_features(lockfree_job_system PUBLIC cxx_std_20)
target_include_directories(lockfree_job_system PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(lockfree_job_system PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(lockfree_job_system PRIVATE /W4 /permissive-)
else()
    target_compile_options(lockfree_job_system PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LOCKFREE_BUILD_EXAMPLES)
    add_executable(image_processor examples/image_processor.cpp)
    target_link_libraries(image_processor PRIVATE lockfree::job_system)
endif()

if(LOCKFREE_BUILD_TESTS)
    include(CTest)
    add_executable(job_system_tests tests/job_system_tests.cpp)
    target_link_libraries(job_system_tests PRIVATE lockfree::job_system)
    add_test(NAME job_system_tests COMMAND job_system_tests)
endif()

if(LOCKFREE_BUILD_BENCHMARKS)
    find_package(benchmark CONFIG QUIET)

    if(NOT benchmark_FOUND AND LOCKFREE_FETCH_BENCHMARK)
        include(FetchContent)
        set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            googlebenchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG v1.9.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(googlebenchmark)
    endif()

    if(TARGET benchmark::benchmark)
        add_executable(queue_benchmark benchmarks/queue_benchmark.cpp)
        target_link_libraries(queue_benchmark PRIVATE
            lockfree::job_system
            benchmark::benchmark_main
        )
    else()
        message(FATAL_ERROR
            "Google Benchmark was not found. Install it or configure with "
            "-DLOCKFREE_FETCH_BENCHMARK=ON")
    endif()
endif()
