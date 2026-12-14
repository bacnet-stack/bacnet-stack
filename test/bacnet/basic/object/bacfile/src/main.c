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

    /* Description write fails closed when no allowed directories are set */
    filename_allowed_dir_clear();
    status = characterstring_init_ansi(&char_string, test_description);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    /* Description write succeeds when directory is in the allowlist */
    zassert_true(filename_allowed_dir_add("files"), NULL);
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
    status = characterstring_init_ansi(&char_string, "conf/secrets.ini");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    /* denied paths are rejected for Description writes even in allowed dir */
    zassert_true(filename_denied_path_add("files/private_key.pem"), NULL);
    status = characterstring_init_ansi(&char_string, "files/private_key.pem");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    filename_denied_path_clear();

    /* locking pathname blocks Description writes with WRITE_ACCESS_DENIED
       while leaving Read_Only=false and File_Type writable */
    zassert_false(bacfile_pathname_locked(object_instance), NULL);
    zassert_true(bacfile_pathname_locked_set(object_instance, true), NULL);
    zassert_true(bacfile_pathname_locked(object_instance), NULL);
    status = characterstring_init_ansi(&char_string, "files/other.txt");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_false(bacfile_read_only(object_instance), NULL);
    /* locked File objects also reject DeleteObject removal */
    zassert_false(bacfile_delete(object_instance), NULL);
    zassert_true(bacfile_valid_instance(object_instance), NULL);
    zassert_true(bacfile_pathname_locked(object_instance), NULL);
    zassert_true(bacfile_pathname_locked_set(object_instance, false), NULL);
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

    /* once unlocked, the File object can be deleted */
    zassert_true(bacfile_delete(object_instance), NULL);
    zassert_false(bacfile_valid_instance(object_instance), NULL);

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
    bacfile_cleanup();
}

static uint8_t Local_File_Buf[64];
static size_t Local_File_Len;

static size_t test_local_file_size(const char *pathname)
{
    (void)pathname;
    return Local_File_Len;
}

static size_t test_local_read_stream(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *buffer,
    size_t buffer_size)
{
    size_t avail;

    (void)pathname;
    if ((fileStartPosition < 0) ||
        ((size_t)fileStartPosition >= Local_File_Len)) {
        return 0;
    }
    avail = Local_File_Len - (size_t)fileStartPosition;
    if (buffer_size < avail) {
        avail = buffer_size;
    }
    memcpy(buffer, &Local_File_Buf[fileStartPosition], avail);
    return avail;
}

static size_t test_local_write_stream(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *buffer,
    size_t buffer_size)
{
    (void)pathname;
    if ((fileStartPosition != 0) || (buffer_size > sizeof(Local_File_Buf))) {
        return 0;
    }
    memcpy(Local_File_Buf, buffer, buffer_size);
    Local_File_Len = buffer_size;
    return buffer_size;
}

/**
 * @brief Test device-local bacfile_pathname_* helpers and denied-path guards
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Pathname_Local_and_Denied)
#else
static void test_BACnet_File_Pathname_Local_and_Denied(void)
#endif
{
    const char *key_path = "certs/server_key.pem";
    const uint8_t secret[] = "PRIVATE-KEY-BYTES";
    uint8_t read_buf[32] = { 0 };
    BACNET_ATOMIC_READ_FILE_DATA arf = { 0 };
    BACNET_ATOMIC_WRITE_FILE_DATA awf = { 0 };
    BACNET_UNSIGNED_INTEGER file_size = 0;
    uint32_t object_instance;

    Local_File_Len = 0;
    bacfile_init();
    bacfile_file_size_callback_set(test_local_file_size);
    bacfile_read_stream_data_callback_set(test_local_read_stream);
    bacfile_write_stream_data_callback_set(test_local_write_stream);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add(key_path), NULL);

    /* device-local pathname helpers work without any File object */
    zassert_equal(
        bacfile_pathname_write(key_path, secret, sizeof(secret) - 1),
        sizeof(secret) - 1, NULL);
    zassert_true(bacfile_pathname_file_size(key_path, &file_size), NULL);
    zassert_equal(file_size, sizeof(secret) - 1, NULL);
    zassert_equal(
        bacfile_pathname_read(key_path, read_buf, sizeof(read_buf)),
        sizeof(secret) - 1, NULL);
    zassert_equal(memcmp(read_buf, secret, sizeof(secret) - 1), 0, NULL);

    /* BACnet File object operations reject a denied pathname */
    object_instance = bacfile_create(10);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_pathname_set(object_instance, key_path), NULL);
    zassert_equal(bacfile_file_size(object_instance), 0, NULL);

    arf.object_instance = object_instance;
    arf.access = FILE_STREAM_ACCESS;
    arf.type.stream.fileStartPosition = 0;
    arf.type.stream.requestedOctetCount = sizeof(secret);
    zassert_false(bacfile_read_stream_data(&arf), NULL);

    awf.object_instance = object_instance;
    awf.access = FILE_STREAM_ACCESS;
    awf.type.stream.fileStartPosition = 0;
    octetstring_init(&awf.fileData[0], secret, sizeof(secret) - 1);
    zassert_false(bacfile_write_stream_data(&awf), NULL);

    filename_denied_path_clear();
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_cleanup();
}

static unsigned Data_Changed_Count;

static void test_data_changed(uint32_t object_instance)
{
    (void)object_instance;
    Data_Changed_Count++;
}

/**
 * @brief A successful file write invokes the data-changed callback.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Data_Changed)
#else
static void test_BACnet_File_Data_Changed(void)
#endif
{
    const char *path = "certs/ca_cert.pem";
    const uint8_t cert[] = "NEW-CERT-DATA";
    BACNET_ATOMIC_WRITE_FILE_DATA awf = { 0 };
    uint32_t object_instance;

    Local_File_Len = 0;
    Data_Changed_Count = 0;
    bacfile_init();
    bacfile_file_size_callback_set(test_local_file_size);
    bacfile_read_stream_data_callback_set(test_local_read_stream);
    bacfile_write_stream_data_callback_set(test_local_write_stream);
    bacfile_data_changed_callback_set(test_data_changed);

    object_instance = bacfile_create(5);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_pathname_set(object_instance, path), NULL);

    awf.object_instance = object_instance;
    awf.access = FILE_STREAM_ACCESS;
    awf.type.stream.fileStartPosition = 0;
    octetstring_init(&awf.fileData[0], cert, sizeof(cert) - 1);
    zassert_true(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 1, NULL);
    zassert_equal(Local_File_Len, sizeof(cert) - 1, NULL);

    bacfile_data_changed_callback_set(NULL);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    bacfile_write_stream_data_callback_set(NULL);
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
        ztest_unit_test(test_BACnet_File_Pathname_Local_and_Denied),
        ztest_unit_test(test_BACnet_File_Data_Changed));

    ztest_run_test_suite(bacfile_tests);
}
#endif
