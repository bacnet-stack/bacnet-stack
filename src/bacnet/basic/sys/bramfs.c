/**
 * @file
 * @brief A dynamic RAM file system BACnet File Object implementation.
 * @author Steve Karg
 * @date 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/sys/compare.h"
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/datalink/cobs.h"
#include "bacnet/basic/sys/bramfs.h"

/* Key List for storing the object data sorted by instance number  */
static OS_Keylist File_List;

struct file_data {
    size_t size; /* size of the file in bytes */
    char *data; /* data buffer */
};
#define CRC32K_INITIAL_VALUE (0xFFFFFFFF)

/**
 * @brief Get a CRC32K checksum for a pathname to use as a hash key
 * @param pathname - the pathname to calculate the CRC32K for
 * @return CRC32K value
 */
static uint32_t pathname_crc32k(const char *pathname)
{
    uint32_t crc32K = CRC32K_INITIAL_VALUE;
    size_t len, i;

    len = strlen(pathname);
    for (i = 0; i < len; i++) {
        crc32K = cobs_crc32k(pathname[i], crc32K);
    }

    return crc32K;
}

/**
 * @brief For a given object instance-number, returns the pathname
 * @param  object_instance - object-instance number of the object
 * @return  internal file system path and name, or NULL if not set
 */
static struct file_data *bacfile_ramfs_open(const char *pathname)
{
    struct file_data *pFile = NULL;
    uint32_t crc32K;
    int index;

    if (!pathname || pathname[0] == 0) {
        return NULL; /* invalid pathname */
    }
    crc32K = pathname_crc32k(pathname);
    pFile = Keylist_Data(File_List, crc32K);
    if (!pFile) {
        pFile = calloc(1, sizeof(struct file_data));
        if (pFile) {
            pFile->size = 0;
            pFile->data = NULL;
            index = Keylist_Data_Add(File_List, crc32K, pFile);
            if (index < 0) {
                free(pFile);
                pFile = NULL;
            }
        }
    }

    return pFile;
}

/**
 * @brief Determines the file size for a given file
 * @param  pathname - name of the file to get the size for
 * @return  file size in bytes, or 0 if not found
 */
const char *bacfile_ramfs_file_data(const char *pathname)
{
    struct file_data *pFile;
    const char *file_data = NULL;

    pFile = bacfile_ramfs_open(pathname);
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
size_t bacfile_ramfs_file_size(const char *pathname)
{
    struct file_data *pFile;
    size_t file_size = 0;

    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        file_size = pFile->size;
    }

    return file_size;
}

/**
 * @brief Sets the file size property value.
 *  Arbitrary resizing is not supported, because a remote peer could
 *  otherwise force an unbounded allocation and zero-fill that exhausts
 *  the memory. Only truncation to zero bytes, or a size equal to the
 *  current size, succeeds.
 * @param pathname - name of the file to set the size for
 * @param new_size - value of the file size property
 * @return true if the file now has the requested size
 */
bool bacfile_ramfs_file_size_set(const char *pathname, size_t new_size)
{
    struct file_data *pFile;
    bool status = false;

    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        if (new_size == pFile->size) {
            status = true;
        } else if (new_size == 0) {
            /* free the data */
            free(pFile->data);
            pFile->data = NULL;
            pFile->size = 0;
            status = true;
        }
    }

    return status;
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
size_t bacfile_ramfs_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen)
{
    struct file_data *pFile;
    size_t len = 0;

    if (fileStartPosition < 0) {
        /* invalid file start position */
        return 0;
    }
    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        if (fileStartPosition > pFile->size) {
            /* invalid file start position */
            return 0;
        }
        if (fileStartPosition + fileDataLen > pFile->size) {
            /* read only up to the end of the file */
            len = pFile->size - fileStartPosition;
        } else {
            len = fileDataLen;
        }
        memcpy(fileData, pFile->data + fileStartPosition, len);
    }

    return len;
}

/**
 * @brief Writes stream data to a file
 * @param pathname - name of the file to write to
 * @param fileStartPosition - starting position in the file.
 *  If the 'File Start Position' parameter exceeds the actual file size,
 *  then the file shall be extended to the size indicated,
 *  but the contents of any intervening octets or records
 *  shall be a local matter.
 *  If this parameter has the special value -1,
 *  then the write operation shall be treated
 *  as an append to the current end of file.
 * @param fileData - data buffer to write from
 * @param fileDataLen - size of the data buffer
 * @return number of bytes written, or 0 if not successful
 * @note A write that starts more than BACNET_FILE_RAMFS_MAX_PAD_BYTES past
 *  the end of the file fails. The padding bytes are set to zero.
 */
