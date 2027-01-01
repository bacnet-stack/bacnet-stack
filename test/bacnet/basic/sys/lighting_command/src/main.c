/* @file
 * @brief test BACnet Lighting Command encode/decode APIs
 * @date June 2022
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <zephyr/ztest.h>
#include <bacnet/basic/sys/lighting_command.h>

/**
 * @addtogroup bacnet_tests
 * @{
 */

static float Tracking_Value;
static uint16_t Tracking_Elapsed_Milliseconds;

/**
 * @brief Callback for tracking value updates
 * @param  old_value - value prior to write
 * @param  value - value of the write
 */
static void dimmer_tracking_value(uint32_t key, float old_value, float value)
{
    (void)key;
    (void)old_value;
    Tracking_Value = value;
}

/**
 * @brief Callback for non-standard Lighting_Operation timer values
 * @param  data - Lighting Command data structure
 * @param  milliseconds - elapsed time in milliseconds
 */
static void dimmer_timer_task(
    struct bacnet_lighting_command_data *data, uint16_t milliseconds)
{
    Tracking_Elapsed_Milliseconds = milliseconds;
    switch (data->Lighting_Operation) {
        case BACNET_LIGHTS_PROPRIETARY_MIN:
            break;
        case BACNET_LIGHTS_PROPRIETARY_MAX:
            break;
        default:
            break;
    }
}

/**
 * @brief compare two floating point values to 3 decimal places
 *
 * @param x1 - first comparison value
 * @param x2 - second comparison value
 * @return true if the value is the same to 3 decimal points
 */
static bool is_float_equal(float x1, float x2)
{
    return fabsf(x1 - x2) < 0.001f;
}

static uint32_t Test_Blink_End_Key;
static BACNET_LIGHTING_OPERATION Test_Blink_End_Operation;
static uint8_t Test_Blink_End_Priority;
static uint32_t Refresh_Event_Count;
static uint32_t Refresh_Event_Key;
static float Refresh_Event_Old_Value;
static float Refresh_Event_New_Value;
static uint32_t Lighting_Event_Count;
static uint32_t Lighting_Event_Key;
static BACNET_LIGHTING_OPERATION Lighting_Event_Operation;
static float Lighting_Event_Target_Value;
static float Lighting_Event_Modifier_Value;

/**
 * @brief Callback for lighting event notifications
 * @param key object identifier
 * @param operation BACnet lighting operation
 * @param target_value operation target value
 * @param modifier_value operation modifier value
 */
static void lighting_event_callback(
    uint32_t key,
    BACNET_LIGHTING_OPERATION operation,
    float target_value,
    float modifier_value)
{
    Lighting_Event_Count++;
    Lighting_Event_Key = key;
    Lighting_Event_Operation = operation;
    Lighting_Event_Target_Value = target_value;
    Lighting_Event_Modifier_Value = modifier_value;
}

static void lighting_event_clear(void)
{
    Lighting_Event_Count = 0;
    Lighting_Event_Key = 0;
    Lighting_Event_Operation = BACNET_LIGHTS_NONE;
    Lighting_Event_Target_Value = 0.0f;
    Lighting_Event_Modifier_Value = 0.0f;
}

static void lighting_event_assert(
    BACNET_LIGHTING_COMMAND_DATA *data,
    BACNET_LIGHTING_OPERATION operation,
    float target_value,
    float modifier_value)
{
    zassert_equal(Lighting_Event_Count, 1, NULL);
    zassert_equal(Lighting_Event_Key, data->Key, NULL);
    zassert_equal(Lighting_Event_Operation, operation, NULL);
    zassert_true(
        is_float_equal(Lighting_Event_Target_Value, target_value),
        "event target=%f", (double)Lighting_Event_Target_Value);
    zassert_true(
        is_float_equal(Lighting_Event_Modifier_Value, modifier_value),
        "event modifier=%f", (double)Lighting_Event_Modifier_Value);
}

/**
 * @brief Callback for tracking refresh notifications
 * @param key object identifier
 * @param old_value previous tracking value
 * @param value current tracking value
 */
static void tracking_refresh_value(uint32_t key, float old_value, float value)
{
    Refresh_Event_Count++;
    Refresh_Event_Key = key;
    Refresh_Event_Old_Value = old_value;
    Refresh_Event_New_Value = value;
}

/**
 * @brief Callback that manipulates the value at the specified priority slot
    after a delay of Egress_Time seconds.
 * @param object_instance object-instance number of the object
 * @param operation BACnet lighting operation
 * @param priority BACnet priority array value 1..16
 */
static void test_blink_end(
    uint32_t key, BACNET_LIGHTING_OPERATION operation, uint8_t priority)
{
    Test_Blink_End_Key = key;
    Test_Blink_End_Operation = operation;
    Test_Blink_End_Priority = priority;
}

/**
 * @brief test dimmer blink handler
 * @param data - dimmer data
 * @param blink - blink data
 * @param milliseconds - number of milliseconds per timer call
 */
