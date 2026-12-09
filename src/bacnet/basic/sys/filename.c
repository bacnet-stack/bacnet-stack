/**
 * @file
 * @brief Function for filename and path manipulation and validation
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/filename.h"

/* restrict file paths */
#ifndef BACNET_FILE_PATH_RESTRICTED
#define BACNET_FILE_PATH_RESTRICTED 1
#endif

/* maximum number of allowed directory prefixes */
#ifndef BACNET_FILE_ALLOWED_DIRS_MAX
#define BACNET_FILE_ALLOWED_DIRS_MAX 8U
#endif

/* maximum length of a normalized allowed directory prefix (including NUL) */
#ifndef BACNET_FILE_ALLOWED_DIR_LEN_MAX
#define BACNET_FILE_ALLOWED_DIR_LEN_MAX 256U
#endif

#if BACNET_FILE_PATH_RESTRICTED
static char Allowed_Dirs[BACNET_FILE_ALLOWED_DIRS_MAX]
                        [BACNET_FILE_ALLOWED_DIR_LEN_MAX];
static size_t Allowed_Dir_Count;

/**
 * @brief Return true if character is a native path separator.
 * @param c Character to test.
 * @return true if path separator.
 */
static bool is_path_sep(char c)
{
#if defined(_WIN32)
    return (c == '/') || (c == '\\');
#else
    return (c == '/');
#endif
}

/**
 * @brief Compare two path characters, normalizing separators and handling
 *  case-insensitivity on Windows.
 * @param a First character.
 * @param b Second character.
 * @return true if characters match as path characters.
 */
static bool path_char_equal(char a, char b)
{
    if (is_path_sep(a) && is_path_sep(b)) {
        return true;
    }
#if defined(_WIN32)
    return tolower((unsigned char)a) == tolower((unsigned char)b);
#else
    return a == b;
#endif
}

/**
 * @brief Validate lexical safety of a relative path (no traversal, absolute
 *  prefixes, drive letters, consecutive separators, dot segments, or control
 *  characters).
 * @param pathname Path to validate.
 * @return true if lexically safe, false otherwise.
 */
static bool filename_path_lexical_valid(const char *pathname)
{
    size_t path_len;
    size_t i;

    if (!pathname || (pathname[0] == '\0')) {
        return false;
    }
    path_len = strlen(pathname);
    for (i = 0; i < path_len; i++) {
        if ((unsigned char)pathname[i] < 0x20U) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Control characters in path are prohibited: %s\n", pathname);
            return false;
        }
    }
    /* check for relative directory traversal patterns */
    if (strstr(pathname, "..") != NULL) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "Relative paths are prohibited: %s\n",
            pathname);
        return false;
    }
    /* check for absolute or root-relative paths */
    if (is_path_sep(pathname[0])) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "Absolute paths are prohibited: %s\n",
            pathname);
        return false;
    }
#if !defined(_WIN32)
    /* on POSIX, backslash is a literal filename character, not a separator */
    if (strchr(pathname, '\\') != NULL) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Backslashes in paths are prohibited on POSIX: %s\n", pathname);
        return false;
    }
#endif
    /* check for Windows drive letters (should be relative paths only) */
    if ((path_len >= 2U) && (pathname[1] == ':')) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Windows drive letters are prohibited: %s\n", pathname);
        return false;
    }
    /* check for consecutive path separators (including mixed) */
    for (i = 1; i < path_len; i++) {
        if (is_path_sep(pathname[i - 1]) && is_path_sep(pathname[i])) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Consecutive path separators are prohibited: %s\n", pathname);
            return false;
        }
    }
    /* check for path components that are just a single dot */
    if ((strcmp(pathname, ".") == 0) ||
        ((path_len >= 2U) && (pathname[0] == '.') &&
         is_path_sep(pathname[1])) ||
        ((path_len >= 2U) && is_path_sep(pathname[path_len - 2]) &&
         (pathname[path_len - 1] == '.')) ||
        (strstr(pathname, "/./") != NULL) ||
        (strstr(pathname, "\\./") != NULL) ||
        (strstr(pathname, "/.\\") != NULL) ||
        (strstr(pathname, "\\.\\") != NULL)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Current directory references are prohibited: %s\n", pathname);
        return false;
    }

    return true;
}

/**
 * @brief Check whether a validated pathname resides inside one of the
 *  configured allowed directories.
 * @param pathname Lexically valid relative pathname.
 * @return true if pathname is inside an allowed directory (or no allowlist
 *  is configured), false otherwise.
 */
static bool filename_path_in_allowed_dirs(const char *pathname)
{
    size_t i;
    size_t j;
    size_t dir_len;
    bool match;

    if (Allowed_Dir_Count == 0U) {
        return true;
    }
    for (i = 0; i < Allowed_Dir_Count; i++) {
        dir_len = strlen(Allowed_Dirs[i]);
        match = true;
        for (j = 0; j < dir_len; j++) {
            if ((pathname[j] == '\0') ||
                !path_char_equal(pathname[j], Allowed_Dirs[i][j])) {
                match = false;
                break;
            }
        }
        /* require a separator boundary and a non-empty filename after it */
        if (match && is_path_sep(pathname[dir_len]) &&
            (pathname[dir_len + 1] != '\0')) {
            return true;
        }
    }
    debug_log_fprintf(
        DEBUG_LOG_ERROR, stderr, "Path is outside allowed directories: %s\n",
        pathname);

    return false;
}
#endif

/**
 * @brief Add a relative directory to the allowed directory list for
 *  filename_path_valid(). Trailing separators are stripped and backslashes
 *  are normalized to '/'.
 * @param dir Relative directory path to allow (e.g. "files" or "files/").
 * @return true if added (or already present), false if invalid or list is full.
 */
