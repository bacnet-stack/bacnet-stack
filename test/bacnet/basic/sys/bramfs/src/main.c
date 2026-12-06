/* @file
 * @brief tests the BACnet RAM File System (BRAMFS)
 * @date August 2025
 * @author Steve Karg <Steve Karg <skarg@users.sourceforge.net>
 * @copyright SPDX-License-Identifier: MIT
 */
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/bacstr.h>
#include <bacnet/basic/sys/bramfs.h>

static bool Realloc_Fail;
static size_t Realloc_Failure_Count;

void *bacfile_ramfs_test_realloc(void *ptr, size_t size)
{
    if (Realloc_Fail) {
        Realloc_Failure_Count++;
        return NULL;
    }

    return realloc(ptr, size);
}

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Unit Test for the BACnet RAM File System (BRAMFS)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_stream)
#else
static void test_BRAMFS_stream(void)
#endif
{
    const char *pathname = "testfile.txt";
    size_t file_size = 0;
    uint8_t null_file_data[256] = { 0 };
    uint8_t test_file_data[256] = { 0 };
    /* data less than 256 bytes */
    uint8_t file_data[] = {
        "This is a test file for the BACnet RAM File System (BRAMFS). "
        "It contains some sample data to be read and written."
    };
    uint8_t file_data_2[] = {
        "This is a second test file for the BACnet RAM File System (BRAMFS). "
        "It contains some additional sample data to be read and written."
    };
    uint8_t file_data_small[] = { "Small file data" };
    int32_t fileStartPosition = 0;

    /* Initialize the BRAMFS */
    bacfile_ramfs_init();

    file_size = bacfile_ramfs_file_size(pathname);
    zassert_equal(file_size, 0, "File size should be 0 after initialization");
    /* arbitrary resizing is rejected, and the file stays empty */
    zassert_false(
        bacfile_ramfs_file_size_set(pathname, sizeof(null_file_data)),
        "Growing the file size should fail");
    zassert_false(
        bacfile_ramfs_file_size_set(pathname, SIZE_MAX),
        "Growing the file size should fail");
    zassert_true(
        bacfile_ramfs_file_size_set(pathname, 0),
        "Setting the same file size should succeed");
    file_size = bacfile_ramfs_file_size(pathname);
    zassert_equal(file_size, 0, "File size should be 0 after failed resize");
    file_size = bacfile_ramfs_write_stream_data(
        pathname, 0, file_data, sizeof(file_data));
    zassert_equal(file_size, sizeof(file_data), "file_size=%zu", file_size);
    file_size = bacfile_ramfs_read_stream_data(
        pathname, 0, test_file_data, sizeof(test_file_data));
    zassert_equal(file_size, sizeof(file_data), "file_size=%zu", file_size);
    zassert_true(
        memcmp(test_file_data, file_data, sizeof(file_data)) == 0,
        "File data should match written data");
    /* append data to the end of the file */
    fileStartPosition = -1;
    file_size = bacfile_ramfs_write_stream_data(
        pathname, fileStartPosition, file_data_2, sizeof(file_data_2));
    zassert_equal(file_size, sizeof(file_data_2), "file_size=%zu", file_size);
    file_size = bacfile_ramfs_read_stream_data(
        pathname, sizeof(file_data), test_file_data, sizeof(test_file_data));
    zassert_equal(file_size, sizeof(file_data_2), "file_size=%zu", file_size);
    zassert_true(
        memcmp(test_file_data, file_data_2, sizeof(file_data_2)) == 0,
        "File data should match appended data");
    /* write a smaller file */
    fileStartPosition = 0;
    file_size = bacfile_ramfs_write_stream_data(
        pathname, fileStartPosition, file_data_small, sizeof(file_data_small));
    zassert_equal(
        file_size, sizeof(file_data_small), "file_size=%zu", file_size);
    file_size = bacfile_ramfs_read_stream_data(
        pathname, 0, test_file_data, sizeof(test_file_data));
    zassert_equal(
        file_size, sizeof(file_data_small), "file_size=%zu", file_size);
    zassert_true(
        memcmp(test_file_data, file_data_small, sizeof(file_data_small)) == 0,
        "File data should match smaller written data");
    file_size = bacfile_ramfs_file_size(pathname);
    zassert_equal(
        file_size, sizeof(file_data_small),
        "File size should be %u after shrinking", sizeof(file_data_small));
    /* shrink the file by writing zero at zero */
    zassert_true(
        bacfile_ramfs_file_size_set(pathname, 0),
        "Failed to set file size to 0");
    file_size = bacfile_ramfs_file_size(pathname);
    zassert_equal(file_size, 0, "File size should be 0 after shrinking");
    /* check a NULL pathname */
    file_size = bacfile_ramfs_file_size(NULL);
    zassert_equal(file_size, 0, "File size should be 0 on a null pathname");

    /* write past the end of the empty file, within the allowed padding */
    fileStartPosition = (BACNET_FILE_RAMFS_MAX_PAD_BYTES > 5)
        ? 5
        : BACNET_FILE_RAMFS_MAX_PAD_BYTES;
    file_size = bacfile_ramfs_write_stream_data(
        pathname, fileStartPosition, file_data, sizeof(file_data));
    zassert_equal(file_size, sizeof(file_data), "file_size=%zu", file_size);
    file_size = bacfile_ramfs_read_stream_data(
        pathname, fileStartPosition, test_file_data, sizeof(test_file_data));
    zassert_equal(file_size, sizeof(file_data), "file_size=%zu", file_size);
    zassert_true(
        memcmp(test_file_data, file_data, sizeof(file_data)) == 0,
        "File data should match written data at position %d",
        fileStartPosition);
    file_size = bacfile_ramfs_file_size(pathname);
    zassert_equal(
        file_size, sizeof(file_data) + fileStartPosition,
        "File size should be %u after appending",
        sizeof(file_data) + fileStartPosition);
    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for the BACnet RAM File System (BRAMFS)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_records)
