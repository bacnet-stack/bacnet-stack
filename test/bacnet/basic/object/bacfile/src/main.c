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
#include <bacnet/proplist.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Write the Description property using the WriteProperty handler
 * @param object_instance - object-instance number of the File object
 * @param description - ANSI C string to write
 * @param wp_data - WriteProperty data, which holds any error on return
 * @return true if the property was written
 */
static bool test_description_write(
    uint32_t object_instance,
    const char *description,
    BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    BACNET_CHARACTER_STRING char_string = { 0 };

    characterstring_init_ansi(&char_string, description);
    memset(wp_data, 0, sizeof(*wp_data));
    wp_data->object_type = OBJECT_FILE;
    wp_data->object_instance = object_instance;
    wp_data->object_property = PROP_DESCRIPTION;
    wp_data->array_index = BACNET_ARRAY_ALL;
    wp_data->priority = BACNET_NO_PRIORITY;
    wp_data->application_data_len = encode_application_character_string(
        wp_data->application_data, &char_string);

    return bacfile_write_property(wp_data);
}

/**
 * @brief Read the Description property using the ReadProperty handler
 *  and compare it with an ANSI C string
 * @param object_instance - object-instance number of the File object
 * @param description - expected ANSI C string
 * @return true if the property was read and is the same as expected
 */
static bool
test_description_read_same(uint32_t object_instance, const char *description)
{
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    int len = 0;

    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_DESCRIPTION;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = bacfile_read_property(&rp_data);
    if (len <= 0) {
        return false;
    }
    len = bacapp_decode_application_data(apdu, len, &value);
    if (len <= 0) {
        return false;
    }
    if (value.tag != BACNET_APPLICATION_TAG_CHARACTER_STRING) {
        return false;
    }

    return characterstring_ansi_same(&value.type.Character_String, description);
}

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
    bacnet_object_name_ascii_duplicate_test(
        instance, bacfile_description_duplicate, bacfile_description);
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
    const char *test_description = "Backup of the device configuration";
    const char *test_file_type = "text/plain";
    const int32_t *writable_properties = NULL;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);

    /* the Description is empty until it is set */
    zassert_true(test_description_read_same(object_instance, ""), NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), ""), 0, NULL);

    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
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

    /* the Description is free text: it is not checked as a file path, so it
       can be written without any allowed directory */
    filename_allowed_dir_clear();
    status =
        test_description_write(object_instance, test_description, &wp_data);
    zassert_true(status, NULL);
    zassert_true(
        test_description_read_same(object_instance, test_description), NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), test_description),
        0, NULL);
    /* the pathname is not a property: writing the Description never sets it */
    zassert_is_null(bacfile_pathname(object_instance), NULL);

    /* text that is not valid UTF-8 is rejected and the Description stays */
    status = characterstring_init(&char_string, CHARACTER_UTF8, "\xC3\x28", 2);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(
        test_description_read_same(object_instance, test_description), NULL);

    /* a value that is not a CharacterString is rejected */
    wp_data.application_data_len =
        encode_application_unsigned(wp_data.application_data, 1);
    status = bacfile_write_property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    zassert_true(
        test_description_read_same(object_instance, test_description), NULL);

    /* locking only protects the object from removal: the Description and
       File_Type stay writable, and Read_Only is not changed */
    zassert_false(bacfile_delete_locked(object_instance), NULL);
    zassert_true(bacfile_delete_locked_set(object_instance, true), NULL);
    zassert_true(bacfile_delete_locked(object_instance), NULL);
    BACfile_Writable_Property_List(object_instance, &writable_properties);
    zassert_true(
        property_list_member(writable_properties, PROP_DESCRIPTION), NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_FILE_TYPE), NULL);
    status = test_description_write(object_instance, "locked text", &wp_data);
    zassert_true(status, NULL);
    zassert_true(
        test_description_read_same(object_instance, "locked text"), NULL);
    zassert_false(bacfile_read_only(object_instance), NULL);
    /* locked File objects reject DeleteObject removal */
    zassert_false(bacfile_delete(object_instance), NULL);
    zassert_true(bacfile_valid_instance(object_instance), NULL);
    zassert_true(bacfile_delete_locked(object_instance), NULL);
    zassert_true(bacfile_delete_locked_set(object_instance, false), NULL);
    status =
        test_description_write(object_instance, test_description, &wp_data);
    zassert_true(status, NULL);

    zassert_true(
        test_description_read_same(object_instance, test_description), NULL);

    status = characterstring_init_ansi(&char_string, test_file_type);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_FILE_TYPE;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    status = bacfile_write_property(&wp_data);
    zassert_true(status, NULL);
    zassert_not_null(bacfile_file_type(object_instance), NULL);
    zassert_true(
        bacnet_strcmp(bacfile_file_type(object_instance), test_file_type) == 0,
        NULL);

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

