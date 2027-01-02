/**
 * @file
 * @brief Linux File object startup.
 * @details Register the stdio file backend and the POSIX file-identity
 *  check. The identity check closes symlink, hard-link, and absolute-path
 *  aliases that lexical path comparison cannot see.
 * @copyright SPDX-License-Identifier: MIT
 */
/* declare readlink() and strncasecmp() when the compiler is in strict mode */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/sys/bstdiofs.h"
/* me! */
#include "bacfile-init.h"

/* maximum number of symbolic links to follow in the final path component */
#define BACFILE_SYMLINK_MAX 40U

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
 * @brief Follow the symbolic links in the final component of a pathname, so
 *  that a dangling link yields the file that opening it would create.
 * @param pathname Input pathname.
 * @param out Output buffer for the resolved pathname.
 * @param out_size Size of output buffer in bytes (including NUL).
 * @return true if output buffer holds the result, false if the result does
 *  not fit.
 * @note A chain longer than BACFILE_SYMLINK_MAX is left partly resolved,
 *  since the host refuses to open it.
 */
static bool
resolve_final_symlink(const char *pathname, char *out, size_t out_size)
{
    char target[1024];
    const char *slash;
    ssize_t target_len;
    size_t dir_len;
    unsigned depth;

    if (strlen(pathname) >= out_size) {
        return false;
    }
    strcpy(out, pathname);
    for (depth = 0U; depth < BACFILE_SYMLINK_MAX; depth++) {
        target_len = readlink(out, target, sizeof(target));
        if (target_len <= 0) {
            /* not a symbolic link, or the name does not exist */
            break;
        }
        if ((size_t)target_len >= sizeof(target)) {
            return false;
        }
        /* a relative target starts from the directory that holds the link */
        slash = strrchr(out, '/');
        dir_len = 0U;
        if (slash && (target[0] != '/')) {
            dir_len = (size_t)(slash - out) + 1U;
        }
        if ((dir_len + (size_t)target_len) >= out_size) {
            return false;
        }
        memcpy(&out[dir_len], target, (size_t)target_len);
        out[dir_len + (size_t)target_len] = '\0';
    }

    return true;
}

/**
 * @brief Get the length of a name without the trailing dots and spaces,
 *  which some file systems ignore.
 * @param name Name to measure.
 * @return length of the name.
 */
