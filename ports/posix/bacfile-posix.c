/**
 * @file
 * @brief A POSIX BACnet File Object implementation.
 * @author Steve Karg
 * @date 2005
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ctype.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/filename.h"
/* me! */
#include "bacfile-posix.h"

/**
 * @brief Determines the file size for a given file
 * @param  pFile - file handle
 * @return  file size in bytes, or 0 if not found
 */
static long fsize(FILE *pFile)
{
    long size = 0;
    long origin = 0;

    if (pFile) {
        origin = ftell(pFile);
        fseek(pFile, 0L, SEEK_END);
        size = ftell(pFile);
        fseek(pFile, origin, SEEK_SET);
    }
    return (size);
}

/**
 * @brief Determines the file size for a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to get the size for
 * @return file size in bytes, or 0 if not found
 */
size_t bacfile_posix_local_file_size(const char *pathname)
{
    FILE *pFile = NULL;
    long file_position = 0;
    size_t file_size = 0;

    if (pathname && (pathname[0] != '\0')) {
        pFile = fopen(pathname, "rb");
        if (pFile) {
            file_position = fsize(pFile);
            if (file_position >= 0) {
                file_size = (size_t)file_position;
            }
            fclose(pFile);
        } else {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr, "Failed to open %s for reading!\n",
                pathname);
        }
    }

    return file_size;
}

/**
 * @brief Determines the file size for a given file
 * @param  pathname - name of the file to get the size for
 * @return  file size in bytes, or 0 if not found
 */
size_t bacfile_posix_file_size(const char *pathname)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return 0;
    }

    return bacfile_posix_local_file_size(pathname);
}

/**
 * @brief Shrink a file to a smaller size, keeping the leading bytes.
 *  The file is never grown, so the work is bounded by the current size.
 * @param pathname - name of the file to shrink
 * @param file_size - new size, which shall be less than the current size
 * @return true if the file now has the requested size
 */
static bool file_truncate(const char *pathname, size_t file_size)
{
    bool status = false;
    FILE *pFile = NULL;
    FILE *pScratch = NULL;
    size_t remaining = 0;
    size_t chunk_size = 0;
    uint8_t buffer[256] = { 0 };

    if (file_size >= bacfile_posix_local_file_size(pathname)) {
        return false;
    }
    pFile = fopen(pathname, "rb");
    pScratch = tmpfile();
    if (!pFile || !pScratch) {
        goto cleanup;
    }
    /* stdio cannot truncate in place, so preserve the leading bytes
       in a scratch stream before the file is reopened in truncate mode */
    remaining = file_size;
    while (remaining > 0) {
        chunk_size = (remaining > sizeof(buffer)) ? sizeof(buffer) : remaining;
        if ((fread(buffer, 1, chunk_size, pFile) != chunk_size) ||
            (fwrite(buffer, 1, chunk_size, pScratch) != chunk_size)) {
            goto cleanup;
        }
        remaining -= chunk_size;
    }
    if ((fflush(pScratch) != 0) || (fseek(pScratch, 0L, SEEK_SET) != 0)) {
        goto cleanup;
    }
    fclose(pFile);
    pFile = fopen(pathname, "wb");
    if (!pFile) {
        goto cleanup;
    }
    remaining = file_size;
    while (remaining > 0) {
        chunk_size = (remaining > sizeof(buffer)) ? sizeof(buffer) : remaining;
        if ((fread(buffer, 1, chunk_size, pScratch) != chunk_size) ||
            (fwrite(buffer, 1, chunk_size, pFile) != chunk_size)) {
            goto cleanup;
        }
        remaining -= chunk_size;
    }
    status = (fflush(pFile) == 0);

cleanup:
    if (pFile && (fclose(pFile) != 0)) {
        status = false;
    }
    if (pScratch) {
        fclose(pScratch);
    }

    return status;
}

/**
 * @brief Sets the file size property value for a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 *  Arbitrary resizing is not supported; only truncation to zero bytes,
 *  or a size equal to the current size, succeeds.
 * @param pathname - name of the file to set the size for
 * @param file_size - value of the file size property
 * @return true if the file now has the requested size
 */