#else
static void test_BRAMFS_records(void)
#endif
{
    const char *pathname = "testfile.txt";
    bool status = false;
    char record_1[] = { "This is the first record in the file." };
    char record_2[] = { "This is the second record in the file." };
    char record_3[] = { "This is the third record in the file." };
    size_t record_len = 0;

    /* Initialize the BRAMFS */
    bacfile_ramfs_init();

    /* no data in the file - expect failure */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)record_1, record_len);
    zassert_false(status, "Read record 1 should fail on empty file");

    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)record_2, record_len);
    zassert_false(status, "Read record 2 should fail on empty file");

    record_len = bacnet_strnlen(record_3, sizeof(record_3));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 2, (uint8_t *)record_3, record_len);
    zassert_false(status, "Read record 3 should fail on empty file");

    /* write the first record */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)record_1, record_len);
    zassert_true(status, "Write record 1 should succeed");
    /* read the first record */
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)record_1, record_len);
    zassert_true(status, "Read record 1 should succeed");
    zassert_true(
        memcmp(record_1, record_1, record_len) == 0,
        "Record 1 data should match written data");
    /* write the second record as an append */
    record_len = bacnet_strnlen(record_2, sizeof(record_2));
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 1, (const uint8_t *)record_2, record_len);
    zassert_true(status, "Write record 2 should succeed");
    /* read the second record */
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)record_2, record_len);
    zassert_true(status, "Read record 2 should succeed");
    zassert_true(
        memcmp(record_2, record_2, record_len) == 0,
        "Record 2 data should match written data");
    /* overwrite the third record at index 1 */
    record_len = bacnet_strnlen(record_3, sizeof(record_3));
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 1, (const uint8_t *)record_3, record_len);
    zassert_true(status, "Write record 3 should succeed");
    /* read the third record */
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)record_2, record_len);
    zassert_true(status, "Read record 2 should succeed");
    zassert_true(
        memcmp(record_2, record_3, record_len) == 0,
        "Record 2 data should match written record 3 data");
    /* read the first record again */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)record_1, record_len);
    zassert_true(status, "Read record 1 should succeed");
    zassert_true(
        memcmp(record_1, record_1, record_len) == 0,
        "Record 1 data should match written data");
    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for an empty record in the middle of a file
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_empty_record)
#else
static void test_BRAMFS_empty_record(void)
#endif
{
    const char *pathname = "testfile_empty_record.txt";
    uint8_t buffer[32] = { 0 };
    bool status;

    bacfile_ramfs_init();
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, -1, 0, (const uint8_t *)"aa", 2),
        NULL);
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, -1, 0, (const uint8_t *)"", 0),
        "Write of an empty record should succeed");
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, -1, 0, (const uint8_t *)"cc", 2),
        NULL);
    status =
        bacfile_ramfs_read_record_data(pathname, 0, 1, buffer, sizeof(buffer));
    zassert_true(status, "Empty record should be read as a record");
    zassert_equal(buffer[0], 0, NULL);
    memset(buffer, 0, sizeof(buffer));
    status =
        bacfile_ramfs_read_record_data(pathname, 0, 2, buffer, sizeof(buffer));
    zassert_true(status, "Record after the empty record should be read");
    zassert_equal(strcmp((char *)buffer, "cc"), 0, NULL);
    /* past the last record is the end of the file */
    status =
        bacfile_ramfs_read_record_data(pathname, 0, 3, buffer, sizeof(buffer));
    zassert_false(status, "Read past the last record should fail");
    /* replace the empty record, then the next record is unchanged */
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, 1, 0, (const uint8_t *)"bbb", 3),
        NULL);
    memset(buffer, 0, sizeof(buffer));
    status =
        bacfile_ramfs_read_record_data(pathname, 0, 1, buffer, sizeof(buffer));
    zassert_true(status, NULL);
    zassert_equal(strcmp((char *)buffer, "bbb"), 0, NULL);
    memset(buffer, 0, sizeof(buffer));
    status =
        bacfile_ramfs_read_record_data(pathname, 0, 2, buffer, sizeof(buffer));
    zassert_true(status, NULL);
    zassert_equal(strcmp((char *)buffer, "cc"), 0, NULL);
    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for writing a record past the end of the file
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_write_record_past_end)
#else
static void test_BRAMFS_write_record_past_end(void)
#endif
{
    const char *pathname = "testfile_past_end.txt";
    uint8_t buffer[32] = { 0 };

    bacfile_ramfs_init();
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, -1, 0, (const uint8_t *)"aa", 2),
        NULL);
    /* start equal to the record count is a write at the end */
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, 1, 0, (const uint8_t *)"bb", 2),
        NULL);
    zassert_equal(bacfile_ramfs_record_count(pathname), 2U, NULL);
    /* start past the end extends the file with empty records */
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, 4, 0, (const uint8_t *)"ee", 2),
        NULL);
    zassert_equal(bacfile_ramfs_record_count(pathname), 5U, NULL);
    zassert_true(
        bacfile_ramfs_read_record_data(pathname, 2, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(buffer[0], 0, NULL);
    zassert_true(
        bacfile_ramfs_read_record_data(pathname, 3, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(buffer[0], 0, NULL);
    zassert_true(
        bacfile_ramfs_read_record_data(pathname, 4, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(strcmp((char *)buffer, "ee"), 0, NULL);
    zassert_true(
        bacfile_ramfs_read_record_data(pathname, 1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(strcmp((char *)buffer, "bb"), 0, NULL);
    /* padding is limited */
    zassert_false(
        bacfile_ramfs_write_record_data(
            pathname, 5 + BACNET_FILE_RAMFS_MAX_PAD_RECORDS + 1, 0,
            (const uint8_t *)"zz", 2),
        NULL);
    zassert_equal(bacfile_ramfs_record_count(pathname), 5U, NULL);
    zassert_true(
        bacfile_ramfs_write_record_data(
            pathname, 5 + BACNET_FILE_RAMFS_MAX_PAD_RECORDS, 0,
            (const uint8_t *)"zz", 2),
        NULL);
    /* an empty file is padded from record 0 */
    zassert_true(
        bacfile_ramfs_write_record_data(
            "testfile_past_end_new.txt", 2, 0, (const uint8_t *)"cc", 2),
        NULL);
    zassert_equal(
        bacfile_ramfs_record_count("testfile_past_end_new.txt"), 3U, NULL);
    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for invalid file start positions in stream access
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_invalid_stream_positions)
#else
static void test_BRAMFS_invalid_stream_positions(void)
#endif
{
    const char *pathname = "testfile_invalid.txt";
    uint8_t file_data[] = { "ABCDEFGHIJ" };
    uint8_t read_buf[32] = { 0 };
    size_t len = 0;

    bacfile_ramfs_init();

    /* write initial data starting at position 0 */
    len = bacfile_ramfs_write_stream_data(
        pathname, 0, file_data, sizeof(file_data));
    zassert_equal(
        len, sizeof(file_data), "Initial write should succeed, len=%zu", len);

    /* read with negative file start position must return 0 */
    len = bacfile_ramfs_read_stream_data(
        pathname, -1, read_buf, sizeof(read_buf));
    zassert_equal(
        len, 0, "Read with fileStartPosition=-1 must return 0, got %zu", len);

    len = bacfile_ramfs_read_stream_data(
        pathname, -100, read_buf, sizeof(read_buf));
    zassert_equal(
        len, 0, "Read with fileStartPosition=-100 must return 0, got %zu", len);

    /* read with start position exceeding file size must return 0 */
    len = bacfile_ramfs_read_stream_data(
        pathname, (int32_t)sizeof(file_data) + 1, read_buf, sizeof(read_buf));
    zassert_equal(
        len, 0,
        "Read with fileStartPosition beyond file size must return 0, got %zu",
        len);

    /* write with an invalid position (not -1, 0, or >0) must return 0 */
    len = bacfile_ramfs_write_stream_data(
        pathname, -2, file_data, sizeof(file_data));
    zassert_equal(
        len, 0, "Write with fileStartPosition=-2 must return 0, got %zu", len);

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for stream writes past the end of the file
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_write_stream_past_end)
#else
static void test_BRAMFS_write_stream_past_end(void)
#endif
{
    const char *pathname = "testfile_stream_past_end.txt";
    const uint8_t data[] = { 'A', 'B', 'C', 'D' };
    uint8_t buffer[BACNET_FILE_RAMFS_MAX_PAD_BYTES + sizeof(data)] = { 0 };
    size_t len = 0;
    size_t i;

    bacfile_ramfs_init();
    len = bacfile_ramfs_write_stream_data(pathname, 0, data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);
    /* a large start position must not allocate memory */
    len = bacfile_ramfs_write_stream_data(
        pathname, INT32_MAX, data, sizeof(data));
    zassert_equal(len, 0, NULL);
    len = bacfile_ramfs_write_stream_data(
        pathname, (int32_t)(sizeof(data) + BACNET_FILE_RAMFS_MAX_PAD_BYTES + 1),
        data, sizeof(data));
    zassert_equal(len, 0, NULL);
    zassert_equal(bacfile_ramfs_file_size(pathname), sizeof(data), NULL);
    /* the largest allowed gap is zero filled */
    memset(buffer, 0xFF, sizeof(buffer));
    len = bacfile_ramfs_write_stream_data(
        pathname, (int32_t)(sizeof(data) + BACNET_FILE_RAMFS_MAX_PAD_BYTES),
        data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);
    zassert_equal(
        bacfile_ramfs_file_size(pathname),
        2 * sizeof(data) + BACNET_FILE_RAMFS_MAX_PAD_BYTES, NULL);
    len = bacfile_ramfs_read_stream_data(
        pathname, (int32_t)sizeof(data), buffer,
        BACNET_FILE_RAMFS_MAX_PAD_BYTES);
    zassert_equal(len, BACNET_FILE_RAMFS_MAX_PAD_BYTES, NULL);
    for (i = 0; i != BACNET_FILE_RAMFS_MAX_PAD_BYTES; i++) {
        zassert_equal(buffer[i], 0, "padding byte %zu not zero", i);
    }
    /* an empty write leaves an empty file, and the file is still usable */
    len = bacfile_ramfs_write_stream_data(pathname, 0, data, 0);
    zassert_equal(len, 0, NULL);
    zassert_equal(bacfile_ramfs_file_size(pathname), 0U, NULL);
    len = bacfile_ramfs_write_stream_data(pathname, -1, data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);
    zassert_equal(bacfile_ramfs_file_size(pathname), sizeof(data), NULL);
    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for overflowing stream write sizes
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_stream_write_size_overflow)
#else
static void test_BRAMFS_stream_write_size_overflow(void)
#endif
{
    const char *pathname = "testfile_write_size_overflow.txt";
    const uint8_t original_data[] = { 'A', 'B', 'C', 'D' };
    const uint8_t new_data = 'X';
    uint8_t buffer[sizeof(original_data)] = { 0 };
    size_t len = 0;

    bacfile_ramfs_init();
    len = bacfile_ramfs_write_stream_data(
        pathname, 0, original_data, sizeof(original_data));
    zassert_equal(len, sizeof(original_data), NULL);

    len = bacfile_ramfs_write_stream_data(pathname, -1, &new_data, SIZE_MAX);
    zassert_equal(len, 0, NULL);
    len = bacfile_ramfs_write_stream_data(pathname, 1, &new_data, SIZE_MAX);
    zassert_equal(len, 0, NULL);

    zassert_equal(
        bacfile_ramfs_file_size(pathname), sizeof(original_data), NULL);
    len = bacfile_ramfs_read_stream_data(pathname, 0, buffer, sizeof(buffer));
    zassert_equal(len, sizeof(original_data), NULL);
    zassert_equal(
        memcmp(buffer, original_data, sizeof(original_data)), 0, NULL);

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for stream allocation failures
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_stream_allocation_failure)
#else
static void test_BRAMFS_stream_allocation_failure(void)
#endif
{
    const char *pathname = "testfile_allocation_failure.txt";
    const uint8_t original_data[] = { 'A', 'B', 'C', 'D' };
    const uint8_t new_data[] = { '1', '2', '3', '4', '5', '6' };
    uint8_t buffer[sizeof(new_data)] = { 0 };
    size_t len = 0;

    Realloc_Failure_Count = 0;
    bacfile_ramfs_init();
    len = bacfile_ramfs_write_stream_data(
        pathname, 0, original_data, sizeof(original_data));
    zassert_equal(len, sizeof(original_data), NULL);

    Realloc_Fail = true;
    len = bacfile_ramfs_write_stream_data(
        pathname, -1, new_data, sizeof(new_data));
    Realloc_Fail = false;
    zassert_equal(Realloc_Failure_Count, 1U, NULL);
    zassert_equal(len, 0, NULL);
    zassert_equal(
        bacfile_ramfs_file_size(pathname), sizeof(original_data), NULL);
    len = bacfile_ramfs_read_stream_data(pathname, 0, buffer, sizeof(buffer));
    zassert_equal(len, sizeof(original_data), NULL);
    zassert_equal(
        memcmp(buffer, original_data, sizeof(original_data)), 0, NULL);

    Realloc_Fail = true;
    len = bacfile_ramfs_write_stream_data(
        pathname, 0, new_data, sizeof(new_data));
    Realloc_Fail = false;
    zassert_equal(Realloc_Failure_Count, 2U, NULL);
    zassert_equal(len, 0, NULL);
    zassert_equal(
        bacfile_ramfs_file_size(pathname), sizeof(original_data), NULL);
    memset(buffer, 0, sizeof(buffer));
    len = bacfile_ramfs_read_stream_data(pathname, 0, buffer, sizeof(buffer));
    zassert_equal(len, sizeof(original_data), NULL);
    zassert_equal(
        memcmp(buffer, original_data, sizeof(original_data)), 0, NULL);

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for invalid file start records in record access
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_invalid_record_positions)
#else
static void test_BRAMFS_invalid_record_positions(void)
#endif
{
    const char *pathname = "testfile_rec_invalid.txt";
    char record_1[] = { "First record." };
    uint8_t read_buf[MAX_OCTET_STRING_BYTES] = { 0 };
    size_t record_len = 0;
    bool status = false;

    bacfile_ramfs_init();

    /* write first record so file is non-empty */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)record_1, record_len);
    zassert_true(status, "Initial write_record should succeed");

    /* write_record with fileStartRecord < -1 must return false */
    status = bacfile_ramfs_write_record_data(
        pathname, -2, 0, (const uint8_t *)record_1, record_len);
    zassert_false(
        status, "write_record_data with fileStartRecord=-2 must return false");

    /* read_record with negative fileStartRecord must return false */
    status = bacfile_ramfs_read_record_data(
        pathname, -1, 0, read_buf, sizeof(read_buf));
    zassert_false(
        status, "read_record_data with fileStartRecord=-1 must return false");

    status = bacfile_ramfs_read_record_data(
        pathname, -2, 0, read_buf, sizeof(read_buf));
    zassert_false(
        status, "read_record_data with fileStartRecord=-2 must return false");

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for consecutive record appends (regression test for buffer
 * overrun)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_consecutive_appends)
#else
static void test_BRAMFS_consecutive_appends(void)
#endif
{
    const char *pathname = "testfile_consecutive.txt";
    bool status = false;
    char record_1[] = { "First appended record." };
    char record_2[] = { "Second appended record." };
    char read_buf[MAX_OCTET_STRING_BYTES] = { 0 };
    size_t record_len = 0;

    bacfile_ramfs_init();

    /* Append first record with fileStartRecord = -1 */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)record_1, record_len);
    zassert_true(status, "First append should succeed");

    /* Append second record consecutively with fileStartRecord = -1 */
    record_len = bacnet_strnlen(record_2, sizeof(record_2));
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)record_2, record_len);
    zassert_true(
        status,
        "Second consecutive append should succeed (buffer overrun bug)");

    /* Verify both records readable */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)read_buf, record_len);
    zassert_true(status, "Read first record should succeed");
    zassert_true(
        memcmp(read_buf, record_1, record_len) == 0, "First record data match");

    record_len = bacnet_strnlen(record_2, sizeof(record_2));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)read_buf, record_len);
    zassert_true(status, "Read second record should succeed");
    zassert_true(
        memcmp(read_buf, record_2, record_len) == 0,
        "Second record data match");

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for record replacement with shorter data (regression test
 * for stale memmove length causing heap OOB read)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_record_replace_shorter)