size_t bacfile_ramfs_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    struct file_data *pFile;
    size_t offset;
    size_t new_size;
    char *new_data = NULL;

    if (fileStartPosition < -1) {
        return 0;
    }
    pFile = bacfile_ramfs_open(pathname);
    if (!pFile) {
        return 0;
    }
    if (fileStartPosition == 0) {
        /* open the file as a clean slate when starting at 0 */
        offset = 0;
    } else if (fileStartPosition == -1) {
        /* If 'File Start Position' parameter has the special
           value -1, then the write operation shall be treated
           as an append to the current end of file. */
        offset = pFile->size;
    } else {
        /* open for update */
        if ((uintmax_t)fileStartPosition > (uintmax_t)SIZE_MAX) {
            /* start position does not fit in size_t (16-bit targets) */
            return 0;
        }
        offset = (size_t)fileStartPosition;
        if ((offset > pFile->size) &&
            ((offset - pFile->size) > BACNET_FILE_RAMFS_MAX_PAD_BYTES)) {
            return 0;
        }
    }
    if (fileDataLen > (SIZE_MAX - offset)) {
        return 0;
    }
    new_size = offset + fileDataLen;
    if (fileStartPosition != 0 && new_size < pFile->size) {
        new_size = pFile->size;
    }
    if (new_size == 0) {
        /* realloc of zero bytes may free the buffer and return NULL */
        free(pFile->data);
        pFile->data = NULL;
        pFile->size = 0;
        return 0;
    }
    if (new_size != pFile->size) {
        new_data = realloc(pFile->data, new_size);
        if (!new_data) {
            return 0;
        }
        if (offset > pFile->size) {
            /* zero the padding to avoid leaking heap contents */
            memset(new_data + pFile->size, 0, offset - pFile->size);
        }
        pFile->data = new_data;
        pFile->size = new_size;
    }
    if (fileDataLen > 0) {
        memcpy(pFile->data + offset, fileData, fileDataLen);
    }

    return fileDataLen;
}

/**
 * @brief Count the number of records in a file
 * @param records - string of null-terminated records
 * @param size - total buffer size in bytes
 * @return number of records
 */
static size_t record_count(const char *records, size_t size)
{
    size_t count = 0;
    int len = 0;
    const char *end;

    if (!records) {
        return 0;
    }
    end = records + size;

    do {
        if (records >= end) {
            break;
        }
        len = bacnet_strnlen(
            records,
            BACNET_MIN(MAX_OCTET_STRING_BYTES, (size_t)(end - records)));
        if ((size_t)len < (size_t)(end - records)) {
            /* an empty record is a valid record */
            count++;
            records = records + len + 1;
        } else {
            /* unterminated data is not a record */
            break;
        }
    } while (true);

    return count;
}

/**
 * @brief Get the specific record at index 0..N
 * @param records - string of null-terminated records
 * @param record_index - record index number 0..N of the records
 * @param size - total buffer size in bytes
 * @return record, or NULL
 */
static char *record_by_index(char *records, size_t index, size_t size)
{
    size_t count = 0;
    int len = 0;
    const char *end;

    if (!records) {
        return NULL;
    }
    end = records + size;

    do {
        if (records >= end) {
            break;
        }
        len = bacnet_strnlen(
            records,
            BACNET_MIN(MAX_OCTET_STRING_BYTES, (size_t)(end - records)));
        if ((size_t)len < (size_t)(end - records)) {
            /* an empty record is a valid record */
            if (index == count) {
                return records;
            }
            count++;
            records = records + len + 1;
        } else {
            /* unterminated data is not a record */
            break;
        }
    } while (true);

    return NULL;
}

/**
 * @brief Writes record data to a file
 * @param pathname - name of the file to write to
 * @param fileStartRecord - starting record in the file
 *  If 'File Start Record' parameter has the special
 *  value -1, then the write operation shall be treated
 *  as an append to the current end of file,
 *  and fileIndexRecord can be ignored.
 *  If the parameter exceeds the number of records,
 *  the file is extended with empty records, up to
 *  BACNET_FILE_RAMFS_MAX_PAD_RECORDS, otherwise the write fails.
 * @param fileIndexRecord - index of the record to read
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return true if successful, false otherwise
 */
