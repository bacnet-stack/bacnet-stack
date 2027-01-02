/**
 * @file
 * @brief Validation tests for the stdio BACnet File object backend
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* a build that sets both names of a limit can use different values */
#if defined(BACNET_FILE_POSIX_MAX_PAD_BYTES) && \
    defined(BACNET_FILE_STDIO_MAX_PAD_BYTES)
#define TEST_PAD_BYTES_OVERRIDE 1
#endif
#if defined(BACNET_FILE_POSIX_MAX_PAD_RECORDS) && \
    defined(BACNET_FILE_STDIO_MAX_PAD_RECORDS)
#define TEST_PAD_RECORDS_OVERRIDE 1
#endif

#include <bacnet/basic/sys/filename.h>
#include <bacnet/basic/sys/bstdiofs.h>
#include <bacfile-init.h>
/* deprecated names */
#include <bacfile-posix.h>

static const char *test_dir = "files";
static const char *test_file = "files/bacfile_stdio_validation.tmp";

static void remove_test_file(void)
{
    (void)unlink(test_file);
}

static void test_stream_read_write_append(void)
{
    const uint8_t data1[] = { 'A', 'B', 'C' };
    const uint8_t data2[] = { 'X', 'Y' };
    const uint8_t data3[] = { 'Z' };
    /* leave a gap of 2 bytes when the padding limit allows it */
    const size_t gap = (BACNET_FILE_STDIO_MAX_PAD_BYTES > 2)
        ? 2
        : BACNET_FILE_STDIO_MAX_PAD_BYTES;
    const size_t pos = sizeof(data1) + gap;
    uint8_t buffer[8] = { 0 };
    size_t len = 0;

    remove_test_file();

    len = bacfile_stdio_write_stream_data(test_file, 0, data1, sizeof(data1));
    zassert_equal(len, sizeof(data1), NULL);

    len = bacfile_stdio_write_stream_data(
        test_file, (int32_t)pos, data2, sizeof(data2));
    zassert_equal(len, sizeof(data2), NULL);

    zassert_equal(
        bacfile_stdio_file_size(test_file), pos + sizeof(data2), NULL);

    len = bacfile_stdio_read_stream_data(test_file, 0, buffer, sizeof(buffer));
    zassert_equal(len, pos + sizeof(data2), NULL);
    zassert_equal(buffer[0], 'A', NULL);
    zassert_equal(buffer[1], 'B', NULL);
    zassert_equal(buffer[2], 'C', NULL);
    zassert_equal(buffer[pos], 'X', NULL);
    zassert_equal(buffer[pos + 1], 'Y', NULL);

    len = bacfile_stdio_write_stream_data(test_file, -1, data3, sizeof(data3));
    zassert_equal(len, sizeof(data3), NULL);

    zassert_equal(
        bacfile_stdio_file_size(test_file), pos + sizeof(data2) + sizeof(data3),
        NULL);

    memset(buffer, 0, sizeof(buffer));
    len = bacfile_stdio_read_stream_data(
        test_file, (int32_t)(pos + sizeof(data2)), buffer, 1);
    zassert_equal(len, 1U, NULL);
    zassert_equal(buffer[0], 'Z', NULL);

    remove_test_file();
}

static void test_file_size_set_no_resize(void)
{
    const uint8_t data[] = { 1U, 2U, 3U, 4U };
    uint8_t out[8] = { 0 };
    size_t len = 0;

    remove_test_file();

    len = bacfile_stdio_write_stream_data(test_file, 0, data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);

    /* growing or shrinking to an arbitrary size is rejected unchanged */
    zassert_false(bacfile_stdio_file_size_set(test_file, 10U), NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), sizeof(data), NULL);
    zassert_false(bacfile_stdio_file_size_set(test_file, SIZE_MAX), NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), sizeof(data), NULL);
    zassert_false(bacfile_stdio_file_size_set(test_file, 2U), NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), sizeof(data), NULL);
    len = bacfile_stdio_read_stream_data(test_file, 0, out, sizeof(out));
    zassert_equal(len, sizeof(data), NULL);
    zassert_equal(memcmp(out, data, sizeof(data)), 0, NULL);

    /* same size is a no-op, and zero truncates */
    zassert_true(bacfile_stdio_file_size_set(test_file, sizeof(data)), NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), sizeof(data), NULL);
    zassert_true(bacfile_stdio_file_size_set(test_file, 0U), NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), 0U, NULL);

    remove_test_file();
}

static void test_invalid_parameters(void)
{
    const uint8_t data[] = { 9U };
    uint8_t out[] = { 0U };

    remove_test_file();

    zassert_equal(
        bacfile_stdio_write_stream_data(test_file, -2, data, sizeof(data)), 0U,
        NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(test_file, -1, out, sizeof(out)), 0U,
        NULL);

    zassert_equal(bacfile_stdio_file_size(NULL), 0U, NULL);
    zassert_false(bacfile_stdio_file_size_set(NULL, 1U), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(NULL, 0, data, sizeof(data)), 0U, NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(NULL, 0, out, sizeof(out)), 0U, NULL);

    remove_test_file();
}

static bool record_equals(int32_t start, const char *expected)
{
    uint8_t buffer[32] = { 0 };
    size_t len = strlen(expected);

    if (!bacfile_stdio_read_record_data(
            test_file, start, 0, buffer, sizeof(buffer))) {
        return false;
    }
    return (strlen((const char *)buffer) == len) &&
        (memcmp(buffer, expected, len) == 0);
}

static bool record_write(int32_t start, const char *data)
{
    return bacfile_stdio_write_record_data(
        test_file, start, 0, (const uint8_t *)data, strlen(data));
}

