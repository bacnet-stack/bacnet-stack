/**
 * @file
 * @brief Function for filename and path manipulation and validation
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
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

/* maximum number of denied exact paths */
#ifndef BACNET_FILE_DENIED_PATHS_MAX
#define BACNET_FILE_DENIED_PATHS_MAX 8U
#endif

/* stored as configured, since the platform identity callback needs the path
   that the host opens */
static char Denied_Paths[BACNET_FILE_DENIED_PATHS_MAX]
                        [BACNET_FILE_ALLOWED_DIR_LEN_MAX];
static size_t Denied_Path_Count;
static filename_path_identity_cb Path_Identity_Callback;

#if BACNET_FILE_PATH_RESTRICTED
static char Allowed_Dirs[BACNET_FILE_ALLOWED_DIRS_MAX]
                        [BACNET_FILE_ALLOWED_DIR_LEN_MAX];
static size_t Allowed_Dir_Count;
#endif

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

#if BACNET_FILE_PATH_RESTRICTED
/**
 * @brief Validate lexical safety of a relative path (no traversal, absolute
 *  prefixes, drive letters, consecutive separators, dot segments, or control
 *  characters).
 * @param pathname Path to validate.
 * @return true if lexically safe, false otherwise.
 */
bool filename_path_lexical_valid(const char *pathname)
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
 *  configured allowed directories. Fails closed when no allowed directories
 *  are configured.
 * @param pathname Lexically valid relative pathname.
 * @return true if pathname is inside an allowed directory, false otherwise.
 */
static bool filename_path_in_allowed_dirs(const char *pathname)
{
    size_t i;
    size_t j;
    size_t dir_len;
    bool match;

    if (Allowed_Dir_Count == 0U) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "No allowed directories configured; rejecting path: %s\n",
            pathname);
        return false;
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
#else
bool filename_path_lexical_valid(const char *pathname)
{
    return (pathname != NULL) && (pathname[0] != '\0');
}
#endif

/**
 * @brief Lexically normalize a file pathname by normalizing separators,
 *  collapsing consecutive separators, removing "." segments, and folding
 *  ".." segments where possible.
 * @param pathname Input pathname to normalize.
 * @param out Output buffer for normalized pathname.
 * @param out_size Size of output buffer in bytes (including NUL).
 * @return true if normalized successfully to a non-empty file path,
 *  false if invalid or output buffer is too small.
 */
