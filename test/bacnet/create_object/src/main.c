/**
 * @file
 * @brief Unit test for CreateObject service encode and decode API
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date August 2023
 * @section LICENSE
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/bacdest.h>
#include <bacnet/create_object.h>
#include <bacnet/bactext.h>

static uint32_t Test_Create_Object_Returned_Instance = BACNET_MAX_INSTANCE;
static uint32_t Test_Delete_Object_Instance = BACNET_MAX_INSTANCE;
static BACNET_WRITE_PROPERTY_DATA Test_Write_Property_Data;
static bool Test_Write_Property_Return_Status;
static BACNET_READ_PROPERTY_DATA Test_Read_Property_Data;
static bool Test_Read_Property_Return_Status;
static bool Test_Approve_Callback_Called;
static bool Test_Approve_Callback_Return;
static bool Test_Approve_Callback_Custom_Error;

static bool test_create_object_approve_function(BACNET_CREATE_OBJECT_DATA *data)
{
    Test_Approve_Callback_Called = true;
    if ((!Test_Approve_Callback_Return) && Test_Approve_Callback_Custom_Error) {
        data->error_class = ERROR_CLASS_RESOURCES;
        data->error_code = ERROR_CODE_NO_SPACE_FOR_OBJECT;
    }

    return Test_Approve_Callback_Return;
}

/**
 * @brief CreateObject service handler for an object
 * @ingroup ObjHelpers
 * @param object_instance [in] instance number of the object to create,
 *  or BACNET_MAX_INSTANCE to create the next free object instance
 * @return object instance number created, or BACNET_MAX_INSTANCE if not
 */
static uint32_t test_create_object_function(uint32_t object_instance)
{
    (void)object_instance;
    return Test_Create_Object_Returned_Instance;
}

/**
 * @brief DeleteObject service handler for an object
 * @ingroup ObjHelpers
 * @param object_instance [in] instance number of the object to delete
 * @return true if the object instance is deleted
 */
static bool test_delete_object_function(uint32_t object_instance)
{
    Test_Delete_Object_Instance = object_instance;
    return true;
}

/** Attempts to write a new value to one property for this object type
 *  of a given instance.
 * A function template; @see device.c for assignment to object types.
 * @ingroup ObjHelpers
 *
 * @param wp_data [in] Pointer to the BACnet_Write_Property_Data structure,
 *                     which is packed with the information from the WP request.
 * @return The length of the apdu encoded or -1 for error or
 *         -2 for abort message.
 */
static bool test_write_property_function(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Test_Write_Property_Data = *wp_data;
    return Test_Write_Property_Return_Status;
}

static int test_read_property_function(BACNET_READ_PROPERTY_DATA *rp_data)
{
    Test_Read_Property_Data = *rp_data;
    return Test_Read_Property_Return_Status;
}

