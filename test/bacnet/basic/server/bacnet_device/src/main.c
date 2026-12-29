/**
 * @file
 * @brief test BACnet Device object APIs
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2004
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <string.h>
#include <bacnet/bacapp.h>
#include <bacnet/bacdcode.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/basic/object/av.h>
#include <bacnet/basic/object/bacfile.h>
#include <bacnet/create_object.h>
#include <bacnet/basic/service/h_apdu.h>
#if defined(BACDL_MSTP)
#include <bacnet/datalink/dlmstp.h>
#endif
#include <bacnet/bactext.h>
#include <datetime_local.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

static BACNET_WRITE_PROPERTY_DATA Test_Write_Property_Store_Data;
bool Test_Write_Property_Return_Value;
static bool Test_Write_Property_Store(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Test_Write_Property_Store_Data = *wp_data;
    return Test_Write_Property_Return_Value;
}

static unsigned Test_Zero_Count(void)
{
    return 0;
}

static uint32_t Test_Create_Stub(uint32_t object_instance)
{
    return object_instance;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Protocol_Object_Types_Supported)
#else
static void test_Device_Protocol_Object_Types_Supported(void)
#endif
{
    object_functions_t object_table[7] = { 0 };
    const BACNET_OBJECT_TYPE object_types[] = { OBJECT_PROPRIETARY_MIN,
                                                OBJECT_PROPRIETARY_MIN + 1,
                                                OBJECT_PROPRIETARY_MIN +
                                                    MAX_ASHRAE_OBJECT_TYPE,
                                                MAX_ASHRAE_OBJECT_TYPE,
                                                MAX_ASHRAE_OBJECT_TYPE - 1,
                                                OBJECT_DEVICE,
                                                MAX_BACNET_OBJECT_TYPE };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    object_functions_t create_table[6] = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    unsigned i;
    int len;

    Device_Init(NULL);
    for (i = 0; i < ARRAY_SIZE(object_table); i++) {
        object_table[i].Object_Type = object_types[i];
        object_table[i].Object_Count = Device_Count;
    }
    Device_Object_Functions_Init(object_table);
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = PROP_PROTOCOL_OBJECT_TYPES_SUPPORTED;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    len = Device_Read_Property_Local(&rpdata);
    zassert_true(len > 0, NULL);
    zassert_equal(bacapp_decode_application_data(apdu, len, &value), len, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_BIT_STRING, NULL);
    zassert_equal(
        bitstring_bits_used(&value.type.Bit_String), MAX_ASHRAE_OBJECT_TYPE,
        NULL);
    for (i = 0; i < MAX_ASHRAE_OBJECT_TYPE; i++) {
        zassert_equal(
            bitstring_bit(&value.type.Bit_String, i),
            (i == OBJECT_DEVICE) || (i == MAX_ASHRAE_OBJECT_TYPE - 1),
            "object type %u", i);
    }
    /* object types that can be created are supported even with zero objects */
    create_table[0].Object_Type = OBJECT_ANALOG_VALUE;
    create_table[0].Object_Count = Test_Zero_Count;
    create_table[0].Object_Create = Test_Create_Stub;
    create_table[1].Object_Type = OBJECT_ANALOG_INPUT;
    create_table[1].Object_Count = Test_Zero_Count;
    create_table[2].Object_Type = OBJECT_ANALOG_OUTPUT;
    create_table[2].Object_Create = Test_Create_Stub;
    create_table[3].Object_Type = OBJECT_DEVICE;
    create_table[3].Object_Count = Device_Count;
    create_table[4].Object_Type = OBJECT_PROPRIETARY_MIN;
    create_table[4].Object_Create = Test_Create_Stub;
    create_table[5].Object_Type = MAX_BACNET_OBJECT_TYPE;
    Device_Object_Functions_Init(create_table);
    len = Device_Read_Property_Local(&rpdata);
    zassert_true(len > 0, NULL);
    zassert_equal(bacapp_decode_application_data(apdu, len, &value), len, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_BIT_STRING, NULL);
    zassert_equal(
        bitstring_bits_used(&value.type.Bit_String), MAX_ASHRAE_OBJECT_TYPE,
        NULL);
    for (i = 0; i < MAX_ASHRAE_OBJECT_TYPE; i++) {
        zassert_equal(
            bitstring_bit(&value.type.Bit_String, i),
            (i == OBJECT_DEVICE) || (i == OBJECT_ANALOG_VALUE) ||
                (i == OBJECT_ANALOG_OUTPUT),
            "object type %u", i);
    }
    Device_Init(NULL);
}

/**
 * @brief Only successful child object renames change the database revision.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Object_Name_Database_Revision)
#else
static void test_Device_Object_Name_Database_Revision(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    BACNET_CHARACTER_STRING name;
    BACNET_CHARACTER_STRING actual_name;
    uint32_t revision;
    const uint32_t instance = 123456;

    Device_Init(NULL);
    zassert_equal(Analog_Value_Create(instance), instance, NULL);
    wpdata.object_type = OBJECT_ANALOG_VALUE;
    wpdata.object_instance = instance;
    wpdata.object_property = PROP_OBJECT_NAME;
    wpdata.array_index = BACNET_ARRAY_ALL;
    characterstring_init_ansi(&name, "Renamed child for revision test");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    revision = Device_Database_Revision();
    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
    zassert_true(Analog_Value_Object_Name(instance, &actual_name), NULL);
    zassert_true(characterstring_same(&name, &actual_name), NULL);

    zassert_true(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);

    zassert_true(
        Device_Object_Name(Device_Object_Instance_Number(), &name), NULL);
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_false(Device_Write_Property(&wpdata), NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_DUPLICATE_NAME, NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);

    characterstring_init_ansi(&name, "");
    wpdata.application_data_len =
        encode_application_character_string(wpdata.application_data, &name);
    zassert_false(Device_Write_Property(&wpdata), NULL);
    zassert_equal(Device_Database_Revision(), revision + 1, NULL);
    zassert_true(Analog_Value_Object_Name(instance, &name), NULL);
    zassert_true(characterstring_same(&name, &actual_name), NULL);
    zassert_true(Analog_Value_Delete(instance), NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Range)
#else
static void test_Device_Write_Property_Range(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    const int16_t utc_offset_good[] = { 0, -60, 300, -1440, 1440 };
    const int16_t utc_offset_bad[] = { -1441, 1441 };
    unsigned i;
    bool status = false;

    Device_Init(NULL);
    Device_Set_Vendor_Identifier(1234);
    apdu_timeout_set(5000);
    apdu_retries_set(5);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.array_index = BACNET_ARRAY_ALL;

    wpdata.object_property = PROP_NUMBER_OF_APDU_RETRIES;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT8_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(apdu_retries(), 5, NULL);

    wpdata.object_property = PROP_APDU_TIMEOUT;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT16_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(apdu_timeout(), 5000, NULL);

    wpdata.object_property = PROP_VENDOR_IDENTIFIER;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data),
        UINT16_MAX + 1u);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(Device_Vendor_Identifier(), 1234, NULL);

    /* UTC_Offset: the clock accepts the write, so it reads back */
    datetime_local_utc_offset_accept_set(true);
    wpdata.object_property = PROP_UTC_OFFSET;
    for (i = 0; i < ARRAY_SIZE(utc_offset_good); i++) {
        wpdata.application_data_len = encode_application_signed(
            wpdata.application_data, utc_offset_good[i]);
        status = Device_Write_Property(&wpdata);
        zassert_true(status, "UTC_Offset=%d", utc_offset_good[i]);
        zassert_equal(Device_UTC_Offset(), utc_offset_good[i], NULL);
    }
    for (i = 0; i < ARRAY_SIZE(utc_offset_bad); i++) {
        wpdata.application_data_len = encode_application_signed(
            wpdata.application_data, utc_offset_bad[i]);
        status = Device_Write_Property(&wpdata);
        zassert_false(status, "UTC_Offset=%d", utc_offset_bad[i]);
        zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(Device_UTC_Offset(), 1440, NULL);
    }
    /* the clock refuses the write */
    datetime_local_utc_offset_accept_set(false);
    wpdata.application_data_len =
        encode_application_signed(wpdata.application_data, -120);
    status = Device_Write_Property(&wpdata);
    zassert_false(status, NULL);
    zassert_equal(wpdata.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wpdata.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_equal(Device_UTC_Offset(), 1440, NULL);
    zassert_false(Device_UTC_Offset_Set(-120), NULL);
    datetime_local_utc_offset_accept_set(true);
}

