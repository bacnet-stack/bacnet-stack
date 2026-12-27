/**
 * @file
 * @brief Unit test for Timer object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date October 2025
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/basic/object/timer.h>
#include <bacnet/timer_value.h>
#include <bacnet/bactext.h>
#include <bacnet/list_element.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */
static BACNET_WRITE_PROPERTY_DATA Write_Property_Internal_Data;
static bool Write_Property_Internal(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    memcpy(
        &Write_Property_Internal_Data, wp_data,
        sizeof(BACNET_WRITE_PROPERTY_DATA));

    return true;
}

static unsigned Reentrant_Write_Count;
static bool
Reentrant_Write_Property_Internal(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Reentrant_Write_Count++;

    /* Exercise re-entrant self-write path through Timer_Write_Property(). */
    (void)Timer_Write_Property(wp_data);

    return true;
}

static struct timer_write_property_notification Write_Property_Notification;
static BACNET_WRITE_PROPERTY_DATA Write_Property_Notification_Data;
static uint32_t Write_Property_Notification_Instance;
static bool Write_Property_Notification_Status;
static void Timer_Write_Property_Notification_Callback(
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
static void test_Timer_Read_Write(void)
{
    const uint32_t instance = 123;
    unsigned count = 0, test_count = 0;
    unsigned index = 0;
    const char *sample_name = "Timer:0";
    char *sample_context = "context";
    const char *sample_description = "Timer Description";
    const char *test_name = NULL;
    uint32_t test_instance = 0;
    bool status = false;
    const int32_t skip_fail_property_list[] = { -1 };
    const int32_t *writable_properties = NULL;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 }, *test_member = NULL;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_CHARACTER_STRING cstring = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    BACNET_LIST_ELEMENT_DATA list_element = {
        .application_data = apdu,
        .application_data_len = sizeof(apdu),
        .array_index = BACNET_ARRAY_ALL,
        .error_class = ERROR_CLASS_PROPERTY,
        .error_code = ERROR_CODE_SUCCESS,
        .first_failed_element_number = 0,
        .object_instance = instance,
        .object_type = OBJECT_TIMER,
        .object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES
    };
    int err = 0;

    Timer_Init();
    Timer_Create(instance);
    status = Timer_Valid_Instance(instance);
    zassert_true(status, NULL);
    status = Timer_Valid_Instance(instance - 1);
    zassert_false(status, NULL);
    index = Timer_Instance_To_Index(instance);
    zassert_equal(index, 0, NULL);
    test_instance = Timer_Index_To_Instance(index);
    zassert_equal(instance, test_instance, NULL);
    count = Timer_Count();
    zassert_true(count > 0, NULL);
    /* configure the instance property values and test API for lists */
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Set(instance, index, &member);
    zassert_true(status, NULL);
    count = Timer_Reference_List_Member_Element_Count(instance);
    zassert_equal(count, 1, NULL);
    /* add the same element - should be success without actually adding */
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    count = Timer_Reference_List_Member_Element_Count(instance);
    zassert_equal(count, 1, NULL);
    /* next */
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_BINARY_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_MULTI_STATE_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_LIGHTING_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_COLOR;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_COLOR_TEMPERATURE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Add(instance, &member);
    zassert_true(status, NULL);
    count = Timer_Reference_List_Member_Element_Count(instance);
    status = Timer_Reference_List_Member_Element_Remove(instance, &member);
    test_count = Timer_Reference_List_Member_Element_Count(instance);
    zassert_true(
        count > test_count, "count=%u test_count=%u", count, test_count);
    /* reliability and status flags */
    status = Timer_Reliability_Set(instance, RELIABILITY_PROCESS_ERROR);
    zassert_true(status, NULL);
    /* perform a general test for RP/WP */
    bacnet_object_properties_read_write_test(
        OBJECT_TIMER, instance, Timer_Property_Lists, Timer_Read_Property,
        Timer_Write_Property, skip_fail_property_list);
    /* test the ASCII name get/set */
    status = Timer_Name_Set(instance, sample_name);
    zassert_true(status, NULL);
    test_name = Timer_Name_ASCII(instance);
    zassert_equal(test_name, sample_name, NULL);
    status = Timer_Object_Name(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&cstring, sample_name);
    zassert_true(status, NULL);
    status = Timer_Name_Set(instance, NULL);
    zassert_true(status, NULL);
    test_name = Timer_Name_ASCII(instance);
    zassert_equal(test_name, NULL, NULL);
    bacnet_object_name_ascii_duplicate_test(
        instance, Timer_Name_Duplicate, Timer_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        instance, Timer_Description_Duplicate, Timer_Description_ANSI);

    wp_data.object_type = OBJECT_TIMER;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    zassert_true(status, NULL);
    /* out-of-service */
    wp_data.object_property = PROP_OUT_OF_SERVICE;
    value.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    value.type.Boolean = true;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Boolean = false;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 123;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* write present-value */
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 0;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* configure min-pres-value and max-pres-value to max limits */
    wp_data.object_property = PROP_MIN_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_MAX_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = UINT32_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = UINT32_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* configure min-pres-value and max-pres-value to elicit out-of-range */
    wp_data.object_property = PROP_MIN_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 100;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_MAX_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = UINT32_MAX - 100;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = UINT32_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* list-of-object-property-references - single element list */
    wp_data.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    value.tag = BACNET_APPLICATION_TAG_DEVICE_OBJECT_PROPERTY_REFERENCE;
    value.type.Device_Object_Property_Reference.arrayIndex = BACNET_ARRAY_ALL;
    value.type.Device_Object_Property_Reference.deviceIdentifier.type =
        OBJECT_DEVICE;
    value.type.Device_Object_Property_Reference.deviceIdentifier.instance =
        12345;
    value.type.Device_Object_Property_Reference.objectIdentifier.type =
        OBJECT_ANALOG_OUTPUT;
    value.type.Device_Object_Property_Reference.objectIdentifier.instance = 1;
    value.type.Device_Object_Property_Reference.propertyIdentifier =
        PROP_PRESENT_VALUE;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, "%s", bactext_error_code_name(wp_data.error_code));
    /* add list element */
    value.tag = BACNET_APPLICATION_TAG_DEVICE_OBJECT_PROPERTY_REFERENCE;
    value.type.Device_Object_Property_Reference.arrayIndex = BACNET_ARRAY_ALL;
    value.type.Device_Object_Property_Reference.deviceIdentifier.type =
        OBJECT_DEVICE;
    value.type.Device_Object_Property_Reference.deviceIdentifier.instance =
        12345;
    value.type.Device_Object_Property_Reference.objectIdentifier.type =
        OBJECT_ANALOG_OUTPUT;
    value.type.Device_Object_Property_Reference.objectIdentifier.instance = 1;
    value.type.Device_Object_Property_Reference.propertyIdentifier =
        PROP_PRESENT_VALUE;
    list_element.application_data_len =
        bacapp_encode_application_data(apdu, &value);
    list_element.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    list_element.array_index = BACNET_ARRAY_ALL;
    list_element.error_class = ERROR_CLASS_PROPERTY;
    list_element.error_code = ERROR_CODE_SUCCESS;
    err = Timer_Add_List_Element(&list_element);
    zassert_equal(err, BACNET_STATUS_OK, "err=%d", err);
    zassert_equal(
        list_element.error_code, ERROR_CODE_SUCCESS, "%s",
        bactext_error_code_name(list_element.error_code));
    err = Timer_Remove_List_Element(&list_element);
    zassert_equal(err, BACNET_STATUS_OK, "err=%d", err);
    zassert_equal(
        list_element.error_code, ERROR_CODE_SUCCESS, "%s",
        bactext_error_code_name(list_element.error_code));
    /* Add/RemoveListElement negative tests */
    list_element.object_property = PROP_ALL;
    err = Timer_Add_List_Element(&list_element);
    zassert_equal(err, BACNET_STATUS_ERROR, "err=%d", err);
    zassert_equal(
        list_element.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, "%s",
        bactext_error_code_name(list_element.error_code));
    err = Timer_Remove_List_Element(&list_element);
    zassert_equal(err, BACNET_STATUS_ERROR, "err=%d", err);
    zassert_equal(
        list_element.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, "%s",
        bactext_error_code_name(list_element.error_code));
    err = Timer_Add_List_Element(NULL);
    zassert_equal(err, BACNET_STATUS_ABORT, "err=%d", err);
    err = Timer_Remove_List_Element(NULL);
    zassert_equal(err, BACNET_STATUS_ABORT, "err=%d", err);
    /* default-timeout - out of range error */
    wp_data.object_property = PROP_DEFAULT_TIMEOUT;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1000;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = UINT32_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* min-pres-value - out of range error */
    wp_data.object_property = PROP_MIN_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = UINT32_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* max-pres-value - out of range error */
    wp_data.object_property = PROP_MAX_PRES_VALUE;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = UINT32_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = UINT32_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* resolution - out of range error */
    wp_data.object_property = PROP_RESOLUTION;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = UINT32_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* priority-for-writing - out of range error */
    wp_data.object_property = PROP_PRIORITY_FOR_WRITING;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = BACNET_MIN_PRIORITY;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = BACNET_MAX_PRIORITY + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    value.type.Unsigned_Int = UINT8_MAX + 1ULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    /* state-change-values */
    wp_data.object_property = PROP_STATE_CHANGE_VALUES;
    wp_data.array_index = 1;
    value.tag = BACNET_APPLICATION_TAG_TIMER_VALUE;
    value.type.Timer_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Timer_Value.type.Real = 1.0f;
    value.type.Timer_Value.next = NULL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.array_index = BACNET_ARRAY_ALL - 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_ARRAY_INDEX, NULL);
    /* write to all elements of a fixed size array, but only include
       one element */
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_INVALID_ARRAY_SIZE, "%s",
        bactext_error_code_name(wp_data.error_code));
    /* state-change-values - wrong datatype */
    wp_data.array_index = 1;
    wp_data.application_data_len =
        encode_context_real(wp_data.application_data, 42, 1.0f);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, "%s",
        bactext_error_code_name(wp_data.error_code));
    /* write to the size, but the size is read-only */
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 42;
    wp_data.array_index = 0;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    /* read-only property */
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    wp_data.object_property = PROP_OBJECT_TYPE;
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = OBJECT_ANALOG_INPUT;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Timer_Write_Property(&wp_data);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_false(status, NULL);
    /* present-value API */
    status = Timer_Present_Value_Set(instance, 0);
    zassert_true(status, NULL);
    status = Timer_Min_Pres_Value_Set(instance, 100);
    zassert_true(status, NULL);
    status = Timer_Present_Value_Set(instance, 1);
    zassert_false(status, NULL);
    status = Timer_Max_Pres_Value_Set(instance, 9999);
    zassert_true(status, NULL);
    status = Timer_Present_Value_Set(instance, 10000);
    zassert_false(status, NULL);
    status = Timer_Present_Value_Set(instance, Timer_Min_Pres_Value(instance));
    zassert_true(status, NULL);
    status = Timer_Present_Value_Set(instance, Timer_Max_Pres_Value(instance));
    zassert_true(status, NULL);
    /* negative testing of API */
    test_member = Timer_Reference_List_Member_Element(instance + 1, 0);
    zassert_true(test_member == NULL, NULL);
    /* reliability and status flags */
    status = Timer_Reliability_Set(instance, RELIABILITY_PROCESS_ERROR);
    zassert_true(status, NULL);
    /* context API */
    Timer_Context_Set(instance, sample_context);
    zassert_true(sample_context == Timer_Context_Get(instance), NULL);
    zassert_true(NULL == Timer_Context_Get(instance + 1), NULL);
    /* description API */
    status = Timer_Description_Set(instance, sample_description);
    zassert_true(status, NULL);
    zassert_equal(sample_description, Timer_Description_ANSI(instance), NULL);
    status = Timer_Description(instance, &cstring);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&cstring, sample_description);
    zassert_true(status, NULL);
    status = Timer_Description_Set(instance, NULL);
    zassert_true(status, NULL);
    Timer_Writable_Property_List(instance, &writable_properties);
    zassert_not_null(writable_properties, NULL);
    status = characterstring_init_ansi(&cstring, "");
    zassert_true(status, NULL);
    status =
        characterstring_ansi_same(&cstring, Timer_Description_ANSI(instance));
    zassert_true(status, NULL);
    /* cleanup */
    status = Timer_Delete(instance);
    zassert_true(status, NULL);
    Timer_Cleanup();
}