/* the pathname that the File object passed to the file backend last,
   and the number of times that the file backend was called */
static char Backend_Pathname[64];
static unsigned Backend_Calls;

static size_t test_backend_file_size(const char *pathname)
{
    Backend_Calls++;
    bacnet_strncpy(Backend_Pathname, pathname, sizeof(Backend_Pathname));

    return 4;
}

static size_t test_backend_read_stream(
    const char *pathname,
    int32_t fileStartPosition,
    uint8_t *buffer,
    size_t buffer_size)
{
    (void)fileStartPosition;
    (void)buffer;
    Backend_Calls++;
    bacnet_strncpy(Backend_Pathname, pathname, sizeof(Backend_Pathname));

    return buffer_size;
}

static size_t Capacity_Size = 4;
static unsigned Capacity_Writes = 0;

static size_t test_capacity_file_size(const char *pathname)
{
    (void)pathname;

    return Capacity_Size;
}

static size_t test_capacity_write_stream(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *buffer,
    size_t buffer_size)
{
    (void)pathname;
    (void)fileStartPosition;
    (void)buffer;
    Capacity_Writes++;

    return buffer_size;
}

static bool test_capacity_size_set(const char *pathname, size_t file_size)
{
    (void)pathname;
    Capacity_Size = file_size;
    Capacity_Writes++;

    return true;
}

static size_t test_backend_write_stream(
    const char *pathname,
    int32_t fileStartPosition,
    const uint8_t *buffer,
    size_t buffer_size)
{
    (void)fileStartPosition;
    (void)buffer;
    Backend_Calls++;
    bacnet_strncpy(Backend_Pathname, pathname, sizeof(Backend_Pathname));

    return buffer_size;
}

/**
 * @brief Read stream data from a File object like AtomicReadFile does
 * @param object_instance - object-instance number of the File object
 * @return true if the File object has file data to read
 */
static bool test_stream_read(uint32_t object_instance)
{
    BACNET_ATOMIC_READ_FILE_DATA data = { 0 };

    data.object_instance = object_instance;
    data.access = FILE_STREAM_ACCESS;
    data.type.stream.fileStartPosition = 0;
    data.type.stream.requestedOctetCount = 4;

    return bacfile_read_stream_data(&data);
}

/**
 * @brief Write stream data to a File object like AtomicWriteFile does
 * @param object_instance - object-instance number of the File object
 * @return true if the File object has file data to write
 */
static bool test_stream_write(uint32_t object_instance)
{
    BACNET_ATOMIC_WRITE_FILE_DATA data = { 0 };
    const uint8_t value[] = { 'D', 'A', 'T', 'A' };

    data.object_instance = object_instance;
    data.access = FILE_STREAM_ACCESS;
    data.type.stream.fileStartPosition = 0;
    octetstring_init(&data.fileData[0], value, sizeof(value));

    return bacfile_write_stream_data(&data);
}