static BACNET_OBJECT_TYPE test_find_free_object_type(
    BACNET_OBJECT_TYPE avoid_1, BACNET_OBJECT_TYPE avoid_2)
{
    BACNET_OBJECT_TYPE object_type = MAX_BACNET_OBJECT_TYPE;
    unsigned i = 0;
    unsigned start = OBJECT_PROPRIETARY_MIN;

    if (start >= MAX_BACNET_OBJECT_TYPE) {
        start = 0;
    }

    for (i = start; i < MAX_BACNET_OBJECT_TYPE; i++) {
        object_type = (BACNET_OBJECT_TYPE)i;
        if ((object_type != avoid_1) && (object_type != avoid_2) &&
            (Device_Object_Functions_Find(object_type) == NULL)) {
            return object_type;
        }
    }

    for (i = 0; i < start; i++) {
        object_type = (BACNET_OBJECT_TYPE)i;
        if ((object_type != avoid_1) && (object_type != avoid_2) &&
            (Device_Object_Functions_Find(object_type) == NULL)) {
            return object_type;
        }
    }

    return MAX_BACNET_OBJECT_TYPE;
}

/**
 * @brief Test ReadProperty API
 */
static void test_Device_Data_Sharing(void)
{
    const uint32_t instance = 123;
    unsigned count;
    bool status = false;
    uint32_t test_instance;
    const int32_t skip_fail_property_list[] = { -1 };

    Device_Init(NULL);
    Device_Write_Property_Store_Callback_Set(Test_Write_Property_Store);
    status = Device_Set_Object_Instance_Number(instance);
    zassert_true(status, NULL);
    test_instance = Device_Object_Instance_Number();
    zassert_equal(test_instance, instance, NULL);
    status = Device_Valid_Object_Instance_Number(BACNET_MAX_INSTANCE);
    zassert_false(status, NULL);
    count = Device_Count();
    zassert_equal(count, 1, NULL);
    test_instance = Device_Index_To_Instance(0);
    zassert_equal(test_instance, instance, NULL);
    /* perform a general test for RP/WP */
    bacnet_object_properties_read_write_test(
        OBJECT_DEVICE, instance, Device_Property_Lists, Device_Read_Property,
        Device_Write_Property, skip_fail_property_list);
}