/**
 * @brief Test writable PROP_OBJECT_NAME and PROP_DESCRIPTION.
 */
static void test_Timer_Name_Description_Write(void)
{
    uint32_t object_instance = BACNET_MAX_INSTANCE;
    bool status = false;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_CHARACTER_STRING cstring = { 0 };
    BACNET_CHARACTER_STRING object_name = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    const char *test_name = "TIMER-NAME-WP";
    const char *test_description = "Timer description written via WP";

    Timer_Cleanup();
    object_instance = Timer_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);

    wp_data.object_type = OBJECT_TIMER;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    status = characterstring_init_ansi(&cstring, test_name);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_OBJECT_NAME;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);

    status = Timer_Object_Name(object_instance, &object_name);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&object_name, test_name);
    zassert_true(status, NULL);

    rp_data.object_type = OBJECT_TIMER;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_OBJECT_NAME;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    zassert_true(Timer_Read_Property(&rp_data) > 0, NULL);
    zassert_true(
        bacapp_decode_application_data(
            apdu, rp_data.application_data_len, &value) > 0,
        NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status = characterstring_ansi_same(&value.type.Character_String, test_name);
    zassert_true(status, NULL);

    status = characterstring_init_ansi(&cstring, test_description);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Timer_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_not_null(Timer_Description_ANSI(object_instance), NULL);
    zassert_equal(
        strcmp(Timer_Description_ANSI(object_instance), test_description), 0,
        NULL);

    rp_data.object_property = PROP_DESCRIPTION;
    zassert_true(Timer_Read_Property(&rp_data) > 0, NULL);
    zassert_true(
        bacapp_decode_application_data(
            apdu, rp_data.application_data_len, &value) > 0,
        NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status = characterstring_ansi_same(
        &value.type.Character_String, test_description);
    zassert_true(status, NULL);

    status = Timer_Delete(object_instance);
    zassert_true(status, NULL);
    Timer_Cleanup();
}

static void test_Timer_Operation_Transition_Default(
    const uint32_t instance,
    BACNET_TIMER_STATE test_state,
    BACNET_TIMER_TRANSITION test_transition)
{
    bool status = false;
    BACNET_TIMER_STATE_CHANGE_VALUE *value = NULL;
    BACNET_TIMER_STATE state = TIMER_STATE_IDLE;
    BACNET_TIMER_TRANSITION transition = TIMER_TRANSITION_NONE;
    uint32_t timeout = 0, test_timeout = 0;
    BACNET_DATE_TIME bdatetime = { 0 }, test_bdatetime = { 0 };
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };
    int diff = 0, len = 0;

    state = Timer_State(instance);
    zassert_equal(state, test_state, NULL);
    transition = Timer_Last_State_Change(instance);
    zassert_equal(transition, test_transition, NULL);
    if (Timer_Running(instance)) {
        timeout = Timer_Default_Timeout(instance);
        test_timeout = Timer_Initial_Timeout(instance);
        zassert_equal(timeout, test_timeout, NULL);
        status = Timer_Initial_Timeout_Set(instance, timeout);
        zassert_true(status, NULL);
        test_timeout = Timer_Initial_Timeout(instance);
        zassert_equal(timeout, test_timeout, NULL);
        test_timeout = Timer_Present_Value(instance);
        zassert_equal(timeout, test_timeout, NULL);
    }
    datetime_local(&bdatetime.date, &bdatetime.time, NULL, NULL);
    status = Timer_Update_Time(instance, &test_bdatetime);
    zassert_true(status, NULL);
    diff = datetime_compare(&bdatetime, &test_bdatetime);
    zassert_equal(diff, 0, "diff=%d", diff);
    status = Timer_Update_Time_Set(instance, &bdatetime);
    zassert_true(status, NULL);
    status = Timer_Update_Time(instance, &test_bdatetime);
    zassert_true(status, NULL);
    diff = datetime_compare(&bdatetime, &test_bdatetime);
    zassert_equal(diff, 0, "diff=%d", diff);
    status = Timer_Expiration_Time(instance, &test_bdatetime);
    zassert_true(status, NULL);
    diff = datetime_compare(&bdatetime, &test_bdatetime);
    zassert_true(diff < 0, "diff=%d", diff);
    zassert_equal(
        Write_Property_Internal_Data.object_property, PROP_PRESENT_VALUE, NULL);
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
    value = Timer_State_Change_Value(instance, test_transition);
    zassert_equal(test_value.tag, value->tag, NULL);
    zassert_equal(test_value.type.Enumerated, value->type.Enumerated, NULL);
}