bool bacfile_posix_local_file_size_set(const char *pathname, size_t file_size)
{
    FILE *pFile = NULL;
    size_t current_size = 0;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }

    /* Handle the empty-file resize as a fast path.
       Opening with "wb" truncates to zero bytes in one operation. */
    if (file_size == 0) {
        pFile = fopen(pathname, "wb");
        if (!pFile) {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr,
                "Failed to open %s for truncation during resize!\n", pathname);
            return false;
        }
        if (fclose(pFile) != 0) {
            return false;
        }

        return true;
    }

    /* Read current size and return early if no resize is needed. */
    current_size = bacfile_posix_local_file_size(pathname);
    if (file_size == current_size) {
        return true;
    }

    return false;
}

/**
 * @brief Sets the file size property value.
 *  Arbitrary resizing is not supported, because a remote peer could
 *  otherwise force an unbounded zero-fill that blocks the server and
 *  exhausts the storage. Only truncation to zero bytes, or a size equal
 *  to the current size, succeeds.
 * @param pathname - name of the file to set the size for
 * @param file_size - value of the file size property
 * @return true if the file now has the requested size
 */
bool bacfile_posix_file_size_set(const char *pathname, size_t file_size)
{
    /* Validate the input path before doing any file operations. */
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return false;
    }

    return bacfile_posix_local_file_size_set(pathname, file_size);
}

/**
 * @brief Reads stream data from a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to read from
 * @param fileStartPosition - starting position in the file
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return number of bytes read, or 0 if not successful
 */
size_t bacfile_posix_local_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen)
{
    FILE *pFile = NULL;
    size_t len = 0;

    if ((fileStartPosition < 0) || !pathname || (pathname[0] == '\0')) {
        /* invalid file start position or pathname */
        return 0;
    }
    pFile = fopen(pathname, "rb");
    if (pFile) {
        if (fileStartPosition > fsize(pFile)) {
            /* invalid file start position */
            fclose(pFile);
            return 0;
        }
        (void)fseek(pFile, fileStartPosition, SEEK_SET);
        len = fread(fileData, 1, fileDataLen, pFile);
        fclose(pFile);
    } else {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "Failed to open %s for reading!\n",
            pathname);
    }

    return len;
}

/**
 * @brief Reads stream data from a file
 * @param pathname - name of the file to read from
 * @param fileStartPosition - starting position in the file
 *  If the 'File Start Position' parameter is either less than 0
 *  or exceeds the actual file size, then an error is returned.
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return number of bytes read, or 0 if not successful
 */
size_t bacfile_posix_read_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return 0;
    }

    return bacfile_posix_local_read_stream_data(
        pathname, fileStartPosition, fileData, fileDataLen);
}

/**
 * @brief Writes stream data to a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to write to
 * @param fileStartPosition - starting position in the file
 * @param fileData - data buffer to write from
 * @param fileDataLen - size of the data buffer
 * @return number of bytes written, or 0 if not successful
 */
size_t bacfile_posix_local_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    size_t bytes_written = 0;
    FILE *pFile = NULL;
    long size = 0;

    if (!pathname || (pathname[0] == '\0')) {
        return 0;
    }
    if (fileStartPosition == 0) {
        /* open the file as a clean slate when starting at 0 */
        pFile = fopen(pathname, "wb");
    } else if (fileStartPosition == -1) {
        /* If 'File Start Position' parameter has the special
           value -1, then the write operation shall be treated
           as an append to the current end of file. */
        pFile = fopen(pathname, "ab+");
    } else if (fileStartPosition > 0) {
        /* open for update */
        pFile = fopen(pathname, "rb+");
        if (pFile) {
            /* limit the gap, which would be filled with zero bytes */
            size = (fseek(pFile, 0L, SEEK_END) == 0) ? ftell(pFile) : -1L;
            if ((size < 0) ||
                ((fileStartPosition > size) &&
                 ((fileStartPosition - size) >
                  BACNET_FILE_POSIX_MAX_PAD_BYTES))) {
                fclose(pFile);
                return 0;
            }
        }
    }
    if (pFile) {
        if (fileStartPosition != -1) {
            (void)fseek(pFile, fileStartPosition, SEEK_SET);
        }
        bytes_written = fwrite(fileData, 1, fileDataLen, pFile);
        fclose(pFile);
    } else {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "Failed to open %s for writing!\n",
            pathname);
    }

    return bytes_written;
}

