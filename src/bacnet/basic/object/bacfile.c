/**
 * @file
 * @author Steve Karg
 * @date 2005
 * @brief A basic BACnet File Object implementation.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacapp.h"
#include "bacnet/bacdcode.h"
#include "bacnet/bacstr.h"
#include "bacnet/datetime.h"
#include "bacnet/npdu.h"
#include "bacnet/apdu.h"
#include "bacnet/arf.h"
#include "bacnet/awf.h"
#include "bacnet/rp.h"
#include "bacnet/wp.h"
#include "bacnet/datalink/datalink.h"
#include "bacnet/basic/binding/address.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/compare.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/basic/tsm/tsm.h"
/* BACnet Stack Objects */
#include "bacnet/basic/object/device.h"

struct object_data {
    BACNET_CHARACTER_CSTRING Object_Name;
    BACNET_CHARACTER_CSTRING Description;
    /* Local file system path of the file data. It is not a BACnet property
       and is only set by the application using bacfile_pathname_set() */
    BACNET_CHARACTER_CSTRING Pathname;
    BACNET_CHARACTER_CSTRING File_Type;
    void *Context;
    BACNET_DATE_TIME Modification_Date;
    bool File_Access_Stream : 1;
    bool Read_Only : 1;
    bool Archive : 1;
    bool Delete_Locked : 1;
    /* 0 means the file has no designed size limit. */
    BACNET_UNSIGNED_INTEGER Capacity;
};
/* Key List for storing the object data sorted by instance number  */
static OS_Keylist Object_Lists[MAX_NUM_DEVICES];
#ifdef BAC_ROUTING
#define Object_List (Object_Lists[Routed_Device_Object_Index()])
#else
#define Object_List (Object_Lists[0])
#endif
/* common object type */
static const BACNET_OBJECT_TYPE Object_Type = OBJECT_FILE;
/* These three arrays are used by the ReadPropertyMultiple handler */
static const int32_t Properties_Required[] = {
    /* unordered list of required properties */
    PROP_OBJECT_IDENTIFIER,
    PROP_OBJECT_NAME,
    PROP_OBJECT_TYPE,
    PROP_FILE_TYPE,
    PROP_FILE_SIZE,
    PROP_MODIFICATION_DATE,
    PROP_ARCHIVE,
    PROP_READ_ONLY,
    PROP_FILE_ACCESS_METHOD,
    -1
};

static const int32_t Properties_Optional[] = {
    /* unordered list of optional properties */
    PROP_DESCRIPTION, -1
};

static const int32_t Properties_Proprietary[] = { -1 };

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.  */
static const int32_t Writable_Properties[] = {
    /* writable when read-only = false */
    PROP_FILE_TYPE,
    /* unordered list of always writable properties */
    PROP_DESCRIPTION, PROP_ARCHIVE, PROP_FILE_SIZE, PROP_OBJECT_NAME, -1
};

/**
 * @brief Returns the list of required, optional, and proprietary properties.
 * Used by ReadPropertyMultiple service.
 * @param pRequired - pointer to list of int terminated by -1, of
 * BACnet required properties for this object.
 * @param pOptional - pointer to list of int terminated by -1, of
 * BACnet optional properties for this object.
 * @param pProprietary - pointer to list of int terminated by -1, of
 * BACnet proprietary properties for this object.
 */
void BACfile_Property_Lists(
    const int32_t **pRequired,
    const int32_t **pOptional,
    const int32_t **pProprietary)
{
    if (pRequired) {
        *pRequired = Properties_Required;
    }
    if (pOptional) {
        *pOptional = Properties_Optional;
    }
    if (pProprietary) {
        *pProprietary = Properties_Proprietary;
    }

    return;
}

/**
 * @brief Get the list of writable properties for a File object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void BACfile_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    struct object_data *pObject;

    if (properties) {
        *properties = Writable_Properties;
        pObject = Keylist_Data(Object_List, object_instance);
        if (pObject && pObject->Read_Only) {
            *properties = &Writable_Properties[1];
        }
    }
}

/**
 * @brief For a given object instance-number, returns the pathname
 * @note The pathname is the local file system path of the file data.
 *  It is not a BACnet property: BACnet services cannot read or change it.
 * @param  object_instance - object-instance number of the object
 * @return  internal file system path and name, or NULL if not set
 */
const char *bacfile_pathname(uint32_t object_instance)
{
    struct object_data *pObject;
    const char *pathname = NULL;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pathname = bacnet_character_cstring_value_const(&pObject->Pathname);
    }

    return pathname;
}

/**
 * @brief For a given object instance-number, sets the pathname
 *  by referencing an ANSI C string.
 * @note The pathname is the local file system path of the file data.
 *  It is not a BACnet property, so this function is the only way to set it.
 *  BACnet services, such as WriteProperty and CreateObject, cannot change it.
 *  A File object without a pathname has no file data to access.
 *  The Description property is a separate string, see
 *  bacfile_description_set().
 * @param object_instance object-instance number of the object
 * @param pathname Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if pathname was set
 */
bool bacfile_pathname_set(uint32_t object_instance, const char *pathname)
{
    struct object_data *pObject;
    bool status = false; /* return value */

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_set(&pObject->Pathname, pathname);
    }

    return status;
}

/**
 * @brief For a given pathname, gets the object instance-number
 * @param pathname - internal file system path and name
 * @return object-instance number of the object,
 *  or #BACNET_MAX_INSTANCE if not found
 */
uint32_t bacfile_pathname_instance(const char *pathname)
{
    struct object_data *pObject;
    int count = 0;
    int index = 0;
    KEY key = BACNET_MAX_INSTANCE;

    count = Keylist_Count(Object_List);
    while (count) {
        pObject = Keylist_Data_Index(Object_List, index);
        if (bacnet_character_cstring_value_const(&pObject->Pathname)) {
            if (strcmp(
                    pathname,
                    bacnet_character_cstring_value_const(&pObject->Pathname)) ==
                0) {
                Keylist_Index_Key(Object_List, index, &key);
                break;
            }
        }
        count--;
        index++;
    }

    return key;
}

/**
 * For a given object instance-number, loads the object-name into
 * a characterstring. Note that the object name must be unique
 * within this device.
 *
 * @param  object_instance - object-instance number of the object
 * @param  object_name - holds the object-name retrieved
 *
 * @return  true if object-name was retrieved
 */