/**
 * @brief Test
 */
static void test_Timer_Operation(void)
{
    const uint32_t instance = 123;
    uint32_t test_instance = 0;
    bool status = false;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE *value = NULL;
    BACNET_TIMER_STATE_CHANGE_VALUE state_change_value = { 0 };
    BACNET_TIMER_STATE test_state = TIMER_STATE_IDLE;
    BACNET_TIMER_TRANSITION transition;
    BACNET_DATE_TIME bdatetime = { 0 };
    uint32_t elapsed_time = 0;
    unsigned members = 0, i = 0;

    /* init */
    Timer_Init();
    Timer_Create(instance);
    status = Timer_Valid_Instance(instance);
    zassert_true(status, NULL);
    /* set the local time */
    datetime_set_values(&bdatetime, 2025, 10, 24, 10, 50, 42, 42);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    /* configure the reference members and the write property values */
    Timer_Write_Property_Internal_Callback_Set(Write_Property_Internal);
    Write_Property_Notification.callback =
        Timer_Write_Property_Notification_Callback;
    Write_Property_Notification.next = NULL;
    Timer_Write_Property_Notification_Add(&Write_Property_Notification);
    members = Timer_Reference_List_Member_Capacity(instance);
    for (i = 0; i < members; i++) {
        member.deviceIdentifier.type = OBJECT_DEVICE;
        member.deviceIdentifier.instance = 0;
        member.objectIdentifier.type = OBJECT_BINARY_VALUE;
        member.objectIdentifier.instance = 1 + i;
        member.propertyIdentifier = PROP_PRESENT_VALUE;
        member.arrayIndex = BACNET_ARRAY_ALL;
        status = Timer_Reference_List_Member_Element_Set(instance, i, &member);
    }
    /* check the transitions boundaries */
    value = Timer_State_Change_Value(instance, TIMER_TRANSITION_NONE);
    zassert_true(value == NULL, NULL);
    value = Timer_State_Change_Value(instance, TIMER_TRANSITION_MAX);
    zassert_true(value == NULL, NULL);
    /* configure the transitions */
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_IDLE_TO_RUNNING);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_ACTIVE;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_RUNNING_TO_IDLE);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_INACTIVE;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_EXPIRED_TO_IDLE);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_INACTIVE;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_RUNNING_TO_EXPIRED);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_INACTIVE;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_FORCED_TO_EXPIRED);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_INACTIVE;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_EXPIRED_TO_RUNNING);
    value->tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value->type.Enumerated = BINARY_ACTIVE;
    /* alternate API */
    transition = TIMER_TRANSITION_NONE;
    while (transition != TIMER_TRANSITION_MAX) {
        status = Timer_State_Change_Value_Get(
            instance, transition, &state_change_value);
        if (transition == TIMER_TRANSITION_NONE) {
            zassert_false(status, NULL);
        } else {
            zassert_true(
                status, "transition=%s",
                bactext_timer_transition_name(transition));
        }
        status = Timer_State_Change_Value_Set(
            instance, transition, &state_change_value);
        if (transition == TIMER_TRANSITION_NONE) {
            zassert_false(status, NULL);
        } else {
            zassert_true(
                status, "transition=%s",
                bactext_timer_transition_name(transition));
        }
        transition++;
    }
    /* start timer using a write to timer-running property to use defaults */
    /* IDLE_TO_RUNNING */
    status = Timer_State_Set(instance, TIMER_STATE_IDLE);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_IDLE, NULL);
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    status = Timer_Running(instance);
    zassert_true(status, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_RUNNING, TIMER_TRANSITION_IDLE_TO_RUNNING);
    /* RUNNING_TO_RUNNING */
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    status = Timer_Running(instance);
    zassert_true(status, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_RUNNING, TIMER_TRANSITION_RUNNING_TO_RUNNING);
    /* EXPIRED_TO_RUNNING */
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    elapsed_time = Timer_Present_Value(instance);
    Timer_Task(instance, elapsed_time - 1);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    Timer_Task(instance, elapsed_time);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_EXPIRED, NULL);
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    status = Timer_Running(instance);
    zassert_true(status, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_RUNNING, TIMER_TRANSITION_EXPIRED_TO_RUNNING);
    /* EXPIRED_TO_IDLE */
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    elapsed_time = Timer_Present_Value(instance);
    Timer_Task(instance, elapsed_time);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_EXPIRED, NULL);
    status = Timer_State_Set(instance, TIMER_STATE_IDLE);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_IDLE, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_IDLE, TIMER_TRANSITION_EXPIRED_TO_IDLE);
    /* start timer using a write to timer-state property to use defaults */
    /* RUNNING_TO_IDLE */
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    status = Timer_Running(instance);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    status = Timer_State_Set(instance, TIMER_STATE_IDLE);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_IDLE, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_IDLE, TIMER_TRANSITION_RUNNING_TO_IDLE);
    Timer_Task(instance, elapsed_time);
    /* RUNNING_TO_EXPIRED */
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_RUNNING, NULL);
    status = Timer_Running_Set(instance, false);
    zassert_true(status, NULL);
    test_state = Timer_State(instance);
    zassert_equal(test_state, TIMER_STATE_EXPIRED, NULL);
    test_Timer_Operation_Transition_Default(
        instance, TIMER_STATE_EXPIRED, TIMER_TRANSITION_FORCED_TO_EXPIRED);
    Timer_Task(instance, elapsed_time);
    /* cleanup instance */
    status = Timer_Delete(instance);
    zassert_true(status, NULL);
    /* test create of next instance */
    test_instance = Timer_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    test_instance = Timer_Create(test_instance);
    zassert_not_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    test_instance = Timer_Create(BACNET_MAX_INSTANCE + 1);
    zassert_equal(test_instance, BACNET_MAX_INSTANCE, NULL);
    /* cleanup all */
    Timer_Cleanup();
}