static void test_lighting_command_blink_unit(BACNET_LIGHTING_COMMAND_DATA *data)
{
    uint16_t milliseconds = 10;
    uint32_t duration = 0;
    BACNET_LIGHTING_COMMAND_WARN_DATA *blink = &data->Blink;
    BACNET_LIGHTING_OPERATION operation[] = { BACNET_LIGHTS_WARN,
                                              BACNET_LIGHTS_WARN_OFF,
                                              BACNET_LIGHTS_WARN_RELINQUISH };
    unsigned i;

    lighting_command_fade_to(data, data->Max_Actual_Value, 0);
    lighting_command_timer(data, milliseconds);
    zassert_true(data->In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data->Max_Actual_Value), NULL);
    for (i = 0; i < ARRAY_SIZE(operation); i++) {
        /* blink warn - common */
        data->Blink.Callback = test_blink_end;
        data->Blink.Priority = 8;
        Test_Blink_End_Priority = 0;
        /* special cases */
        if (blink->Duration == 0) {
            /* immediate */
            lighting_command_blink_warn(data, operation[i], blink);
            lighting_command_timer(data, milliseconds);
            zassert_true(data->In_Progress == BACNET_LIGHTING_IDLE, NULL);
            zassert_true(
                is_float_equal(Tracking_Value, blink->End_Value), NULL);
        } else if (blink->Target_Interval == 0) {
            /* no blink, just egress timing */
            lighting_command_blink_warn(data, operation[i], blink);
            lighting_command_timer(data, milliseconds);
            zassert_true(data->In_Progress == BACNET_LIGHTING_OTHER, NULL);
            zassert_true(is_float_equal(Tracking_Value, blink->On_Value), NULL);
            milliseconds = blink->Duration;
            lighting_command_blink_warn(data, operation[i], blink);
            lighting_command_timer(data, milliseconds);
            zassert_true(data->In_Progress == BACNET_LIGHTING_IDLE, NULL);
            zassert_true(
                is_float_equal(Tracking_Value, blink->End_Value), NULL);
        } else {
            /* blinking and egress timing */
            if ((blink->Target_Count > 0) &&
                (blink->Target_Count < UINT16_MAX)) {
                duration = blink->Target_Count * blink->Target_Interval * 2UL;
                if (duration > blink->Duration) {
                    duration = blink->Duration;
                }
            } else {
                duration = blink->Duration;
            }
            milliseconds = blink->Target_Interval;
            do {
                lighting_command_blink_warn(data, operation[i], blink);
                lighting_command_timer(data, milliseconds);
                if (blink->Duration) {
                    zassert_true(
                        data->In_Progress == BACNET_LIGHTING_OTHER,
                        "In_Progress=%d", data->In_Progress);
                    if (data->Blink.State) {
                        zassert_true(
                            is_float_equal(Tracking_Value, blink->Off_Value),
                            "Tracking_Value=%f", (double)Tracking_Value);
                    } else {
                        zassert_true(
                            is_float_equal(Tracking_Value, blink->On_Value),
                            "Tracking_Value=%f", (double)Tracking_Value);
                    }
                } else {
                    zassert_true(
                        data->In_Progress == BACNET_LIGHTING_IDLE,
                        "In_Progress=%d", data->In_Progress);
                    zassert_true(
                        is_float_equal(Tracking_Value, blink->End_Value),
                        "Tracking_Value=%f", (double)Tracking_Value);
                }
            } while (blink->Duration);
        }
        if (operation[i] != BACNET_LIGHTS_WARN) {
            /* callback was called */
            zassert_equal(Test_Blink_End_Priority, blink->Priority, NULL);
            zassert_equal(Test_Blink_End_Operation, operation[i], NULL);
            zassert_equal(Test_Blink_End_Key, data->Key, NULL);
        }
    }
}