/**
 * @brief Writes stream data to a file
 * @param pathname - name of the file to write to
 * @param fileStartPosition - starting position in the file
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
 * @note A write that starts more than BACNET_FILE_POSIX_MAX_PAD_BYTES past
 *  the end of the file fails.
 */
size_t bacfile_posix_write_stream_data(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return 0;
    }

    return bacfile_posix_local_write_stream_data(
        pathname, fileStartPosition, fileData, fileDataLen);
}

/**
 * @brief Copy or skip one newline-terminated record
 * @param src - source file
 * @param dst - destination file, or NULL to skip the record
 * @return true if a record was found in the source
 * @note The destination record is always newline-terminated.
 */
static bool record_line_copy(FILE *src, FILE *dst)
{
    int c;
    bool found = false;

    while ((c = getc(src)) != EOF) {
        found = true;
        if (c == '\n') {
            break;
        }
        if (dst) {
            (void)putc(c, dst);
        }
    }
    if (found && dst) {
        (void)putc('\n', dst);
    }

    return found;
}

/**
 * @brief Determines the number of records in a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file
 * @return number of records, or 0 if the file is not found
 */
size_t bacfile_posix_local_record_count(const char *pathname)
{
    FILE *pFile;
    size_t count = 0;

    if (pathname && (pathname[0] != '\0')) {
        pFile = fopen(pathname, "rb");
        if (pFile) {
            while (record_line_copy(pFile, NULL)) {
                count++;
            }
            fclose(pFile);
        }
    }

    return count;
}

/**
 * @brief Determines the number of records in a file
 * @param pathname - name of the file
 * @return number of records, or 0 if the file is not found
 */
size_t bacfile_posix_record_count(const char *pathname)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return 0;
    }

    return bacfile_posix_local_record_count(pathname);
}

/**
 * @brief Write a newline-terminated record at the current file position
 * @return true if successful
 */
static bool
record_write(FILE *pFile, const uint8_t *fileData, size_t fileDataLen)
{
    if ((fileDataLen > 0) &&
        (fwrite(fileData, 1, fileDataLen, pFile) != fileDataLen)) {
        return false;
    }

    return putc('\n', pFile) != EOF;
}

/**
 * @brief Move a block of bytes within a file, which may overlap
 * @param pFile - file opened for update
 * @param from - offset of the block
 * @param to - destination offset of the block
 * @param len - size of the block
 * @param ascending - true to copy from the start of the block (to < from),
 *  false to copy from the end of the block (to > from)
 * @return true if successful
 */
static bool file_move(FILE *pFile, long from, long to, long len, bool ascending)
{
    uint8_t buffer[256];
    long done = 0;
    long remaining;
    long offset;
    size_t chunk;

    while (done < len) {
        remaining = len - done;
        chunk = (remaining > (long)sizeof(buffer)) ? sizeof(buffer)
                                                   : (size_t)remaining;
        offset = ascending ? done : (remaining - (long)chunk);
        if ((fseek(pFile, from + offset, SEEK_SET) != 0) ||
            (fread(buffer, 1, chunk, pFile) != chunk)) {
            return false;
        }
        if ((fseek(pFile, to + offset, SEEK_SET) != 0) ||
            (fwrite(buffer, 1, chunk, pFile) != chunk)) {
            return false;
        }
        done += (long)chunk;
    }

    return true;
}

/**
 * @brief Replace a record in a file, padding with empty records
 *  if the file has fewer records than the target record.
 * @param pathname - name of the file to write to
 * @param target - record number, 0..N; fails if padding would exceed
 *  BACNET_FILE_POSIX_MAX_PAD_RECORDS
 * @param fileData - record data
 * @param fileDataLen - size of the record data
 * @return true if successful
 * @note Updates the file in place using only C stdio, so a failure
 *  part way through can leave the file partly modified.
 */
