/**
 * @file
 * @brief Windows File object startup.
 * @details Register the stdio file backend and the Windows file-identity
 *  check. The identity check closes absolute-path, link, and junction
 *  aliases and case-insensitive names that lexical path comparison cannot
 *  see.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/sys/bstdiofs.h"
/* me! */
#include "bacfile-init.h"

/**
 * @brief Read the volume and index that identify an open file or directory.
 * @param pathname Pathname of the file or directory.
 * @param flags CreateFile() flags and attributes.
 * @param info Receives the file information.
 * @return true if the pathname exists and was identified, false otherwise.
 */
static bool file_identity(
    const char *pathname, DWORD flags, BY_HANDLE_FILE_INFORMATION *info)
{
    HANDLE handle;
    bool status;

    handle = CreateFileA(
        pathname, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, flags, NULL);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    status = (GetFileInformationByHandle(handle, info) != 0);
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
 * @brief Determine whether two names could name the same file, ignoring the
 *  case and any alternate data stream suffix.
 * @param name1 First name.
 * @param name2 Second name.
 * @return true if the names are equal, or contain a non-ASCII character whose
 *  case rules are unknown here.
 */
static bool missing_name_equal(const char *name1, const char *name2)
{
    size_t len1 = strcspn(name1, ":");
    size_t len2 = strcspn(name2, ":");
    size_t i;

    for (i = 0U; i < len1; i++) {
        if ((unsigned char)name1[i] > 0x7FU) {
            return true;
        }
    }
    for (i = 0U; i < len2; i++) {
        if ((unsigned char)name2[i] > 0x7FU) {
            return true;
        }
    }

    return (len1 == len2) && (_strnicmp(name1, name2, len1) == 0);
}

/**
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths, case-insensitive names, links, and
 *  directory junctions. Fails closed when neither file exists and the names
 *  are ambiguous.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return true if both paths resolve to the same file, false otherwise.
 */
bool bacfile_same_file(const char *path1, const char *path2)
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
    bool dirs_exist;
    bool same_name;

    if (!path1 || !path2 || (path1[0] == '\0') || (path2[0] == '\0')) {
        return false;
    }
    exists1 = file_identity(path1, FILE_ATTRIBUTE_NORMAL, &info1);
    exists2 = file_identity(path2, FILE_ATTRIBUTE_NORMAL, &info2);
    if (exists1 && exists2) {
        return file_identity_same(&info1, &info2);
    }
    if (!exists1 && !exists2 &&
        (is_reparse_point(path1) || is_reparse_point(path2))) {
        /* the target of a dangling link is unknown */
        return true;
    }
    /* One or both files may not exist yet. Compare the parent directory
       identity and the basename, so that a future file in a directory that
       is reached through a junction still matches. */
    len1 = GetFullPathNameA(path1, sizeof(full1), full1, &base1);
    len2 = GetFullPathNameA(path2, sizeof(full2), full2, &base2);
    if ((len1 >= sizeof(full1)) || (len2 >= sizeof(full2))) {
        /* the identity is unknown */
        return true;
    }
    if ((len1 == 0) || (len2 == 0)) {
        return false;
    }
    if (base1 && base2) {
        if (exists1 || exists2) {
            same_name = (_stricmp(base1, base2) == 0);
        } else {
            same_name = missing_name_equal(base1, base2);
        }
        if (!same_name) {
            return false;
        }
        saved1 = *base1;
        saved2 = *base2;
        *base1 = '\0';
        *base2 = '\0';
        dirs_exist = file_identity(full1, FILE_FLAG_BACKUP_SEMANTICS, &info1) &&
            file_identity(full2, FILE_FLAG_BACKUP_SEMANTICS, &info2);
        *base1 = saved1;
        *base2 = saved2;
        if (dirs_exist) {
            return file_identity_same(&info1, &info2);
        }
    }

    /* Final fallback when even the parent directory does not exist yet. */
    return _stricmp(full1, full2) == 0;
}

/**
 * @brief Register the stdio file backend and the Windows file-identity check.
 */
void bacfile_port_init(void)
{
    filename_path_same_file_callback_set(bacfile_same_file);
    bacfile_stdio_init();
}