#else
static void test_BRAMFS_record_replace_shorter(void)
#endif
{
    const char *pathname = "testfile_replace.txt";
    bool status = false;
    char record_1[] = { "Original long record that is quite lengthy." };
    char record_2[] = { "Keep." };
    char record_3[] = { "Third record after replacement." };
    char read_buf[MAX_OCTET_STRING_BYTES] = { 0 };
    size_t record_len = 0;

    bacfile_ramfs_init();

    /* Write three records */
    record_len = bacnet_strnlen(record_1, sizeof(record_1));
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)record_1, record_len);
    zassert_true(status, "Write record 1 should succeed");

    record_len = bacnet_strnlen(record_2, sizeof(record_2));
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)record_2, record_len);
    zassert_true(status, "Write record 2 should succeed");

    record_len = bacnet_strnlen(record_3, sizeof(record_3));
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)record_3, record_len);
    zassert_true(status, "Write record 3 should succeed");

    /* Replace first record with much shorter data; tests stale length in
     * memmove */
    char short_record[] = { "X" };
    record_len = bacnet_strnlen(short_record, sizeof(short_record));
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)short_record, record_len);
    zassert_true(status, "Replace record 1 with shorter data should succeed");

    /* Verify all records still readable and correct */
    record_len = bacnet_strnlen(short_record, sizeof(short_record));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 0, (uint8_t *)read_buf, record_len);
    zassert_true(status, "Read replaced record should succeed");
    zassert_true(
        memcmp(read_buf, short_record, record_len) == 0,
        "Replaced record data match");

    record_len = bacnet_strnlen(record_2, sizeof(record_2));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 1, (uint8_t *)read_buf, record_len);
    zassert_true(status, "Read record 2 should succeed after replace");
    zassert_true(
        memcmp(read_buf, record_2, record_len) == 0, "Record 2 data match");

    record_len = bacnet_strnlen(record_3, sizeof(record_3));
    status = bacfile_ramfs_read_record_data(
        pathname, 0, 2, (uint8_t *)read_buf, record_len);
    zassert_true(status, "Read record 3 should succeed after replace");
    zassert_true(
        memcmp(read_buf, record_3, record_len) == 0, "Record 3 data match");

    bacfile_ramfs_deinit();
}

