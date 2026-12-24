/**
 * @file
 * @brief Unit test for object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date July 2023
 * @section LICENSE
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/bacapp.h>
#include <bacnet/basic/object/channel.h>
#include <bacnet/bactext.h>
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

static unsigned Write_Property_Recursive_Count;
static bool Write_Property_Reject_Non_Channel;
static bool Write_Property_Recursive(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Write_Property_Recursive_Count++;
    if (Write_Property_Recursive_Count > 8) {
        wp_data->error_class = ERROR_CLASS_OBJECT;
        wp_data->error_code = ERROR_CODE_BUSY;
        return false;
    }
    if (wp_data->object_type == OBJECT_CHANNEL) {
        return Channel_Write_Property(wp_data);
    }
    if (Write_Property_Reject_Non_Channel && (wp_data->object_instance == 1)) {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_OTHER;
        return false;
    }

    return true;
}

static bool Write_Property_Command_Busy(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    if ((wp_data->object_type == OBJECT_COMMAND) &&
        (wp_data->object_property == PROP_PRESENT_VALUE)) {
        wp_data->error_class = ERROR_CLASS_OBJECT;
        wp_data->error_code = ERROR_CODE_BUSY;
        return false;
    }

    return true;
}

static struct channel_write_property_notification Write_Property_Notification;
static BACNET_WRITE_PROPERTY_DATA Write_Property_Notification_Data;
static uint32_t Write_Property_Notification_Instance;
static bool Write_Property_Notification_Status;
static void Channel_Write_Property_Notification_Callback(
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
static void test_Channel_Property_Read_Write(void)
{
    const uint32_t instance = 123;
    unsigned count = 0;
    unsigned count_members = 0;
    unsigned index = 0;
    const char *sample_name = "Channel:0";
    const char *test_name = NULL;
    uint32_t test_instance = 0;
    bool status = false;
    int len = 0;
    const int32_t skip_fail_property_list[] = { -1 };
    BACNET_CHANNEL_VALUE channel_value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_WRITE_GROUP_DATA wg_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_APPLICATION_DATA_VALUE test_value = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };

    Channel_Write_Property_Internal_Callback_Set(Write_Property_Internal);
    Write_Property_Notification.callback =
        Channel_Write_Property_Notification_Callback;
    Write_Property_Notification.next = NULL;
    Channel_Write_Property_Notification_Add(&Write_Property_Notification);

    Channel_Init();
    Channel_Create(instance);
    status = Channel_Valid_Instance(instance);
    zassert_true(status, NULL);
    status = Channel_Valid_Instance(instance - 1);
    zassert_false(status, NULL);
    index = Channel_Instance_To_Index(instance);
    zassert_equal(index, 0, NULL);
    test_instance = Channel_Index_To_Instance(index);
    zassert_equal(instance, test_instance, NULL);
    count = Channel_Count();
    zassert_true(count > 0, NULL);
    /* configure the instance property values and test API for lists */
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.arrayIndex = BACNET_ARRAY_ALL;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    status =
        Channel_Reference_List_Member_Element_Set(instance, index, &member);
    zassert_true(status, NULL);
    status = Channel_Control_Groups_Element_Set(instance, 1, 1);
    zassert_true(status, NULL);
    member.propertyIdentifier = PROP_RELINQUISH_DEFAULT;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_BINARY_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_RELINQUISH_DEFAULT;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_MULTI_STATE_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_RELINQUISH_DEFAULT;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_LIGHTING_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_RELINQUISH_DEFAULT;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_HIGH_END_TRIM;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_COLOR;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_DEFAULT_COLOR;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_COLOR_TEMPERATURE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    member.propertyIdentifier = PROP_DEFAULT_COLOR_TEMPERATURE;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_not_equal(index, 0, NULL);
    /* perform a general test for RP/WP */
    bacnet_object_properties_read_write_test(
        OBJECT_CHANNEL, instance, Channel_Property_Lists, Channel_Read_Property,
        Channel_Write_Property, skip_fail_property_list);
    /* test the ASCII name get/set */
    status = Channel_Name_Set(instance, sample_name);
    zassert_true(status, NULL);
    test_name = Channel_Name_ASCII(instance);
    zassert_equal(strcmp(test_name, sample_name), 0, NULL);
    status = Channel_Name_Set(instance, NULL);
    zassert_true(status, NULL);
    test_name = Channel_Name_ASCII(instance);
    zassert_equal(test_name, NULL, NULL);
    bacnet_object_name_ascii_duplicate_test(
        instance, Channel_Name_Duplicate, Channel_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        instance, Channel_Description_Duplicate, Channel_Description);

    /* test specific WriteProperty values - common configuration */
    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    /* specific WriteProperty value */
    wp_data.object_property = PROP_OBJECT_NAME;
    value.tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
    characterstring_init_ansi(&value.type.Character_String, "Channel-Name");
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(Channel_Name_ASCII(instance), "Channel-Name"), 0, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    value.tag = BACNET_APPLICATION_TAG_CHARACTER_STRING;
    characterstring_init_ansi(
        &value.type.Character_String, "Channel-Description");
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(Channel_Description(instance), "Channel-Description"), 0, NULL);
    wp_data.object_property = PROP_PRESENT_VALUE;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Channel_Value.type.Real = 3.14159f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* does the callback object property match the last member? */
    zassert_equal(
        Write_Property_Internal_Data.object_property, member.propertyIdentifier,
        "%s:%d %s",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance,
        bactext_property_name(Write_Property_Internal_Data.object_property));
    zassert_equal(
        Write_Property_Internal_Data.object_type, member.objectIdentifier.type,
        "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance);
    zassert_equal(
        Write_Property_Internal_Data.object_instance,
        member.objectIdentifier.instance, "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Internal_Data.object_type),
        Write_Property_Internal_Data.object_instance);
    len = bacapp_decode_application_data(
        Write_Property_Internal_Data.application_data,
        Write_Property_Internal_Data.application_data_len, &test_value);
    zassert_true(len > 0, "len=%d", len);
    /* does the notify callback object property match the last member? */
    zassert_equal(Write_Property_Notification_Instance, instance, NULL);
    zassert_equal(Write_Property_Notification_Status, true, NULL);
    zassert_equal(
        Write_Property_Notification_Data.object_property,
        member.propertyIdentifier, NULL);
    zassert_equal(
        Write_Property_Notification_Data.object_type,
        member.objectIdentifier.type, "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Notification_Data.object_type),
        Write_Property_Notification_Data.object_instance);
    zassert_equal(
        Write_Property_Notification_Data.object_instance,
        member.objectIdentifier.instance, "WriteProperty=%s:%d",
        bactext_object_type_name(Write_Property_Notification_Data.object_type),
        Write_Property_Notification_Data.object_instance);
    len = bacapp_decode_application_data(
        Write_Property_Notification_Data.application_data,
        Write_Property_Notification_Data.application_data_len, &test_value);
    zassert_true(len > 0, "len=%d", len);
    /* another coercion */
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_XY_COLOR;
    value.type.Channel_Value.type.XY_Color.x_coordinate = 0.4590f;
    value.type.Channel_Value.type.XY_Color.y_coordinate = 0.4101f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* specific WriteProperty value */
    wp_data.object_property = PROP_OUT_OF_SERVICE;
    value.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    value.type.Boolean = true;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* specific WriteProperty value */
    wp_data.object_property = PROP_CHANNEL_NUMBER;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 123;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    value.type.Unsigned_Int = UINT16_MAX + 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* specific WriteProperty value */
    wp_data.object_property = PROP_CONTROL_GROUPS;
    wp_data.array_index = 1;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    /* min valid value */
    value.type.Unsigned_Int = 0;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* max valid value */
    value.type.Unsigned_Int = UINT16_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    /* array size - resize beyond the limit */
    wp_data.array_index = 0;
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, "error=%s",
        bactext_error_code_name(wp_data.error_code));
    /* out-of-range value */
    wp_data.array_index = 1;
    value.type.Unsigned_Int = UINT16_MAX + 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* invalid data type for Array element */
    wp_data.array_index = 1;
    value.type.Real = 3.14159f;
    value.tag = BACNET_APPLICATION_TAG_REAL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* invalid data type for Array size */
    wp_data.array_index = 0;
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* invalid array-index - probably */
    wp_data.array_index = BACNET_ARRAY_ALL - 1;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = 0;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* resize Control_Groups: grow, element beyond the size, shrink */
    wp_data.object_property = PROP_CONTROL_GROUPS;
    wp_data.array_index = 0;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = CONTROL_GROUPS_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        Channel_Control_Groups_Count(instance), CONTROL_GROUPS_MAX, NULL);
    zassert_equal(
        Channel_Control_Groups_Element(instance, CONTROL_GROUPS_MAX), 0, NULL);
    wp_data.array_index = CONTROL_GROUPS_MAX + 1;
    value.type.Unsigned_Int = 5;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_ARRAY_INDEX, NULL);
    wp_data.array_index = CONTROL_GROUPS_MAX;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        Channel_Control_Groups_Element(instance, CONTROL_GROUPS_MAX), 5, NULL);
    wp_data.array_index = 0;
    value.type.Unsigned_Int = CONTROL_GROUPS_MAX + 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        Channel_Control_Groups_Count(instance), CONTROL_GROUPS_MAX, NULL);
    value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(Channel_Control_Groups_Count(instance), 1, NULL);
    zassert_equal(
        Channel_Control_Groups_Element(instance, 1), UINT16_MAX, NULL);
    /* resize List_Of_Object_Property_References the same way */
    wp_data.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    wp_data.array_index = 0;
    count_members = Channel_Reference_List_Member_Count(instance);
    value.type.Unsigned_Int = CHANNEL_MEMBERS_MAX + 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        Channel_Reference_List_Member_Count(instance), count_members, NULL);
    value.type.Unsigned_Int = 2;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(Channel_Reference_List_Member_Count(instance), 2, NULL);
    value.type.Unsigned_Int = CHANNEL_MEMBERS_MAX;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        Channel_Reference_List_Member_Count(instance), CHANNEL_MEMBERS_MAX,
        NULL);
    /* grown elements are empty, so the next add reuses the first one */
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 2;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    index = Channel_Reference_List_Member_Element_Add(instance, &member);
    zassert_equal(index, 3, NULL);
    /* array index beyond the size is invalid */
    wp_data.array_index = CHANNEL_MEMBERS_MAX + 1;
    value.tag = BACNET_APPLICATION_TAG_DEVICE_OBJECT_PROPERTY_REFERENCE;
    value.type.Device_Object_Property_Reference.objectIdentifier.type =
        OBJECT_ANALOG_OUTPUT;
    value.type.Device_Object_Property_Reference.objectIdentifier.instance = 1;
    value.type.Device_Object_Property_Reference.propertyIdentifier =
        PROP_PRESENT_VALUE;
    value.type.Device_Object_Property_Reference.arrayIndex = BACNET_ARRAY_ALL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_ARRAY_INDEX, NULL);
    /* specific WriteProperty value */
    wp_data.array_index = 1;
    wp_data.priority = BACNET_MAX_PRIORITY;
    wp_data.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    value.tag = BACNET_APPLICATION_TAG_DEVICE_OBJECT_PROPERTY_REFERENCE;
    value.type.Device_Object_Property_Reference.objectIdentifier.type =
        OBJECT_ANALOG_OUTPUT;
    value.type.Device_Object_Property_Reference.objectIdentifier.instance = 1;
    value.type.Device_Object_Property_Reference.propertyIdentifier =
        PROP_PRESENT_VALUE;
    value.type.Device_Object_Property_Reference.arrayIndex = BACNET_ARRAY_ALL;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    wp_data.array_index = 0;
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    wp_data.array_index = BACNET_ARRAY_ALL - 1;
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    /* read-only property */
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    wp_data.object_property = PROP_OBJECT_TYPE;
    value.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    value.type.Enumerated = OBJECT_ANALOG_INPUT;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_false(status, NULL);
    /* present-value API */
    channel_value.tag = BACNET_APPLICATION_TAG_REAL;
    channel_value.type.Real = 3.14159f;
    status = Channel_Present_Value_Set(instance, 1, &channel_value);
    zassert_true(status, NULL);
    /* context API */
    Channel_Context_Set(instance, Channel_Context_Get(instance));
    /* WriteGroup API */
    wg_data.change_list.channel = 1;
    wg_data.change_list.overriding_priority = BACNET_MAX_PRIORITY;
    wg_data.change_list.value.tag = BACNET_APPLICATION_TAG_REAL;
    wg_data.change_list.value.type.Real = 2.71828f;
    wg_data.inhibit_delay = 0;
    wg_data.write_priority = BACNET_MAX_PRIORITY;
    Channel_Write_Group(&wg_data, 0, &wg_data.change_list);
    /* cleanup */
    status = Channel_Delete(instance);
    zassert_true(status, NULL);
    Channel_Cleanup();
}

