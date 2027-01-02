/**
 * @file
 * @author Steve Karg
 * @date 2005
 * @brief API for a basic BACnet File Object implementation.
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_BASIC_OBJECT_FILE_H
#define BACNET_BASIC_OBJECT_FILE_H
#include <stdbool.h>
#include <stdint.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacint.h"
#include "bacnet/datetime.h"
#include "bacnet/apdu.h"
#include "bacnet/arf.h"
#include "bacnet/awf.h"
#include "bacnet/rp.h"
#include "bacnet/wp.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
void BACfile_Property_Lists(
    const int32_t **pRequired,
    const int32_t **pOptional,
    const int32_t **pProprietary);
BACNET_STACK_EXPORT
void BACfile_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties);

BACNET_STACK_EXPORT
bool bacfile_object_name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name);
BACNET_STACK_EXPORT
bool bacfile_object_name_set(uint32_t object_instance, const char *new_name);
BACNET_STACK_EXPORT
bool bacfile_object_name_duplicate(
    uint32_t object_instance, const char *new_name);
BACNET_STACK_EXPORT
const char *bacfile_name_ansi(uint32_t object_instance);

BACNET_STACK_EXPORT
const char *bacfile_description(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_description_set(
    uint32_t object_instance, const char *new_description);
BACNET_STACK_EXPORT
bool bacfile_description_duplicate(
    uint32_t object_instance, const char *new_description);

BACNET_STACK_EXPORT
bool bacfile_valid_instance(uint32_t object_instance);
BACNET_STACK_EXPORT
unsigned bacfile_count(void);
BACNET_STACK_EXPORT
uint32_t bacfile_index_to_instance(unsigned find_index);
BACNET_STACK_EXPORT
unsigned bacfile_instance_to_index(uint32_t instance);

BACNET_STACK_EXPORT
const char *bacfile_file_type(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_file_type_set(uint32_t object_instance, const char *mime_type);

BACNET_STACK_EXPORT
bool bacfile_archive(uint32_t instance);
BACNET_STACK_EXPORT
bool bacfile_archive_set(uint32_t instance, bool status);

BACNET_STACK_EXPORT
bool bacfile_read_only(uint32_t instance);
BACNET_STACK_EXPORT
bool bacfile_read_only_set(uint32_t object_instance, bool read_only);

BACNET_STACK_EXPORT
bool bacfile_file_access_stream(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_file_access_stream_set(uint32_t object_instance, bool access);

BACNET_STACK_EXPORT
BACNET_UNSIGNED_INTEGER bacfile_file_size(uint32_t instance);
BACNET_STACK_EXPORT
bool bacfile_file_size_set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER file_size);
BACNET_STACK_EXPORT
bool bacfile_capacity_set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER capacity);
BACNET_STACK_EXPORT
BACNET_UNSIGNED_INTEGER bacfile_capacity(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_stream_capacity_exceeded(
    uint32_t object_instance, int32_t position, size_t octet_count);

/* this is one way to match up the invoke ID with */
/* the file ID from the AtomicReadFile request. */
/* Another way would be to store the */
/* invokeID and file instance in a list or table */
/* when the request was sent */
BACNET_STACK_EXPORT
uint32_t bacfile_instance_from_tsm(uint8_t invokeID);

/* handler ACK helper */
BACNET_STACK_EXPORT
bool bacfile_read_stream_data(BACNET_ATOMIC_READ_FILE_DATA *data);
BACNET_STACK_EXPORT
bool bacfile_read_ack_stream_data(
    uint32_t instance, const BACNET_ATOMIC_READ_FILE_DATA *data);
BACNET_STACK_EXPORT
bool bacfile_write_stream_data(BACNET_ATOMIC_WRITE_FILE_DATA *data);
BACNET_STACK_EXPORT
bool bacfile_read_record_data(BACNET_ATOMIC_READ_FILE_DATA *data);
BACNET_STACK_EXPORT
bool bacfile_read_ack_record_data(
    uint32_t instance, const BACNET_ATOMIC_READ_FILE_DATA *data);
BACNET_STACK_EXPORT
bool bacfile_write_record_data(const BACNET_ATOMIC_WRITE_FILE_DATA *data);

/* handling for read property service */
BACNET_STACK_EXPORT
int bacfile_read_property(BACNET_READ_PROPERTY_DATA *rpdata);

/* handling for write property service */
BACNET_STACK_EXPORT
bool bacfile_write_property(BACNET_WRITE_PROPERTY_DATA *wp_data);

/* The pathname is the local file system path of the file data.
   It is not a BACnet property: only the application can set it using this
   API, and BACnet services cannot read or change it.
   The Description property is a separate string with its own API. */