static void test_CreateObjectCodec(BACNET_CREATE_OBJECT_DATA *data)
{
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_CREATE_OBJECT_DATA test_data = { 0 };
    int len = 0, apdu_len = 0, null_len = 0, test_len = 0;
    bool object_supported = false, object_exists = false, status = false;

    test_len = create_object_service_request_encode(NULL, 0, data);
    zassert_equal(test_len, 0, NULL);
    null_len = create_object_service_request_encode(NULL, sizeof(apdu), data);
    apdu_len = create_object_service_request_encode(apdu, sizeof(apdu), data);
    zassert_equal(apdu_len, null_len, NULL);
    zassert_true(apdu_len != BACNET_STATUS_ERROR, NULL);
    null_len = create_object_decode_service_request(apdu, apdu_len, NULL);
    test_len = create_object_decode_service_request(apdu, apdu_len, &test_data);
    zassert_equal(test_len, null_len, NULL);
    zassert_equal(
        apdu_len, test_len, "apdu_len=%d test_len=%d", apdu_len, test_len);
    while (test_len) {
        test_len--;
        len = create_object_decode_service_request(apdu, test_len, &test_data);
        if (data->object_instance == BACNET_MAX_INSTANCE) {
            if (test_len == 4) {
                /* optional list-of-values */
                continue;
            }
        } else {
            if (test_len == 7) {
                /* optional list-of-values */
                continue;
            }
        }
        zassert_equal(
            len, BACNET_STATUS_REJECT, "len=%d test_len=%d", len, test_len);
    }
    /* test service processing */
    apdu_len = create_object_service_request_encode(apdu, sizeof(apdu), data);
    test_len = create_object_decode_service_request(apdu, apdu_len, &test_data);
    zassert_equal(test_len, apdu_len, NULL);
    /* processing - error case */
    status = create_object_process(
        NULL, object_supported, object_exists, NULL, NULL, NULL);
    zassert_equal(status, false, NULL);
    /* processing - error case */
    status = create_object_process(
        data, object_supported, object_exists, NULL, NULL, NULL);
    zassert_equal(status, false, NULL);
    zassert_equal(data->error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(data->error_code, ERROR_CODE_UNSUPPORTED_OBJECT_TYPE, NULL);
    /* processing - error case */
    object_supported = true;
    object_exists = true;
    status = create_object_process(
        data, object_supported, object_exists, test_create_object_function,
        test_delete_object_function, test_write_property_function);
    zassert_equal(status, false, NULL);
    zassert_equal(data->error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        data->error_code, ERROR_CODE_OBJECT_IDENTIFIER_ALREADY_EXISTS, NULL);
    /* processing - error case */
    object_supported = true;
    object_exists = false;
    status = create_object_process(
        data, object_supported, object_exists, NULL,
        test_delete_object_function, test_write_property_function);
    zassert_equal(status, false, NULL);
    zassert_equal(data->error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        data->error_code, ERROR_CODE_DYNAMIC_CREATION_NOT_SUPPORTED, NULL);
    /* processing - error case */
    object_supported = true;
    object_exists = false;
    Test_Create_Object_Returned_Instance = BACNET_MAX_INSTANCE;
    status = create_object_process(
        data, object_supported, object_exists, test_create_object_function,
        test_delete_object_function, test_write_property_function);
    zassert_equal(status, false, NULL);
    zassert_equal(data->error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(data->error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);
    /* processing - error case */
    object_supported = true;
    object_exists = false;
    Test_Create_Object_Returned_Instance = 12345;
    Test_Write_Property_Return_Status = false;
    status = create_object_process(
        data, object_supported, object_exists, test_create_object_function,
        test_delete_object_function, test_write_property_function);
    if (data->application_data_len) {
        zassert_equal(status, false, NULL);
        zassert_equal(
            data->error_class, ERROR_CLASS_PROPERTY, "error_class=%s",
            bactext_error_class_name(data->error_class));
        zassert_equal(
            data->error_code, ERROR_CODE_WRITE_ACCESS_DENIED, "error_code=%s",
            bactext_error_code_name(data->error_code));
    } else {
        zassert_equal(status, true, NULL);
    }
    /* processing - successful case */
    object_supported = true;
    object_exists = false;
    if (data->object_instance != BACNET_MAX_INSTANCE) {
        Test_Create_Object_Returned_Instance = data->object_instance;
    } else {
        Test_Create_Object_Returned_Instance = 12345;
    }
    Test_Write_Property_Return_Status = true;
    status = create_object_process(
        data, object_supported, object_exists, test_create_object_function,
        test_delete_object_function, test_write_property_function);
    zassert_equal(status, true, NULL);
    zassert_equal(
        data->object_instance, Test_Create_Object_Returned_Instance, NULL);
    zassert_equal(
        data->first_failed_element_number, 0, "first_failed_element_number=%u",
        data->first_failed_element_number);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_CreateObject)
#else
static void test_CreateObject(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA data = {
        .object_instance = 1,
        .object_type = OBJECT_ANALOG_OUTPUT,
        .application_data_len = 0,
        .application_data = { 0 },
        .error_class = ERROR_CLASS_PROPERTY,
        .error_code = ERROR_CODE_SUCCESS,
    };
    BACNET_PROPERTY_VALUE value[2] = {
        { .next = NULL,
          .priority = BACNET_NO_PRIORITY,
          .propertyArrayIndex = BACNET_ARRAY_ALL,
          .propertyIdentifier = PROP_OBJECT_NAME,
          .value = { .tag = BACNET_APPLICATION_TAG_CHARACTER_STRING,
                     .type.Character_String = { .encoding = CHARACTER_UTF8,
                                                .length = 4,
                                                .value = "Test" } } },
        { .next = NULL,
          .priority = 1,
          .propertyArrayIndex = BACNET_ARRAY_ALL,
          .propertyIdentifier = PROP_PRESENT_VALUE,
          .value = { .tag = BACNET_APPLICATION_TAG_REAL, .type.Real = 42.0 } },
    };
    int len = 0;

    /* encode two initial values */
    len = create_object_encode_initial_value(
        data.application_data, len, &value[0]);
    data.application_data_len += len;
    len = create_object_encode_initial_value(
        data.application_data, len, &value[1]);
    data.application_data_len += len;
    /* test encoding and decoding of CreateObject service */
    test_CreateObjectCodec(&data);
    data.object_instance = BACNET_MAX_INSTANCE;
    test_CreateObjectCodec(&data);
    /* validate the last write */
    zassert_equal(
        Test_Write_Property_Data.object_instance, data.object_instance, NULL);
    zassert_equal(Test_Write_Property_Data.object_type, data.object_type, NULL);
    zassert_equal(
        Test_Write_Property_Data.array_index, value[1].propertyArrayIndex,
        NULL);
    zassert_equal(
        Test_Write_Property_Data.object_property, value[1].propertyIdentifier,
        NULL);
    /* test with no initial values */
    data.object_instance = 1;
    data.application_data_len = 0;
    test_CreateObjectCodec(&data);
    data.object_instance = BACNET_MAX_INSTANCE;
    test_CreateObjectCodec(&data);
}

static void test_CreateObjectAckCodec(BACNET_CREATE_OBJECT_DATA *data)
{
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_CREATE_OBJECT_DATA test_data = { 0 };
    int len = 0, apdu_len = 0, null_len = 0, test_len = 0;
    uint8_t invoke_id = 0;

    null_len = create_object_ack_service_encode(NULL, data);
    apdu_len = create_object_ack_service_encode(apdu, data);
    zassert_equal(apdu_len, null_len, NULL);
    zassert_true(apdu_len != BACNET_STATUS_ERROR, NULL);
    null_len = create_object_ack_service_decode(apdu, apdu_len, NULL);
    test_len = create_object_ack_service_decode(apdu, apdu_len, &test_data);
    zassert_equal(test_len, null_len, NULL);
    zassert_equal(
        apdu_len, test_len, "apdu_len=%d test_len=%d", apdu_len, test_len);
    while (test_len) {
        test_len--;
        len = create_object_ack_service_decode(apdu, test_len, &test_data);
        zassert_equal(
            len, BACNET_STATUS_ERROR, "len=%d test_len=%d", len, test_len);
    }
    null_len = create_object_ack_encode(NULL, invoke_id, data);
    apdu_len = create_object_ack_encode(apdu, invoke_id, data);
    zassert_equal(apdu_len, null_len, NULL);
    zassert_true(apdu_len > 0, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_CreateObject)
#else
static void test_CreateObjectACK(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA data = { 0 };

    test_CreateObjectAckCodec(&data);
    data.object_instance = BACNET_MAX_INSTANCE;
    test_CreateObjectAckCodec(&data);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_CreateObjectError)
#else
static void test_CreateObjectError(void)
#endif
{
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_CREATE_OBJECT_DATA data = { 0 }, test_data = { 0 };
    int len = 0, apdu_len = 0, null_len = 0, test_len = 0;
    uint8_t invoke_id = 0;

    data.error_class = ERROR_CLASS_SERVICES;
    data.error_code = ERROR_CODE_REJECT_PARAMETER_OUT_OF_RANGE;
    data.first_failed_element_number = 0;
    null_len = create_object_error_ack_service_encode(NULL, &data);
    apdu_len = create_object_error_ack_service_encode(apdu, &data);
    zassert_equal(apdu_len, null_len, NULL);
    null_len =
        create_object_error_ack_service_decode(NULL, apdu_len, &test_data);
    zassert_equal(null_len, BACNET_STATUS_REJECT, NULL);
    null_len = create_object_error_ack_service_decode(apdu, apdu_len, NULL);
    zassert_equal(apdu_len, null_len, NULL);
    test_len =
        create_object_error_ack_service_decode(apdu, apdu_len, &test_data);
    zassert_equal(apdu_len, test_len, NULL);
    zassert_equal(test_data.error_class, data.error_class, NULL);
    zassert_equal(test_data.error_code, data.error_code, NULL);
    zassert_equal(
        test_data.first_failed_element_number, data.first_failed_element_number,
        NULL);
    while (test_len) {
        test_len--;
        len =
            create_object_error_ack_service_decode(apdu, test_len, &test_data);
        zassert_equal(
            len, BACNET_STATUS_REJECT, "len=%d test_len=%d", len, test_len);
    }
    null_len = create_object_error_ack_encode(NULL, invoke_id, &data);
    apdu_len = create_object_error_ack_encode(apdu, invoke_id, &data);
    zassert_equal(apdu_len, null_len, NULL);
    zassert_true(apdu_len > 0, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_create_object_writable)
#else
static void test_create_object_writable(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA data = {
        .object_instance = 1,
        .object_type = OBJECT_ANALOG_OUTPUT,
        .application_data_len = 0,
        .application_data = { 0 },
        .error_class = ERROR_CLASS_PROPERTY,
        .error_code = ERROR_CODE_SUCCESS,
        .continue_on_error = true,
    };
    BACNET_PROPERTY_VALUE value[] = {
        { .next = NULL,
          .priority = BACNET_NO_PRIORITY,
          .propertyArrayIndex = BACNET_ARRAY_ALL,
          .propertyIdentifier = PROP_OBJECT_NAME,
          .value = { .tag = BACNET_APPLICATION_TAG_CHARACTER_STRING,
                     .type.Character_String = { .encoding = CHARACTER_UTF8,
                                                .length = 4,
                                                .value = "Test" } } },
        { .next = NULL,
          .priority = 1,
          .propertyArrayIndex = BACNET_ARRAY_ALL,
          .propertyIdentifier = PROP_PRESENT_VALUE,
          .value = { .tag = BACNET_APPLICATION_TAG_REAL, .type.Real = 42.0 } },
        { .next = NULL,
          .priority = 1,
          .propertyArrayIndex = BACNET_MAX_PRIORITY,
          .propertyIdentifier = PROP_PRIORITY_ARRAY,
          .value = { .tag = BACNET_APPLICATION_TAG_REAL, .type.Real = 42.0 } },
        { .next = NULL,
          .priority = BACNET_NO_PRIORITY,
          .propertyArrayIndex = 0,
          .propertyIdentifier = PROP_PROPERTY_LIST,
          .value = { .tag = BACNET_APPLICATION_TAG_UNSIGNED_INT,
                     .type.Unsigned_Int = 4 } },
    };
    int len = 0, apdu_len = 0, i = 0;
    uint8_t apdu[480] = { 0 };
    size_t apdu_size = sizeof(apdu);
    int32_t required_properties[] = {
        /* unordered list of required properties */
        PROP_OBJECT_NAME, PROP_PRESENT_VALUE, PROP_PRIORITY_ARRAY,
        PROP_PROPERTY_LIST, -1
    };
    int32_t no_properties[] = { -1 };
    int32_t writable_properties[] = {
        /* unordered list of writable properties */
        PROP_OBJECT_NAME, PROP_PRESENT_VALUE, PROP_PROPERTY_LIST, -1
    };

    /* encode  initial values */
    for (i = 0; i < ARRAY_SIZE(value); i++) {
        len = create_object_encode_initial_value(
            data.application_data, len, &value[i]);
        data.application_data_len += len;
    }
    /* test encoding and decoding of CreateObject service */
    apdu_len = create_object_writable_properties_encode(
        apdu, apdu_size, &data, required_properties, no_properties,
        no_properties, writable_properties, test_read_property_function);
    zassert_true(apdu_len > 0, NULL);
    /* validate the last read */
    i = ARRAY_SIZE(value) - 1;
    zassert_equal(
        Test_Read_Property_Data.object_instance, data.object_instance, NULL);
    zassert_equal(Test_Read_Property_Data.object_type, data.object_type, NULL);
    zassert_equal(
        Test_Read_Property_Data.array_index, value[i].propertyArrayIndex,
        "%s array_index=%u",
        bactext_property_name(Test_Read_Property_Data.object_property),
        Test_Read_Property_Data.array_index);
    zassert_equal(
        Test_Read_Property_Data.object_property, value[i].propertyIdentifier,
        NULL);
    /* test with some read-property length */
    Test_Read_Property_Return_Status = 5;
    apdu_len = create_object_writable_properties_encode(
        apdu, apdu_size, &data, required_properties, no_properties,
        no_properties, writable_properties, test_read_property_function);
    zassert_true(apdu_len > 0, NULL);
    /* with no writable properties */
    apdu_len = create_object_writable_properties_encode(
        apdu, apdu_size, &data, required_properties, no_properties,
        no_properties, no_properties, test_read_property_function);
    zassert_true(apdu_len > 0, NULL);
    /* test with NULL apdu */
    apdu_len = create_object_writable_properties_encode(
        NULL, apdu_size, &data, required_properties, no_properties,
        no_properties, no_properties, test_read_property_function);
    zassert_true(apdu_len > 0, NULL);
    /* negative tests */
    apdu_len = create_object_writable_properties_encode(
        apdu, apdu_size, NULL, required_properties, no_properties,
        no_properties, writable_properties, NULL);
    zassert_equal(apdu_len, 0, NULL);
}

/* the length of each property value that the read property mock returns */
static int Test_Read_Property_Length;

static int
test_read_property_length_function(BACNET_READ_PROPERTY_DATA *rp_data)
{
    if (rp_data->array_index == 0) {
        /* the size of an array: 2 elements */
        return encode_application_unsigned(rp_data->application_data, 2);
    }

    return Test_Read_Property_Length;
}

/**
 * @brief Encode the CreateObject request of an Analog Output with one
 *  writable property
 * @param property - the writable property
 * @param value_len - length of each property value that is read
 * @return number of bytes encoded, or zero if unable to encode
 */
static int test_create_object_writable_encode(int32_t property, int value_len)
{
    BACNET_CREATE_OBJECT_DATA data = {
        .object_instance = 1,
        .object_type = OBJECT_ANALOG_OUTPUT,
    };
    uint8_t apdu[MAX_APDU] = { 0 };
    const int32_t required_properties[] = { PROP_PRESENT_VALUE,
                                            PROP_PRIORITY_ARRAY, -1 };
    const int32_t no_properties[] = { -1 };
    int32_t writable_properties[] = { -1, -1 };

    writable_properties[0] = property;
    Test_Read_Property_Length = value_len;

    return create_object_writable_properties_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, writable_properties, test_read_property_length_function);
}

/**
 * @brief Test that a property value that does not fit in the List of
 *  Initial Values fails the encoding, and is not left out of the request
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_create_object_writable_overflow)
#else
static void test_create_object_writable_overflow(void)
#endif
{
    /* a non-array property, an array property of 2 elements,
       and a commandable property that reads the priority array */
    const int32_t properties[] = { PROP_OBJECT_NAME, PROP_PROPERTY_LIST,
                                   PROP_PRESENT_VALUE };
    size_t i;

    for (i = 0; i < ARRAY_SIZE(properties); i++) {
        /* small values fit */
        zassert_true(
            test_create_object_writable_encode(properties[i], 10) > 0, "%s",
            bactext_property_name(properties[i]));
        /* a value as large as the whole buffer does not fit */
        zassert_equal(
            test_create_object_writable_encode(properties[i], MAX_APDU), 0,
            "%s", bactext_property_name(properties[i]));
    }
    /* the first of 2 array elements fits, and the second does not:
       the request is not encoded with only the first element */
    zassert_equal(
        test_create_object_writable_encode(PROP_PROPERTY_LIST, MAX_APDU / 2), 0,
        NULL);
    zassert_equal(
        test_create_object_writable_encode(PROP_PRESENT_VALUE, MAX_APDU / 2), 0,
        NULL);
}

static int Test_Property_Read_Result;
static int32_t Test_Abort_Property;
static uint32_t Test_Abort_Index;
static bool Test_Abort_Match;

static int
test_read_property_result_function(BACNET_READ_PROPERTY_DATA *rp_data)
{
    if (Test_Abort_Match && (rp_data->object_property == Test_Abort_Property) &&
        (rp_data->array_index == Test_Abort_Index)) {
        return BACNET_STATUS_ABORT;
    }
    if ((rp_data->array_index == 0) && (Test_Property_Read_Result > 0)) {
        return encode_application_unsigned(rp_data->application_data, 1);
    }
    if (Test_Property_Read_Result <= 0) {
        return Test_Property_Read_Result;
    }

    return encode_application_unsigned(rp_data->application_data, 1);
}

/**
 * @brief Encode one writable property, and abort one ReadProperty call
 * @param property - the writable property
 * @param abort_read - true to abort one read of that property
 * @param abort_index - array index of the read that aborts
 * @param read_result - length or status when the read does not abort
 * @return number of bytes encoded, or zero if unable to encode
 */
static int test_backup_record_encode(
    int32_t property, bool abort_read, uint32_t abort_index, int read_result)
{
    BACNET_CREATE_OBJECT_DATA data = {
        .object_instance = 1,
        .object_type = OBJECT_ANALOG_OUTPUT,
    };
    uint8_t apdu[MAX_APDU] = { 0 };
    const int32_t required_properties[] = { PROP_PRESENT_VALUE,
                                            PROP_PRIORITY_ARRAY, -1 };
    const int32_t no_properties[] = { -1 };
    int32_t writable_properties[] = { -1, -1 };

    writable_properties[0] = property;
    Test_Abort_Match = abort_read;
    Test_Abort_Property = property;
    Test_Abort_Index = abort_index;
    Test_Property_Read_Result = read_result;
    /* a commandable property reads the priority array, not the present value */
    if (property == PROP_PRESENT_VALUE) {
        Test_Abort_Property = PROP_PRIORITY_ARRAY;
    }

    return create_object_writable_properties_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, writable_properties, test_read_property_result_function);
}

/**
 * @brief Test that a property read which aborts fails the backup record,
 *  and that a read which returns an error or zero does not
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_create_object_writable_read_abort)
#else
static void test_create_object_writable_read_abort(void)
#endif
{
    /* a value that fits */
    zassert_true(
        test_backup_record_encode(
            PROP_OBJECT_NAME, false, BACNET_ARRAY_ALL, 1) > 0,
        NULL);
    /* the value does not fit in the property buffer */
    zassert_equal(
        test_backup_record_encode(PROP_OBJECT_NAME, true, BACNET_ARRAY_ALL, 1),
        0, NULL);
    zassert_equal(
        test_backup_record_encode(PROP_PROPERTY_LIST, true, 0, 1), 0, NULL);
    zassert_equal(
        test_backup_record_encode(PROP_PROPERTY_LIST, true, 1, 1), 0, NULL);
    zassert_equal(
        test_backup_record_encode(PROP_PRESENT_VALUE, true, 1, 1), 0, NULL);
    /* an error or no value skips that property and still encodes the request */
    zassert_true(
        test_backup_record_encode(
            PROP_OBJECT_NAME, false, BACNET_ARRAY_ALL, BACNET_STATUS_ERROR) > 0,
        NULL);
    zassert_true(
        test_backup_record_encode(
            PROP_OBJECT_NAME, false, BACNET_ARRAY_ALL, 0) > 0,
        NULL);
    zassert_true(
        test_backup_record_encode(PROP_PROPERTY_LIST, false, 0, 0) > 0, NULL);
    zassert_true(
        test_backup_record_encode(
            PROP_PRESENT_VALUE, false, 1, BACNET_STATUS_ERROR) > 0,
        NULL);
}