/**
 * @brief Test recursive cross-channel writes and recovery
 */
static void test_Channel_Recursive_Write(void)
{
    const uint32_t channel_a = 123;
    const uint32_t channel_b = 124;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    unsigned index = 0;
    bool status = false;

    Channel_Init();
    zassert_equal(Channel_Create(channel_a), channel_a, NULL);
    zassert_equal(Channel_Create(channel_b), channel_b, NULL);
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = true;
    Channel_Write_Property_Internal_Callback_Set(Write_Property_Recursive);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    index = Channel_Reference_List_Member_Element_Add(channel_a, &member);
    zassert_equal(index, 1, NULL);
    index = Channel_Reference_List_Member_Element_Add(channel_b, &member);
    zassert_equal(index, 1, NULL);

    member.objectIdentifier.type = OBJECT_CHANNEL;
    member.objectIdentifier.instance = channel_b;
    index = Channel_Reference_List_Member_Element_Add(channel_a, &member);
    zassert_equal(index, 2, NULL);
    member.objectIdentifier.instance = channel_a;
    index = Channel_Reference_List_Member_Element_Add(channel_b, &member);
    zassert_equal(index, 2, NULL);
    /* a successful member after the BUSY member must not hide the error */
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 2;
    index = Channel_Reference_List_Member_Element_Add(channel_a, &member);
    zassert_equal(index, 3, NULL);

    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = channel_a;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Channel_Value.type.Real = 42.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_BUSY, NULL);
    zassert_equal(Write_Property_Recursive_Count, 5, NULL);
    zassert_equal(
        Channel_Write_Status(channel_a), BACNET_WRITE_STATUS_FAILED, NULL);
    zassert_equal(
        Channel_Write_Status(channel_b), BACNET_WRITE_STATUS_FAILED, NULL);

    /* break the B->A reference in place and retry with the same objects:
       the Writeback_Active guards must have been cleared by the failure */
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = false;
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 3;
    status = Channel_Reference_List_Member_Element_Set(channel_b, 2, &member);
    zassert_true(status, NULL);

    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    /* A: AO1, B (B: AO1, AO3), AO2 */
    zassert_equal(Write_Property_Recursive_Count, 5, NULL);
    zassert_equal(
        Channel_Write_Status(channel_a), BACNET_WRITE_STATUS_SUCCESSFUL, NULL);
    zassert_equal(
        Channel_Write_Status(channel_b), BACNET_WRITE_STATUS_SUCCESSFUL, NULL);

    /* a failed member write is reported by Write_Status, not as an error */
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = true;
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 1;
    zassert_true(Channel_Delete(channel_b), NULL);
    zassert_equal(Channel_Create(channel_b), channel_b, NULL);
    index = Channel_Reference_List_Member_Element_Add(channel_b, &member);
    zassert_equal(index, 1, NULL);
    wp_data.object_instance = channel_b;
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_equal(
        Channel_Write_Status(channel_b), BACNET_WRITE_STATUS_FAILED, NULL);

    Channel_Write_Property_Internal_Callback_Set(NULL);
    zassert_true(Channel_Delete(channel_a), NULL);
    zassert_true(Channel_Delete(channel_b), NULL);
    Channel_Cleanup();
}