bool filename_allowed_dir_add(const char *dir)
{
#if BACNET_FILE_PATH_RESTRICTED
    char normalized[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    size_t len;
    size_t i;
    size_t j;
    bool same;

    if (!dir || (dir[0] == '\0')) {
        return false;
    }
    len = strlen(dir);
    while ((len > 0U) && is_path_sep(dir[len - 1])) {
        len--;
    }
    if ((len == 0U) || (len >= sizeof(normalized))) {
        return false;
    }
    for (i = 0; i < len; i++) {
        normalized[i] = is_path_sep(dir[i]) ? '/' : dir[i];
    }
    normalized[len] = '\0';
    if (!filename_path_lexical_valid(normalized)) {
        return false;
    }
    /* deduplicate */
    for (i = 0; i < Allowed_Dir_Count; i++) {
        if (strlen(Allowed_Dirs[i]) == len) {
            same = true;
            for (j = 0; j < len; j++) {
                if (!path_char_equal(Allowed_Dirs[i][j], normalized[j])) {
                    same = false;
                    break;
                }
            }
            if (same) {
                return true;
            }
        }
    }
    if (Allowed_Dir_Count >= BACNET_FILE_ALLOWED_DIRS_MAX) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Allowed directory list is full (max %u)\n",
            (unsigned)BACNET_FILE_ALLOWED_DIRS_MAX);
        return false;
    }
    memcpy(Allowed_Dirs[Allowed_Dir_Count], normalized, len + 1U);
    Allowed_Dir_Count++;
    return true;
#else
    (void)dir;
    return true;
#endif
}

/**
 * @brief Clear all entries from the allowed directory list.
 */
void filename_allowed_dir_clear(void)
{
#if BACNET_FILE_PATH_RESTRICTED
    Allowed_Dir_Count = 0U;
#endif
}

/**
 * @brief Return the number of configured allowed directories.
 * @return Number of allowed directories currently registered.
 */
size_t filename_allowed_dir_count(void)
{
#if BACNET_FILE_PATH_RESTRICTED
    return Allowed_Dir_Count;
#else
    return 0U;
#endif
}

/**
 * @brief Return whether path validation is usable for the BACnet File access
 *  services.
 * @return true if at least one allowed directory is configured, or if path
 *  restriction is compiled out. Returns false when the allowlist is empty so
 *  that callers can fail closed instead of treating an empty allowlist as
 *  allow-all.
 */
bool filename_allowed_dirs_configured(void)
{
#if BACNET_FILE_PATH_RESTRICTED
    return (Allowed_Dir_Count > 0U);
#else
    return true;
#endif
}

/**
 * @brief Return the normalized allowed directory at the given index.
 * @param index Zero-based index into the allowed directory list.
 * @return Pointer to the allowed directory string, or NULL if out of range.
 */
const char *filename_allowed_dir_get(size_t index)
{
#if BACNET_FILE_PATH_RESTRICTED
    if (index < Allowed_Dir_Count) {
        return Allowed_Dirs[index];
    }
#else
    (void)index;
#endif
    return NULL;
}

/**
 * @brief Parse a comma- or semicolon-separated list of allowed directories
 *  and add each valid entry via filename_allowed_dir_add().
 * @param dirs Delimited directory list (e.g. "files,uploads").
 * @return Number of valid directories added.
 */
size_t filename_allowed_dirs_parse(const char *dirs)
{
    size_t added = 0U;
    const char *p = dirs;
    const char *start = NULL;
    const char *end = NULL;
    char entry[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    size_t len = 0U;

    if (!dirs) {
        return 0U;
    }
    while (*p != '\0') {
        while ((*p == ',') || (*p == ';') || (*p == ' ') || (*p == '\t')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        start = p;
        while ((*p != '\0') && (*p != ',') && (*p != ';')) {
            p++;
        }
        end = p;
        while ((end > start) && ((end[-1] == ' ') || (end[-1] == '\t'))) {
            end--;
        }
        len = (size_t)(end - start);
        if ((len > 0U) && (len < sizeof(entry))) {
            memcpy(entry, start, len);
            entry[len] = '\0';
            if (filename_allowed_dir_add(entry)) {
                added++;
            }
        }
    }

    return added;
}

/**
 * @brief Remove path from filename
 * @param filename_in - input filename with path
 * @return filename without path
 */
const char *filename_remove_path(const char *filename_in)
{
    const char *filename_out = filename_in;

    /* allow the device ID to be set */
    if (filename_in) {
        filename_out = strrchr(filename_in, '\\');
        if (!filename_out) {
            filename_out = strrchr(filename_in, '/');
        }
        /* go beyond the slash */
        if (filename_out) {
            filename_out++;
        } else {
            /* no slash in filename */
            filename_out = filename_in;
        }
    }

    return filename_out;
}

/**
 * @brief Validate if pathname is valid by checking for patterns
 *  such as relative paths and absolute paths which are prohibited.
 * @param pathname Path to validate
 * @return true if valid, false if not
 */
bool filename_path_valid(const char *pathname)
{
#if BACNET_FILE_PATH_RESTRICTED
    size_t path_len;
#endif

    if (!pathname) {
        return false;
    }
    if (pathname[0] == 0) {
        return false;
    }
#if BACNET_FILE_PATH_RESTRICTED
    if (!filename_path_lexical_valid(pathname)) {
        return false;
    }
    path_len = strlen(pathname);
    if (is_path_sep(pathname[path_len - 1])) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Trailing path separator is prohibited: %s\n", pathname);
        return false;
    }
    if (!filename_path_in_allowed_dirs(pathname)) {
        return false;
    }
#endif

    return true;
}
