/**
 * @file
 * @brief test POSIX filename API
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/basic/sys/filename.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(filename_tests, testFilename)
#else
static void testFilename(void)
#endif
{
    const char *data1 = "c:\\Joshua\\run";
    const char *data2 = "/home/Anna/run";
    const char *data3 = "c:\\Program Files\\Christopher\\run.exe";
    const char *data4 = "//Mary/data/run";
    const char *data5 = "bin\\run";
    const char *data6 = "run.exe";
    const char *filename = NULL;

    filename = filename_remove_path(data1);
    zassert_equal(strcmp("run", filename), 0, NULL);
    filename = filename_remove_path(data2);
    zassert_equal(strcmp("run", filename), 0, NULL);
    filename = filename_remove_path(data3);
    zassert_equal(strcmp("run.exe", filename), 0, NULL);
    filename = filename_remove_path(data4);
    zassert_equal(strcmp("run", filename), 0, NULL);
    filename = filename_remove_path(data5);
    zassert_equal(strcmp("run", filename), 0, NULL);
    filename = filename_remove_path(data6);
    zassert_equal(strcmp("run.exe", filename), 0, NULL);

    return;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(filename_tests, testFilenameValid)
#else
static void testFilenameValid(void)
#endif
{
    const char *data0 = "";
    const char *data1 = "c:\\Joshua\\run";
    const char *data2 = "/home/Anna/run";
    const char *data3 = "c:\\Program Files\\Christopher\\run.exe";
    const char *data4 = "//Mary/data/run";
    const char *data5 = "bin\\\\run";
    const char *data6 = "bin/./run";
    const char *data7 = "bin/../run";
    const char *data_valid = "certs/mycert.pem";
    bool valid = false;

    filename_allowed_dir_clear();
    filename_denied_path_clear();
    valid = filename_path_valid(NULL);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data0);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data1);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data2);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data3);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data4);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data5);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data6);
    zassert_false(valid, NULL);
    valid = filename_path_valid(data7);
    zassert_false(valid, NULL);
    /* lexical check succeeds without an allowlist, while full path check
       fails closed until an allowed directory is registered */
    zassert_true(filename_path_lexical_valid(data_valid), NULL);
    zassert_false(filename_path_valid(data_valid), NULL);
    zassert_true(filename_allowed_dir_add("certs"), NULL);
    valid = filename_path_valid(data_valid);
    zassert_true(valid, NULL);
    filename_allowed_dir_clear();

    /* additional lexical edge cases */
    zassert_false(filename_path_valid("\\Windows\\win.ini"), NULL);
    zassert_false(filename_path_valid("."), NULL);
    zassert_false(filename_path_valid("./file.bin"), NULL);
    zassert_false(filename_path_valid(".\\file.bin"), NULL);
    zassert_false(filename_path_valid("files/."), NULL);
    zassert_false(filename_path_valid("files\\."), NULL);
    zassert_false(filename_path_valid("files/"), NULL);
    zassert_false(filename_path_valid("files\\"), NULL);
    zassert_false(filename_path_valid("files/\\a.bin"), NULL);
    zassert_false(filename_path_valid("files\\/a.bin"), NULL);
    zassert_false(filename_path_valid("files/bad\nname"), NULL);

    return;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(filename_tests, testFilenameAllowedDirs)
#else
static void testFilenameAllowedDirs(void)
#endif
{
    size_t added = 0U;

    filename_allowed_dir_clear();
    filename_denied_path_clear();
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);
    /* empty allowlist fails closed */
    zassert_false(filename_path_valid("conf/secrets.ini"), NULL);
    zassert_false(filename_path_valid("files/backup_1.bin"), NULL);

    /* invalid directory registrations are rejected */
    zassert_false(filename_allowed_dir_add(NULL), NULL);
    zassert_false(filename_allowed_dir_add(""), NULL);
    zassert_false(filename_allowed_dir_add("/"), NULL);
    zassert_false(filename_allowed_dir_add("\\"), NULL);
    zassert_false(filename_allowed_dir_add("."), NULL);
    zassert_false(filename_allowed_dir_add("./"), NULL);
    zassert_false(filename_allowed_dir_add("../files"), NULL);
    zassert_false(filename_allowed_dir_add("/var/files"), NULL);
    zassert_false(filename_allowed_dir_add("C:\\files"), NULL);
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);

    /* add multiple directories and verify deduplication */
    zassert_true(filename_allowed_dir_add("files"), NULL);
    zassert_true(filename_allowed_dir_add("files/"), NULL);
    zassert_true(filename_allowed_dir_add("uploads/"), NULL);
    zassert_equal(filename_allowed_dir_count(), 2U, NULL);
    zassert_equal(strcmp(filename_allowed_dir_get(0), "files"), 0, NULL);
    zassert_equal(strcmp(filename_allowed_dir_get(1), "uploads"), 0, NULL);
    zassert_is_null(filename_allowed_dir_get(2), NULL);

    /* allowed paths */
    zassert_true(filename_path_valid("files/backup_1.bin"), NULL);
    zassert_true(filename_path_valid("files/sub/data.bin"), NULL);
    zassert_true(filename_path_valid("uploads/report.txt"), NULL);
#if defined(_WIN32)
    zassert_true(filename_path_valid("files\\backup_1.bin"), NULL);
#else
    /* on POSIX, backslash is a literal filename character, not a separator */
    zassert_false(filename_path_valid("files\\outside.bin"), NULL);