/**
 * @brief Test a busy Command member is a failed member write, not re-entry.
 */
static void test_Channel_Command_Busy(void)
{
    const uint32_t channel = 123;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status = false;

    Channel_Init();
    zassert_equal(Channel_Create(channel), channel, NULL);
    Channel_Write_Property_Internal_Callback_Set(Write_Property_Command_Busy);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_COMMAND;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    zassert_equal(
        Channel_Reference_List_Member_Element_Add(channel, &member), 1, NULL);

    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = channel;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Channel_Value.type.Unsigned_Int = 1;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);

    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_equal(
        Channel_Write_Status(channel), BACNET_WRITE_STATUS_FAILED, NULL);

    Channel_Write_Property_Internal_Callback_Set(NULL);
    zassert_true(Channel_Delete(channel), NULL);
    Channel_Cleanup();
}

static uint32_t Queue_Notify_Member_Instance[8];
static BACNET_ERROR_CODE Queue_Notify_Error_Code[8];
static unsigned Queue_Notify_Count;
static struct channel_write_property_notification Queue_Notification;
static bool Channel_Queue_Write(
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
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status;

    (void)device_id;
    wp_data.object_type = object_type;
    wp_data.object_instance = object_instance;
    wp_data.object_property = object_property;
    wp_data.array_index = array_index;
    wp_data.priority = priority;
    wp_data.application_data_len = application_data_len;
    memcpy(wp_data.application_data, application_data, application_data_len);
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    status = Write_Property_Recursive(&wp_data);
    if (executed) {
        *executed = true;
    }
    if (error_class) {
        *error_class = wp_data.error_class;
    }
    if (error_code) {
        *error_code = wp_data.error_code;
    }

    return status;
}

