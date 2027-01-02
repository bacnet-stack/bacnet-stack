# SPDX-License-Identifier: MIT

cmake_minimum_required(VERSION 3.10 FATAL_ERROR)
# set the project name
project(Unit_Tests)

option(BACNET_STACK_DEPRECATED_DISABLE "Disable deprecation compile warnings" ON)

if(BACNET_STACK_DEPRECATED_DISABLE)
  add_definitions(-DBACNET_STACK_DEPRECATED_DISABLE)
endif()

# In tests allow newer C standard than in the library.
set(CMAKE_C_STANDARD 99)

# Set the compiler options
if (CMAKE_C_COMPILER_ID MATCHES "Clang" OR CMAKE_C_COMPILER_ID MATCHES "AppleClang" OR CMAKE_C_COMPILER_ID MATCHES "GNU")
    add_compile_options(-g -O0 -fprofile-arcs -ftest-coverage)
    # treat warnings as errors to enforce clean code
    add_compile_options(-Werror)
    # enable all relevant warnings that find bugs
    add_compile_options(-Wall -Wextra -pedantic)
    add_compile_options(-Wfloat-equal -Wconversion)
    add_compile_options(-Wfloat-conversion -Wdouble-promotion)
    add_compile_options(-Wredundant-decls -Wmissing-declarations)
    add_compile_options(-Wswitch-default)
    add_compile_options(-Wunused-variable)
    add_compile_options(-Wcast-qual)
    add_compile_options(-Wwrite-strings)
    # don't warn about conversion, sign, compares, long long and attributes
    # since they are common in embedded
    add_compile_options(-Wno-sign-conversion -Wno-conversion)
    add_compile_options(-Wno-sign-compare)
    add_compile_options(-Wno-implicit-fallthrough)
    # unit test stubs often missing prototypes and declarations
    add_compile_options(-Wno-missing-prototypes)
    add_compile_options(-Wno-missing-declarations)
    # common practice to initialize all local variables to zero or NULL
    # even if they are not used before being set to something else.
    add_compile_options(-Wno-unused-but-set-variable)
    if (CMAKE_C_COMPILER_ID MATCHES "Clang" OR CMAKE_C_COMPILER_ID MATCHES "AppleClang")
      # Just noise from clang
      add_compile_options(-Wno-gnu-zero-variadic-macro-arguments)
      # don't warn about discard qualifiers often used for initializing C strings.
      add_compile_options(-Wno-ignored-qualifiers)
      add_compile_options(-Wno-incompatible-pointer-types-discards-qualifiers)
    endif()
    if (CMAKE_C_COMPILER_ID MATCHES "GNU")
      # don't warn about discarded qualifiers often used for initializing C strings.
      add_compile_options(-Wno-discarded-qualifiers)
    endif()

    # Should be fixed in the future
    #add_compile_options(-Wno-cast-qual)
    #add_compile_options(-Wno-unused-but-set-variable)

    # some consistent defines used for all builds - avoids inconsistent error
    add_compile_definitions(
      BACNET_BIG_ENDIAN=0
      PRINT_ENABLED=1
      BACAPP_PRINT_ENABLED=1
    )

    add_link_options(-fprofile-arcs -ftest-coverage)
endif()

# Create the lcov target. Run result tests with 'make lcov'
add_custom_target(lcov
    COMMAND mkdir -p lcoverage
    )
add_custom_command(TARGET lcov POST_BUILD
    COMMAND echo "=================== LCOV ===================="
    COMMAND echo "-- Passing lcov tool under code coverage"
    COMMAND lcov --capture --directory ../ --output-file lcoverage/main_coverage.info
    COMMAND echo "-- Generating HTML output files"
    COMMAND genhtml lcoverage/main_coverage.info --output-directory lcoverage
    )

#
# add tests
#

list(APPEND testdirs
  # unit/bacnet/bacerror
  unit/bacnet/bits
  )

list(APPEND testdirs
  bacnet/abort
  bacnet/access_rule
  bacnet/alarm_ack
  bacnet/arf
  bacnet/authentication_factor_format
  bacnet/awf
  bacnet/bacaddr
  bacnet/bacapp
  bacnet/bacaudit
  bacnet/bacaction
  bacnet/bacdcode
  bacnet/bacdevobjpropref
  bacnet/bacdest
  bacnet/bacerror
  bacnet/bacint
  bacnet/baclog
  bacnet/bacpropstates
  bacnet/bacreal
  bacnet/bacstr
  bacnet/bactext
  bacnet/bactimevalue
  bacnet/calendar_entry
  bacnet/channel_value
  bacnet/cov
  bacnet/create_object
  bacnet/dailyschedule
  bacnet/datetime
  bacnet/dcc
  bacnet/delete_object
  bacnet/event
  bacnet/getalarm
  bacnet/getevent
  bacnet/hostnport
  bacnet/iam
  bacnet/ihave
  bacnet/indtext
  bacnet/lighting
  bacnet/list_element
  bacnet/lso
  bacnet/memcopy
  bacnet/npdu
  bacnet/property
  bacnet/ptransfer
  bacnet/rd
  bacnet/readrange
  bacnet/reject
  bacnet/rp
  bacnet/rpm
  bacnet/secure_connect
  bacnet/specialevent
  bacnet/shed_level
  bacnet/timer_value
  bacnet/timestamp
  bacnet/timesync
  bacnet/weeklyschedule
  bacnet/whoami
  bacnet/whohas
  bacnet/whois
  bacnet/wp
  bacnet/wpm
  bacnet/write_group
  bacnet/youare
  )