/**
 * @brief Unit Test for record replacement file size and record count
 *  invariants (regression test for 1-byte over-allocation per replace)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bramfs_tests, test_BRAMFS_record_replace_size)
#else
static void test_BRAMFS_record_replace_size(void)
#endif
{
    const char *pathname = "testfile_replace_size.txt";
    const char rec_hello[] = "HELLO";
    const char rec_world[] = "WORLD";
    const char rec_longer[] = "LONG_RECORD";
    const char rec_short[] = "HI";
    const char rec_end[] = "END";
    uint8_t read_buf[32] = { 0 };
    size_t expected_size = 0;
    size_t i;
    bool status = false;

    bacfile_ramfs_init();

    /* Append a single record: "HELLO\0" => 6 bytes, 1 record */
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)rec_hello, strlen(rec_hello));
    zassert_true(status, "Initial append should succeed");
    expected_size = strlen(rec_hello) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "Initial file size should be %zu", expected_size);
    zassert_equal(
        bacfile_ramfs_record_count(pathname), 1U,
        "Initial record count should be 1");

    /* Repeated same-length replace must not grow file size or record count */
    for (i = 0; i < 20; i++) {
        status = bacfile_ramfs_write_record_data(
            pathname, 0, 0, (const uint8_t *)rec_hello, strlen(rec_hello));
        zassert_true(status, "Same-length replace %zu should succeed", i);
        zassert_equal(
            bacfile_ramfs_file_size(pathname), expected_size,
            "File size must stay %zu after replace %zu", expected_size, i);
        zassert_equal(
            bacfile_ramfs_record_count(pathname), 1U,
            "Record count must stay 1 after replace %zu", i);
    }

    /* Append a second record and verify no trailing garbage bytes exist */
    status = bacfile_ramfs_write_record_data(
        pathname, -1, 0, (const uint8_t *)rec_end, strlen(rec_end));
    zassert_true(status, "Append after replaces should succeed");
    expected_size += strlen(rec_end) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "File size after append should be %zu", expected_size);
    zassert_equal(
        bacfile_ramfs_record_count(pathname), 2U,
        "Record count after append should be 2");
    memset(read_buf, 0, sizeof(read_buf));
    status = bacfile_ramfs_read_record_data(
        pathname, 1, 0, read_buf, sizeof(read_buf));
    zassert_true(status, "Reading appended record should succeed");
    zassert_equal(
        strcmp((const char *)read_buf, rec_end), 0,
        "Appended record should match without leaked bytes");

    /* Replace middle record with longer, shorter, and empty records */
    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)rec_longer, strlen(rec_longer));
    zassert_true(status, "Longer replace should succeed");
    expected_size = strlen(rec_longer) + 1 + strlen(rec_end) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "File size after longer replace should be %zu", expected_size);
    zassert_equal(bacfile_ramfs_record_count(pathname), 2U, NULL);

    status = bacfile_ramfs_write_record_data(
        pathname, 0, 0, (const uint8_t *)rec_short, strlen(rec_short));
    zassert_true(status, "Shorter replace should succeed");
    expected_size = strlen(rec_short) + 1 + strlen(rec_end) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "File size after shorter replace should be %zu", expected_size);
    zassert_equal(bacfile_ramfs_record_count(pathname), 2U, NULL);

    status =
        bacfile_ramfs_write_record_data(pathname, 0, 0, (const uint8_t *)"", 0);
    zassert_true(status, "Empty replace should succeed");
    expected_size = 1 + strlen(rec_end) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "File size after empty replace should be %zu", expected_size);
    zassert_equal(bacfile_ramfs_record_count(pathname), 2U, NULL);

    /* Replace last record and verify exact size and contents */
    status = bacfile_ramfs_write_record_data(
        pathname, 1, 0, (const uint8_t *)rec_world, strlen(rec_world));
    zassert_true(status, "Last record replace should succeed");
    expected_size = 1 + strlen(rec_world) + 1;
    zassert_equal(
        bacfile_ramfs_file_size(pathname), expected_size,
        "File size after last record replace should be %zu", expected_size);
    zassert_equal(bacfile_ramfs_record_count(pathname), 2U, NULL);
    memset(read_buf, 0, sizeof(read_buf));
    status = bacfile_ramfs_read_record_data(
        pathname, 1, 0, read_buf, sizeof(read_buf));
    zassert_true(status, NULL);
    zassert_equal(strcmp((const char *)read_buf, rec_world), 0, NULL);

    bacfile_ramfs_deinit();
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
        bramfs_tests, ztest_unit_test(test_BRAMFS_stream),
        ztest_unit_test(test_BRAMFS_records),
        ztest_unit_test(test_BRAMFS_empty_record),
        ztest_unit_test(test_BRAMFS_write_record_past_end),
        ztest_unit_test(test_BRAMFS_write_stream_past_end),
        ztest_unit_test(test_BRAMFS_invalid_stream_positions),
        ztest_unit_test(test_BRAMFS_invalid_record_positions),
        ztest_unit_test(test_BRAMFS_consecutive_appends),
        ztest_unit_test(test_BRAMFS_record_replace_shorter),
        ztest_unit_test(test_BRAMFS_record_replace_size),
        ztest_unit_test(test_BRAMFS_stream_write_size_overflow),
        ztest_unit_test(test_BRAMFS_stream_allocation_failure));

    ztest_run_test_suite(bramfs_tests);
}
#endif
