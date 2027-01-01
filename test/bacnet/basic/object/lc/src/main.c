/**
 * @file
 * @brief test BACnet load control object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/bacdcode.h>
#include <bacnet/bacstr.h>
#include <bacnet/bactext.h>
#include <bacnet/basic/object/ao.h>
#include <bacnet/basic/object/lc.h>
#include <property_test.h>

/* TODO: Refactor basic/object/lc.c to avoid duplication of the following:
 */
/* number of demo objects */
#ifndef MAX_LOAD_CONTROLS
#define MAX_LOAD_CONTROLS 4
#endif

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief compare two floating point values to 3 decimal places
 *
 * @param x1 - first comparison value
 * @param x2 - second comparison value
 * @return true if the value is the same to 3 decimal points
 */
static bool is_float_equal(float x1, float x2)
{
    double d1, d2;
    d1 = (double)x1;
    d2 = (double)x2;
    return fabs(d1 - d2) < 0.001;
}

/**
 * @brief Test
 */

static void Load_Control_WriteProperty_Request_Shed_Level(
    int instance, BACNET_SHED_LEVEL_TYPE type, float level)
{
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_REQUESTED_SHED_LEVEL;
    bacnet_shed_level_init(&value.type.Shed_Level, type, level);
    wp_data.application_data_len = bacapp_encode_known_property(
        &wp_data.application_data[0], &value, wp_data.object_type,
        wp_data.object_property);
    zassert_true(wp_data.application_data_len > 0, NULL);
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, "LC=%lu level=%f", instance, (double)level);
}

static void Load_Control_WriteProperty_Enable(int instance, bool enable)
{
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    /* Set Enable=TRUE */
    wp_data.object_property = PROP_ENABLE;
    value.context_specific = false;
    value.context_tag = 0;
    value.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    value.type.Boolean = enable;
    wp_data.application_data_len =
        bacapp_encode_application_data(&wp_data.application_data[0], &value);
    zassert_true(wp_data.application_data_len > 0, NULL);
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, NULL);
}

static void
Load_Control_WriteProperty_Shed_Duration(int instance, unsigned duration)
{
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_SHED_DURATION;
    value.context_specific = false;
    value.context_tag = 0;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = duration;
    wp_data.application_data_len =
        bacapp_encode_application_data(&wp_data.application_data[0], &value);
    zassert_true(wp_data.application_data_len > 0, NULL);
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, NULL);
}

static void
Load_Control_WriteProperty_Duty_Window(int instance, unsigned duration)
{
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_DUTY_WINDOW;
    value.context_specific = false;
    value.context_tag = 0;
    value.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    value.type.Unsigned_Int = duration;
    wp_data.application_data_len =
        bacapp_encode_application_data(&wp_data.application_data[0], &value);
    zassert_true(wp_data.application_data_len > 0, NULL);
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, NULL);
}

static void Load_Control_WriteProperty_Start_Time_Wildcards(int instance)
{
    int len = 0;
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_START_TIME;
    value.tag = BACNET_APPLICATION_TAG_DATETIME;
    datetime_date_wildcard_set(&value.type.Date_Time.date);
    datetime_time_wildcard_set(&value.type.Date_Time.time);
    wp_data.application_data_len = bacapp_encode_known_property(
        &wp_data.application_data[0], &value, wp_data.object_type,
        wp_data.object_property);
    zassert_true(wp_data.application_data_len > 0, NULL);
    wp_data.application_data_len += len;
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, NULL);
}

static void Load_Control_WriteProperty_Start_Time(
    int instance,
    uint16_t year,
    uint8_t month,
    uint8_t day,
    uint8_t hour,
    uint8_t minute,
    uint8_t seconds,
    uint8_t hundredths)
{
    int len = 0;
    bool status = false;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_START_TIME;
    value.tag = BACNET_APPLICATION_TAG_DATETIME;
    datetime_set_date(&value.type.Date_Time.date, year, month, day);
    datetime_set_time(
        &value.type.Date_Time.time, hour, minute, seconds, hundredths);
    wp_data.application_data_len = bacapp_encode_known_property(
        &wp_data.application_data[0], &value, wp_data.object_type,
        wp_data.object_property);
    zassert_true(wp_data.application_data_len > 0, NULL);
    wp_data.application_data_len += len;
    status = Load_Control_Write_Property(&wp_data);
    zassert_true(status, NULL);
}

/**
 * Test object for the Load Control object manipulation
 */
struct object_data {
    bool Relinquished[BACNET_MAX_PRIORITY];
    float Priority_Array[BACNET_MAX_PRIORITY];
    float Relinquish_Default;
} Test_Object_Data;

/**
 * @brief For a given object instance-number, determines the present-value
 * @param  object_instance - object-instance number of the object
 * @return  present-value of the object
 */
static float Test_Present_Value(void)
{
    float value;
    uint8_t priority;

    value = Test_Object_Data.Relinquish_Default;
    for (priority = 0; priority < BACNET_MAX_PRIORITY; priority++) {
        if (!Test_Object_Data.Relinquished[priority]) {
            value = Test_Object_Data.Priority_Array[priority];
            break;
        }
    }

    return value;
}

/**
 * @brief For a given object instance-number, determines the priority
 * @param  object_instance - object-instance number of the object
 * @return  active priority 1..16, or 0 if no priority is active
 */
