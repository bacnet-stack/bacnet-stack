/**
 * @file
 * @brief A stdio BACnet File object implementation.
 * @details The public bacfile_stdio_* functions enforce filename_path_valid(),
 *  the configured directory allowlist, and the denied paths for remote BACnet
 *  AtomicReadFile, AtomicWriteFile, and File object requests. The
 *  bacfile_stdio_local_* variants skip the allowlist and the denied paths, so
 *  they can open a denied file such as a private key. They are only for
 *  device-local access, and never for a pathname from a BACnet client.
 * @author Steve Karg
 * @date July 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_FILE_STDIO_H
#define BACNET_FILE_STDIO_H
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"

/* maximum number of empty records added by one write past the end of a file;
   0 disables the padding.
   BACNET_FILE_POSIX_MAX_PAD_RECORDS is the deprecated name. */
#ifndef BACNET_FILE_STDIO_MAX_PAD_RECORDS
#ifdef BACNET_FILE_POSIX_MAX_PAD_RECORDS
#define BACNET_FILE_STDIO_MAX_PAD_RECORDS BACNET_FILE_POSIX_MAX_PAD_RECORDS
#else
#define BACNET_FILE_STDIO_MAX_PAD_RECORDS 1024
#endif
#endif

/* maximum number of zero bytes added by one stream write past the end of
   a file; 0 disables the padding.
   BACNET_FILE_POSIX_MAX_PAD_BYTES is the deprecated name. */
#ifndef BACNET_FILE_STDIO_MAX_PAD_BYTES
#ifdef BACNET_FILE_POSIX_MAX_PAD_BYTES
#define BACNET_FILE_STDIO_MAX_PAD_BYTES BACNET_FILE_POSIX_MAX_PAD_BYTES
#else
#define BACNET_FILE_STDIO_MAX_PAD_BYTES 1024
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
size_t bacfile_stdio_file_size(const char *pathname);
BACNET_STACK_EXPORT
size_t bacfile_stdio_record_count(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_stdio_file_size_set(const char *pathname, size_t file_size);
BACNET_STACK_EXPORT
size_t bacfile_stdio_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
size_t bacfile_stdio_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_stdio_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_stdio_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen);
/* Device-local file helpers: these skip the remote directory allowlist and
   the denied path check, so they can open a denied file. Use them only for
   device-local access, and never with a pathname from a BACnet client. */
BACNET_STACK_EXPORT
bool bacfile_stdio_local_file_size(const char *pathname, size_t *file_size);
BACNET_STACK_EXPORT
bool bacfile_stdio_local_file_rename(
    const char *pathname, const char *new_pathname);
BACNET_STACK_EXPORT
size_t bacfile_stdio_local_record_count(const char *pathname);
BACNET_STACK_EXPORT
bool bacfile_stdio_local_file_size_set(const char *pathname, size_t file_size);
BACNET_STACK_EXPORT
size_t bacfile_stdio_local_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
size_t bacfile_stdio_local_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_stdio_local_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen);
BACNET_STACK_EXPORT
bool bacfile_stdio_local_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen);
/* An application on a host with a bacfile-init.h shall call
   bacfile_port_init() instead, which also registers the file-identity check
   and the local functions that need the host: exists, delete, and sync.
   Without that check, only the text of a denied path is compared. */
BACNET_STACK_EXPORT
void bacfile_stdio_init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