/**
 * @brief Test basic API
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, testDevice)
#else
static void testDevice(void)
#endif
{
    bool status = false;
    const char *name = "Patricia";
    BACNET_REINITIALIZE_DEVICE_DATA rd_data = { 0 };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    BACNET_DELETE_OBJECT_DATA delete_data = { 0 };
    BACNET_LIST_ELEMENT_DATA list_data = { 0 };
    BACNET_PROPERTY_ID property = 0;
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    uint32_t object_instance = 0;
    BACNET_CHARACTER_STRING char_string = { 0 }, test_char_string = { 0 };
    uint8_t uuid[16] = { 0 }, test_uuid[16] = { 0 };
    BACNET_TIMESTAMP time_of_restart = { 0 }, test_time_of_restart = { 0 };
    BACNET_DATE_TIME date_time = { 0 }, test_date_time = { 0 };
    const char *name_string = NULL;
    unsigned count = 0;
    int len = 0, time_diff = 0;
    unsigned i, writable;
    const int32_t *properties;
    struct special_property_list_t property_list;

    Device_Init(NULL);
    status = Device_Set_Object_Instance_Number(0);
    zassert_equal(Device_Object_Instance_Number(), 0, NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE);
    zassert_equal(Device_Object_Instance_Number(), BACNET_MAX_INSTANCE, NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE / 2);
    zassert_equal(
        Device_Object_Instance_Number(), (BACNET_MAX_INSTANCE / 2), NULL);
    zassert_true(status, NULL);
    status = Device_Set_Object_Instance_Number(BACNET_MAX_INSTANCE + 1);
    zassert_not_equal(
        Device_Object_Instance_Number(), (BACNET_MAX_INSTANCE + 1), NULL);
    zassert_false(status, NULL);

    Device_Set_System_Status(STATUS_NON_OPERATIONAL, true);
    zassert_equal(Device_System_Status(), STATUS_NON_OPERATIONAL, NULL);

    zassert_equal(Device_Vendor_Identifier(), BACNET_VENDOR_ID, NULL);

    Device_Set_Model_Name(name, strlen(name));
    zassert_equal(strcmp(Device_Model_Name(), name), 0, NULL);

    /* Reinitialize with no device password */
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_COLDSTART;
    characterstring_init_ansi(&rd_data.password, NULL);
    status = Device_Reinitialize_Password_Set(NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_DEVICE, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_SUCCESS, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service no password */
    status = Device_Reinitialize_Password_Set("valid");
    zassert_true(status, NULL);
    status = characterstring_init_ansi(&rd_data.password, NULL);
    zassert_true(status, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SECURITY, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PASSWORD_FAILURE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service invalid password */
    status = characterstring_init_ansi(&rd_data.password, "invalid");
    zassert_true(status, NULL);
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SECURITY, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PASSWORD_FAILURE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device valid password, service valid password */
    characterstring_init_ansi(&rd_data.password, "valid");
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    /* Reinitialize with device valid password, service too long password */
    characterstring_init_ansi(&rd_data.password, "abcdefghijklmnopqrstuvwxyz");
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PARAMETER_OUT_OF_RANGE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    /* Reinitialize with device no password, unsupported state */
    status = Device_Reinitialize_Password_Set(NULL);
    zassert_true(status, NULL);
    rd_data.state = BACNET_REINIT_MAX;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    zassert_equal(
        rd_data.error_code, ERROR_CODE_PARAMETER_OUT_OF_RANGE, "error-code=%s",
        bactext_error_code_name(rd_data.error_code));
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
#if !defined(BACNET_BACKUP_RESTORE)
    rd_data.state = BACNET_REINIT_STARTBACKUP;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_ENDBACKUP;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_STARTRESTORE;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_ENDRESTORE;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_ABORTRESTORE;
    status = Device_Reinitialize(&rd_data);
    zassert_false(status, NULL);
    zassert_equal(
        rd_data.error_class, ERROR_CLASS_SERVICES, "error-class=%s",
        bactext_error_class_name(rd_data.error_class));
#endif
    rd_data.error_class = ERROR_CLASS_DEVICE;
    rd_data.error_code = ERROR_CODE_SUCCESS;
    rd_data.state = BACNET_REINIT_ACTIVATE_CHANGES;
    status = Device_Reinitialize(&rd_data);
    zassert_true(status, NULL);
    zassert_equal(
        rd_data.state, Device_Reinitialized_State(), "state=%d", rd_data.state);
    Device_Reinitialize_State_Set(BACNET_REINIT_IDLE);
    zassert_equal(Device_Reinitialized_State(), BACNET_REINIT_IDLE, NULL);
    /* test Object_List API */
    count = Device_Object_List_Count();
    zassert_true(count > 0, NULL);
    status = Device_Object_List_Identifier(0, &object_type, &object_instance);
    zassert_false(status, NULL);
    status = Device_Object_List_Identifier(1, &object_type, &object_instance);
    zassert_true(status, NULL);
    status = Device_Valid_Object_Id(object_type, object_instance);
    zassert_true(status, NULL);
    object_type = OBJECT_DEVICE;
    object_instance = Device_Object_Instance_Number();
    for (property = 0; property < MAX_BACNET_PROPERTY_ID; property++) {
        if (Device_Objects_Property_List_Member(
                object_type, object_instance, property)) {
            continue;
        }
        if ((property == PROP_ALL) || (property == PROP_REQUIRED) ||
            (property == PROP_OPTIONAL) || (property == PROP_PROPERTY_LIST)) {
            continue;
        }
        rpdata.object_property = property;
        rpdata.array_index = BACNET_ARRAY_ALL;
        len = Device_Read_Property(&rpdata);
        zassert_equal(
            len, BACNET_STATUS_ERROR,
            "property '%s' array_index=ALL: Missing.\n",
            bactext_property_name(rpdata.object_property));
        /* shrink the number space and skip proprietary range values */
        if (property == PROP_RESERVED_RANGE_MAX) {
            property = PROP_RESERVED_RANGE_MIN2 - 1;
        }
        /* shrink the number space to known values */
        if (property == PROP_RESERVED_RANGE_LAST) {
            break;
        }
    }
    /* test Object Name API */
    status = Device_Set_Object_Name(NULL);
    zassert_false(status, NULL);
    characterstring_init_ansi(&char_string, "Teddy");
    status = Device_Set_Object_Name(&char_string);
    zassert_true(status, NULL);
    Device_Object_Name(Device_Object_Instance_Number(), &test_char_string);
    status = characterstring_same(&char_string, &test_char_string);
    zassert_true(status, NULL);
    Device_Object_Name_ANSI_Init("Tuxedo");
    name_string = Device_Object_Name_ANSI();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, "Tuxedo"), 0, NULL);
    status = Device_Object_Name_Copy(
        OBJECT_DEVICE, Device_Object_Instance_Number(), &test_char_string);
    zassert_true(status, NULL);
    status = characterstring_same(&char_string, &test_char_string);
    /* UUID tests */
    Device_UUID_Get(NULL, 0);
    Device_UUID_Set(NULL, 0);
    Device_UUID_Get(test_uuid, sizeof(test_uuid));
    for (int i = 0; i < 16; i++) {
        zassert_equal(test_uuid[i], 0, NULL);
    }
    Device_UUID_Init();
    Device_UUID_Get(uuid, sizeof(uuid));
    status = false;
    for (int i = 0; i < 16; i++) {
        if (uuid[i] != test_uuid[i]) {
            status = true;
        }
    }
    zassert_true(status, NULL);
    Device_UUID_Set(test_uuid, sizeof(test_uuid));
    Device_UUID_Get(uuid, sizeof(uuid));
    for (int i = 0; i < 16; i++) {
        zassert_equal(uuid[i], test_uuid[i], NULL);
    }
    name_string = Device_Vendor_Name();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Set_Vendor_Name(NULL, 0);
    zassert_true(status, NULL);
    name_string = Device_Firmware_Revision();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Set_Firmware_Revision(NULL, 0);
    zassert_true(status, NULL);
    name_string = Device_Description();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Set_Description(NULL, 0);
    zassert_true(status, NULL);
    name_string = Device_Location();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Set_Location(NULL, 0);
    zassert_true(status, NULL);
    name_string = Device_Serial_Number();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Serial_Number_Set(NULL, 0);
    zassert_true(status, NULL);
    Device_Set_Time_Of_Restart(NULL);
    time_of_restart.tag = TIME_STAMP_TIME;
    time_of_restart.value.time.hour = 1;
    time_of_restart.value.time.min = 2;
    time_of_restart.value.time.sec = 3;
    time_of_restart.value.time.hundredths = 4;
    Device_Set_Time_Of_Restart(&time_of_restart);
    Device_Time_Of_Restart(&test_time_of_restart);
    status = bacapp_timestamp_same(&time_of_restart, &test_time_of_restart);
    zassert_true(status, NULL);
    Device_Set_Database_Revision(0);
    zassert_equal(Device_Database_Revision(), 0, NULL);
    Device_Inc_Database_Revision();
    zassert_equal(Device_Database_Revision(), 1, NULL);
    Device_Inc_Database_Revision();
    zassert_equal(Device_Database_Revision(), 2, NULL);
    Device_getCurrentDateTime(&date_time);
    datetime_local(&date_time.date, &date_time.time, NULL, NULL);
    time_diff = datetime_compare(&date_time, &test_date_time);
    zassert_equal(time_diff, 0, NULL);
    Device_UTC_Offset_Set(-60);
    time_diff = Device_UTC_Offset();
    zassert_equal(time_diff, -60, NULL);
    status = Device_Daylight_Savings_Status();
    zassert_false(status, NULL);
    name_string = Device_Application_Software_Version();
    zassert_not_null(name_string, NULL);
    zassert_true(strlen(name_string) > 0, NULL);
    status = Device_Set_Application_Software_Version(
        name_string, strlen(name_string));
    zassert_true(status, NULL);

    /* Add/Remove List Elements */
    list_data.object_type = OBJECT_DEVICE;
    list_data.object_instance = Device_Object_Instance_Number();
    list_data.object_property = PROP_ACTIVE_COV_SUBSCRIPTIONS;
    list_data.array_index = BACNET_ARRAY_ALL;
    list_data.application_data = NULL;
    list_data.application_data_len = 0;
    list_data.first_failed_element_number = 0;
    list_data.error_class = ERROR_CLASS_DEVICE;
    list_data.error_code = ERROR_CODE_SUCCESS;
    len = Device_Add_List_Element(&list_data);
    zassert_true(len < 0, NULL);
    list_data.object_type = OBJECT_ANALOG_VALUE;
    list_data.object_instance = BACNET_MAX_INSTANCE;
    len = Device_Add_List_Element(&list_data);
    zassert_true(len < 0, NULL);
    list_data.object_instance = 1;
    len = Device_Add_List_Element(&list_data);
    zassert_true(len < 0, NULL);
    zassert_equal(
        list_data.error_code, ERROR_CODE_UNKNOWN_OBJECT, "error-code=%s",
        bactext_error_code_name(list_data.error_code));
    Device_Remove_List_Element(&list_data);
    zassert_equal(
        list_data.error_code, ERROR_CODE_UNKNOWN_OBJECT, "error-code=%s",
        bactext_error_code_name(list_data.error_code));
    list_data.object_type = OBJECT_ANALOG_INPUT;
    len = Device_Add_List_Element(&list_data);
    zassert_true(len < 0, NULL);
    zassert_equal(
        list_data.error_code, ERROR_CODE_UNKNOWN_OBJECT, "error-code=%s",
        bactext_error_code_name(list_data.error_code));

    /* COV API tests */
    status = Device_COV(OBJECT_ANALOG_VALUE, BACNET_MAX_INSTANCE);
    zassert_false(status, NULL);
    Device_COV_Clear(OBJECT_ANALOG_VALUE, BACNET_MAX_INSTANCE);
    status = Device_Encode_Value_List(
        OBJECT_ANALOG_VALUE, BACNET_MAX_INSTANCE, NULL);
    zassert_false(status, NULL);
    /* create/delete object tests */
    uint32_t count_before = Device_Object_List_Count();
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    create_data.application_data_len = 0;
    create_data.error_class = ERROR_CLASS_DEVICE;
    create_data.error_code = ERROR_CODE_SUCCESS;
    create_data.first_failed_element_number = 0;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_not_equal(create_data.object_instance, BACNET_MAX_INSTANCE, NULL);
    uint32_t count_after_create = Device_Object_List_Count();
    zassert_equal(
        count_after_create, count_before + 1,
        "object list count should increase by 1");
    status = Device_Valid_Object_Id(
        create_data.object_type, create_data.object_instance);
    zassert_true(status, NULL);
    delete_data.object_type = create_data.object_type;
    delete_data.object_instance = create_data.object_instance;
    delete_data.error_class = ERROR_CLASS_DEVICE;
    delete_data.error_code = ERROR_CODE_SUCCESS;
    status = Device_Delete_Object(&delete_data);
    zassert_true(status, NULL);
    zassert_equal(delete_data.error_code, ERROR_CODE_SUCCESS, NULL);
    uint32_t count_after_delete = Device_Object_List_Count();
    zassert_equal(
        count_after_delete, count_before,
        "object list count should return to prior value");
    status = Device_Valid_Object_Id(
        delete_data.object_type, delete_data.object_instance);
    zassert_false(status, NULL);
    status = Device_Delete_Object(&delete_data);
    zassert_false(status, NULL);
    /* known object without delete */
    delete_data.object_type = OBJECT_DEVICE;
    delete_data.object_instance = Device_Object_Instance_Number();
    delete_data.error_class = ERROR_CLASS_DEVICE;
    delete_data.error_code = ERROR_CODE_SUCCESS;
    status = Device_Delete_Object(&delete_data);
    zassert_false(status, NULL);
    delete_data.object_type = MAX_BACNET_OBJECT_TYPE;
    status = Device_Delete_Object(&delete_data);
    zassert_false(status, NULL);
    /* known object without create */
    create_data.object_type = OBJECT_DEVICE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    create_data.application_data_len = 0;
    create_data.error_class = ERROR_CLASS_DEVICE;
    create_data.error_code = ERROR_CODE_SUCCESS;
    create_data.first_failed_element_number = 0;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    create_data.object_type = MAX_BACNET_OBJECT_TYPE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    /* COV value list */
    status = Device_Value_List_Supported(OBJECT_DEVICE);
    zassert_false(status, NULL);
    /* object timers */
    Device_Timer(1000);
    /* property lists */
    count = Device_Object_List_Count();
    for (i = 1; i <= count; i++) {
        bool valid = false;

        valid =
            Device_Object_List_Identifier(i, &object_type, &object_instance);
        zassert_true(valid, "object-list[%u] is not valid", i);
        valid = Device_Valid_Object_Id(object_type, object_instance);
        zassert_true(valid, NULL);
        Device_Objects_Writable_Property_List(
            object_type, object_instance, &properties);
        zassert_not_null(properties, NULL);
        writable = property_list_count(properties);
        zassert_true(
            writable > 0, "%s-%u has no writable properties",
            bactext_object_type_name(object_type), object_instance);
        Device_Objects_Property_List(
            object_type, object_instance, &property_list);
        zassert_true(property_list.Required.count > 0, NULL);
    }
}
/**
 * @brief Test CharacterString-backed device property accessors and setters.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_CharacterString_Property_Values)
#else
static void test_Device_CharacterString_Property_Values(void)
#endif
{
    bool status = false;
    BACNET_CHARACTER_STRING object_name = { 0 };
    const char *name_string = NULL;
    const char *vendor_name = "Widget Co";
    const char *model_name = "Model-42";
    const char *firmware_revision = "1.2.3";
    const char *software_version = "BACnet Stack 1.2.3";
    const char *description = "Test Device Description";
    const char *location = "Test Location";
    const char *serial_number = "SN-12345";

    Device_Init(NULL);

    status = Device_Set_Object_Name(NULL);
    zassert_false(status, NULL);
    characterstring_init_ansi(&object_name, "Teddy");
    status = Device_Set_Object_Name(&object_name);
    zassert_true(status, NULL);
    status = Device_Object_Name(Device_Object_Instance_Number(), &object_name);
    zassert_true(status, NULL);
    zassert_true(characterstring_ansi_same(&object_name, "Teddy"), NULL);

    Device_Object_Name_ANSI_Init("Tuxedo");
    name_string = Device_Object_Name_ANSI();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, "Tuxedo"), 0, NULL);

    status = Device_Set_Vendor_Name(vendor_name, strlen(vendor_name));
    zassert_true(status, NULL);
    name_string = Device_Vendor_Name();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, vendor_name), 0, NULL);

    status = Device_Set_Model_Name(model_name, strlen(model_name));
    zassert_true(status, NULL);
    name_string = Device_Model_Name();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, model_name), 0, NULL);

    status = Device_Set_Firmware_Revision(
        firmware_revision, strlen(firmware_revision));
    zassert_true(status, NULL);
    name_string = Device_Firmware_Revision();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, firmware_revision), 0, NULL);

    status = Device_Set_Application_Software_Version(
        software_version, strlen(software_version));
    zassert_true(status, NULL);
    name_string = Device_Application_Software_Version();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, software_version), 0, NULL);

    status = Device_Set_Description(description, strlen(description));
    zassert_true(status, NULL);
    name_string = Device_Description();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, description), 0, NULL);

    status = Device_Set_Location(location, strlen(location));
    zassert_true(status, NULL);
    name_string = Device_Location();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, location), 0, NULL);

    status = Device_Serial_Number_Set(serial_number, strlen(serial_number));
    zassert_true(status, NULL);
    name_string = Device_Serial_Number();
    zassert_not_null(name_string, NULL);
    zassert_equal(strcmp(name_string, serial_number), 0, NULL);
}

/**
 * @brief Test Device_Last_Restart_Reason_Set() and Device_Last_Restart_Reason()
 */