static unsigned Test_Present_Value_Priority(void)
{
    unsigned p = 0; /* loop counter */
    unsigned priority = 0; /* return value */

    for (p = 0; p < BACNET_MAX_PRIORITY; p++) {
        if (!Test_Object_Data.Relinquished[p]) {
            priority = p + 1;
            break;
        }
    }

    return priority;
}

/**
 * @brief For a given object instance-number, sets the present-value
 * @param  object_instance - object-instance number of the object
 * @param  value - floating point analog value
 * @param  priority - priority-array index value 1..16
 * @return  true if values are within range and present-value is set.
 */
static bool Test_Present_Value_Priority_Set(float value, unsigned priority)
{
    bool status = false;

    if ((priority >= 1) && (priority <= BACNET_MAX_PRIORITY)) {
        Test_Object_Data.Relinquished[priority - 1] = false;
        Test_Object_Data.Priority_Array[priority - 1] = value;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, relinquishes the present-value
 * @param  object_instance - object-instance number of the object
 * @param  priority - priority-array index value 1..16
 * @return  true if values are within range and present-value is relinquished.
 */
static bool Test_Present_Value_Priority_Relinquish(unsigned priority)
{
    bool status = false;

    if ((priority >= 1) && (priority <= BACNET_MAX_PRIORITY)) {
        Test_Object_Data.Relinquished[priority - 1] = true;
        Test_Object_Data.Priority_Array[priority - 1] = 0.0;
        status = true;
    }

    return status;
}

static BACNET_OBJECT_PROPERTY_REFERENCE test_object_property_reference;

static void test_load_control_manipulated_object_read(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID property_id,
    uint8_t *priority,
    float *value)
{
    zassert_equal(
        test_object_property_reference.object_identifier.type, object_type,
        NULL);
    zassert_equal(
        test_object_property_reference.object_identifier.instance,
        object_instance, NULL);
    zassert_equal(
        test_object_property_reference.property_identifier, property_id, NULL);
    if (priority) {
        *priority = Test_Present_Value_Priority();
    }
    if (value) {
        *value = Test_Present_Value();
    }
}

/**
 * @brief Callback for manipulated object controlled value write
 * @param  object_type - object type of the manipulated object
 * @param  object_instance - object-instance number of the object
 * @param  property_id - property identifier of the manipulated object
 * @param  priority - priority of the write
 * @param  value - value of the write
 */
static void test_load_control_manipulated_object_write(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID property_id,
    uint8_t priority,
    float value)
{
    zassert_equal(
        test_object_property_reference.object_identifier.type, object_type,
        NULL);
    zassert_equal(
        test_object_property_reference.object_identifier.instance,
        object_instance, NULL);
    zassert_equal(
        test_object_property_reference.property_identifier, property_id, NULL);
    Test_Present_Value_Priority_Set(value, priority);
}

/**
 * @brief Callback for manipulated object controlled value relinquish
 * @param  object_type - object type of the manipulated object
 * @param  object_instance - object-instance number of the object
 * @param  property_id - property identifier of the manipulated object
 * @param  priority - priority of the relinquish
 */
static void test_load_control_manipulated_object_relinquish(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID property_id,
    uint8_t priority)
{
    zassert_equal(
        test_object_property_reference.object_identifier.type, object_type,
        NULL);
    zassert_equal(
        test_object_property_reference.object_identifier.instance,
        object_instance, NULL);
    zassert_equal(
        test_object_property_reference.property_identifier, property_id, NULL);
    Test_Present_Value_Priority_Relinquish(priority);
}

static void test_setup(uint32_t object_instance)
{
    uint32_t test_object_instance = 0;
    unsigned priority = 0;

    Load_Control_Init();
    test_object_instance = Load_Control_Create(object_instance);
    zassert_equal(test_object_instance, object_instance, NULL);
    test_object_instance = Load_Control_Index_To_Instance(0);
    zassert_equal(test_object_instance, object_instance, NULL);
    /* manipulated object */
    test_object_property_reference.object_identifier.type =
        OBJECT_ANALOG_OUTPUT;
    test_object_property_reference.object_identifier.instance = 1;
    test_object_property_reference.property_identifier = PROP_PRESENT_VALUE;
    Load_Control_Manipulated_Variable_Reference_Set(
        object_instance, &test_object_property_reference);
    Load_Control_Manipulated_Object_Write_Callback_Set(
        object_instance, test_load_control_manipulated_object_write);
    Load_Control_Manipulated_Object_Relinquish_Callback_Set(
        object_instance, test_load_control_manipulated_object_relinquish);
    Load_Control_Manipulated_Object_Read_Callback_Set(
        object_instance, test_load_control_manipulated_object_read);
    /* target object */
    for (priority = 1; priority <= BACNET_MAX_PRIORITY; priority++) {
        Test_Present_Value_Priority_Relinquish(priority);
    }
    Test_Present_Value_Priority_Set(0.0f, 16);
    Load_Control_Priority_For_Writing_Set(object_instance, 4);
}

static void test_teardown(uint32_t object_instance)
{
    bool status = false;

    status = Load_Control_Delete(object_instance);
    zassert_true(status, NULL);
    Load_Control_Cleanup();
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, testLoadControlStateMachine)
#else
static void testLoadControlStateMachine(void)
#endif
{
    unsigned j = 0, priority = 0;
    float level = 0;
    unsigned count = 0;
    BACNET_DATE_TIME bdatetime = { 0 };
    uint32_t object_instance = 1234;
    BACNET_OBJECT_PROPERTY_REFERENCE object_property_reference;
    bool status = false;
    BACNET_SHED_LEVEL shed_level = { 0 };
    BACNET_SHED_STATE shed_state = BACNET_SHED_INACTIVE;
    uint32_t update_interval = 0;

    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    Load_Control_Manipulated_Variable_Reference(
        object_instance, &object_property_reference);
    zassert_equal(
        object_property_reference.object_identifier.type,
        test_object_property_reference.object_identifier.type, NULL);
    zassert_equal(
        object_property_reference.object_identifier.instance,
        test_object_property_reference.object_identifier.instance, NULL);
    zassert_equal(
        object_property_reference.property_identifier,
        test_object_property_reference.property_identifier, NULL);
    update_interval = Load_Control_Update_Interval(object_instance);
    zassert_true(update_interval > 0, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    /* validate the state does not change - without any triggers */
    for (j = 0; j < 20; j++) {
        Load_Control_Timer(object_instance, 1);
        count = Load_Control_Count();
        zassert_equal(count, 1, NULL);
        zassert_equal(
            Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
            NULL);
    }
    /* BACNET_SHED_REQUEST_PENDING */
    /* CancelShed - Start time has wildcards */
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 60);
    Load_Control_WriteProperty_Start_Time_Wildcards(object_instance);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    test_teardown(object_instance);

    /* CancelShed - Requested_Shed_Level equal to default value */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 0.0f);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    test_teardown(object_instance);

    /* CancelShed - Non-default values, but Start time is passed */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 28, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    test_teardown(object_instance);

    /* ReconfigurePending - new write received while pending */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 2.0f);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 6);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_WriteProperty_Duty_Window(object_instance, 60);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 1);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    test_teardown(object_instance);

    /* CannotMeetShed -> FinishedUnsuccessfulShed */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 120);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    /* set to value that cannot meet the shed level immediately */
    Test_Present_Value_Priority_Set(100.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    /* FinishedUnsuccessfulShed */
    datetime_set_values(&bdatetime, 2007, 2, 27, 23, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    test_teardown(object_instance);

    /* CannotMeetShed -> UnsuccessfulShedReconfigured */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 120);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    /* not able to meet the shed level immediately */
    Test_Present_Value_Priority_Set(100.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    /* FinishedUnsuccessfulShed */
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 16, 0, 0, 0);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 1, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    /* CanNowComplyWithShed */
    Test_Present_Value_Priority_Set(100.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 2, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_COMPLIANT,
        NULL);
    level = Test_Present_Value();
    zassert_true(
        islessgreater(100.0f, level), "Present Value = %f", (double)level);
    priority = Test_Present_Value_Priority();
    zassert_equal(
        Load_Control_Priority_For_Writing(object_instance), priority, NULL);
    /* FinishedSuccessfulShed */
    datetime_set_values(&bdatetime, 2007, 2, 27, 23, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    level = Test_Present_Value();
    zassert_false(
        islessgreater(100.0f, level), "Present Value = %f", (double)level);
    priority = Test_Present_Value_Priority();
    zassert_equal(16, priority, NULL);
    test_teardown(object_instance);
    /* SHED TYPE PERCENT - default value 100% */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    shed_level.type = BACNET_SHED_TYPE_PERCENT;
    shed_level.value.percent = 100;
    status =
        Load_Control_Requested_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_INACTIVE, NULL);
    test_teardown(object_instance);

    /* SHED TYPE PERCENT - 20% */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_PERCENT, 20.0f);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_REQUEST_PENDING, NULL);
    /* configure for non-compliance */
    Test_Present_Value_Priority_Set(100.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 2, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_NON_COMPLIANT, NULL);
    /* configure for compliance */
    priority = Load_Control_Priority_For_Writing(object_instance);
    Test_Present_Value_Priority_Set(20.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 3, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_COMPLIANT, NULL);
    test_teardown(object_instance);

    /* SHED TYPE AMOUNT - default value 0.0 watts */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_AMOUNT, 0.0f);
    status =
        Load_Control_Requested_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_REQUEST_PENDING, NULL);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_INACTIVE, NULL);
    test_teardown(object_instance);
    /* SHED TYPE PERCENT - 10.0 watts */
    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    status = Load_Control_Full_Duty_Baseline_Set(object_instance, 100.0f);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    shed_level.type = BACNET_SHED_TYPE_AMOUNT;
    shed_level.value.amount = 10.0f;
    status =
        Load_Control_Requested_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_REQUEST_PENDING, NULL);
    /* configure for non-compliance */
    priority = Load_Control_Priority_For_Writing(object_instance);
    Test_Present_Value_Priority_Set(100.0f, priority);
    zassert_true(status, NULL);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 2, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_NON_COMPLIANT, NULL);
    /* configure for compliance - amount reference full-duty-baseline */
    priority = Load_Control_Priority_For_Writing(object_instance);
    zassert_true(status, NULL);
    Test_Present_Value_Priority_Set(10.0f, priority);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 3, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    shed_state = Load_Control_Present_Value(object_instance);
    zassert_equal(shed_state, BACNET_SHED_COMPLIANT, NULL);
    test_teardown(object_instance);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Read_Write_Property)
