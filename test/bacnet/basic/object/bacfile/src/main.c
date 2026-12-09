/**
 * @file
 * @brief Test for BACnet File object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date January 2023
 * @section LICENSE
 *
 * Copyright (C) 2022 Steve Karg <skarg@users.sourceforge.net>
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/basic/object/bacfile.h>
#include <bacnet/basic/sys/filename.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Object)
#else
static void test_BACnet_File_Object(void)
#endif
{
    const int32_t skip_fail_property_list[] = { -1 };
    const uint32_t instance = 1;

    bacfile_init();
    bacfile_create(1);
    bacnet_object_properties_read_write_test(
        OBJECT_FILE, instance, BACfile_Property_Lists, bacfile_read_property,
        bacfile_write_property, skip_fail_property_list);
    bacnet_object_name_ascii_duplicate_test(
        instance, bacfile_object_name_duplicate, bacfile_name_ansi);
    bacfile_cleanup();

    return;
}

/**
 * @brief Test writable PROP_OBJECT_NAME, PROP_DESCRIPTION, and PROP_FILE_TYPE.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Object_name_description_file_type_write)
#else
static void test_BACnet_File_Object_name_description_file_type_write(void)
#endif
{
    uint32_t object_instance = 1;
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    BACNET_CHARACTER_STRING object_name = { 0 };
    bool status = false;
    int len = 0;
    const char *test_name = "FILE-NAME-WP";
    const char *test_description = "files/file-object.txt";
    const char *test_file_type = "text/plain";

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    /* the File access services fail closed until a directory is allowed */
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);

    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    rp_data.object_property = PROP_DESCRIPTION;
    len = bacfile_read_property(&rp_data);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    zassert_equal(value.type.Character_String.length, 0U, NULL);

    wp_data.object_type = OBJECT_FILE;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    status = characterstring_init_ansi(&char_string, test_name);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_OBJECT_NAME;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_true(status, NULL);

    status = bacfile_object_name(object_instance, &object_name);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&object_name, test_name);
    zassert_true(status, NULL);

    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_OBJECT_NAME;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = bacfile_read_property(&rp_data);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status = characterstring_ansi_same(&value.type.Character_String, test_name);
    zassert_true(status, NULL);

    status = characterstring_init_ansi(&char_string, test_description);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_true(status, NULL);

    /* invalid paths are rejected and do not overwrite Pathname */
    status = characterstring_init_ansi(&char_string, "/tmp/file-object.txt");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    /* allowed directory list restricts Description writes */
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    status = characterstring_init_ansi(&char_string, "conf/secrets.ini");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    filename_allowed_dir_clear();

    rp_data.object_property = PROP_DESCRIPTION;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = bacfile_read_property(&rp_data);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status = characterstring_ansi_same(
        &value.type.Character_String, test_description);
    zassert_true(status, NULL);

    status = characterstring_init_ansi(&char_string, test_file_type);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_FILE_TYPE;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_true(status, NULL);
    zassert_not_null(bacfile_file_type(object_instance), NULL);
    zassert_true(
        strcmp(bacfile_file_type(object_instance), test_file_type) == 0, NULL);

    filename_allowed_dir_clear();
    rp_data.object_property = PROP_FILE_TYPE;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = bacfile_read_property(&rp_data);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status =
        characterstring_ansi_same(&value.type.Character_String, test_file_type);
    zassert_true(status, NULL);

    bacfile_cleanup();
}

/* simulated record file with more records than the response buffer holds */
static size_t Record_File_Total_Records;

static bool test_record_read(
    const char *pathname,
    int32_t fileStartRecord,
    size_t record_index,
    uint8_t *buffer,
    size_t buffer_size)
{
    size_t record = (size_t)fileStartRecord + record_index;

    (void)pathname;
    if (record >= Record_File_Total_Records) {
        return false;
    }
    snprintf((char *)buffer, buffer_size, "record-%u", (unsigned)record);

    return true;
}

