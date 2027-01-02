/**
 * @file
 * @brief A POSIX BACnet File Object implementation.
 * @author Steve Karg
 * @date 2005
 * @copyright SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#if defined(_WIN32)
#include <io.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <unistd.h>
#define BACNET_FILE_POSIX_FSYNC 1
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
 * @brief Determines the file size for a device-local file, distinguishing
 *  an accessible empty file from a missing or unreadable file.
 *  Skips the remote BACnet File directory allowlist; use only for
 *  device-local files that BACnet clients cannot reach.
 * @param pathname - name of the file to get the size for
 * @param file_size - receives the file size in bytes when the file is readable
 * @return true if the file was opened and its size determined, false otherwise
 */
bool bacfile_posix_local_file_size(const char *pathname, size_t *file_size)
{
    FILE *pFile = NULL;
    long file_position = 0;
    bool status = false;

    if (file_size) {
        *file_size = 0;
    }
    if (pathname && (pathname[0] != '\0')) {
        pFile = fopen(pathname, "rb");
        if (pFile) {
            file_position = fsize(pFile);
            if (file_position >= 0) {
                if (file_size) {
                    *file_size = (size_t)file_position;
                }
                status = true;
            }
            fclose(pFile);
        } else {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr, "Failed to open %s for reading!\n",
                pathname);
        }
    }

    return status;
}

/**
 * @brief Reports whether a device-local file exists.
 *  A write-only file exists even when it cannot be opened for reading.
 * @param pathname - name of the file to test
 * @return true if the path exists
 */
bool bacfile_posix_local_file_exists(const char *pathname)
{
    struct stat file_stat;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }
    if (stat(pathname, &file_stat) != 0) {
        return false;
    }
#ifdef S_ISREG
    return S_ISREG(file_stat.st_mode);
#else
    /* MSVC provides stat() without S_ISREG. */
    return true;
#endif
}

/**
 * @brief Removes a device-local file, or a symbolic link to a missing file.
 *  stat() follows a symbolic link, so a link to a missing file looks like a
 *  missing file. remove() removes the link and not its target.
 * @param pathname - name of the file to remove
 * @return true if nothing remains at the pathname, also when the file was
 *  missing before. false if the pathname is not a file, or cannot be removed.
 */
bool bacfile_posix_local_file_delete(const char *pathname)
{
    struct stat file_stat;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }
    if ((stat(pathname, &file_stat) == 0) &&
        !bacfile_posix_local_file_exists(pathname)) {
        /* a directory or a device */
        return false;
    }
    if (remove(pathname) == 0) {
        return true;
    }

    return errno == ENOENT;
}

#ifdef BACNET_FILE_POSIX_FSYNC
/**
 * @brief Write the cached data of one file or directory to the storage
 * @param pathname - name of the file or directory
 * @return true if the data is stored, or the file system cannot do this
 */
static bool posix_path_sync(const char *pathname)
{
    bool status = false;
    int fd = open(pathname, O_RDONLY);

    if (fd >= 0) {
        status = (fsync(fd) == 0) || (errno == EINVAL);
        (void)close(fd);
    }

    return status;
}
#endif

/**
 * @brief Writes the cached data of a device-local file to the storage, so
 *  that the data is not lost when the power fails.
 * @param pathname - name of the file
 * @return true if the data is stored. Also true on a system that has no
 *  function to do this.
 */
bool bacfile_posix_local_file_sync(const char *pathname)
{
    bool status = false;
#ifdef BACNET_FILE_POSIX_FSYNC
    const char *name = NULL;
    char *dir = NULL;
    size_t len = 0;
#elif defined(_WIN32)
    FILE *pFile = NULL;
#endif

    if (!bacfile_posix_local_file_exists(pathname)) {
        return false;
    }
#ifdef BACNET_FILE_POSIX_FSYNC
    status = posix_path_sync(pathname);
    /* A new name is stored in the directory. Not each file system can sync
       a directory, so that is not a failure. */
    name = strrchr(pathname, '/');
    len = name ? (size_t)(name - pathname) + 1U : 0U;
    dir = calloc(1, len + 2U);
    if (dir) {
        if (name) {
            memcpy(dir, pathname, len);
        } else {
            dir[0] = '.';
        }
        (void)posix_path_sync(dir);
        free(dir);
    }
#elif defined(_WIN32)
    pFile = fopen(pathname, "rb+");
    if (pFile) {
        status = (_commit(_fileno(pFile)) == 0);
        fclose(pFile);
    }
#else
    status = true;
#endif

    return status;
}