static bool record_replace(
    const char *pathname,
    size_t target,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    bool status = false;
    bool found = false;
    bool unterminated = false;
    FILE *pFile;
    size_t records = 0;
    size_t i;
    long pos = 0;
    long start = 0;
    long old_end;
    long size;
    long new_len = (long)fileDataLen + 1;
    int c;
    int last = '\n';

    /* a missing backing file is created by the first write */
    pFile = fopen(pathname, "rb+");
    if (!pFile) {
        pFile = fopen(pathname, "wb+");
    }
    if (!pFile) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "Failed to open %s for writing!\n",
            pathname);
        return false;
    }
    /* walk the records until the target record starts */
    while ((c = getc(pFile)) != EOF) {
        if (records == target) {
            found = true;
            start = pos;
            break;
        }
        pos++;
        last = c;
        if (c == '\n') {
            records++;
        }
    }
    if (!found) {
        /* append, padding with empty records up to the target */
        unterminated = (last != '\n');
        if (unterminated) {
            records++;
        }
        if ((target - records) > BACNET_FILE_POSIX_MAX_PAD_RECORDS) {
            fclose(pFile);
            return false;
        }
        status = (fseek(pFile, 0L, SEEK_END) == 0);
        if (status && unterminated) {
            status = (putc('\n', pFile) != EOF);
        }
        for (i = records; status && (i < target); i++) {
            status = (putc('\n', pFile) != EOF);
        }
        status = status && record_write(pFile, fileData, fileDataLen);
        if (fclose(pFile) != 0) {
            status = false;
        }
        return status;
    }
    /* find the end of the replaced record, and the end of the file */
    old_end = start;
    if (fseek(pFile, start, SEEK_SET) == 0) {
        while ((c = getc(pFile)) != EOF) {
            old_end++;
            if (c == '\n') {
                break;
            }
        }
    }
    status = (fseek(pFile, 0L, SEEK_END) == 0);
    size = status ? ftell(pFile) : -1L;
    if (size < old_end) {
        fclose(pFile);
        return false;
    }
    /* move the tail only if the record length changes */
    if (new_len > (old_end - start)) {
        status =
            file_move(pFile, old_end, start + new_len, size - old_end, false);
        status = status && (fseek(pFile, start, SEEK_SET) == 0) &&
            record_write(pFile, fileData, fileDataLen);
    } else {
        status = (fseek(pFile, start, SEEK_SET) == 0) &&
            record_write(pFile, fileData, fileDataLen);
        if (new_len < (old_end - start)) {
            status = status &&
                file_move(
                         pFile, old_end, start + new_len, size - old_end, true);
        }
    }
    if (fclose(pFile) != 0) {
        status = false;
    }
    if (status && (new_len < (old_end - start))) {
        size -= (old_end - start) - new_len;
        status = file_truncate(pathname, (size_t)size);
    }

    return status;
}

/**
 * @brief Append a record to the end of a file
 * @param pathname - name of the file to write to
 * @param fileData - record data
 * @param fileDataLen - size of the record data
 * @return true if successful
 */
static bool
record_append(const char *pathname, const uint8_t *fileData, size_t fileDataLen)
{
    bool status = false;
    FILE *pFile;
    long size;
    int c;

    pFile = fopen(pathname, "ab+");
    if (!pFile) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "Failed to open %s for writing!\n",
            pathname);
        return false;
    }
    if (fseek(pFile, 0L, SEEK_END) == 0) {
        size = ftell(pFile);
        status = true;
        if (size > 0) {
            /* terminate an unterminated last record */
            if (fseek(pFile, -1L, SEEK_END) == 0) {
                c = getc(pFile);
                if ((c != '\n') && (c != EOF)) {
                    if ((fseek(pFile, 0L, SEEK_END) != 0) ||
                        (putc('\n', pFile) == EOF)) {
                        status = false;
                    }
                }
            }
            if (fseek(pFile, 0L, SEEK_END) != 0) {
                status = false;
            }
        }
    }
    if (status) {
        if (fileDataLen > 0) {
            if (fwrite(fileData, 1, fileDataLen, pFile) != fileDataLen) {
                status = false;
            }
        }
        if (putc('\n', pFile) == EOF) {
            status = false;
        }
    }
    if (fclose(pFile) != 0) {
        status = false;
    }

    return status;
}

