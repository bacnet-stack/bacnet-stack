/**
 * @file
 * @brief Unit test for Loop object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date October 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/basic/object/loop.h>
#include <bacnet/bactext.h>
#include <bacnet/list_element.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */
static BACNET_WRITE_PROPERTY_DATA Write_Property_Internal_Data;
static bool Write_Property_Internal(BACNET_WRITE_PROPERTY_DATA *data)
{
    memcpy(
        &Write_Property_Internal_Data, data,
        sizeof(BACNET_WRITE_PROPERTY_DATA));

    return true;
}

static BACNET_READ_PROPERTY_DATA Read_Property_Internal_Data;
static int Read_Property_Internal_Length;
static int Read_Property_Internal(BACNET_READ_PROPERTY_DATA *data)
{
    memcpy(
        &Read_Property_Internal_Data, data, sizeof(BACNET_READ_PROPERTY_DATA));

    return Read_Property_Internal_Length;
}

static struct loop_write_property_notification Write_Property_Notification;
static BACNET_WRITE_PROPERTY_DATA Write_Property_Notification_Data;
static uint32_t Write_Property_Notification_Instance;
static bool Write_Property_Notification_Status;
static void Loop_Write_Property_Notification_Callback(
    uint32_t instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Write_Property_Notification_Instance = instance;
    Write_Property_Notification_Status = status;
    memcpy(
        &Write_Property_Notification_Data, wp_data,
        sizeof(BACNET_WRITE_PROPERTY_DATA));
}

/**
 * @brief Test
 */