# bacnet/basic/*
list(APPEND testdirs
  bacnet/basic/binding/address
  bacnet/basic/client/bac-rw
  bacnet/basic/bbmd
  bacnet/basic/bbmd6
  bacnet/basic/bzll
  bacnet/basic/datetime/datetime_mstimer
  bacnet/basic/npdu/h_npdu
  # basic/object
  bacnet/basic/object/acc
  bacnet/basic/object/access_credential
  bacnet/basic/object/access_door
  bacnet/basic/object/access_point
  bacnet/basic/object/access_rights
  bacnet/basic/object/access_user
  bacnet/basic/object/access_zone
  bacnet/basic/object/ai
  bacnet/basic/object/alert_enrollment
  bacnet/basic/object/ao
  bacnet/basic/object/av
  bacnet/basic/object/averaging
  bacnet/basic/object/auditlog
  bacnet/basic/object/bacfile
  bacnet/basic/object/bi
  bacnet/basic/object/bitstring_value
  bacnet/basic/object/blo
  bacnet/basic/object/bo
  bacnet/basic/object/bv
  bacnet/basic/object/channel
  bacnet/basic/object/calendar
  bacnet/basic/object/color_object
  bacnet/basic/object/color_temperature
  bacnet/basic/object/command
  bacnet/basic/object/credential_data_input
  bacnet/basic/object/csv
  bacnet/basic/object/device
  bacnet/basic/object/gw_device
  bacnet/basic/object/iv
  bacnet/basic/object/lc
  bacnet/basic/object/lo
  bacnet/basic/object/loop
  bacnet/basic/object/lsp
  bacnet/basic/object/lsz
  bacnet/basic/object/ms-input
  bacnet/basic/object/mso
  bacnet/basic/object/msv
  bacnet/basic/object/netport
  bacnet/basic/object/program
  bacnet/basic/object/nc
  bacnet/basic/object/objects
  bacnet/basic/object/osv
  bacnet/basic/object/piv
  bacnet/basic/object/schedule
  bacnet/basic/object/structured_view
  bacnet/basic/object/time_value
  bacnet/basic/object/timer
  bacnet/basic/object/trendlog
  # basic/program
  bacnet/basic/program/ubasic
  # basic/service
  bacnet/basic/service/h_apdu
  bacnet/basic/service/h_arf
  bacnet/basic/service/h_awf
  bacnet/basic/service/h_cov
  bacnet/basic/service/h_dcc
  bacnet/basic/service/h_gas_a
  bacnet/basic/service/h_pt
  bacnet/basic/service/h_rpm
  bacnet/basic/service/h_rpm_a
  bacnet/basic/service/h_rr
  bacnet/basic/service/h_wp
  bacnet/basic/service/s_getevent
  bacnet/basic/service/s_pt
  # basic/server
  bacnet/basic/server/bacnet_device
  # basic/sys
  bacnet/basic/sys/bramfs
  bacnet/basic/sys/bsramfs
  bacnet/basic/sys/cJSON
  bacnet/basic/sys/color_rgb
  bacnet/basic/sys/days
  bacnet/basic/sys/dst
  bacnet/basic/sys/lighting_command
  bacnet/basic/sys/fifo
  bacnet/basic/sys/filename
  bacnet/basic/sys/keylist
  bacnet/basic/sys/linear
  bacnet/basic/sys/mstimer
  bacnet/basic/sys/ringbuf
  bacnet/basic/sys/state_name
  bacnet/basic/sys/sbuf
  )

# bacnet/datalink/*
list(APPEND testdirs
  bacnet/datalink/automac
  bacnet/datalink/cobs
  bacnet/datalink/crc
  bacnet/datalink/bvlc
  bacnet/datalink/mstp
  bacnet/datalink/dlmstp
  bacnet/datalink/bvlc-sc
  )

if(BACDL_BSC)
message(STATUS "Added BACnet/SC websocket dependent tests")
list(APPEND testdirs
  bacnet/datalink/bsc-datalink
  bacnet/datalink/bsc-node
  bacnet/datalink/bsc-socket
  bacnet/datalink/hub-sc
  bacnet/datalink/websockets
)
endif()

# ports tests
if(ZEPHYR_BASE)
  message(FATAL_ERROR "ZEPHYR_BASE env variable defined.")