#endif

    /* disallowed paths outside allowed dirs or prefix-boundary attacks */
    zassert_false(filename_path_valid("backup_1.bin"), NULL);
    zassert_false(filename_path_valid("conf/secrets.ini"), NULL);
    zassert_false(filename_path_valid("bin/bacrp"), NULL);
    zassert_false(filename_path_valid("files_secret/key.pem"), NULL);
    zassert_false(filename_path_valid("files"), NULL);
    zassert_false(filename_path_valid("files/"), NULL);
    zassert_false(filename_path_valid("files/../bin/bacrp"), NULL);

    /* parse delimited directory list */
    filename_allowed_dir_clear();
    added = filename_allowed_dirs_parse(
        " files , uploads/; sub/dir , ../bad , /abs , . ");
    zassert_equal(added, 3U, NULL);
    zassert_equal(filename_allowed_dir_count(), 3U, NULL);
    zassert_true(filename_path_valid("files/a.bin"), NULL);
    zassert_true(filename_path_valid("uploads/b.bin"), NULL);
    zassert_true(filename_path_valid("sub/dir/c.bin"), NULL);
    zassert_false(filename_path_valid("sub/other.bin"), NULL);

    /* explicitly denied paths are flagged by filename_path_denied() while
       remaining valid for device-local backend access inside an allowed dir */
    zassert_true(filename_allowed_dir_add("certs"), NULL);
    zassert_true(filename_path_valid("certs/server_cert.pem"), NULL);
    zassert_true(filename_path_valid("certs/server_key.pem"), NULL);
    zassert_false(filename_path_denied("certs/server_key.pem"), NULL);
    zassert_true(filename_denied_path_add("certs/server_key.pem"), NULL);
    zassert_true(filename_denied_path_add("certs/server_key.pem"), NULL);
    zassert_false(filename_path_denied("certs/server_cert.pem"), NULL);
    zassert_true(filename_path_denied("certs/server_key.pem"), NULL);
    zassert_true(filename_path_valid("certs/server_key.pem"), NULL);
    filename_denied_path_clear();
    zassert_false(filename_path_denied("certs/server_key.pem"), NULL);

    filename_allowed_dir_clear();
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);

    /* parent directory extraction for relative file pathnames */
    zassert_false(filename_allowed_parent_dir_add(NULL), NULL);
    zassert_false(filename_allowed_parent_dir_add(""), NULL);
    zassert_false(filename_allowed_parent_dir_add("ca_cert.pem"), NULL);
    zassert_false(filename_allowed_parent_dir_add("/etc/ca_cert.pem"), NULL);
    zassert_false(filename_allowed_parent_dir_add("../certs/ca.pem"), NULL);
    zassert_false(filename_allowed_parent_dir_add("certs/sub/.."), NULL);
    zassert_false(filename_allowed_parent_dir_add("certs/"), NULL);
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);

    zassert_true(
        filename_allowed_parent_dir_add("certs/server_cert.pem"), NULL);
    zassert_true(filename_allowed_parent_dir_add("certs/ca_cert.pem"), NULL);
    zassert_true(filename_allowed_parent_dir_add("certs/sub/issuer.pem"), NULL);
    zassert_equal(filename_allowed_dir_count(), 2U, NULL);
    zassert_equal(strcmp(filename_allowed_dir_get(0), "certs"), 0, NULL);
    zassert_equal(strcmp(filename_allowed_dir_get(1), "certs/sub"), 0, NULL);
    zassert_true(filename_path_valid("certs/server_cert.pem"), NULL);
    zassert_true(filename_path_valid("certs/sub/issuer.pem"), NULL);
#if defined(_WIN32)
    zassert_true(
        filename_allowed_parent_dir_add("win_certs\\ca_cert.pem"), NULL);
    zassert_true(filename_allowed_parent_dir_add("mix/sub\\issuer.pem"), NULL);
    zassert_true(filename_path_valid("win_certs\\ca_cert.pem"), NULL);
    zassert_true(filename_path_valid("mix/sub\\issuer.pem"), NULL);
#else
    zassert_false(
        filename_allowed_parent_dir_add("win_certs\\ca_cert.pem"), NULL);
#endif

    filename_allowed_dir_clear();
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);
}

/**
 * @}
 */

/**
 * @brief Test the length of a pathname with a limited filename
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(filename_tests, testFilenameLengthLimit)
#else
static void testFilenameLengthLimit(void)
#endif
{
    zassert_equal(filename_length_limit(NULL, 4), 0, NULL);
    zassert_equal(filename_length_limit("", 4), 0, NULL);
    /* only the filename has a limit, and not the directory */
    zassert_equal(filename_length_limit("abcd", 4), 4, NULL);
    zassert_equal(filename_length_limit("abcde", 4), 4, NULL);
    zassert_equal(filename_length_limit("directory/abcd", 4), 14, NULL);
    zassert_equal(filename_length_limit("directory/abcde", 4), 14, NULL);
    zassert_equal(filename_length_limit("directory/abcde", 0), 10, NULL);
    /* a UTF-8 character of 2 or 3 octets is not split */
    zassert_equal(filename_length_limit("d/abc\xC3\xA9", 4), 5, NULL);
    zassert_equal(filename_length_limit("d/abc\xC3\xA9", 5), 7, NULL);
    zassert_equal(filename_length_limit("d/ab\xE2\x82\xACz", 4), 4, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(filename_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        filename_tests, ztest_unit_test(testFilename),
        ztest_unit_test(testFilenameValid),
        ztest_unit_test(testFilenameAllowedDirs),
        ztest_unit_test(testFilenameLengthLimit));

    ztest_run_test_suite(filename_tests);
}
#endif
