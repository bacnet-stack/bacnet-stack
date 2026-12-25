/**
 * @file
 * @brief Stubs for BACnet File object functions used by
 * handler_atomic_write_file
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2026
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/basic/object/bacfile.h"

/** Control variable: set true to make bacfile_valid_instance() return true */
bool Bacfile_Valid_Instance_Result = false;

/**
 * @brief Stub: report whether the file instance is valid
 */
bool bacfile_valid_instance(uint32_t object_instance)
{
    (void)object_instance;
    return Bacfile_Valid_Instance_Result;
}

/** Control variable: set true to make bacfile_write_stream_data() succeed */
bool Bacfile_Write_Stream_Data_Result = false;

/** Control variable: value returned by bacfile_file_access_stream() */
bool Bacfile_File_Access_Stream_Result = true;

/**
 * @brief Stub: report the configured access method for the instance
 */
bool bacfile_file_access_stream(uint32_t object_instance)
{
    (void)object_instance;
    return Bacfile_File_Access_Stream_Result;
}

/**
 * @brief Stub: simulate writing stream data to a file
 */
bool bacfile_write_stream_data(BACNET_ATOMIC_WRITE_FILE_DATA *data)
{
    (void)data;
    return Bacfile_Write_Stream_Data_Result;
}

/** Control variable: set true when the stream write would fill the file */
bool Bacfile_Stream_Capacity_Exceeded_Result = false;

/**
 * @brief Stub: report whether a stream write passes the designed limit
 */
bool bacfile_stream_capacity_exceeded(
    uint32_t object_instance, int32_t position, size_t octet_count)
{
    (void)object_instance;
    (void)position;
    (void)octet_count;
    return Bacfile_Stream_Capacity_Exceeded_Result;
}

/** Control variable: set true to make bacfile_write_record_data() succeed */
bool Bacfile_Write_Record_Data_Result = false;

/**
 * @brief Stub: simulate writing record data to a file
 */
bool bacfile_write_record_data(const BACNET_ATOMIC_WRITE_FILE_DATA *data)
{
    (void)data;
    return Bacfile_Write_Record_Data_Result;
}

/** Control variables: record count reported by bacfile_record_count() */
bool Bacfile_Record_Count_Known = false;
size_t Bacfile_Record_Count_Result = 0;

/**
 * @brief Stub: report the number of records in the file
 */
bool bacfile_record_count(uint32_t object_instance, size_t *count)
{
    (void)object_instance;
    if (count) {
        *count = Bacfile_Record_Count_Result;
    }
    return Bacfile_Record_Count_Known;
}