/**
 * @brief Writes record data to a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to write to
 * @param fileStartRecord - starting record in the file, 0 is the first record.
 *  If 'File Start Record' parameter has the special
 *  value -1, then the write operation shall be treated
 *  as an append to the current end of file,
 *  and fileIndexRecord can be ignored.
 *  If the parameter exceeds the actual number of records,
 *  the file is extended with empty records, up to
 *  BACNET_FILE_POSIX_MAX_PAD_RECORDS, otherwise the write fails.
 * @param fileIndexRecord - index of the record to write
 * @param fileData - record data to write; one trailing newline is ignored
 * @param fileDataLen - size of the record data
 * @return true if successful, false otherwise
 * @note The file format is one newline-terminated record per line.
 *  A record that contains a newline other than a single trailing one
 *  cannot be stored.
 */
bool bacfile_posix_local_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    if (!pathname || (pathname[0] == '\0') || (fileStartRecord < -1)) {
        return false;
    }
    if (fileDataLen > 0) {
        if (!fileData) {
            return false;
        }
        /* a single trailing newline is ignored, since one is always added */
        if (fileData[fileDataLen - 1] == '\n') {
            fileDataLen--;
        }
        if ((fileDataLen > 0) && memchr(fileData, '\n', fileDataLen)) {
            return false;
        }
    }
    if (fileStartRecord == -1) {
        /* If 'File Start Record' parameter has the special
           value -1, then the write operation shall be treated
           as an append to the current end of file. */
        return record_append(pathname, fileData, fileDataLen);
    }

    return record_replace(
        pathname, (size_t)fileStartRecord + fileIndexRecord, fileData,
        fileDataLen);
}

/**
 * @brief Writes record data to a file
 * @param pathname - name of the file to write to
 * @param fileStartRecord - starting record in the file, 0 is the first record.
 *  If 'File Start Record' parameter has the special
 *  value -1, then the write operation shall be treated
 *  as an append to the current end of file,
 *  and fileIndexRecord can be ignored.
 *  If the parameter exceeds the actual number of records,
 *  the file is extended with empty records, up to
 *  BACNET_FILE_POSIX_MAX_PAD_RECORDS, otherwise the write fails.
 * @param fileIndexRecord - index of the record to write
 * @param fileData - record data to write; one trailing newline is ignored
 * @param fileDataLen - size of the record data
 * @return true if successful, false otherwise
 * @note The file format is one newline-terminated record per line.
 *  A record that contains a newline other than a single trailing one
 *  cannot be stored.
 */
bool bacfile_posix_write_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    const uint8_t *fileData,
    size_t fileDataLen)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return false;
    }

    return bacfile_posix_local_write_record_data(
        pathname, fileStartRecord, fileIndexRecord, fileData, fileDataLen);
}

/**
 * @brief Reads record data from a device-local file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to read from
 * @param fileStartRecord - starting record in the file, 0 is the first record.
 *  If the 'File Start Record' parameter is less than 0,
 *  then an error is returned.
 * @param fileIndexRecord - index of the record to read
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return true if the record exists, false if it is
 *  at or past the end of the file, or on error
 * @note The record is returned without its newline terminator, and the
 *  remainder of the buffer is zero filled. A record longer than the
 *  buffer is truncated.
 */