static bool Channel_Queue_Write_Busy(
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
        *error_class = ERROR_CLASS_OBJECT;
    }
    if (error_code) {
        *error_code = ERROR_CODE_BUSY;
    }

    return false;
}

static bool Channel_Queue_Write_Failed_Member(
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
        *error_code = ERROR_CODE_OTHER;
    }

    return false;
}

static void Channel_Queue_Notification_Callback(
    uint32_t instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)instance;
    (void)status;
    if (wp_data && (Queue_Notify_Count < 8)) {
        Queue_Notify_Member_Instance[Queue_Notify_Count] =
            wp_data->object_instance;
        Queue_Notify_Error_Code[Queue_Notify_Count] = wp_data->error_code;
        Queue_Notify_Count++;
    }
}

/**
 * @brief Test queued Channel writes keep nested request data and error rules
 */
static void test_Channel_Queue_Callback(void)
{
    const uint32_t channel_a = 123;
    const uint32_t channel_b = 124;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status = false;

    Channel_Init();
    zassert_equal(Channel_Create(channel_a), channel_a, NULL);
    zassert_equal(Channel_Create(channel_b), channel_b, NULL);
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = true;
    Channel_Write_Property_Queue_Callback_Set(Channel_Queue_Write);
    Queue_Notification.callback = Channel_Queue_Notification_Callback;
    Channel_Write_Property_Notification_Add(&Queue_Notification);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_CHANNEL;
    member.objectIdentifier.instance = channel_b;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    zassert_equal(
        Channel_Reference_List_Member_Element_Add(channel_a, &member), 1, NULL);
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 2;
    zassert_equal(
        Channel_Reference_List_Member_Element_Add(channel_a, &member), 2, NULL);
    member.objectIdentifier.type = OBJECT_ANALOG_OUTPUT;
    member.objectIdentifier.instance = 1;
    zassert_equal(
        Channel_Reference_List_Member_Element_Add(channel_b, &member), 1, NULL);

    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = channel_a;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Channel_Value.type.Real = 42.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);
    Queue_Notify_Count = 0;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        Channel_Write_Status(channel_b), BACNET_WRITE_STATUS_FAILED, NULL);
    zassert_true(Queue_Notify_Count >= 3, NULL);
    /* B writes AO-1 first; A then notifies Channel-B, not the nested output */
    zassert_equal(Queue_Notify_Member_Instance[0], 1, NULL);
    zassert_equal(Queue_Notify_Error_Code[0], ERROR_CODE_OTHER, NULL);
    zassert_equal(Queue_Notify_Member_Instance[1], channel_b, NULL);
    zassert_equal(Queue_Notify_Member_Instance[2], 2, NULL);

    /* a missing Channel member is a failed write, not BUSY */
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = false;
    zassert_true(Channel_Delete(channel_b), NULL);
    wp_data.object_instance = channel_a;
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_equal(
        Channel_Write_Status(channel_a), BACNET_WRITE_STATUS_FAILED, NULL);

    Channel_Write_Property_Queue_Callback_Set(NULL);
    zassert_true(Channel_Delete(channel_a), NULL);
    Channel_Cleanup();
}