static void test_record_read_write(void)
{
    uint8_t buffer[32] = { 0 };

    remove_test_file();

    /* a missing backing file is created by the first write */
    zassert_true(record_write(0, "record-0"), NULL);
    zassert_true(record_write(-1, "record-1"), NULL);
    zassert_true(record_write(-1, "record-2"), NULL);
    /* same index is used to write and to read */
    zassert_true(record_equals(0, "record-0"), NULL);
    zassert_true(record_equals(1, "record-1"), NULL);
    zassert_true(record_equals(2, "record-2"), NULL);
    /* one past the last record is the end of the file */
    zassert_false(
        bacfile_stdio_read_record_data(test_file, 3, 0, buffer, sizeof(buffer)),
        NULL);

    zassert_false(
        bacfile_stdio_read_record_data(
            test_file, -1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_false(
        bacfile_stdio_read_record_data(NULL, 1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_false(
        bacfile_stdio_write_record_data(NULL, 1, 0, (const uint8_t *)"a", 1),
        NULL);
    zassert_false(record_write(-2, "a"), NULL);

    remove_test_file();
}

static void test_record_write_multiple_at_start(void)
{
    const char *records[] = { "one", "two", "three" };
    size_t i;

    remove_test_file();

    for (i = 0; i < 3; i++) {
        zassert_true(
            bacfile_stdio_write_record_data(
                test_file, 0, i, (const uint8_t *)records[i],
                strlen(records[i])),
            NULL);
    }
    zassert_true(record_equals(0, "one"), NULL);
    zassert_true(record_equals(1, "two"), NULL);
    zassert_true(record_equals(2, "three"), NULL);

    /* writing one record at start 0 does not truncate the file */
    zassert_true(record_write(0, "uno"), NULL);
    zassert_true(record_equals(0, "uno"), NULL);
    zassert_true(record_equals(1, "two"), NULL);
    zassert_true(record_equals(2, "three"), NULL);

    remove_test_file();
}

static void test_record_replace_different_length(void)
{
    uint8_t buffer[8] = { 0 };

    remove_test_file();

    zassert_true(record_write(-1, "aaa"), NULL);
    zassert_true(record_write(-1, "bbb"), NULL);
    zassert_true(record_write(-1, "ccc"), NULL);

    /* longer record does not overwrite the next record */
    zassert_true(record_write(1, "bbbbbbbbbb"), NULL);
    zassert_true(record_equals(0, "aaa"), NULL);
    zassert_true(record_equals(1, "bbbbbbbbbb"), NULL);
    zassert_true(record_equals(2, "ccc"), NULL);

    /* shorter record leaves no old tail */
    zassert_true(record_write(1, "b"), NULL);
    zassert_true(record_equals(1, "b"), NULL);
    zassert_true(record_equals(2, "ccc"), NULL);

    /* record is truncated to the buffer, and the rest is skipped */
    zassert_true(record_write(1, "0123456789"), NULL);
    zassert_true(
        bacfile_stdio_read_record_data(test_file, 1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_mem_equal(buffer, "01234567", sizeof(buffer), NULL);
    zassert_true(record_equals(2, "ccc"), NULL);

    remove_test_file();
}

static void test_record_empty_and_end_of_file(void)
{
    uint8_t buffer[8] = { 0 };

    remove_test_file();

    /* empty file has no records */
    zassert_equal(
        bacfile_stdio_write_stream_data(test_file, 0, buffer, 0), 0U, NULL);
    zassert_false(
        bacfile_stdio_read_record_data(test_file, 0, 0, buffer, sizeof(buffer)),
        NULL);
    remove_test_file();

    /* an empty record is a record, distinct from the end of the file */
    zassert_true(record_write(-1, "first"), NULL);
    zassert_true(record_write(-1, ""), NULL);
    zassert_true(record_write(-1, "third"), NULL);
    zassert_true(record_equals(1, ""), NULL);
    zassert_true(record_equals(2, "third"), NULL);
    zassert_false(
        bacfile_stdio_read_record_data(test_file, 3, 0, buffer, sizeof(buffer)),
        NULL);

    /* a record cannot contain the line terminator */
    zassert_false(record_write(-1, "a\nb"), NULL);
    zassert_false(record_write(0, "a\nb"), NULL);
    zassert_false(record_write(-1, "a\n\n"), NULL);
    /* a single trailing newline is ignored */
    zassert_true(record_write(-1, "hello\n"), NULL);
    zassert_true(record_equals(3, "hello"), NULL);
    zassert_true(record_write(-1, "\n"), NULL);
    zassert_true(record_equals(4, ""), NULL);

    remove_test_file();
}

static void test_record_no_trailing_newline(void)
{
    const uint8_t data[] = { 'a', 'a', '\n', 'b', 'b' };
    uint8_t buffer[8] = { 0 };

    remove_test_file();

    zassert_equal(
        bacfile_stdio_write_stream_data(test_file, 0, data, sizeof(data)),
        sizeof(data), NULL);
    /* last line without a newline is still a record */
    zassert_true(record_equals(0, "aa"), NULL);
    zassert_true(record_equals(1, "bb"), NULL);
    zassert_false(
        bacfile_stdio_read_record_data(test_file, 2, 0, buffer, sizeof(buffer)),
        NULL);
    /* append does not join the new record to the last line */
    zassert_true(record_write(-1, "cc"), NULL);
    zassert_true(record_equals(1, "bb"), NULL);
    zassert_true(record_equals(2, "cc"), NULL);

    remove_test_file();
}

static void test_record_write_past_end(void)
{
    remove_test_file();

    zassert_true(record_write(-1, "aa"), NULL);
    /* start equal to the record count is a write at the end */
    zassert_true(record_write(1, "bb"), NULL);
    zassert_true(record_equals(1, "bb"), NULL);
    /* start past the end extends the file with empty records */
    zassert_true(record_write(4, "ee"), NULL);
    zassert_true(record_equals(2, ""), NULL);
    zassert_true(record_equals(3, ""), NULL);
    zassert_true(record_equals(4, "ee"), NULL);

    remove_test_file();
}

static void test_record_long_line(void)
{
    uint8_t data[600];
    uint8_t buffer[700] = { 0 };

    remove_test_file();

    memset(data, 'x', sizeof(data));
    zassert_true(
        bacfile_stdio_write_record_data(test_file, -1, 0, data, sizeof(data)),
        NULL);
    zassert_true(record_write(-1, "next"), NULL);
    zassert_true(record_equals(1, "next"), NULL);
    zassert_true(
        bacfile_stdio_read_record_data(test_file, 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_mem_equal(buffer, data, sizeof(data), NULL);

    remove_test_file();
}

static void test_record_count(void)
{
    const uint8_t data[] = { 'a', '\n', '\n', 'b' };

    remove_test_file();

    zassert_equal(bacfile_stdio_record_count(test_file), 0U, NULL);
    zassert_true(record_write(-1, "one"), NULL);
    zassert_equal(bacfile_stdio_record_count(test_file), 1U, NULL);
    zassert_true(record_write(-1, ""), NULL);
    zassert_equal(bacfile_stdio_record_count(test_file), 2U, NULL);
    zassert_true(record_write(3, "four"), NULL);
    zassert_equal(bacfile_stdio_record_count(test_file), 4U, NULL);
    zassert_equal(bacfile_stdio_record_count(NULL), 0U, NULL);

    remove_test_file();
    /* the last line without a newline is a record */
    zassert_equal(
        bacfile_stdio_write_stream_data(test_file, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_equal(bacfile_stdio_record_count(test_file), 3U, NULL);

    remove_test_file();
}

static void test_stream_write_past_end(void)
{
    const uint8_t data[] = { 'A', 'B', 'C', 'D' };
    uint8_t buffer[BACNET_FILE_STDIO_MAX_PAD_BYTES + sizeof(data)] = { 0xFF };
    size_t len = 0;
    size_t i;

    remove_test_file();

    len = bacfile_stdio_write_stream_data(test_file, 0, data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);
    /* a gap larger than the limit is rejected and the file is unchanged */
    len = bacfile_stdio_write_stream_data(
        test_file, INT32_MAX, data, sizeof(data));
    zassert_equal(len, 0U, NULL);
    len = bacfile_stdio_write_stream_data(
        test_file,
        (int32_t)(sizeof(data) + BACNET_FILE_STDIO_MAX_PAD_BYTES + 1), data,
        sizeof(data));
    zassert_equal(len, 0U, NULL);
    zassert_equal(bacfile_stdio_file_size(test_file), sizeof(data), NULL);
    /* the largest allowed gap is zero filled */
    len = bacfile_stdio_write_stream_data(
        test_file, (int32_t)(sizeof(data) + BACNET_FILE_STDIO_MAX_PAD_BYTES),
        data, sizeof(data));
    zassert_equal(len, sizeof(data), NULL);
    zassert_equal(
        bacfile_stdio_file_size(test_file),
        2 * sizeof(data) + BACNET_FILE_STDIO_MAX_PAD_BYTES, NULL);
    len = bacfile_stdio_read_stream_data(
        test_file, (int32_t)sizeof(data), buffer,
        BACNET_FILE_STDIO_MAX_PAD_BYTES);
    zassert_equal(len, BACNET_FILE_STDIO_MAX_PAD_BYTES, NULL);
    for (i = 0; i != BACNET_FILE_STDIO_MAX_PAD_BYTES; i++) {
        zassert_equal(buffer[i], 0U, NULL);
    }

    remove_test_file();
}

static void test_local_isolated_from_allowlist(void)
{
    const char *local_file = "bacfile_stdio_local_key.tmp";
    const uint8_t key_bytes[] = "PRIVATE-KEY";
    uint8_t buffer[32] = { 0 };
    size_t file_size = 0;

    (void)unlink(local_file);
    /* local_file is outside the allowed "files" directory */
    zassert_false(filename_path_valid(local_file), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(
            local_file, 0, key_bytes, sizeof(key_bytes) - 1),
        0, NULL);
    /* device-local I/O succeeds without allowlisting the key path */
    zassert_equal(
        bacfile_stdio_local_write_stream_data(
            local_file, 0, key_bytes, sizeof(key_bytes) - 1),
        sizeof(key_bytes) - 1, NULL);
    zassert_true(bacfile_stdio_local_file_size(local_file, &file_size), NULL);
    zassert_equal(file_size, sizeof(key_bytes) - 1, NULL);
    zassert_equal(
        bacfile_stdio_local_read_stream_data(
            local_file, 0, buffer, sizeof(buffer)),
        sizeof(key_bytes) - 1, NULL);
    zassert_equal(memcmp(buffer, key_bytes, sizeof(key_bytes) - 1), 0, NULL);
    /* remote stdio functions still reject the un-allowlisted file */
    zassert_equal(bacfile_stdio_file_size(local_file), 0, NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(local_file, 0, buffer, sizeof(buffer)),
        0, NULL);
    (void)unlink(local_file);
}

static void test_local_record_and_size_set(void)
{
    const char *local_file = "local-test.dat";
    const uint8_t rec0[] = "record-zero";
    const uint8_t rec1[] = "record-one";
    const uint8_t rec0_short[] = "r0";
    uint8_t buffer[32] = { 0 };
    size_t current_size = 0;

    (void)unlink(local_file);
    filename_allowed_dir_clear();

    /* with no allowed directories, bare filename is rejected by public API */
    zassert_false(filename_path_valid(local_file), NULL);
    zassert_false(
        bacfile_stdio_write_record_data(
            local_file, 0, 0, rec0, sizeof(rec0) - 1),
        NULL);
    zassert_false(
        bacfile_stdio_read_record_data(
            local_file, 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(bacfile_stdio_record_count(local_file), 0U, NULL);
    zassert_false(bacfile_stdio_file_size_set(local_file, 0U), NULL);

    /* local record write: success cases (create, append, shrink in place) */
    zassert_true(
        bacfile_stdio_local_write_record_data(
            local_file, 0, 0, rec0, sizeof(rec0) - 1),
        NULL);
    zassert_true(
        bacfile_stdio_local_write_record_data(
            local_file, -1, 0, rec1, sizeof(rec1) - 1),
        NULL);
    /* local record count: success case */
    zassert_equal(bacfile_stdio_local_record_count(local_file), 2U, NULL);
    /* public record count still rejects the bare filename */
    zassert_equal(bacfile_stdio_record_count(local_file), 0U, NULL);

    /* local record read: success cases */
    zassert_true(
        bacfile_stdio_local_read_record_data(
            local_file, 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(memcmp(buffer, rec0, sizeof(rec0) - 1), 0, NULL);
    zassert_true(
        bacfile_stdio_local_read_record_data(
            local_file, 1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(memcmp(buffer, rec1, sizeof(rec1) - 1), 0, NULL);
    /* public record read still rejects the bare filename */
    zassert_false(
        bacfile_stdio_read_record_data(
            local_file, 0, 0, buffer, sizeof(buffer)),
        NULL);

    /* replacing with a shorter record exercises file_truncate on local path */
    zassert_true(
        bacfile_stdio_local_write_record_data(
            local_file, 0, 0, rec0_short, sizeof(rec0_short) - 1),
        NULL);
    zassert_equal(bacfile_stdio_local_record_count(local_file), 2U, NULL);
    zassert_true(
        bacfile_stdio_local_read_record_data(
            local_file, 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(strcmp((const char *)buffer, "r0"), 0, NULL);
    zassert_true(
        bacfile_stdio_local_read_record_data(
            local_file, 1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_equal(strcmp((const char *)buffer, "record-one"), 0, NULL);

    /* local record write: error cases */
    zassert_false(
        bacfile_stdio_local_write_record_data(
            local_file, -2, 0, rec0, sizeof(rec0) - 1),
        NULL);
    zassert_false(
        bacfile_stdio_local_write_record_data(NULL, 0, 0, rec0, 1), NULL);
    zassert_false(
        bacfile_stdio_local_write_record_data("", 0, 0, rec0, 1), NULL);
    zassert_false(
        bacfile_stdio_local_write_record_data(local_file, 0, 0, NULL, 1), NULL);

    /* local record read: error cases */
    zassert_false(
        bacfile_stdio_local_read_record_data(local_file, 0, 0, NULL, 8), NULL);
    zassert_false(
        bacfile_stdio_local_read_record_data(
            local_file, -1, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_false(
        bacfile_stdio_local_read_record_data(
            NULL, 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_false(
        bacfile_stdio_local_read_record_data("", 0, 0, buffer, sizeof(buffer)),
        NULL);
    zassert_false(
        bacfile_stdio_local_read_record_data(
            local_file, 2, 0, buffer, sizeof(buffer)),
        NULL);

    /* local record count: error cases */
    zassert_equal(bacfile_stdio_local_record_count(NULL), 0U, NULL);
    zassert_equal(bacfile_stdio_local_record_count(""), 0U, NULL);

    /* local file-size distinguishes missing from existing empty */
    zassert_true(
        bacfile_stdio_local_file_size(local_file, &current_size), NULL);
    zassert_true(current_size > 0U, NULL);
    zassert_false(bacfile_stdio_local_file_size(NULL, &current_size), NULL);
    zassert_false(bacfile_stdio_local_file_size("", &current_size), NULL);
    zassert_true(bacfile_port_local_file_exists(local_file), NULL);
    zassert_false(bacfile_port_local_file_exists(NULL), NULL);
    zassert_false(bacfile_port_local_file_exists(""), NULL);
    zassert_false(
        bacfile_port_local_file_exists("bacfile_stdio_missing.tmp"), NULL);
    /* a write-only file still exists when size cannot open it for reading */
    if (chmod(local_file, 0) == 0) {
        if (!bacfile_stdio_local_file_size(local_file, &current_size)) {
            zassert_true(bacfile_port_local_file_exists(local_file), NULL);
        }
        zassert_true(chmod(local_file, 0600) == 0, NULL);
    }

    /* A file in a directory without access is not known to be missing. The
       super user has access to each directory. */
    (void)mkdir("bacfile_hidden", 0700);
    zassert_false(bacfile_port_local_file_exists("bacfile_hidden/a.txt"), NULL);
    zassert_false(bacfile_port_local_file_exists("bacfile_hidden"), NULL);
    zassert_equal(chmod("bacfile_hidden", 0), 0, NULL);
    if (access("bacfile_hidden", X_OK) != 0) {
        zassert_true(
            bacfile_port_local_file_exists("bacfile_hidden/a.txt"), NULL);
    }
    zassert_equal(chmod("bacfile_hidden", 0700), 0, NULL);
    (void)rmdir("bacfile_hidden");

    /* a small write stays in the stdio buffer until fclose(), so a full
       device reports the failure only from fclose() */
    if (access("/dev/full", W_OK) == 0) {
        zassert_equal(
            bacfile_stdio_local_write_stream_data(
                "/dev/full", 0, (const uint8_t *)"lost", 4U),
            0U, NULL);
        zassert_equal(
            bacfile_stdio_local_write_stream_data(
                "/dev/full", -1, (const uint8_t *)"lost", 4U),
            0U, NULL);
    }

    /* local file-size-set: error cases and success cases */
    zassert_true(
        bacfile_stdio_local_file_size(local_file, &current_size), NULL);
    zassert_true(current_size > 0U, NULL);
    zassert_false(bacfile_stdio_local_file_size_set(NULL, 0U), NULL);
    zassert_false(bacfile_stdio_local_file_size_set("", 0U), NULL);
    zassert_false(
        bacfile_stdio_local_file_size_set(local_file, current_size + 10U),
        NULL);
    /* public file-size-set still rejects the bare filename */
    zassert_false(bacfile_stdio_file_size_set(local_file, current_size), NULL);
    zassert_false(bacfile_stdio_file_size_set(local_file, 0U), NULL);
    /* same size succeeds as no-op, zero truncates */
    zassert_true(
        bacfile_stdio_local_file_size_set(local_file, current_size), NULL);
    zassert_true(
        bacfile_stdio_local_file_size(local_file, &current_size), NULL);
    zassert_true(current_size > 0U, NULL);
    zassert_true(bacfile_stdio_local_file_size_set(local_file, 0U), NULL);
    zassert_true(
        bacfile_stdio_local_file_size(local_file, &current_size), NULL);
    zassert_equal(current_size, 0U, NULL);
    zassert_equal(bacfile_stdio_local_record_count(local_file), 0U, NULL);

    /* local sync, for a file with and without a directory */
    zassert_false(bacfile_port_local_file_sync(NULL), NULL);
    zassert_false(bacfile_port_local_file_sync(""), NULL);
    zassert_false(bacfile_port_local_file_sync("local_missing.txt"), NULL);
    zassert_true(bacfile_port_local_file_sync(local_file), NULL);
    zassert_equal(
        bacfile_stdio_local_write_stream_data(
            "bacfile_sync_dir.txt", 0, (const uint8_t *)"x", 1),
        1U, NULL);
    zassert_true(bacfile_port_local_file_sync("./bacfile_sync_dir.txt"), NULL);
    zassert_true(bacfile_port_local_file_delete("bacfile_sync_dir.txt"), NULL);

    /* A new name is stored in the directory, so a failed directory sync is
       a failure. The super user can read each directory. */
    if (geteuid() != 0) {
        /* remove the files of a run that failed */
        (void)chmod("bacfile_sync", 0700);
        (void)unlink("bacfile_sync/a.txt");
        (void)rmdir("bacfile_sync");
        zassert_equal(mkdir("bacfile_sync", 0700), 0, NULL);
        zassert_equal(
            bacfile_stdio_local_write_stream_data(
                "bacfile_sync/a.txt", 0, (const uint8_t *)"x", 1),
            1U, NULL);
        zassert_true(bacfile_port_local_file_sync("bacfile_sync/a.txt"), NULL);
        zassert_equal(chmod("bacfile_sync", 0300), 0, NULL);
        zassert_false(bacfile_port_local_file_sync("bacfile_sync/a.txt"), NULL);
        zassert_equal(chmod("bacfile_sync", 0700), 0, NULL);
        zassert_true(
            bacfile_port_local_file_delete("bacfile_sync/a.txt"), NULL);
        zassert_equal(rmdir("bacfile_sync"), 0, NULL);
    }

    /* local rename keeps the file, and fails for a missing file */
    zassert_false(
        bacfile_stdio_local_file_rename(NULL, "local_renamed.txt"), NULL);
    zassert_false(bacfile_stdio_local_file_rename(local_file, ""), NULL);
    zassert_true(
        bacfile_stdio_local_file_rename(local_file, "local_renamed.txt"), NULL);
    zassert_false(bacfile_port_local_file_exists(local_file), NULL);
    zassert_false(
        bacfile_stdio_local_file_rename(local_file, "local_renamed.txt"), NULL);
    zassert_true(
        bacfile_stdio_local_file_rename("local_renamed.txt", local_file), NULL);
    zassert_true(bacfile_port_local_file_exists(local_file), NULL);

    /* local delete removes a file one time, and never a directory */
    zassert_false(bacfile_port_local_file_delete(NULL), NULL);
    zassert_false(bacfile_port_local_file_delete(""), NULL);
    zassert_false(bacfile_port_local_file_delete(test_dir), NULL);
    zassert_true(bacfile_port_local_file_delete(local_file), NULL);
    zassert_false(
        bacfile_stdio_local_file_size(local_file, &current_size), NULL);
    zassert_false(bacfile_port_local_file_exists(local_file), NULL);
    /* nothing remains at the pathname of a missing file */
    zassert_true(bacfile_port_local_file_delete(local_file), NULL);
    zassert_true(filename_allowed_dir_add(test_dir), NULL);
}

static void test_denied_path_resolution(void)
{
    const char *key_rel = "files/bacfile_stdio_denied_key.tmp";
    const char *key_dot = "./files/bacfile_stdio_denied_key.tmp";
    const char *key_symlink = "files/bacfile_stdio_denied_symlink.tmp";
    const char *key_hardlink = "files/bacfile_stdio_denied_hardlink.tmp";
    const char *other_rel = "files/bacfile_stdio_other.tmp";
    const char *future_rel = "files/bacfile_stdio_future_key.tmp";
    const char *missing_dir_rel = "nodir_bacfile_test/future_key.tmp";
    const uint8_t key_bytes[] = "PRIVATE-KEY-SECRET";
    const uint8_t other_bytes[] = "PUBLIC-CERT-DATA";
    uint8_t buffer[32] = { 0 };
    char cwd[512] = { 0 };
    char key_abs[1024] = { 0 };
    char future_abs[1024] = { 0 };
    char missing_dir_abs[1024] = { 0 };
    size_t len = 0;

    (void)unlink(key_rel);
    (void)unlink(key_symlink);
    (void)unlink(key_hardlink);
    (void)unlink(other_rel);
    (void)unlink(future_rel);

    zassert_not_null(getcwd(cwd, sizeof(cwd)), NULL);
    zassert_true(
        snprintf(key_abs, sizeof(key_abs), "%s/%s", cwd, key_rel) > 0, NULL);
    zassert_true(
        snprintf(future_abs, sizeof(future_abs), "%s/%s", cwd, future_rel) > 0,
        NULL);
    zassert_true(
        snprintf(
            missing_dir_abs, sizeof(missing_dir_abs), "%s/%s", cwd,
            missing_dir_rel) > 0,
        NULL);

    /* Create the private key and a sibling file via local helpers */
    len = bacfile_stdio_local_write_stream_data(
        key_rel, 0, key_bytes, sizeof(key_bytes) - 1);
    zassert_equal(len, sizeof(key_bytes) - 1, NULL);
    len = bacfile_stdio_local_write_stream_data(
        other_rel, 0, other_bytes, sizeof(other_bytes) - 1);
    zassert_equal(len, sizeof(other_bytes) - 1, NULL);

    /* Register the host file-identity check via bacfile_port_init() */
    bacfile_port_init();

    /* Case 1: denied path given with leading "./" */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key_dot), NULL);
    zassert_true(filename_path_denied(key_rel), NULL);
    zassert_false(filename_path_denied(other_rel), NULL);
    zassert_equal(bacfile_stdio_file_size(key_rel), 0U, NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(key_rel, 0, buffer, sizeof(buffer)), 0U,
        NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(key_rel, 0, other_bytes, 4U), 0U, NULL);
    /* Device-local access to the key still works */
    len = bacfile_stdio_local_read_stream_data(
        key_rel, 0, buffer, sizeof(buffer));
    zassert_equal(len, sizeof(key_bytes) - 1, NULL);
    zassert_equal(memcmp(buffer, key_bytes, sizeof(key_bytes) - 1), 0, NULL);
    /* Sibling file in the same allowed directory remains accessible */
    len = bacfile_stdio_read_stream_data(other_rel, 0, buffer, sizeof(buffer));
    zassert_equal(len, sizeof(other_bytes) - 1, NULL);

    /* Case 2: denied path given as an absolute path */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key_abs), NULL);
    zassert_equal(
        bacfile_path_identity(key_rel, key_abs), FILENAME_IDENTITY_SAME, NULL);
    zassert_true(filename_path_denied(key_rel), NULL);
    zassert_false(filename_path_denied(other_rel), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(key_rel, 0, buffer, sizeof(buffer)), 0U,
        NULL);

    /* Case 3: symlink and hardlink aliases to the denied file */
    if (symlink("bacfile_stdio_denied_key.tmp", key_symlink) == 0) {
        zassert_equal(
            bacfile_path_identity(key_symlink, key_abs), FILENAME_IDENTITY_SAME,
            NULL);
        zassert_true(filename_path_denied(key_symlink), NULL);
        zassert_equal(
            bacfile_stdio_read_stream_data(
                key_symlink, 0, buffer, sizeof(buffer)),
            0U, NULL);
        (void)unlink(key_symlink);
    }
    if (link(key_rel, key_hardlink) == 0) {
        zassert_equal(
            bacfile_path_identity(key_hardlink, key_abs),
            FILENAME_IDENTITY_SAME, NULL);
        zassert_true(filename_path_denied(key_hardlink), NULL);
        zassert_equal(
            bacfile_stdio_read_stream_data(
                key_hardlink, 0, buffer, sizeof(buffer)),
            0U, NULL);
        (void)unlink(key_hardlink);
    }

    /* Case 4: non-existent denied file in existing directory */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(future_abs), NULL);
    zassert_true(filename_path_denied(future_rel), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(future_rel, 0, other_bytes, 4U), 0U,
        NULL);

    /* Case 5: non-existent denied file in non-existent directory */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(missing_dir_abs), NULL);
    zassert_true(filename_path_denied(missing_dir_rel), NULL);
    zassert_true(
        filename_path_denied("./nodir_bacfile_test/future_key.tmp"), NULL);

    filename_denied_path_clear();
    (void)unlink(key_rel);
    (void)unlink(other_rel);
    (void)unlink(future_rel);
}

static void test_denied_path_missing_target(void)
{
    const char *key = "files/bacfile_stdio_missing_key.tmp";
    const char *key_case = "files/BACFILE_stdio_missing_KEY.tmp";
    const char *alias = "files/bacfile_stdio_alias.tmp";
    const char *alias2 = "files/bacfile_stdio_alias2.tmp";
    const char *other = "files/bacfile_stdio_missing_other.tmp";
    const char *accent = "files/bacfile_stdio_\xC3\xA9.tmp";
    const char *key_dot = "files/bacfile_stdio_missing_key.tmp.";
    const char *key_dot_space = "files/bacfile_stdio_missing_key.tmp. .";
    const char *key_short = "files/BACFIL~1.TMP";
    const uint8_t data[] = "DATA";
    struct stat st;

    (void)unlink(key);
    (void)unlink(alias);
    (void)unlink(alias2);
    (void)unlink(other);
    (void)unlink(accent);
    bacfile_port_init();

    /* the requested path is a chain of dangling links to the denied path */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);
    zassert_equal(symlink("bacfile_stdio_missing_key.tmp", alias), 0, NULL);
    zassert_equal(symlink("../files/bacfile_stdio_alias.tmp", alias2), 0, NULL);
    zassert_true(filename_path_denied(alias), NULL);
    zassert_true(filename_path_denied(alias2), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(alias2, 0, data, sizeof(data)), 0U,
        NULL);
    zassert_not_equal(stat(key, &st), 0, NULL);
    zassert_false(filename_path_denied(other), NULL);

    /* the denied path is a dangling link to the requested path */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(alias2), NULL);
    zassert_true(filename_path_denied(key), NULL);
    zassert_true(filename_path_denied(alias), NULL);
    zassert_false(filename_path_denied(other), NULL);
    (void)unlink(alias);
    (void)unlink(alias2);

    /* a link loop cannot be identified */
    zassert_equal(symlink("bacfile_stdio_alias2.tmp", alias), 0, NULL);
    zassert_equal(symlink("bacfile_stdio_alias.tmp", alias2), 0, NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);
    zassert_true(filename_path_denied(alias), NULL);
    (void)unlink(alias);
    (void)unlink(alias2);

    /* names that a file system could treat as equal are ambiguous */
    zassert_true(filename_path_denied(key_case), NULL);
    zassert_true(filename_path_denied(accent), NULL);
    zassert_true(filename_path_denied(key_dot), NULL);
    zassert_true(filename_path_denied(key_dot_space), NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(key_dot, 0, data, sizeof(data)), 0U,
        NULL);
    zassert_false(filename_path_denied(other), NULL);
    /* a file system can generate the denied short name for a long name */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key_short), NULL);
    zassert_true(filename_path_denied(other), NULL);
    zassert_false(filename_path_denied("files/real~1/other.tmp"), NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);
    /* a file that exists is not the missing denied file */
    zassert_equal(
        bacfile_stdio_local_write_stream_data(accent, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_false(filename_path_denied(accent), NULL);

    filename_denied_path_clear();
    (void)unlink(accent);
}

static void test_denied_path_symlink_parent(void)
{
    const char *key = "files/real/key.tmp";
    const char *decoy = "files/key.tmp";
    const char *configured = "files/link/../key.tmp";
    const uint8_t data[] = "DATA";
    uint8_t buffer[8] = { 0 };

    (void)mkdir("files/real", 0755);
    (void)mkdir("files/real/sub", 0755);
    (void)unlink("files/link");
    (void)unlink(key);
    (void)unlink(decoy);
    zassert_equal(symlink("real/sub", "files/link"), 0, NULL);
    bacfile_port_init();

    /* the host resolves the configured path to files/real/key.tmp */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(configured), NULL);
    zassert_true(filename_path_denied(key), NULL);
    zassert_equal(
        bacfile_stdio_local_write_stream_data(
            configured, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_true(filename_path_denied(key), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(key, 0, buffer, sizeof(buffer)), 0U,
        NULL);

    /* a different file that has the same normalized text is not denied */
    zassert_true(filename_path_denied(decoy), NULL);
    zassert_equal(
        bacfile_stdio_local_write_stream_data(decoy, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_false(filename_path_denied(decoy), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(decoy, 0, buffer, sizeof(buffer)),
        sizeof(data), NULL);
    (void)unlink(decoy);

    /* the same holds when the request is spelled through the link, and a
       denied path that normalizes to the same text stays separate */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(decoy), NULL);
    zassert_false(filename_path_denied(key), NULL);
    zassert_true(filename_denied_path_add(configured), NULL);
    zassert_true(filename_path_denied(key), NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);
    zassert_true(filename_path_denied(configured), NULL);

    filename_denied_path_clear();
    (void)unlink(key);
    (void)unlink("files/link");
    (void)rmdir("files/real/sub");
    (void)rmdir("files/real");
}

static void test_denied_path_hidden(void)
{
    const char *key = "files/private/key.tmp";
    const char *alias = "files/bacfile_stdio_hard_alias.tmp";
    const char *target = "files/bacfile_stdio_single.tmp";
    const char *missing = "files/bacfile_stdio_missing.tmp";
    const uint8_t data[] = "DATA";
    uint8_t buffer[8] = { 0 };
    struct stat st;

    (void)mkdir("files/private", 0755);
    (void)unlink(key);
    (void)unlink(alias);
    (void)unlink(target);
    bacfile_port_init();
    zassert_equal(
        bacfile_stdio_local_write_stream_data(key, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_equal(
        bacfile_stdio_local_write_stream_data(target, 0, data, sizeof(data)),
        sizeof(data), NULL);
    zassert_equal(link(key, alias), 0, NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);

    zassert_false(filename_path_denied(target), NULL);

    /* the denied path cannot be identified, but its hard link can be opened.
       A superuser can still identify it, which gives the same result. */
    zassert_equal(chmod("files/private", 0), 0, NULL);
    if (stat(key, &st) != 0) {
        zassert_equal(
            bacfile_path_identity(alias, key), FILENAME_IDENTITY_SAME, NULL);
    }
    zassert_true(filename_path_denied(alias), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(alias, 0, buffer, sizeof(buffer)), 0U,
        NULL);

    /* the denied path is a hidden symbolic link to a file with one name */
    zassert_equal(chmod("files/private", 0755), 0, NULL);
    (void)unlink(key);
    zassert_equal(symlink("../bacfile_stdio_single.tmp", key), 0, NULL);
    zassert_equal(chmod("files/private", 0), 0, NULL);
    zassert_true(filename_path_denied(target), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(target, 0, buffer, sizeof(buffer)), 0U,
        NULL);
    zassert_equal(
        bacfile_stdio_write_stream_data(target, 0, data, sizeof(data)), 0U,
        NULL);
    /* the hidden link could also lead to a file that does not exist */
    if (stat(key, &st) != 0) {
        zassert_true(filename_path_denied(missing), NULL);
    }

    filename_denied_path_clear();
    (void)chmod("files/private", 0755);
    (void)unlink(key);
    (void)unlink(alias);
    (void)unlink(target);
    (void)rmdir("files/private");
}

static void test_denied_path_long_chain(void)
{
    const char *key = "files/bacfile_stdio_chain_key.tmp";
    const uint8_t data[] = "DATA";
    uint8_t buffer[8] = { 0 };
    char name[64];
    char target[64];
    struct stat st;
    /* more links than the host follows */
    const unsigned links = 100;
    unsigned i;

    bacfile_port_init();
    (void)unlink(key);
    zassert_equal(
        bacfile_stdio_local_write_stream_data(key, 0, data, sizeof(data)),
        sizeof(data), NULL);
    (void)strcpy(target, "bacfile_stdio_chain_key.tmp");
    for (i = 0; i < links; i++) {
        (void)snprintf(name, sizeof(name), "files/bacfile_chain_%u.tmp", i);
        (void)unlink(name);
        zassert_equal(symlink(target, name), 0, NULL);
        (void)snprintf(target, sizeof(target), "bacfile_chain_%u.tmp", i);
    }
    zassert_not_equal(stat(name, &st), 0, NULL);

    /* the denied path leads to the key, but the host cannot follow it */
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(name), NULL);
    zassert_true(filename_path_denied(key), NULL);
    zassert_equal(
        bacfile_stdio_read_stream_data(key, 0, buffer, sizeof(buffer)), 0U,
        NULL);

    filename_denied_path_clear();
    for (i = 0; i < links; i++) {
        (void)snprintf(name, sizeof(name), "files/bacfile_chain_%u.tmp", i);
        (void)unlink(name);
    }
    (void)unlink(key);
}

static void test_deprecated_names(void)
{
    const char *key = "files/bacfile_stdio_deprecated.tmp";

#if !defined(TEST_PAD_BYTES_OVERRIDE)
    zassert_equal(
        BACNET_FILE_POSIX_MAX_PAD_BYTES, BACNET_FILE_STDIO_MAX_PAD_BYTES, NULL);
#endif
#if !defined(TEST_PAD_RECORDS_OVERRIDE)
    zassert_equal(
        BACNET_FILE_POSIX_MAX_PAD_RECORDS, BACNET_FILE_STDIO_MAX_PAD_RECORDS,
        NULL);
#endif
    /* the deprecated initializer registers the file-identity check */
    filename_path_identity_callback_set(NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key), NULL);
    zassert_false(
        filename_path_denied("files/BACFILE_stdio_deprecated.tmp"), NULL);
    bacfile_posix_init();
    zassert_true(
        filename_path_denied("files/BACFILE_stdio_deprecated.tmp"), NULL);
    zassert_equal(bacfile_posix_file_size(key), 0U, NULL);
    filename_denied_path_clear();
}

void test_main(void)
{
    char workspace[] = "test_bstdiofs_XXXXXX";

    /* the tests create and remove files, so use a new directory to keep the
       files of the user */
    if (!mkdtemp(workspace) || (chdir(workspace) != 0) ||
        (mkdir(test_dir, 0755) != 0)) {
        printf("Unable to create the test directory\n");
        exit(1);
    }
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add(test_dir), NULL);

    ztest_test_suite(
        bacfile_stdio_tests, ztest_unit_test(test_stream_read_write_append),
        ztest_unit_test(test_file_size_set_no_resize),
        ztest_unit_test(test_stream_write_past_end),
        ztest_unit_test(test_invalid_parameters),
        ztest_unit_test(test_record_read_write),
        ztest_unit_test(test_record_write_multiple_at_start),
        ztest_unit_test(test_record_replace_different_length),
        ztest_unit_test(test_record_empty_and_end_of_file),
        ztest_unit_test(test_record_no_trailing_newline),
        ztest_unit_test(test_record_write_past_end),
        ztest_unit_test(test_record_long_line),
        ztest_unit_test(test_record_count),
        ztest_unit_test(test_local_isolated_from_allowlist),
        ztest_unit_test(test_local_record_and_size_set),
        ztest_unit_test(test_denied_path_resolution),
        ztest_unit_test(test_denied_path_missing_target),
        ztest_unit_test(test_denied_path_symlink_parent),
        ztest_unit_test(test_denied_path_hidden),
        ztest_unit_test(test_denied_path_long_chain),
        ztest_unit_test(test_deprecated_names));

    ztest_run_test_suite(bacfile_stdio_tests);
    filename_allowed_dir_clear();
    /* a directory that is not empty stays for inspection */
    (void)rmdir(test_dir);
    if (chdir("..") == 0) {
        (void)rmdir(workspace);
    }
}
