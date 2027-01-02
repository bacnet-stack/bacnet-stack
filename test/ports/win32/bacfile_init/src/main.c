/**
 * @file
 * @brief Validation tests for the Windows file-identity check
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <zephyr/ztest.h>
#include <bacnet/basic/sys/filename.h>
#include <bacnet/basic/sys/bstdiofs.h>
#include <bacfile-init.h>

static const char *Key = "private\\key.tmp";
static const uint8_t Data[] = { 'D', 'A', 'T', 'A' };

/**
 * @brief Remove the files and directories of the tests.
 */
static void test_files_remove(void)
{
    (void)DeleteFileA("files\\alias.tmp");
    (void)DeleteFileA("files\\other.tmp");
    /* this removes a junction, and not its target */
    (void)RemoveDirectoryA("files\\keys");
    (void)RemoveDirectoryA("files\\dangling.tmp");
    (void)RemoveDirectoryA("target");
    (void)DeleteFileA("private\\key.tmp");
    (void)RemoveDirectoryA("private");
    (void)RemoveDirectoryA("files");
}

/**
 * @brief Create the directories of a test, and deny the private key.
 */
static void test_files_create(void)
{
    test_files_remove();
    zassert_true(CreateDirectoryA("files", NULL) != 0, NULL);
    zassert_true(CreateDirectoryA("private", NULL) != 0, NULL);
    filename_allowed_dir_clear();
    filename_denied_path_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    zassert_true(filename_denied_path_add(Key), NULL);
    bacfile_port_init();
}

/**
 * @brief Write a file without the remote checks.
 */
static void test_file_write(const char *pathname)
{
    zassert_equal(
        bacfile_stdio_local_write_stream_data(pathname, 0, Data, sizeof(Data)),
        sizeof(Data), NULL);
}

/**
 * @brief Test the local file functions of the host: exists, delete, and sync
 */
static void test_local_file_functions(void)
{
    const char *other = "files\\other.tmp";
    size_t size = 0;

    test_files_create();
    zassert_false(bacfile_port_local_file_exists(NULL), NULL);
    zassert_false(bacfile_port_local_file_exists(""), NULL);
    zassert_false(bacfile_port_local_file_exists(other), NULL);
    zassert_false(bacfile_port_local_file_sync(NULL), NULL);
    zassert_false(bacfile_port_local_file_sync(other), NULL);
    test_file_write(other);
    zassert_true(bacfile_port_local_file_exists(other), NULL);
    zassert_true(bacfile_port_local_file_sync(other), NULL);
    zassert_true(bacfile_stdio_local_file_size(other, &size), NULL);
    zassert_equal(size, sizeof(Data), NULL);
    /* a directory is not a file, and is not removed */
    zassert_false(bacfile_port_local_file_exists("files"), NULL);
    zassert_false(bacfile_port_local_file_delete("files"), NULL);
    zassert_false(bacfile_port_local_file_delete(NULL), NULL);
    zassert_false(bacfile_port_local_file_delete(""), NULL);
    zassert_true(bacfile_port_local_file_delete(other), NULL);
    zassert_false(bacfile_port_local_file_exists(other), NULL);
    /* nothing remains at the pathname of a missing file */
    zassert_true(bacfile_port_local_file_delete(other), NULL);
    test_files_remove();
}

/**
 * @brief Check that a remote write through an alias is refused.
 */
static void test_alias_denied(const char *pathname)
{
    zassert_true(filename_path_denied(pathname), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(pathname, 0, Data, sizeof(Data)), 0U,
        NULL);
}

static void test_existing_file(void)
{
    char full[1024];
    DWORD len;

    test_files_create();
    test_file_write(Key);
    test_file_write("files\\other.tmp");
    len = GetFullPathNameA(Key, sizeof(full), full, NULL);
    zassert_true((len > 0) && (len < sizeof(full)), NULL);
    zassert_equal(
        bacfile_path_identity(full, Key), FILENAME_IDENTITY_SAME, NULL);
    zassert_equal(
        bacfile_path_identity("PRIVATE/Key.TMP", Key), FILENAME_IDENTITY_SAME,
        NULL);
    zassert_equal(
        bacfile_path_identity("files/other.tmp", Key),
        FILENAME_IDENTITY_DIFFERENT, NULL);
    zassert_false(filename_path_denied("files/other.tmp"), NULL);

    /* hard link */
    zassert_true(CreateHardLinkA("files\\alias.tmp", Key, NULL) != 0, NULL);
    test_alias_denied("files/alias.tmp");
    /* alternate data streams that do not exist */
    zassert_true(filename_path_denied("private/key.tmp:stream"), NULL);
    zassert_true(filename_path_denied("files/alias.tmp:stream"), NULL);
    zassert_false(filename_path_denied("files/other.tmp:stream"), NULL);
    test_files_remove();
}