#else
static void test_Load_Control_Read_Write_Property(void)
#endif
{
    unsigned count = 0;
    uint32_t object_instance = 123;
    unsigned index;
    bool status = false;
    struct shed_level_data shed_level_entry = { 0 };
    BACNET_SHED_LEVEL shed_level = { 0 };
    BACNET_DATE_TIME bdatetime = { 0 };
    uint32_t duration = 0;
    bool enable = false;
    float wattage = 0.0f;
    const int32_t skip_fail_property_list[] = { -1 };

    test_setup(object_instance);
    status = Load_Control_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    index = Load_Control_Instance_To_Index(object_instance);
    zassert_equal(index, 0, NULL);
    count = Load_Control_Count();
    zassert_true(count == 1, NULL);
    bacnet_object_properties_read_write_test(
        OBJECT_LOAD_CONTROL, object_instance, Load_Control_Property_Lists,
        Load_Control_Read_Property, Load_Control_Write_Property,
        skip_fail_property_list);
    bacnet_object_name_ascii_test(
        object_instance, Load_Control_Name_Set, Load_Control_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        object_instance, Load_Control_Name_Duplicate, Load_Control_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        object_instance, Load_Control_Description_Duplicate,
        Load_Control_Description);
    status = Load_Control_Description_Set(
        object_instance, "load-control-description");
    zassert_true(status, NULL);
    zassert_true(
        strcmp(
            Load_Control_Description(object_instance),
            "load-control-description") == 0,
        NULL);
    status = Load_Control_Description_Set(4194303, "bad-instance");
    zassert_false(status, NULL);
    /* specific property API validation - shed level */
    status =
        Load_Control_Shed_Level_Array(object_instance, 1, &shed_level_entry);
    zassert_true(status, NULL);
    status = Load_Control_Shed_Level_Array_Set(
        object_instance, 1, &shed_level_entry);
    zassert_true(status, NULL);
    status = Load_Control_Shed_Level_Array_Set(4194303, 1, &shed_level_entry);
    zassert_false(status, NULL);
    status = Load_Control_Shed_Level_Array_Set(
        object_instance, 0, &shed_level_entry);
    zassert_false(status, NULL);
    status =
        Load_Control_Shed_Level_Array(object_instance, 0, &shed_level_entry);
    zassert_false(status, NULL);
    status = Load_Control_Shed_Level_Array(4194303, 1, &shed_level_entry);
    zassert_false(status, NULL);
    /* specific property API validation - requested shed level */
    status = Load_Control_Requested_Shed_Level(object_instance, &shed_level);
    zassert_true(status, NULL);
    status =
        Load_Control_Requested_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    status = Load_Control_Requested_Shed_Level_Set(4194303, &shed_level);
    zassert_false(status, NULL);
    status = Load_Control_Requested_Shed_Level(4194303, &shed_level);
    zassert_false(status, NULL);
    /* specific property API validation - expected shed level */
    status = Load_Control_Expected_Shed_Level(object_instance, &shed_level);
    zassert_true(status, NULL);
    status = Load_Control_Expected_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    status = Load_Control_Expected_Shed_Level_Set(4194303, &shed_level);
    zassert_false(status, NULL);
    status = Load_Control_Expected_Shed_Level(4194303, &shed_level);
    zassert_false(status, NULL);
    /* specific property API validation - actual shed level */
    status = Load_Control_Actual_Shed_Level(object_instance, &shed_level);
    zassert_true(status, NULL);
    status = Load_Control_Actual_Shed_Level_Set(object_instance, &shed_level);
    zassert_true(status, NULL);
    status = Load_Control_Actual_Shed_Level_Set(4194303, &shed_level);
    zassert_false(status, NULL);
    status = Load_Control_Actual_Shed_Level(4194303, &shed_level);
    zassert_false(status, NULL);
    /* specific property API validation - start time */
    status = Load_Control_Start_Time(object_instance, &bdatetime);
    zassert_true(status, NULL);
    status = Load_Control_Start_Time_Set(object_instance, &bdatetime);
    zassert_true(status, NULL);
    status = Load_Control_Start_Time_Set(4194303, &bdatetime);
    zassert_false(status, NULL);
    status = Load_Control_Start_Time(4194303, &bdatetime);
    zassert_false(status, NULL);
    /* specific property API validation - shed duration */
    status = Load_Control_Shed_Duration_Set(object_instance, 60);
    zassert_true(status, NULL);
    duration = Load_Control_Shed_Duration(object_instance);
    zassert_equal(duration, 60, NULL);
    status = Load_Control_Shed_Duration_Set(4194303, 60);
    zassert_false(status, NULL);
    duration = Load_Control_Shed_Duration(4194303);
    zassert_true(duration == 0, NULL);
    /* specific property API validation - duty window */
    status = Load_Control_Duty_Window_Set(object_instance, 60);
    zassert_true(status, NULL);
    duration = Load_Control_Duty_Window(object_instance);
    zassert_equal(duration, 60, NULL);
    status = Load_Control_Duty_Window_Set(4194303, 60);
    zassert_false(status, NULL);
    duration = Load_Control_Duty_Window(4194303);
    zassert_true(duration == 0, NULL);
    /* specific property API validation - full duty baseline */
    status = Load_Control_Full_Duty_Baseline_Set(object_instance, 60.0f);
    zassert_true(status, NULL);
    wattage = Load_Control_Full_Duty_Baseline(object_instance);
    zassert_true(is_float_equal(wattage, 60.0f), NULL);
    status = Load_Control_Full_Duty_Baseline_Set(4194303, 60.0f);
    zassert_false(status, NULL);
    wattage = Load_Control_Full_Duty_Baseline(4194303);
    zassert_true(is_float_equal(wattage, 0.0f), NULL);
    /* specific property API validation - enable */
    status = Load_Control_Enable_Set(object_instance, true);
    zassert_true(status, NULL);
    enable = Load_Control_Enable(object_instance);
    zassert_true(enable, NULL);
    status = Load_Control_Enable_Set(4194303, true);
    zassert_false(status, NULL);
    enable = Load_Control_Enable(4194303);
    zassert_false(enable, NULL);
    /* specific property API validation - context */
    Load_Control_Context_Set(
        object_instance, Load_Control_Context_Get(object_instance));

    test_teardown(object_instance);
}

