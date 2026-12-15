cmake_minimum_required(VERSION 3.20)

project(lockfree_mpmc_job_system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
option(LOCKFREE_BUILD_TESTS "Build tests" ON)

add_executable(image_processor
    app/image_processor.cpp
    app/image_io.cpp
)
target_include_directories(image_processor PRIVATE include)
target_link_libraries(image_processor PRIVATE Threads::Threads)

if(LOCKFREE_BUILD_TESTS)
    enable_testing()

    add_executable(job_system_tests
        tests/job_system_tests.cpp
    )
    target_include_directories(job_system_tests PRIVATE include)
    target_link_libraries(job_system_tests PRIVATE Threads::Threads)

    add_test(NAME job_system_tests COMMAND job_system_tests)
endif()
