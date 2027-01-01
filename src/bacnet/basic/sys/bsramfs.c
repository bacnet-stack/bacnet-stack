/**
 * @file
 * @brief A static RAM file system BACnet File Object implementation.
 * @author Steve Karg
 * @date 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/sys/compare.h"
#include "bacnet/basic/sys/bsramfs.h"

static struct bacnet_file_sramfs_data *File_List;

bool bacfile_sramfs_add(struct bacnet_file_sramfs_data *file_data)
{
    struct bacnet_file_sramfs_data *head = NULL;

    if (!file_data) {
        return false; /* invalid data */
    }
    head = File_List;
    if (!head) {
        /* first file data */
        File_List = file_data;
    } else {
        /* find the end of the list */
        while (head->next) {
            head = head->next;
        }
        /* add to the end of the list */
        head->next = file_data;
    }

    return true;
}

/**
 * @brief For a given object instance-number, returns the pathname
 * @param  object_instance - object-instance number of the object
 * @return  internal file system path and name, or NULL if not set
 */
static struct bacnet_file_sramfs_data *bacfile_sramfs_open(const char *pathname)
{
    struct bacnet_file_sramfs_data *head;

    if (!pathname || pathname[0] == 0) {
        return NULL; /* invalid pathname */
    }
    head = File_List;
    while (head) {
        if (head->pathname) {
            if (strcmp(head->pathname, pathname) == 0) {
                return head; /* found the file */
            }
        }
        head = head->next;
    }

    return NULL;
}

/**
 * @brief Determines the file size for a given file
 * @param  pathname - name of the file to get the size for
 * @return  file size in bytes, or 0 if not found
 */
const char *bacfile_sramfs_file_data(const char *pathname)
{
    struct bacnet_file_sramfs_data *pFile;
    const char *file_data = NULL;

    pFile = bacfile_sramfs_open(pathname);
    if (pFile) {
        file_data = pFile->data;
    }

    return file_data;
}

/**
 * @brief Determines the file size for a given file
 * @param  pathname - name of the file to get the size for
 * @return  file size in bytes, or 0 if not found
 */
size_t bacfile_sramfs_file_size(const char *pathname)
{
    struct bacnet_file_sramfs_data *pFile;
    size_t file_size = 0;

    pFile = bacfile_sramfs_open(pathname);
    if (pFile) {
        file_size = pFile->size;
    }

    return file_size;
}

/**
 * @brief Reads stream data from a file
 * @param pathname - name of the file to read from
 * @param fileStartPosition - starting position in the file
 *  If the 'File Start Position' parameter less than 0
 *  or exceeds the actual file size, then an error is returned.
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return number of bytes read, or 0 if not successful
 */
size_t bacfile_sramfs_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen)
{
    struct bacnet_file_sramfs_data *pFile;
    size_t start;
    size_t remaining;
    size_t len = 0;

    if (fileStartPosition < 0) {
        /* invalid file start position */
        return 0;
    }
    if ((uintmax_t)fileStartPosition > (uintmax_t)SIZE_MAX) {
        /* start position does not fit in size_t (16-bit targets) */
        return 0;
    }
    start = (size_t)fileStartPosition;
    pFile = bacfile_sramfs_open(pathname);
    if (pFile && pFile->data) {
        if (start > pFile->size) {
            /* invalid file start position */
            return 0;
        }
        remaining = pFile->size - start;
        if (fileDataLen > remaining) {
            /* read only up to the end of the file */
            len = remaining;
        } else {
            len = fileDataLen;
        }
        if (len > 0) {
            if (!fileData) {
                return 0;
            }
            memcpy(fileData, pFile->data + start, len);
        }
    }

    return len;
}

/**
 * @brief Get the specific record at index 0..N
 * @param records - string of null-terminated records
 * @param record_index - record index number 0..N of the records
 * @param size - total buffer size in bytes
 * @param record_len - returns the record length, excluding the terminator
 * @return record, or NULL if not found or not NUL-terminated
 */
static char *
record_by_index(char *records, size_t index, size_t size, size_t *record_len)
{
    size_t count = 0;
    size_t len = 0;
    size_t limit;
    const char *end;

    if (!records) {
        return NULL;
    }
    end = records + size;
    while (records < end) {
        limit = BACNET_MIN(MAX_OCTET_STRING_BYTES, (size_t)(end - records));
        len = bacnet_strnlen(records, limit);
        if (len >= limit) {
            /* no NUL terminator within the remaining file bytes */
            return NULL;
        }
        /* an empty record is a valid record */
        if (index == count) {
            if (record_len) {
                *record_len = len;
            }
            return records;
        }
        count++;
        records = records + len + 1;
    }

    return NULL;
}

/**
 * @brief Reads record data from a file
 * @param pathname - name of the file to read from
 * @param fileStartRecord - starting record in the file
 *  If the 'File Start Record' parameter is either less than 0
 *  or exceeds the actual file size, then an error is returned.
 * @param fileIndexRecord - index of the record to read
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return true if successful, false otherwise
 */
bool bacfile_sramfs_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen)
{
    bool status = false;
    size_t fileSeekRecord;
    struct bacnet_file_sramfs_data *pFile;
    char *record;
    size_t record_len;

    if (fileStartRecord < 0) {
        return false; /* invalid file start record */
    }
    if ((uintmax_t)fileStartRecord > (uintmax_t)SIZE_MAX) {
        return false;
    }
    if (fileIndexRecord > SIZE_MAX - (size_t)fileStartRecord) {
        return false;
    }
    pFile = bacfile_sramfs_open(pathname);
    if (pFile) {
        fileSeekRecord = (size_t)fileStartRecord + fileIndexRecord;
        /* seek to the start record */
        record = record_by_index(
            pFile->data, fileSeekRecord, pFile->size, &record_len);
        if (record) {
            if (record_len <= fileDataLen) {
                if (record_len > 0) {
                    if (!fileData) {
                        return false;
                    }
                    memcpy(fileData, record, record_len);
                }
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief Determines the number of records in a file
 * @param pathname - name of the file
 * @return number of records, or 0 if the file is not found
 */
size_t bacfile_sramfs_record_count(const char *pathname)
{
    struct bacnet_file_sramfs_data *pFile;
    const char *records;
    const char *end;
    size_t count = 0;
    size_t len;
    size_t limit;

    pFile = bacfile_sramfs_open(pathname);
    if (pFile && pFile->data) {
        records = pFile->data;
        end = records + pFile->size;
        while (records < end) {
            limit = BACNET_MIN(MAX_OCTET_STRING_BYTES, (size_t)(end - records));
            len = bacnet_strnlen(records, limit);
            if (len >= limit) {
                /* no NUL terminator within the remaining file bytes */
                break;
            }
            count++;
            records = records + len + 1;
        }
    }

    return count;
}

/**
 * @brief Initializes the object data
 */
void bacfile_sramfs_init(void)
{
    bacfile_read_stream_data_callback_set(bacfile_sramfs_read_stream_data);
    bacfile_read_record_data_callback_set(bacfile_sramfs_read_record_data);
    bacfile_file_size_callback_set(bacfile_sramfs_file_size);
    bacfile_record_count_callback_set(bacfile_sramfs_record_count);
}