bool bacfile_object_name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;
    struct object_data *pObject;
    int len = 0;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_to_characterstring(
            object_name, &pObject->Object_Name);
        if (!status) {
            len = characterstring_utf8_snprintf(
                object_name, "FILE-%lu", (unsigned long)object_instance);
            if (len > 0) {
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets a BACnet character string
 *  by referencing an ANSI C string.
 * @note The object name must be unique within this device.
 * @param object_instance object-instance number of the object
 * @param new_name Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if object-name was set
 */
bool bacfile_object_name_set(uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_set(&pObject->Object_Name, new_name);
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets the object-name
 *  by duplicating (copying) an ANSI C string.
 * @note The object name must be unique within this device.
 * @param object_instance object-instance number of the object
 * @param new_name ANSI C string to copy, or NULL to clear it.
 * @return true if object-name was set. The object-name is unchanged on
 *  failure (object not found, string too long, or out of memory).
 */
bool bacfile_object_name_duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Object_Name, new_name, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Return the object name C string
 * @param object_instance [in] BACnet object instance number
 * @return object name or NULL if not found
 */
const char *bacfile_name_ansi(uint32_t object_instance)
{
    const char *name = NULL;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        name = bacnet_character_cstring_value_const(&pObject->Object_Name);
    }

    return name;
}

/**
 * @brief For a given object instance-number, returns the description
 * @note The Description property is free text. It is independent of the
 *  pathname, which is not a BACnet property.
 * @param  object_instance - object-instance number of the object
 * @return description text, an empty string if not set,
 *  or NULL if the object is not found
 */
const char *bacfile_description(uint32_t object_instance)
{
    const char *description = NULL;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        description =
            bacnet_character_cstring_value_default(&pObject->Description, "");
    }

    return description;
}

/**
 * @brief Validate an ANSI C string for the Description property.
 * @note The Description is a string of printable characters
 *  (ANSI/ASHRAE 135-2024 12.13.4).
 * @param value [in] ANSI C string, or NULL to clear the Description.
 * @return true if the string fits and is printable UTF-8.
 */
static bool bacfile_description_valid(const char *value)
{
    size_t length;

    if (!value) {
        return true;
    }
    length = bacnet_strnlen(value, MAX_CHARACTER_STRING_BYTES);
    if (length >= MAX_CHARACTER_STRING_BYTES) {
        return false;
    }

    return utf8_isprintable(value, length);
}

/**
 * @brief For a given object instance-number, sets the description
 *  by referencing an ANSI C string.
 * @param object_instance object-instance number of the object
 * @param new_description Holds a pointer to a static constant ANSI C string
 *  for zero copy, or NULL to clear it.
 * @return true if the description was set. The description is unchanged on
 *  failure (object not found, string too long, or invalid text).
 */
bool bacfile_description_set(
    uint32_t object_instance, const char *new_description)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject && bacfile_description_valid(new_description)) {
        status = bacnet_character_cstring_set(
            &pObject->Description, new_description);
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets the description
 *  by duplicating (copying) an ANSI C string.
 * @param object_instance object-instance number of the object
 * @param new_description ANSI C string to copy, or NULL to clear it.
 * @return true if description was set. The description is unchanged on
 *  failure (object not found, string too long, invalid text, or out of
 *  memory).
 */
bool bacfile_description_duplicate(
    uint32_t object_instance, const char *new_description)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject && bacfile_description_valid(new_description)) {
        status = bacnet_character_cstring_strndup(
            &pObject->Description, new_description, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Determines if a given object instance is valid
 * @param  object_instance - object-instance number of the object
 * @return  true if the instance is valid, and false if not
 */
bool bacfile_valid_instance(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        return true;
    }

    return false;
}

/**
 * @brief Determines the number of objects
 * @return  Number of objects
 */
unsigned bacfile_count(void)
{
    return Keylist_Count(Object_List);
}

/**
 * @brief Determines the object instance-number for a given 0..N index
 * of objects where N is the object count
 * @param  find_index - 0..N value
 * @return  object instance-number for the given index
 */
uint32_t bacfile_index_to_instance(unsigned find_index)
{
    KEY key = UINT32_MAX;

    Keylist_Index_Key(Object_List, find_index, &key);

    return key;
}

/**
 * @brief Callback function to write record data
 */
static bool (*bacfile_write_record_data_cb)(
    const char *, int32_t, size_t, const uint8_t *, size_t) = NULL;

/**
 * @brief Callback function to write record data
 *
 * @param pathname - name of the file to write to
 * @param fileStartRecord - starting record number in the file
 * @param record_index - index of the record to write
 * @param buffer - data buffer to write
 * @param buffer_size - size of the data buffer
 * @return true if the record data was written successfully
 * @return false if the record data could not be written
 */
static bool bacfile_write_record_data_callback(
    const char *pathname,
    int32_t fileStartRecord,
    size_t record_index,
    const uint8_t *buffer,
    size_t buffer_size)
{
    if (bacfile_write_record_data_cb) {
        return bacfile_write_record_data_cb(
            pathname, fileStartRecord, record_index, buffer, buffer_size);
    }

    return false;
}

/**
 * @brief Sets the callback function for writing record data
 * @param callback - function pointer to the callback
 */
void bacfile_write_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, const uint8_t *, size_t))
{
    bacfile_write_record_data_cb = callback;
}

/**
 * @brief Callback function to read record data
 */
static bool (*bacfile_read_record_data_cb)(
    const char *, int32_t, size_t, uint8_t *, size_t) = NULL;

/**
 * @brief Callback function to read record data
 * @param pathname - name of the file to read from
 * @param fileStartRecord - starting record number in the file
 * @param record_index - index of the record to read
 * @param buffer - data buffer to read into, zero-filled by the caller.
 *  A record is a NUL-terminated string. An empty record is valid.
 * @param buffer_size - size of the data buffer
 * @return true if the record exists and was read, even if it is empty
 * @return false if the record is at or past the last record of the file,
 *  or could not be read. Record numbers are 0-based.
 */
static bool bacfile_read_record_data_callback(
    const char *pathname,
    int32_t fileStartRecord,
    size_t record_index,
    uint8_t *buffer,
    size_t buffer_size)
{
    if (bacfile_read_record_data_cb) {
        return bacfile_read_record_data_cb(
            pathname, fileStartRecord, record_index, buffer, buffer_size);
    }

    return false;
}

/**
 * @brief Sets the callback function for reading record data
 * @param callback - function pointer to the callback
 */
void bacfile_read_record_data_callback_set(
    bool (*callback)(const char *, int32_t, size_t, uint8_t *, size_t))
{
    bacfile_read_record_data_cb = callback;
}

/**
 * @brief Callback function to write stream data
 */
static size_t (*bacfile_write_stream_data_cb)(
    const char *, int32_t, const uint8_t *, size_t) = NULL;

/**
 * @brief Callback function to write stream data
 * @param pathname - name of the file to write to
 * @param fileStartPosition - starting position in the file
 * @param buffer - data buffer to write
 * @param buffer_size - size of the data buffer
 * @return number of bytes written, or 0 if not successful
 */
static size_t bacfile_write_stream_data_callback(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *buffer,
    size_t buffer_size)
{
    if (bacfile_write_stream_data_cb) {
        return bacfile_write_stream_data_cb(
            pathname, fileStartPosition, buffer, buffer_size);
    }

    return 0;
}

/**
 * @brief Sets the callback function for writing stream data
 * @param callback - function pointer to the callback
 */
void bacfile_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t))
{
    bacfile_write_stream_data_cb = callback;
}

/**
 * @brief Callback function to read stream data
 */
static size_t (*bacfile_read_stream_data_cb)(
    const char *, int32_t, uint8_t *, size_t) = NULL;

/**
 * @brief Callback function to read stream data
 * @param pathname - name of the file to read from
 * @param fileStartPosition - starting position in the file
 * @param buffer - data buffer to read into
 * @param buffer_size - size of the data buffer and number of bytes to read
 * @return number of bytes read, or 0 if not successful
 */
static size_t bacfile_read_stream_data_callback(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *buffer,
    size_t buffer_size)
{
    if (bacfile_read_stream_data_cb) {
        return bacfile_read_stream_data_cb(
            pathname, fileStartPosition, buffer, buffer_size);
    }

    return 0;
}

/**
 * @brief Sets the callback function for reading stream data
 * @param callback - function pointer to the callback
 */
