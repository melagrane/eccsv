cmake_minimum_required(VERSION 4.3)
project(eccsv C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(eccsv STATIC
        include/eccsv.h
        src/eccsv.c
        tests/src/simple_csv.c
        tests/src/utils/eassert.h
        tests/src/utils/eassert.c
        tests/src/linefeed.c
        tests/src/bom.c
        tests/src/carriage_return.c
        tests/src/sq_semicolon.c
        tests/src/empty_rows.c
        tests/src/empty_cell.c
        tests/src/whitespace.c)

add_library(eccsv::eccsv ALIAS eccsv)

target_include_directories(eccsv PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

include(CTest)

if(BUILD_TESTING AND PROJECT_IS_TOP_LEVEL)
    add_subdirectory(tests)
endif()