static bool
filename_path_normalize(const char *pathname, char *out, size_t out_size)
{
    size_t len;
    size_t pos = 0U;
    size_t prefix_len = 0U;
    size_t out_len = 0U;
    size_t seg_begin;
    size_t seg_len;
    size_t prev_begin;
    size_t prev_len;
    size_t need;
    size_t i;
    bool is_absolute = false;

    if (!pathname || (pathname[0] == '\0') || !out || (out_size < 2U)) {
        return false;
    }
    len = strlen(pathname);
    if (is_path_sep(pathname[len - 1U])) {
        return false;
    }
    for (i = 0U; i < len; i++) {
        if ((unsigned char)pathname[i] < 0x20U) {
            return false;
        }
    }

    /* Handle root separator ("/") or, on Windows, a drive prefix
       (e.g. "C:/" or "C:"). "C:" is an ordinary name on other systems. */
#if defined(_WIN32)
    if ((len >= 2U) && isalpha((unsigned char)pathname[0]) &&
        (pathname[1] == ':')) {
        if ((2U + 1U) >= out_size) {
            return false;
        }
        out[0] = pathname[0];
        out[1] = ':';
        prefix_len = 2U;
        pos = 2U;
        if ((pos < len) && is_path_sep(pathname[pos])) {
            out[prefix_len++] = '/';
            is_absolute = true;
            while ((pos < len) && is_path_sep(pathname[pos])) {
                pos++;
            }
        }
    } else
#endif
        if (is_path_sep(pathname[0])) {
#if defined(_WIN32)
        if ((len >= 2U) && is_path_sep(pathname[1])) {
            if ((2U + 1U) >= out_size) {
                return false;
            }
            out[0] = '/';
            out[1] = '/';
            prefix_len = 2U;
            while ((pos < len) && is_path_sep(pathname[pos])) {
                pos++;
            }
            /* ".." does not go above the server and share names, or above
               the "." or "?" of a device path */
            for (i = 0U; (i < 2U) && (pos < len); i++) {
                seg_begin = pos;
                while ((pos < len) && !is_path_sep(pathname[pos])) {
                    pos++;
                }
                seg_len = pos - seg_begin;
                if ((prefix_len + seg_len + 1U) >= out_size) {
                    return false;
                }
                memcpy(&out[prefix_len], &pathname[seg_begin], seg_len);
                prefix_len += seg_len;
                out[prefix_len++] = '/';
                while ((pos < len) && is_path_sep(pathname[pos])) {
                    pos++;
                }
                if ((i == 0U) && (seg_len == 1U) &&
                    ((pathname[seg_begin] == '.') ||
                     (pathname[seg_begin] == '?'))) {
                    break;
                }
            }
        } else
#endif
        {
            out[0] = '/';
            prefix_len = 1U;
        }
        is_absolute = true;
        while ((pos < len) && is_path_sep(pathname[pos])) {
            pos++;
        }
    }

    out_len = prefix_len;
    while (pos < len) {
        while ((pos < len) && is_path_sep(pathname[pos])) {
            pos++;
        }
        if (pos >= len) {
            break;
        }
        seg_begin = pos;
        while ((pos < len) && !is_path_sep(pathname[pos])) {
            pos++;
        }
        seg_len = pos - seg_begin;
        if ((seg_len == 1U) && (pathname[seg_begin] == '.')) {
            continue;
        }
        if ((seg_len == 2U) && (pathname[seg_begin] == '.') &&
            (pathname[seg_begin + 1U] == '.')) {
            if (out_len > prefix_len) {
                prev_begin = out_len;
                while ((prev_begin > prefix_len) &&
                       (out[prev_begin - 1U] != '/')) {
                    prev_begin--;
                }
                prev_len = out_len - prev_begin;
                if (!((prev_len == 2U) && (out[prev_begin] == '.') &&
                      (out[prev_begin + 1U] == '.'))) {
                    if (prev_begin > prefix_len) {
                        out_len = prev_begin - 1U;
                    } else {
                        out_len = prefix_len;
                    }
                    continue;
                }
            }
            if (is_absolute) {
                continue;
            }
        }
        need = seg_len + ((out_len > prefix_len) ? 1U : 0U);
        if ((out_len + need) >= out_size) {
            return false;
        }
        if (out_len > prefix_len) {
            out[out_len++] = '/';
        }
        memcpy(&out[out_len], &pathname[seg_begin], seg_len);
        out_len += seg_len;
    }

    if (out_len == prefix_len) {
        return false;
    }
    /* Reject a result whose final segment is ".." (directory, not a file) */
    prev_begin = out_len;
    while ((prev_begin > prefix_len) && (out[prev_begin - 1U] != '/')) {
        prev_begin--;
    }
    prev_len = out_len - prev_begin;
    if ((prev_len == 2U) && (out[prev_begin] == '.') &&
        (out[prev_begin + 1U] == '.')) {
        return false;
    }

    out[out_len] = '\0';
    return true;
}

/**
 * @brief Register an optional platform callback to determine whether two
 *  pathnames refer to the same underlying file (e.g., resolving relative vs.
 *  absolute paths, symlinks, hardlinks, or case-insensitive filesystems).
 * @param cb Callback function, or NULL to clear.
 */
void filename_path_identity_callback_set(filename_path_identity_cb cb)
{
    Path_Identity_Callback = cb;
}

/**
 * @brief Ask the platform whether two pathnames refer to the same file.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return the platform result, or unknown when there is no callback.
 */
static FILENAME_IDENTITY
filename_path_identity(const char *path1, const char *path2)
{
    if (!Path_Identity_Callback) {
        return FILENAME_IDENTITY_UNKNOWN;
    }

    return Path_Identity_Callback(path1, path2);
}

/**
 * @brief Compare the text of two normalized pathnames.
 * @param path1 First pathname.
 * @param path2 Second pathname.
 * @return true if the pathnames are equal under the host path rules.
 */
static bool filename_path_text_equal(const char *path1, const char *path2)
{
    size_t i;

    for (i = 0; (path1[i] != '\0') && (path2[i] != '\0'); i++) {
        if (!path_char_equal(path1[i], path2[i])) {
            return false;
        }
    }

    return path1[i] == path2[i];
}

/**
 * @brief Log that the platform check refused a pathname. The platform also
 *  refuses a pathname when it cannot rule out a match.
 * @param pathname Pathname as requested.
 * @param denied_path Denied path as configured.
 */