/**
 * @brief Renames a device-local file. The file keeps its data, permissions,
 *  and owner.
 * @param pathname - name of the file to rename
 * @param new_pathname - new name, in the same directory. No file shall have
 *  this name, because some systems replace that file and others fail.
 * @return true if the file was renamed
 */
bool bacfile_posix_local_file_rename(
    const char *pathname, const char *new_pathname)
{
    if (!pathname || (pathname[0] == '\0') || !new_pathname ||
        (new_pathname[0] == '\0')) {
        return false;
    }

    return rename(pathname, new_pathname) == 0;
}

/**
 * @brief Determines the file size for a given file
 * @param  pathname - name of the file to get the size for
 * @return  file size in bytes, or 0 if not found
 */
size_t bacfile_posix_file_size(const char *pathname)
{
    size_t file_size = 0;

    if (!filename_path_valid(pathname)) {
        return 0;
    }
    (void)bacfile_posix_local_file_size(pathname, &file_size);

    return file_size;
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
    size_t current_size = 0;
    size_t remaining = 0;
    size_t chunk_size = 0;
    uint8_t buffer[256] = { 0 };

    if (!bacfile_posix_local_file_size(pathname, &current_size) ||
        (file_size >= current_size)) {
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
    if (bacfile_posix_local_file_size(pathname, &current_size) &&
        (file_size == current_size)) {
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
    if (!filename_path_valid(pathname)) {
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
    if (!filename_path_valid(pathname)) {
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
        /* fclose() writes the buffered data, so it can lose the write */
        if (fclose(pFile) != 0) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr, "Failed to write %s!\n", pathname);
            bytes_written = 0;
        }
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
    if (!filename_path_valid(pathname)) {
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
    if (!filename_path_valid(pathname)) {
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
    if (!filename_path_valid(pathname)) {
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
    if (!filename_path_valid(pathname)) {
        return false;
    }

    return bacfile_posix_local_read_record_data(
        pathname, fileStartRecord, fileIndexRecord, fileData, fileDataLen);
}

/**
 * @brief Initializes the object data
 */
void bacfile_posix_init(void)
{
    bacfile_write_stream_data_callback_set(bacfile_posix_write_stream_data);
    bacfile_read_stream_data_callback_set(bacfile_posix_read_stream_data);
    bacfile_write_record_data_callback_set(bacfile_posix_write_record_data);
    bacfile_read_record_data_callback_set(bacfile_posix_read_record_data);
    bacfile_file_size_callback_set(bacfile_posix_file_size);
    bacfile_record_count_callback_set(bacfile_posix_record_count);
    bacfile_file_size_set_callback_set(bacfile_posix_file_size_set);
    bacfile_local_file_size_callback_set(bacfile_posix_local_file_size);
    bacfile_local_file_exists_callback_set(bacfile_posix_local_file_exists);
    bacfile_local_file_delete_callback_set(bacfile_posix_local_file_delete);
    bacfile_local_file_rename_callback_set(bacfile_posix_local_file_rename);
    bacfile_local_file_sync_callback_set(bacfile_posix_local_file_sync);
    bacfile_local_file_size_set_callback_set(bacfile_posix_local_file_size_set);
    bacfile_local_read_stream_data_callback_set(
        bacfile_posix_local_read_stream_data);
    bacfile_local_write_stream_data_callback_set(
        bacfile_posix_local_write_stream_data);
}
