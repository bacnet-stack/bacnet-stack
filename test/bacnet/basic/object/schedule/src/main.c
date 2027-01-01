/**
 * @file
 * @brief Unit test for object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date July 2023
 *
 * @copyright SPDX-License-Identifier: MIT
 */

#include <zephyr/ztest.h>
#include <string.h>
#include <bacnet/bacstr.h>
#include <bacnet/bacdcode.h>
#include <bacnet/basic/object/schedule.h>
#include <bacnet/basic/object/device.h>
#include <property_test.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testSchedule)
#else
static void testSchedule(void)
#endif
{
    unsigned count = 0;
    uint32_t object_instance = 0;
    const int32_t skip_fail_property_list[] = { -1 };
    BACNET_DAILY_SCHEDULE_ENTRY
    entries[BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX] = { 0 };
    BACNET_DAILY_SCHEDULE_ENTRY
    test_entries[BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX] = { 0 };
    size_t test_count = 0;
    BACNET_TIME_VALUE single_tv = { 0 };
    BACNET_SPECIAL_EVENT_ENTRY special_event = { 0 },
                               test_special_event = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE object_property_reference = { 0 },
                                            test_object_property_reference = {
                                                0
                                            };
    BACNET_DATE start_date = { 2023, 1, 1, 0 }, test_start_date = { 0 };
    BACNET_DATE end_date = { 2023, 12, 31, 0 }, test_end_date = { 0 };
    BACNET_DATE partial_wildcard_date = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_DATE_RANGE date_range = { 0 };
    BACNET_TIME time_of_day = { 0 };
    BACNET_CHARACTER_STRING object_name = { 0 };
    size_t tv = 0, day = 0, i = 0;
    int diff;
    bool status = false;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    count = Schedule_Count();
    zassert_true(count > 0, NULL);
    status = Schedule_Valid_Instance(object_instance);
    zassert_true(status, NULL);
    /* creating the same instance again shall not fail or duplicate it */
    zassert_equal(Schedule_Create(object_instance), object_instance, NULL);
    zassert_equal(Schedule_Count(), count, NULL);

    /* fill the weekly schedule with some data */
    for (day = 0; day < BACNET_WEEKLY_SCHEDULE_SIZE; day++) {
        for (tv = 0; tv < BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX; tv++) {
            datetime_set_time(&entries[tv].Time_Value.Time, tv % 24, 0, 0, 0);
            entries[tv].Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
            entries[tv].Time_Value.Value.type.Real = 1.0f + tv;
            entries[tv].next = (tv + 1 < BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX)
                ? &entries[tv + 1]
                : NULL;
        }
        status =
            Schedule_Weekly_Schedule_Set(object_instance, day, &entries[0]);
        zassert_true(status, NULL);
        zassert_equal(
            Schedule_Weekly_Schedule_Time_Value_Count(object_instance, day),
            BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX, NULL);
        test_count = 0;
        status = Schedule_Weekly_Schedule(
            object_instance, day, test_entries,
            sizeof(test_entries) / sizeof(test_entries[0]), &test_count);
        zassert_true(status, NULL);
        zassert_equal(test_count, BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX, NULL);
        status = bacnet_dailyschedule_list_same(&entries[0], &test_entries[0]);
        zassert_true(status, NULL);
    }
    /* out of range day is rejected */
    status = Schedule_Weekly_Schedule(
        object_instance, BACNET_WEEKLY_SCHEDULE_SIZE, test_entries,
        sizeof(test_entries) / sizeof(test_entries[0]), &test_count);
    zassert_false(status, NULL);
    /* single Time-Value accessors */
    Schedule_Weekly_Schedule_Time_Value_Delete_All(object_instance, 0);
    zassert_equal(
        Schedule_Weekly_Schedule_Time_Value_Count(object_instance, 0), 0, NULL);
    single_tv.Value.tag = BACNET_APPLICATION_TAG_REAL;
    single_tv.Value.type.Real = 42.0f;
    datetime_set_time(&single_tv.Time, 1, 0, 0, 0);
    status = Schedule_Weekly_Schedule_Time_Value_Set(
        object_instance, 0, 0, &single_tv);
    zassert_true(status, NULL);
    zassert_equal(
        Schedule_Weekly_Schedule_Time_Value_Count(object_instance, 0), 1, NULL);
    status =
        Schedule_Weekly_Schedule_Time_Value(object_instance, 0, 0, &single_tv);
    zassert_true(status, NULL);
    zassert_within(single_tv.Value.type.Real, 42.0f, 0.001f, NULL);
    /* DoS guard: cannot exceed the per-day maximum Time-Values */
    for (tv = 0; tv < BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX; tv++) {
        Schedule_Weekly_Schedule_Time_Value_Set(
            object_instance, 0, tv, &single_tv);
    }
    status = Schedule_Weekly_Schedule_Time_Value_Set(
        object_instance, 0, BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX, &single_tv);
    zassert_false(status, NULL);

    for (i = 0; i < BACNET_EXCEPTION_SCHEDULE_SIZE; i++) {
        special_event.periodTag = BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY;
        for (tv = 0; tv < BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX; tv++) {
            datetime_set_time(&entries[tv].Time_Value.Time, tv % 24, 0, 0, 0);
            entries[tv].Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
            entries[tv].Time_Value.Value.type.Real = 1.0f + tv;
            entries[tv].next = (tv + 1 < BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX)
                ? &entries[tv + 1]
                : NULL;
        }
        special_event.timeValues = &entries[0];
        special_event.priority = i % (BACNET_MAX_PRIORITY + 1);
        status =
            Schedule_Exception_Schedule_Set(object_instance, i, &special_event);
        zassert_true(status, NULL);
        test_count = 0;
        status = Schedule_Exception_Schedule(
            object_instance, i, &test_special_event, test_entries,
            sizeof(test_entries) / sizeof(test_entries[0]), &test_count);
        zassert_true(status, NULL);
        zassert_equal(test_count, BACNET_SCHEDULE_DAILY_TIME_VALUES_MAX, NULL);
        status = bacnet_special_event_entry_same(
            &special_event, &test_special_event);
        zassert_true(status, NULL);
    }
    zassert_equal(
        Schedule_Exception_Schedule_Count(object_instance),
        BACNET_EXCEPTION_SCHEDULE_SIZE, NULL);
    /* DoS guard: cannot exceed the maximum Exception_Schedule entries */
    status = Schedule_Exception_Schedule_Add(object_instance, &special_event);
    zassert_false(status, NULL);
    status = Schedule_Exception_Schedule_Delete_All(object_instance);
    zassert_true(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 0, NULL);

    /* fill the object property reference with some data */
    for (i = 0; i <
         Schedule_List_Of_Object_Property_References_Capacity(object_instance);
         i++) {
        object_property_reference.objectIdentifier.type = OBJECT_ANALOG_VALUE;
        object_property_reference.objectIdentifier.instance = i + 1;
        object_property_reference.propertyIdentifier = PROP_PRESENT_VALUE;
        object_property_reference.arrayIndex = BACNET_ARRAY_ALL;
        status = Schedule_List_Of_Object_Property_References_Set(
            object_instance, i, &object_property_reference);
        zassert_true(status, NULL);
        status = Schedule_List_Of_Object_Property_References(
            object_instance, i, &test_object_property_reference);
        zassert_true(status, NULL);
        status = bacnet_device_object_property_reference_same(
            &object_property_reference, &test_object_property_reference);
        zassert_true(status, NULL);
    }
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance),
        BACNET_SCHEDULE_OBJ_PROP_REF_SIZE, NULL);
    /* DoS guard: cannot exceed the maximum list capacity */
    object_property_reference.objectIdentifier.instance =
        BACNET_SCHEDULE_OBJ_PROP_REF_SIZE + 1;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &object_property_reference);
    zassert_false(status, NULL);
    status =
        Schedule_List_Of_Object_Property_References_Delete_All(object_instance);
    zassert_true(status, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    bacnet_object_name_ascii_test(
        object_instance, Schedule_Name_Set, Schedule_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        object_instance, Schedule_Name_Duplicate, Schedule_Name_ASCII);
    bacnet_object_name_ascii_duplicate_test(
        object_instance, Schedule_Description_Duplicate, Schedule_Description);
    /* regression: Schedule_Object_Name() must populate its output
     * parameter unconditionally, rather than reading it before it is
     * written. Pre-load the output with a non-UTF-8 encoding/content
     * that prior garbage stack memory could plausibly hold, so a
     * reintroduced read-before-write is caught deterministically
     * instead of depending on whatever happened to be on the stack. */
    status = Schedule_Name_Set(object_instance, "regression-name");
    zassert_true(status, NULL);
    status = characterstring_init(
        &object_name, CHARACTER_ISO8859, "\xff\xff\xff\xff", 4);
    zassert_true(status, NULL);
    status = Schedule_Object_Name(object_instance, &object_name);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(characterstring_value_const(&object_name), "regression-name"), 0,
        NULL);
    status =
        Schedule_Effective_Period_Set(object_instance, &start_date, &end_date);
    zassert_true(status, NULL);
    status = Schedule_Effective_Period(
        object_instance, &test_start_date, &test_end_date);
    zassert_true(status, NULL);
    diff = datetime_compare_date(&start_date, &test_start_date);
    zassert_equal(diff, 0, NULL);
    diff = datetime_compare_date(&end_date, &test_end_date);
    zassert_equal(diff, 0, NULL);
    status = Schedule_In_Effective_Period(object_instance, &start_date);
    zassert_true(status, NULL);
    status = Schedule_In_Effective_Period(object_instance, &end_date);
    zassert_true(status, NULL);
    /* a partial wildcard (year wildcarded, month/day specified) is not a
     * valid Effective_Period date per the BACnet addenda clarification,
     * and the previously configured range shall be left unchanged */
    partial_wildcard_date = end_date;
    datetime_wildcard_year_set(&partial_wildcard_date);
    status = Schedule_Effective_Period_Set(
        object_instance, &start_date, &partial_wildcard_date);
    zassert_false(status, NULL);
    status = Schedule_Effective_Period_Set(
        object_instance, &partial_wildcard_date, &end_date);
    zassert_false(status, NULL);
    status = Schedule_Effective_Period(
        object_instance, &test_start_date, &test_end_date);
    zassert_true(status, NULL);
    diff = datetime_compare_date(&start_date, &test_start_date);
    zassert_equal(diff, 0, NULL);
    diff = datetime_compare_date(&end_date, &test_end_date);
    zassert_equal(diff, 0, NULL);
    /* general purpose test */
    bacnet_object_properties_read_write_test(
        OBJECT_SCHEDULE, object_instance, Schedule_Property_Lists,
        Schedule_Read_Property, Schedule_Write_Property,
        skip_fail_property_list);
    /* PROP_EFFECTIVE_PERIOD write with a partial-wildcard date is rejected
     * with an error, and the stored range is left unchanged */
    date_range.startdate = start_date;
    date_range.enddate = end_date;
    datetime_wildcard_year_set(&date_range.enddate);
    wp_data.object_type = OBJECT_SCHEDULE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_EFFECTIVE_PERIOD;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    wp_data.application_data_len =
        bacnet_daterange_encode(wp_data.application_data, &date_range);
    zassert_true(wp_data.application_data_len > 0, NULL);
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    status = Schedule_Effective_Period(
        object_instance, &test_start_date, &test_end_date);
    zassert_true(status, NULL);
    diff = datetime_compare_date(&start_date, &test_start_date);
    zassert_equal(diff, 0, NULL);
    diff = datetime_compare_date(&end_date, &test_end_date);
    zassert_equal(diff, 0, NULL);

    {
        uint8_t apdu[64] = { 0 };
        BACNET_READ_PROPERTY_DATA rpdata = { 0 };
        BACNET_APPLICATION_DATA_VALUE value = { 0 };
        BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
        const BACNET_PRIMITIVE_DATA_VALUE primitive_values[] = {
            { .tag = BACNET_APPLICATION_TAG_NULL },
            { .tag = BACNET_APPLICATION_TAG_BOOLEAN, .type.Boolean = true },
            {
                .tag = BACNET_APPLICATION_TAG_UNSIGNED_INT,
                .type.Unsigned_Int = 42,
            },
#if BACNET_USE_SIGNED
            {
                .tag = BACNET_APPLICATION_TAG_SIGNED_INT,
                .type.Signed_Int = -42,
            },
#endif
            {
                .tag = BACNET_APPLICATION_TAG_REAL,
                .type.Real = 30.5f,
            },
#if BACNET_USE_DOUBLE
            {
                .tag = BACNET_APPLICATION_TAG_DOUBLE,
                .type.Double = 30.5,
            },
#endif
            {
                .tag = BACNET_APPLICATION_TAG_ENUMERATED,
                .type.Enumerated = 7,
            },
        };
        BACNET_PRIMITIVE_DATA_VALUE expected_value = { 0 };
        BACNET_PRIMITIVE_DATA_VALUE actual_value = { 0 };
        int len;
        size_t primitive_index;

        Schedule_Out_Of_Service_Set(object_instance, true);
        for (primitive_index = 0; primitive_index <
             (sizeof(primitive_values) / sizeof(primitive_values[0]));
             primitive_index++) {
            expected_value = primitive_values[primitive_index];
            wp_data.object_type = OBJECT_SCHEDULE;
            wp_data.object_instance = object_instance;
            wp_data.object_property = PROP_PRESENT_VALUE;
            wp_data.array_index = BACNET_ARRAY_ALL;
            wp_data.error_code = ERROR_CODE_SUCCESS;
            wp_data.application_data_len = bacnet_primitive_value_encode(
                wp_data.application_data, &expected_value);
            zassert_true(wp_data.application_data_len > 0, NULL);
            status = Schedule_Write_Property(&wp_data);
            zassert_true(status, NULL);
            zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);

            rpdata.object_type = OBJECT_SCHEDULE;
            rpdata.object_instance = object_instance;
            rpdata.object_property = PROP_PRESENT_VALUE;
            rpdata.array_index = BACNET_ARRAY_ALL;
            rpdata.application_data = apdu;
            rpdata.application_data_len = sizeof(apdu);
            len = Schedule_Read_Property(&rpdata);
            zassert_true(len > 0, NULL);
            len = bacnet_primitive_value_decode(
                apdu, (uint32_t)len, &actual_value);
            zassert_true(len > 0, NULL);
            zassert_true(
                bacnet_primitive_value_same(&expected_value, &actual_value),
                NULL);
        }

        for (primitive_index = 0; primitive_index <
             (sizeof(primitive_values) / sizeof(primitive_values[0]));
             primitive_index++) {
            expected_value = primitive_values[primitive_index];
            wp_data.object_type = OBJECT_SCHEDULE;
            wp_data.object_instance = object_instance;
            wp_data.object_property = PROP_SCHEDULE_DEFAULT;
            wp_data.array_index = BACNET_ARRAY_ALL;
            wp_data.error_code = ERROR_CODE_SUCCESS;
            wp_data.application_data_len = bacnet_primitive_value_encode(
                wp_data.application_data, &expected_value);
            zassert_true(wp_data.application_data_len > 0, NULL);
            status = Schedule_Write_Property(&wp_data);
            zassert_true(status, NULL);
            zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);

            rpdata.object_type = OBJECT_SCHEDULE;
            rpdata.object_instance = object_instance;
            rpdata.object_property = PROP_SCHEDULE_DEFAULT;
            rpdata.array_index = BACNET_ARRAY_ALL;
            rpdata.application_data = apdu;
            rpdata.application_data_len = sizeof(apdu);
            len = Schedule_Read_Property(&rpdata);
            zassert_true(len > 0, NULL);
            len = bacnet_primitive_value_decode(
                apdu, (uint32_t)len, &actual_value);
            zassert_true(len > 0, NULL);
            zassert_true(
                bacnet_primitive_value_same(&expected_value, &actual_value),
                NULL);
        }

        Schedule_Out_Of_Service_Set(object_instance, false);
        zassert_false(Schedule_Out_Of_Service(object_instance), NULL);

        wp_data.object_type = OBJECT_SCHEDULE;
        wp_data.object_instance = object_instance;
        wp_data.object_property = PROP_SCHEDULE_DEFAULT;
        wp_data.array_index = BACNET_ARRAY_ALL;
        wp_data.error_code = ERROR_CODE_SUCCESS;
        wp_data.application_data_len =
            encode_application_real(wp_data.application_data, 30.5f);
        status = Schedule_Write_Property(&wp_data);
        zassert_true(status, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);

        rpdata.object_type = OBJECT_SCHEDULE;
        rpdata.object_instance = object_instance;
        rpdata.object_property = PROP_SCHEDULE_DEFAULT;
        rpdata.array_index = BACNET_ARRAY_ALL;
        rpdata.application_data = apdu;
        rpdata.application_data_len = sizeof(apdu);
        len = Schedule_Read_Property(&rpdata);
        zassert_true(len > 0, NULL);
        len = bacapp_decode_application_data(apdu, (uint32_t)len, &value);
        zassert_true(len > 0, NULL);
        zassert_equal(value.tag, BACNET_APPLICATION_TAG_REAL, NULL);
        zassert_within(value.type.Real, 30.5f, 0.001f, NULL);
    }

    Schedule_Recalculate_PV(
        object_instance, BACNET_WEEKDAY_SUNDAY, &time_of_day);
    /* targeted tests for invalid instance, invalid day of week, and NULL
       pointer */
    Schedule_Recalculate_PV(
        BACNET_MAX_INSTANCE, BACNET_WEEKDAY_SUNDAY, &time_of_day);
    Schedule_Recalculate_PV(object_instance, 0, &time_of_day);
    Schedule_Recalculate_PV(object_instance, 8, &time_of_day);
    Schedule_Recalculate_PV(object_instance, BACNET_WEEKDAY_SUNDAY, NULL);
    Schedule_Timer(BACNET_MAX_INSTANCE, 0);
    Schedule_Timer(object_instance, 0);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
    zassert_equal(Schedule_Count(), count - 1, NULL);
    status = Schedule_Valid_Instance(object_instance);
    zassert_false(status, NULL);
    /* deleting an already deleted instance is a no-op */
    status = Schedule_Delete(object_instance);
    zassert_false(status, NULL);
}