void bacfile_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t))
{
    bacfile_read_stream_data_cb = callback;
}

/**
 * @brief Callback function to get file size
 */
static size_t (*bacfile_file_size_cb)(const char *) = NULL;

/**
 * @brief Callback function to get file size
 * @param pathname - name of the file to get the size of
 * @return size of the file in bytes, or 0 if not found
 */
static size_t bacfile_file_size_callback(const char *pathname)
{
    size_t file_size = 0;

    if (bacfile_file_size_cb) {
        file_size = bacfile_file_size_cb(pathname);
    }

    return file_size;
}

/**
 * @brief Sets the callback function for getting file size
 * @param callback - function pointer to the callback
 */
void bacfile_file_size_callback_set(size_t (*callback)(const char *))
{
    bacfile_file_size_cb = callback;
}

/**
 * @brief Callback function to get the number of records in a file
 */
static size_t (*bacfile_record_count_cb)(const char *) = NULL;

/**
 * @brief Sets the callback function for getting the number of records
 * @param callback - function pointer to the callback, which returns the
 *  number of records in the file, or 0 if the file is not found
 */
void bacfile_record_count_callback_set(size_t (*callback)(const char *))
{
    bacfile_record_count_cb = callback;
}

/**
 * @brief Get the number of records in a file
 * @param object_instance - object-instance number of the object
 * @param count - the number of records
 * @return true if the number of records is known, false if the file
 *  has no pathname or the record count callback is not set
 */
bool bacfile_record_count(uint32_t object_instance, size_t *count)
{
    const char *pathname;

    if (!bacfile_record_count_cb) {
        return false;
    }
    pathname = bacfile_pathname(object_instance);
    if (!pathname || filename_path_denied(pathname)) {
        return false;
    }
    if (count) {
        *count = bacfile_record_count_cb(pathname);
    }

    return true;
}

/**
 * @brief Callback function to set file size
 */
static bool (*bacfile_file_size_set_cb)(const char *, size_t) = NULL;

/**
 * @brief Callback function to set file size
 * @param pathname - name of the file to set the size for
 * @param file_size - value of the file size property
 * @return true if file size is writable, false otherwise
 */
bool bacfile_file_size_set_callback(const char *pathname, size_t file_size)
{
    if (bacfile_file_size_set_cb) {
        return bacfile_file_size_set_cb(pathname, file_size);
    }

    return false;
}

/**
 * @brief Sets the callback function for setting file size
 * @param callback - function pointer to the callback
 */
void bacfile_file_size_set_callback_set(bool (*callback)(const char *, size_t))
{
    bacfile_file_size_set_cb = callback;
}

static void (*bacfile_data_changed_cb)(uint32_t object_instance) = NULL;

/**
 * @brief Tell the device that File object data changed.
 * @param object_instance - object-instance number of the object
 */
static void bacfile_data_changed(uint32_t object_instance)
{
    if (bacfile_data_changed_cb) {
        bacfile_data_changed_cb(object_instance);
    }
}

/**
 * @brief Set the callback invoked after File data changed.
 *  A failed write can also change the data, for example when the disk is
 *  full. The callback is then invoked although the write reports a failure.
 * @param callback - function pointer, or NULL to clear it
 */
void bacfile_data_changed_callback_set(
    void (*callback)(uint32_t object_instance))
{
    bacfile_data_changed_cb = callback;
}

/**
 * @brief Read the entire file into a buffer
 * @param  object_instance - object-instance number of the object
 * @param  buffer - data store from the file
 * @param  buffer_size - in bytes
 * @return  number of bytes read, or 0 if not successful
 */
uint32_t
bacfile_read(uint32_t object_instance, uint8_t *buffer, uint32_t buffer_size)
{
    const char *pathname = NULL;
    long file_size = 0;

    pathname = bacfile_pathname(object_instance);
    if (pathname) {
        file_size =
            bacfile_read_stream_data_callback(pathname, 0, buffer, buffer_size);
    }

    return (uint32_t)file_size;
}

/**
 * @brief Read the entire file into a buffer
 * @param  object_instance - object-instance number of the object
 * @param  offset - offset in bytes from the beginning of the file
 * @param  buffer - data store from the file
 * @param  buffer_size - in bytes
 * @return  number of bytes read, or 0 if not successful
 */
uint32_t bacfile_read_offset(
    uint32_t object_instance,
    int32_t offset,
    uint8_t *buffer,
    uint32_t buffer_size)
{
    const char *pathname = NULL;
    long file_size = 0;

    pathname = bacfile_pathname(object_instance);
    if (pathname) {
        file_size = bacfile_read_stream_data_callback(
            pathname, offset, buffer, buffer_size);
    }

    return (uint32_t)file_size;
}

/**
 * @brief Report whether a stream write completed.
 *  A zero-length write at position 0 erases the file. The backend
 *  returns 0 for that write, which is also the failure value.
 *  The size getter also returns 0 for a missing or unreadable file,
 *  so confirm the erase with the status-bearing file-size setter.
 * @param pathname File path.
 * @param position File start position.
 * @param requested Number of octets requested.
 * @param written Number of octets the backend reported.
 * @return true when the write completed.
 */
static bool bacfile_stream_write_done(
    const char *pathname, int32_t position, size_t requested, size_t written)
{
    if ((requested == 0) && (position == 0)) {
        return bacfile_file_size_set_callback(pathname, 0);
    }

    return written > 0;
}

/**
 * @brief Write stream data, and tell the device when the data changed.
 *  A failed write can truncate the file or write a part of the data, so it
 *  also counts as a change. A failed erase counts only when the file size
 *  is different.
 * @param object_instance - object-instance number of the object
 * @param pathname File path.
 * @param position File start position.
 * @param buffer Data to write.
 * @param buffer_size Number of octets to write.
 * @param written Receives the number of octets that the backend reported.
 * @return true when the write completed.
 */
static bool bacfile_stream_write(
    uint32_t object_instance,
    const char *pathname,
    int32_t position,
    const uint8_t *buffer,
    size_t buffer_size,
    size_t *written)
{
    size_t size_before = 0;
    bool done = false;

    if (buffer_size == 0) {
        size_before = bacfile_file_size_callback(pathname);
    }
    *written = bacfile_write_stream_data_callback(
        pathname, position, buffer, buffer_size);
    done = bacfile_stream_write_done(pathname, position, buffer_size, *written);
    if (done || (buffer_size > 0) ||
        (bacfile_file_size_callback(pathname) != size_before)) {
        bacfile_data_changed(object_instance);
    }

    return done;
}

/**
 * @brief Write the entire file from a buffer
 * @param  object_instance - object-instance number of the object
 * @param  buffer - data store for the file
 * @param  buffer_size - in bytes
 * @return  number of bytes written, or 0 if not successful
 */
uint32_t bacfile_write(
    uint32_t object_instance, const uint8_t *buffer, uint32_t buffer_size)
{
    const char *pathname = NULL;
    size_t file_size = 0;

    pathname = bacfile_pathname(object_instance);
    if (pathname) {
        if (bacfile_stream_capacity_exceeded(object_instance, 0, buffer_size)) {
            return 0;
        }
        (void)bacfile_stream_write(
            object_instance, pathname, 0, buffer, buffer_size, &file_size);
    }

    return (uint32_t)file_size;
}

