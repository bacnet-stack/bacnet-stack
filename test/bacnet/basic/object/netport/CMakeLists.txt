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
    "/test"
    TST_DIR
    ${CMAKE_CURRENT_SOURCE_DIR})
string(REGEX REPLACE
    "/test/bacnet/[a-zA-Z_/-]*$"
    "/ports"
    PORTS_DIR
    ${CMAKE_CURRENT_SOURCE_DIR})
set(ZTST_DIR "${TST_DIR}/ztest/src")

add_compile_definitions(
    BACNET_BIG_ENDIAN=0
    CONFIG_ZTEST=1
    BACDL_ALL=1
    BACNET_NETWORK_PORT_IP_DHCP_ENABLED=1
    BACNET_SECURE_CONNECT_ROUTING_TABLE=1
    BSC_CONF_HUB_FUNCTIONS_NUM=1
    BSC_CONF_HUB_CONNECTORS_NUM=1
    BACNET_SC_DIRECT_ACCEPT_URI_MAX=6
    MAX_TSM_TRANSACTIONS=0
    BSC_CONF_TX_PRE=0
    BACFILE=1
    BACNET_NETWORK_PORTS_MAX=2
    )

if(WIN32)
    set(BACFILE_PORT_DIR ${PORTS_DIR}/win32)
elseif(APPLE OR CMAKE_SYSTEM_NAME STREQUAL "FreeBSD" OR
        CMAKE_SYSTEM_NAME STREQUAL "NetBSD" OR
        CMAKE_SYSTEM_NAME STREQUAL "OpenBSD")
    set(BACFILE_PORT_DIR ${PORTS_DIR}/bsd)
else()
    set(BACFILE_PORT_DIR ${PORTS_DIR}/linux)
endif()

include_directories(
    ${SRC_DIR}
    ${BACFILE_PORT_DIR}
    ${TST_DIR}/bacnet/basic/object/test
    ${TST_DIR}/ztest/include
    )

add_executable(${PROJECT_NAME}
    # File(s) under test
    ${SRC_DIR}/bacnet/basic/object/bacfile.c
    ${SRC_DIR}/bacnet/basic/object/netport.c
    ${SRC_DIR}/bacnet/basic/object/sc_netport.c
    # Support files and stubs (pathname alphabetical)
    ${SRC_DIR}/bacnet/access_rule.c
    ${SRC_DIR}/bacnet/authentication_factor.c
    ${SRC_DIR}/bacnet/authentication_factor_format.c
    ${SRC_DIR}/bacnet/arf.c
    ${SRC_DIR}/bacnet/bacaction.c
    ${SRC_DIR}/bacnet/bacaddr.c
    ${SRC_DIR}/bacnet/bacapp.c
    ${SRC_DIR}/bacnet/bacdcode.c
    ${SRC_DIR}/bacnet/bacdest.c
    ${SRC_DIR}/bacnet/bacdevobjpropref.c
    ${SRC_DIR}/bacnet/abort.c
    ${SRC_DIR}/bacnet/bacerror.c
    ${SRC_DIR}/bacnet/reject.c
    ${SRC_DIR}/bacnet/bacint.c
    ${SRC_DIR}/bacnet/baclog.c
    ${SRC_DIR}/bacnet/bacreal.c
    ${SRC_DIR}/bacnet/bacstr.c
    ${SRC_DIR}/bacnet/bactext.c
    ${SRC_DIR}/bacnet/datetime.c
    ${SRC_DIR}/bacnet/indtext.c
    ${SRC_DIR}/bacnet/hostnport.c
    ${SRC_DIR}/bacnet/lighting.c
    ${SRC_DIR}/bacnet/proplist.c
    ${SRC_DIR}/bacnet/property.c
    ${SRC_DIR}/bacnet/shed_level.c
    ${SRC_DIR}/bacnet/timer_value.c
    ${SRC_DIR}/bacnet/timestamp.c
    ${SRC_DIR}/bacnet/wp.c
    ${SRC_DIR}/bacnet/weeklyschedule.c
    ${SRC_DIR}/bacnet/bactimevalue.c
    ${SRC_DIR}/bacnet/dailyschedule.c
    ${SRC_DIR}/bacnet/calendar_entry.c
    ${SRC_DIR}/bacnet/special_event.c
    ${SRC_DIR}/bacnet/channel_value.c
    ${SRC_DIR}/bacnet/secure_connect.c
    ${SRC_DIR}/bacnet/basic/sys/debug.c
    ${SRC_DIR}/bacnet/basic/sys/bigend.c
    ${SRC_DIR}/bacnet/basic/sys/days.c
    ${SRC_DIR}/bacnet/basic/sys/filename.c
    ${SRC_DIR}/bacnet/basic/sys/keylist.c
    ${SRC_DIR}/bacnet/datalink/bvlc.c
    ${SRC_DIR}/bacnet/datalink/bvlc6.c
    ${SRC_DIR}/bacnet/datalink/bsc/bsc-util.c
    ${SRC_DIR}/bacnet/basic/sys/bstdiofs.c
    ${BACFILE_PORT_DIR}/bacfile-init.c
    # Test and test library files
    ${TST_DIR}/bacnet/basic/object/test/device_mock.c
    ${TST_DIR}/bacnet/basic/object/test/datetime_local.c
    ${TST_DIR}/bacnet/basic/object/test/property_test.c
    ./src/main.c
    ${ZTST_DIR}/ztest_mock.c
    ${ZTST_DIR}/ztest.c
    )

# Protocol revisions 17 through 23 report a BACnet/SC port with the
# proprietary type PORT_TYPE_BSC_INTERIM. Run the same tests for that range.
get_target_property(TEST_NETPORT_SOURCES ${PROJECT_NAME} SOURCES)
add_executable(${PROJECT_NAME}_interim ${TEST_NETPORT_SOURCES})
target_compile_definitions(${PROJECT_NAME}_interim PRIVATE
    BACNET_PROTOCOL_REVISION=20
    )
add_test(NAME build_${basename}_interim
    COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}" --config $<CONFIG>
            --target ${PROJECT_NAME}_interim)
add_test(NAME test_${basename}_interim
    COMMAND $<TARGET_FILE:${PROJECT_NAME}_interim>)
set_tests_properties(test_${basename}_interim PROPERTIES
    FIXTURES_REQUIRED fixture_${basename}_interim)
set_tests_properties(build_${basename}_interim PROPERTIES
    FIXTURES_SETUP fixture_${basename}_interim)