#if BACNET_EXCEPTION_SCHEDULE_SIZE
/* stub used to resolve a CalendarReference Exception_Schedule period,
 * always reporting the referenced Calendar as "in effect" */
static int testSchedule_Read_Property_Stub(BACNET_READ_PROPERTY_DATA *rp_data)
{
    return encode_application_boolean(rp_data->application_data, true);
}

/* reads back PROP_PRESENT_VALUE as a Real for the real-valued Present_Value
 * tests below. For this object, Present_Value and Schedule_Default are
 * BACNET_PRIMITIVE_DATA_VALUE values, so any single test must keep the
 * default and matching Time_Value entries in the same primitive type. */
static float testSchedule_Present_Value_Real(uint32_t object_instance)
{
    uint8_t apdu[64] = { 0 };
    BACNET_READ_PROPERTY_DATA rpdata = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    int len;

    rpdata.object_type = OBJECT_SCHEDULE;
    rpdata.object_instance = object_instance;
    rpdata.object_property = PROP_PRESENT_VALUE;
    rpdata.array_index = BACNET_ARRAY_ALL;
    rpdata.application_data = apdu;
    rpdata.application_data_len = sizeof(apdu);
    len = Schedule_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, (uint32_t)len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_REAL, NULL);

    return value.type.Real;
}