static bool init_wp_data_and_value(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_APPLICATION_DATA_VALUE *value)
{
    bool status = false;
    if ((wp_data != NULL) && (value != NULL)) {
        memset(value, 0, sizeof(*value));
        memset(wp_data, 0, sizeof(*wp_data));

        wp_data->object_type = OBJECT_LOAD_CONTROL;
        wp_data->object_instance = 0;
        wp_data->array_index = BACNET_ARRAY_ALL;
        wp_data->priority = BACNET_NO_PRIORITY;
        wp_data->object_property = PROP_SHED_DURATION;
        value->context_specific = false;
        value->context_tag = 0;
        value->tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
        value->type.Unsigned_Int = 0; /* duration */
        wp_data->application_data_len = bacapp_encode_application_data(
            &wp_data->application_data[0], value);
        zassert_true(wp_data->application_data_len >= 0, NULL);
        zassert_equal(wp_data->error_class, 0, NULL);
        zassert_equal(wp_data->error_code, 0, NULL);

        status = true;
    }

    return status;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_ShedInactive_gets_RcvShedRequests)
#else
static void test_ShedInactive_gets_RcvShedRequests(void)
#endif
{
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };

    /* Verify invalid parameters cause failure */
    zassert_false(Load_Control_Write_Property(NULL), NULL);

    /* Verify invalid parameter value of application_data_len cause failure */
    zassert_true(init_wp_data_and_value(&wp_data, &value), NULL);
    wp_data.application_data_len = -1;
    zassert_false(Load_Control_Write_Property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    /* Verify invalid parameter value of application_data_len cause failure */
    zassert_true(init_wp_data_and_value(&wp_data, &value), NULL);
    wp_data.application_data_len = -1;
    zassert_false(Load_Control_Write_Property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
}

/**
 * @brief Write a Load Control property with application data
 * @param object_instance - object-instance number of the object
 * @param property - property to write
 * @param array_index - array index to write
 * @param apdu - encoded application data
 * @param apdu_len - length of the encoded application data
 * @param error_code - error code when the write fails
 * @return true if the property was written
 */
static bool test_shed_level_write(
    uint32_t object_instance,
    BACNET_PROPERTY_ID property,
    BACNET_ARRAY_INDEX array_index,
    const uint8_t *apdu,
    int apdu_len,
    BACNET_ERROR_CODE *error_code)
{
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status = false;

    wp_data.object_type = OBJECT_LOAD_CONTROL;
    wp_data.object_instance = object_instance;
    wp_data.object_property = property;
    wp_data.array_index = array_index;
    wp_data.priority = BACNET_NO_PRIORITY;
    memcpy(wp_data.application_data, apdu, (size_t)apdu_len);
    wp_data.application_data_len = apdu_len;
    status = Load_Control_Write_Property(&wp_data);
    *error_code = wp_data.error_code;

    return status;
}

/**
 * @brief Read a Load Control property into a buffer
 * @param object_instance - object-instance number of the object
 * @param property - property to read
 * @param apdu - buffer for the encoded application data
 * @param apdu_size - size of the buffer
 * @return length of the encoded application data
 */
static int test_shed_level_read(
    uint32_t object_instance,
    BACNET_PROPERTY_ID property,
    uint8_t *apdu,
    size_t apdu_size)
{
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };

    rpdata.object_type = OBJECT_LOAD_CONTROL;
    rpdata.object_instance = object_instance;
    rpdata.object_property = property;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = (int)apdu_size;

    return Load_Control_Read_Property(&rpdata);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Shed_Level_Write)