/**
 * @brief Test that the Description property and the pathname are separate
 *  values, and that only the API can set the pathname
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Description_Pathname_Split)
#else
static void test_BACnet_File_Description_Pathname_Split(void)
#endif
{
    const char *pathname = "files/data.bin";
    const char *texts[] = { "/etc/passwd",     "../../etc/shadow",
                            "files/other.bin", "conf/secrets.ini",
                            "plain text",      "files/private_key.pem" };
    char copy[] = "Copied text";
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    uint32_t object_instance = 1;
    uint32_t other_instance = 2;
    unsigned i = 0;
    bool status = false;

    bacfile_init();
    bacfile_file_size_callback_set(test_backend_file_size);
    bacfile_read_stream_data_callback_set(test_backend_read_stream);
    bacfile_write_stream_data_callback_set(test_backend_write_stream);
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    filename_denied_path_clear();
    zassert_true(filename_denied_path_add("files/private_key.pem"), NULL);

    /* a new File object has no description and no pathname,
       and therefore no file data to access */
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), ""), 0, NULL);
    zassert_is_null(bacfile_pathname(object_instance), NULL);
    Backend_Calls = 0;
    zassert_false(test_stream_read(object_instance), NULL);
    zassert_false(test_stream_write(object_instance), NULL);
    zassert_equal(bacfile_file_size(object_instance), 0, NULL);
    zassert_equal(Backend_Calls, 0, NULL);

    /* the application sets the pathname with the API, which is not
       the Description */
    zassert_true(bacfile_pathname_set(object_instance, pathname), NULL);
    zassert_equal(bacfile_pathname_instance(pathname), object_instance, NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), ""), 0, NULL);
    zassert_true(test_description_read_same(object_instance, ""), NULL);
    Backend_Pathname[0] = '\0';
    zassert_true(test_stream_read(object_instance), NULL);
    zassert_equal(bacnet_strcmp(Backend_Pathname, pathname), 0, NULL);

    /* WriteProperty to the Description stores text, even if the text looks
       like a path, and never changes which file the object accesses */
    for (i = 0; i < ARRAY_SIZE(texts); i++) {
        status = test_description_write(object_instance, texts[i], &wp_data);
        zassert_true(status, "Description=%s\n", texts[i]);
        zassert_true(
            test_description_read_same(object_instance, texts[i]), NULL);
        zassert_equal(
            bacnet_strcmp(bacfile_description(object_instance), texts[i]), 0,
            NULL);
        zassert_equal(
            bacnet_strcmp(bacfile_pathname(object_instance), pathname), 0,
            NULL);
        zassert_equal(
            bacfile_pathname_instance(pathname), object_instance, NULL);
        zassert_equal(
            bacfile_pathname_instance(texts[i]), BACNET_MAX_INSTANCE, NULL);
        Backend_Pathname[0] = '\0';
        zassert_true(test_stream_read(object_instance), NULL);
        zassert_equal(bacnet_strcmp(Backend_Pathname, pathname), 0, NULL);
        Backend_Pathname[0] = '\0';
        zassert_true(test_stream_write(object_instance), NULL);
        zassert_equal(bacnet_strcmp(Backend_Pathname, pathname), 0, NULL);
    }

    /* a File object without a pathname has no file data, even when its
       Description holds the path that another File object uses */
    other_instance = bacfile_create(other_instance);
    zassert_not_equal(other_instance, BACNET_MAX_INSTANCE, NULL);
    status = test_description_write(other_instance, pathname, &wp_data);
    zassert_true(status, NULL);
    zassert_true(test_description_read_same(other_instance, pathname), NULL);
    zassert_is_null(bacfile_pathname(other_instance), NULL);
    zassert_equal(bacfile_pathname_instance(pathname), object_instance, NULL);
    Backend_Calls = 0;
    zassert_false(test_stream_read(other_instance), NULL);
    zassert_false(test_stream_write(other_instance), NULL);
    zassert_equal(bacfile_file_size(other_instance), 0, NULL);
    zassert_equal(Backend_Calls, 0, NULL);

    /* the Description API does not change the pathname */
    zassert_true(bacfile_description_set(object_instance, "Static text"), NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), "Static text"), 0,
        NULL);
    zassert_true(
        test_description_read_same(object_instance, "Static text"), NULL);
    zassert_true(bacfile_description_duplicate(object_instance, copy), NULL);
    copy[0] = 'X';
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), "Copied text"), 0,
        NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_pathname(object_instance), pathname), 0, NULL);
    zassert_true(bacfile_description_set(object_instance, NULL), NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), ""), 0, NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_pathname(object_instance), pathname), 0, NULL);

    /* the pathname API does not change the Description */
    zassert_true(bacfile_description_set(object_instance, "Keep me"), NULL);
    zassert_true(bacfile_pathname_set(object_instance, NULL), NULL);
    zassert_is_null(bacfile_pathname(object_instance), NULL);
    zassert_equal(
        bacnet_strcmp(bacfile_description(object_instance), "Keep me"), 0,
        NULL);
    zassert_false(test_stream_read(object_instance), NULL);

    /* unknown File object */
    zassert_is_null(bacfile_description(BACNET_MAX_INSTANCE - 1), NULL);
    zassert_false(bacfile_description_set(BACNET_MAX_INSTANCE - 1, "x"), NULL);
    zassert_false(
        bacfile_description_duplicate(BACNET_MAX_INSTANCE - 1, "x"), NULL);

    filename_denied_path_clear();
    filename_allowed_dir_clear();
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_cleanup();
}

