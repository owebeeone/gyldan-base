# GoogleTest is a test dependency only; it never becomes a usage requirement
# of gyldan::base. An installed package is preferred. Downloading the pinned
# release is allowed only when GYLDAN_BASE_FETCH_GOOGLETEST is on, as the
# shared presets set it for development and CI.
set(googletest_release v1.17.0)
if(GYLDAN_BASE_FETCH_GOOGLETEST)
    include(FetchContent)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG 52eb8108c5bdec04579160ae17225d66034bd723  # v1.17.0
        SYSTEM
        FIND_PACKAGE_ARGS NAMES GTest)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
else()
    find_package(GTest REQUIRED)
endif()
if(GTest_FOUND)
    message(STATUS "GoogleTest: installed package ${GTest_VERSION} (${GTest_DIR})")
else()
    message(STATUS "GoogleTest: downloaded ${googletest_release}")
endif()
include(GoogleTest)

# Every public and detail header compiles on its own, and so does the
# platform header this build selected: one generated translation unit per
# header.
file(GLOB_RECURSE public_headers CONFIGURE_DEPENDS
    RELATIVE ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/include/*.h)
file(GLOB_RECURSE platform_headers CONFIGURE_DEPENDS
    RELATIVE ${PROJECT_SOURCE_DIR}/platforms/${gyldan_base_crc32c_platform}
    ${PROJECT_SOURCE_DIR}/platforms/${gyldan_base_crc32c_platform}/*.h)
set(header_check_sources "")
foreach(header IN LISTS public_headers platform_headers)
    string(MAKE_C_IDENTIFIER ${header} header_id)
    set(check_source ${CMAKE_CURRENT_BINARY_DIR}/header_checks/${header_id}.cpp)
    file(CONFIGURE OUTPUT ${check_source} CONTENT "#include \"${header}\"\n")
    list(APPEND header_check_sources ${check_source})
endforeach()

add_executable(gyldan_base_tests
    allocation_test.cpp
    byte_quantity_test.cpp
    bytes_test.cpp
    checksum_test.cpp
    error_test.cpp
    fixed_test.cpp
    number_test.cpp
    storage_concept_test.cpp
    translation_unit_a.cpp
    translation_unit_b.cpp
    uuid_source_test.cpp
    uuid_test.cpp
    ${header_check_sources})
target_include_directories(gyldan_base_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gyldan_base_tests PRIVATE gyldan::base GTest::gtest_main)
set_target_properties(gyldan_base_tests PROPERTIES CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(gyldan_base_tests PRIVATE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus /bigobj)
else()
    target_compile_options(gyldan_base_tests PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
endif()

gtest_discover_tests(gyldan_base_tests DISCOVERY_MODE PRE_TEST)

# Coding standard rule 6 (no preprocessor conditionals) and BASE-11 (NumberAccess
# only at representation boundaries).
add_test(NAME SourceRules.Check
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_ROOT=${PROJECT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_source_rules.cmake)

# Consumers: the installed package through find_package, and the source tree
# through add_subdirectory. Each builds and runs tests/consumer with the same
# generator, compiler and flags as this build, and without test dependencies.
if(GYLDAN_BASE_INSTALL)
    set(consumer_modes package subdirectory)
else()
    set(consumer_modes subdirectory)
endif()
foreach(mode IN LISTS consumer_modes)
    add_test(NAME Consumer.${mode}
        COMMAND ${CMAKE_COMMAND}
            -DMODE=${mode}
            -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
            -DPROJECT_BUILD_DIR=${PROJECT_BINARY_DIR}
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/consumer-${mode}
            -DCONFIG=$<CONFIG>
            "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
            "-DOSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}"
            "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DCXX_FLAGS=${CMAKE_CXX_FLAGS}"
            "-DLINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_consumer.cmake)
    set_tests_properties(Consumer.${mode} PROPERTIES TIMEOUT 900)
endforeach()