static void test_Device_Last_Restart_Reason(void)
{
    BACNET_RESTART_REASON reason;
    bool status;
    unsigned i;

    Device_Init(NULL);
    /* default value after init shall be RESTART_REASON_UNKNOWN */
    reason = Device_Last_Restart_Reason();
    zassert_equal(reason, RESTART_REASON_UNKNOWN, NULL);

    /* loop over every valid value (0..BACNET_RESTART_REASON_MAX-1) */
    for (i = 0; i < BACNET_RESTART_REASON_MAX; i++) {
        reason = (BACNET_RESTART_REASON)i;
        status = Device_Last_Restart_Reason_Set(reason);
        zassert_true(status, "reason=%u rejected", i);
        zassert_equal(
            Device_Last_Restart_Reason(), reason, "reason=%u mismatch", i);
    }

    /* BACNET_RESTART_REASON_MAX (256) is out-of-range and must be rejected;
     * the previously stored value shall be unchanged */
    status = Device_Last_Restart_Reason_Set(BACNET_RESTART_REASON_MAX);
    zassert_false(status, NULL);
    zassert_equal(
        Device_Last_Restart_Reason(),
        (BACNET_RESTART_REASON)(BACNET_RESTART_REASON_MAX - 1), NULL);
}

/**
 * @brief Test object function table APIs for index/add/init
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Object_Functions_APIs)
#else
static void test_Device_Object_Functions_APIs(void)
#endif
{
    bool status;
    bool indexed = false;
    unsigned index;
    struct object_functions *entry = NULL;
    BACNET_OBJECT_TYPE add_type;
    BACNET_OBJECT_TYPE init_type;
    BACNET_OBJECT_TYPE skipped_type;
    object_functions_t proprietary_object = { 0 };
    object_functions_t proprietary_init_table[3] = { 0 };

    Device_Init(NULL);

    add_type = test_find_free_object_type(
        MAX_BACNET_OBJECT_TYPE, MAX_BACNET_OBJECT_TYPE);
    zassert_true(add_type < MAX_BACNET_OBJECT_TYPE, NULL);

    proprietary_object.Object_Type = add_type;
    status = Device_Object_Functions_Add(&proprietary_object);
    zassert_true(status, NULL);
    zassert_equal(
        Device_Object_Functions_Find(add_type), &proprietary_object, NULL);

    for (index = 0; true; index++) {
        entry = Device_Object_Functions_Index(index);
        if (!entry) {
            break;
        }
        if (entry == &proprietary_object) {
            indexed = true;
            break;
        }
    }
    zassert_true(indexed, NULL);

    init_type = test_find_free_object_type(add_type, MAX_BACNET_OBJECT_TYPE);
    zassert_true(init_type < MAX_BACNET_OBJECT_TYPE, NULL);
    skipped_type = test_find_free_object_type(add_type, init_type);
    zassert_true(skipped_type < MAX_BACNET_OBJECT_TYPE, NULL);

    proprietary_init_table[0].Object_Type = init_type;
    proprietary_init_table[1].Object_Type = MAX_BACNET_OBJECT_TYPE;
    proprietary_init_table[2].Object_Type = skipped_type;

    zassert_is_null(Device_Object_Functions_Find(init_type), NULL);
    zassert_is_null(Device_Object_Functions_Find(skipped_type), NULL);

    Device_Object_Functions_Init(proprietary_init_table);

    zassert_equal(
        Device_Object_Functions_Find(init_type), &proprietary_init_table[0],
        NULL);
    zassert_is_null(Device_Object_Functions_Find(skipped_type), NULL);
}

#if defined(BACDL_MSTP)
/**
 * @brief Test that WriteProperty of the MS/TP Max_Info_Frames property
 *  accepts 1 to 255, and rejects the other values without passing them
 *  to the datalink.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Max_Info_Frames_Range)
#else
static void test_Device_Write_Property_Max_Info_Frames_Range(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_good[] = { 1, 2, 255 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_bad[] = { 0, 256, 65536 };
    unsigned i = 0;
    bool status = false;

    Device_Init(NULL);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.priority = BACNET_NO_PRIORITY;
    wpdata.object_property = PROP_MAX_INFO_FRAMES;

    for (i = 0; i < ARRAY_SIZE(max_info_frames_good); i++) {
        wpdata.application_data_len = encode_application_unsigned(
            wpdata.application_data, max_info_frames_good[i]);
        status = Device_Write_Property(&wpdata);
        zassert_true(
            status, "Max_Info_Frames=%lu",
            (unsigned long)max_info_frames_good[i]);
        zassert_equal(dlmstp_max_info_frames(), max_info_frames_good[i], NULL);
    }
    dlmstp_set_max_info_frames(5);
    for (i = 0; i < ARRAY_SIZE(max_info_frames_bad); i++) {
        wpdata.error_class = ERROR_CLASS_DEVICE;
        wpdata.error_code = ERROR_CODE_SUCCESS;
        wpdata.application_data_len = encode_application_unsigned(
            wpdata.application_data, max_info_frames_bad[i]);
        status = Device_Write_Property(&wpdata);
        zassert_false(
            status, "Max_Info_Frames=%lu",
            (unsigned long)max_info_frames_bad[i]);
        zassert_equal(wpdata.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wpdata.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(dlmstp_max_info_frames(), 5, NULL);
    }
}
#endif

/**
 * @brief Test Device_Write_Property with empty application payload
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Write_Property_Empty_Payload)
#else
static void test_Device_Write_Property_Empty_Payload(void)
#endif
{
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status;

    Device_Init(NULL);
    wp_data.object_type = OBJECT_DEVICE;
    wp_data.object_instance = Device_Object_Instance_Number();
    /* Choose a property that is NOT a list property */
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len = 0;

    status = Device_Write_Property(&wp_data);

    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_SERVICES, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_TAG, NULL);
}