/**
 * @brief Test that the Description is always writable, including when
 *  Read_Only is TRUE, and that Read_Only only limits the File_Type
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Description_Read_Only)
#else
static void test_BACnet_File_Description_Read_Only(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    const int32_t *writable_properties = NULL;
    uint32_t object_instance = 1;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(
        bacfile_description_set(object_instance, "Read-only file"), NULL);

    /* the Description and the File_Type are writable while the file is */
    BACfile_Writable_Property_List(object_instance, &writable_properties);
    zassert_not_null(writable_properties, NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_DESCRIPTION), NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_FILE_TYPE), NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_OBJECT_NAME), NULL);
    zassert_true(property_list_member(writable_properties, PROP_ARCHIVE), NULL);

    /* Read_Only is about the file data: the Description stays writable */
    zassert_true(bacfile_read_only_set(object_instance, true), NULL);
    BACfile_Writable_Property_List(object_instance, &writable_properties);
    zassert_not_null(writable_properties, NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_DESCRIPTION), NULL);
    zassert_true(
        property_list_member(writable_properties, PROP_OBJECT_NAME), NULL);
    zassert_true(property_list_member(writable_properties, PROP_ARCHIVE), NULL);
    zassert_true(
        test_description_write(object_instance, "changed", &wp_data), NULL);
    zassert_true(test_description_read_same(object_instance, "changed"), NULL);

    /* a read-only file still keeps its File_Type */
    zassert_false(
        property_list_member(writable_properties, PROP_FILE_TYPE), NULL);
    zassert_true(characterstring_init_ansi(&char_string, "text/plain"), NULL);
    wp_data.object_property = PROP_FILE_TYPE;
    wp_data.application_data_len = encode_application_character_string(
        wp_data.application_data, &char_string);
    zassert_false(bacfile_write_property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_not_equal(
        bacnet_strcmp(bacfile_file_type(object_instance), "text/plain"), 0,
        NULL);

    /* the application can also set the Description using the API */
    zassert_true(bacfile_description_set(object_instance, "Updated"), NULL);
    zassert_true(test_description_read_same(object_instance, "Updated"), NULL);

    bacfile_cleanup();
}