#else
static void test_Load_Control_Shed_Level_Write(void)
#endif
{
    uint32_t object_instance = 123;
    const uint32_t levels[] = { 10, 20, 30, 40 };
    const char *descriptions[] = { "low", "medium", "high" };
    uint8_t apdu[MAX_APDU] = { 0 };
    uint8_t backup[MAX_APDU] = { 0 };
    int apdu_len = 0, len = 0, backup_len = 0;
    unsigned i = 0;
    uint32_t level = 0;
    struct shed_level_data entry = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    BACNET_CHARACTER_STRING_BUFFER string_buffer = { 0 };
    char big_description[MAX_CHARACTER_STRING_BYTES];
    BACNET_SHED_LEVEL shed_level = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;
    bool status = false;

    test_setup(object_instance);
    /* Shed_Levels: whole array of Unsigned */
    for (i = 0; i < 3; i++) {
        apdu_len += encode_application_unsigned(&apdu[apdu_len], levels[i]);
    }
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, BACNET_ARRAY_ALL, apdu, apdu_len,
        &error_code);
    zassert_true(status, "error_code=%d", error_code);
    for (i = 0; i < 3; i++) {
        zassert_true(
            Load_Control_Shed_Level(object_instance, 1 + i, &level), NULL);
        zassert_equal(level, levels[i], NULL);
    }
    len = test_shed_level_read(
        object_instance, PROP_SHED_LEVELS, backup, sizeof(backup));
    zassert_equal(len, apdu_len, NULL);
    zassert_mem_equal(backup, apdu, (size_t)apdu_len, NULL);
    backup_len = len;
    /* Shed_Levels: single element */
    len = encode_application_unsigned(apdu, 25);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 2, apdu, len, &error_code);
    zassert_true(status, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 2, &level), NULL);
    zassert_equal(level, 25, NULL);
    /* writing past the end is an error, and does not grow the arrays */
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 4, apdu, len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_ARRAY_INDEX, NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    /* writing the array size grows both arrays */
    len = encode_application_unsigned(apdu, 4);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 0, apdu, len, &error_code);
    zassert_true(status, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    zassert_equal(level, 4, NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 4, &entry), NULL);
    zassert_true(strcmp(entry.Description, "") == 0, NULL);
    len = encode_application_unsigned(apdu, 3);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 0, apdu, len, &error_code);
    zassert_true(status, NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    len = encode_application_unsigned(apdu, 256);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 0, apdu, len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    len = encode_application_unsigned(
        apdu, (BACNET_UNSIGNED_INTEGER)UINT32_MAX + 1);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 1, apdu, len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    len = encode_application_real(apdu, 1.0f);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 1, apdu, len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    /* restore Shed_Levels from the backup into an empty array */
    len = encode_application_unsigned(apdu, 0);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, 0, apdu, len, &error_code);
    zassert_true(status, NULL);
    len = test_shed_level_read(
        object_instance, PROP_SHED_LEVELS, apdu, sizeof(apdu));
    zassert_equal(len, 0, NULL);
    /* writing the entire array resizes it to the number of elements */
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVELS, BACNET_ARRAY_ALL, backup, backup_len,
        &error_code);
    zassert_true(status, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 2, &level), NULL);
    zassert_equal(level, levels[1], NULL);
    /* Requested_Shed_Level is limited by the largest Shed_Levels value */
    value.tag = BACNET_APPLICATION_TAG_SHED_LEVEL;
    bacnet_shed_level_init(
        &value.type.Shed_Level, BACNET_SHED_TYPE_LEVEL, levels[2]);
    len = bacapp_encode_application_data(apdu, &value);
    status = test_shed_level_write(
        object_instance, PROP_REQUESTED_SHED_LEVEL, BACNET_ARRAY_ALL, apdu, len,
        &error_code);
    zassert_true(status, NULL);
    bacnet_shed_level_init(
        &value.type.Shed_Level, BACNET_SHED_TYPE_LEVEL, levels[2] + 1);
    len = bacapp_encode_application_data(apdu, &value);
    status = test_shed_level_write(
        object_instance, PROP_REQUESTED_SHED_LEVEL, BACNET_ARRAY_ALL, apdu, len,
        &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(
        Load_Control_Requested_Shed_Level(object_instance, &shed_level), NULL);
    zassert_equal(shed_level.value.level, levels[2], NULL);
    /* direct decoding rejects the wrong datatype */
    len = encode_application_real(apdu, 1.0f);
    status = test_shed_level_write(
        object_instance, PROP_REQUESTED_SHED_LEVEL, BACNET_ARRAY_ALL, apdu, len,
        &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    status = test_shed_level_write(
        object_instance, PROP_START_TIME, BACNET_ARRAY_ALL, apdu, len,
        &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    status = test_shed_level_write(
        object_instance, PROP_ENABLE, BACNET_ARRAY_ALL, apdu, len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    /* Shed_Level_Descriptions: whole array of CharacterString */
    apdu_len = 0;
    for (i = 0; i < 3; i++) {
        characterstring_init_ansi(&char_string, descriptions[i]);
        apdu_len +=
            encode_application_character_string(&apdu[apdu_len], &char_string);
    }
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, BACNET_ARRAY_ALL, apdu,
        apdu_len, &error_code);
    zassert_true(status, "error_code=%d", error_code);
    backup_len = test_shed_level_read(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, backup, sizeof(backup));
    zassert_equal(backup_len, apdu_len, NULL);
    zassert_mem_equal(backup, apdu, (size_t)apdu_len, NULL);
    for (i = 0; i < 3; i++) {
        zassert_true(
            Load_Control_Shed_Level_Array(object_instance, 1 + i, &entry),
            NULL);
        zassert_true(strcmp(entry.Description, descriptions[i]) == 0, NULL);
    }
    /* Shed_Level_Descriptions: single element, then restore */
    characterstring_init_ansi(&char_string, "changed");
    len = encode_application_character_string(apdu, &char_string);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, 2, apdu, len,
        &error_code);
    zassert_true(status, NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 2, &entry), NULL);
    zassert_true(strcmp(entry.Description, "changed") == 0, NULL);
    len = encode_application_unsigned(apdu, 1);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, 1, apdu, len,
        &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    /* both arrays share one size: restore descriptions into empty arrays */
    len = encode_application_unsigned(apdu, 0);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, 0, apdu, len,
        &error_code);
    zassert_true(status, NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 1, &level), NULL);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, BACNET_ARRAY_ALL, backup,
        backup_len, &error_code);
    zassert_true(status, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 3, &level), NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 2, &entry), NULL);
    zassert_true(strcmp(entry.Description, descriptions[1]) == 0, NULL);
    /* an oversized description is rejected before the arrays are resized */
    memset(big_description, 'A', sizeof(big_description));
    bacnet_character_string_buffer_init(
        &string_buffer, CHARACTER_UTF8, big_description,
        sizeof(big_description));
    string_buffer.buffer_length = sizeof(big_description);
    apdu_len = encode_application_character_string_buffer(apdu, &string_buffer);
    zassert_true(apdu_len > 0, NULL);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, BACNET_ARRAY_ALL, apdu,
        apdu_len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 3, &level), NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 3, &entry), NULL);
    zassert_true(strcmp(entry.Description, descriptions[2]) == 0, NULL);
    /* a control character in a whole-array write is rejected before any
       mutation of descriptions or Shed_Levels */
    apdu_len = 0;
    characterstring_init_ansi(&char_string, "would-overwrite");
    apdu_len +=
        encode_application_character_string(&apdu[apdu_len], &char_string);
    characterstring_init_ansi(&char_string, "bad\ndesc");
    apdu_len +=
        encode_application_character_string(&apdu[apdu_len], &char_string);
    status = test_shed_level_write(
        object_instance, PROP_SHED_LEVEL_DESCRIPTIONS, BACNET_ARRAY_ALL, apdu,
        apdu_len, &error_code);
    zassert_false(status, NULL);
    zassert_equal(error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 3, &level), NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 1, &entry), NULL);
    zassert_true(strcmp(entry.Description, descriptions[0]) == 0, NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 2, &entry), NULL);
    zassert_true(strcmp(entry.Description, descriptions[1]) == 0, NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 3, &entry), NULL);
    zassert_true(strcmp(entry.Description, descriptions[2]) == 0, NULL);
    zassert_true(Load_Control_Shed_Level_Set(object_instance, 1, 5), NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 1, &level), NULL);
    zassert_equal(level, 5, NULL);
    zassert_false(Load_Control_Shed_Level_Set(object_instance, 4, 5), NULL);
    zassert_true(
        Load_Control_Shed_Level_Description_Duplicate(
            object_instance, 1, "duplicate"),
        NULL);
    zassert_true(
        Load_Control_Shed_Level_Array(object_instance, 1, &entry), NULL);
    zassert_true(strcmp(entry.Description, "duplicate") == 0, NULL);
    zassert_false(
        Load_Control_Shed_Level_Description_Duplicate(
            object_instance, 4, "duplicate"),
        NULL);

    test_teardown(object_instance);
}