/**
 * @brief Write to the file from a buffer at a given offset
 * @param  object_instance - object-instance number of the object
 * @param  offset - offset in bytes from the beginning of the file
 * @param  buffer - data store for the file
 * @param  buffer_size - in bytes
 * @return number of bytes written, or 0 if not successful
 */
uint32_t bacfile_write_offset(
    uint32_t object_instance,
    int32_t offset,
    const uint8_t *buffer,
    uint32_t buffer_size)
{
    const char *pathname = NULL;
    size_t file_size = 0;

    pathname = bacfile_pathname(object_instance);
    if (pathname) {
        if (bacfile_stream_capacity_exceeded(
                object_instance, offset, buffer_size)) {
            return 0;
        }
        (void)bacfile_stream_write(
            object_instance, pathname, offset, buffer, buffer_size, &file_size);
    }

    return (uint32_t)file_size;
}

/* Optional device-local storage callbacks for non-BACnet files (such as
   private keys) that are isolated from the remote BACnet File allowlist. */
static bool (*bacfile_local_file_size_cb)(const char *, size_t *) = NULL;
static bool (*bacfile_local_file_exists_cb)(const char *) = NULL;
static bool (*bacfile_local_file_delete_cb)(const char *) = NULL;
static bool (*bacfile_local_file_rename_cb)(const char *, const char *) = NULL;
static bool (*bacfile_local_file_sync_cb)(const char *) = NULL;
static bool (*bacfile_local_file_size_set_cb)(const char *, size_t) = NULL;
static size_t (*bacfile_local_read_stream_data_cb)(
    const char *, int32_t, uint8_t *, size_t) = NULL;
static size_t (*bacfile_local_write_stream_data_cb)(
    const char *, int32_t, const uint8_t *, size_t) = NULL;

/**
 * @brief Sets the device-local callback function for getting file size and
 *  existence status
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_size_callback_set(
    bool (*callback)(const char *, size_t *))
{
    bacfile_local_file_size_cb = callback;
}

/**
 * @brief Sets the device-local callback function for file existence
 *  The callback returns false only when the file is missing. It returns true
 *  when it cannot check the pathname, for example in a directory without
 *  access, because the file can then be a link to another file.
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_exists_callback_set(bool (*callback)(const char *))
{
    bacfile_local_file_exists_cb = callback;
}

/**
 * @brief Sets the device-local callback function for file removal
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_delete_callback_set(bool (*callback)(const char *))
{
    bacfile_local_file_delete_cb = callback;
}

/**
 * @brief Sets the callback function that writes the cached data of a
 *  device-local file to the storage
 * @param callback - function pointer to the callback. It is optional. Use it
 *  when the backend can lose written data at a power failure.
 */
void bacfile_local_file_sync_callback_set(bool (*callback)(const char *))
{
    bacfile_local_file_sync_cb = callback;
}

/**
 * @brief Sets the callback function for renaming a device-local file
 * @param callback - function pointer to the callback. It shall keep the data
 *  and the access permissions of the file.
 */
void bacfile_local_file_rename_callback_set(
    bool (*callback)(const char *, const char *))
{
    bacfile_local_file_rename_cb = callback;
}

/**
 * @brief Sets the device-local callback function for setting file size
 * @param callback - function pointer to the callback
 */
void bacfile_local_file_size_set_callback_set(
    bool (*callback)(const char *, size_t))
{
    bacfile_local_file_size_set_cb = callback;
}

/**
 * @brief Sets the device-local callback function for reading stream data
 * @param callback - function pointer to the callback
 */
void bacfile_local_read_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, uint8_t *, size_t))
{
    bacfile_local_read_stream_data_cb = callback;
}

/**
 * @brief Sets the device-local callback function for writing stream data
 * @param callback - function pointer to the callback
 */
void bacfile_local_write_stream_data_callback_set(
    size_t (*callback)(const char *, int32_t, const uint8_t *, size_t))
{
    bacfile_local_write_stream_data_cb = callback;
}

/**
 * @brief Determines the file size for a local file via the bacfile backend,
 *  distinguishing an accessible empty file from a missing or unreadable file.
 * @param pathname - internal file system path and name
 * @param file_size - receives the file size in bytes when successful
 * @return true if the file is accessible and its size was read, false otherwise
 */