#if defined(BACNET_BACKUP_RESTORE)
/**
 * @brief Test that internal reads and writes of other objects, such as
 *  object property references, let the backup failure timeout expire
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Failure_Timeout_Internal_Access)
#else
static void test_Device_Backup_Failure_Timeout_Internal_Access(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_WRITE_PROPERTY_DATA wpdata = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    int len = 0;

    Device_Init(NULL);
    Device_Configuration_File_Set(0, config_file);
    Device_Backup_Failure_Timeout_Set(1);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_PERFORMING_A_BACKUP);
    Device_Backup_Failure_Timeout_Restart();

    Device_Timer(250);
    rpdata.object_type = OBJECT_DEVICE;
    rpdata.object_instance = Device_Object_Instance_Number();
    rpdata.object_property = PROP_OBJECT_NAME;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    len = Device_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    /* a File object that is not a configuration file */
    Device_Timer(250);
    rpdata.object_type = OBJECT_FILE;
    rpdata.object_instance = config_file + 1;
    (void)Device_Read_Property(&rpdata);

    Device_Timer(250);
    wpdata.object_type = OBJECT_DEVICE;
    wpdata.object_instance = Device_Object_Instance_Number();
    wpdata.object_property = PROP_NUMBER_OF_APDU_RETRIES;
    wpdata.array_index = BACNET_ARRAY_ALL;
    wpdata.application_data_len = bacnet_unsigned_application_encode(
        wpdata.application_data, sizeof(wpdata.application_data), 3);
    status = Device_Write_Property(&wpdata);
    zassert_true(status, NULL);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* the one second timeout expires despite the internal access */
    Device_Timer(250);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    Device_Configuration_File_Set(0, 0);
}