static void testSchedule_Set_Default_Real(uint32_t object_instance, float value)
{
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status;

    wp_data.object_type = OBJECT_SCHEDULE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_SCHEDULE_DEFAULT;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    wp_data.application_data_len =
        encode_application_real(wp_data.application_data, value);
    status = Schedule_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    /* Schedule_Write_Property() does not recalculate Present_Value
     * itself; force the recalculation here as a poller would */
    Schedule_Timer(object_instance, 0);
}

/* stub used to capture WriteProperty requests issued to
 * List_Of_Object_Property_References members */
static unsigned testSchedule_Write_Property_Call_Count;
static BACNET_WRITE_PROPERTY_DATA testSchedule_Write_Property_Last_Data;

static bool
testSchedule_Write_Property_Stub(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    testSchedule_Write_Property_Call_Count++;
    testSchedule_Write_Property_Last_Data = *wp_data;

    return true;
}

static unsigned testSchedule_Queue_Write_Call_Count;

static bool testSchedule_Queue_Write_Reject(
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
    (void)error_class;
    (void)error_code;
    testSchedule_Queue_Write_Call_Count++;
    if (executed) {
        *executed = false;
    }

    return false;
}

static uint32_t testSchedule_Queue_Reentrant_Instance;
static float testSchedule_Queue_Reentrant_Value[2];