static void test_Loop_Read_Write(void)
{
    const uint32_t instance = 123;
    unsigned count = 0;
    unsigned index = 0;
    const char *sample_name = "Loop:0";
    char *sample_context = "context";
    const char *sample_description = "Loop Description";
    const char *test_name = NULL;
    uint32_t test_instance = 0;
    bool status = false;
    const int32_t skip_fail_property_list[] = { -1 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_CHARACTER_STRING cstring = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_OBJECT_PROPERTY_REFERENCE reference = { 0 };
    BACNET_OBJECT_PROPERTY_REFERENCE test_reference = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    int len = 0;
    int32_t i = 0,
            units_properties[] = { PROP_OUTPUT_UNITS,
                                   PROP_CONTROLLED_VARIABLE_UNITS,
                                   PROP_PROPORTIONAL_CONSTANT_UNITS,
                                   PROP_INTEGRAL_CONSTANT_UNITS,
                                   PROP_DERIVATIVE_CONSTANT_UNITS,
                                   -1 },
            real_properties[] = { PROP_PRESENT_VALUE,
                                  PROP_CONTROLLED_VARIABLE_VALUE,
                                  PROP_SETPOINT,
                                  PROP_PROPORTIONAL_CONSTANT,
                                  PROP_INTEGRAL_CONSTANT,
                                  PROP_DERIVATIVE_CONSTANT,
                                  PROP_BIAS,
                                  PROP_MAXIMUM_OUTPUT,
                                  PROP_MINIMUM_OUTPUT,
                                  PROP_COV_INCREMENT,
                                  -1 };

    Loop_Init();
    Loop_Create(instance);
    status = Loop_Valid_Instance(instance);
    zassert_true(status, NULL);
    status = Loop_Valid_Instance(instance - 1);
    zassert_false(status, NULL);
    index = Loop_Instance_To_Index(instance);
    zassert_equal(index, 0, NULL);
    test_instance = Loop_Index_To_Instance(index);
    zassert_equal(instance, test_instance, NULL);
    count = Loop_Count();
    zassert_true(count > 0, NULL);
    /* reliability and status flags */
    status = Loop_Reliability_Set(instance, RELIABILITY_PROCESS_ERROR);
    zassert_true(status, NULL);
    /* perform a general test for RP/WP */
    bacnet_object_properties_read_write_test(
        OBJECT_LOOP, instance, Loop_Property_Lists, Loop_Read_Property,
        Loop_Write_Property, skip_fail_property_list);
    /* test the ASCII name get/set */
    status = Loop_Name_Set(instance, sample_name);
    zassert_true(status, NULL);
    test_name = Loop_Name_ASCII(instance);
    zassert_equal(test_name, sample_name, NULL);
    status = Loop_Object_Name(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&cstring, sample_name);
    zassert_true(status, NULL);
    status = Loop_Name_Set(instance, NULL);
    zassert_true(status, NULL);
    test_name = Loop_Name_ASCII(instance);
    zassert_equal(test_name, NULL, NULL);
    /* test WriteProperty with object name and description */
    wp_data.object_type = OBJECT_LOOP;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    wp_data.object_property = PROP_OBJECT_NAME;
    status = characterstring_init_ansi(&cstring, "LOOP-WP");
    zassert_true(status, NULL);
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    status = Loop_Object_Name(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&cstring, "LOOP-WP");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    status = characterstring_init_ansi(
        &cstring, "Loop description written via WriteProperty");
    zassert_true(status, NULL);
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    status = Loop_Description(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(
        &cstring, "Loop description written via WriteProperty");
    zassert_true(status, NULL);
    /* test specific WriteProperty values - common configuration */
    /* out-of-service */
    wp_data.object_property = PROP_OUT_OF_SERVICE;
    value.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    value.type.Boolean = true;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Boolean = false;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 123;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* write present-value */
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Real = 1.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* write minimum-output and maximum-output */
    wp_data.object_property = PROP_MINIMUM_OUTPUT;
    value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Real = 1.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_MAXIMUM_OUTPUT;
    value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Real = 100.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* action - out of range error */
    wp_data.object_property = PROP_ACTION;
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = BACNET_ACTION_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* units - out of range error */
    i = 0;
    while (units_properties[i] != -1) {
        wp_data.object_property = units_properties[i];
        value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
        value.type.Enumerated = UINT16_MAX + 1UL;
        wp_data.application_data_len =
            bacapp_encode_application_data(wp_data.application_data, &value);
        status = Loop_Write_Property(&wp_data);
        zassert_false(status, NULL);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        i++;
    }
    /* REAL - out of range error */
    i = 0;
    while (real_properties[i] != -1) {
        wp_data.object_property = real_properties[i];
        value.tag = BACNET_APPLICATION_TAG_REAL;
        value.type.Real = NAN;
        wp_data.application_data_len =
            bacapp_encode_application_data(wp_data.application_data, &value);
        status = Loop_Write_Property(&wp_data);
        zassert_false(status, NULL);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        i++;
    }
    /* priority-for-writing - out of range error */
    wp_data.object_property = PROP_PRIORITY_FOR_WRITING;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = BACNET_MIN_PRIORITY;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = BACNET_MAX_PRIORITY + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    value.type.Unsigned_Int = UINT8_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* read-only property */
    wp_data.object_property = PROP_OBJECT_TYPE;
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = OBJECT_ANALOG_INPUT;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Loop_Write_Property(&wp_data);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_false(status, NULL);
    /* Setpoint_Reference is BACnetSetpointReference: [0] wrapped, optional */
    rp_data.object_type = OBJECT_LOOP;
    rp_data.object_instance = instance;
    rp_data.object_property = PROP_SETPOINT_REFERENCE;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    reference.object_identifier.type = OBJECT_ANALOG_VALUE;
    reference.object_identifier.instance = 5;
    reference.property_identifier = PROP_PRESENT_VALUE;
    reference.property_array_index = BACNET_ARRAY_ALL;
    len = bacapp_encode_context_obj_property_ref(
        wp_data.application_data, 0, &reference);
    zassert_true(len > 0, NULL);
    wp_data.object_property = PROP_SETPOINT_REFERENCE;
    wp_data.application_data_len = len;
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    len = Loop_Read_Property(&rp_data);
    zassert_equal(len, wp_data.application_data_len, NULL);
    zassert_equal(apdu[0], 0x0E, "opening tag 0");
    zassert_equal(apdu[len - 1], 0x0F, "closing tag 0");
    len = bacapp_decode_context_obj_property_ref(apdu, len, 0, &test_reference);
    zassert_equal(len, wp_data.application_data_len, NULL);
    zassert_true(
        bacnet_object_property_reference_same(&reference, &test_reference),
        NULL);
    /* known property tag decodes the wrapped form, and re-encodes as such */
    len = bacapp_decode_known_property(
        apdu, wp_data.application_data_len, &value, OBJECT_LOOP,
        PROP_SETPOINT_REFERENCE);
    zassert_equal(len, wp_data.application_data_len, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_SETPOINT_REFERENCE, NULL);
    wp_data.application_data_len =
        bacapp_encode_data(wp_data.application_data, &value);
    zassert_equal(wp_data.application_data_len, len, NULL);
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* empty value resets the context metadata and re-encodes as empty */
    value.context_specific = true;
    value.context_tag = 0;
    len = bacapp_decode_known_property(
        apdu, 0, &value, OBJECT_LOOP, PROP_SETPOINT_REFERENCE);
    zassert_equal(len, 0, NULL);
    zassert_false(value.context_specific, NULL);
    zassert_equal(
        bacapp_encode_data(wp_data.application_data, &value), 0, NULL);
    /* the unwrapped form is not valid */
    len = bacapp_encode_obj_property_ref(wp_data.application_data, &reference);
    wp_data.application_data_len = len;
    status = Loop_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    /* empty value clears the reference */
    wp_data.application_data_len = 0;
    status = Loop_Write_Property(&wp_data);
    zassert_true(status, NULL);
    rp_data.application_data_len = sizeof(apdu);
    len = Loop_Read_Property(&rp_data);
    zassert_equal(len, 0, NULL);
    /* == API testing where not already tested by read or write property == */
    /* reliability and status flags API */
    status = Loop_Reliability_Set(instance, RELIABILITY_PROCESS_ERROR);
    zassert_true(status, NULL);
    /* context API */
    Loop_Context_Set(instance, sample_context);
    zassert_true(sample_context == Loop_Context_Get(instance), NULL);
    zassert_true(NULL == Loop_Context_Get(instance + 1), NULL);
    /* description API */
    status = Loop_Description_Set(instance, sample_description);
    zassert_true(status, NULL);
    zassert_equal(sample_description, Loop_Description_ANSI(instance), NULL);
    status = Loop_Description(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&cstring, sample_description);
    zassert_true(status, NULL);
    status = Loop_Description_Set(instance, NULL);
    zassert_true(status, NULL);
    status = characterstring_init_ansi(&cstring, "");
    zassert_true(status, NULL);
    status =
        characterstring_ansi_same(&cstring, Loop_Description_ANSI(instance));
    zassert_true(status, NULL);
    bacnet_object_name_ascii_duplicate_test(
        instance, Loop_Name_Duplicate, Loop_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        instance, Loop_Description_Duplicate, Loop_Description_ANSI);
    /* cleanup */
    status = Loop_Delete(instance);
    zassert_true(status, NULL);
    Loop_Cleanup();
}

/**
 * @brief Test
 */
static void test_Loop_Operation(void)
{
    const uint32_t instance = 123;
    uint32_t test_instance = 0;
    bool status = false;
    uint32_t elapsed_time = 0;
    BACNET_OBJECT_PROPERTY_REFERENCE reference = { 0 };
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };
    int len = 0;

    /* init */
    Loop_Init();
    Loop_Create(instance);
    status = Loop_Valid_Instance(instance);
    zassert_true(status, NULL);
    /* set Kp, Ki, Kd, setpoint, etc */
    /* connect the read and write property callbacks */
    Loop_Write_Property_Internal_Callback_Set(Write_Property_Internal);
    Loop_Read_Property_Internal_Callback_Set(Read_Property_Internal);
    Write_Property_Notification.callback =
        Loop_Write_Property_Notification_Callback;
    Write_Property_Notification.next = NULL;
    Loop_Write_Property_Notification_Add(&Write_Property_Notification);
    /* run the PID loop */
    Loop_Timer(instance, elapsed_time);
    elapsed_time += 1000;
    Loop_Timer(instance, elapsed_time);
    Loop_Update_Interval_Set(instance, 100);
    elapsed_time += 100;
    Loop_Timer(instance, elapsed_time);
    elapsed_time += 100;
    Loop_Timer(instance, elapsed_time);
    elapsed_time += 100;
    Loop_Timer(instance, elapsed_time);
    /* references - test by referencing self */
    reference.object_identifier.instance = instance;
    reference.object_identifier.type = OBJECT_LOOP;
    reference.property_array_index = BACNET_ARRAY_ALL;
    reference.property_identifier = PROP_CONTROLLED_VARIABLE_VALUE;
    Loop_Controlled_Variable_Reference_Set(instance, &reference);
    reference.property_identifier = PROP_SETPOINT;
    Loop_Setpoint_Reference_Set(instance, &reference);
    reference.property_identifier = PROP_PRESENT_VALUE;
    Loop_Manipulated_Variable_Reference_Set(instance, &reference);
    elapsed_time += 100;
    Loop_Timer(instance, elapsed_time);
    /* references - test by referencing another internal object */
    reference.object_identifier.type = OBJECT_ANALOG_OUTPUT;
    reference.property_identifier = PROP_PRESENT_VALUE;
    Loop_Manipulated_Variable_Reference_Set(instance, &reference);
    elapsed_time += 100;
    Loop_Timer(instance, elapsed_time);
    /* verify that the internal read/write property callbacks were used */
    zassert_equal(
        Write_Property_Internal_Data.object_type, OBJECT_ANALOG_OUTPUT,
        "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance);
    zassert_equal(
        Write_Property_Internal_Data.object_instance, instance,
        "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance);
    zassert_equal(
        Write_Property_Internal_Data.object_property, PROP_PRESENT_VALUE,
        "WriteProperty=%s:%d %s",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance,
        bactext_property_name(Write_Property_Internal_Data.object_property));
    len = bacapp_decode_application_data(
        Write_Property_Internal_Data.application_data,
        Write_Property_Internal_Data.application_data_len, &test_value);
    zassert_true(len > 0, "len=%d", len);
    zassert_equal(Write_Property_Notification_Instance, instance, NULL);
    zassert_equal(Write_Property_Notification_Status, true, NULL);
    zassert_equal(
        Write_Property_Notification_Data.object_property, PROP_PRESENT_VALUE,
        NULL);
    len = bacapp_decode_application_data(
        Write_Property_Notification_Data.application_data,
        Write_Property_Notification_Data.application_data_len, &test_value);
    zassert_true(len > 0, "len=%d", len);
    /* cleanup instance */
    status = Loop_Delete(instance);
    zassert_true(status, NULL);
    /* test create of next instance */
    test_instance = Loop_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    test_instance = Loop_Create(test_instance);
    zassert_not_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    test_instance = Loop_Create(BACNET_MAX_INSTANCE + 1);
    zassert_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    /* cleanup all */
    Loop_Cleanup();
}

static bool Loop_Queue_Write_Fail(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    const uint8_t *application_data,
    uint16_t application_data_len,
    uint8_t priority,
    uint32_t array_index,
    bool *executed,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)application_data;
    (void)application_data_len;
    (void)priority;
    (void)array_index;
    if (executed) {
        *executed = true;
    }
    if (error_class) {
        *error_class = ERROR_CLASS_PROPERTY;
    }
    if (error_code) {
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    }

    return false;
}

/**
 * @brief Test queued Loop writes notify observers with the callback error
 */
static void test_Loop_Queue_Callback_Error(void)
{
    const uint32_t instance = 124;
    BACNET_OBJECT_PROPERTY_REFERENCE reference = { 0 };
    uint32_t elapsed_time = 0;

    Loop_Init();
    Loop_Create(instance);
    zassert_true(Loop_Valid_Instance(instance), NULL);
    Loop_Read_Property_Internal_Callback_Set(Read_Property_Internal);
    Loop_Write_Property_Queue_Callback_Set(Loop_Queue_Write_Fail);
    Write_Property_Notification.callback =
        Loop_Write_Property_Notification_Callback;
    Write_Property_Notification.next = NULL;
    Loop_Write_Property_Notification_Add(&Write_Property_Notification);
    Loop_Update_Interval_Set(instance, 100);
    reference.object_identifier.type = OBJECT_ANALOG_OUTPUT;
    reference.object_identifier.instance = 1;
    reference.property_identifier = PROP_PRESENT_VALUE;
    reference.property_array_index = BACNET_ARRAY_ALL;
    Loop_Manipulated_Variable_Reference_Set(instance, &reference);
    Write_Property_Notification_Status = true;
    Write_Property_Notification_Data.error_code = ERROR_CODE_SUCCESS;
    elapsed_time = 100;
    Loop_Timer(instance, elapsed_time);
    zassert_false(Write_Property_Notification_Status, NULL);
    zassert_equal(
        Write_Property_Notification_Data.error_class, ERROR_CLASS_PROPERTY,
        NULL);
    zassert_equal(
        Write_Property_Notification_Data.error_code,
        ERROR_CODE_WRITE_ACCESS_DENIED, NULL);

    Loop_Write_Property_Queue_Callback_Set(NULL);
    zassert_true(Loop_Delete(instance), NULL);
    Loop_Cleanup();
}

static unsigned Chain_Queue_Write_Count;
static unsigned Chain_Internal_Write_Count;
static uint32_t Chain_Last_Instance;
static unsigned Chain_Last_Notify_Count;
static bool Chain_Last_Notify_Status;
static struct loop_write_property_notification Chain_Notification;

static bool Chain_Write_Property_Internal(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Chain_Internal_Write_Count++;

    return Write_Property_Internal(wp_data);
}

/* each queued member write runs the next Loop in the chain */
static bool Chain_Queue_Write(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    const uint8_t *application_data,
    uint16_t application_data_len,
    uint8_t priority,
    uint32_t array_index,
    bool *executed,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    (void)device_id;
    (void)object_type;
    (void)object_property;
    (void)application_data;
    (void)application_data_len;
    (void)priority;
    (void)array_index;
    (void)error_class;
    (void)error_code;
    Chain_Queue_Write_Count++;
    Loop_Timer(object_instance, 100);
    if (executed) {
        *executed = true;
    }

    return true;
}

static void Chain_Notification_Callback(
    uint32_t instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)wp_data;
    if (instance == Chain_Last_Instance) {
        Chain_Last_Notify_Count++;
        Chain_Last_Notify_Status = status;
    }
}

/**
 * @brief Test the Loop past the nesting limit still writes its member and
 *  notifies its observers
 */
static void test_Loop_Queue_Nesting_Limit(void)
{
    const uint32_t first = 200;
    const uint32_t last = first + BACNET_WRITE_PROPERTY_NESTING_MAX;
    const float output = 5.0f;
    uint32_t instance;
    unsigned pass;
    float value = 0.0f;
    BACNET_OBJECT_PROPERTY_REFERENCE reference = { 0 };

    Loop_Init();
    Loop_Read_Property_Internal_Callback_Set(Read_Property_Internal);
    Loop_Write_Property_Internal_Callback_Set(Chain_Write_Property_Internal);
    Loop_Write_Property_Queue_Callback_Set(Chain_Queue_Write);
    Chain_Notification.callback = Chain_Notification_Callback;
    Loop_Write_Property_Notification_Add(&Chain_Notification);
    reference.property_identifier = PROP_PRESENT_VALUE;
    reference.property_array_index = BACNET_ARRAY_ALL;
    for (instance = first; instance <= last; instance++) {
        zassert_equal(Loop_Create(instance), instance, NULL);
        zassert_true(Loop_Update_Interval_Set(instance, 100), NULL);
        if (instance < last) {
            reference.object_identifier.type = OBJECT_LOOP;
            reference.object_identifier.instance = instance + 1;
        } else {
            reference.object_identifier.type = OBJECT_ANALOG_OUTPUT;
            reference.object_identifier.instance = 7;
        }
        zassert_true(
            Loop_Manipulated_Variable_Reference_Set(instance, &reference),
            NULL);
    }
    /* a fixed output identifies the value from the last Loop */
    Loop_Out_Of_Service_Set(last, true);
    zassert_true(Loop_Present_Value_Set(last, output), NULL);
    Chain_Last_Instance = last;
    Chain_Queue_Write_Count = 0;
    Chain_Internal_Write_Count = 0;
    Chain_Last_Notify_Count = 0;
    /* the second pass checks that the first pass released its records */
    for (pass = 1; pass <= 2; pass++) {
        memset(
            &Write_Property_Internal_Data, 0,
            sizeof(Write_Property_Internal_Data));
        Chain_Last_Notify_Status = false;
        Loop_Timer(first, 100);
        zassert_equal(
            Chain_Queue_Write_Count, pass * BACNET_WRITE_PROPERTY_NESTING_MAX,
            NULL);
        /* the last Loop has no free request record: use the direct callback */
        zassert_equal(Chain_Internal_Write_Count, pass, NULL);
        zassert_equal(
            Write_Property_Internal_Data.object_type, OBJECT_ANALOG_OUTPUT,
            NULL);
        zassert_equal(Write_Property_Internal_Data.object_instance, 7, NULL);
        zassert_true(
            bacnet_real_application_decode(
                Write_Property_Internal_Data.application_data,
                Write_Property_Internal_Data.application_data_len, &value) > 0,
            NULL);
        zassert_within(value, output, 0.001f, NULL);
        zassert_equal(Chain_Last_Notify_Count, pass, NULL);
        zassert_true(Chain_Last_Notify_Status, NULL);
    }

    Loop_Write_Property_Queue_Callback_Set(NULL);
    Loop_Write_Property_Internal_Callback_Set(NULL);
    Loop_Cleanup();
}
/**
 * @}
 */

void test_main(void)
{
    ztest_test_suite(
        loop_tests, ztest_unit_test(test_Loop_Read_Write),
        ztest_unit_test(test_Loop_Operation),
        ztest_unit_test(test_Loop_Queue_Callback_Error),
        ztest_unit_test(test_Loop_Queue_Nesting_Limit));

    ztest_run_test_suite(loop_tests);
}