/**
 * @brief Test that reading a configuration File object restarts the
 *  backup failure timeout
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Failure_Timeout_Configuration_File)
#else
static void test_Device_Backup_Failure_Timeout_Configuration_File(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };

    Device_Init(NULL);
    Device_Configuration_File_Set(0, config_file);
    Device_Backup_Failure_Timeout_Set(1);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_PERFORMING_A_BACKUP);
    Device_Backup_Failure_Timeout_Restart();

    Device_Timer(600);
    rpdata.object_type = OBJECT_FILE;
    rpdata.object_instance = config_file;
    rpdata.object_property = PROP_OBJECT_NAME;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    /* the File object may not exist, but the request still counts */
    (void)Device_Read_Property(&rpdata);
    Device_Timer(600);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* without another request the restarted timeout expires */
    Device_Timer(400);
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    Device_Configuration_File_Set(0, 0);
}
#endif

/**
 * @}
 */

static bool Test_Create_Approve_Allowed = true;
static uint32_t Test_Create_Approve_Calls = 0;
static uint32_t Test_Uncounted_Create_Calls = 0;

static uint32_t test_uncounted_object_create(uint32_t object_instance)
{
    Test_Uncounted_Create_Calls++;
    if (object_instance == BACNET_MAX_INSTANCE) {
        return 1;
    }

    return object_instance;
}

static bool test_device_create_object_approve(BACNET_CREATE_OBJECT_DATA *data)
{
    Test_Create_Approve_Calls++;
    if (!Test_Create_Approve_Allowed) {
        data->error_class = ERROR_CLASS_RESOURCES;
        data->error_code = ERROR_CODE_NO_SPACE_FOR_OBJECT;
        return false;
    }

    return true;
}