/* the first member write changes the Present_Value of the Schedule */
static bool testSchedule_Queue_Write_Reentrant(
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

    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)priority;
    (void)array_index;
    (void)error_class;
    (void)error_code;
    if (testSchedule_Queue_Write_Call_Count < 2) {
        (void)bacnet_real_application_decode(
            application_data, application_data_len,
            &testSchedule_Queue_Reentrant_Value
                [testSchedule_Queue_Write_Call_Count]);
    }
    testSchedule_Queue_Write_Call_Count++;
    if (testSchedule_Queue_Write_Call_Count == 1) {
        wp_data.object_type = OBJECT_SCHEDULE;
        wp_data.object_instance = testSchedule_Queue_Reentrant_Instance;
        wp_data.object_property = PROP_PRESENT_VALUE;
        wp_data.array_index = BACNET_ARRAY_ALL;
        wp_data.application_data_len =
            encode_application_real(wp_data.application_data, 30.0f);
        zassert_true(Schedule_Write_Property(&wp_data), NULL);
    }
    if (executed) {
        *executed = true;
    }

    return true;
}
#endif

/**
 * @brief Test Present_Value calculation with Exception_Schedule in effect
 *  per 135-2024 12.24.4: priority ordering, index tie-break, Null
 *  value fallthrough, and CalendarReference resolution
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleCalendarPresentValueUpdate)
#else
static void testScheduleCalendarPresentValueUpdate(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DAILY_SCHEDULE_ENTRY exception_entry = { 0 };
    BACNET_SPECIAL_EVENT_ENTRY special_event = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);
    datetime_set_time(&test_time, 9, 0, 0, 0);
    /* Weekly_Schedule: Saturday 08:00 -> 10.0 */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);

    /* no Exception_Schedule entries yet: weekly value wins */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* index 0: priority 5, matches test_date, value 20.0 */
    special_event.periodTag = BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY;
    special_event.period.calendarEntry.tag = BACNET_CALENDAR_DATE;
    special_event.period.calendarEntry.type.Date = test_date;
    special_event.priority = 5;
    exception_entry.next = NULL;
    special_event.timeValues = &exception_entry;
    datetime_set_time(&exception_entry.Time_Value.Time, 8, 0, 0, 0);
    exception_entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    exception_entry.Time_Value.Value.type.Real = 20.0f;
    status =
        Schedule_Exception_Schedule_Set(object_instance, 0, &special_event);
    zassert_true(status, NULL);

    /* exception (priority 5) now overrides the weekly schedule value */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 20.0f, 0.001f, NULL);

    /* index 1: higher relative priority (lower number) wins, value 30.0 */
    special_event.priority = 3;
    exception_entry.Time_Value.Value.type.Real = 30.0f;
    status =
        Schedule_Exception_Schedule_Set(object_instance, 1, &special_event);
    zassert_true(status, NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 30.0f, 0.001f, NULL);

    /* index 2: same priority as index 1, but a higher index loses the
     * tie-break, so value 30.0 (index 1) still wins */
    exception_entry.Time_Value.Value.type.Real = 40.0f;
    status =
        Schedule_Exception_Schedule_Set(object_instance, 2, &special_event);
    zassert_true(status, NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 30.0f, 0.001f, NULL);

    /* a Null value at the winning priority falls through to the next-best
     * candidate (index 0, priority 5, value 20.0) */
    special_event.priority = 3;
    exception_entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_NULL;
    status =
        Schedule_Exception_Schedule_Set(object_instance, 1, &special_event);
    zassert_true(status, NULL);
    status =
        Schedule_Exception_Schedule_Set(object_instance, 2, &special_event);
    zassert_true(status, NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 20.0f, 0.001f, NULL);

    /* CalendarReference period with no callback registered is ignored */
    status = Schedule_Exception_Schedule_Delete_All(object_instance);
    zassert_true(status, NULL);
    special_event.periodTag = BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_REFERENCE;
    special_event.period.calendarReference.type = OBJECT_CALENDAR;
    special_event.period.calendarReference.instance = 0;
    special_event.priority = 1;
    exception_entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    exception_entry.Time_Value.Value.type.Real = 50.0f;
    status =
        Schedule_Exception_Schedule_Set(object_instance, 0, &special_event);
    zassert_true(status, NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* with a resolver callback registered, the CalendarReference resolves
     * to "in effect" and the exception applies */
    Schedule_Read_Property_Internal_Callback_Set(
        testSchedule_Read_Property_Stub);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 50.0f, 0.001f, NULL);
    Schedule_Read_Property_Internal_Callback_Set(NULL);

    /* invalid arguments are a no-op */
    Schedule_Calendar_Present_Value_Update(
        BACNET_MAX_INSTANCE, &test_date, &test_time);
    Schedule_Calendar_Present_Value_Update(object_instance, NULL, &test_time);
    Schedule_Calendar_Present_Value_Update(object_instance, &test_date, NULL);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that the Exception_Schedule storage layer rejects a
 *  CalendarReference period that names a non-Calendar object, and that
 *  a rejected append or replacement leaves the schedule unchanged
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleExceptionScheduleCalendarReferenceType)
#else
static void testScheduleExceptionScheduleCalendarReferenceType(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DAILY_SCHEDULE_ENTRY test_entry = { 0 };
    BACNET_SPECIAL_EVENT_ENTRY good = { 0 };
    BACNET_SPECIAL_EVENT_ENTRY bad = { 0 };
    BACNET_SPECIAL_EVENT_ENTRY test_event = { 0 };
    size_t test_count = 0;
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    good.periodTag = BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_REFERENCE;
    good.period.calendarReference.type = OBJECT_CALENDAR;
    good.period.calendarReference.instance = 5;
    good.priority = 3;
    good.timeValues = &entry;
    bad = good;
    bad.period.calendarReference.type = OBJECT_CHARACTERSTRING_VALUE;
    bad.period.calendarReference.instance = 9;
    bad.priority = 7;

    /* append of a non-Calendar reference is rejected */
    status = Schedule_Exception_Schedule_Add(object_instance, &bad);
    zassert_false(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 0, NULL);
    status = Schedule_Exception_Schedule_Set(object_instance, 0, &bad);
    zassert_false(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 0, NULL);

    /* a Calendar reference is accepted */
    status = Schedule_Exception_Schedule_Add(object_instance, &good);
    zassert_true(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 1, NULL);

    /* appending a non-Calendar reference leaves the existing entry */
    status = Schedule_Exception_Schedule_Add(object_instance, &bad);
    zassert_false(status, NULL);
    status = Schedule_Exception_Schedule_Set(object_instance, 1, &bad);
    zassert_false(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 1, NULL);

    /* replacing with a non-Calendar reference leaves the stored entry */
    status = Schedule_Exception_Schedule_Set(object_instance, 0, &bad);
    zassert_false(status, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 1, NULL);
    status = Schedule_Exception_Schedule(
        object_instance, 0, &test_event, &test_entry, 1, &test_count);
    zassert_true(status, NULL);
    zassert_equal(test_count, 1, NULL);
    zassert_true(bacnet_special_event_entry_same(&good, &test_event), NULL);
    zassert_equal(
        test_event.period.calendarReference.type, OBJECT_CALENDAR, NULL);
    zassert_equal(test_event.period.calendarReference.instance, 5, NULL);
    zassert_equal(test_event.priority, 3, NULL);
    zassert_within(test_entry.Time_Value.Value.type.Real, 10.0f, 0.001f, NULL);

    /* a rejected replacement also preserves an entry that holds a
       CalendarEntry period */
    good.periodTag = BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY;
    memset(&good.period, 0, sizeof(good.period));
    good.period.calendarEntry.tag = BACNET_CALENDAR_WEEK_N_DAY;
    good.period.calendarEntry.type.WeekNDay.month = 0xff;
    good.period.calendarEntry.type.WeekNDay.dayofweek = 1;
    good.period.calendarEntry.type.WeekNDay.weekofmonth = 0xff;
    status = Schedule_Exception_Schedule_Set(object_instance, 0, &good);
    zassert_true(status, NULL);
    status = Schedule_Exception_Schedule_Set(object_instance, 0, &bad);
    zassert_false(status, NULL);
    status = Schedule_Exception_Schedule(
        object_instance, 0, &test_event, &test_entry, 1, &test_count);
    zassert_true(status, NULL);
    zassert_true(bacnet_special_event_entry_same(&good, &test_event), NULL);
    zassert_equal(
        test_event.periodTag, BACNET_SPECIAL_EVENT_PERIOD_CALENDAR_ENTRY, NULL);
    zassert_equal(Schedule_Exception_Schedule_Count(object_instance), 1, NULL);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that Schedule_Timer() skips recalculation when the local
 *  clock cannot be read, even if stale valid date/time values are left in
 *  the outputs.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleTimerSkipsWhenClockReadFails)
#else
static void testScheduleTimerSkipsWhenClockReadFails(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DATE monday = { 2024, 1, 15, BACNET_WEEKDAY_MONDAY };
    BACNET_DATE tuesday = { 2024, 1, 16, BACNET_WEEKDAY_TUESDAY };
    BACNET_TIME monday_time = { 0 }, tuesday_time = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    status = Schedule_Effective_Period_Set(
        object_instance, &(BACNET_DATE) { 2024, 1, 1, BACNET_WEEKDAY_MONDAY },
        &(BACNET_DATE) { 2024, 12, 31, BACNET_WEEKDAY_TUESDAY });
    zassert_true(status, NULL);
    testSchedule_Set_Default_Real(object_instance, 21.0f);

    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_MONDAY - 1, &entry);
    zassert_true(status, NULL);

    datetime_set_time(&monday_time, 9, 0, 0, 0);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &monday, &monday_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    datetime_set_time(&tuesday_time, 9, 0, 0, 0);
    datetime_timesync(NULL, NULL, false);
    Schedule_Timer(object_instance, 0);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    datetime_timesync(&tuesday, &tuesday_time, false);
    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that Schedule_Timer() recalculates Present_Value at every
 *  poll, falling back to Schedule_Default while the current date is
 *  outside the Effective_Period, per 135-2024 12.24.11
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleTimerEffectivePeriod)
#else
static void testScheduleTimerEffectivePeriod(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DATE start_date = { 2024, 1, 1, BACNET_WEEKDAY_MONDAY };
    BACNET_DATE end_date = { 2024, 1, 31, BACNET_WEEKDAY_WEDNESDAY };
    BACNET_DATE_TIME in_period = { 0 }, out_of_period = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    status =
        Schedule_Effective_Period_Set(object_instance, &start_date, &end_date);
    zassert_true(status, NULL);
    testSchedule_Set_Default_Real(object_instance, 21.0f);
    /* Weekly_Schedule: Monday 08:00 -> 10.0, distinct from Schedule_Default */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_MONDAY - 1, &entry);
    zassert_true(status, NULL);

    /* inside the Effective_Period: recalculation happens */
    in_period.date = (BACNET_DATE) { 2024, 1, 15, BACNET_WEEKDAY_MONDAY };
    datetime_set_time(&in_period.time, 9, 0, 0, 0);
    datetime_timesync(&in_period.date, &in_period.time, false);
    Schedule_Timer(object_instance, 0);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* outside the Effective_Period: Present_Value falls back to the current
     * Schedule_Default (REAL 21.0), rather than freezing the prior in-period
     * value */
    out_of_period.date = (BACNET_DATE) { 2024, 2, 15, BACNET_WEEKDAY_THURSDAY };
    datetime_set_time(&out_of_period.time, 9, 0, 0, 0);
    datetime_timesync(&out_of_period.date, &out_of_period.time, false);
    Schedule_Timer(object_instance, 0);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 21.0f, 0.001f, NULL);

    /* back inside the Effective_Period: recalculation resumes */
    datetime_timesync(&in_period.date, &in_period.time, false);
    Schedule_Timer(object_instance, 0);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that List_Of_Object_Property_References members are written
 *  when Present_Value changes, and are not rewritten on a subsequent
 *  poll of the same still-active action with no value change, per
 *  135-2024 12.24.4. This behavior does not depend on the
 *  Write_Every_Scheduled_Action property (added in Protocol_Revision 24).
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleWriteMembersOnValueChange)
#else
static void testScheduleWriteMembersOnValueChange(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time_before = { 0 }, test_time_mid = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);

    /* one member reference to write Present_Value to */
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);

    /* Weekly_Schedule: Saturday 08:00 -> 10.0 */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    datetime_set_time(&test_time_before, 7, 0, 0, 0);
    datetime_set_time(&test_time_mid, 8, 15, 0, 0);

    Schedule_Write_Property_Internal_Callback_Set(
        testSchedule_Write_Property_Stub);
    testSchedule_Write_Property_Call_Count = 0;

    /* before 08:00: falls back to Schedule_Default, unchanged from the
     * initial value, so no write occurs */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_before);
    zassert_equal(testSchedule_Write_Property_Call_Count, 0, NULL);

    /* 08:00 action activates: Present_Value changes (Default -> 10.0):
     * one write */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_mid);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_type, OBJECT_ANALOG_VALUE,
        NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_instance, 1, NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_property,
        PROP_PRESENT_VALUE, NULL);

    /* same action still active, Present_Value unchanged: no write */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_mid);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);

    /* invalid instance / no member references are a no-op, not a crash */
    Schedule_Write_Property_Internal_Callback_Set(NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_before);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that Write_Every_Scheduled_Action forces one write when a
 *  new scheduled action becomes active (even without a value change),
 *  but not on repeated recalculations of the same still-active action,
 *  per 135-2024 12.24.25. Write_Every_Scheduled_Action and its
 *  WriteProperty/ReadProperty round-trip were added in Protocol_Revision
 *  24, so this test (and the getter/setter it exercises) is only
 *  compiled for that revision or later.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleWriteEveryScheduledAction)
#else
static void testScheduleWriteEveryScheduledAction(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE && (BACNET_PROTOCOL_REVISION >= 24)
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 }, entry2 = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time_before = { 0 }, test_time_mid = { 0 },
                test_time_after = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);
    /* Write_Every_Scheduled_Action defaults to FALSE */
    zassert_false(Schedule_Write_Every_Scheduled_Action(object_instance), NULL);

    /* one member reference to write Present_Value to */
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);

    /* Weekly_Schedule: Saturday 08:00 -> 10.0, then 08:30 -> 10.0 (same
     * value as the first action, but a distinct scheduled action) */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = &entry2;
    datetime_set_time(&entry2.Time_Value.Time, 8, 30, 0, 0);
    entry2.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry2.Time_Value.Value.type.Real = 10.0f;
    entry2.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    datetime_set_time(&test_time_before, 7, 0, 0, 0);
    datetime_set_time(&test_time_mid, 8, 15, 0, 0);
    datetime_set_time(&test_time_after, 9, 0, 0, 0);

    Schedule_Write_Property_Internal_Callback_Set(
        testSchedule_Write_Property_Stub);
    testSchedule_Write_Property_Call_Count = 0;

    /* before 08:00: falls back to Schedule_Default, unchanged from the
     * initial value, so no write occurs */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_before);
    zassert_equal(testSchedule_Write_Property_Call_Count, 0, NULL);

    /* 08:00 action activates: Present_Value changes (Default -> 10.0):
     * one write */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_mid);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);

    /* same action still active, Present_Value unchanged: no write while
     * Write_Every_Scheduled_Action is FALSE */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_mid);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);

    /* Write_Every_Scheduled_Action = TRUE, but the 08:00 action is still
     * the one in effect (no new action, no value change): no write - a
     * poll of an already-active action must not repeat the writeback */
    status = Schedule_Write_Every_Scheduled_Action_Set(object_instance, true);
    zassert_true(status, NULL);
    zassert_true(Schedule_Write_Every_Scheduled_Action(object_instance), NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_mid);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);

    /* 08:30 action activates: Present_Value is unchanged (10.0 -> 10.0),
     * but it is a new scheduled action, so it is written */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_after);
    zassert_equal(testSchedule_Write_Property_Call_Count, 2, NULL);

    /* same 08:30 action still active: no additional write */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time_after);
    zassert_equal(testSchedule_Write_Property_Call_Count, 2, NULL);

    /* Replacing the active day must invalidate the cached time-value before
     * the old node is freed. Otherwise a reused allocation can make the
     * stale pointer look like the same action and suppress the required
     * Write_Every_Scheduled_Action notification. */
    {
        BACNET_DAILY_SCHEDULE_ENTRY replacement = { 0 }, replacement2 = { 0 };

        datetime_set_time(&replacement.Time_Value.Time, 8, 0, 0, 0);
        replacement.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
        replacement.Time_Value.Value.type.Real = 10.0f;
        replacement.next = &replacement2;
        datetime_set_time(&replacement2.Time_Value.Time, 8, 30, 0, 0);
        replacement2.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
        replacement2.Time_Value.Value.type.Real = 10.0f;
        replacement2.next = NULL;
        status = Schedule_Weekly_Schedule_Set(
            object_instance, BACNET_WEEKDAY_SATURDAY - 1, &replacement);
        zassert_true(status, NULL);

        testSchedule_Write_Property_Call_Count = 0;
        Schedule_Calendar_Present_Value_Update(
            object_instance, &test_date, &test_time_after);
        zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);
    }

    /* WriteProperty/ReadProperty round-trip for
     * PROP_WRITE_EVERY_SCHEDULED_ACTION */
    {
        uint8_t apdu[16] = { 0 };
        BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
        BACNET_READ_PROPERTY_DATA rp_data = { 0 };
        BACNET_APPLICATION_DATA_VALUE value = { 0 };
        int len;

        wp_data.object_type = OBJECT_SCHEDULE;
        wp_data.object_instance = object_instance;
        wp_data.object_property = PROP_WRITE_EVERY_SCHEDULED_ACTION;
        wp_data.array_index = BACNET_ARRAY_ALL;
        wp_data.application_data_len =
            encode_application_boolean(wp_data.application_data, false);
        status = Schedule_Write_Property(&wp_data);
        zassert_true(status, NULL);
        zassert_false(
            Schedule_Write_Every_Scheduled_Action(object_instance), NULL);

        rp_data.object_type = OBJECT_SCHEDULE;
        rp_data.object_instance = object_instance;
        rp_data.object_property = PROP_WRITE_EVERY_SCHEDULED_ACTION;
        rp_data.array_index = BACNET_ARRAY_ALL;
        rp_data.application_data = apdu;
        rp_data.application_data_len = sizeof(apdu);
        len = Schedule_Read_Property(&rp_data);
        zassert_true(len > 0, NULL);
        len = bacapp_decode_application_data(apdu, (uint32_t)len, &value);
        zassert_true(len > 0, NULL);
        zassert_equal(value.tag, BACNET_APPLICATION_TAG_BOOLEAN, NULL);
        zassert_false(value.type.Boolean, NULL);
    }

    Schedule_Write_Property_Internal_Callback_Set(NULL);
    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test that List_Of_Object_Property_References members naming an
 *  explicit deviceIdentifier other than this device are skipped, while
 *  members with no deviceIdentifier (or one naming this device) are
 *  still written, per 135-2024 clause 21
 *  BACnetDeviceObjectPropertyReference
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleWriteMembersRemoteDevice)
#else
static void testScheduleWriteMembersRemoteDevice(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);

    /* no deviceIdentifier: refers to an object in this Device */
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);
    /* deviceIdentifier naming this device (mock Device_Object_Instance_
     * Number() returns 0): still local */
    member.objectIdentifier.instance = 2;
    member.deviceIdentifier.type = OBJECT_DEVICE;
    member.deviceIdentifier.instance = Device_Object_Instance_Number();
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);
    /* deviceIdentifier naming a different device: not local, skipped */
    member.objectIdentifier.instance = 3;
    member.deviceIdentifier.instance = Device_Object_Instance_Number() + 1;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);

    /* Weekly_Schedule: Saturday 08:00 -> 10.0, distinct from
     * Schedule_Default */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    datetime_set_time(&test_time, 9, 0, 0, 0);

    Schedule_Write_Property_Internal_Callback_Set(
        testSchedule_Write_Property_Stub);
    testSchedule_Write_Property_Call_Count = 0;
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    /* only the two local members (no deviceIdentifier, and this device's
     * deviceIdentifier) are written; the remote member is skipped */
    zassert_equal(testSchedule_Write_Property_Call_Count, 2, NULL);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test Schedule falls back when a queued member write is rejected
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleWriteMembersQueueRejectFallback)
#else
static void testScheduleWriteMembersQueueRejectFallback(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);

    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);

    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    datetime_set_time(&test_time, 8, 15, 0, 0);

    Schedule_Write_Property_Internal_Callback_Set(
        testSchedule_Write_Property_Stub);
    Schedule_Write_Property_Queue_Callback_Set(testSchedule_Queue_Write_Reject);
    testSchedule_Write_Property_Call_Count = 0;
    testSchedule_Queue_Write_Call_Count = 0;

    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_equal(testSchedule_Queue_Write_Call_Count, 1, NULL);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_instance, 1, NULL);

    Schedule_Write_Property_Queue_Callback_Set(NULL);
    Schedule_Write_Property_Internal_Callback_Set(NULL);
    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