/**
 * @brief Regression test for self-reference writeback recursion guard
 */
static void test_Timer_Self_Reference_Reentrant_Write(void)
{
    const uint32_t instance = 124;
    bool status = false;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE *value = NULL;

    Timer_Init();
    Timer_Create(instance);
    status = Timer_Valid_Instance(instance);
    zassert_true(status, NULL);

    Timer_Write_Property_Internal_Callback_Set(
        Reentrant_Write_Property_Internal);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_TIMER;
    member.objectIdentifier.instance = instance;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Set(instance, 0, &member);
    zassert_true(status, NULL);

    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_IDLE_TO_RUNNING);
    zassert_not_null(value, NULL);
    value->tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value->type.Unsigned_Int = 10;
    value =
        Timer_State_Change_Value(instance, TIMER_TRANSITION_RUNNING_TO_RUNNING);
    zassert_not_null(value, NULL);
    value->tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value->type.Unsigned_Int = 10;

    Reentrant_Write_Count = 0;
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    zassert_equal(Reentrant_Write_Count, 1, NULL);

    /* A second outer write proves the recursion guard was cleared. */
    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    zassert_equal(Reentrant_Write_Count, 2, NULL);

    status = Timer_Delete(instance);
    zassert_true(status, NULL);
    Timer_Cleanup();
    Timer_Write_Property_Internal_Callback_Set(NULL);
}
static unsigned Queued_Write_Count;
static uint32_t Queued_Device_ID;
static BACNET_OBJECT_TYPE Queued_Object_Type;
static uint32_t Queued_Object_Instance;
static BACNET_PROPERTY_ID Queued_Property;
static uint8_t Queued_Priority;
static uint32_t Queued_Array_Index;
static uint16_t Queued_Data_Len;
static uint8_t Queued_Data[64];