elseif(${CMAKE_SYSTEM_NAME} STREQUAL "Linux")
  message(STATUS "Added ports specific tests for linux")

  list(APPEND testdirs
  apps/router
  ports/linux/bsc_event
  ports/linux/bip_interface
  ports/linux/bip_subnet
  ports/linux/dlmstp_linux
  bacnet/basic/sys/bstdiofs
  ports/bip_broadcast_port
  )

elseif(WIN32)
  message(STATUS "Added ports specific tests for win32")

  list(APPEND testdirs
  ports/win32/bacfile_init
  ports/win32/bsc_event
  ports/bip_broadcast_port
  )

elseif(APPLE)
  message(STATUS "Added ports specific tests for APPLE")
  list(APPEND testdirs
  ports/bsd/bsc_event
  bacnet/basic/sys/bstdiofs
  ports/bip_broadcast_port
  )
endif()

include(CTest)
foreach(testdir IN ITEMS ${testdirs})
  get_filename_component(basename ${testdir} NAME)
  add_subdirectory(${testdir})
  add_test(build_${basename}
    "${CMAKE_COMMAND}"
    --build "${CMAKE_BINARY_DIR}"
    --config "$<CONFIG>"
    --target test_${basename}
    )
  add_test(test_${basename} ${testdir}/test_${basename})
  set_tests_properties(test_${basename}  PROPERTIES FIXTURES_REQUIRED fixture_${basename})
  set_tests_properties(build_${basename} PROPERTIES FIXTURES_SETUP    fixture_${basename})
endforeach()

# Optional tests that run the built demo apps on the loopback interface.
# They are off by default because the apps must be built first.
# See integration/README.md.
option(BACNET_TEST_INTEGRATION "run the demo apps integration tests" OFF)
set(BACNET_APPS_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../bin" CACHE PATH
  "directory with the built demo apps for the integration tests")
if(BACNET_TEST_INTEGRATION)
  find_program(PYTHON3_EXECUTABLE NAMES python3 python)
  if(PYTHON3_EXECUTABLE)
    add_test(NAME integration_apps
      COMMAND ${PYTHON3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/integration/test_apps.py
        --bin-dir ${BACNET_APPS_BIN_DIR})
    set_tests_properties(integration_apps PROPERTIES
      LABELS integration
      TIMEOUT 600
      SKIP_RETURN_CODE 77)
  else()
    message(STATUS "BACNET: Python 3 not found: no integration tests")
  endif()
endif()

# Optional BACpicker (ANSI/ASHRAE 135.1) conformance test of the bacserv demo
# server. It is off by default because it needs the built apps and BACpicker.
# See compliance/README.md.
option(BACNET_TEST_COMPLIANCE "run the BACpicker conformance test" OFF)
option(BACNET_TEST_COMPLIANCE_INSTALL
  "install BACpicker with pip into a virtual environment (needs network)" OFF)
set(BACNET_BACPICKER_VENV "${CMAKE_BINARY_DIR}/bacpicker-venv" CACHE PATH
  "virtual environment with BACpicker for the conformance test")
if(BACNET_TEST_COMPLIANCE)
  find_program(PYTHON3_EXECUTABLE NAMES python3 python)
  if(PYTHON3_EXECUTABLE)
    set(bacpicker_install)
    if(BACNET_TEST_COMPLIANCE_INSTALL)
      set(bacpicker_install --install)
    endif()
    add_test(NAME compliance_bacpicker
      COMMAND ${PYTHON3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/compliance/run_bacpicker.py
        --bin-dir ${BACNET_APPS_BIN_DIR}
        --venv ${BACNET_BACPICKER_VENV}
        --report-dir ${CMAKE_BINARY_DIR}/bacpicker-reports
        ${bacpicker_install})
    set_tests_properties(compliance_bacpicker PROPERTIES
      LABELS compliance
      TIMEOUT 1800
      SKIP_RETURN_CODE 77)
  else()
    message(STATUS "BACNET: Python 3 not found: no compliance tests")
  endif()
endif()

message(STATUS "BACNET: using cmake:....................\"${CMAKE_VERSION}\"")
message(STATUS "BACNET: CMAKE_C_COMPILER_ID:............\"${CMAKE_C_COMPILER_ID}\"")
message(STATUS "BACNET: CMAKE_C_COMPILER_VERSION:.......\"${CMAKE_C_COMPILER_VERSION}\"")
message(STATUS "BACNET: CMAKE_CXX_COMPILER_ID:..........\"${CMAKE_CXX_COMPILER_ID}\"")
message(STATUS "BACNET: CMAKE_CXX_COMPILER_VERSION:.....\"${CMAKE_CXX_COMPILER_VERSION}\"")
message(STATUS "BACNET: CMAKE_INSTALL_PREFIX:...........\"${CMAKE_INSTALL_PREFIX}\"")