bool bacfile_pathname_file_size(
    const char *pathname, BACNET_UNSIGNED_INTEGER *file_size)
{
    size_t size = 0;
    bool status = false;

    if (file_size) {
        *file_size = 0;
    }
    if (pathname) {
        if (bacfile_local_file_size_cb) {
            status = bacfile_local_file_size_cb(pathname, &size);
            if (status && file_size) {
                *file_size = (BACNET_UNSIGNED_INTEGER)size;
            }
        } else {
            size = bacfile_file_size_callback(pathname);
            if (size > 0) {
                if (file_size) {
                    *file_size = (BACNET_UNSIGNED_INTEGER)size;
                }
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief Reports whether a device-local file exists.
 *  The size callback returns false for a missing file and for an
 *  unreadable file. This helper separates those two cases.
 * @param pathname - internal file system path and name
 * @return true if the file exists, or if the callback cannot rule it out
 */
bool bacfile_pathname_file_exists(const char *pathname)
{
    BACNET_UNSIGNED_INTEGER file_size = 0;

    if (!pathname) {
        return false;
    }
    if (bacfile_local_file_exists_cb) {
        return bacfile_local_file_exists_cb(pathname);
    }

    /* Without an existence callback, a readable file exists.
       A missing file and an unreadable file both look absent. */
    return bacfile_pathname_file_size(pathname, &file_size);
}

/**
 * @brief Removes a device-local file via the bacfile backend
 *  without requiring a BACnet File object or remote allowlist entry.
 * @param pathname - internal file system path and name
 * @return true if nothing remains at the pathname, also when the file was
 *  missing before. false when it cannot be removed, or the backend has no
 *  delete callback
 */
bool bacfile_pathname_file_delete(const char *pathname)
{
    if (pathname && bacfile_local_file_delete_cb) {
        return bacfile_local_file_delete_cb(pathname);
    }

    return false;
}

/**
 * @brief Writes the cached data of a device-local file to the storage
 * @param pathname - internal file system path and name
 * @return true if the data is stored, or the backend has no sync callback
 */
bool bacfile_pathname_file_sync(const char *pathname)
{
    if (pathname && bacfile_local_file_sync_cb) {
        return bacfile_local_file_sync_cb(pathname);
    }

    return pathname != NULL;
}

/**
 * @brief Renames a device-local file via the bacfile backend
 *  without requiring a BACnet File object or remote allowlist entry.
 * @param pathname - internal file system path and name
 * @param new_pathname - new path and name, which no file has
 * @return true if the file was renamed. false when it cannot be renamed, or
 *  the backend has no rename callback
 */
bool bacfile_pathname_file_rename(
    const char *pathname, const char *new_pathname)
{
    if (pathname && new_pathname && bacfile_local_file_rename_cb) {
        return bacfile_local_file_rename_cb(pathname, new_pathname);
    }

    return false;
}

/**
 * @brief Sets the file size for a local file via the bacfile backend
 *  without requiring a BACnet File object or remote allowlist entry.
 * @param pathname - internal file system path and name
 * @param file_size - requested size in bytes
 * @return true if the file now has the requested size
 */
bool bacfile_pathname_file_size_set(
    const char *pathname, BACNET_UNSIGNED_INTEGER file_size)
{
    bool status = false;

    if (pathname) {
        if (bacfile_local_file_size_set_cb) {
            status =
                bacfile_local_file_size_set_cb(pathname, (size_t)file_size);
        } else {
            status =
                bacfile_file_size_set_callback(pathname, (size_t)file_size);
        }
    }

    return status;
}

/**
 * @brief Read a local file into a buffer via the bacfile backend without
 *  requiring a BACnet File object or remote allowlist entry.
 * @param pathname - internal file system path and name
 * @param buffer - data store from the file
 * @param buffer_size - in bytes
 * @return number of bytes read, or 0 if not successful
 */
uint32_t bacfile_pathname_read(
    const char *pathname, uint8_t *buffer, uint32_t buffer_size)
{
    size_t bytes_read = 0;

    if (pathname) {
        if (bacfile_local_read_stream_data_cb) {
            bytes_read = bacfile_local_read_stream_data_cb(
                pathname, 0, buffer, buffer_size);
        } else {
            bytes_read = bacfile_read_stream_data_callback(
                pathname, 0, buffer, buffer_size);
        }
    }

    return (uint32_t)bytes_read;
}

/**
 * @brief Write a local file from a buffer via the bacfile backend without
 *  requiring a BACnet File object or remote allowlist entry.
 * @param pathname - internal file system path and name
 * @param buffer - data store for the file
 * @param buffer_size - in bytes
 * @return number of bytes written, or 0 if not successful
 */
uint32_t bacfile_pathname_write(
    const char *pathname, const uint8_t *buffer, uint32_t buffer_size)
{
    size_t bytes_written = 0;

    if (pathname) {
        if (bacfile_local_write_stream_data_cb) {
            bytes_written = bacfile_local_write_stream_data_cb(
                pathname, 0, buffer, buffer_size);
        } else {
            bytes_written = bacfile_write_stream_data_callback(
                pathname, 0, buffer, buffer_size);
        }
    }

    return (uint32_t)bytes_written;
}

/**
 * @brief Determines the file size for a given file
 * @param  pFile - file handle
 * @return  file size in bytes, or 0 if not found
 */
BACNET_UNSIGNED_INTEGER bacfile_file_size(uint32_t object_instance)
{
    const char *pathname = NULL;
    BACNET_UNSIGNED_INTEGER file_size = 0;

    pathname = bacfile_pathname(object_instance);
    if (pathname && !filename_path_denied(pathname)) {
        file_size =
            (BACNET_UNSIGNED_INTEGER)bacfile_file_size_callback(pathname);
    }

    return file_size;
}

/**
 * @brief Set the Object_Name property value using write-property context.
 * @param wp_data [in,out] Write property request/response context.
 * @param cstring [in] New object-name value.
 * @return true if object-name was set.
 */
static bool bacfile_object_name_write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_printable(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Object_Name, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * @brief Set the Description property value using write-property context.
 * @note The Description is free text and never changes the pathname.
 *  It is always writable, including when Read_Only is TRUE, because
 *  Read_Only only covers the file data (ANSI/ASHRAE 135-2024 12.13.9).
 *  It must be printable UTF-8. Each character is a Unicode scalar value.
 * @param wp_data [in,out] Write property request/response context.
 * @param cstring [in] New description value.
 * @return true if description was set.
 */
static bool bacfile_description_write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_printable(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Description, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * @brief Set the File_Type property value using write-property context.
 * @param wp_data [in,out] Write property request/response context.
 * @param cstring [in] New file-type value.
 * @return true if file type was set.
 */
static bool bacfile_file_type_write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, wp_data->object_instance);
    if (pObject) {
        if (pObject->Read_Only) {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
        } else if (characterstring_utf8_valid(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->File_Type, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * @brief Sets the file size property value
 * @param object_instance - object-instance number of the object
 * @param file_size - value of the file size property
 * @return true if file size is writable
 */
bool bacfile_file_size_set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER file_size)
{
    bool status = false;
    const char *pathname = NULL;
    size_t size_before = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (!pObject->Read_Only) {
            if (pObject->File_Access_Stream) {
                pathname =
                    bacnet_character_cstring_value_const(&pObject->Pathname);
                if (pathname && !filename_path_denied(pathname)) {
                    if ((pObject->Capacity != 0) &&
                        (file_size > pObject->Capacity)) {
                        return false;
                    }
                    size_before = bacfile_file_size_callback(pathname);
                    status = bacfile_file_size_set_callback(
                        pathname, (size_t)file_size);
                    /* a failed resize can also change the file */
                    if (status ||
                        (bacfile_file_size_callback(pathname) != size_before)) {
                        bacfile_data_changed(object_instance);
                    }
                }
            }
        }
    }

    return status;
}

/**
 * @brief Determines the file size property value
 * @param object_instance - object-instance number of the object
 * @return value of the file size property
 */
const char *bacfile_file_type(uint32_t object_instance)
{
    struct object_data *pObject;
    const char *mime_type = "application/octet-stream";

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        mime_type = bacnet_character_cstring_value_default(
            &pObject->File_Type, mime_type);
    }

    return mime_type;
}

/**
 * @brief For a given object instance-number, sets a BACnet character string
 *  by referencing an ANSI C string.
 * @note The object name must be unique within this device.
 * @param object_instance object-instance number of the object
 * @param mime_type Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if file type (MIME) property value was set
 */
bool bacfile_file_type_set(uint32_t object_instance, const char *mime_type)
{
    struct object_data *pObject;
    bool status = false; /* return value */

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_set(&pObject->File_Type, mime_type);
    }

    return status;
}

/**
 * @brief For a given object instance-number, return the flag
 * @note 12.13.8 Archive
 *  This property, of type BOOLEAN, indicates whether the File
 *  object has been saved for historical or backup purposes. This
 *  property shall be logical TRUE only if no changes have been
 *  made to the file data by internal processes or through File
 *  Access Services since the last time the object was archived.
 * @param  object_instance - object-instance number of the object
 * @return  true if the property is true
 */
bool bacfile_archive(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = pObject->Archive;
    }

    return status;
}

/**
 * @brief For a given object instance-number, return the flag
 * @note 12.13.8 Archive
 *  This property, of type BOOLEAN, indicates whether the File
 *  object has been saved for historical or backup purposes. This
 *  property shall be logical TRUE only if no changes have been
 *  made to the file data by internal processes or through File
 *  Access Services since the last time the object was archived.
 * @param  object_instance - object-instance number of the object
 * @return  true if the property is true
 */
bool bacfile_archive_set(uint32_t object_instance, bool archive)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Archive = archive;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, return the flag
 * @param  object_instance - object-instance number of the object
 * @return  true if the property is true
 */
bool bacfile_read_only(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = pObject->Read_Only;
    }

    return status;
}

/**
 * @brief Sets the file archive property value
 * @param object_instance - object-instance number of the object
 * @param archive - value of the file archive property
 * @return true if the file exists and read-only is writeable
 */
bool bacfile_read_only_set(uint32_t object_instance, bool read_only)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Read_Only = read_only;
        status = true;
    }

    return status;
}

/**
 * @brief
 * @param  object_instance - object-instance number of the object
 * @param  bdatetime
 */
static void
bacfile_modification_date(uint32_t object_instance, BACNET_DATE_TIME *bdatetime)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        datetime_copy(bdatetime, &pObject->Modification_Date);
    }
}