static bool Queue_Write_Property_Mock(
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
    if (executed) {
        *executed = true;
    }
    (void)error_class;
    (void)error_code;
    Queued_Write_Count++;
    Queued_Device_ID = device_id;
    Queued_Object_Type = object_type;
    Queued_Object_Instance = object_instance;
    Queued_Property = object_property;
    Queued_Priority = priority;
    Queued_Array_Index = array_index;
    Queued_Data_Len = application_data_len;
    if (application_data && (application_data_len <= sizeof(Queued_Data))) {
        memcpy(Queued_Data, application_data, application_data_len);
    }

    return true;
}

/**
 * @brief Regression test for Timer_Write_Property_Queue_Callback_Set
 */
static void test_Timer_Queue_Callback(void)
{
    const uint32_t instance = 125;
    bool status = false;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE value = { 0 };
    uint32_t decoded = 0;

    Timer_Init();
    Timer_Create(instance);
    zassert_true(Timer_Valid_Instance(instance), NULL);

    Reentrant_Write_Count = 0;
    Queued_Write_Count = 0;
    Timer_Write_Property_Internal_Callback_Set(
        Reentrant_Write_Property_Internal);
    Timer_Write_Property_Queue_Callback_Set(Queue_Write_Property_Mock);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 77;
    member.objectIdentifier.type = OBJECT_BINARY_VALUE;
    member.objectIdentifier.instance = 5;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Set(instance, 0, &member);
    zassert_true(status, NULL);
    status = Timer_Priority_For_Writing_Set(instance, 8);
    zassert_true(status, NULL);

    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = BINARY_ACTIVE;
    status = Timer_State_Change_Value_Set(
        instance, TIMER_TRANSITION_IDLE_TO_RUNNING, &value);
    zassert_true(status, NULL);

    status = Timer_Running_Set(instance, true);
    zassert_true(status, NULL);
    zassert_equal(Queued_Write_Count, 1, NULL);
    zassert_equal(Reentrant_Write_Count, 0, NULL);
    zassert_equal(Queued_Device_ID, 77, NULL);
    zassert_equal(Queued_Object_Type, OBJECT_BINARY_VALUE, NULL);
    zassert_equal(Queued_Object_Instance, 5, NULL);
    zassert_equal(Queued_Property, PROP_PRESENT_VALUE, NULL);
    zassert_equal(Queued_Priority, 8, NULL);
    zassert_equal(Queued_Array_Index, BACNET_ARRAY_ALL, NULL);
    zassert_true(
        bacnet_enumerated_application_decode(
            Queued_Data, Queued_Data_Len, &decoded) > 0,
        NULL);
    zassert_equal(decoded, BINARY_ACTIVE, NULL);

    Timer_Write_Property_Queue_Callback_Set(NULL);
    Timer_Write_Property_Internal_Callback_Set(NULL);
    zassert_true(Timer_Delete(instance), NULL);
    Timer_Cleanup();
}