/**
 * Tests for Dimmer Command
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_unit)
#else
static void test_lighting_command_unit(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };
    struct lighting_command_notification observer1 = { 0 };
    struct lighting_command_notification observer2 = { 0 };
    struct lighting_command_timer_notification timer_observer1 = { 0 };
    struct lighting_command_timer_notification timer_observer2 = { 0 };
    uint16_t milliseconds = 10;
    uint32_t fade_time = 1000;
    float target_level = 100.0f;
    float target_step = 1.0f;
    float ramp_rate = 1000.0f;
    float override_level;
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };

    lighting_command_init(&data);
    data.Key = 99;
    lighting_command_event_callback_set(&data, lighting_event_callback);
    /* lighting command subscribe */
    observer1.callback = dimmer_tracking_value;
    lighting_command_notification_add(&data, &observer1);
    /* add again to verify skipping */
    lighting_command_notification_add(&data, &observer1);
    /* add second tracker */
    lighting_command_notification_add(&data, &observer2);

    /* lighting command timer subscribe */
    timer_observer1.callback = dimmer_timer_task;
    lighting_command_timer_notification_add(&data, &timer_observer1);
    /* add again to verify skipping */
    lighting_command_timer_notification_add(&data, &timer_observer1);
    /* add second tracker */
    lighting_command_timer_notification_add(&data, &timer_observer2);

    /* basic STOP and NONE states */
    lighting_event_clear();
    lighting_command_stop(&data);
    lighting_event_assert(&data, BACNET_LIGHTS_STOP, 0.0f, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    lighting_event_clear();
    lighting_command_none(&data);
    lighting_event_assert(&data, BACNET_LIGHTS_NONE, 0.0f, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);

    /* normalized range scaling to physical values */
    data.Max_Actual_Value = 95.0f;
    data.Min_Actual_Value = 5.0f;
    target_level = lighting_command_normalized_to_physical_value(
        data.Min_Actual_Value, data.Max_Actual_Value, 0.1f);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    target_level = lighting_command_normalized_to_physical_value(
        data.Min_Actual_Value, data.Max_Actual_Value, 100.1f);
    zassert_true(is_float_equal(target_level, data.Max_Actual_Value), NULL);
    target_level = lighting_command_normalized_to_physical_value(
        data.Min_Actual_Value, data.Max_Actual_Value, 50.0f);
    zassert_true(
        islessequal(target_level, data.Max_Actual_Value), "physical-value=%.2f",
        (double)target_level);
    zassert_true(
        isgreaterequal(target_level, data.Min_Actual_Value),
        "physical-value=%.2f", (double)target_level);
    data.Max_Actual_Value = 100.0f;
    data.Min_Actual_Value = 1.0f;

    /* fade up */
    target_level = 100.0f;
    lighting_event_clear();
    lighting_command_fade_to(&data, 100.0f, fade_time);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, 100.0f, fade_time);
    zassert_true(is_float_equal(data.Last_On_Value, 100.0f), NULL);
    milliseconds = fade_time / 2;
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, 50.5f), "Tracking_Value=%f",
        (double)Tracking_Value);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 100.0f), NULL);
    /* fade down */
    target_level = 0.0f;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, fade_time);
    lighting_event_assert(
        &data, BACNET_LIGHTS_FADE_TO, target_level, fade_time);
    milliseconds = fade_time / 2;
    zassert_true(is_float_equal(data.Last_On_Value, 100.0f), NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, 50.5f), "Tracking_Value=%f",
        (double)Tracking_Value);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(
        is_float_equal(data.Last_On_Value, 100.0f), "last-on-value=%f",
        (double)data.Last_On_Value);
    /* off to off should not clamp to the minimum ON level */
    data.Tracking_Value = 0.0f;
    Tracking_Value = data.Tracking_Value;
    target_level = 0.0f;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, fade_time);
    lighting_event_assert(
        &data, BACNET_LIGHTS_FADE_TO, target_level, fade_time);
    milliseconds = fade_time / 2;
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(is_float_equal(data.Tracking_Value, 0.0f), NULL);
    zassert_true(data.Lighting_Operation == BACNET_LIGHTS_STOP, NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 100.0f), NULL);
    /* low trim */
    data.Low_Trim_Value = 10.0f;
    target_level = 1.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, data.Low_Trim_Value),
        "Tracking_Value=%f Low_Trim=%f", (double)Tracking_Value,
        (double)data.Low_Trim_Value);
    target_level = 0.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    data.Low_Trim_Value = 1.0f;
    /* high trim */
    data.High_Trim_Value = 90.0f;
    target_level = 100.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    zassert_true(is_float_equal(data.Last_On_Value, target_level), NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.High_Trim_Value), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, target_level), NULL);
    data.High_Trim_Value = 100.0f;
    /* trim fade time */
    target_level = 80.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    data.High_Trim_Value = 90.0f;
    data.Trim_Fade_Time = fade_time;
    lighting_event_clear();
    lighting_command_fade_to(&data, 100.0f, fade_time * 2);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, 100.0f, fade_time * 2);
    milliseconds = fade_time / 4;
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 82.5f), NULL);
    zassert_equal(data.Trim_Fade_Time, fade_time, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 85.0f), NULL);
    zassert_equal(data.Trim_Fade_Time, fade_time, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 87.5f), NULL);
    zassert_equal(data.Trim_Fade_Time, fade_time, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_FADE_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 90.0f), NULL);
    zassert_equal(data.Trim_Fade_Time, fade_time, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 91.875f), NULL);
    zassert_equal(data.Trim_Fade_Time, 750, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, 93.056f), "Tracking_Value=%f",
        (double)Tracking_Value);
    zassert_equal(data.Trim_Fade_Time, 500, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, 93.264f), "Tracking_Value=%f",
        (double)Tracking_Value);
    zassert_equal(data.Trim_Fade_Time, 250, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_TRIM_ACTIVE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.High_Trim_Value), NULL);
    zassert_equal(data.Trim_Fade_Time, 0, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    data.High_Trim_Value = data.Max_Actual_Value;
    /* override */
    override_level = 42.0f;
    target_level = 100.0f;
    milliseconds = 10;
    lighting_command_override_set(&data, override_level);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, override_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, override_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    lighting_command_override_clear(&data, target_level);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    /* momentary override - Overridden and Overridden_Momentary are both set;
       the next lighting command self-clears both Overridden and
       Overridden_Momentary, then runs normally */
    override_level = 42.0f;
    target_level = 100.0f;
    milliseconds = 10;
    lighting_command_override_momentary(&data, override_level);
    zassert_true(data.Overridden, NULL);
    zassert_true(data.Overridden_Momentary, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, override_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(data.Overridden, NULL);
    zassert_true(data.Overridden_Momentary, NULL);
    /* fade_to sees Overridden_Momentary, clears both Overridden flags, then
     * runs */
    lighting_command_fade_to(&data, target_level, 0);
    zassert_false(data.Overridden, NULL);
    zassert_false(data.Overridden_Momentary, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_false(data.Overridden, NULL);
    zassert_false(data.Overridden_Momentary, NULL);

    /* override_ramp - overrides and ramps to target; the timer is not
       blocked by Overridden, so the ramp operates normally */
    target_level = 0.0f;
    override_level = data.Max_Actual_Value;
    ramp_rate = 100.0f;
    milliseconds = 1000;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    lighting_event_clear();
    lighting_command_override_ramp(&data, override_level, ramp_rate);
    zassert_true(data.Overridden, NULL);
    zassert_false(data.Overridden_Momentary, NULL);
    zassert_equal(data.Lighting_Operation, BACNET_LIGHTS_RAMP_TO, NULL);
    lighting_event_assert(
        &data, BACNET_LIGHTS_RAMP_TO, override_level,
        lighting_command_ramp_rate_clamp(ramp_rate));
    /* timer advances the ramp even though Overridden is set */
    do {
        lighting_command_timer(&data, milliseconds);
    } while (data.Lighting_Operation == BACNET_LIGHTS_RAMP_TO);
    zassert_true(is_float_equal(Tracking_Value, override_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(data.Overridden, NULL);
    /* regular ramp commands are blocked while Overridden */
    lighting_command_ramp_to(&data, data.Max_Actual_Value, ramp_rate);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, override_level), NULL);
    /* clear the override */
    lighting_command_override_clear(&data, 0.0f);
    zassert_false(data.Overridden, NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);

    /* step clamping */
    target_step = lighting_command_step_increment_clamp(0.0f);
    zassert_true(is_float_equal(target_step, 0.1f), NULL);
    target_step = lighting_command_step_increment_clamp(100.1f);
    zassert_true(is_float_equal(target_step, 100.0f), NULL);

    /* physical range clamping */
    target_level = lighting_command_normalized_range_clamp(0.0f);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(0.5f);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(0.9f);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(1.0f);
    zassert_true(is_float_equal(target_level, 1.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(50.0f);
    zassert_true(is_float_equal(target_level, 50.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(100.0f);
    zassert_true(is_float_equal(target_level, 100.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(100.1f);
    zassert_true(is_float_equal(target_level, 100.0f), NULL);
    target_level = lighting_command_normalized_range_clamp(150.0f);
    zassert_true(is_float_equal(target_level, 100.0f), NULL);

    /* step UP - inhibit ON */
    target_step = 1.0f;
    target_level = 0.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_UP, target_step);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_equal(Lighting_Event_Count, 0, NULL);
    /* step UP while ON */
    target_step = 1.0f;
    target_level = 1.0f;
    milliseconds = 10;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_UP, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_UP, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(
        is_float_equal(Tracking_Value, target_step + target_level), NULL);
    zassert_true(
        is_float_equal(data.Last_On_Value, target_step + target_level), NULL);
    /* clamp to max */
    target_step = 100.0f;
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_UP, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_UP, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Max_Actual_Value), NULL);
    zassert_true(
        is_float_equal(data.Last_On_Value, data.Max_Actual_Value), NULL);
    /* turn ON, then step UP */
    target_step = 1.0f;
    target_level = 0.0f;
    milliseconds = 10;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_ON, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_ON, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 1.0f), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    /* clamp to max */
    target_step = 100.0f;
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_ON, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_ON, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Max_Actual_Value), NULL);
    zassert_true(
        is_float_equal(data.Last_On_Value, data.Max_Actual_Value), NULL);
    /* step DOWN, not off */
    target_step = 1.0f;
    target_level = 1.0f + target_step;
    milliseconds = 10;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_DOWN, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_DOWN, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 1.0f), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    /* clamp to min normal */
    target_step = 100.0f;
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_DOWN, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_DOWN, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 1.0f), NULL);
    /* step DOWN and off */
    target_step = 100.0f;
    target_level = 1.0f;
    milliseconds = 10;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_step(&data, BACNET_LIGHTS_STEP_OFF, target_step);
    lighting_event_assert(&data, BACNET_LIGHTS_STEP_OFF, target_step, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    /* blink warn - immediate off */
    data.Blink.Target_Interval = 0;
    data.Blink.Duration = 0;
    data.Blink.State = false;
    data.Blink.On_Value = 100.0f;
    data.Blink.Off_Value = 0.0f;
    data.Blink.End_Value = 0.0f;
    data.Blink.Target_Count = UINT16_MAX;
    blink = data.Blink;
    lighting_event_clear();
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN, &blink);
    lighting_event_assert(
        &data, BACNET_LIGHTS_WARN, blink.Target_Interval, blink.Duration);
    test_lighting_command_blink_unit(&data);
    /* blink warn - off after duration */
    data.Blink.Target_Interval = 0;
    data.Blink.Duration = 1000;
    data.Blink.State = false;
    data.Blink.On_Value = 100.0f;
    data.Blink.Off_Value = 0.0f;
    data.Blink.End_Value = 0.0f;
    data.Blink.Target_Count = UINT16_MAX;
    blink = data.Blink;
    lighting_event_clear();
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_OFF, &blink);
    lighting_event_assert(
        &data, BACNET_LIGHTS_WARN_OFF, blink.Target_Interval, blink.Duration);
    test_lighting_command_blink_unit(&data);
    /* blink warn - on/off for duration */
    data.Blink.Target_Interval = 500;
    data.Blink.Duration = 2000;
    data.Blink.State = false;
    data.Blink.On_Value = 100.0f;
    data.Blink.Off_Value = 0.0f;
    data.Blink.End_Value = 0.0f;
    data.Blink.Target_Count = UINT16_MAX;
    blink = data.Blink;
    lighting_event_clear();
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_RELINQUISH, &blink);
    lighting_event_assert(
        &data, BACNET_LIGHTS_WARN_RELINQUISH, blink.Target_Interval,
        blink.Duration);
    test_lighting_command_blink_unit(&data);

    /* quick ramp */
    target_level = 0.0f;
    milliseconds = 1000;
    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    target_level = 100.0f;
    ramp_rate = 100.0f;
    lighting_event_clear();
    lighting_command_ramp_to(&data, target_level, ramp_rate);
    lighting_event_assert(
        &data, BACNET_LIGHTS_RAMP_TO, target_level,
        lighting_command_ramp_rate_clamp(ramp_rate));
    lighting_command_timer(&data, milliseconds);
    zassert_true(
        data.In_Progress == BACNET_LIGHTING_RAMP_ACTIVE, "In_Progress=%d",
        data.In_Progress);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_command_timer(&data, milliseconds);
    zassert_true(
        data.In_Progress == BACNET_LIGHTING_IDLE, "In_Progress=%d",
        data.In_Progress);
    /* slower ramp up */
    target_level = 100.0f;
    milliseconds = 100;
    ramp_rate = 1.0f;
    do {
        lighting_event_clear();
        lighting_command_ramp_to(&data, target_level, ramp_rate);
        lighting_event_assert(
            &data, BACNET_LIGHTS_RAMP_TO, target_level,
            lighting_command_ramp_rate_clamp(ramp_rate));
        lighting_command_timer(&data, milliseconds);
        if (data.Lighting_Operation == BACNET_LIGHTS_RAMP_TO) {
            zassert_true(
                data.In_Progress == BACNET_LIGHTING_RAMP_ACTIVE,
                "In_Progress=%d", data.In_Progress);
            zassert_true(
                isgreater(data.Tracking_Value, 1.0f), "Tracking_Value=%f",
                (double)Tracking_Value);
            zassert_true(
                isless(data.Tracking_Value, data.Max_Actual_Value),
                "Tracking_Value=%f", (double)Tracking_Value);
        }
    } while (data.Lighting_Operation != BACNET_LIGHTS_STOP);

    /* slower ramp down */
    target_level = 1.0f;
    milliseconds = 33;
    ramp_rate = 0.1f;
    do {
        lighting_event_clear();
        lighting_command_ramp_to(&data, target_level, ramp_rate);
        lighting_event_assert(
            &data, BACNET_LIGHTS_RAMP_TO, target_level,
            lighting_command_ramp_rate_clamp(ramp_rate));
        lighting_command_timer(&data, milliseconds);
        if (data.Lighting_Operation == BACNET_LIGHTS_RAMP_TO) {
            zassert_true(
                data.In_Progress == BACNET_LIGHTING_RAMP_ACTIVE,
                "In_Progress=%d", data.In_Progress);
            zassert_true(
                isgreater(data.Tracking_Value, 1.0f), "Tracking_Value=%f",
                (double)Tracking_Value);
            zassert_true(
                isless(data.Tracking_Value, data.Max_Actual_Value),
                "Tracking_Value=%f", (double)Tracking_Value);
        }
    } while (data.Lighting_Operation != BACNET_LIGHTS_STOP);
    zassert_true(is_float_equal(data.Last_On_Value, 1.0f), NULL);
    /* large elapsed timer - ramp up */
    target_level = data.Max_Actual_Value;
    milliseconds = 2000;
    ramp_rate = 0.1f;
    do {
        lighting_event_clear();
        lighting_command_ramp_to(&data, target_level, ramp_rate);
        lighting_event_assert(
            &data, BACNET_LIGHTS_RAMP_TO, target_level,
            lighting_command_ramp_rate_clamp(ramp_rate));
        lighting_command_timer(&data, milliseconds);
        if (data.Lighting_Operation == BACNET_LIGHTS_RAMP_TO) {
            zassert_true(
                data.In_Progress == BACNET_LIGHTING_RAMP_ACTIVE,
                "In_Progress=%d", data.In_Progress);
            zassert_true(
                isgreater(data.Tracking_Value, 1.0f), "Tracking_Value=%f",
                (double)Tracking_Value);
            zassert_true(
                isless(data.Tracking_Value, data.Max_Actual_Value),
                "Tracking_Value=%f", (double)Tracking_Value);
        }
    } while (data.Lighting_Operation != BACNET_LIGHTS_STOP);
    zassert_true(
        is_float_equal(data.Last_On_Value, data.Max_Actual_Value), NULL);
    /* off to off should not clamp to the minimum ON level */
    data.Tracking_Value = 0.0f;
    Tracking_Value = data.Tracking_Value;
    target_level = 0.0f;
    milliseconds = 100;
    ramp_rate = 1.0f;
    lighting_event_clear();
    lighting_command_ramp_to(&data, target_level, ramp_rate);
    lighting_event_assert(
        &data, BACNET_LIGHTS_RAMP_TO, target_level,
        lighting_command_ramp_rate_clamp(ramp_rate));
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(is_float_equal(data.Tracking_Value, 0.0f), NULL);
    zassert_true(data.Lighting_Operation == BACNET_LIGHTS_STOP, NULL);
    zassert_true(
        is_float_equal(data.Last_On_Value, data.Max_Actual_Value), NULL);

    /* out-of-service */
    target_level = 100.0f;
    milliseconds = 10;
    data.Out_Of_Service = false;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    data.Out_Of_Service = true;
    lighting_event_clear();
    lighting_command_fade_to(&data, 0.0f, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, 0.0f, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    /* previous target level - unchanged */
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    target_level = 0.0f;
    data.Out_Of_Service = false;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);

    /* restore-on, toggle-restore */
    target_level = 0.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_restore_on(&data, 0);
    lighting_event_assert(
        &data, BACNET_LIGHTS_RESTORE_ON, data.Last_On_Value, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Last_On_Value), NULL);
    lighting_event_clear();
    lighting_command_toggle_restore(&data, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_TOGGLE_RESTORE, 0.0f, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    lighting_event_clear();
    lighting_command_toggle_restore(&data, 0);
    lighting_event_assert(
        &data, BACNET_LIGHTS_TOGGLE_RESTORE, data.Last_On_Value, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Last_On_Value), NULL);

    /* default-on, toggle-default */
    target_level = 0.0f;
    milliseconds = 10;
    lighting_event_clear();
    lighting_command_fade_to(&data, target_level, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_FADE_TO, target_level, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, target_level), NULL);
    lighting_event_clear();
    lighting_command_default_on(&data, 0);
    lighting_event_assert(
        &data, BACNET_LIGHTS_DEFAULT_ON, data.Default_On_Value, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Default_On_Value), NULL);
    lighting_event_clear();
    lighting_command_toggle_default(&data, 0);
    lighting_event_assert(&data, BACNET_LIGHTS_TOGGLE_DEFAULT, 0.0f, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    lighting_event_clear();
    lighting_command_toggle_default(&data, 0);
    lighting_event_assert(
        &data, BACNET_LIGHTS_TOGGLE_DEFAULT, data.Default_On_Value, 0.0f);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(Tracking_Value, data.Default_On_Value), NULL);

    /* non-standard lighting operation */
    milliseconds = 10;
    data.Lighting_Operation = BACNET_LIGHTS_PROPRIETARY_MIN;
    lighting_command_timer(&data, milliseconds);
    zassert_equal(data.Lighting_Operation, BACNET_LIGHTS_PROPRIETARY_MIN, NULL);
    data.Lighting_Operation = BACNET_LIGHTS_PROPRIETARY_MAX;
    lighting_command_timer(&data, milliseconds);
    zassert_equal(data.Lighting_Operation, BACNET_LIGHTS_PROPRIETARY_MAX, NULL);

    /* min-actual-value get/set */
    lighting_command_min_actual_value_set(&data, 5.0f);
    target_level = lighting_command_min_actual_value_get(&data);
    zassert_true(is_float_equal(target_level, 5.0f), NULL);
    lighting_command_min_actual_value_set(&data, 1.0f);
    target_level = lighting_command_min_actual_value_get(&data);
    zassert_true(is_float_equal(target_level, 1.0f), NULL);
    /* max-actual-value get/set */
    lighting_command_max_actual_value_set(&data, 95.0f);
    target_level = lighting_command_max_actual_value_get(&data);
    zassert_true(is_float_equal(target_level, 95.0f), NULL);
    lighting_command_max_actual_value_set(&data, 100.0f);
    target_level = lighting_command_max_actual_value_get(&data);
    zassert_true(is_float_equal(target_level, 100.0f), NULL);
    /* null check code coverage */
    lighting_command_min_actual_value_set(NULL, 1.0f);
    target_level = lighting_command_min_actual_value_get(NULL);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    lighting_command_max_actual_value_set(NULL, 100.0f);
    target_level = lighting_command_max_actual_value_get(NULL);
    zassert_true(is_float_equal(target_level, 0.0f), NULL);
    lighting_command_override_set(NULL, override_level);
    lighting_command_override_clear(NULL, override_level);
    lighting_command_override_momentary(NULL, override_level);
    lighting_command_override_ramp(NULL, override_level, ramp_rate);
    lighting_command_fade_to(NULL, 0.0f, 0);
    lighting_command_ramp_to(NULL, 0.0f, 0.0f);
    lighting_command_step(NULL, BACNET_LIGHTS_STEP_OFF, 0.0f);
    lighting_command_blink_warn(NULL, BACNET_LIGHTS_WARN, NULL);
    lighting_command_stop(NULL);
    lighting_command_none(NULL);
    lighting_command_restore_on(NULL, 0);
    lighting_command_default_on(NULL, 0);
    lighting_command_toggle_restore(NULL, 0);
    lighting_command_toggle_default(NULL, 0);
    lighting_command_timer(NULL, 0);
    lighting_command_event_callback_set(NULL, lighting_event_callback);
    lighting_command_init(NULL);
}