static void
filename_path_identity_log(const char *pathname, const char *denied_path)
{
    debug_log_fprintf(
        DEBUG_LOG_ERROR, stderr,
        "Path resolves to denied file, or the host cannot tell them apart "
        "(check that %s is accessible): %s\n",
        denied_path, pathname);
}

/**
 * @brief Check whether a pathname matches one denied path, and log the reason.
 * @param pathname Pathname as requested.
 * @param normalized Normalized pathname, or NULL if it has no normalized form.
 * @param denied_path Denied path as configured.
 * @return true if the pathname matches, or if a match cannot be ruled out.
 */
static bool filename_path_denied_match(
    const char *pathname, const char *normalized, const char *denied_path)
{
    char denied[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    FILENAME_IDENTITY identity;

    /* compare the paths as written first, because folding ".." changes
       the file that is named when the previous segment is a symlink */
    identity = filename_path_identity(pathname, denied_path);
    if (identity == FILENAME_IDENTITY_SAME) {
        filename_path_identity_log(pathname, denied_path);
        return true;
    }
    if (identity == FILENAME_IDENTITY_DIFFERENT) {
        return false;
    }
    if (!normalized ||
        !filename_path_normalize(denied_path, denied, sizeof(denied))) {
        /* nothing shows that the files are different */
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Path is malformed, so it cannot be compared with denied path: "
            "%s\n",
            pathname);
        return true;
    }
    if (filename_path_text_equal(normalized, denied)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "Path is explicitly denied: %s\n",
            pathname);
        return true;
    }

    /* the platform cannot resolve redundant segments below a directory
       that does not exist */
    if (filename_path_identity(normalized, denied) == FILENAME_IDENTITY_SAME) {
        filename_path_identity_log(pathname, denied_path);
        return true;
    }

    return false;
}

/**
 * @brief Normalize a pathname of any length.
 * @param pathname Pathname to normalize.
 * @param buffer Buffer for a pathname that fits into it.
 * @param buffer_size Size of buffer.
 * @param storage Receives memory for a longer pathname, or NULL. The caller
 *  frees it.
 * @return normalized pathname, or NULL if it has no normalized form.
 */
static const char *filename_path_normalize_any(
    const char *pathname, char *buffer, size_t buffer_size, char **storage)
{
    const size_t size = strlen(pathname) + 2U;

    *storage = NULL;
    if (filename_path_normalize(pathname, buffer, buffer_size)) {
        return buffer;
    }
    if (size <= buffer_size) {
        return NULL;
    }
    *storage = calloc(1, size);
    if (*storage && filename_path_normalize(pathname, *storage, size)) {
        return *storage;
    }

    return NULL;
}

/**
 * @brief Check whether a pathname matches an explicitly denied path.
 *  Remains active even when BACNET_FILE_PATH_RESTRICTED is 0.
 * @param pathname Pathname to check.
 * @return true if pathname is explicitly denied, or if it is malformed and
 *  cannot be compared with a denied path, false otherwise.
 */