static bool Queue_Write_Property_Fail(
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
 * @brief Test queued Timer writes notify observers with the callback error
 */
static void test_Timer_Queue_Callback_Error(void)
{
    const uint32_t instance = 126;
    bool status = false;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE value = { 0 };

    Timer_Init();
    Timer_Create(instance);
    zassert_true(Timer_Valid_Instance(instance), NULL);
    Write_Property_Notification.callback =
        Timer_Write_Property_Notification_Callback;
    Write_Property_Notification.next = NULL;
    Timer_Write_Property_Notification_Add(&Write_Property_Notification);
    Timer_Write_Property_Queue_Callback_Set(Queue_Write_Property_Fail);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 77;
    member.objectIdentifier.type = OBJECT_BINARY_VALUE;
    member.objectIdentifier.instance = 5;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Timer_Reference_List_Member_Element_Set(instance, 0, &member);
    zassert_true(status, NULL);
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = BINARY_ACTIVE;
    status = Timer_State_Change_Value_Set(
        instance, TIMER_TRANSITION_IDLE_TO_RUNNING, &value);
    zassert_true(status, NULL);

    Write_Property_Notification_Status = true;
    Write_Property_Notification_Data.error_code = ERROR_CODE_SUCCESS;
    (void)Timer_Running_Set(instance, true);
    zassert_false(Write_Property_Notification_Status, NULL);
    zassert_equal(
        Write_Property_Notification_Data.error_class, ERROR_CLASS_PROPERTY,
        NULL);
    zassert_equal(
        Write_Property_Notification_Data.error_code,
        ERROR_CODE_WRITE_ACCESS_DENIED, NULL);

    Timer_Write_Property_Queue_Callback_Set(NULL);
    zassert_true(Timer_Delete(instance), NULL);
    Timer_Cleanup();
}

static unsigned Chain_Internal_Write_Count;

static bool Chain_Write_Property_Internal(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Chain_Internal_Write_Count++;
    wp_data->error_class = ERROR_CLASS_OBJECT;
    wp_data->error_code = ERROR_CODE_BUSY;

    return false;
}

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
    if (executed) {
        *executed = true;
    }

    return Timer_Running_Set(object_instance, true);
}