/**
 * @brief Test a member write that changes the Present_Value of the Schedule
 *  gives the new value to the remaining members
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleWriteMembersQueueReentrant)
#else
static void testScheduleWriteMembersQueueReentrant(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    zassert_true(
        Schedule_List_Of_Object_Property_References_Add(
            object_instance, &member),
        NULL);
    member.objectIdentifier.instance = 2;
    zassert_true(
        Schedule_List_Of_Object_Property_References_Add(
            object_instance, &member),
        NULL);
    Schedule_Out_Of_Service_Set(object_instance, true);
    testSchedule_Queue_Reentrant_Instance = object_instance;
    testSchedule_Queue_Write_Call_Count = 0;
    Schedule_Write_Property_Queue_Callback_Set(
        testSchedule_Queue_Write_Reentrant);
    wp_data.object_type = OBJECT_SCHEDULE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.application_data_len =
        encode_application_real(wp_data.application_data, 20.0f);
    zassert_true(Schedule_Write_Property(&wp_data), NULL);
    zassert_equal(testSchedule_Queue_Write_Call_Count, 2, NULL);
    zassert_within(testSchedule_Queue_Reentrant_Value[0], 20.0f, 0.001f, NULL);
    zassert_within(testSchedule_Queue_Reentrant_Value[1], 30.0f, 0.001f, NULL);

    Schedule_Write_Property_Queue_Callback_Set(NULL);
    zassert_true(Schedule_Delete(object_instance), NULL);
#endif
}

/**
 * @brief Test that List_Of_Object_Property_References members naming this
 *  same Schedule object's Present_Value or Schedule_Default are rejected,
 *  since writing to them could re-enter Schedule_Write_Members()
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleListOfObjectPropertyReferencesSelfReference)
#else
static void testScheduleListOfObjectPropertyReferencesSelfReference(void)
#endif
{
    uint32_t object_instance;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_LIST_ELEMENT_DATA list_element = { 0 };
    uint8_t malformed_list[22] = { 0 };
    bool status;
    int err;
    size_t i;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);

    /* WriteProperty: self-reference to Present_Value is rejected */
    member.objectIdentifier.type = OBJECT_SCHEDULE;
    member.objectIdentifier.instance = object_instance;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    wp_data.object_type = OBJECT_SCHEDULE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    wp_data.array_index = BACNET_ARRAY_ALL;

    /* A non-empty malformed list must fail instead of looping forever when
     * its element decoder reports zero bytes consumed. */
    for (i = 0; i < sizeof(malformed_list); i++) {
        wp_data.application_data[i] = malformed_list[i];
    }
    wp_data.application_data_len = sizeof(malformed_list);
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_DATA_TYPE, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    /* A correctly tagged but truncated reference must fail instead of
     * repeating forever when its element decoder returns an error. */
    wp_data.application_data_len = bacapp_encode_device_obj_property_ref(
        wp_data.application_data, &member);
    zassert_true(wp_data.application_data_len > 1, NULL);
    wp_data.application_data_len--;
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_DATA_ENCODING, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    wp_data.application_data_len = bacapp_encode_device_obj_property_ref(
        wp_data.application_data, &member);
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    /* WriteProperty: self-reference to Schedule_Default is rejected */
    member.propertyIdentifier = PROP_SCHEDULE_DEFAULT;
    wp_data.application_data_len = bacapp_encode_device_obj_property_ref(
        wp_data.application_data, &member);
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    /* AddListElement: self-reference to Present_Value is rejected */
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    list_element.object_type = OBJECT_SCHEDULE;
    list_element.object_instance = object_instance;
    list_element.object_property = PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES;
    list_element.array_index = BACNET_ARRAY_ALL;
    list_element.application_data = wp_data.application_data;
    list_element.application_data_len = bacapp_encode_device_obj_property_ref(
        list_element.application_data, &member);
    err = Schedule_Add_List_Element(&list_element);
    zassert_equal(err, BACNET_STATUS_ERROR, "err=%d", err);
    zassert_equal(list_element.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 0,
        NULL);

    /* a reference to a different object is still accepted */
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    wp_data.application_data_len = bacapp_encode_device_obj_property_ref(
        wp_data.application_data, &member);
    status = Schedule_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(
        Schedule_List_Of_Object_Property_References_Count(object_instance), 1,
        NULL);

    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
}

