/**
 * @file
 * @brief Linux File object startup.
 * @details Register the stdio file backend and the POSIX file-identity
 *  check. The identity check closes symlink, hard-link, and absolute-path
 *  aliases that lexical path comparison cannot see.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/sys/bstdiofs.h"
/* me! */
#include "bacfile-init.h"

/**
 * @brief Split a pathname into its parent directory and basename.
 * @param pathname Input pathname.
 * @param dir Output buffer for parent directory.
 * @param dir_size Size of dir buffer in bytes (including NUL).
 * @param base Receives pointer to basename within pathname.
 * @return true if split succeeded, false otherwise.
 */
static bool split_parent_and_base(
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
static bool make_absolute_path(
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

/**
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths, redundant segments, symlinks,
 *  and hard links.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return true if both paths resolve to the same file, false otherwise.
 */
bool bacfile_same_file(const char *path1, const char *path2)
{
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
    /* One or both files may not exist yet. Compare the parent directory
       identity and the basename so a future file in an existing directory
       still matches. */
    if (split_parent_and_base(path1, dir1, sizeof(dir1), &base1) &&
        split_parent_and_base(path2, dir2, sizeof(dir2), &base2) &&
        (strcmp(base1, base2) == 0)) {
        if ((stat(dir1, &st1) == 0) && (stat(dir2, &st2) == 0)) {
            return (st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino);
        }
    }
    /* Final fallback when even the parent directory does not exist yet. */
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        if (make_absolute_path(path1, cwd, abs1, sizeof(abs1)) &&
            make_absolute_path(path2, cwd, abs2, sizeof(abs2))) {
            return strcmp(abs1, abs2) == 0;
        }
    }

    return false;
}

/**
 * @brief Register the stdio file backend and the Linux file-identity check.
 */
void bacfile_port_init(void)
{
    filename_path_same_file_callback_set(bacfile_same_file);
    bacfile_stdio_init();
}