/**
 * @brief Test the Timer past the nesting limit still notifies its observers
 */
static void test_Timer_Queue_Nesting_Limit(void)
{
    const uint32_t first = 200;
    const uint32_t last = first + BACNET_WRITE_PROPERTY_NESTING_MAX;
    uint32_t instance;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE value = { 0 };

    Timer_Init();
    Timer_Write_Property_Internal_Callback_Set(Chain_Write_Property_Internal);
    Timer_Write_Property_Queue_Callback_Set(Chain_Queue_Write);
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = TIMER_STATE_RUNNING;
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.objectIdentifier.type = OBJECT_TIMER;
    member.propertyIdentifier = PROP_TIMER_RUNNING;
    member.arrayIndex = BACNET_ARRAY_ALL;
    for (instance = first; instance <= last; instance++) {
        zassert_equal(Timer_Create(instance), instance, NULL);
        member.objectIdentifier.instance = instance + 1;
        zassert_true(
            Timer_Reference_List_Member_Element_Set(instance, 0, &member),
            NULL);
        zassert_true(
            Timer_State_Change_Value_Set(
                instance, TIMER_TRANSITION_IDLE_TO_RUNNING, &value),
            NULL);
    }
    Chain_Internal_Write_Count = 0;
    (void)Timer_Running_Set(first, true);
    /* the last Timer has no free request record: use the direct callback */
    zassert_true(Timer_Running(last), NULL);
    zassert_equal(Chain_Internal_Write_Count, 1, NULL);

    Timer_Write_Property_Queue_Callback_Set(NULL);
    Timer_Write_Property_Internal_Callback_Set(NULL);
    Timer_Cleanup();
}