/**
 * @brief Test that the Description rejects control characters and accepts
 *  every other printable UTF-8 text (ANSI/ASHRAE 135-2024 12.13.4)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Description_Printable)
#else
static void test_BACnet_File_Description_Printable(void)
#endif
{
    /* C0 controls, DEL, and C1 controls, with the edges of each range */
    const char *const control[] = { "two\nlines",   "tab\there",
                                    "\x1b[31mred",  "low\x1f",
                                    "del\x7f",      "nel\xC2\x85",
                                    "edge\xC2\x80", "edge\xC2\x9F" };
    /* printable text, with the characters next to the control ranges */
    const char *const printable[] = { "",
                                      "Backup of the device",
                                      "a ~b",
                                      "B\xC3\xBCro 2. Stock",
                                      "\xE6\xB8\xA9\xE5\xBA\xA6",
                                      "\xF0\x9F\x8C\xA1",
                                      "nbsp\xC2\xA0" };
    const char invalid_utf8[] = { '\xC3', '\x28', '\0' };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    uint32_t object_instance = 1;
    size_t i;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_description_set(object_instance, "kept"), NULL);
    for (i = 0; i < ARRAY_SIZE(control); i++) {
        zassert_false(
            test_description_write(object_instance, control[i], &wp_data),
            "control[%u]", (unsigned)i);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        /* a rejected write does not change the Description */
        zassert_true(
            test_description_read_same(object_instance, "kept"), "control[%u]",
            (unsigned)i);
        zassert_false(
            bacfile_description_set(object_instance, control[i]),
            "set control[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, "kept"),
            "set control[%u]", (unsigned)i);
        zassert_false(
            bacfile_description_duplicate(object_instance, control[i]),
            "duplicate control[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, "kept"),
            "duplicate control[%u]", (unsigned)i);
    }
    for (i = 0; i < ARRAY_SIZE(printable); i++) {
        zassert_true(
            test_description_write(object_instance, printable[i], &wp_data),
            "printable[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, printable[i]),
            "printable[%u]", (unsigned)i);
        zassert_true(
            bacfile_description_set(object_instance, printable[i]),
            "set printable[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, printable[i]),
            "set printable[%u]", (unsigned)i);
        zassert_true(
            bacfile_description_duplicate(object_instance, printable[i]),
            "duplicate printable[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, printable[i]),
            "duplicate printable[%u]", (unsigned)i);
    }
    zassert_true(bacfile_description_set(object_instance, "kept"), NULL);
    zassert_false(bacfile_description_set(object_instance, invalid_utf8), NULL);
    zassert_true(test_description_read_same(object_instance, "kept"), NULL);
    zassert_false(
        bacfile_description_duplicate(object_instance, invalid_utf8), NULL);
    zassert_true(test_description_read_same(object_instance, "kept"), NULL);
    /* Read_Only does not change what is printable */
    zassert_true(bacfile_read_only_set(object_instance, true), NULL);
    zassert_false(
        test_description_write(object_instance, "two\nlines", &wp_data), NULL);
    zassert_true(
        test_description_write(object_instance, "one line", &wp_data), NULL);

    bacfile_cleanup();
}

