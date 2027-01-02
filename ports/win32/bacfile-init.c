/**
 * @file
 * @brief Windows File object startup.
 * @details Register the stdio file backend and the Windows file-identity
 *  check. The identity check closes absolute-path, link, and junction
 *  aliases and case-insensitive names that lexical path comparison cannot
 *  see.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <io.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/sys/bstdiofs.h"
/* me! */
#include "bacfile-init.h"

/**
 * @brief Read the volume and index that identify an open file or directory.
 * @param pathname Pathname of the file or directory.
 * @param info Receives the file information.
 * @param hidden Receives true if the pathname could not be identified, but a
 *  file could exist.
 * @return true if the pathname exists and was identified, false otherwise.
 */
static bool file_identity(
    const char *pathname, BY_HANDLE_FILE_INFORMATION *info, bool *hidden)
{
    DWORD error;
    HANDLE handle;
    bool status;

    /* the flag allows a directory to be opened */
    handle = CreateFileA(
        pathname, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        *hidden =
            (error != ERROR_FILE_NOT_FOUND) && (error != ERROR_PATH_NOT_FOUND);
        return false;
    }
    status = (GetFileInformationByHandle(handle, info) != 0);
    *hidden = !status;
    CloseHandle(handle);

    return status;
}

/**
 * @brief Compare the identity of two files or directories.
 * @param info1 First file information.
 * @param info2 Second file information.
 * @return true if both describe the same file or directory.
 */
static bool file_identity_same(
    const BY_HANDLE_FILE_INFORMATION *info1,
    const BY_HANDLE_FILE_INFORMATION *info2)
{
    return (info1->dwVolumeSerialNumber == info2->dwVolumeSerialNumber) &&
        (info1->nFileIndexHigh == info2->nFileIndexHigh) &&
        (info1->nFileIndexLow == info2->nFileIndexLow);
}

/**
 * @brief Determine whether a pathname is itself a symbolic link or other
 *  reparse point. The link is not followed.
 * @param pathname Pathname to check.
 * @return true if the pathname is a reparse point.
 */
static bool is_reparse_point(const char *pathname)
{
    DWORD attributes = GetFileAttributesA(pathname);

    return (attributes != INVALID_FILE_ATTRIBUTES) &&
        ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0);
}

/**
 * @brief Determine whether a name has the form of an 8.3 short name that a
 *  file system generates, such as "LONGFI~1.PEM".
 * @param name Name to check.
 * @param len Length of the name.
 * @return true if the name could be generated for a file with a long name.
 */
static bool name_short_alias(const char *name, size_t len)
{
    size_t i;

    if (len > (8U + 1U + 3U)) {
        return false;
    }
    for (i = 1U; i < len; i++) {
        if ((name[i - 1U] == '~') && (name[i] >= '0') && (name[i] <= '9')) {
            return true;
        }
    }

    return false;
}

/**
 * @brief Determine whether a name of a missing file could also name a file
 *  with a different name.
 * @param name Name to check.
 * @return true if the name contains a non-ASCII character, whose case rules
 *  are unknown here, or could be a generated short name.
 */
static bool name_ambiguous(const char *name)
{
    size_t len = strlen(name);
    size_t i;

    for (i = 0U; i < len; i++) {
        if ((unsigned char)name[i] > 0x7FU) {
            return true;
        }
    }

    return name_short_alias(name, len);
}

/**
 * @brief Get the full pathname of a file, without the name of an alternate
 *  data stream, since a stream belongs to the file.
 * @param pathname Input pathname.
 * @param out Output buffer for the full pathname.
 * @param out_size Size of output buffer in bytes (including NUL).
 * @param base Receives pointer to basename within the output buffer, or NULL.
 * @return length of the pathname, 0 on error, or at least out_size if the
 *  pathname does not fit.
 */
static DWORD
full_path_get(const char *pathname, char *out, DWORD out_size, char **base)
{
    DWORD len;

    *base = NULL;
    len = GetFullPathNameA(pathname, out_size, out, base);
    if ((len > 0) && (len < out_size) && *base) {
        (*base)[strcspn(*base, ":")] = '\0';
    }

    return len;
}

/**
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths, case-insensitive names, links,
 *  directory junctions, and alternate data streams. Fails closed when neither
 *  file exists and the names are ambiguous, or when the host does not allow a
 *  path to be identified, since a hidden path could be a link to any file.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return whether both paths resolve to the same file.
 */