static size_t name_length(const char *name)
{
    size_t len = strlen(name);

    while ((len > 0U) && ((name[len - 1U] == '.') || (name[len - 1U] == ' '))) {
        len--;
    }

    return len;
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
 * @brief Determine whether two names in one directory could name the same
 *  file when neither exists yet.
 * @param base1 First basename.
 * @param base2 Second basename.
 * @return true if the names are equal, or if a file system that ignores case
 *  or trailing dots, normalizes Unicode, or generates short names could treat
 *  them as equal.
 * @note Without a file to inspect, the naming rules of the file system are
 *  unknown, so an ambiguous pair is reported as the same file.
 */
static bool missing_name_equal(const char *base1, const char *base2)
{
    const char *p;
    size_t len1 = name_length(base1);
    size_t len2 = name_length(base2);

    for (p = base1; *p != '\0'; p++) {
        if ((unsigned char)*p > 0x7FU) {
            return true;
        }
    }
    for (p = base2; *p != '\0'; p++) {
        if ((unsigned char)*p > 0x7FU) {
            return true;
        }
    }
    if (name_short_alias(base1, len1) || name_short_alias(base2, len2)) {
        return true;
    }

    return (len1 == len2) && (strncasecmp(base1, base2, len1) == 0);
}

/**
 * @brief Determine whether a failed stat() leaves the file unidentified,
 *  rather than showing that the pathname does not lead to a file.
 * @param error The errno value from stat().
 * @return true if a file could exist. This includes a chain of symbolic
 *  links that is too long for the host to follow.
 */
static bool identity_hidden(int error)
{
    return (error != ENOENT) && (error != ENOTDIR);
}

/**
 * @brief Determine whether two pathnames refer to the same underlying file.
 *  Resolves relative vs. absolute paths, redundant segments, symlinks,
 *  and hard links. Fails closed when neither file exists and the names
 *  are ambiguous, or when the host does not allow a path to be identified,
 *  since a hidden path could be a link to any file.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return whether both paths resolve to the same file.
 */
FILENAME_IDENTITY bacfile_path_identity(const char *path1, const char *path2)
{
    struct stat st1;
    struct stat st2;
    char file1[1024];
    char file2[1024];
    char dir1[1024];
    char dir2[1024];
    const char *base1 = NULL;
    const char *base2 = NULL;
    char cwd[1024];
    char abs1[1024];
    char abs2[1024];
    bool exists1;
    bool exists2;
    bool hidden1;
    bool hidden2;
    bool same_name;

    if (!path1 || !path2 || (path1[0] == '\0') || (path2[0] == '\0')) {
        return FILENAME_IDENTITY_UNKNOWN;
    }
    exists1 = (stat(path1, &st1) == 0);
    hidden1 = !exists1 && identity_hidden(errno);
    exists2 = (stat(path2, &st2) == 0);
    hidden2 = !exists2 && identity_hidden(errno);
    if (exists1 && exists2) {
        if ((st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino)) {
            return FILENAME_IDENTITY_SAME;
        }
        return FILENAME_IDENTITY_DIFFERENT;
    }
    if (hidden1 || hidden2) {
        /* the hidden path could be a hard link or a symbolic link to the
           other file */
        return FILENAME_IDENTITY_SAME;
    }
    /* One or both files may not exist yet. Compare the parent directory
       identity and the basename so a future file in an existing directory
       still matches. */
    if (!resolve_final_symlink(path1, file1, sizeof(file1)) ||
        !resolve_final_symlink(path2, file2, sizeof(file2))) {
        /* the identity is unknown */
        return FILENAME_IDENTITY_SAME;
    }
    if (split_parent_and_base(file1, dir1, sizeof(dir1), &base1) &&
        split_parent_and_base(file2, dir2, sizeof(dir2), &base2)) {
        if (exists1 || exists2) {
            same_name = (strcmp(base1, base2) == 0);
        } else {
            same_name = missing_name_equal(base1, base2);
        }
        if (same_name) {
            exists1 = (stat(dir1, &st1) == 0);
            hidden1 = !exists1 && identity_hidden(errno);
            exists2 = (stat(dir2, &st2) == 0);
            hidden2 = !exists2 && identity_hidden(errno);
            if (hidden1 || hidden2) {
                /* the directories could be the same */
                return FILENAME_IDENTITY_SAME;
            }
        }
        if (same_name && exists1 && exists2) {
            if ((st1.st_dev == st2.st_dev) && (st1.st_ino == st2.st_ino)) {
                return FILENAME_IDENTITY_SAME;
            }
            return FILENAME_IDENTITY_UNKNOWN;
        }
    }
    /* Final fallback when even the parent directory does not exist yet. */
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        if (make_absolute_path(file1, cwd, abs1, sizeof(abs1)) &&
            make_absolute_path(file2, cwd, abs2, sizeof(abs2)) &&
            (strcmp(abs1, abs2) == 0)) {
            return FILENAME_IDENTITY_SAME;
        }
    }

    return FILENAME_IDENTITY_UNKNOWN;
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
    struct stat file_stat;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }

    if (stat(pathname, &file_stat) == 0) {
        return S_ISREG(file_stat.st_mode);
    }

    /* no file can have a name that is too long */
    return identity_hidden(errno) && (errno != ENAMETOOLONG);
}

/**
 * @brief Removes a device-local file, or a symbolic link to a missing file.
 *  stat() follows a symbolic link, so a link to a missing file looks like a
 *  missing file. remove() removes the link and not its target.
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
 * @brief Write the cached data of one file or directory to the storage
 * @param pathname - name of the file or directory
 * @return true if the data is stored, or the file system cannot do this
 */
static bool path_sync(const char *pathname)
{
    bool status = false;
    int fd = open(pathname, O_RDONLY);

    if (fd >= 0) {
        status = (fsync(fd) == 0) || (errno == EINVAL) || (errno == ENOTSUP);
        (void)close(fd);
    }

    return status;
}

/**
 * @brief Writes the cached data of a device-local file to the storage, so
 *  that the data is not lost when the power fails.
 * @param pathname - name of the file
 * @return true if the data and the name of the file are stored
 */
bool bacfile_port_local_file_sync(const char *pathname)
{
    bool status = false;
    const char *name = NULL;
    char *dir = NULL;
    size_t len = 0;

    if (!bacfile_port_local_file_exists(pathname)) {
        return false;
    }
    status = path_sync(pathname);
    /* a new name is stored in the directory */
    name = strrchr(pathname, '/');
    len = name ? (size_t)(name - pathname) + 1U : 0U;
    dir = calloc(1, len + 2U);
    if (dir) {
        if (name) {
            memcpy(dir, pathname, len);
        } else {
            dir[0] = '.';
        }
        status = path_sync(dir) && status;
        free(dir);
    } else {
        status = false;
    }

    return status;
}

/**
 * @brief Register the stdio file backend, the local file functions of the
 *  host, and the Linux file-identity check.
 */
void bacfile_port_init(void)
{
    filename_path_identity_callback_set(bacfile_path_identity);
    bacfile_stdio_init();
    bacfile_local_file_exists_callback_set(bacfile_port_local_file_exists);
    bacfile_local_file_delete_callback_set(bacfile_port_local_file_delete);
    bacfile_local_file_sync_callback_set(bacfile_port_local_file_sync);
}
