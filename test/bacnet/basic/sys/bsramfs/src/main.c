/* @file
 * @brief tests the BACnet RAM File System (BSRAMFS)
 * @date August 2025
 * @author Steve Karg <Steve Karg <skarg@users.sourceforge.net>
 * @copyright SPDX-License-Identifier: MIT
 */
#include <limits.h>
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/bacstr.h>
#include <bacnet/basic/sys/bsramfs.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Unit Test for the BACnet static RAM File System (BSRAMFS)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BSRAMFS_stream)
#else
static void test_BSRAMFS_stream(void)
#endif
{
    /* static storage: bacfile_sramfs_add() stores the pointer for the
       lifetime of the program, so this cannot be a stack variable */
    static struct bacnet_file_sramfs_data file_data[3] = {
        { 0, NULL, "testfile1.txt", NULL },
        { 0, NULL, "testfile2.txt", NULL },
        { 0, NULL, "testfile3.txt", NULL }
    };
    size_t file_size = 0, i = 0;
    uint8_t test_file_data[256] = { 0 };
    /* static storage: referenced via file_data[].data after this function
       returns, so these cannot be stack variables */
    /* data less than 256 bytes */
    static uint8_t file_data_1[] = {
        "This is a first test file for the BACnet RAM File System (BSRAMFS). "
        "It contains some sample data to be read and written."
    };
    static uint8_t file_data_2[] = {
        "This is a second test file for the BACnet RAM File System (BSRAMFS). "
        "It contains some additional sample data to be read and written."
    };
    static uint8_t file_data_3[] = { "Small file data" };

    /* Initialize the BSRAMFS */
    bacfile_sramfs_init();
    for (i = 0; i < ARRAY_SIZE(file_data); i++) {
        file_size = bacfile_sramfs_file_size(file_data[i].pathname);
        zassert_equal(
            file_size, 0, "File size should be 0 after initialization");
    }
    /* add static files to the file system */
    file_data[0].data = (char *)file_data_1;
    file_data[0].size = sizeof(file_data_1);
    zassert_true(
        bacfile_sramfs_add(&file_data[0]), "Failed to add file_data[0]");
    file_data[1].data = (char *)file_data_2;
    file_data[1].size = sizeof(file_data_2);
    zassert_true(
        bacfile_sramfs_add(&file_data[1]), "Failed to add file_data[1]");
    file_data[2].data = (char *)file_data_3;
    file_data[2].size = sizeof(file_data_3);
    zassert_true(
        bacfile_sramfs_add(&file_data[2]), "Failed to add file_data[2]");
    /* read back the files and check the data */
    file_size = bacfile_sramfs_read_stream_data(
        file_data[0].pathname, 0, test_file_data, sizeof(test_file_data));
    zassert_equal(file_size, sizeof(file_data_1), "file_size=%zu", file_size);
    zassert_true(
        memcmp(test_file_data, file_data_1, sizeof(file_data_1)) == 0,
        "File data should match!");
}

/**
 * @brief Unit Test for the BACnet RAM File System (BSRAMFS)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BSRAMFS_records)
#else
static void test_BSRAMFS_records(void)
#endif
{
    /* static storage: bacfile_sramfs_add() stores the pointer for the
       lifetime of the program, so this cannot be a stack variable */
    static char records[] = "This is the first record in the file.\0"
                            "This is the second record in the file.\0"
                            "\0"
                            "This is the fourth record in the file.";
    static struct bacnet_file_sramfs_data file_data[1] = {
        { sizeof(records), records, "testfile.txt", NULL }
    };
    bool status = false;
    const char *pathname = file_data[0].pathname;
    char record_1[MAX_OCTET_STRING_BYTES] = { 0 };
    char record_2[MAX_OCTET_STRING_BYTES] = { 0 };
    char record_3[MAX_OCTET_STRING_BYTES] = { 0 };

    /* Initialize the BSRAMFS */
    bacfile_sramfs_init();

    /* no data in the file - expect failure */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)record_1, sizeof(record_1));
    zassert_false(status, "Read record 1 should fail on empty file");

    status = bacfile_sramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)record_2, sizeof(record_2));
    zassert_false(status, "Read record 2 should fail on empty file");

    status = bacfile_sramfs_read_record_data(
        pathname, 0, 2, (uint8_t *)record_3, sizeof(record_3));
    zassert_false(status, "Read record 3 should fail on empty file");

    /* add the static file with records */
    bacfile_sramfs_add(&file_data[0]);

    /* read the first record */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)record_1, sizeof(record_1));
    zassert_true(status, "Read record 1 should succeed");
    /* read the second record */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)record_2, sizeof(record_2));
    zassert_true(status, "Read record 2 should succeed");
    /* read the third record */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 2, (uint8_t *)record_3, sizeof(record_3));
    zassert_true(status, "Read record 3 should succeed");
    zassert_equal(record_3[0], 0, "Record 3 is empty");
    zassert_equal(bacfile_sramfs_record_count(pathname), 4U, NULL);
    /* the empty record is a record, and the records after it are readable */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 3, (uint8_t *)record_3, sizeof(record_3));
    zassert_true(status, "Read record 4 should succeed");
    zassert_equal(
        strcmp(record_3, "This is the fourth record in the file."), 0, NULL);
    /* past the last record is the end of the file */
    status = bacfile_sramfs_read_record_data(
        pathname, 0, 4, (uint8_t *)record_3, sizeof(record_3));
    zassert_false(status, "Read record 5 should fail");
    status = bacfile_sramfs_read_record_data(
        pathname, 3, 1, (uint8_t *)record_3, sizeof(record_3));
    zassert_false(status, "Read record 3+1 should fail");
}