/**
 * @brief A LEVEL below every Shed_Levels element, or the default level 0,
 *  maps to no shed instead of the first array element
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Shed_Level_Below_Minimum)
#else
static void test_Load_Control_Shed_Level_Below_Minimum(void)
#endif
{
    uint32_t object_instance = 123;
    struct shed_level_data entry = { 0 };
    BACNET_DATE_TIME bdatetime = { 0 };
    bool status = false;

    test_setup(object_instance);
    status = Load_Control_Update_Interval_Set(object_instance, 0);
    zassert_true(status, NULL);
    /* Shed_Levels = {10, 20, 30}; level 10 sheds to 50 percent */
    zassert_true(Load_Control_Shed_Level_Set(object_instance, 1, 10), NULL);
    zassert_true(Load_Control_Shed_Level_Set(object_instance, 2, 20), NULL);
    zassert_true(Load_Control_Shed_Level_Set(object_instance, 3, 30), NULL);
    entry.Value = 50.0f;
    entry.Description = "low";
    zassert_true(
        Load_Control_Shed_Level_Array_Set(object_instance, 1, &entry), NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 5.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 120);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    /* load is at 60: level 5 is below level 10, so no shed is needed */
    Test_Present_Value_Priority_Set(60.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_COMPLIANT,
        NULL);
    zassert_true(is_float_equal(Test_Present_Value(), 60.0f), NULL);
    test_teardown(object_instance);
}

