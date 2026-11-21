# Source rules checked mechanically. Run as:
#   cmake -DSOURCE_ROOT=<repository> -P check_source_rules.cmake
#
# - No preprocessor conditionals in project code (C++ coding standard rule 6).
# - NumberAccess, the one way to a typed number's representation (BASE-11), is
#   named only in the headers at a representation boundary and in tests.
cmake_minimum_required(VERSION 3.25)

if(NOT SOURCE_ROOT)
    message(FATAL_ERROR "SOURCE_ROOT is not set")
endif()

file(GLOB_RECURSE sources LIST_DIRECTORIES false
    ${SOURCE_ROOT}/include/*.h
    ${SOURCE_ROOT}/include/*.hpp
    ${SOURCE_ROOT}/platforms/*.h
    ${SOURCE_ROOT}/tests/*.h
    ${SOURCE_ROOT}/tests/*.cpp)
list(LENGTH sources source_count)
if(source_count EQUAL 0)
    message(FATAL_ERROR "no sources found under ${SOURCE_ROOT}: the check would pass vacuously")
endif()

# The headers that pack a typed number into bytes, make one back, or define
# the machinery.
set(number_access_boundaries
    include/gyldan/base/number.h
    include/gyldan/base/byte_quantity.h
    include/gyldan/base/byte_codec.h
    include/gyldan/base/crc32c.h)

set(violations "")
foreach(source IN LISTS sources)
    file(STRINGS ${source} lines
        REGEX "^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|elifdef|elifndef|else|endif)([^A-Za-z0-9_]|$)")
    foreach(line IN LISTS lines)
        list(APPEND violations "${source}: preprocessor conditional: ${line}")
    endforeach()

    file(RELATIVE_PATH relative ${SOURCE_ROOT} ${source})
    if(relative MATCHES "^(include|platforms)/" AND NOT relative IN_LIST number_access_boundaries)
        file(STRINGS ${source} access_lines REGEX "NumberAccess")
        foreach(line IN LISTS access_lines)
            list(APPEND violations "${source}: NumberAccess outside a representation boundary: ${line}")
        endforeach()
    endif()
endforeach()

if(violations)
    list(JOIN violations "\n" report)
    message(FATAL_ERROR "source rules broken:\n${report}")
endif()
message(STATUS "checked ${source_count} sources: no preprocessor conditionals; NumberAccess only at boundaries")
