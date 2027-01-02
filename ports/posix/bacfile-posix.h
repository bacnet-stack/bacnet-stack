/**
 * @file
 * @brief A POSIX BACnet File Object implementation.
 * @details The public bacfile_posix_* functions enforce filename_path_valid()
 *  and the configured directory allowlist for remote BACnet AtomicReadFile,
 *  AtomicWriteFile, and File object requests. The bacfile_posix_local_*
 *  variants skip the remote directory allowlist and are only for device-local
 *  files (such as backup files or private keys) that BACnet clients cannot
 *  reach.
 * @author Steve Karg
 * @date July 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_FILE_POSIX_H
#define BACNET_FILE_POSIX_H
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"

/* maximum number of empty records added by one write past the end of a file;
   0 disables the padding */
#ifndef BACNET_FILE_POSIX_MAX_PAD_RECORDS
#define BACNET_FILE_POSIX_MAX_PAD_RECORDS 1024
#endif

/* maximum number of zero bytes added by one stream write past the end of
   a file; 0 disables the padding */
#ifndef BACNET_FILE_POSIX_MAX_PAD_BYTES
#define BACNET_FILE_POSIX_MAX_PAD_BYTES 1024
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
size_t bacfile_posix_file_size(const char *pathname);
BACNET_STACK_EXPORT
size_t bacfile_posix_record_count(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_posix_file_size_set(const char *pathname, size_t file_size);
BACNET_STACK_EXPORT
size_t bacfile_posix_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
size_t bacfile_posix_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_posix_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_posix_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen);
/* Device-local file helpers: these skip the remote directory allowlist and
   are only for device-local files that BACnet clients cannot reach. */
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_size(const char *pathname, size_t *file_size);
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_exists(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_delete(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_sync(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_rename(
    const char *pathname, const char *new_pathname);
BACNET_STACK_EXPORT
size_t bacfile_posix_local_record_count(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_posix_local_file_size_set(const char *pathname, size_t file_size);
BACNET_STACK_EXPORT
size_t bacfile_posix_local_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
size_t bacfile_posix_local_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_posix_local_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_posix_local_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
void bacfile_posix_init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