/**
 * @brief Put the output into the SHED_NON_COMPLIANT state with the
 *  object writing to the manipulated property at its Priority_For_Writing
 * @param object_instance - object-instance number of the object
 */
static void test_non_compliant_shed_start(uint32_t object_instance)
{
    BACNET_DATE_TIME bdatetime = { 0 };

    test_setup(object_instance);
    zassert_true(Load_Control_Update_Interval_Set(object_instance, 0), NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 120);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    /* load cannot meet the shed level immediately */
    Test_Present_Value_Priority_Set(100.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_NON_COMPLIANT,
        NULL);
    zassert_equal(
        Test_Present_Value_Priority(),
        Load_Control_Priority_For_Writing(object_instance), NULL);
}

/**
 * @brief Every transition to SHED_INACTIVE stops shedding by relinquishing
 *  the manipulated object property at the Priority_For_Writing
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Shed_Stop_Relinquishes)
#else
static void test_Load_Control_Shed_Stop_Relinquishes(void)
#endif
{
    uint32_t object_instance = 123;
    BACNET_DATE_TIME bdatetime = { 0 };
    uint8_t priority = 0;

    /* CancelShed - Requested_Shed_Level equal to default value */
    test_setup(object_instance);
    priority = Load_Control_Priority_For_Writing(object_instance);
    zassert_true(Load_Control_Update_Interval_Set(object_instance, 0), NULL);
    Test_Present_Value_Priority_Set(50.0f, priority);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 0.0f);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    datetime_set_values(&bdatetime, 2007, 2, 27, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    zassert_equal(Test_Present_Value_Priority(), 16, NULL);
    test_teardown(object_instance);

    /* CancelShed - Start_Time contains wildcards */
    test_setup(object_instance);
    priority = Load_Control_Priority_For_Writing(object_instance);
    zassert_true(Load_Control_Update_Interval_Set(object_instance, 0), NULL);
    Test_Present_Value_Priority_Set(50.0f, priority);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 60);
    Load_Control_WriteProperty_Start_Time_Wildcards(object_instance);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    zassert_equal(Test_Present_Value_Priority(), 16, NULL);
    test_teardown(object_instance);

    /* CancelShed - current time is after Start_Time plus Shed_Duration */
    test_setup(object_instance);
    priority = Load_Control_Priority_For_Writing(object_instance);
    zassert_true(Load_Control_Update_Interval_Set(object_instance, 0), NULL);
    Test_Present_Value_Priority_Set(50.0f, priority);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_LEVEL, 1.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 5);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 28, 15, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    zassert_equal(Test_Present_Value_Priority(), 16, NULL);
    test_teardown(object_instance);

    /* FinishedUnsuccessfulShed */
    test_non_compliant_shed_start(object_instance);
    datetime_set_values(&bdatetime, 2007, 2, 27, 23, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    zassert_equal(Test_Present_Value_Priority(), 16, NULL);
    test_teardown(object_instance);

    /* Enable=FALSE while shedding */
    test_non_compliant_shed_start(object_instance);
    Load_Control_WriteProperty_Enable(object_instance, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_INACTIVE,
        NULL);
    zassert_equal(Test_Present_Value_Priority(), 16, NULL);
    test_teardown(object_instance);
}