/**
 * @brief Test reading records starting beyond the response buffer capacity
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Read_Record_Data_late_start)
#else
static void test_BACnet_File_Read_Record_Data_late_start(void)
#endif
{
    BACNET_ATOMIC_READ_FILE_DATA data = { 0 };
    const size_t capacity = ARRAY_SIZE(data.fileData);
    uint32_t object_instance;
    bool status;
    size_t i;
    char expected[32];

    Record_File_Total_Records = capacity * 3;
    bacfile_init();
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    bacfile_read_record_data_callback_set(test_record_read);
    object_instance = bacfile_create(1);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    status = bacfile_pathname_set(object_instance, "record-file.txt");
    zassert_true(status, NULL);

    /* start at a record that is beyond the buffer capacity */
    data.object_instance = object_instance;
    data.access = FILE_RECORD_ACCESS;
    data.type.record.fileStartRecord = (int32_t)(capacity + 1);
    data.type.record.RecordCount = capacity;
    status = bacfile_read_record_data(&data);
    zassert_true(status, NULL);
    zassert_false(data.endOfFile, NULL);
    zassert_equal(data.type.record.RecordCount, capacity, NULL);
    for (i = 0; i < capacity; i++) {
        snprintf(
            expected, sizeof(expected), "record-%u",
            (unsigned)(capacity + 1 + i));
        zassert_equal(
            octetstring_length(&data.fileData[i]), strlen(expected), NULL);
        zassert_equal(
            memcmp(
                octetstring_value(&data.fileData[i]), expected,
                strlen(expected)),
            0, NULL);
    }

    /* requested count is limited to the buffer capacity */
    data.type.record.fileStartRecord = (int32_t)(capacity * 2);
    data.type.record.RecordCount = capacity * 10;
    status = bacfile_read_record_data(&data);
    zassert_true(status, NULL);
    zassert_false(data.endOfFile, NULL);
    zassert_equal(data.type.record.RecordCount, capacity, NULL);

    /* start past the end of the file */
    data.type.record.fileStartRecord = (int32_t)(capacity * 3);
    data.type.record.RecordCount = capacity;
    status = bacfile_read_record_data(&data);
    zassert_true(status, NULL);
    zassert_true(data.endOfFile, NULL);
    zassert_equal(data.type.record.RecordCount, 0, NULL);

    /* negative start is invalid */
    data.type.record.fileStartRecord = -1;
    data.type.record.RecordCount = 1;
    status = bacfile_read_record_data(&data);
    zassert_true(status, NULL);
    zassert_true(data.endOfFile, NULL);
    zassert_equal(data.type.record.RecordCount, 0, NULL);

    bacfile_read_record_data_callback_set(NULL);
    filename_allowed_dir_clear();
    bacfile_cleanup();
}
static size_t test_record_count(const char *pathname)
{
    (void)pathname;

    return Record_File_Total_Records;
}

/**
 * @brief Test the End Of File flag with a known number of records
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Read_Record_Data_end_of_file)
#else
static void test_BACnet_File_Read_Record_Data_end_of_file(void)
#endif
{
    BACNET_ATOMIC_READ_FILE_DATA data = { 0 };
    const size_t capacity = ARRAY_SIZE(data.fileData);
    uint32_t object_instance;
    size_t count = 0;

    Record_File_Total_Records = capacity * 2;
    bacfile_init();
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    bacfile_read_record_data_callback_set(test_record_read);
    bacfile_record_count_callback_set(test_record_count);
    object_instance = bacfile_create(1);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(
        bacfile_pathname_set(object_instance, "record-file.txt"), NULL);
    zassert_true(bacfile_record_count(object_instance, &count), NULL);
    zassert_equal(count, capacity * 2, NULL);
    zassert_false(bacfile_record_count(object_instance + 1, &count), NULL);

    data.object_instance = object_instance;
    data.access = FILE_RECORD_ACCESS;
    /* response does not include the last record */
    data.type.record.fileStartRecord = 0;
    data.type.record.RecordCount = capacity;
    zassert_true(bacfile_read_record_data(&data), NULL);
    zassert_equal(data.type.record.RecordCount, capacity, NULL);
    zassert_false(data.endOfFile, NULL);
    /* response ends exactly on the last record */
    data.type.record.fileStartRecord = (int32_t)capacity;
    data.type.record.RecordCount = capacity;
    zassert_true(bacfile_read_record_data(&data), NULL);
    zassert_equal(data.type.record.RecordCount, capacity, NULL);
    zassert_true(data.endOfFile, NULL);
    /* start record equal to the record count has no records */
    data.type.record.fileStartRecord = (int32_t)(capacity * 2);
    data.type.record.RecordCount = capacity;
    zassert_true(bacfile_read_record_data(&data), NULL);
    zassert_equal(data.type.record.RecordCount, 0, NULL);
    zassert_true(data.endOfFile, NULL);
    /* empty file */
    Record_File_Total_Records = 0;
    data.type.record.fileStartRecord = 0;
    data.type.record.RecordCount = capacity;
    zassert_true(bacfile_read_record_data(&data), NULL);
    zassert_equal(data.type.record.RecordCount, 0, NULL);
    zassert_true(data.endOfFile, NULL);

    bacfile_record_count_callback_set(NULL);
    bacfile_read_record_data_callback_set(NULL);
    filename_allowed_dir_clear();
    bacfile_cleanup();
}