/**
 * @brief Test that Object_Name rejects control characters and invalid UTF-8
 *  scalar values and accepts printable UTF-8
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Object_Name_Printable)
#else
static void test_BACnet_File_Object_Name_Printable(void)
#endif
{
    const char *const rejected[] = { ("a\x01"
                                      "b"),
                                     "two\nlines",
                                     "del\x7F",
                                     "c1\xC2\x80",
                                     "c1\xC2\x9F",
                                     "\xED\xA0\x80",
                                     "\xF4\x90\x80\x80" };
    const char *const printable[] = { "File-1", "B\xC3\xBCro",
                                      "\xE6\xB8\xA9\xE5\xBA\xA6",
                                      "\xF0\x9F\x8C\xA1" };
    BACNET_CHARACTER_STRING cstring = { 0 };
    BACNET_CHARACTER_STRING read_name = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    uint32_t object_instance = 1;
    size_t i;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_object_name_set(object_instance, "kept-name"), NULL);
    wp_data.object_type = OBJECT_FILE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_OBJECT_NAME;
    wp_data.array_index = BACNET_ARRAY_ALL;
    for (i = 0; i < ARRAY_SIZE(rejected); i++) {
        zassert_true(
            characterstring_init_ansi(&cstring, rejected[i]),
            "init rejected[%u]", (unsigned)i);
        wp_data.application_data_len = encode_application_character_string(
            wp_data.application_data, &cstring);
        zassert_false(
            bacfile_write_property(&wp_data), "rejected[%u]", (unsigned)i);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_true(bacfile_object_name(object_instance, &read_name), NULL);
        zassert_true(
            characterstring_ansi_same(&read_name, "kept-name"), "rejected[%u]",
            (unsigned)i);
    }
    for (i = 0; i < ARRAY_SIZE(printable); i++) {
        zassert_true(
            characterstring_init_ansi(&cstring, printable[i]),
            "init printable[%u]", (unsigned)i);
        wp_data.application_data_len = encode_application_character_string(
            wp_data.application_data, &cstring);
        zassert_true(
            bacfile_write_property(&wp_data), "printable[%u]", (unsigned)i);
        zassert_true(bacfile_object_name(object_instance, &read_name), NULL);
        zassert_true(
            characterstring_same(&read_name, &cstring), "printable[%u]",
            (unsigned)i);
    }

    bacfile_cleanup();
}

/**
 * @brief Test that the Description rejects a UTF-8 sequence that is not a
 *  Unicode scalar value
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Description_Scalar)
#else
static void test_BACnet_File_Description_Scalar(void)
#endif
{
    /* surrogates, a value above U+10FFFF, and a 5-byte sequence */
    const char *const invalid[] = { "\xED\xA0\x80", "\xED\xBF\xBF",
                                    "\xF4\x90\x80\x80", "\xF5\x80\x80\x80",
                                    "\xF8\x88\x80\x80\x80" };
    /* U+D7FF, U+E000, and U+10FFFF are scalar values */
    const char *const scalar[] = { "\xED\x9F\xBF", "\xEE\x80\x80",
                                   "\xF4\x8F\xBF\xBF" };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    uint32_t object_instance = 1;
    size_t i;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_description_set(object_instance, "kept"), NULL);
    for (i = 0; i < ARRAY_SIZE(invalid); i++) {
        zassert_false(
            test_description_write(object_instance, invalid[i], &wp_data),
            "invalid[%u]", (unsigned)i);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_true(
            test_description_read_same(object_instance, "kept"), "invalid[%u]",
            (unsigned)i);
        zassert_false(
            bacfile_description_set(object_instance, invalid[i]),
            "set invalid[%u]", (unsigned)i);
        zassert_false(
            bacfile_description_duplicate(object_instance, invalid[i]),
            "duplicate invalid[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, "kept"),
            "unchanged invalid[%u]", (unsigned)i);
    }
    for (i = 0; i < ARRAY_SIZE(scalar); i++) {
        zassert_true(
            test_description_write(object_instance, scalar[i], &wp_data),
            "scalar[%u]", (unsigned)i);
        zassert_true(
            test_description_read_same(object_instance, scalar[i]),
            "scalar[%u]", (unsigned)i);
        zassert_true(
            bacfile_description_set(object_instance, scalar[i]),
            "set scalar[%u]", (unsigned)i);
        zassert_true(
            bacfile_description_duplicate(object_instance, scalar[i]),
            "duplicate scalar[%u]", (unsigned)i);
    }

    bacfile_cleanup();
}

/**
 * @brief Test that a Description read does not write past the caller buffer
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Description_Read_Bounds)
#else
static void test_BACnet_File_Description_Read_Bounds(void)
#endif
{
    uint8_t apdu[16] = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint32_t object_instance = 1;
    int len = 0;
    size_t i;

    bacfile_init();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_description_set(object_instance, "bounds"), NULL);
    memset(apdu, 0xA5, sizeof(apdu));
    rp_data.object_type = OBJECT_FILE;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_DESCRIPTION;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    /* one byte cannot hold a CharacterString */
    rp_data.application_data_len = 1;
    len = bacfile_read_property(&rp_data);
    zassert_equal(len, BACNET_STATUS_ABORT, NULL);
    zassert_equal(
        rp_data.error_code, ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED, NULL);
    for (i = 0; i < sizeof(apdu); i++) {
        zassert_equal(apdu[i], 0xA5, "byte %u", (unsigned)i);
    }
    zassert_true(test_description_read_same(object_instance, "bounds"), NULL);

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
static bool Local_File_Ok;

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
    if (!Local_File_Ok || (fileStartPosition != 0) ||
        (buffer_size > sizeof(Local_File_Buf))) {
        return 0;
    }
    if (buffer_size > 0) {
        memcpy(Local_File_Buf, buffer, buffer_size);
    }
    Local_File_Len = buffer_size;
    return buffer_size;
}