/**
 * Tests for lighting command refresh operation
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_refresh_unit)
#else
static void test_lighting_command_refresh_unit(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };
    struct lighting_command_notification observer = { 0 };
    float target_level = 75.0f;
    uint16_t milliseconds = 10;

    lighting_command_init(&data);
    data.Key = 42;
    observer.callback = tracking_refresh_value;
    lighting_command_notification_add(&data, &observer);

    lighting_command_fade_to(&data, target_level, 0);
    lighting_command_timer(&data, milliseconds);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
    zassert_true(is_float_equal(data.Tracking_Value, target_level), NULL);

    Refresh_Event_Count = 0;
    Refresh_Event_Key = 0;
    Refresh_Event_Old_Value = 0.0f;
    Refresh_Event_New_Value = 0.0f;
    lighting_command_refresh(&data);
    zassert_equal(Refresh_Event_Count, 1, NULL);
    zassert_equal(Refresh_Event_Key, data.Key, NULL);
    zassert_true(
        is_float_equal(Refresh_Event_Old_Value, target_level),
        "Refresh_Event_Old_Value=%f", (double)Refresh_Event_Old_Value);
    zassert_true(
        is_float_equal(Refresh_Event_New_Value, target_level),
        "Refresh_Event_New_Value=%f", (double)Refresh_Event_New_Value);
    zassert_true(is_float_equal(data.Tracking_Value, target_level), NULL);
    zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);

    lighting_command_refresh(NULL);
}

/**
 * Tests for a limited number of blinks followed by an egress hold
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_blink_count_egress_unit)
#else
static void test_lighting_command_blink_count_egress_unit(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };
    struct lighting_command_notification observer = { 0 };
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };
    const uint16_t milliseconds = 100;
    const uint32_t egress_ms = 10000;
    unsigned off_count, run, i;
    bool was_on, is_on = false;

    lighting_command_init(&data);
    data.Key = 42;
    observer.callback = dimmer_tracking_value;
    lighting_command_notification_add(&data, &observer);
    /* 3 quick on/off blinks */
    lighting_command_blink_warn_feature_set(&data, 0.0f, 500, 3);
    /* run twice to verify that the blink count is restored */
    for (run = 0; run < 2; run++) {
        lighting_command_fade_to(&data, 100.0f, 0);
        lighting_command_timer(&data, milliseconds);
        zassert_true(is_float_equal(Tracking_Value, 100.0f), NULL);
        lighting_command_blink_copy(&data, &blink);
        blink.On_Value = 100.0f;
        blink.End_Value = 0.0f;
        blink.Duration = egress_ms;
        blink.Priority = 8;
        blink.Callback = test_blink_end;
        Test_Blink_End_Priority = 0;
        lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_OFF, &blink);
        off_count = 0;
        was_on = true;
        for (i = 0; i < ((egress_ms / milliseconds) - 1); i++) {
            lighting_command_timer(&data, milliseconds);
            zassert_true(lighting_command_blink_egress_active(&data), NULL);
            zassert_equal(Test_Blink_End_Priority, 0, "i=%u", i);
            is_on = is_float_equal(Tracking_Value, 100.0f);
            if (was_on && !is_on) {
                off_count++;
            }
            was_on = is_on;
        }
        zassert_equal(off_count, 3, "run=%u off_count=%u", run, off_count);
        /* held on at the end of the egress time */
        zassert_true(is_on, NULL);
        zassert_true(data.In_Progress == BACNET_LIGHTING_OTHER, NULL);
        /* egress expires */
        lighting_command_timer(&data, milliseconds);
        zassert_false(lighting_command_blink_egress_active(&data), NULL);
        zassert_equal(Test_Blink_End_Priority, blink.Priority, NULL);
        zassert_equal(Test_Blink_End_Operation, BACNET_LIGHTS_WARN_OFF, NULL);
        zassert_true(data.In_Progress == BACNET_LIGHTING_IDLE, NULL);
        zassert_true(is_float_equal(Tracking_Value, blink.End_Value), NULL);
    }
    /* WARN has no egress */
    lighting_command_blink_copy(&data, &blink);
    blink.Duration = egress_ms;
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN, &blink);
    lighting_command_timer(&data, milliseconds);
}

