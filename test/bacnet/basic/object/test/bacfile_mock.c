/**
 * @file
 * @brief mock file object functions
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date February 2026
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/bactext.h>
#include <bacnet/basic/object/bacfile.h>

/**
 * @brief Sets the callback function for writing stream data
 * @param callback - function pointer to the callback
 */
void bacfile_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for writing record data
 * @param callback - function pointer to the callback
 */
void bacfile_write_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, const uint8_t *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for reading record data
 * @param callback - function pointer to the callback
 */
void bacfile_read_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, uint8_t *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for reading stream data
 * @param callback - function pointer to the callback
 */
void bacfile_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for getting file size
 * @param callback - function pointer to the callback
 */
void bacfile_file_size_callback_set(size_t (*callback)(const char *))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for getting the number of records
 * @param callback - function pointer to the callback
 */
void bacfile_record_count_callback_set(size_t (*callback)(const char *))
{
    (void)callback;
}

/**
 * @brief Sets the callback function for setting file size
 * @param callback - function pointer to the callback
 */
void bacfile_file_size_set_callback_set(bool (*callback)(const char *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the device-local callback function for getting file size and
 *  existence status
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_size_callback_set(
    bool (*callback)(const char *, size_t *))
{
    (void)callback;
}

/**
 * @brief Sets the device-local callback function for file existence
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_exists_callback_set(bool (*callback)(const char *))
{
    (void)callback;
}

void bacfile_local_file_rename_callback_set(
    bool (*callback)(const char *, const char *))
{
    (void)callback;
}

void bacfile_local_file_sync_callback_set(bool (*callback)(const char *))
{
    (void)callback;
}

void bacfile_local_file_delete_callback_set(bool (*callback)(const char *))
{
    (void)callback;
}

/**
 * @brief Sets the device-local callback function for setting file size
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_size_set_callback_set(
    bool (*callback)(const char *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the device-local callback function for reading stream data
 * @param callback - function pointer to the callback
 */
void bacfile_local_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t))
{
    (void)callback;
}

/**
 * @brief Sets the device-local callback function for writing stream data
 * @param callback - function pointer to the callback
 */
void bacfile_local_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t))
{
    (void)callback;
}