/**
 * @brief Test Device_Create_Object limits and approval callback
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Create_Object_Limits)
#else
static void test_Device_Create_Object_Limits(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    BACNET_DELETE_OBJECT_DATA delete_data = { 0 };
    object_functions_t uncounted_table[2] = { { 0 } };
    unsigned default_list_max = 0;
    unsigned default_type_max = 0;
    unsigned base_count = 0;
    uint32_t av_instance = BACNET_MAX_INSTANCE;
    uint32_t bv_instance = BACNET_MAX_INSTANCE;
    bool status = false;

    Device_Init(NULL);
    Device_Delete_Objects();
    default_list_max = Device_Create_Object_List_Max();
    default_type_max = Device_Create_Object_Type_Max();
    zassert_equal(default_list_max, BACNET_CREATE_OBJECT_LIST_MAX, NULL);
    zassert_equal(default_type_max, BACNET_CREATE_OBJECT_TYPE_MAX, NULL);

    /* NULL data */
    zassert_false(Device_Create_Object(NULL), NULL);

    /* Per-type cap */
    base_count = Device_Object_List_Count();
    Device_Create_Object_List_Max_Set(base_count + 10);
    Device_Create_Object_Type_Max_Set(1);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    av_instance = create_data.object_instance;

    /* 2nd AV hits per-type cap */
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Existing AV still reports OBJECT_IDENTIFIER_ALREADY_EXISTS at cap */
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = av_instance;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        create_data.error_code, ERROR_CODE_OBJECT_IDENTIFIER_ALREADY_EXISTS,
        NULL);

    /* Another type still succeeds within its own per-type cap */
    create_data.object_type = OBJECT_BINARY_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    bv_instance = create_data.object_instance;

    /* Per-device cap across types */
    Device_Create_Object_Type_Max_Set(10);
    Device_Create_Object_List_Max_Set(Device_Object_List_Count());
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Deleting an object frees capacity for a new create */
    delete_data.object_type = OBJECT_BINARY_VALUE;
    delete_data.object_instance = bv_instance;
    status = Device_Delete_Object(&delete_data);
    zassert_true(status, NULL);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);

    /* Zero cap blocks dynamic creation */
    Device_Create_Object_List_Max_Set(0);
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Application approval callback */
    Device_Create_Object_List_Max_Set(base_count + 10);
    Device_Create_Object_Type_Max_Set(10);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Calls = 0;
    Test_Create_Approve_Allowed = false;
    create_data.object_type = OBJECT_ANALOG_INPUT;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Create_Approve_Calls, 1, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    Test_Create_Approve_Allowed = true;
    status = Device_Create_Object(&create_data);
    zassert_true(status, NULL);
    zassert_equal(Test_Create_Approve_Calls, 2, NULL);

    /* Custom object table with Object_Create but missing Object_Count */
    Device_Create_Object_Callback_Set(NULL);
    uncounted_table[0].Object_Type = OBJECT_ANALOG_VALUE;
    uncounted_table[0].Object_Create = test_uncounted_object_create;
    uncounted_table[1].Object_Type = MAX_BACNET_OBJECT_TYPE;
    Device_Init(uncounted_table);

    Test_Uncounted_Create_Calls = 0;
    Device_Create_Object_List_Max_Set(10);
    Device_Create_Object_Type_Max_Set(10);
    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = BACNET_MAX_INSTANCE;
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Uncounted_Create_Calls, 0, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    Device_Create_Object_Type_Max_Set(0);
    status = Device_Create_Object(&create_data);
    zassert_false(status, NULL);
    zassert_equal(Test_Uncounted_Create_Calls, 0, NULL);
    zassert_equal(create_data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(create_data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* Restore defaults and cleanup */
    Device_Init(NULL);
    Device_Create_Object_Callback_Set(NULL);
    Device_Create_Object_List_Max_Set(default_list_max);
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Delete_Objects();
}

#if defined(BACNET_BACKUP_RESTORE)
static uint8_t Test_Restore_Buffer[MAX_APDU * 8];
static size_t Test_Restore_Buffer_Len = 0;

static size_t test_restore_file_size(const char *pathname)
{
    (void)pathname;
    return Test_Restore_Buffer_Len;
}

static size_t test_restore_file_read(
    const char *pathname, int32_t offset, uint8_t *buffer, size_t buffer_size)
{
    size_t remaining = 0;
    size_t to_copy = 0;

    (void)pathname;
    if ((offset < 0) || ((size_t)offset >= Test_Restore_Buffer_Len)) {
        return 0;
    }
    remaining = Test_Restore_Buffer_Len - (size_t)offset;
    to_copy = (remaining < buffer_size) ? remaining : buffer_size;
    memcpy(buffer, &Test_Restore_Buffer[offset], to_copy);

    return to_copy;
}

/**
 * @brief Test Device_End_Restore marks failure when CreateObject fails
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_End_Restore_Create_Failure)
#else
static void test_Device_End_Restore_Create_Failure(void)
#endif
{
    const uint32_t config_file = 7;
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    unsigned default_list_max = 0;
    unsigned default_type_max = 0;
    int encoded_len = 0;

    Device_Init(NULL);
    Device_Delete_Objects();
    default_list_max = Device_Create_Object_List_Max();
    default_type_max = Device_Create_Object_Type_Max();

    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-restore.bin");
    bacfile_file_size_callback_set(test_restore_file_size);
    bacfile_read_stream_data_callback_set(test_restore_file_read);
    Device_Configuration_File_Set(0, config_file);

    create_data.object_type = OBJECT_ANALOG_VALUE;
    create_data.object_instance = 1;
    encoded_len =
        create_object_encode_service_request(Test_Restore_Buffer, &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len = (size_t)encoded_len;

    /* Capacity limit failure during restore must end in RESTORE_FAILURE */
    Device_Create_Object_Type_Max_Set(0);
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_RESTORE_FAILURE, NULL);
    zassert_false(Analog_Value_Valid_Instance(1), NULL);

    /* Approval callback rejection during restore must end in RESTORE_FAILURE */
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Allowed = false;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_RESTORE_FAILURE, NULL);
    zassert_false(Analog_Value_Valid_Instance(1), NULL);

    /* Approved restore within limits succeeds and ends in IDLE */
    Test_Create_Approve_Allowed = true;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    zassert_true(Analog_Value_Valid_Instance(1), NULL);

    /* Static / already-existing objects (e.g. Device, config File) restore
     * cleanly even with zero limits and a rejecting approval callback */
    create_data.object_type = OBJECT_DEVICE;
    create_data.object_instance = Device_Object_Instance_Number();
    encoded_len =
        create_object_encode_service_request(Test_Restore_Buffer, &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len = (size_t)encoded_len;

    create_data.object_type = OBJECT_FILE;
    create_data.object_instance = config_file;
    encoded_len = create_object_encode_service_request(
        &Test_Restore_Buffer[Test_Restore_Buffer_Len], &create_data);
    zassert_true(encoded_len > 0, NULL);
    Test_Restore_Buffer_Len += (size_t)encoded_len;

    Device_Create_Object_List_Max_Set(0);
    Device_Create_Object_Type_Max_Set(0);
    Device_Create_Object_Callback_Set(test_device_create_object_approve);
    Test_Create_Approve_Allowed = false;
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);

    /* Cleanup */
    Device_Create_Object_Callback_Set(NULL);
    Device_Create_Object_List_Max_Set(default_list_max);
    Device_Create_Object_Type_Max_Set(default_type_max);
    Device_Configuration_File_Set(0, 0);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}

static size_t Test_Backup_Bytes;
static bool Test_Backup_Limit_Writes;
static size_t Test_Backup_Write_Limit;
static unsigned Test_Backup_Write_Count;
static bool Test_Backup_Store_Data;

static size_t test_backup_file_write(
    const char *pathname,
    int32_t offset,
    const uint8_t *buffer,
    size_t buffer_size)
{
    size_t written = buffer_size;

    (void)pathname;
    Test_Backup_Write_Count++;
    if (Test_Backup_Limit_Writes && (written > Test_Backup_Write_Limit)) {
        written = Test_Backup_Write_Limit;
    }
    if (Test_Backup_Store_Data && (offset >= 0) &&
        ((size_t)offset + written <= sizeof(Test_Restore_Buffer))) {
        memcpy(&Test_Restore_Buffer[offset], buffer, written);
        if ((size_t)offset + written > Test_Restore_Buffer_Len) {
            Test_Restore_Buffer_Len = (size_t)offset + written;
        }
    }
    Test_Backup_Bytes += written;

    return written;
}

/**
 * @brief Test Device_Start_Backup marks failure when the record of an
 *  object does not fit in the APDU, instead of leaving the object out
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Start_Backup_Record_Overflow)
#else
static void test_Device_Start_Backup_Record_Overflow(void)
#endif
{
    const uint32_t config_file = 7;
    const uint32_t large_file = 8;
    /* the longest string that a CharacterString can hold */
    char description[MAX_CHARACTER_STRING_BYTES] = { 0 };

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    Device_Configuration_File_Set(0, config_file);
    zassert_equal(bacfile_create(large_file), large_file, NULL);

    /* the records of all the objects fit */
    Test_Backup_Bytes = 0;
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    zassert_true(Test_Backup_Bytes > 0, NULL);

    /* the Description is too large for the record of the File object */
    memset(description, 'D', sizeof(description) - 1);
    zassert_true(bacfile_description_set(large_file, description), NULL);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);

    /* the next backup works again when the record fits */
    zassert_true(bacfile_description_set(large_file, "short"), NULL);
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);

    /* Cleanup */
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}