bool bacfile_posix_local_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen)
{
    bool status = false;
    FILE *pFile = NULL;
    size_t i;
    size_t target;
    size_t len = 0;
    int c;

    if (!pathname || (pathname[0] == '\0') || (fileStartRecord < 0) ||
        !fileData) {
        return false;
    }
    pFile = fopen(pathname, "rb");
    if (!pFile) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "Failed to open %s for reading!\n",
            pathname);
        return false;
    }
    target = (size_t)fileStartRecord + fileIndexRecord;
    status = true;
    for (i = 0; i < target; i++) {
        if (!record_line_copy(pFile, NULL)) {
            status = false;
            break;
        }
    }
    if (status) {
        memset(fileData, 0, fileDataLen);
        status = false;
        while ((c = getc(pFile)) != EOF) {
            status = true;
            if (c == '\n') {
                break;
            }
            if (len < fileDataLen) {
                fileData[len++] = (uint8_t)c;
            }
        }
    }
    fclose(pFile);

    return status;
}

/**
 * @brief Reads record data from a file
 * @param pathname - name of the file to read from
 * @param fileStartRecord - starting record in the file, 0 is the first record.
 *  If the 'File Start Record' parameter is less than 0,
 *  then an error is returned.
 * @param fileIndexRecord - index of the record to read
 * @param fileData - data buffer to read into
 * @param fileDataLen - size of the data buffer
 * @return true if the record exists, false if it is
 *  at or past the end of the file, or on error
 * @note The record is returned without its newline terminator, and the
 *  remainder of the buffer is zero filled. A record longer than the
 *  buffer is truncated.
 */
bool bacfile_posix_read_record_data(
    const char *pathname,
    int32_t fileStartRecord,
    size_t fileIndexRecord,
    uint8_t *fileData,
    size_t fileDataLen)
{
    if (!filename_path_valid(pathname) || filename_path_denied(pathname)) {
        return false;
    }

    return bacfile_posix_local_read_record_data(
        pathname, fileStartRecord, fileIndexRecord, fileData, fileDataLen);
}

#if !defined(_WIN32)
/**
 * @brief Split a POSIX pathname into its parent directory and basename.
 * @param pathname Input pathname.
 * @param dir Output buffer for parent directory.
 * @param dir_size Size of dir buffer in bytes (including NUL).
 * @param base Receives pointer to basename within pathname.
 * @return true if split succeeded, false otherwise.
 */
static bool posix_split_parent_and_base(
    const char *pathname, char *dir, size_t dir_size, const char **base)
{
    const char *slash;
    size_t dir_len;

    if (!pathname || (pathname[0] == '\0') || !dir || (dir_size < 2U) ||
        !base) {
        return false;
    }
    slash = strrchr(pathname, '/');
    if (!slash) {
        dir[0] = '.';
        dir[1] = '\0';
        *base = pathname;
        return true;
    }
    if (slash[1] == '\0') {
        return false;
    }
    if (slash == pathname) {
        dir[0] = '/';
        dir[1] = '\0';
    } else {
        dir_len = (size_t)(slash - pathname);
        if (dir_len >= dir_size) {
            return false;
        }
        memcpy(dir, pathname, dir_len);
        dir[dir_len] = '\0';
    }
    *base = slash + 1;

    return true;
}

/**
 * @brief Build an absolute pathname by prepending cwd when pathname is
 *  relative.
 * @param pathname Input pathname.
 * @param cwd Current working directory.
 * @param out Output buffer.
 * @param out_size Size of output buffer in bytes (including NUL).
 * @return true if output buffer holds the result, false otherwise.
 */
static bool posix_make_absolute_path(
    const char *pathname, const char *cwd, char *out, size_t out_size)
{
    int written;

    if (!pathname || !cwd || !out || (out_size == 0U)) {
        return false;
    }
    if (pathname[0] == '/') {
        written = snprintf(out, out_size, "%s", pathname);
    } else {
        written = snprintf(out, out_size, "%s/%s", cwd, pathname);
    }

    return (written > 0) && ((size_t)written < out_size);
}
#endif

/**
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths, redundant segments, symlinks,
 *  hardlinks, and case-insensitive filesystems where supported by the OS.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return true if both paths resolve to the same file, false otherwise.
 */