/**
 * @brief For a given object instance-number, return the flag
 * @param  object_instance - object-instance number of the object
 * @return  true if the property is true
 */
bool bacfile_file_access_stream(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = pObject->File_Access_Stream;
    }

    return status;
}

/**
 * @brief Sets the file access property value
 * @param object_instance - object-instance number of the object
 * @param access - value of the property
 * @return true if the file exists and property is writeable
 */
bool bacfile_file_access_stream_set(uint32_t object_instance, bool access)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->File_Access_Stream = access;
        status = true;
    }

    return status;
}

/**
 * @brief ReadProperty handler for this object.  For the given ReadProperty
 * data, the application_data is loaded or the error flags are set.
 * @param  rpdata - BACNET_READ_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return number of APDU bytes in the response, or
 * BACNET_STATUS_ERROR on error.
 */
int bacfile_read_property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    BACNET_CHARACTER_STRING char_string;
    BACNET_DATE_TIME bdatetime;
    uint8_t *apdu = NULL;

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    apdu = rpdata->application_data;
    switch (rpdata->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            apdu_len = encode_application_object_id(
                &apdu[0], OBJECT_FILE, rpdata->object_instance);
            break;
        case PROP_OBJECT_NAME:
            bacfile_object_name(rpdata->object_instance, &char_string);
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len = encode_application_enumerated(&apdu[0], Object_Type);
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(
                &char_string, bacfile_description(rpdata->object_instance));
            apdu_len = bacnet_character_string_application_encode(
                apdu, (uint32_t)rpdata->application_data_len, &char_string);
            if (apdu_len == 0) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
                apdu_len = BACNET_STATUS_ABORT;
            }
            break;
        case PROP_FILE_TYPE:
            characterstring_init_ansi(
                &char_string, bacfile_file_type(rpdata->object_instance));
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_FILE_SIZE:
            apdu_len = encode_application_unsigned(
                &apdu[0], bacfile_file_size(rpdata->object_instance));
            break;
        case PROP_MODIFICATION_DATE:
            bacfile_modification_date(rpdata->object_instance, &bdatetime);
            apdu_len = bacapp_encode_datetime(apdu, &bdatetime);
            break;
        case PROP_ARCHIVE:
            apdu_len = encode_application_boolean(
                &apdu[0], bacfile_archive(rpdata->object_instance));
            break;
        case PROP_READ_ONLY:
            apdu_len = encode_application_boolean(
                &apdu[0], bacfile_read_only(rpdata->object_instance));
            break;
        case PROP_FILE_ACCESS_METHOD:
            if (bacfile_file_access_stream(rpdata->object_instance)) {
                apdu_len =
                    encode_application_enumerated(&apdu[0], FILE_STREAM_ACCESS);
            } else {
                apdu_len =
                    encode_application_enumerated(&apdu[0], FILE_RECORD_ACCESS);
            }
            break;
        default:
            rpdata->error_class = ERROR_CLASS_PROPERTY;
            rpdata->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            apdu_len = BACNET_STATUS_ERROR;
            break;
    }

    return apdu_len;
}

/**
 * @brief WriteProperty handler for this object.  For the given WriteProperty
 * data, the application_data is loaded or the error flags are set.
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return false if an error is loaded, true if no errors
 */
bool bacfile_write_property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    if (!bacfile_valid_instance(wp_data->object_instance)) {
        wp_data->error_class = ERROR_CLASS_OBJECT;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        return false;
    }
    /* decode the some of the request */
    len = bacapp_decode_application_data(
        wp_data->application_data, wp_data->application_data_len, &value);
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    /* FIXME: len < application_data_len: more data? */
    switch (wp_data->object_property) {
        case PROP_ARCHIVE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                status = bacfile_archive_set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_FILE_SIZE:
            /* If the file size can be changed by writing to the file,
               and File_Access_Method is STREAM_ACCESS, then this property
               shall be writable. */
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = bacfile_file_size_set(
                    wp_data->object_instance, value.type.Unsigned_Int);
                if (!status) {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    if (bacfile_read_only(wp_data->object_instance)) {
                        wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                    } else if (
                        (bacfile_capacity(wp_data->object_instance) != 0) &&
                        (value.type.Unsigned_Int >
                         bacfile_capacity(wp_data->object_instance))) {
                        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    } else {
                        wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                    }
                }
            }
            break;
        case PROP_OBJECT_NAME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = bacfile_object_name_write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_DESCRIPTION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = bacfile_description_write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_FILE_TYPE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = bacfile_file_type_write(
                    wp_data, &value.type.Character_String);
            }
            break;
        default:
            if (property_lists_member(
                    Properties_Required, Properties_Optional,
                    Properties_Proprietary, wp_data->object_property)) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            } else {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            }
            break;
    }

    return status;
}

#if MAX_TSM_TRANSACTIONS
/* this is one way to match up the invoke ID with */
/* the file ID from the AtomicReadFile request. */
/* Another way would be to store the */
/* invokeID and file instance in a list or table */
/* when the request was sent */
uint32_t bacfile_instance_from_tsm(uint8_t invokeID)
{
    BACNET_NPDU_DATA npdu_data = { 0 }; /* dummy for getting npdu length */
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    uint8_t service_choice = 0;
    uint8_t *service_request = NULL;
    uint16_t service_request_len = 0;
    BACNET_ADDRESS dest; /* where the original packet was destined */
    uint8_t apdu[MAX_PDU] = { 0 }; /* original APDU packet */
    uint16_t apdu_len = 0; /* original APDU packet length */
    int len = 0; /* apdu header length */
    BACNET_ATOMIC_READ_FILE_DATA data = { 0 };
    uint32_t object_instance = BACNET_MAX_INSTANCE + 1; /* return value */
    bool found = false;

    found = tsm_get_transaction_pdu(
        invokeID, &dest, &npdu_data, &apdu[0], &apdu_len);
    if (found) {
        if (!npdu_data.network_layer_message &&
            npdu_data.data_expecting_reply &&
            ((apdu[0] & 0xF0) == PDU_TYPE_CONFIRMED_SERVICE_REQUEST)) {
            len = apdu_decode_confirmed_service_request(
                &apdu[0], apdu_len, &service_data, &service_choice,
                &service_request, &service_request_len);
            if ((len > 0) &&
                (service_choice == SERVICE_CONFIRMED_ATOMIC_READ_FILE)) {
                len = arf_decode_service_request(
                    service_request, service_request_len, &data);
                if (len > 0) {
                    if (data.object_type == OBJECT_FILE) {
                        object_instance = data.object_instance;
                    }
                }
            }
        }
    }

    return object_instance;
}
#endif

/**
 * @brief Read stream data from a file
 * @param data - pointer to the data structure to fill
 * @return true - if successful
 * @return false - if failed or file not found
 */