static void test_missing_file(void)
{
    test_files_create();
    zassert_equal(
        system("cmd /c mklink /J files\\keys private > nul"), 0, NULL);

    /* the junction leads to the directory of the missing denied file */
    test_alias_denied("files/keys/key.tmp");
    test_alias_denied("files/keys/KEY.tmp");
    test_alias_denied("files/keys/key.tmp:stream");
    zassert_equal(GetFileAttributesA(Key), INVALID_FILE_ATTRIBUTES, NULL);
    zassert_false(filename_path_denied("files/keys/other.tmp"), NULL);
    zassert_false(filename_path_denied("files/key.tmp"), NULL);

    /* the junction also leads to the file when it exists */
    test_file_write(Key);
    test_alias_denied("files/keys/key.tmp");
    test_files_remove();
}

static void test_short_name(void)
{
    test_files_create();
    /* the host can generate the denied short name for a long name */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("files\\LONGFI~1.TMP"), NULL);
    test_alias_denied("files/longfilename.tmp");
    /* the host ignores a trailing dot */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("files\\key.tmp"), NULL);
    test_alias_denied("files/key.tmp.");
    zassert_false(filename_path_denied("files/other.tmp"), NULL);
    test_files_remove();
}

static void test_dangling_link(void)
{
    test_files_create();
    zassert_true(CreateDirectoryA("target", NULL) != 0, NULL);
    zassert_equal(
        system("cmd /c mklink /J files\\dangling.tmp target > nul"), 0, NULL);
    zassert_true(RemoveDirectoryA("target") != 0, NULL);

    /* the target is unknown while the denied file does not exist */
    test_alias_denied("files/dangling.tmp");
    test_files_remove();
}

static void test_text_normalize(void)
{
    /* compare only the text, without the host check */
    filename_path_identity_callback_set(NULL);

    /* drive prefix with a root */
    filename_denied_path_clear();
    zassert_true(
        filename_denied_path_add("C:\\\\certs\\.\\sub\\..\\key.pem"), NULL);
    zassert_true(filename_path_denied("c:/CERTS/key.pem"), NULL);
    zassert_true(filename_path_denied("C:/../certs/key.pem"), NULL);
    zassert_false(filename_path_denied("D:/certs/key.pem"), NULL);
    zassert_false(filename_path_denied("C:certs/key.pem"), NULL);
    zassert_false(filename_path_denied("certs/key.pem"), NULL);

    /* drive prefix without a root */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("C:certs\\key.pem"), NULL);
    zassert_true(filename_path_denied("c:certs/./key.pem"), NULL);
    zassert_false(filename_path_denied("C:/certs/key.pem"), NULL);
    zassert_false(filename_denied_path_add("C:"), NULL);
    zassert_false(filename_denied_path_add("C:\\"), NULL);

    /* network share */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("\\\\server\\share\\key.pem"), NULL);
    zassert_true(filename_path_denied("//SERVER/share/sub/../key.pem"), NULL);
    zassert_true(filename_path_denied("//server/share/../key.pem"), NULL);
    zassert_true(filename_path_denied("//server//share/../../key.pem"), NULL);
    zassert_false(filename_path_denied("//server/other/../key.pem"), NULL);
    zassert_false(filename_path_denied("/server/share/key.pem"), NULL);
    zassert_false(filename_denied_path_add("//server/share"), NULL);
    zassert_false(filename_denied_path_add("//server/share/.."), NULL);

    /* device path */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("//./C:/certs/key.pem"), NULL);
    zassert_true(
        filename_path_denied("\\\\.\\C:\\..\\c:\\certs\\key.pem"), NULL);
    zassert_false(filename_path_denied("//./D:/certs/key.pem"), NULL);

    /* relative path with mixed separators and case */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(".\\certs/key.pem"), NULL);
    zassert_true(filename_path_denied("Certs\\KEY.pem"), NULL);
    zassert_false(filename_path_denied("certs/cert.pem"), NULL);
    filename_denied_path_clear();
}

void test_main(void)
{
    char workspace[64];
    unsigned i;
    bool created = false;

    /* the tests create and remove files, so use a new directory to keep the
       files of the user */
    for (i = 0; (i < 100) && !created; i++) {
        (void)snprintf(
            workspace, sizeof(workspace), "test_bacfile_init_%lu_%u",
            (unsigned long)GetCurrentProcessId(), i);
        created = (CreateDirectoryA(workspace, NULL) != 0);
    }
    if (!created || !SetCurrentDirectoryA(workspace)) {
        printf("Unable to create the test directory\n");
        exit(1);
    }
    ztest_test_suite(
        bacfile_init_tests, ztest_unit_test(test_existing_file),
        ztest_unit_test(test_missing_file), ztest_unit_test(test_short_name),
        ztest_unit_test(test_dangling_link),
        ztest_unit_test(test_local_file_functions),
        ztest_unit_test(test_text_normalize));

    ztest_run_test_suite(bacfile_init_tests);
    filename_allowed_dir_clear();
    filename_denied_path_clear();
    /* a directory that is not empty stays for inspection */
    if (SetCurrentDirectoryA("..")) {
        (void)RemoveDirectoryA(workspace);
    }
}