bool filename_path_denied(const char *pathname)
{
    char buffer[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    char *storage = NULL;
    const char *normalized = NULL;
    size_t i;
    bool status = false;

    if (!pathname || (pathname[0] == '\0') || (Denied_Path_Count == 0)) {
        return false;
    }
    normalized =
        filename_path_normalize_any(pathname, buffer, sizeof(buffer), &storage);
    for (i = 0; !status && (i < Denied_Path_Count); i++) {
        status =
            filename_path_denied_match(pathname, normalized, Denied_Paths[i]);
    }
    free(storage);

    return status;
}

/**
 * @brief Check whether the name of a pathname is an explicitly denied path.
 *  This does not find a link to a denied file. Use it only to remove or to
 *  rename a device-local pathname, which changes the link and not the denied
 *  file. Use filename_path_denied() before a file is opened.
 * @param pathname Pathname to check.
 * @return true if the normalized names are equal, or if a pathname cannot be
 *  compared, false otherwise.
 */
bool filename_path_denied_name(const char *pathname)
{
    char buffer[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    char denied[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    char *storage = NULL;
    const char *normalized = NULL;
    size_t i = 0;
    bool status = false;

    if (!pathname || (pathname[0] == '\0') || (Denied_Path_Count == 0)) {
        return false;
    }
    normalized =
        filename_path_normalize_any(pathname, buffer, sizeof(buffer), &storage);
    status = !normalized;
    for (i = 0; !status && (i < Denied_Path_Count); i++) {
        status =
            !filename_path_normalize(Denied_Paths[i], denied, sizeof(denied)) ||
            filename_path_text_equal(normalized, denied);
    }
    free(storage);

    return status;
}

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
 * @brief Extract the parent directory from a relative file pathname and add
 *  it to the allowed directory list via filename_allowed_dir_add().
 * @param pathname Relative file pathname (e.g. "certs/ca_cert.pem").
 * @return true if parent directory was added (or already present),
 *  false if pathname is invalid, has no parent directory, or list is full.
 */
bool filename_allowed_parent_dir_add(const char *pathname)
{
#if BACNET_FILE_PATH_RESTRICTED
    char dir[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    size_t len;
    size_t last_sep = 0U;
    size_t i;
    bool found_sep = false;

    if (!filename_path_lexical_valid(pathname)) {
        return false;
    }
    len = strlen(pathname);
    for (i = 0; i < len; i++) {
        if (is_path_sep(pathname[i])) {
            last_sep = i;
            found_sep = true;
        }
    }
    if (!found_sep || (last_sep == 0U) || (last_sep + 1U >= len) ||
        (last_sep >= sizeof(dir))) {
        return false;
    }
    memcpy(dir, pathname, last_sep);
    dir[last_sep] = '\0';
    return filename_allowed_dir_add(dir);
#else
    (void)pathname;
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
 * @brief Add a file path to the denied path list so BACnet File object
 *  access rejects it (e.g., private keys stored alongside public certificates).
 *  Remains active even when BACNET_FILE_PATH_RESTRICTED is 0.
 * @param pathname Path to deny.
 * @return true if added (or already present), false if invalid or list is full.
 */
bool filename_denied_path_add(const char *pathname)
{
    char normalized[BACNET_FILE_ALLOWED_DIR_LEN_MAX];
    size_t len;
    size_t i;

    if (!filename_path_normalize(pathname, normalized, sizeof(normalized))) {
        return false;
    }
    len = strlen(pathname);
    if (len >= sizeof(Denied_Paths[0])) {
        return false;
    }
    /* deduplicate by the path as written, since two paths that normalize
       to the same text can name different files */
    for (i = 0; i < Denied_Path_Count; i++) {
        if (strcmp(Denied_Paths[i], pathname) == 0) {
            return true;
        }
    }
    if (Denied_Path_Count >= BACNET_FILE_DENIED_PATHS_MAX) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "Denied path list is full (max %u)\n",
            (unsigned)BACNET_FILE_DENIED_PATHS_MAX);
        return false;
    }
    memcpy(Denied_Paths[Denied_Path_Count], pathname, len + 1U);
    Denied_Path_Count++;
    return true;
}

/**
 * @brief Clear all entries from the denied path list.
 */
void filename_denied_path_clear(void)
{
    Denied_Path_Count = 0U;
}

/**
 * @brief Remove path from filename
 * @param filename_in - input filename with path
 * @return filename without path
 */
const char *filename_remove_path(const char *filename_in)
{
    const char *filename_out = filename_in;
    const char *last_bslash = NULL;
    const char *last_fslash = NULL;

    /* allow the device ID to be set */
    if (filename_in) {
        last_bslash = strrchr(filename_in, '\\');
        last_fslash = strrchr(filename_in, '/');
        if (last_bslash && last_fslash) {
            filename_out =
                (last_bslash > last_fslash) ? last_bslash : last_fslash;
        } else if (last_bslash) {
            filename_out = last_bslash;
        } else {
            filename_out = last_fslash;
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
 * @brief Find how much of a pathname to keep so that its filename, without
 *  the directory, is not longer than a limit. Use it before a suffix is
 *  added to the pathname. A UTF-8 character is not split.
 * @param pathname Path with an optional directory.
 * @param name_max Largest number of octets in the filename.
 * @return number of octets of pathname to keep.
 */
size_t filename_length_limit(const char *pathname, size_t name_max)
{
    size_t name = 0;
    size_t len = 0;

    if (!pathname) {
        return 0;
    }
    for (len = 0; pathname[len] != '\0'; len++) {
        if (is_path_sep(pathname[len])) {
            name = len + 1;
        }
    }
    if ((len - name) > name_max) {
        len = name + name_max;
        while ((len > name) &&
               (((unsigned char)pathname[len] & 0xC0) == 0x80)) {
            len--;
        }
    }

    return len;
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
