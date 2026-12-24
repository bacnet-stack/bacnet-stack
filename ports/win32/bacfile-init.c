/**
 * @file
 * @brief Windows File object startup.
 * @details Register the stdio file backend and the Windows file-identity
 *  check. The identity check closes absolute-path aliases and
 *  case-insensitive names that lexical path comparison cannot see.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <ctype.h>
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
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths and case-insensitive names.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return true if both paths resolve to the same file, false otherwise.
 */
bool bacfile_same_file(const char *path1, const char *path2)
{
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
}

/**
 * @brief Register the stdio file backend and the Windows file-identity check.
 */
void bacfile_port_init(void)
{
    filename_path_same_file_callback_set(bacfile_same_file);
    bacfile_stdio_init();
}