FILENAME_IDENTITY bacfile_path_identity(const char *path1, const char *path2)
{
    BY_HANDLE_FILE_INFORMATION info1;
    BY_HANDLE_FILE_INFORMATION info2;
    char full1[1024];
    char full2[1024];
    char saved1;
    char saved2;
    char *base1 = NULL;
    char *base2 = NULL;
    DWORD len1;
    DWORD len2;
    bool exists1;
    bool exists2;
    bool hidden1 = false;
    bool hidden2 = false;

    if (!path1 || !path2 || (path1[0] == '\0') || (path2[0] == '\0')) {
        return FILENAME_IDENTITY_UNKNOWN;
    }
    len1 = full_path_get(path1, full1, sizeof(full1), &base1);
    len2 = full_path_get(path2, full2, sizeof(full2), &base2);
    if ((len1 == 0) || (len1 >= sizeof(full1)) || (len2 == 0) ||
        (len2 >= sizeof(full2))) {
        /* the host cannot resolve the path, or the path does not fit */
        return FILENAME_IDENTITY_SAME;
    }
    exists1 = file_identity(full1, &info1, &hidden1);
    exists2 = file_identity(full2, &info2, &hidden2);
    if (exists1 && exists2) {
        return file_identity_same(&info1, &info2) ? FILENAME_IDENTITY_SAME
                                                  : FILENAME_IDENTITY_DIFFERENT;
    }
    if (hidden1 || hidden2) {
        /* the hidden path could be a hard link or a symbolic link to the
           other file */
        return FILENAME_IDENTITY_SAME;
    }
    if (!exists1 && !exists2 &&
        (is_reparse_point(full1) || is_reparse_point(full2))) {
        /* the target of a dangling link is unknown */
        return FILENAME_IDENTITY_SAME;
    }
    /* One or both files may not exist yet. Compare the parent directory
       identity and the basename, so that a future file in a directory that
       is reached through a junction still matches. */
    if (base1 && base2) {
        if ((_stricmp(base1, base2) != 0) &&
            (exists1 || exists2 ||
             (!name_ambiguous(base1) && !name_ambiguous(base2)))) {
            return FILENAME_IDENTITY_UNKNOWN;
        }
        saved1 = *base1;
        saved2 = *base2;
        *base1 = '\0';
        *base2 = '\0';
        exists1 = file_identity(full1, &info1, &hidden1);
        exists2 = file_identity(full2, &info2, &hidden2);
        *base1 = saved1;
        *base2 = saved2;
        if (hidden1 || hidden2) {
            /* the directories could be the same */
            return FILENAME_IDENTITY_SAME;
        }
        if (exists1 && exists2) {
            return file_identity_same(&info1, &info2)
                ? FILENAME_IDENTITY_SAME
                : FILENAME_IDENTITY_UNKNOWN;
        }
    }

    /* Final fallback when even the parent directory does not exist yet. */
    return (_stricmp(full1, full2) == 0) ? FILENAME_IDENTITY_SAME
                                         : FILENAME_IDENTITY_UNKNOWN;
}

/**
 * @brief Reports whether a device-local file exists.
 *  A write-only file exists even when it cannot be opened for reading.
 * @param pathname - name of the file to test
 * @return true if the path is a regular file, or if the host does not allow
 *  the path to be checked. false if the file is missing, or is not a file.
 */
bool bacfile_port_local_file_exists(const char *pathname)
{
    BY_HANDLE_FILE_INFORMATION info;
    struct stat file_stat;
    bool hidden = false;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }
    if (stat(pathname, &file_stat) == 0) {
        return (file_stat.st_mode & _S_IFMT) == _S_IFREG;
    }

    /* stat() does not tell a missing file from one without access */
    return !file_identity(pathname, &info, &hidden) && hidden;
}

/**
 * @brief Removes a device-local file.
 * @param pathname - name of the file to remove
 * @return true if nothing remains at the pathname, also when the file was
 *  missing before. false if the pathname is not a file, or cannot be removed.
 */
bool bacfile_port_local_file_delete(const char *pathname)
{
    struct stat file_stat;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }
    if ((stat(pathname, &file_stat) == 0) &&
        !bacfile_port_local_file_exists(pathname)) {
        /* a directory or a device */
        return false;
    }
    if (remove(pathname) == 0) {
        return true;
    }

    return errno == ENOENT;
}

/**
 * @brief Writes the cached data of a device-local file to the storage, so
 *  that the data is not lost when the power fails.
 * @param pathname - name of the file
 * @return true if the data is stored
 */
bool bacfile_port_local_file_sync(const char *pathname)
{
    bool status = false;
    FILE *pFile = NULL;

    if (!bacfile_port_local_file_exists(pathname)) {
        return false;
    }
    pFile = fopen(pathname, "rb+");
    if (pFile) {
        status = (_commit(_fileno(pFile)) == 0);
        fclose(pFile);
    } else {
        /* This process cannot write to the file, for example because it is
           read-only, so there is no data to store. */
        status = (_doserrno == ERROR_ACCESS_DENIED);
    }

    return status;
}

/**
 * @brief Register the stdio file backend, the local file functions of the
 *  host, and the Windows file-identity check.
 */
void bacfile_port_init(void)
{
    filename_path_identity_callback_set(bacfile_path_identity);
    bacfile_stdio_init();
    bacfile_local_file_exists_callback_set(bacfile_port_local_file_exists);
    bacfile_local_file_delete_callback_set(bacfile_port_local_file_delete);
    bacfile_local_file_sync_callback_set(bacfile_port_local_file_sync);
}