bool bacfile_ramfs_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    bool status = false;
    size_t fileSeekRecord;
    size_t fileRecordCount;
    struct file_data *pFile;
    char *record;
    size_t record_len;
    size_t record_offset;
    size_t tail_record_len;
    char *tail_data = NULL;
    size_t tail_data_len = 0;
    size_t new_size = 0;
    char fileDataStr[MAX_OCTET_STRING_BYTES + 1] = {
        0
    }; /* +1 for null terminator */
    size_t fileDataStrLen = 0;

    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        fileRecordCount = record_count(pFile->data, pFile->size);
        if (fileStartRecord == -1) {
            /* If 'File Start Record' parameter has the special
               value -1, then the write operation shall be treated
               as an append to the current end of file,
               and fileIndexRecord can be ignored. */
            fileSeekRecord = fileRecordCount;
        } else if (fileStartRecord >= 0) {
            fileSeekRecord = fileStartRecord + fileIndexRecord;
        } else {
            /* invalid file start record */
            return false;
        }
        if (fileSeekRecord > fileRecordCount) {
            /* extend the file with empty records up to the start record */
            record_len = fileSeekRecord - fileRecordCount;
            if (record_len > BACNET_FILE_RAMFS_MAX_PAD_RECORDS) {
                return false;
            }
            record = realloc(pFile->data, pFile->size + record_len);
            if (!record) {
                return false; /* out of memory */
            }
            memset(record + pFile->size, 0, record_len);
            pFile->data = record;
            pFile->size += record_len;
            fileRecordCount = fileSeekRecord;
        }
        /* sanitize the incoming record; assume from an octetstring */
        fileDataStrLen = BACNET_MIN(fileDataLen, MAX_OCTET_STRING_BYTES);
        memcpy(fileDataStr, fileData, fileDataStrLen);
        fileDataStr[fileDataStrLen] = 0; /* null-terminate */
        if (fileSeekRecord < fileRecordCount) {
            /* find the old record length */
            record = record_by_index(pFile->data, fileSeekRecord, pFile->size);
            record_offset = (size_t)(record - pFile->data);
            record_len = bacnet_strnlen(
                record,
                BACNET_MIN(
                    MAX_OCTET_STRING_BYTES,
                    pFile->size - (size_t)(record - pFile->data)));
            tail_record_len = pFile->size - (record - pFile->data) - record_len;
            /* save tail data (excluding old record's null terminator) before
               realloc (may be lost if buffer shrinks) */
            tail_data = NULL;
            tail_data_len = 0;
            if (tail_record_len > 1) {
                tail_data_len = tail_record_len - 1;
                tail_data = malloc(tail_data_len);
                if (tail_data) {
                    memcpy(tail_data, record + record_len + 1, tail_data_len);
                } else {
                    return false; /* out of memory */
                }
            }
            /* reallocate file to make room for new record
               (pFile->size already includes the old record's null terminator)
             */
            new_size = pFile->size - record_len + fileDataStrLen;
            record = realloc(pFile->data, new_size);
            if (!record) {
                free(tail_data);
                return false; /* out of memory */
            }
            pFile->data = record;
            pFile->size = new_size;
            /* The old record may be truncated by a shrinking realloc. */
            record = pFile->data + record_offset;
            /* restore tail data to new position (after new record + null
               terminator) */
            if (tail_data && tail_data_len > 0) {
                memmove(record + fileDataStrLen + 1, tail_data, tail_data_len);
                free(tail_data);
            }
        } else {
            /* extend the file by this one record */
            record = realloc(pFile->data, pFile->size + fileDataStrLen + 1);
            if (!record) {
                return false; /* out of memory */
            }
            pFile->data = record;
            record = pFile->data + pFile->size;
            pFile->size += fileDataStrLen + 1; /* +1 for the null terminator */
        }
        /* copy new record data into file */
        memmove(record, fileDataStr, fileDataStrLen);
        record[fileDataStrLen] = 0; /* null-terminate */
        status = true;
    }

    return status;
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
bool bacfile_ramfs_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen)
{
    bool status = false;
    size_t fileSeekRecord;
    struct file_data *pFile;
    char *record;
    size_t record_len;

    if (fileStartRecord < 0) {
        return false; /* invalid file start record */
    }
    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        fileSeekRecord = fileStartRecord + fileIndexRecord;
        /* seek to the start record */
        record = record_by_index(pFile->data, fileSeekRecord, pFile->size);
        if (record) {
            record_len = bacnet_strnlen(
                record,
                BACNET_MIN(
                    MAX_OCTET_STRING_BYTES,
                    pFile->size - (size_t)(record - pFile->data)));
            if (record_len <= fileDataLen) {
                /* copy the record data, which can be empty */
                memcpy(fileData, record, record_len);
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
size_t bacfile_ramfs_record_count(const char *pathname)
{
    struct file_data *pFile;
    size_t count = 0;

    pFile = bacfile_ramfs_open(pathname);
    if (pFile) {
        count = record_count(pFile->data, pFile->size);
    }

    return count;
}

/**
 * @brief Deletes the files and their data
 */
void bacfile_ramfs_deinit(void)
{
    struct file_data *pFile = NULL;

    if (File_List) {
        do {
            pFile = Keylist_Data_Pop(File_List);
            if (pFile) {
                free(pFile->data);
                free(pFile);
            }
        } while (pFile);
        Keylist_Delete(File_List);
        File_List = NULL;
    }
}

/**
 * @brief Initializes the object data
 */
void bacfile_ramfs_init(void)
{
    bacfile_write_stream_data_callback_set(bacfile_ramfs_write_stream_data);
    bacfile_read_stream_data_callback_set(bacfile_ramfs_read_stream_data);
    bacfile_write_record_data_callback_set(bacfile_ramfs_write_record_data);
    bacfile_read_record_data_callback_set(bacfile_ramfs_read_record_data);
    bacfile_file_size_callback_set(bacfile_ramfs_file_size);
    bacfile_record_count_callback_set(bacfile_ramfs_record_count);
    bacfile_file_size_set_callback_set(bacfile_ramfs_file_size_set);
    File_List = Keylist_Create();
}