/* write callback that fails on the record index in Record_Write_Fail_Index */
static size_t Record_Write_Fail_Index;
static size_t Record_Write_Calls;

static bool test_record_write(
    const char *pathname,
    int32_t fileStartRecord,
    size_t record_index,
    const uint8_t *buffer,
    size_t buffer_size)
{
    (void)pathname;
    (void)fileStartRecord;
    (void)buffer;
    (void)buffer_size;
    Record_Write_Calls++;

    return record_index != Record_Write_Fail_Index;
}

/**
 * @brief Test that a failed record write is reported as a failure
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Write_Record_Data_failure)
#else
static void test_BACnet_File_Write_Record_Data_failure(void)
#endif
{
    BACNET_ATOMIC_WRITE_FILE_DATA data = { 0 };
    uint32_t object_instance;
    uint8_t value[] = { 'a' };
    size_t i;

    bacfile_init();
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    bacfile_write_record_data_callback_set(test_record_write);
    object_instance = bacfile_create(1);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(
        bacfile_pathname_set(object_instance, "record-file.txt"), NULL);
    zassert_equal(ARRAY_SIZE(data.fileData), 3, NULL);

    data.object_instance = object_instance;
    data.access = FILE_RECORD_ACCESS;
    data.type.record.fileStartRecord = 0;
    data.type.record.returnedRecordCount = 3;
    for (i = 0; i < 3; i++) {
        octetstring_init(&data.fileData[i], value, sizeof(value));
    }
    /* all records written */
    Record_Write_Fail_Index = 99;
    Record_Write_Calls = 0;
    zassert_true(bacfile_write_record_data(&data), NULL);
    zassert_equal(Record_Write_Calls, 3, NULL);
    /* second record fails: stop and report the failure */
    Record_Write_Fail_Index = 1;
    Record_Write_Calls = 0;
    zassert_false(bacfile_write_record_data(&data), NULL);
    zassert_equal(Record_Write_Calls, 2, NULL);
    /* more records than the buffer holds is not silently shortened */
    data.type.record.returnedRecordCount = 4;
    Record_Write_Fail_Index = 99;
    Record_Write_Calls = 0;
    zassert_false(bacfile_write_record_data(&data), NULL);
    zassert_equal(Record_Write_Calls, 0, NULL);

    bacfile_write_record_data_callback_set(NULL);
    filename_allowed_dir_clear();
    bacfile_cleanup();
}

/* simulated stream data for the internal read regression test */
static size_t test_stream_read(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *fileData,
    size_t fileDataLen)
{
    size_t len = 4;

    (void)pathname;
    (void)fileStartPosition;
    if (len > fileDataLen) {
        len = fileDataLen;
    }
    memset(fileData, 'K', len);

    return len;
}