static bool test_local_file_size_set(const char *pathname, size_t file_size)
{
    (void)pathname;
    if (!Local_File_Ok || (file_size != 0)) {
        return false;
    }
    Local_File_Len = 0;

    return true;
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
    Local_File_Ok = true;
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

/* a full disk: the write opens and truncates the file, and then fails */
static size_t test_local_write_truncate(
    const char *pathname, int32_t pos, const uint8_t *buffer, size_t len)
{
    (void)pathname;
    (void)pos;
    (void)buffer;
    (void)len;
    Local_File_Len = 0;

    return 0;
}

static bool test_local_size_set_damage(const char *pathname, size_t file_size)
{
    (void)pathname;
    (void)file_size;
    Local_File_Len = 1;

    return false;
}

static bool test_local_record_write_fail(
    const char *pathname,
    int32_t start,
    size_t index,
    const uint8_t *buffer,
    size_t len)
{
    (void)pathname;
    (void)start;
    (void)index;
    (void)buffer;
    (void)len;

    return false;
}

static unsigned Data_Changed_Count;

static void test_data_changed(uint32_t object_instance)
{
    (void)object_instance;
    Data_Changed_Count++;
}

/**
 * @brief A file write invokes the data-changed callback, also when it fails
 *  after it started.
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
    Local_File_Ok = true;
    Data_Changed_Count = 0;
    bacfile_init();
    bacfile_file_size_callback_set(test_local_file_size);
    bacfile_read_stream_data_callback_set(test_local_read_stream);
    bacfile_write_stream_data_callback_set(test_local_write_stream);
    bacfile_file_size_set_callback_set(test_local_file_size_set);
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

    /* A zero-length write at position 0 erases the file. */
    octetstring_init(&awf.fileData[0], cert, 0);
    zassert_true(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 2, NULL);
    zassert_equal(Local_File_Len, 0, NULL);

    /* A failed erase is not success: size 0 also means a missing file. */
    Local_File_Ok = false;
    zassert_false(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 2, NULL);
    zassert_equal(Local_File_Len, 0, NULL);
    Local_File_Ok = true;

    /* File_Size 0 deletes the file data and notifies the change. */
    octetstring_init(&awf.fileData[0], cert, sizeof(cert) - 1);
    zassert_true(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 3, NULL);
    zassert_true(bacfile_file_size_set(object_instance, 0), NULL);
    zassert_equal(Data_Changed_Count, 4, NULL);
    zassert_equal(Local_File_Len, 0, NULL);

    /* A failed write can change the file. The device must know that. */
    zassert_true(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 5, NULL);
    bacfile_write_stream_data_callback_set(test_local_write_truncate);
    zassert_false(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 6, NULL);
    zassert_equal(Local_File_Len, 0, NULL);
    zassert_equal(
        bacfile_write(object_instance, cert, sizeof(cert) - 1), 0, NULL);
    zassert_equal(Data_Changed_Count, 7, NULL);
    zassert_equal(
        bacfile_write_offset(object_instance, 1, cert, sizeof(cert) - 1), 0,
        NULL);
    zassert_equal(Data_Changed_Count, 8, NULL);
    /* nothing is written for zero octets after the start of the file */
    zassert_equal(bacfile_write_offset(object_instance, 1, cert, 0), 0, NULL);
    zassert_equal(Data_Changed_Count, 8, NULL);
    bacfile_write_stream_data_callback_set(test_local_write_stream);
    /* a failed resize is a change only when the size is different */
    zassert_true(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 9, NULL);
    zassert_false(bacfile_file_size_set(object_instance, 5), NULL);
    zassert_equal(Data_Changed_Count, 9, NULL);
    bacfile_file_size_set_callback_set(test_local_size_set_damage);
    zassert_false(bacfile_file_size_set(object_instance, 5), NULL);
    zassert_equal(Data_Changed_Count, 10, NULL);
    /* a write that is refused before it starts is not a change */
    bacfile_read_only_set(object_instance, true);
    zassert_false(bacfile_write_stream_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 10, NULL);
    bacfile_read_only_set(object_instance, false);
    /* a failed record write */
    bacfile_write_record_data_callback_set(test_local_record_write_fail);
    awf.access = FILE_RECORD_ACCESS;
    awf.type.record.fileStartRecord = 0;
    awf.type.record.returnedRecordCount = 1;
    zassert_false(bacfile_write_record_data(&awf), NULL);
    zassert_equal(Data_Changed_Count, 11, NULL);
    bacfile_write_record_data_callback_set(NULL);
    bacfile_file_size_set_callback_set(NULL);

    bacfile_data_changed_callback_set(NULL);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_cleanup();
}