/**
 * @brief Test Device_Start_Backup marks failure when the backup file
 *  does not store the whole record
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Start_Backup_Short_Write)
#else
static void test_Device_Start_Backup_Short_Write(void)
#endif
{
    const uint32_t config_file = 7;

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_write_stream_data_callback_set(NULL);
    Device_Configuration_File_Set(0, config_file);
    Test_Backup_Limit_Writes = false;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;

    /* a configuration File with no pathname stores nothing */
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 0, NULL);

    /* a write that stores no bytes fails the backup */
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    Test_Backup_Write_Limit = 0;
    Test_Backup_Limit_Writes = true;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 1, NULL);
    zassert_equal(Test_Backup_Bytes, 0, NULL);

    /* a write that stores fewer bytes than the record fails the backup */
    Test_Backup_Write_Limit = 1;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_BACKUP_FAILURE, NULL);
    zassert_equal(Test_Backup_Write_Count, 1, NULL);
    zassert_equal(Test_Backup_Bytes, 1, NULL);

    /* a complete write lets the next backup succeed */
    Test_Backup_Limit_Writes = false;
    Test_Backup_Bytes = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    zassert_true(Test_Backup_Bytes > 1, NULL);

    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    Test_Backup_Limit_Writes = false;
    Device_Delete_Objects();
}

/**
 * @brief Test Device_Start_Backup and Device_End_Restore round trip when an
 *  object has a long Description that requires multiple CreateObject records
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(device_tests, test_Device_Backup_Restore_Long_Description)
#else
static void test_Device_Backup_Restore_Long_Description(void)
#endif
{
    const uint32_t config_file = 7;
    const uint32_t large_file = 8;
    char description[MAX_CHARACTER_STRING_BYTES] = { 0 };
    size_t long_len = 0;
    unsigned short_writes = 0;
    unsigned long_writes = 0;

    if (MAX_APDU <= 64) {
        return;
    }
    long_len = MAX_APDU - 51;
    if (long_len >= sizeof(description)) {
        long_len = sizeof(description) - 1;
    }

    Device_Init(NULL);
    Device_Delete_Objects();
    bacfile_create(config_file);
    bacfile_pathname_set(config_file, "test-backup.bin");
    bacfile_write_stream_data_callback_set(test_backup_file_write);
    bacfile_file_size_callback_set(test_restore_file_size);
    bacfile_read_stream_data_callback_set(test_restore_file_read);
    Device_Configuration_File_Set(0, config_file);
    zassert_equal(bacfile_create(large_file), large_file, NULL);

    /* Baseline backup with short description */
    zassert_true(bacfile_description_set(large_file, "short"), NULL);
    Test_Backup_Limit_Writes = false;
    Test_Backup_Store_Data = false;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    short_writes = Test_Backup_Write_Count;

    /* Backup with a long Description splits the object across >1 record */
    memset(description, 'L', long_len);
    description[long_len] = '\0';
    zassert_true(bacfile_description_set(large_file, description), NULL);
    zassert_true(bacfile_archive_set(large_file, true), NULL);
    Test_Restore_Buffer_Len = 0;
    Test_Backup_Store_Data = true;
    Test_Backup_Bytes = 0;
    Test_Backup_Write_Count = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Start_Backup();
    zassert_equal(
        Device_Backup_And_Restore_State(), BACKUP_STATE_PERFORMING_A_BACKUP,
        NULL);
    long_writes = Test_Backup_Write_Count;
    zassert_true(long_writes > short_writes, NULL);
    zassert_true(Test_Restore_Buffer_Len > MAX_APDU, NULL);

    /* Restore recreates the object and preserves both long Description and
       Archive across the split CreateObject records */
    Device_Start_Restore();
    Device_End_Restore();
    zassert_equal(Device_Backup_And_Restore_State(), BACKUP_STATE_IDLE, NULL);
    zassert_true(bacfile_valid_instance(large_file), NULL);
    zassert_true(bacfile_archive(large_file), NULL);
    zassert_not_null(bacfile_description(large_file), NULL);
    zassert_equal(
        strcmp(bacfile_description(large_file), description), 0, NULL);

    /* Cleanup */
    Test_Backup_Store_Data = false;
    Test_Restore_Buffer_Len = 0;
    Device_Backup_And_Restore_State_Set(BACKUP_STATE_IDLE);
    Device_Configuration_File_Set(0, 0);
    bacfile_write_stream_data_callback_set(NULL);
    bacfile_file_size_callback_set(NULL);
    bacfile_read_stream_data_callback_set(NULL);
    Device_Delete_Objects();
}
#endif

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(device_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
#if defined(BACNET_BACKUP_RESTORE)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_CharacterString_Property_Values),
        ztest_unit_test(test_Device_Last_Restart_Reason),
        ztest_unit_test(test_Device_Object_Functions_APIs),
        ztest_unit_test(test_Device_Backup_Failure_Timeout_Internal_Access),
        ztest_unit_test(test_Device_Backup_Failure_Timeout_Configuration_File),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        ztest_unit_test(test_Device_Create_Object_Limits),
        ztest_unit_test(test_Device_End_Restore_Create_Failure),
        ztest_unit_test(test_Device_Start_Backup_Record_Overflow),
        ztest_unit_test(test_Device_Start_Backup_Short_Write),
        ztest_unit_test(test_Device_Backup_Restore_Long_Description));
#elif defined(BACDL_MSTP)
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Write_Property_Max_Info_Frames_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_CharacterString_Property_Values),
        ztest_unit_test(test_Device_Last_Restart_Reason),
        ztest_unit_test(test_Device_Object_Functions_APIs),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        ztest_unit_test(test_Device_Create_Object_Limits));
#else
    ztest_test_suite(
        device_tests, ztest_unit_test(testDevice),
        ztest_unit_test(test_Device_Protocol_Object_Types_Supported),
        ztest_unit_test(test_Device_Data_Sharing),
        ztest_unit_test(test_Device_Write_Property_Range),
        ztest_unit_test(test_Device_Object_Name_Database_Revision),
        ztest_unit_test(test_Device_CharacterString_Property_Values),
        ztest_unit_test(test_Device_Last_Restart_Reason),
        ztest_unit_test(test_Device_Object_Functions_APIs),
        ztest_unit_test(test_Device_Write_Property_Empty_Payload),
        ztest_unit_test(test_Device_Create_Object_Limits));
#endif

    ztest_run_test_suite(device_tests);
}
#endif