/**
 * @brief Test that Out_Of_Service decouples Present_Value from internal
 *  recalculation, per 135-2024 12.24.14(a), and that Present_Value becomes
 *  writable - triggering member writeback exactly as an internally
 *  calculated change would - only while Out_Of_Service is TRUE, per
 *  135-2024 12.24.14(b)
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleOutOfService)
#else
static void testScheduleOutOfService(void)
#endif
{
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    uint32_t object_instance;
    BACNET_DAILY_SCHEDULE_ENTRY entry = { 0 };
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE member = { 0 };
    BACNET_DATE test_date = { 2024, 6, 15, BACNET_WEEKDAY_SATURDAY };
    BACNET_TIME test_time = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status;

    object_instance = Schedule_Create(BACNET_MAX_INSTANCE);
    zassert_not_equal(object_instance, BACNET_MAX_INSTANCE, NULL);
    testSchedule_Set_Default_Real(object_instance, 0.0f);
    zassert_false(Schedule_Out_Of_Service(object_instance), NULL);

    /* one member reference to observe writeback on */
    member.objectIdentifier.type = OBJECT_ANALOG_VALUE;
    member.objectIdentifier.instance = 1;
    member.propertyIdentifier = PROP_PRESENT_VALUE;
    member.arrayIndex = BACNET_ARRAY_ALL;
    status = Schedule_List_Of_Object_Property_References_Add(
        object_instance, &member);
    zassert_true(status, NULL);

    /* Weekly_Schedule: Saturday 08:00 -> 10.0 */
    datetime_set_time(&entry.Time_Value.Time, 8, 0, 0, 0);
    entry.Time_Value.Value.tag = BACNET_APPLICATION_TAG_REAL;
    entry.Time_Value.Value.type.Real = 10.0f;
    entry.next = NULL;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    datetime_set_time(&test_time, 9, 0, 0, 0);

    /* normal operation: internal calculation drives Present_Value */
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* PROP_PRESENT_VALUE is not writable while Out_Of_Service is FALSE */
    wp_data.object_type = OBJECT_SCHEDULE;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_PRESENT_VALUE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.application_data_len =
        encode_application_real(wp_data.application_data, 99.0f);
    status = Schedule_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* Out_Of_Service = TRUE decouples Present_Value from internal
     * calculation: a changed Weekly_Schedule value no longer takes effect */
    Schedule_Out_Of_Service_Set(object_instance, true);
    zassert_true(Schedule_Out_Of_Service(object_instance), NULL);
    entry.Time_Value.Value.type.Real = 55.0f;
    status = Schedule_Weekly_Schedule_Set(
        object_instance, BACNET_WEEKDAY_SATURDAY - 1, &entry);
    zassert_true(status, NULL);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);
    Schedule_Recalculate_PV(object_instance, test_date.wday, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 10.0f, 0.001f, NULL);

    /* while Out_Of_Service is TRUE, Present_Value is writable, and the
     * write is treated as if it had occurred by internal calculation:
     * member references are written */
    Schedule_Write_Property_Internal_Callback_Set(
        testSchedule_Write_Property_Stub);
    testSchedule_Write_Property_Call_Count = 0;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    wp_data.application_data_len =
        encode_application_real(wp_data.application_data, 77.0f);
    status = Schedule_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 77.0f, 0.001f, NULL);
    zassert_equal(testSchedule_Write_Property_Call_Count, 1, NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_type, OBJECT_ANALOG_VALUE,
        NULL);
    zassert_equal(
        testSchedule_Write_Property_Last_Data.object_instance, 1, NULL);

    /* NULL is a valid primitive value while Out_Of_Service is TRUE */
    {
        uint8_t read_apdu[64] = { 0 };
        BACNET_READ_PROPERTY_DATA rpdata = { 0 };
        BACNET_PRIMITIVE_DATA_VALUE read_value = { 0 };
        int read_len = 0;

        wp_data.error_code = ERROR_CODE_SUCCESS;
        wp_data.application_data_len =
            encode_application_null(wp_data.application_data);
        status = Schedule_Write_Property(&wp_data);
        zassert_true(status, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_SUCCESS, NULL);

        rpdata.object_type = OBJECT_SCHEDULE;
        rpdata.object_instance = object_instance;
        rpdata.object_property = PROP_PRESENT_VALUE;
        rpdata.array_index = BACNET_ARRAY_ALL;
        rpdata.application_data = read_apdu;
        rpdata.application_data_len = sizeof(read_apdu);
        read_len = Schedule_Read_Property(&rpdata);
        zassert_true(read_len > 0, NULL);
        read_len = bacnet_primitive_value_decode(
            read_apdu, (uint32_t)read_len, &read_value);
        zassert_true(read_len > 0, NULL);
        zassert_equal(read_value.tag, BACNET_APPLICATION_TAG_NULL, NULL);
    }

    /* returning to service resumes internal calculation */
    Schedule_Out_Of_Service_Set(object_instance, false);
    Schedule_Calendar_Present_Value_Update(
        object_instance, &test_date, &test_time);
    zassert_within(
        testSchedule_Present_Value_Real(object_instance), 55.0f, 0.001f, NULL);

    Schedule_Write_Property_Internal_Callback_Set(NULL);
    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
#endif
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(schedule_tests, testScheduleCreateDelete)
#else
static void testScheduleCreateDelete(void)
#endif
{
    uint32_t object_instance;
    bool status;

    Schedule_Cleanup();
    zassert_equal(Schedule_Count(), 0, NULL);
    object_instance = Schedule_Create(1);
    zassert_equal(object_instance, 1, NULL);
    zassert_equal(Schedule_Count(), 1, NULL);
    /* invalid instance is rejected */
    zassert_equal(
        Schedule_Create(BACNET_MAX_INSTANCE + 1), BACNET_MAX_INSTANCE, NULL);
    status = Schedule_Delete(object_instance);
    zassert_true(status, NULL);
    zassert_equal(Schedule_Count(), 0, NULL);
    /* Cleanup with no objects present is a no-op */
    Schedule_Cleanup();
    zassert_equal(Schedule_Count(), 0, NULL);
}
/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(schedule_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        schedule_tests, ztest_unit_test(testSchedule),
        ztest_unit_test(testScheduleCalendarPresentValueUpdate),
        ztest_unit_test(testScheduleExceptionScheduleCalendarReferenceType),
        ztest_unit_test(testScheduleTimerSkipsWhenClockReadFails),
        ztest_unit_test(testScheduleTimerEffectivePeriod),
        ztest_unit_test(testScheduleWriteMembersOnValueChange),
        ztest_unit_test(testScheduleWriteMembersQueueRejectFallback),
        ztest_unit_test(testScheduleWriteMembersQueueReentrant),
        ztest_unit_test(testScheduleWriteEveryScheduledAction),
        ztest_unit_test(testScheduleWriteMembersRemoteDevice),
        ztest_unit_test(
            testScheduleListOfObjectPropertyReferencesSelfReference),
        ztest_unit_test(testScheduleOutOfService),
        ztest_unit_test(testScheduleCreateDelete));

    ztest_run_test_suite(schedule_tests);
}
#endif