/**
 * @brief Test queued Channel writes use callback BUSY and failure results
 */
static void test_Channel_Queue_Callback_Result(void)
{
    const uint32_t channel = 123;
    const uint32_t member_channel = 124;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_CHANNEL_VALUE channel_value = { 0 };
    bool status = false;
    unsigned i = 0;
    uint32_t chain[BACNET_WRITE_PROPERTY_NESTING_MAX + 1];

    Channel_Init();
    zassert_equal(Channel_Create(channel), channel, NULL);
    zassert_equal(Channel_Create(member_channel), member_channel, NULL);

    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = 0;
    member.objectIdentifier.type = OBJECT_CHANNEL;
    member.objectIdentifier.instance = member_channel;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    zassert_equal(
        Channel_Reference_List_Member_Element_Add(channel, &member), 1, NULL);

    wp_data.object_type = OBJECT_CHANNEL;
    wp_data.object_instance = channel;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_MAX_PRIORITY;
    value.tag = BACNET_APPLICATION_TAG_CHANNEL_VALUE;
    value.type.Channel_Value.tag = BACNET_APPLICATION_TAG_REAL;
    value.type.Channel_Value.type.Real = 42.0f;
    wp_data.application_data_len =
        bacapp_encode_application_data(wp_data.application_data, &value);

    Channel_Write_Property_Queue_Callback_Set(Channel_Queue_Write_Busy);
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_BUSY, NULL);

    Channel_Write_Property_Queue_Callback_Set(
        Channel_Queue_Write_Failed_Member);
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Channel_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_equal(
        Channel_Write_Status(channel), BACNET_WRITE_STATUS_FAILED, NULL);

    /* nesting-limit exit must fail the write and report BUSY */
    Channel_Write_Property_Queue_Callback_Set(Channel_Queue_Write);
    Write_Property_Recursive_Count = 0;
    Write_Property_Reject_Non_Channel = false;
    for (i = 0; i < (BACNET_WRITE_PROPERTY_NESTING_MAX + 1); i++) {
        chain[i] = 200 + i;
        zassert_equal(Channel_Create(chain[i]), chain[i], NULL);
    }
    for (i = 0; i < BACNET_WRITE_PROPERTY_NESTING_MAX; i++) {
        member.objectIdentifier.instance = chain[i + 1];
        zassert_equal(
            Channel_Reference_List_Member_Element_Add(chain[i], &member), 1,
            NULL);
    }
    channel_value.tag = BACNET_APPLICATION_TAG_REAL;
    channel_value.type.Real = 1.0f;
    status = Channel_Present_Value_Set(
        chain[0], BACNET_MAX_PRIORITY, &channel_value);
    zassert_false(status, NULL);
    zassert_equal(
        Channel_Write_Status(chain[BACNET_WRITE_PROPERTY_NESTING_MAX]),
        BACNET_WRITE_STATUS_FAILED, NULL);

    wp_data.object_instance = chain[0];
    wp_data.error_class = ERROR_CLASS_PROPERTY;
    wp_data.error_code = ERROR_CODE_OTHER;
    status = Channel_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_BUSY, NULL);

    Channel_Write_Property_Queue_Callback_Set(NULL);
    zassert_true(Channel_Delete(channel), NULL);
    zassert_true(Channel_Delete(member_channel), NULL);
    for (i = 0; i < (BACNET_WRITE_PROPERTY_NESTING_MAX + 1); i++) {
        zassert_true(Channel_Delete(chain[i]), NULL);
    }
    Channel_Cleanup();
}

/**
 * @}
 */

void test_main(void)
{
    ztest_test_suite(
        channel_tests, ztest_unit_test(test_Channel_Property_Read_Write),
        ztest_unit_test(test_Channel_Recursive_Write),
        ztest_unit_test(test_Channel_Command_Busy),
        ztest_unit_test(test_Channel_Queue_Callback),
        ztest_unit_test(test_Channel_Queue_Callback_Result));

    ztest_run_test_suite(channel_tests);
}