/**
 * @brief Unit Test for invalid file start positions in BSRAMFS stream/record
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BSRAMFS_invalid_positions)
#else
static void test_BSRAMFS_invalid_positions(void)
#endif
{
    /* static storage: referenced via stream_file/record_file .data after
       this function returns, so these cannot be stack variables */
    static uint8_t raw_data[] = { "HELLO" };
    /* records: two null-terminated strings */
    static char rec_data[] = "First record.\0Second record.";
    /* static storage: bacfile_sramfs_add() stores the pointer for the
       lifetime of the program, so this cannot be a stack variable */
    static struct bacnet_file_sramfs_data stream_file = {
        sizeof(raw_data), (char *)raw_data, "invalid_stream.txt", NULL
    };
    static struct bacnet_file_sramfs_data record_file = {
        sizeof(rec_data), rec_data, "invalid_record.txt", NULL
    };
    uint8_t read_buf[64] = { 0 };
    size_t len = 0;
    bool status = false;

    bacfile_sramfs_init();
    zassert_true(bacfile_sramfs_add(&stream_file), "Failed to add stream_file");
    zassert_true(bacfile_sramfs_add(&record_file), "Failed to add record_file");

    /* read_stream with negative start position must return 0 */
    len = bacfile_sramfs_read_stream_data(
        stream_file.pathname, -1, read_buf, sizeof(read_buf));
    zassert_equal(
        len, 0, "read_stream with fileStartPosition=-1 must return 0, got %zu",
        len);

    len = bacfile_sramfs_read_stream_data(
        stream_file.pathname, -100, read_buf, sizeof(read_buf));
    zassert_equal(
        len, 0,
        "read_stream with fileStartPosition=-100 must return 0, got %zu", len);

    /* read_stream with start position exceeding file size must return 0 */
    len = bacfile_sramfs_read_stream_data(
        stream_file.pathname, (int32_t)stream_file.size + 1, read_buf,
        sizeof(read_buf));
    zassert_equal(
        len, 0,
        "read_stream with position beyond file size must return 0, got %zu",
        len);

    /* read_record with negative fileStartRecord must return false */
    status = bacfile_sramfs_read_record_data(
        record_file.pathname, -1, 0, read_buf, sizeof(read_buf));
    zassert_false(
        status, "read_record with fileStartRecord=-1 must return false");

    status = bacfile_sramfs_read_record_data(
        record_file.pathname, -2, 0, read_buf, sizeof(read_buf));
    zassert_false(
        status, "read_record with fileStartRecord=-2 must return false");

    len = bacfile_sramfs_read_stream_data(
        stream_file.pathname, 1, read_buf, SIZE_MAX);
    zassert_equal(
        len, stream_file.size - 1,
        "read_stream with large fileDataLen must clamp to remaining bytes");
    zassert_true(
        memcmp(read_buf, raw_data + 1, stream_file.size - 1) == 0,
        "read_stream clamped data mismatch");

    len = bacfile_sramfs_read_stream_data(stream_file.pathname, 0, NULL, 4);
    zassert_equal(len, 0, "read_stream with NULL buffer must return 0");

    len = bacfile_sramfs_read_stream_data(
        stream_file.pathname, (int32_t)stream_file.size, NULL, 0);
    zassert_equal(len, 0, "read_stream at EOF with NULL buffer must return 0");

    status = bacfile_sramfs_read_record_data(
        record_file.pathname, 1, SIZE_MAX, read_buf, sizeof(read_buf));
    zassert_false(
        status, "read_record with overflowing index must return false");

    status = bacfile_sramfs_read_record_data(
        record_file.pathname, 0, 0, NULL, sizeof(read_buf));
    zassert_false(
        status, "read_record with NULL buffer must return false");
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(bramfs_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        bramfs_tests, ztest_unit_test(test_BSRAMFS_stream),
        ztest_unit_test(test_BSRAMFS_records),
        ztest_unit_test(test_BSRAMFS_invalid_positions));

    ztest_run_test_suite(bramfs_tests);
}
#endif