/**
 * Tests that STOP and a halt end a blink-warn in its 'off' phase
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_blink_stop_halt_unit)
#else
static void test_lighting_command_blink_stop_halt_unit(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };
    struct lighting_command_notification observer = { 0 };
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };
    BACNET_LIGHTING_OPERATION operation = BACNET_LIGHTS_NONE;
    uint8_t blink_priority = 0;
    unsigned i;

    lighting_command_init(&data);
    data.Key = 42;
    Test_Blink_End_Priority = 0;
    observer.callback = dimmer_tracking_value;
    lighting_command_notification_add(&data, &observer);
    lighting_command_blink_warn_feature_set(&data, 0.0f, 500, UINT16_MAX);
    lighting_command_fade_to(&data, 100.0f, 0);
    lighting_command_timer(&data, 10);
    lighting_command_blink_copy(&data, &blink);
    blink.On_Value = 100.0f;
    blink.End_Value = 100.0f;
    blink.Duration = 10000;
    blink.Priority = 8;
    blink.Callback = test_blink_end;
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_OFF, &blink);
    /* run to the 'off' phase of the blink */
    for (i = 0; i < 105; i++) {
        lighting_command_timer(&data, 10);
    }
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    /* a lower priority command does not halt */
    zassert_false(
        lighting_command_blink_halt(&data, 9, &operation, &blink_priority),
        NULL);
    zassert_true(lighting_command_blink_egress_active(&data), NULL);
    /* STOP puts the output back at the held level and ends the egress */
    lighting_command_stop(&data);
    zassert_true(is_float_equal(Tracking_Value, 100.0f), NULL);
    zassert_false(lighting_command_active(&data), NULL);
    zassert_false(lighting_command_blink_egress_active(&data), NULL);
    /* the slot action is not run by STOP */
    for (i = 0; i < 10; i++) {
        lighting_command_timer(&data, 10);
    }
    zassert_equal(Test_Blink_End_Priority, 0, NULL);

    /* an equal priority command halts, and the caller does the slot action */
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_RELINQUISH, &blink);
    for (i = 0; i < 105; i++) {
        lighting_command_timer(&data, 10);
    }
    zassert_true(is_float_equal(Tracking_Value, 0.0f), NULL);
    zassert_true(
        lighting_command_blink_halt(&data, 8, &operation, &blink_priority),
        NULL);
    zassert_equal(operation, BACNET_LIGHTS_WARN_RELINQUISH, NULL);
    zassert_equal(blink_priority, 8, NULL);
    zassert_true(is_float_equal(Tracking_Value, 100.0f), NULL);
    zassert_false(lighting_command_active(&data), NULL);
    zassert_equal(Test_Blink_End_Priority, 0, NULL);
    zassert_false(
        lighting_command_blink_halt(&data, 1, &operation, &blink_priority),
        NULL);
}

