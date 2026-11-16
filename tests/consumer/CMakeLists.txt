# A minimal consumer of gyldan::base, built by tests/check_consumer.cmake
# through the installed package or through add_subdirectory.
cmake_minimum_required(VERSION 3.25)

project(gyldan-base-consumer LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(GYLDAN_BASE_CONSUMER_MODE "package" CACHE STRING "How to obtain gyldan-base: package or subdirectory")

if(GYLDAN_BASE_CONSUMER_MODE STREQUAL "package")
    find_package(gyldan-base 0.1 CONFIG REQUIRED)
    if(GYLDAN_BASE_EXPECTED_PREFIX)
        cmake_path(IS_PREFIX GYLDAN_BASE_EXPECTED_PREFIX "${gyldan-base_DIR}" NORMALIZE found_in_prefix)
        if(NOT found_in_prefix)
            message(FATAL_ERROR "found gyldan-base at ${gyldan-base_DIR}, not under ${GYLDAN_BASE_EXPECTED_PREFIX}")
        endif()
    endif()
elseif(GYLDAN_BASE_CONSUMER_MODE STREQUAL "subdirectory")
    add_subdirectory(${GYLDAN_BASE_SOURCE_DIR} gyldan-base)
else()
    message(FATAL_ERROR "unknown GYLDAN_BASE_CONSUMER_MODE: ${GYLDAN_BASE_CONSUMER_MODE}")
endif()

# A consumer receives the library and nothing of its tests.
foreach(test_target gtest gtest_main GTest::gtest GTest::gtest_main gyldan_base_tests)
    if(TARGET ${test_target})
        message(FATAL_ERROR "test target ${test_target} reached the consumer")
    endif()
endforeach()
if(EXISTS ${CMAKE_BINARY_DIR}/_deps/googletest-src)
    message(FATAL_ERROR "GoogleTest was downloaded for a consumer")
endif()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE gyldan::base)

enable_testing()
add_test(NAME consumer COMMAND consumer)