BACNET_STACK_EXPORT
const char *bacfile_pathname(uint32_t instance);
BACNET_STACK_EXPORT
bool bacfile_pathname_set(uint32_t instance, const char *pathname);
BACNET_STACK_EXPORT
void bacfile_data_changed_callback_set(
    void (*callback)(uint32_t object_instance));
BACNET_STACK_EXPORT
uint32_t bacfile_pathname_instance(const char *pathname);

BACNET_STACK_EXPORT
uint32_t
bacfile_read(uint32_t object_instance, uint8_t *buffer, uint32_t buffer_size);
BACNET_STACK_EXPORT
uint32_t bacfile_read_offset(
    uint32_t object_instance,
    int32_t offset,
    uint8_t *buffer,
    uint32_t buffer_size);
BACNET_STACK_EXPORT
uint32_t bacfile_write(
    uint32_t object_instance, const uint8_t *buffer, uint32_t buffer_size);
BACNET_STACK_EXPORT
uint32_t bacfile_write_offset(
    uint32_t object_instance,
    int32_t offset,
    const uint8_t *buffer,
    uint32_t buffer_size);

/* device-local file backend helpers for non-BACnet files (e.g. private keys) */
BACNET_STACK_EXPORT
bool bacfile_pathname_file_size(
    const char *pathname, BACNET_UNSIGNED_INTEGER *file_size);
BACNET_STACK_EXPORT
bool bacfile_pathname_file_exists(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_pathname_file_delete(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_pathname_file_sync(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_pathname_file_rename(
    const char *pathname, const char *new_pathname);
BACNET_STACK_EXPORT
bool bacfile_pathname_file_size_set(
    const char *pathname, BACNET_UNSIGNED_INTEGER file_size);
BACNET_STACK_EXPORT
uint32_t bacfile_pathname_read(
    const char *pathname, uint8_t *buffer, uint32_t buffer_size);
BACNET_STACK_EXPORT
uint32_t bacfile_pathname_write(
    const char *pathname, const uint8_t *buffer, uint32_t buffer_size);
BACNET_STACK_EXPORT
void bacfile_local_file_size_callback_set(
    bool (*callback)(const char *, size_t *));
BACNET_STACK_EXPORT
void bacfile_local_file_exists_callback_set(bool (*callback)(const char *));
BACNET_STACK_EXPORT
void bacfile_local_file_delete_callback_set(bool (*callback)(const char *));
BACNET_STACK_EXPORT
void bacfile_local_file_sync_callback_set(bool (*callback)(const char *));
BACNET_STACK_EXPORT
void bacfile_local_file_rename_callback_set(
    bool (*callback)(const char *, const char *));
BACNET_STACK_EXPORT
void bacfile_local_file_size_set_callback_set(
    bool (*callback)(const char *, size_t));
BACNET_STACK_EXPORT
void bacfile_local_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t));
BACNET_STACK_EXPORT
void bacfile_local_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t));

BACNET_STACK_EXPORT
void bacfile_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t));
BACNET_STACK_EXPORT
void bacfile_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t));
BACNET_STACK_EXPORT
void bacfile_write_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, const uint8_t *, size_t));
BACNET_STACK_EXPORT
void bacfile_read_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, uint8_t *, size_t));
BACNET_STACK_EXPORT
void bacfile_file_size_callback_set(size_t (*callback)(const char *));
BACNET_STACK_EXPORT
void bacfile_record_count_callback_set(size_t (*callback)(const char *));
BACNET_STACK_EXPORT
bool bacfile_record_count(uint32_t object_instance, size_t *count);
BACNET_STACK_EXPORT
void bacfile_file_size_set_callback_set(bool (*callback)(const char *, size_t));
BACNET_STACK_EXPORT
bool bacfile_file_size_set_callback(const char *pathname, size_t file_size);

BACNET_STACK_EXPORT
void *bacfile_create_context_get(uint32_t object_instance);
BACNET_STACK_EXPORT
void bacfile_create_context_set(uint32_t object_instance, void *context);

BACNET_STACK_EXPORT
void *bacfile_context_get(uint32_t object_instance);
BACNET_STACK_EXPORT
void bacfile_context_set(uint32_t object_instance, void *context);

BACNET_STACK_EXPORT
uint32_t bacfile_create(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_delete(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_delete_locked(uint32_t object_instance);
BACNET_STACK_EXPORT
bool bacfile_delete_locked_set(uint32_t object_instance, bool locked);
BACNET_STACK_EXPORT
void bacfile_cleanup(void);
BACNET_STACK_EXPORT
void bacfile_init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