/**
 * @brief The File access services fail closed when no allowed directory is
 *  configured: an empty allowlist must not be treated as allow-all.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Access_denied_without_allowed_dirs)
#else
static void test_BACnet_File_Access_denied_without_allowed_dirs(void)
#endif
{
    BACNET_ATOMIC_READ_FILE_DATA read_data = { 0 };
    BACNET_ATOMIC_WRITE_FILE_DATA write_data = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    uint32_t object_instance = 1;
    bool status;

    bacfile_init();
    filename_allowed_dir_clear();
    zassert_equal(filename_allowed_dir_count(), 0U, NULL);
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_pathname_set(object_instance, "files/data.bin"), NULL);

    /* stream and record access are denied with an empty allowlist */
    read_data.object_instance = object_instance;
    read_data.access = FILE_STREAM_ACCESS;
    zassert_false(bacfile_read_stream_data(&read_data), NULL);
    zassert_true(read_data.endOfFile, NULL);
    read_data.access = FILE_RECORD_ACCESS;
    zassert_false(bacfile_read_record_data(&read_data), NULL);
    zassert_true(read_data.endOfFile, NULL);
    write_data.object_instance = object_instance;
    zassert_false(bacfile_write_stream_data(&write_data), NULL);
    zassert_false(bacfile_write_record_data(&write_data), NULL);

    /* Description writes fail closed instead of accepting any relative path */
    wp_data.object_type = OBJECT_FILE;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    zassert_true(
        characterstring_init_ansi(&char_string, "files/other.bin"), NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    /* File Size writes (backing-file truncation) also fail closed */
    wp_data.object_property = PROP_FILE_SIZE;
    wp_data.application_data_len =
        encode_application_unsigned(wp_data.application_data, 0);
    zassert_false(bacfile_write_property(&wp_data), NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);

    /* a configured directory restores legitimate File access */
    zassert_true(filename_allowed_dir_add("files"), NULL);
    zassert_true(bacfile_read_stream_data(&read_data), NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_true(status, NULL);

    filename_allowed_dir_clear();
    bacfile_cleanup();
}

/**
 * @brief A File object that is internal to the device is not visible to, or
 *  accessible by, the remote File access services, but the device can still
 *  read it (regression test for the BACnet/SC private key File object).
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Access_internal_object)
#else
static void test_BACnet_File_Access_internal_object(void)
#endif
{
    BACNET_ATOMIC_READ_FILE_DATA read_data = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    uint8_t buffer[8] = { 0 };
    uint32_t object_instance = 6;
    bool status;

    bacfile_init();
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(
        bacfile_pathname_set(object_instance, "files/private.key"), NULL);
    zassert_true(bacfile_remote_access(object_instance), NULL);
    zassert_true(bacfile_remote_access_set(object_instance, false), NULL);
    zassert_false(bacfile_remote_access(object_instance), NULL);

    /* device-internal File objects are not enumerated in the Object_List */
    zassert_equal(bacfile_count(), 0U, NULL);
    zassert_equal(bacfile_index_to_instance(0), UINT32_MAX, NULL);

    /* the internal path is recognized as such, e.g. by the POSIX backend */
    zassert_true(bacfile_pathname_internal("files/private.key"), NULL);
    zassert_false(bacfile_pathname_internal("files/public.bin"), NULL);

    /* remote ReadProperty and WriteProperty are denied */
    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    rp_data.object_property = PROP_DESCRIPTION;
    zassert_equal(bacfile_read_property(&rp_data), BACNET_STATUS_ERROR, NULL);
    zassert_equal(rp_data.error_code, ERROR_CODE_UNKNOWN_OBJECT, NULL);
    zassert_true(
        characterstring_init_ansi(&char_string, "files/other.key"), NULL);
    wp_data.object_type = OBJECT_FILE;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    zassert_false(bacfile_write_property(&wp_data), NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_UNKNOWN_OBJECT, NULL);

    /* remote File access services are denied */
    read_data.object_instance = object_instance;
    read_data.access = FILE_STREAM_ACCESS;
    zassert_false(bacfile_read_stream_data(&read_data), NULL);
    zassert_true(read_data.endOfFile, NULL);
    read_data.access = FILE_RECORD_ACCESS;
    zassert_false(bacfile_read_record_data(&read_data), NULL);

    /* the device itself can still read the credential file internally */
    bacfile_read_stream_data_callback_set(test_stream_read);
    zassert_true(
        bacfile_read(object_instance, buffer, (uint32_t)sizeof(buffer)) > 0,
        NULL);
    bacfile_read_stream_data_callback_set(NULL);

    /* the flag can be restored for an ordinary File object */
    zassert_true(bacfile_remote_access_set(object_instance, true), NULL);
    zassert_equal(bacfile_count(), 1U, NULL);

    filename_allowed_dir_clear();
    bacfile_cleanup();
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(bacfile_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        bacfile_tests, ztest_unit_test(test_BACnet_File_Object),
        ztest_unit_test(
            test_BACnet_File_Object_name_description_file_type_write),
        ztest_unit_test(test_BACnet_File_Read_Record_Data_late_start),
        ztest_unit_test(test_BACnet_File_Read_Record_Data_end_of_file),
        ztest_unit_test(test_BACnet_File_Write_Record_Data_failure),
        ztest_unit_test(test_BACnet_File_Access_denied_without_allowed_dirs),
        ztest_unit_test(test_BACnet_File_Access_internal_object));

    ztest_run_test_suite(bacfile_tests);
}
#endif