bool bacfile_read_stream_data(BACNET_ATOMIC_READ_FILE_DATA *data)
{
    const char *pathname = NULL;
    bool found = false;
    size_t len = 0, file_size = 0;
    size_t requestedOctetCount = 0;

    if (!data) {
        return false;
    }
    pathname = bacfile_pathname(data->object_instance);
    if (pathname && !filename_path_denied(pathname)) {
        found = true;
        file_size = bacfile_file_size_callback(pathname);
        if ((data->type.stream.fileStartPosition >= 0) &&
            (data->type.stream.fileStartPosition < file_size)) {
            requestedOctetCount = data->type.stream.requestedOctetCount;
            if (requestedOctetCount >
                octetstring_capacity(&data->fileData[0])) {
                requestedOctetCount = octetstring_capacity(&data->fileData[0]);
            }
            len = bacfile_read_stream_data_callback(
                pathname, data->type.stream.fileStartPosition,
                octetstring_value(&data->fileData[0]), requestedOctetCount);
            if (len < requestedOctetCount) {
                data->endOfFile = true;
            } else {
                data->endOfFile = false;
            }
        } else {
            data->endOfFile = true;
        }
        octetstring_truncate(&data->fileData[0], len);
    } else {
        octetstring_truncate(&data->fileData[0], 0);
        data->endOfFile = true;
    }

    return found;
}

/**
 * @brief Read record data from a file
 * @param data - pointer to the data structure to fill
 * @return true - if successful
 * @return false - if failed or file not found
 */
bool bacfile_read_record_data(BACNET_ATOMIC_READ_FILE_DATA *data)
{
    const char *pathname = NULL;
    bool found = false;
    bool status = false;
    size_t len = 0;
    uint32_t i = 0;
    size_t max_records = 0;
    size_t total_records = 0;

    if (!data) {
        return false;
    }
    max_records =
        BACNET_MIN(data->type.record.RecordCount, ARRAY_SIZE(data->fileData));
    pathname = bacfile_pathname(data->object_instance);
    if (pathname && !filename_path_denied(pathname)) {
        found = true;
    }
    if (found && (data->type.record.fileStartRecord >= 0) &&
        (max_records > 0)) {
        data->endOfFile = false;
        data->type.record.RecordCount = max_records;
        for (i = 0; i < max_records; i++) {
            memset(
                octetstring_value(&data->fileData[i]), 0,
                octetstring_capacity(&data->fileData[i]));
            status = bacfile_read_record_data_callback(
                pathname, data->type.record.fileStartRecord, i,
                octetstring_value(&data->fileData[i]),
                octetstring_capacity(&data->fileData[i]));
            if (status) {
                /* our records are NULL terminated C strings
                    read with fgets() */
                len = bacnet_strnlen(
                    (const char *)octetstring_value(&data->fileData[i]),
                    octetstring_capacity(&data->fileData[i]));
                octetstring_truncate(&data->fileData[i], len);
            } else {
                data->endOfFile = true;
                data->type.record.RecordCount = i;
                break;
            }
        }
        if (bacfile_record_count(data->object_instance, &total_records)) {
            /* TRUE if the response includes the last record */
            data->endOfFile =
                ((size_t)data->type.record.fileStartRecord +
                     data->type.record.RecordCount >=
                 total_records);
        }
    } else {
        data->endOfFile = true;
        data->type.record.RecordCount = 0;
    }

    return found;
}

/**
 * @brief Set the designed maximum size of a File object.
 *  A value of 0 clears the limit.
 * @param object_instance Object instance number.
 * @param capacity Maximum size in octets, or 0 for no limit.
 * @return true when the File object exists and the limit is stored.
 */
bool bacfile_capacity_set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER capacity)
{
    struct object_data *pObject = NULL;
    bool status = false;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Capacity = capacity;
        status = true;
    }

    return status;
}

/**
 * @brief Return the designed maximum size of a File object.
 * @param object_instance Object instance number.
 * @return The limit in octets, or 0 when the object has no limit.
 */
BACNET_UNSIGNED_INTEGER bacfile_capacity(uint32_t object_instance)
{
    struct object_data *pObject = NULL;
    BACNET_UNSIGNED_INTEGER capacity = 0;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        capacity = pObject->Capacity;
    }

    return capacity;
}

/**
 * @brief Report whether a stream write would pass the designed file limit.
 *  A position of 0 replaces the file. A negative position appends.
 *  135-2024 Clause 14.2 returns FILE_FULL for that limit.
 * @param object_instance Object instance number.
 * @param position File start position, or -1 to append.
 * @param octet_count Number of octets to write.
 * @return true when the resulting file would exceed its capacity.
 */
bool bacfile_stream_capacity_exceeded(
    uint32_t object_instance, int32_t position, size_t octet_count)
{
    struct object_data *pObject = NULL;
    const char *pathname = NULL;
    BACNET_UNSIGNED_INTEGER current = 0;
    BACNET_UNSIGNED_INTEGER end = 0;
    BACNET_UNSIGNED_INTEGER count = 0;

    pObject = Keylist_Data(Object_List, object_instance);
    if (!pObject || (pObject->Capacity == 0)) {
        return false;
    }
    count = (BACNET_UNSIGNED_INTEGER)octet_count;
    pathname = bacnet_character_cstring_value_const(&pObject->Pathname);
    if (pathname && !filename_path_denied(pathname)) {
        current = (BACNET_UNSIGNED_INTEGER)bacfile_file_size_callback(pathname);
    }
    if (position == 0) {
        end = count;
    } else if (position < 0) {
        if (count > (BACNET_UNSIGNED_INTEGER_MAX - current)) {
            return true;
        }
        end = current + count;
    } else {
        if ((BACNET_UNSIGNED_INTEGER)position >
            (BACNET_UNSIGNED_INTEGER_MAX - count)) {
            return true;
        }
        end = (BACNET_UNSIGNED_INTEGER)position + count;
        if (end < current) {
            end = current;
        }
    }

    return end > pObject->Capacity;
}

/**
 * @brief Write the data received to the file specified
 * @param data - pointer to the data to write
 * @return true - if successful
 * @return false - if failed or access denied
 */
bool bacfile_write_stream_data(BACNET_ATOMIC_WRITE_FILE_DATA *data)
{
    const char *pathname = NULL;
    bool status = false;
    size_t bytes_written = 0;

    if (!data) {
        return false;
    }
    if (bacfile_read_only(data->object_instance)) {
        /* if the file is read-only, then we cannot write to it */
        return false;
    }
    pathname = bacfile_pathname(data->object_instance);
    if (pathname && !filename_path_denied(pathname)) {
        if (bacfile_stream_capacity_exceeded(
                data->object_instance, data->type.stream.fileStartPosition,
                octetstring_length(&data->fileData[0]))) {
            return false;
        }
        /* note: If 'File Start Position' parameter has the special
           value -1, then the write operation shall be treated
           as an append to the current end of file.
           If the 'File Start Position' parameter is 0,
           open the file as a clean slate. */
        status = bacfile_stream_write(
            data->object_instance, pathname,
            data->type.stream.fileStartPosition,
            octetstring_value(&data->fileData[0]),
            octetstring_length(&data->fileData[0]), &bytes_written);
    }

    return status;
}

/**
 * @brief Write the data received to the file specified
 * @param data - pointer to the data to write
 * @return true - if successful
 * @return false - if failed or access denied
 */