/**
 * @brief An AMOUNT request with a zero Full_Duty_Baseline maps to no shed
 *  instead of dividing by zero
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Shed_Amount_Zero_Baseline)
#else
static void test_Load_Control_Shed_Amount_Zero_Baseline(void)
#endif
{
    uint32_t object_instance = 123;
    BACNET_DATE_TIME bdatetime = { 0 };

    test_setup(object_instance);
    zassert_true(Load_Control_Update_Interval_Set(object_instance, 0), NULL);
    zassert_true(
        Load_Control_Full_Duty_Baseline_Set(object_instance, 0.0f), NULL);
    Load_Control_WriteProperty_Enable(object_instance, true);
    Load_Control_WriteProperty_Request_Shed_Level(
        object_instance, BACNET_SHED_TYPE_AMOUNT, 10.0f);
    Load_Control_WriteProperty_Shed_Duration(object_instance, 120);
    Load_Control_WriteProperty_Start_Time(
        object_instance, 2007, 2, 27, 15, 0, 0, 0);
    datetime_set_values(&bdatetime, 2007, 2, 27, 5, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance),
        BACNET_SHED_REQUEST_PENDING, NULL);
    Test_Present_Value_Priority_Set(60.0f, 16);
    datetime_set_values(&bdatetime, 2007, 2, 27, 16, 0, 0, 0);
    datetime_timesync(&bdatetime.date, &bdatetime.time, false);
    Load_Control_Timer(object_instance, 1);
    zassert_equal(
        Load_Control_Present_Value(object_instance), BACNET_SHED_COMPLIANT,
        NULL);
    zassert_true(is_float_equal(Test_Present_Value(), 60.0f), NULL);
    test_teardown(object_instance);
}

/**
 * @brief The array setter only appends the next element, so the
 *  array keys stay contiguous from 1 to N
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lc_tests, test_Load_Control_Shed_Level_Array_Set_Contiguous)
#else
static void test_Load_Control_Shed_Level_Array_Set_Contiguous(void)
#endif
{
    uint32_t object_instance = 123;
    struct shed_level_data entry = { 100.0f, "new" };
    uint32_t level = 0;

    test_setup(object_instance);
    /* default arrays have 3 elements */
    zassert_false(
        Load_Control_Shed_Level_Array_Set(object_instance, 5, &entry), NULL);
    zassert_false(Load_Control_Shed_Level(object_instance, 5, &level), NULL);
    zassert_true(
        Load_Control_Shed_Level_Array_Set(object_instance, 4, &entry), NULL);
    zassert_true(Load_Control_Shed_Level(object_instance, 4, &level), NULL);
    zassert_equal(level, 4, NULL);
    test_teardown(object_instance);
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(lc_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        lc_tests, ztest_unit_test(test_Load_Control_Read_Write_Property),
        ztest_unit_test(testLoadControlStateMachine),
        ztest_unit_test(test_ShedInactive_gets_RcvShedRequests),
        ztest_unit_test(test_Load_Control_Shed_Level_Write),
        ztest_unit_test(test_Load_Control_Shed_Level_Below_Minimum),
        ztest_unit_test(test_Load_Control_Shed_Amount_Zero_Baseline),
        ztest_unit_test(test_Load_Control_Shed_Stop_Relinquishes),
        ztest_unit_test(test_Load_Control_Shed_Level_Array_Set_Contiguous));

    ztest_run_test_suite(lc_tests);
}
#endif