bool bacfile_posix_same_file(const char *path1, const char *path2)
{
#if defined(_WIN32)
    HANDLE h1 = INVALID_HANDLE_VALUE;
    HANDLE h2 = INVALID_HANDLE_VALUE;
    BY_HANDLE_FILE_INFORMATION info1;
    BY_HANDLE_FILE_INFORMATION info2;
    char full1[1024];
    char full2[1024];
    size_t i;
    bool same = false;

    if (!path1 || !path2 || (path1[0] == '\0') || (path2[0] == '\0')) {
        return false;
    }
    h1 = CreateFileA(
        path1, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    h2 = CreateFileA(
        path2, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if ((h1 != INVALID_HANDLE_VALUE) && (h2 != INVALID_HANDLE_VALUE)) {
        if (GetFileInformationByHandle(h1, &info1) &&
            GetFileInformationByHandle(h2, &info2)) {
            same = (info1.dwVolumeSerialNumber == info2.dwVolumeSerialNumber) &&
                (info1.nFileIndexHigh == info2.nFileIndexHigh) &&
                (info1.nFileIndexLow == info2.nFileIndexLow);
        }
        CloseHandle(h1);
        CloseHandle(h2);
        return same;
    }
    if (h1 != INVALID_HANDLE_VALUE) {
        CloseHandle(h1);
    }
    if (h2 != INVALID_HANDLE_VALUE) {
        CloseHandle(h2);
    }
    if ((_fullpath(full1, path1, sizeof(full1)) != NULL) &&
        (_fullpath(full2, path2, sizeof(full2)) != NULL)) {
        for (i = 0U; (full1[i] != '\0') && (full2[i] != '\0'); i++) {
            if (tolower((unsigned char)full1[i]) !=
                tolower((unsigned char)full2[i])) {
                return false;
            }
        }
        return (full1[i] == '\0') && (full2[i] == '\0');
    }

    return false;
#else
    struct stat st1;
    struct stat st2;
    char dir1[1024];
    char dir2[1024];
    const char *base1 = NULL;
    const char *base2 = NULL;
    char cwd[1024];
    char abs1[1024];
    char abs2[1024];

    if (!path1 || !path2 || (path1[0] == '\0') || (path2[0] == '\0')) {
        return false;
    }
    if ((stat(path1, &st1) == 0) && (stat(path2, &st2) == 0)) {
        return (st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino);
    }
    /* One or both files may not exist yet; compare parent directory identity
       and basename so non-existent targets in existing directories match. */
    if (posix_split_parent_and_base(path1, dir1, sizeof(dir1), &base1) &&
        posix_split_parent_and_base(path2, dir2, sizeof(dir2), &base2) &&
        (strcmp(base1, base2) == 0)) {
        if ((stat(dir1, &st1) == 0) && (stat(dir2, &st2) == 0)) {
            return (st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino);
        }
    }
    /* Final fallback when even the parent directory does not exist yet. */
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        if (posix_make_absolute_path(path1, cwd, abs1, sizeof(abs1)) &&
            posix_make_absolute_path(path2, cwd, abs2, sizeof(abs2))) {
            return strcmp(abs1, abs2) == 0;
        }
    }

    return false;
#endif
}

/**
 * @brief Initializes the object data
 */
void bacfile_posix_init(void)
{
    filename_path_same_file_callback_set(bacfile_posix_same_file);
    bacfile_write_stream_data_callback_set(bacfile_posix_write_stream_data);
    bacfile_read_stream_data_callback_set(bacfile_posix_read_stream_data);
    bacfile_write_record_data_callback_set(bacfile_posix_write_record_data);
    bacfile_read_record_data_callback_set(bacfile_posix_read_record_data);
    bacfile_file_size_callback_set(bacfile_posix_file_size);
    bacfile_record_count_callback_set(bacfile_posix_record_count);
    bacfile_file_size_set_callback_set(bacfile_posix_file_size_set);
    bacfile_local_file_size_callback_set(bacfile_posix_local_file_size);
    bacfile_local_read_stream_data_callback_set(
        bacfile_posix_local_read_stream_data);
    bacfile_local_write_stream_data_callback_set(
        bacfile_posix_local_write_stream_data);
}