bool bacfile_write_record_data(const BACNET_ATOMIC_WRITE_FILE_DATA *data)
{
    const char *pathname = NULL;
    bool found = false;
    bool attempted = false;
    size_t i = 0;

    if (!data) {
        return false;
    }
    if (bacfile_read_only(data->object_instance)) {
        /* if the file is read-only, then we cannot write to it */
        return false;
    }
    if (data->type.record.returnedRecordCount > ARRAY_SIZE(data->fileData)) {
        return false;
    }
    pathname = bacfile_pathname(data->object_instance);
    if (pathname && !filename_path_denied(pathname)) {
        found = true;
        /* If 'File Start Record' parameter has the special
            value -1, then the write operation shall be treated
            as an append to the current end of file. */
        for (i = 0; i < data->type.record.returnedRecordCount; i++) {
            attempted = true;
            if (!bacfile_write_record_data_callback(
                    pathname, data->type.record.fileStartRecord, i,
                    octetstring_value_const(&data->fileData[i]),
                    octetstring_length(&data->fileData[i]))) {
                found = false;
                break;
            }
        }
    }
    /* a failed write can also change the file */
    if (found || attempted) {
        bacfile_data_changed(data->object_instance);
    }

    return found;
}

/**
 * @brief Write the requested data received into the file specified
 * @param instance - object-instance number of the object
 * @param data - pointer to the data to write
 * @return true - if successful
 * @return false - if failed
 */
bool bacfile_read_ack_stream_data(
    uint32_t instance, const BACNET_ATOMIC_READ_FILE_DATA *data)
{
    bool found = false;
    const char *pathname = NULL;

    if (!data) {
        return false;
    }
    pathname = bacfile_pathname(instance);
    if (pathname) {
        found = true;
        bacfile_write_stream_data_callback(
            pathname, data->type.stream.fileStartPosition,
            octetstring_value_const(&data->fileData[0]),
            octetstring_length(&data->fileData[0]));
    }

    return found;
}

/**
 * @brief Write the requested data received into the file specified
 * @param instance - object-instance number of the object
 * @param data - pointer to the data to write
 * @return true - if successful
 * @return false - if failed
 */
bool bacfile_read_ack_record_data(
    uint32_t instance, const BACNET_ATOMIC_READ_FILE_DATA *data)
{
    bool found = false;
    const char *pathname = NULL;
    uint32_t i = 0;

    if (!data) {
        return false;
    }
    if (data->type.record.RecordCount > ARRAY_SIZE(data->fileData)) {
        return false;
    }
    pathname = bacfile_pathname(instance);
    if (pathname) {
        found = true;
        for (i = 0; i < data->type.record.RecordCount; i++) {
            bacfile_write_record_data_callback(
                pathname, data->type.record.fileStartRecord, i,
                octetstring_value_const(&data->fileData[i]),
                octetstring_length(&data->fileData[i]));
        }
    }

    return found;
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void *bacfile_create_context_get(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        return pObject->Context;
    }

    return NULL;
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void bacfile_create_context_set(uint32_t object_instance, void *context)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Context = context;
    }
}

/**
 * @brief Creates a File object
 * @param object_instance - object-instance number of the object
 * @return the object-instance that was created, or BACNET_MAX_INSTANCE
 */
uint32_t bacfile_create(uint32_t object_instance)
{
    struct object_data *pObject = NULL;
    int index = 0;

    if (!Object_List) {
        Object_List = Keylist_Create();
    }
    if (object_instance > BACNET_MAX_INSTANCE) {
        return BACNET_MAX_INSTANCE;
    } else if (object_instance == BACNET_MAX_INSTANCE) {
        /* wildcard instance */
        /* the Object_Identifier property of the newly created object
            shall be initialized to a value that is unique within the
            responding BACnet-user device. The method used to generate
            the object identifier is a local matter.*/
        object_instance = Keylist_Next_Empty_Key(Object_List, 1);
    }
    pObject = Keylist_Data(Object_List, object_instance);
    if (!pObject) {
        pObject = calloc(1, sizeof(struct object_data));
        if (pObject) {
            /* April Fool's Day */
            datetime_set_values(
                &pObject->Modification_Date, 2006, 4, 1, 7, 0, 3, 1);
            pObject->Read_Only = false;
            pObject->Archive = false;
            pObject->File_Access_Stream = true;
            /* add to list */
            index = Keylist_Data_Add(Object_List, object_instance, pObject);
            if (index < 0) {
                free(pObject);
                return BACNET_MAX_INSTANCE;
            }
        } else {
            return BACNET_MAX_INSTANCE;
        }
    }

    return object_instance;
}

/**
 * @brief Return whether the File object is locked against deletion
 * @note A locked object cannot be removed by the DeleteObject service or by
 *  the Device object restore procedure, because bacfile_delete() fails.
 * @param object_instance - object-instance number of the object
 * @return true if the object is locked, false otherwise
 */
bool bacfile_delete_locked(uint32_t object_instance)
{
    struct object_data *pObject;
    bool status = false;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = pObject->Delete_Locked;
    }

    return status;
}

/**
 * @brief Lock or unlock the File object against deletion
 * @note Lock a File object that the application bound to a local file
 *  with bacfile_pathname_set(). Only the application can set the pathname,
 *  so a deleted File object loses it. A lock does not change the properties
 *  or the file data of the object.
 * @param object_instance - object-instance number of the object
 * @param locked - true to make bacfile_delete() fail
 * @return true if object was found and updated
 */
bool bacfile_delete_locked_set(uint32_t object_instance, bool locked)
{
    struct object_data *pObject;
    bool status = false;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Delete_Locked = locked;
        status = true;
    }

    return status;
}

/**
 * @brief Deletes an object unless it is locked
 * @param object_instance - object-instance number of the object
 * @return true if the object-instance was deleted
 */
bool bacfile_delete(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject = NULL;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject && pObject->Delete_Locked) {
        return false;
    }
    pObject = Keylist_Data_Delete(Object_List, object_instance);
    if (pObject) {
        bacnet_character_cstring_free(&pObject->Pathname);
        bacnet_character_cstring_free(&pObject->File_Type);
        bacnet_character_cstring_free(&pObject->Description);
        bacnet_character_cstring_free(&pObject->Object_Name);
        free(pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Deletes all the objects and their data
 */
void bacfile_cleanup(void)
{
    struct object_data *pObject;
    uint16_t dev_id;
#ifdef BAC_ROUTING
    uint16_t current_dev_id = Routed_Device_Object_Index();
#endif

    for (dev_id = 0; dev_id < MAX_NUM_DEVICES; dev_id++) {
#ifdef BAC_ROUTING
        Set_Routed_Device_Object_Index(dev_id);
#endif
        if (Object_List) {
            do {
                pObject = Keylist_Data_Pop(Object_List);
                if (pObject) {
                    bacnet_character_cstring_free(&pObject->Pathname);
                    bacnet_character_cstring_free(&pObject->File_Type);
                    bacnet_character_cstring_free(&pObject->Description);
                    bacnet_character_cstring_free(&pObject->Object_Name);
                    free(pObject);
                }
            } while (pObject);
            Keylist_Delete(Object_List);
            Object_List = NULL;
        }
    }

#ifdef BAC_ROUTING
    Set_Routed_Device_Object_Index(current_dev_id);
#endif
}

/**
 * @brief Initializes the object data
 */
void bacfile_init(void)
{
    uint16_t dev_id;
#ifdef BAC_ROUTING
    uint16_t current_dev_id = Routed_Device_Object_Index();
#endif

    for (dev_id = 0; dev_id < MAX_NUM_DEVICES; dev_id++) {
#ifdef BAC_ROUTING
        Set_Routed_Device_Object_Index(dev_id);
#endif
        if (!Object_List) {
            Object_List = Keylist_Create();
        }
    }

#ifdef BAC_ROUTING
    Set_Routed_Device_Object_Index(current_dev_id);
#endif
}