static struct timer_write_property_notification Modify_Notification;
static bool Modify_Notification_Enabled;

static void Timer_Modify_Notification_Callback(
    uint32_t instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)instance;
    (void)status;
    if (Modify_Notification_Enabled) {
        memset(
            wp_data->application_data, 0xFF, sizeof(wp_data->application_data));
    }
}

/**
 * @brief Test an observer cannot change the value for the next Timer member
 */
static void test_Timer_Queue_Member_Payload(void)
{
    const uint32_t instance = 127;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_TIMER_STATE_CHANGE_VALUE value = { 0 };
    uint32_t decoded = 0;

    Timer_Init();
    zassert_equal(Timer_Create(instance), instance, NULL);
    Timer_Write_Property_Queue_Callback_Set(Queue_Write_Property_Mock);
    Modify_Notification.callback = Timer_Modify_Notification_Callback;
    Timer_Write_Property_Notification_Add(&Modify_Notification);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.objectIdentifier.type = OBJECT_BINARY_VALUE;
    member.objectIdentifier.instance = 5;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    zassert_true(
        Timer_Reference_List_Member_Element_Set(instance, 0, &member), NULL);
    member.objectIdentifier.instance = 6;
    zassert_true(
        Timer_Reference_List_Member_Element_Set(instance, 1, &member), NULL);
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = BINARY_ACTIVE;
    zassert_true(
        Timer_State_Change_Value_Set(
            instance, TIMER_TRANSITION_IDLE_TO_RUNNING, &value),
        NULL);
    Queued_Write_Count = 0;
    Modify_Notification_Enabled = true;
    zassert_true(Timer_Running_Set(instance, true), NULL);
    Modify_Notification_Enabled = false;
    zassert_equal(Queued_Write_Count, 2, NULL);
    zassert_equal(Queued_Object_Instance, 6, NULL);
    zassert_true(
        bacnet_enumerated_application_decode(
            Queued_Data, Queued_Data_Len, &decoded) > 0,
        NULL);
    zassert_equal(decoded, BINARY_ACTIVE, NULL);

    Timer_Write_Property_Queue_Callback_Set(NULL);
    Timer_Cleanup();
}

/**
 * @}
 */

void test_main(void)
{
    ztest_test_suite(
        timer_tests, ztest_unit_test(test_Timer_Read_Write),
        ztest_unit_test(test_Timer_Name_Description_Write),
        ztest_unit_test(test_Timer_Operation),
        ztest_unit_test(test_Timer_Self_Reference_Reentrant_Write),
        ztest_unit_test(test_Timer_Queue_Callback),
        ztest_unit_test(test_Timer_Queue_Callback_Error),
        ztest_unit_test(test_Timer_Queue_Nesting_Limit),
        ztest_unit_test(test_Timer_Queue_Member_Payload));

    ztest_run_test_suite(timer_tests);
}