/**
 * @brief Test that an initial value is bounded by the remaining buffer
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_create_object_initial_value_offset)
#else
static void test_create_object_initial_value_offset(void)
#endif
{
    uint8_t apdu[32] = { 0 };
    uint8_t data[16] = { 0 };
    BACNET_CREATE_OBJECT_PROPERTY_VALUE value = { 0 };
    size_t len;

    value.propertyIdentifier = PROP_OBJECT_NAME;
    value.propertyArrayIndex = BACNET_ARRAY_ALL;
    value.priority = BACNET_NO_PRIORITY;
    value.application_data = data;
    value.application_data_len = (int)sizeof(data);
    len =
        create_object_initial_value_data_encode(apdu, sizeof(apdu), 0, &value);
    zassert_true(len > 0 && len <= sizeof(apdu), NULL);
    /* fits on its own, but not at the offset */
    len = create_object_initial_value_data_encode(
        apdu, sizeof(apdu), (int)sizeof(apdu) - 4, &value);
    zassert_equal(len, 0, NULL);
    len = create_object_initial_value_data_encode(
        apdu, sizeof(apdu), (int)sizeof(apdu) + 1, &value);
    zassert_equal(len, 0, NULL);
    len =
        create_object_initial_value_data_encode(apdu, sizeof(apdu), -1, &value);
    zassert_equal(len, 0, NULL);
}

