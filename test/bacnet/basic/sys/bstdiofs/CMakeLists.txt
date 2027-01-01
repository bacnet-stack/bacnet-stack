# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.10 FATAL_ERROR)
get_filename_component(basename ${CMAKE_CURRENT_SOURCE_DIR} NAME)

project(test_${basename}
    VERSION 1.0.0
    LANGUAGES C)

string(REGEX REPLACE
    "/test/bacnet/[a-zA-Z_/-]*$"
    "/src"
    SRC_DIR
    ${CMAKE_CURRENT_SOURCE_DIR})
string(REGEX REPLACE
    "/test/bacnet/[a-zA-Z_/-]*$"
    "/ports"
    PORTS_DIR
    ${CMAKE_CURRENT_SOURCE_DIR})
string(REGEX REPLACE
    "/test/bacnet/[a-zA-Z_/-]*$"
    "/test"
    TST_DIR
    ${CMAKE_CURRENT_SOURCE_DIR})
set(ZTST_DIR "${TST_DIR}/ztest/src")

if(WIN32)
    set(BACFILE_PORT_DIR ${PORTS_DIR}/win32)
elseif(APPLE OR CMAKE_SYSTEM_NAME STREQUAL "FreeBSD" OR
        CMAKE_SYSTEM_NAME STREQUAL "NetBSD" OR
        CMAKE_SYSTEM_NAME STREQUAL "OpenBSD")
    set(BACFILE_PORT_DIR ${PORTS_DIR}/bsd)
else()
    set(BACFILE_PORT_DIR ${PORTS_DIR}/linux)
endif()

add_compile_definitions(
    BACNET_BIG_ENDIAN=0
    CONFIG_ZTEST=1
    BACNET_STACK_DEPRECATED_DISABLE=1
    )

include_directories(
    ${SRC_DIR}
    ${BACFILE_PORT_DIR}
    ${PORTS_DIR}/posix
    ${TST_DIR}/ztest/include
    )

add_executable(${PROJECT_NAME}
    ${SRC_DIR}/bacnet/basic/sys/bstdiofs.c
    ${BACFILE_PORT_DIR}/bacfile-init.c
    ${TST_DIR}/bacnet/basic/object/test/bacfile_mock.c
    ${SRC_DIR}/bacnet/basic/sys/debug.c
    ${SRC_DIR}/bacnet/basic/sys/filename.c
    ./src/main.c
    ${ZTST_DIR}/ztest_mock.c
    ${ZTST_DIR}/ztest.c
    )