/**
 * Tests that a ramp is active, and can be stopped, before its first tick
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_ramp_stop_before_tick_unit)
#else
static void test_lighting_command_ramp_stop_before_tick_unit(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };
    unsigned i;

    lighting_command_init(&data);
    data.Key = 42;
    lighting_command_blink_warn_feature_set(&data, 0.0f, 500, UINT16_MAX);
    lighting_command_fade_to(&data, 100.0f, 0);
    lighting_command_timer(&data, 10);

    /* ramp from IDLE */
    zassert_false(lighting_command_active(&data), NULL);
    lighting_command_ramp_to(&data, 0.0f, 10.0f);
    zassert_equal(
        lighting_command_in_progress_get(&data), BACNET_LIGHTING_RAMP_ACTIVE,
        NULL);
    zassert_true(lighting_command_active(&data), NULL);
    lighting_command_stop(&data);
    zassert_false(lighting_command_active(&data), NULL);
    zassert_equal(
        lighting_command_in_progress_get(&data), BACNET_LIGHTING_IDLE, NULL);

    /* ramp that replaces a warning */
    lighting_command_blink_copy(&data, &blink);
    blink.On_Value = 100.0f;
    blink.End_Value = 100.0f;
    blink.Duration = 10000;
    blink.Priority = 8;
    lighting_command_blink_warn(&data, BACNET_LIGHTS_WARN_OFF, &blink);
    for (i = 0; i < 10; i++) {
        lighting_command_timer(&data, 10);
    }
    zassert_equal(
        lighting_command_in_progress_get(&data), BACNET_LIGHTING_OTHER, NULL);
    lighting_command_ramp_to(&data, 0.0f, 10.0f);
    zassert_false(lighting_command_blink_egress_active(&data), NULL);
    zassert_equal(
        lighting_command_in_progress_get(&data), BACNET_LIGHTING_RAMP_ACTIVE,
        NULL);
    zassert_true(lighting_command_active(&data), NULL);
    lighting_command_stop(&data);
    zassert_false(lighting_command_active(&data), NULL);
    zassert_equal(
        lighting_command_in_progress_get(&data), BACNET_LIGHTING_IDLE, NULL);
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(lighting_command_tests, test_lighting_command_ramp_clamps_to_target)
#else
static void test_lighting_command_ramp_clamps_to_target(void)
#endif
{
    BACNET_LIGHTING_COMMAND_DATA data = { 0 };

    lighting_command_init(&data);
    lighting_command_fade_to(&data, 40.0f, 0);
    lighting_command_timer(&data, 10);
    zassert_true(is_float_equal(data.Tracking_Value, 40.0f), NULL);

    lighting_command_ramp_to(&data, 50.0f, 25.0f);
    lighting_command_timer(&data, 1000);
    zassert_equal(data.Lighting_Operation, BACNET_LIGHTS_STOP, NULL);
    zassert_equal(data.In_Progress, BACNET_LIGHTING_IDLE, NULL);
    zassert_true(
        is_float_equal(data.Tracking_Value, 50.0f), "Tracking_Value=%f",
        (double)data.Tracking_Value);

    lighting_command_fade_to(&data, 60.0f, 0);
    lighting_command_timer(&data, 10);
    zassert_true(is_float_equal(data.Tracking_Value, 60.0f), NULL);

    lighting_command_ramp_to(&data, 50.0f, 25.0f);
    lighting_command_timer(&data, 1000);
    zassert_equal(data.Lighting_Operation, BACNET_LIGHTS_STOP, NULL);
    zassert_equal(data.In_Progress, BACNET_LIGHTING_IDLE, NULL);
    zassert_true(
        is_float_equal(data.Tracking_Value, 50.0f), "Tracking_Value=%f",
        (double)data.Tracking_Value);
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(lighting_command_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        lighting_command_tests, ztest_unit_test(test_lighting_command_unit),
        ztest_unit_test(test_lighting_command_refresh_unit),
        ztest_unit_test(test_lighting_command_blink_count_egress_unit),
        ztest_unit_test(test_lighting_command_blink_stop_halt_unit),
        ztest_unit_test(test_lighting_command_ramp_stop_before_tick_unit),
        ztest_unit_test(test_lighting_command_ramp_clamps_to_target));

    ztest_run_test_suite(lighting_command_tests);
}
#endif