/**
 * @brief A designed file limit rejects the write that would pass it.
 *  135-2024 Clause 14.2, File_Size may restrict allowed values.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(bacfile_tests, test_BACnet_File_Capacity)
#else
static void test_BACnet_File_Capacity(void)
#endif
{
    const char *pathname = "files/cert.pem";
    const uint8_t small[] = { 1, 2, 3, 4 };
    const uint8_t extra[5] = { 1, 2, 3, 4, 5 };
    BACNET_ATOMIC_WRITE_FILE_DATA awf_data = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    uint32_t object_instance = 1;
    int len = 0;

    Capacity_Size = 4;
    Capacity_Writes = 0;
    bacfile_init();
    bacfile_file_size_callback_set(test_capacity_file_size);
    bacfile_write_stream_data_callback_set(test_capacity_write_stream);
    bacfile_file_size_set_callback_set(test_capacity_size_set);
    filename_allowed_dir_clear();
    zassert_true(filename_allowed_dir_add("files"), NULL);
    filename_denied_path_clear();
    object_instance = bacfile_create(object_instance);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    zassert_true(bacfile_pathname_set(object_instance, pathname), NULL);
    zassert_true(bacfile_capacity_set(object_instance, 8), NULL);
    zassert_equal(bacfile_capacity(object_instance), 8, NULL);

    awf_data.object_instance = object_instance;
    awf_data.type.stream.fileStartPosition = 0;
    octetstring_init(&awf_data.fileData[0], small, sizeof(small));
    zassert_true(bacfile_write_stream_data(&awf_data), NULL);
    zassert_equal(Capacity_Writes, 1, NULL);

    Capacity_Writes = 0;
    awf_data.type.stream.fileStartPosition = -1;
    /* current size 4 plus 4 octets equals the limit of 8 */
    zassert_true(bacfile_write_stream_data(&awf_data), NULL);
    Capacity_Writes = 0;
    octetstring_init(&awf_data.fileData[0], extra, sizeof(extra));
    zassert_false(bacfile_write_stream_data(&awf_data), NULL);
    zassert_equal(Capacity_Writes, 0, NULL);

    wp_data.object_type = OBJECT_FILE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_FILE_SIZE;
    len = encode_application_unsigned(wp_data.application_data, 9);
    zassert_true(len > 0, NULL);
    wp_data.application_data_len = len;
    zassert_false(bacfile_write_property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(Capacity_Writes, 0, NULL);

    len = encode_application_unsigned(wp_data.application_data, 0);
    wp_data.application_data_len = len;
    zassert_true(bacfile_write_property(&wp_data), NULL);
    zassert_equal(Capacity_Size, 0, NULL);

    bacfile_file_size_callback_set(NULL);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_file_size_set_callback_set(NULL);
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
        ztest_unit_test(test_BACnet_File_Description_Pathname_Split),
        ztest_unit_test(test_BACnet_File_Description_Read_Only),
        ztest_unit_test(test_BACnet_File_Description_Printable),
        ztest_unit_test(test_BACnet_File_Object_Name_Printable),
        ztest_unit_test(test_BACnet_File_Description_Scalar),
        ztest_unit_test(test_BACnet_File_Description_Read_Bounds),
        ztest_unit_test(test_BACnet_File_Read_Record_Data_late_start),
        ztest_unit_test(test_BACnet_File_Read_Record_Data_end_of_file),
        ztest_unit_test(test_BACnet_File_Write_Record_Data_failure),
        ztest_unit_test(test_BACnet_File_Pathname_Local_and_Denied),
        ztest_unit_test(test_BACnet_File_Data_Changed),
        ztest_unit_test(test_BACnet_File_Capacity));

    ztest_run_test_suite(bacfile_tests);
}
#endif