/**
 * @brief Test bounded CreateObject processing and approval callback
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_CreateObjectBounded)
#else
static void test_CreateObjectBounded(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA data = { 0 };
    bool status = false;

    data.object_type = OBJECT_ANALOG_VALUE;
    data.object_instance = 1;
    data.first_failed_element_number = 99;
    Test_Create_Object_Returned_Instance = 1;
    Test_Approve_Callback_Called = false;
    Test_Approve_Callback_Return = true;
    Test_Approve_Callback_Custom_Error = false;

    /* NULL data */
    status = create_object_bounded_process(
        NULL, true, false, false, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);

    /* unsupported type takes precedence over space_available == false */
    status = create_object_bounded_process(
        &data, false, false, false, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(data.error_code, ERROR_CODE_UNSUPPORTED_OBJECT_TYPE, NULL);
    zassert_equal(data.first_failed_element_number, 0, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);

    /* dynamic creation not supported takes precedence over space_available */
    status = create_object_bounded_process(
        &data, true, false, false, test_create_object_approve_function, NULL,
        test_delete_object_function, test_write_property_function);
    zassert_false(status, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        data.error_code, ERROR_CODE_DYNAMIC_CREATION_NOT_SUPPORTED, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);

    /* existing object takes precedence over space_available */
    status = create_object_bounded_process(
        &data, true, true, false, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        data.error_code, ERROR_CODE_OBJECT_IDENTIFIER_ALREADY_EXISTS, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);

    /* no space available returns NO_SPACE_FOR_OBJECT and skips callback */
    data.first_failed_element_number = 7;
    status = create_object_bounded_process(
        &data, true, false, false, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);
    zassert_equal(data.first_failed_element_number, 0, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);

    /* callback rejection uses default error when callback leaves it alone */
    Test_Approve_Callback_Return = false;
    Test_Approve_Callback_Custom_Error = false;
    status = create_object_bounded_process(
        &data, true, false, true, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_true(Test_Approve_Callback_Called, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(
        data.error_code, ERROR_CODE_DYNAMIC_CREATION_NOT_SUPPORTED, NULL);

    /* callback rejection can override error_class / error_code */
    Test_Approve_Callback_Called = false;
    Test_Approve_Callback_Custom_Error = true;
    status = create_object_bounded_process(
        &data, true, false, true, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_false(status, NULL);
    zassert_true(Test_Approve_Callback_Called, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);

    /* callback approval allows object creation */
    Test_Approve_Callback_Called = false;
    Test_Approve_Callback_Return = true;
    status = create_object_bounded_process(
        &data, true, false, true, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_true(status, NULL);
    zassert_true(Test_Approve_Callback_Called, NULL);
    zassert_equal(data.object_instance, 1, NULL);

    /* create_object returning BACNET_MAX_INSTANCE resets
     * first_failed_element_number to 0 */
    data.continue_on_error = false;
    data.first_failed_element_number = 5;
    Test_Create_Object_Returned_Instance = BACNET_MAX_INSTANCE;
    status = create_object_bounded_process(
        &data, true, false, true, NULL, test_create_object_function,
        test_delete_object_function, test_write_property_function);
    zassert_false(status, NULL);
    zassert_equal(data.error_class, ERROR_CLASS_RESOURCES, NULL);
    zassert_equal(data.error_code, ERROR_CODE_NO_SPACE_FOR_OBJECT, NULL);
    zassert_equal(data.first_failed_element_number, 0, NULL);

    /* restore of existing object succeeds even when space_available == false
     * and does not invoke create_object (even if it would return MAX) */
    data.continue_on_error = true;
    Test_Create_Object_Returned_Instance = BACNET_MAX_INSTANCE;
    Test_Approve_Callback_Called = false;
    Test_Approve_Callback_Return = false;
    status = create_object_bounded_process(
        &data, true, true, false, test_create_object_approve_function,
        test_create_object_function, test_delete_object_function,
        test_write_property_function);
    zassert_true(status, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);
    zassert_equal(data.object_instance, 1, NULL);

    /* restore of static object (create_object == NULL, object_exists == true)
     * succeeds even when space_available == false */
    Test_Approve_Callback_Called = false;
    status = create_object_bounded_process(
        &data, true, true, false, test_create_object_approve_function, NULL,
        NULL, test_write_property_function);
    zassert_true(status, NULL);
    zassert_false(Test_Approve_Callback_Called, NULL);
    zassert_equal(data.object_instance, 1, NULL);
}

struct test_split_record_sink {
    uint8_t buffer[MAX_APDU * 8];
    size_t offsets[16];
    size_t lengths[16];
    size_t count;
    size_t total_bytes;
    size_t fail_on_record;
};

static bool
test_split_record_write(const uint8_t *apdu, size_t apdu_len, void *context)
{
    struct test_split_record_sink *sink =
        (struct test_split_record_sink *)context;

    if (!sink || !apdu || (apdu_len == 0)) {
        return false;
    }
    if ((sink->fail_on_record > 0) &&
        ((sink->count + 1) == sink->fail_on_record)) {
        return false;
    }
    if ((sink->count >= ARRAY_SIZE(sink->offsets)) ||
        (sink->total_bytes + apdu_len > sizeof(sink->buffer))) {
        return false;
    }
    sink->offsets[sink->count] = sink->total_bytes;
    sink->lengths[sink->count] = apdu_len;
    memcpy(&sink->buffer[sink->total_bytes], apdu, apdu_len);
    sink->total_bytes += apdu_len;
    sink->count++;

    return true;
}

static size_t Test_Split_Description_Len;

static int test_split_read_property(BACNET_READ_PROPERTY_DATA *rp_data)
{
    BACNET_CHARACTER_STRING char_string = { 0 };
    BACNET_OCTET_STRING octet_string = { 0 };
    uint8_t octets[MAX_OCTET_STRING_BYTES] = { 0 };
    char text[MAX_CHARACTER_STRING_BYTES] = { 0 };
    size_t len = 0;

    if (!rp_data) {
        return BACNET_STATUS_ERROR;
    }
    if (rp_data->object_property == PROP_OBJECT_NAME) {
        characterstring_init_ansi(&char_string, "split-test-object");
        return encode_application_character_string(
            rp_data->application_data, &char_string);
    }
    if (rp_data->object_property == PROP_DESCRIPTION) {
        len = Test_Split_Description_Len;
        if (len >= sizeof(text)) {
            len = sizeof(text) - 1;
        }
        memset(text, 'X', len);
        text[len] = '\0';
        characterstring_init_ansi(&char_string, text);
        return encode_application_character_string(
            rp_data->application_data, &char_string);
    }
    if (rp_data->object_property == PROP_PROPERTY_LIST) {
        if (rp_data->array_index == 0) {
            return encode_application_unsigned(rp_data->application_data, 2);
        }
        if ((rp_data->array_index == 1) || (rp_data->array_index == 2)) {
            if (Test_Read_Property_Length >= MAX_APDU) {
                memset(
                    rp_data->application_data, (int)rp_data->array_index,
                    (size_t)Test_Read_Property_Length);
                return Test_Read_Property_Length;
            }
            len = (size_t)Test_Read_Property_Length;
            if (len > sizeof(octets)) {
                len = sizeof(octets);
            }
            memset(octets, (int)rp_data->array_index, len);
            octetstring_init(&octet_string, octets, len);
            return encode_application_octet_string(
                rp_data->application_data, &octet_string);
        }
    }
    if (rp_data->object_property == PROP_PRIORITY_ARRAY) {
        if ((rp_data->array_index == 1) || (rp_data->array_index == 2)) {
            len = (size_t)Test_Read_Property_Length;
            if (len > sizeof(octets)) {
                len = sizeof(octets);
            }
            memset(octets, (int)(rp_data->array_index + 10), len);
            octetstring_init(&octet_string, octets, len);
            return encode_application_octet_string(
                rp_data->application_data, &octet_string);
        }
    }
    if (rp_data->object_property == PROP_ARCHIVE) {
        return encode_application_boolean(rp_data->application_data, true);
    }

    return BACNET_STATUS_ERROR;
}

/**
 * @brief Test splitting an object's writable properties across multiple
 *  CreateObject records when they exceed one APDU.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(create_object_tests, test_create_object_writable_records_split)
#else
static void test_create_object_writable_records_split(void)
#endif
{
    BACNET_CREATE_OBJECT_DATA data = { 0 };
    BACNET_CREATE_OBJECT_DATA decoded = { 0 };
    BACNET_CREATE_OBJECT_PROPERTY_VALUE prop_val = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    uint8_t single_apdu[MAX_APDU] = { 0 };
    struct test_split_record_sink sink = { 0 };
    const int32_t required_properties[] = { PROP_PRESENT_VALUE,
                                            PROP_PRIORITY_ARRAY, -1 };
    const int32_t no_properties[] = { -1 };
    const int32_t scalar_writable[] = { PROP_OBJECT_NAME, PROP_DESCRIPTION,
                                        PROP_ARCHIVE, -1 };
    const int32_t array_writable[] = { PROP_PROPERTY_LIST, -1 };
    const int32_t priority_writable[] = { PROP_PRESENT_VALUE, -1 };
    int single_len = 0;
    int dec_len = 0;
    int pos = 0;
    size_t r = 0;
    size_t seen_name = 0;
    size_t seen_desc = 0;
    size_t seen_archive = 0;
    size_t seen_items = 0;
    size_t split_desc_len = 0;
    bool status = false;

    /* NULL checks */
    data.object_type = OBJECT_FILE;
    data.object_instance = 42;
    zassert_false(
        create_object_writable_properties_records_encode(
            apdu, sizeof(apdu), NULL, required_properties, no_properties,
            no_properties, scalar_writable, test_split_read_property,
            test_split_record_write, &sink),
        NULL);
    zassert_false(
        create_object_writable_properties_records_encode(
            apdu, sizeof(apdu), &data, required_properties, no_properties,
            no_properties, scalar_writable, test_split_read_property, NULL,
            &sink),
        NULL);

    /* Object with no writable properties emits one empty CreateObject record */
    memset(&sink, 0, sizeof(sink));
    status = create_object_writable_properties_records_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, no_properties, test_split_read_property,
        test_split_record_write, &sink);
    zassert_true(status, NULL);
    zassert_equal(sink.count, 1, NULL);
    dec_len = create_object_decode_service_request(
        &sink.buffer[sink.offsets[0]], (uint32_t)sink.lengths[0], &decoded);
    zassert_equal(dec_len, (int)sink.lengths[0], NULL);
    zassert_equal(decoded.object_type, OBJECT_FILE, NULL);
    zassert_equal(decoded.object_instance, 42, NULL);
    zassert_equal(decoded.application_data_len, 0, NULL);

    /* Small object matches single-record encode byte for byte */
    Test_Split_Description_Len = 16;
    single_len = create_object_writable_properties_encode(
        single_apdu, sizeof(single_apdu), &data, required_properties,
        no_properties, no_properties, scalar_writable,
        test_split_read_property);
    zassert_true(single_len > 0, NULL);
    memset(&sink, 0, sizeof(sink));
    status = create_object_writable_properties_records_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, scalar_writable, test_split_read_property,
        test_split_record_write, &sink);
    zassert_true(status, NULL);
    zassert_equal(sink.count, 1, NULL);
    zassert_equal(sink.lengths[0], (size_t)single_len, NULL);
    zassert_mem_equal(
        &sink.buffer[sink.offsets[0]], single_apdu, (size_t)single_len, NULL);

    /* Long Description that fits alone in one APDU but not with other
       properties splits into multiple records */
    if (MAX_APDU > 64) {
        split_desc_len = MAX_APDU - 32;
        Test_Split_Description_Len = split_desc_len;
        single_len = create_object_writable_properties_encode(
            single_apdu, sizeof(single_apdu), &data, required_properties,
            no_properties, no_properties, scalar_writable,
            test_split_read_property);
        zassert_equal(single_len, 0, NULL);

        memset(&sink, 0, sizeof(sink));
        status = create_object_writable_properties_records_encode(
            apdu, sizeof(apdu), &data, required_properties, no_properties,
            no_properties, scalar_writable, test_split_read_property,
            test_split_record_write, &sink);
        zassert_true(status, NULL);
        zassert_true(sink.count >= 2, NULL);

        for (r = 0; r < sink.count; r++) {
            memset(&decoded, 0, sizeof(decoded));
            dec_len = create_object_decode_service_request(
                &sink.buffer[sink.offsets[r]], (uint32_t)sink.lengths[r],
                &decoded);
            zassert_equal(dec_len, (int)sink.lengths[r], NULL);
            zassert_equal(decoded.object_type, OBJECT_FILE, NULL);
            zassert_equal(decoded.object_instance, 42, NULL);
            zassert_true(decoded.application_data_len > 0, NULL);
            pos = 0;
            while (pos < decoded.application_data_len) {
                int item_len = create_object_decode_initial_value(
                    &decoded.application_data[pos],
                    (uint32_t)(decoded.application_data_len - pos), &prop_val);
                zassert_true(item_len > 0, NULL);
                if (prop_val.propertyIdentifier == PROP_OBJECT_NAME) {
                    seen_name++;
                } else if (prop_val.propertyIdentifier == PROP_DESCRIPTION) {
                    seen_desc++;
                } else if (prop_val.propertyIdentifier == PROP_ARCHIVE) {
                    seen_archive++;
                }
                pos += item_len;
            }
        }
        zassert_equal(seen_name, 1, NULL);
        zassert_equal(seen_desc, 1, NULL);
        zassert_equal(seen_archive, 1, NULL);

        /* Write callback failure on second record aborts encoding */
        memset(&sink, 0, sizeof(sink));
        sink.fail_on_record = 2;
        status = create_object_writable_properties_records_encode(
            apdu, sizeof(apdu), &data, required_properties, no_properties,
            no_properties, scalar_writable, test_split_read_property,
            test_split_record_write, &sink);
        zassert_false(status, NULL);
        zassert_equal(sink.count, 1, NULL);
    }

    /* Array elements of MAX_APDU / 2 each split across 2 records */
    data.object_type = OBJECT_ANALOG_OUTPUT;
    data.object_instance = 7;
    Test_Read_Property_Length = MAX_APDU / 2;
    memset(&sink, 0, sizeof(sink));
    status = create_object_writable_properties_records_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, array_writable, test_split_read_property,
        test_split_record_write, &sink);
    zassert_true(status, NULL);
    zassert_equal(sink.count, 2, NULL);
    seen_items = 0;
    for (r = 0; r < sink.count; r++) {
        memset(&decoded, 0, sizeof(decoded));
        dec_len = create_object_decode_service_request(
            &sink.buffer[sink.offsets[r]], (uint32_t)sink.lengths[r], &decoded);
        zassert_equal(dec_len, (int)sink.lengths[r], NULL);
        pos = create_object_decode_initial_value(
            decoded.application_data, (uint32_t)decoded.application_data_len,
            &prop_val);
        zassert_equal(pos, decoded.application_data_len, NULL);
        zassert_equal(prop_val.propertyIdentifier, PROP_PROPERTY_LIST, NULL);
        zassert_equal(prop_val.propertyArrayIndex, r + 1, NULL);
        seen_items++;
    }
    zassert_equal(seen_items, 2, NULL);

    /* Priority array entries of MAX_APDU / 2 each split across 2 records */
    memset(&sink, 0, sizeof(sink));
    status = create_object_writable_properties_records_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, priority_writable, test_split_read_property,
        test_split_record_write, &sink);
    zassert_true(status, NULL);
    zassert_equal(sink.count, 2, NULL);
    for (r = 0; r < sink.count; r++) {
        memset(&decoded, 0, sizeof(decoded));
        dec_len = create_object_decode_service_request(
            &sink.buffer[sink.offsets[r]], (uint32_t)sink.lengths[r], &decoded);
        zassert_equal(dec_len, (int)sink.lengths[r], NULL);
        pos = create_object_decode_initial_value(
            decoded.application_data, (uint32_t)decoded.application_data_len,
            &prop_val);
        zassert_equal(pos, decoded.application_data_len, NULL);
        zassert_equal(prop_val.propertyIdentifier, PROP_PRESENT_VALUE, NULL);
        zassert_equal(prop_val.priority, r + 1, NULL);
    }

    /* Single property larger than one APDU still fails */
    Test_Read_Property_Length = MAX_APDU;
    memset(&sink, 0, sizeof(sink));
    status = create_object_writable_properties_records_encode(
        apdu, sizeof(apdu), &data, required_properties, no_properties,
        no_properties, array_writable, test_split_read_property,
        test_split_record_write, &sink);
    zassert_false(status, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(create_object_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        create_object_tests, ztest_unit_test(test_CreateObject),
        ztest_unit_test(test_CreateObjectACK),
        ztest_unit_test(test_CreateObjectError),
        ztest_unit_test(test_create_object_writable),
        ztest_unit_test(test_create_object_writable_overflow),
        ztest_unit_test(test_create_object_writable_read_abort),
        ztest_unit_test(test_create_object_initial_value_offset),
        ztest_unit_test(test_CreateObjectBounded),
        ztest_unit_test(test_create_object_writable_records_split));

    ztest_run_test_suite(create_object_tests);
}
#endif
