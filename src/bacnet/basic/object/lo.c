/**
 * @file
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2013
 * @brief A basic BACnet Lighting Output object implementation
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacdcode.h"
#include "bacnet/bacapp.h"
#include "bacnet/rp.h"
#include "bacnet/wp.h"
#include "bacnet/lighting.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/basic/sys/linear.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/lighting_command.h"
#include "bacnet/bactext.h"
#include "bacnet/proplist.h"
/* BACnet Stack Objects */
#include "bacnet/basic/object/device.h"
/* me! */
#include "bacnet/basic/object/lo.h"

struct object_data {
    float Present_Value;
    BACNET_LIGHTING_COMMAND_DATA Lighting_Command;
    BACNET_LIGHTING_COMMAND Last_Lighting_Command;
    uint32_t Egress_Time_Seconds;
    uint32_t Default_Fade_Time;
    uint32_t Trim_Fade_Time;
    float High_End_Trim;
    float Low_End_Trim;
    float Default_Ramp_Rate;
    float Default_Step_Increment;
    BACNET_LIGHTING_TRANSITION Transition;
    float Feedback_Value;
    float Priority_Array[BACNET_MAX_PRIORITY];
    uint16_t Priority_Active_Bits;
    float Relinquish_Default;
    float Power;
    float Instantaneous_Power;
    uint8_t Lighting_Command_Default_Priority;
    BACNET_OBJECT_ID Color_Reference;
    BACNET_OBJECT_ID Override_Color_Reference;
    BACNET_CHARACTER_CSTRING Object_Name;
    BACNET_CHARACTER_CSTRING Description;
    void *Context;
    /* bits */
    bool Blink_Warn_Enable : 1;
    bool Egress_Active : 1;
    bool Color_Override : 1;
};
/* Key List for storing the object data sorted by instance number  */
static OS_Keylist Object_Lists[MAX_NUM_DEVICES];
#ifdef BAC_ROUTING
#define Object_List (Object_Lists[Routed_Device_Object_Index()])
#else
#define Object_List (Object_Lists[0])
#endif
/* callback for present value writes */
static lighting_command_tracking_value_callback
    Lighting_Command_Tracking_Value_Callback;
/* callback for lighting-command writes */
static lighting_command_event_callback Lighting_Command_Event_Callback;

/* These arrays are used by the ReadPropertyMultiple handler and
   property-list property (as of protocol-revision 14) */
static const int32_t Properties_Required[] = {
    /* unordered list of required properties */
    PROP_OBJECT_IDENTIFIER,
    PROP_OBJECT_NAME,
    PROP_OBJECT_TYPE,
    PROP_PRESENT_VALUE,
    PROP_TRACKING_VALUE,
    PROP_LIGHTING_COMMAND,
    PROP_IN_PROGRESS,
    PROP_STATUS_FLAGS,
    PROP_OUT_OF_SERVICE,
    PROP_BLINK_WARN_ENABLE,
    PROP_EGRESS_TIME,
    PROP_EGRESS_ACTIVE,
    PROP_DEFAULT_FADE_TIME,
    PROP_DEFAULT_RAMP_RATE,
    PROP_DEFAULT_STEP_INCREMENT,
    PROP_PRIORITY_ARRAY,
    PROP_RELINQUISH_DEFAULT,
    PROP_LIGHTING_COMMAND_DEFAULT_PRIORITY,
#if (BACNET_PROTOCOL_REVISION >= 17)
    PROP_CURRENT_COMMAND_PRIORITY,
#endif
#if (BACNET_PROTOCOL_REVISION >= 28)
    PROP_LAST_ON_VALUE,
    PROP_DEFAULT_ON_VALUE,
#endif
    -1,
};
static const int32_t Properties_Optional[] = {
    /* unordered list of optional properties */
    PROP_DESCRIPTION,
    PROP_TRANSITION,
    PROP_MIN_ACTUAL_VALUE,
    PROP_MAX_ACTUAL_VALUE,
#if (BACNET_PROTOCOL_REVISION >= 24)
    PROP_COLOR_OVERRIDE,
    PROP_COLOR_REFERENCE,
    PROP_OVERRIDE_COLOR_REFERENCE,
#endif
#if (BACNET_PROTOCOL_REVISION >= 28)
    PROP_HIGH_END_TRIM,
    PROP_LOW_END_TRIM,
    PROP_TRIM_FADE_TIME,
#endif
    PROP_FEEDBACK_VALUE,
    PROP_POWER,
    PROP_INSTANTANEOUS_POWER,
    -1,
};

static const int32_t Properties_Proprietary[] = { -1 };

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.  */
static const int32_t Writable_Properties[] = {
    /* unordered list of always writable properties */
    PROP_PRESENT_VALUE,       PROP_LIGHTING_COMMAND,
    PROP_OUT_OF_SERVICE,      PROP_DEFAULT_FADE_TIME,
    PROP_DEFAULT_RAMP_RATE,   PROP_DEFAULT_STEP_INCREMENT,
    PROP_TRANSITION,          PROP_RELINQUISH_DEFAULT,
    PROP_LAST_ON_VALUE,       PROP_DEFAULT_ON_VALUE,
    PROP_HIGH_END_TRIM,       PROP_LOW_END_TRIM,
    PROP_TRIM_FADE_TIME,      PROP_BLINK_WARN_ENABLE,
    PROP_EGRESS_TIME,         PROP_LIGHTING_COMMAND_DEFAULT_PRIORITY,
    PROP_FEEDBACK_VALUE,      PROP_POWER,
    PROP_INSTANTANEOUS_POWER, PROP_MIN_ACTUAL_VALUE,
    PROP_MAX_ACTUAL_VALUE,    PROP_OBJECT_NAME,
    PROP_DESCRIPTION,         -1
};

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
 * Returns the list of required, optional, and proprietary properties.
 * Used by ReadPropertyMultiple service.
 *
 * @param pRequired - pointer to list of int terminated by -1, of
 * BACnet required properties for this object.
 * @param pOptional - pointer to list of int terminated by -1, of
 * BACnet optkional properties for this object.
 * @param pProprietary - pointer to list of int terminated by -1, of
 * BACnet proprietary properties for this object.
 */
void Lighting_Output_Property_Lists(
    const int32_t **pRequired,
    const int32_t **pOptional,
    const int32_t **pProprietary)
{
    if (pRequired) {
        *pRequired = Properties_Required;
    }
    if (pOptional) {
        *pOptional = Properties_Optional;
    }
    if (pProprietary) {
        *pProprietary = Properties_Proprietary;
    }

    return;
}

/**
 * @brief Get the list of writable properties for a Lighting Output object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void Lighting_Output_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    (void)object_instance;
    if (properties) {
        *properties = Writable_Properties;
    }
}

/**
 * Determines if a given Lighting Output instance is valid
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  true if the instance is valid, and false if not
 */
bool Lighting_Output_Valid_Instance(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        return true;
    }

    return false;
}

/**
 * Determines the number of Lighting Output objects
 *
 * @return  Number of Lighting Output objects
 */
unsigned Lighting_Output_Count(void)
{
    return Keylist_Count(Object_List);
}

/**
 * Determines the object instance-number for a given 0..N index
 * of Lighting Output objects where N is Lighting_Output_Count().
 *
 * @param  index - 0..MAX_LIGHTING_OUTPUTS value
 *
 * @return  object instance-number for the given index
 */
uint32_t Lighting_Output_Index_To_Instance(unsigned index)
{
    KEY key = UINT32_MAX;

    Keylist_Index_Key(Object_List, index, &key);

    return key;
}

/**
 * For a given object instance-number, determines a 0..N index
 * of Lighting Output objects where N is Lighting_Output_Count().
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  index for the given instance-number, or MAX_LIGHTING_OUTPUTS
 * if not valid.
 */
unsigned Lighting_Output_Instance_To_Index(uint32_t object_instance)
{
    return Keylist_Index(Object_List, object_instance);
}

/**
 * @brief Get the priority-array active status for the specific priority
 * @param object [in] BACnet object instance
 * @param priority [in] array index requested:
 *    0 to N for individual array members
 * @return the priority-array active status for the specific priority
 */
static bool Priority_Array_Active(
    const struct object_data *pObject, BACNET_ARRAY_INDEX priority)
{
    bool active = false;

    if (priority < BACNET_MAX_PRIORITY) {
        if (BIT_CHECK(pObject->Priority_Active_Bits, priority)) {
            active = true;
        }
    }

    return active;
}

/**
 * @brief Get the priority-array value for the specific priority
 * @param object [in] BACnet object instance
 * @param priority [in] array index requested:
 *    0 to N for individual array members
 * @return The priority-array value for the specific priority
 */
static float Priority_Array_Value(
    const struct object_data *pObject, BACNET_ARRAY_INDEX priority)
{
    float real_value = 0.0;

    if (priority < BACNET_MAX_PRIORITY) {
        if (BIT_CHECK(pObject->Priority_Active_Bits, priority)) {
            real_value = pObject->Priority_Array[priority];
        }
    }

    return real_value;
}

/**
 * @brief Get the Relinquish Default property value of the lighting output
 * @param object [in] BACnet object instance
 * @return The relinquish-default value for this object
 */
static float Relinquish_Default_Value(const struct object_data *pObject)
{
    float value = 0.0;

    if (pObject) {
        value = pObject->Relinquish_Default;
    }

    return value;
}

/**
 * @brief Get the value of the next highest non-NULL priority, including
 *  Relinquish_Default
 * @param object [in] BACnet object instance
 * @param priority [in] array index requested:
 *    0 to N for individual array members
 * @return The priority-array value for the specific priority
 */
static float Priority_Array_Next_Value(
    const struct object_data *pObject, BACNET_ARRAY_INDEX priority)
{
    float real_value;
    unsigned p;

    real_value = Relinquish_Default_Value(pObject);
    for (p = priority; p < BACNET_MAX_PRIORITY; p++) {
        if (Priority_Array_Active(pObject, p)) {
            real_value = pObject->Priority_Array[p];
            break;
        }
    }

    return real_value;
}

/**
 * For a given object instance-number, determines the present-value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  present-value of the object
 */
float Lighting_Output_Present_Value(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = Priority_Array_Next_Value(pObject, 0);
    }

    return value;
}

/**
 * @brief Encode a BACnetARRAY property element
 * @param object_instance [in] BACnet network port object instance number
 * @param priority [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Lighting_Output_Priority_Array_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX priority, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    float real_value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (priority < BACNET_MAX_PRIORITY) {
            if (Priority_Array_Active(pObject, priority)) {
                real_value = pObject->Priority_Array[priority];
                apdu_len = encode_application_real(apdu, real_value);
            } else {
                apdu_len = encode_application_null(apdu);
            }
        }
    }

    return apdu_len;
}

/**
 * For a given object instance-number, determines the active priority
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  active priority 1..16, or 17 if no priority is active
 */
static unsigned Present_Value_Priority(const struct object_data *pObject)
{
    unsigned p; /* loop counter */
    unsigned priority = BACNET_MAX_PRIORITY + 1; /* return value */

    for (p = 0; p < BACNET_MAX_PRIORITY; p++) {
        if (BIT_CHECK(pObject->Priority_Active_Bits, p)) {
            priority = p + 1;
            break;
        }
    }

    return priority;
}

/**
 * For a given object instance, relinquishes the present-value
 * at a given priority 1..16.
 *
 * @param  object - object instance
 * @param  priority - priority 1..16
 *
 * @return  true if values are within range and present-value is set.
 */
static bool
Present_Value_Relinquish(struct object_data *pObject, unsigned priority)
{
    bool status = false;

    if (priority && (priority <= BACNET_MAX_PRIORITY) &&
        (priority != 6 /* reserved */)) {
        priority--;
        BIT_CLEAR(pObject->Priority_Active_Bits, priority);
        pObject->Priority_Array[priority] = 0.0;
        status = true;
    }

    return status;
}

/**
 * @brief Relinquish the present-value at every priority
 * @param pObject [in] object instance
 */
static void Present_Value_Relinquish_All(struct object_data *pObject)
{
    unsigned priority;
    if (pObject) {
        for (priority = 1; priority <= BACNET_MAX_PRIORITY; priority++) {
            Present_Value_Relinquish(pObject, priority);
        }
    }
}

/**
 * For a given object instance, sets the present-value at a given
 * priority 1..16.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - floating point analog value
 * @param  priority - priority 1..16
 *
 * @return  true if values are within range and present-value is set.
 */
static bool
Present_Value_Set(struct object_data *pObject, float value, unsigned priority)
{
    bool status = false;

    if (priority && (priority <= BACNET_MAX_PRIORITY) &&
        (priority != 6 /* reserved */)) {
        priority--;
        BIT_SET(pObject->Priority_Active_Bits, priority);
        /* Writes to Present_Value at a value greater than 0.0%
           but less than 1.0% shall be clamped to 1.0%.*/
        if ((isgreater(value, 0.0)) && (isless(value, 1.0))) {
            value = 1.0f;
        }
        pObject->Priority_Array[priority] = value;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, determines the active priority
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  active priority 1..16, or 0 if no priority is active
 */
unsigned Lighting_Output_Present_Value_Priority(uint32_t object_instance)
{
    unsigned priority = 0; /* return value */
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        priority = Present_Value_Priority(pObject);
        if (priority > BACNET_MAX_PRIORITY) {
            priority = 0;
        }
    }

    return priority;
}

/**
 * @brief Configure the lighting command to apply low or high trim
 * to the tracking value based on the priority of the command
 * @param pObject [in] object to apply the trim values to
 * @param priority [in] priority of the command
 * @note The caller shall hold the lighting-command lock.
 */
static void Lighting_Command_Trim_Apply_Nolock(
    struct object_data *pObject, unsigned priority)
{
    if (!pObject) {
        return;
    }
    /* If Present_Value is commanded at priority 1 or 2,
        High_End_Trim and Low_End_Trim shall not be applied and
        the Tracking_Value shall not be clamped. */
    if ((priority == 1) || (priority == 2)) {
        /* remove any high or low trim */
        lighting_command_trim_set_nolock(
            &pObject->Lighting_Command, 100.0f, 1.0f, 0);
    } else {
        /* apply high and low trim */
        lighting_command_trim_set_nolock(
            &pObject->Lighting_Command, pObject->High_End_Trim,
            pObject->Low_End_Trim, pObject->Trim_Fade_Time);
    }
}

/**
 * @brief Configure the lighting command to apply low or high trim
 * to the tracking value based on the priority of the command
 * @param pObject [in] object to apply the trim values to
 * @param priority [in] priority of the command
 */
static void
Lighting_Command_Trim_Apply(struct object_data *pObject, unsigned priority)
{
    if (!pObject) {
        return;
    }
    lighting_command_lock(&pObject->Lighting_Command);
    Lighting_Command_Trim_Apply_Nolock(pObject, priority);
    lighting_command_unlock(&pObject->Lighting_Command);
}

static void Lighting_Command_Blink_Stop(
    uint32_t object_instance,
    BACNET_LIGHTING_OPERATION operation,
    uint8_t priority);
static bool Lighting_Command_Halt_Egress(
    struct object_data *pObject, unsigned new_priority);
static void
Lighting_Command_Track_Present_If_Stopped(struct object_data *pObject);
static void Lighting_Command_Track_Present_Nolock(struct object_data *pObject);

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 * @param value [in] BACnet lighting value
 * @param fade_time [in] BACnet lighting fade time
 */
static void Lighting_Command_Fade_To(
    struct object_data *pObject,
    unsigned priority,
    float value,
    uint32_t fade_time)
{
    unsigned current_priority;

    if (!pObject) {
        return;
    }
    /* 135-2024 §12.54.6.1: halt egress before the new slot write */
    (void)Lighting_Command_Halt_Egress(pObject, priority);
    Present_Value_Set(pObject, value, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        /* we have priority */
        Lighting_Command_Trim_Apply(pObject, priority);
        /* configure the Lighting Command */
        lighting_command_fade_to(&pObject->Lighting_Command, value, fade_time);
    }
}

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 * @param value [in] BACnet lighting value
 * @param ramp_rate [in] BACnet lighting ramp rate
 */
static void Lighting_Command_Ramp_To(
    struct object_data *pObject,
    unsigned priority,
    float value,
    float ramp_rate)
{
    unsigned current_priority;

    if (!pObject) {
        return;
    }
    /* 135-2024 §12.54.6.1: halt egress before the new slot write */
    (void)Lighting_Command_Halt_Egress(pObject, priority);
    Present_Value_Set(pObject, value, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        /* we have priority */
        Lighting_Command_Trim_Apply(pObject, priority);
        /* configure the Lighting Command */
        lighting_command_ramp_to(&pObject->Lighting_Command, value, ramp_rate);
    }
}

/**
 * @brief Set the lighting command using default values when the priority
 *  is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 * @param value - floating point analog value 0.0%, 1.0%-100.0%
 */
static void Lighting_Command_Transition_Default(
    struct object_data *pObject, unsigned priority, float value)
{
    unsigned current_priority;

    if (!pObject) {
        return;
    }
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        /* we have priority - configure the Lighting Command */
        if (pObject->Transition == BACNET_LIGHTING_TRANSITION_FADE) {
            Lighting_Command_Fade_To(
                pObject, priority, value, pObject->Default_Fade_Time);
        } else if (pObject->Transition == BACNET_LIGHTING_TRANSITION_RAMP) {
            Lighting_Command_Ramp_To(
                pObject, priority, value, pObject->Default_Ramp_Rate);
        } else {
            Lighting_Command_Fade_To(pObject, priority, value, 0);
        }
    }
}

/**
 * @brief Compute the blink-warn duration for a WARN operation, which has
 *  no egress delay. A limited number of blinks runs to completion;
 *  unlimited blinking is bounded by the Egress_Time.
 * @param pObject [in] BACnet object instance
 * @param blink [in] blink-warn configuration
 * @return duration in milliseconds
 */
static uint32_t Lighting_Command_Warn_Duration(
    const struct object_data *pObject,
    const BACNET_LIGHTING_COMMAND_WARN_DATA *blink)
{
    uint32_t period;

    if (blink->Target_Interval == 0) {
        return 0;
    }
    if ((blink->Target_Count == 0) || (blink->Target_Count == UINT16_MAX)) {
        return pObject->Egress_Time_Seconds * 1000UL;
    }
    period = 2UL * blink->Target_Interval;
    if (blink->Target_Count > (UINT32_MAX / period)) {
        return UINT32_MAX;
    }

    return period * blink->Target_Count;
}

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Warn(struct object_data *pObject, unsigned priority)
{
    unsigned current_priority;
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };
    bool halted;

    if (!pObject) {
        return;
    }
    halted = Lighting_Command_Halt_Egress(pObject, priority);
    current_priority = Present_Value_Priority(pObject);
    if ((priority <= current_priority) &&
        (Priority_Array_Active(pObject, priority - 1)) &&
        (!is_float_equal(Priority_Array_Value(pObject, priority - 1), 0.0)) &&
        pObject->Blink_Warn_Enable) {
        Lighting_Command_Trim_Apply(pObject, priority);
        /* The blink-warn notification shall not occur
            if any of the following conditions occur:
            (a) The specified priority is not the highest
                active priority, or
            (b) The value at the specified priority is 0.0%, or
            (c) Blink_Warn_Enable is FALSE. */
        lighting_command_blink_copy(&pObject->Lighting_Command, &blink);
        /* the level of the lights is unaffected after the warning */
        blink.On_Value =
            lighting_command_tracking_value_get(&pObject->Lighting_Command);
        blink.End_Value = blink.On_Value;
        blink.Duration = Lighting_Command_Warn_Duration(pObject, &blink);
        lighting_command_blink_warn(
            &pObject->Lighting_Command, BACNET_LIGHTS_WARN, &blink);
        halted = false;
    }
    if (halted) {
        /* The halt relinquished the slot and this WARN did not start. */
        Lighting_Command_Track_Present_If_Stopped(pObject);
    }
}

/**
 * @brief Perform the delayed priority-slot action of an egress command
 * @param pObject [in] BACnet object instance
 * @param operation [in] BACnet lighting operation
 * @param priority [in] BACnet priority array value 1..16
 * @return true if the operation was WARN_OFF or WARN_RELINQUISH
 */
static bool Lighting_Command_Egress_Slot_Action(
    struct object_data *pObject,
    BACNET_LIGHTING_OPERATION operation,
    uint8_t priority)
{
    switch (operation) {
        case BACNET_LIGHTS_WARN_OFF:
            /* writes the value 0.0% to the specified priority slot
               after a delay of Egress_Time seconds. */
            (void)Present_Value_Set(pObject, 0.0, priority);
            return true;
        case BACNET_LIGHTS_WARN_RELINQUISH:
            /* relinquishes the value at the specified priority slot
               after a delay of Egress_Time seconds. */
            (void)Present_Value_Relinquish(pObject, priority);
            return true;
        default:
            return false;
    }
}

/**
 * @brief Callback that manipulates the value at the specified priority slot
    after a delay of Egress_Time seconds.
 * @param object_instance object-instance number of the object
 * @param operation BACnet lighting operation
 * @param priority BACnet priority array value 1..16
 * @note Called by the lighting command timer, which holds the
 *  lighting-command lock. The move to the priority now in effect is
 *  made here, under that same lock hold, so that a newer command cannot
 *  be replaced by it.
 */
static void Lighting_Command_Blink_Stop(
    uint32_t object_instance,
    BACNET_LIGHTING_OPERATION operation,
    uint8_t priority)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject &&
        Lighting_Command_Egress_Slot_Action(pObject, operation, priority)) {
        /* 135-2024 §12.54.5 and §12.54.49: the slot action has run,
           so move the output to the priority now in effect */
        Lighting_Command_Track_Present_Nolock(pObject);
    }
}

/**
 * @brief Expire WARN_OFF or WARN_RELINQUISH for a superseding command.
 * @param pObject [in] BACnet object instance
 * @param new_priority [in] priority of the command that may halt egress
 * @return true if an egress command was halted
 * @note 135-2024 §12.54.6.1. A higher or equal priority halts egress:
 *  WARN_RELINQUISH relinquishes its slot, WARN_OFF writes 0.0% there.
 *  STOP is not a halt. A numerically higher priority does not halt.
 */
static bool
Lighting_Command_Halt_Egress(struct object_data *pObject, unsigned new_priority)
{
    BACNET_LIGHTING_OPERATION operation = BACNET_LIGHTS_NONE;
    uint8_t blink_priority = 0;

    if (!pObject) {
        return false;
    }
    if ((new_priority < 1) || (new_priority > BACNET_MAX_PRIORITY) ||
        (new_priority == 6)) {
        return false;
    }
    if (!lighting_command_blink_halt(
            &pObject->Lighting_Command, (uint8_t)new_priority, &operation,
            &blink_priority)) {
        return false;
    }
    (void)Lighting_Command_Egress_Slot_Action(
        pObject, operation, blink_priority);

    return true;
}

/**
 * @brief Move the output to the priority array value now in effect.
 * @param pObject [in] BACnet object instance
 * @note The caller shall hold the lighting-command lock.
 */
static void Lighting_Command_Track_Present_Nolock(struct object_data *pObject)
{
    float value;
    unsigned priority;

    if (!pObject) {
        return;
    }
    value = Priority_Array_Next_Value(pObject, 0);
    priority = Present_Value_Priority(pObject);
    if (priority > BACNET_MAX_PRIORITY) {
        priority = BACNET_MAX_PRIORITY;
    }
    Lighting_Command_Trim_Apply_Nolock(pObject, priority);
    lighting_command_fade_to_nolock(&pObject->Lighting_Command, value, 0);
}

/**
 * @brief Move the output to the priority array value now in effect
 *  if a halt was not followed by another lighting operation.
 * @param pObject [in] BACnet object instance
 * @note The STOP check and the move are made under one lock hold, so a
 *  command that started after the halt is not replaced.
 */
static void
Lighting_Command_Track_Present_If_Stopped(struct object_data *pObject)
{
    if (!pObject) {
        return;
    }
    lighting_command_lock(&pObject->Lighting_Command);
    if (pObject->Lighting_Command.Lighting_Operation == BACNET_LIGHTS_STOP) {
        Lighting_Command_Track_Present_Nolock(pObject);
    }
    lighting_command_unlock(&pObject->Lighting_Command);
}

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Warn_Off(struct object_data *pObject, unsigned priority)
{
    unsigned current_priority;
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };
    bool halted;

    if (!pObject) {
        return;
    }
    halted = Lighting_Command_Halt_Egress(pObject, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        Lighting_Command_Trim_Apply(pObject, priority);
        if ((Priority_Array_Active(pObject, priority - 1)) &&
            (!is_float_equal(
                Priority_Array_Value(pObject, priority - 1), 0.0)) &&
            pObject->Blink_Warn_Enable) {
            /* The blink-warn notification shall not occur and
                the value 0.0% written at the specified
                priority immediately if any of the following
                conditions occur:
                (a) The specified priority is not the highest
                    active priority, or
                (b) The Present_Value is 0.0%, or
                (c) Blink_Warn_Enable is FALSE. */
            lighting_command_blink_copy(&pObject->Lighting_Command, &blink);
            /* hold the lights at the current level during egress */
            blink.On_Value =
                lighting_command_tracking_value_get(&pObject->Lighting_Command);
            /* egress ends at the held level. The slot action and the
               move to the priority in effect follow in the timer. */
            blink.End_Value = blink.On_Value;
            blink.Duration = pObject->Egress_Time_Seconds * 1000UL;
            blink.Priority = priority;
            blink.Callback = Lighting_Command_Blink_Stop;
            lighting_command_blink_warn(
                &pObject->Lighting_Command, BACNET_LIGHTS_WARN_OFF, &blink);
            halted = false;
        } else {
            /* the value 0.0% written at the specified priority immediately */
            Present_Value_Set(pObject, 0.0, priority);
            Lighting_Command_Transition_Default(pObject, priority, 0.0);
            halted = false;
        }
    } else {
        Present_Value_Set(pObject, 0.0, priority);
    }
    if (halted) {
        Lighting_Command_Track_Present_If_Stopped(pObject);
    }
}

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Relinquish(struct object_data *pObject, unsigned priority)
{
    bool status = false;
    uint8_t old_priority, new_priority;
    float value;

    if (pObject) {
        old_priority = Present_Value_Priority(pObject);
        status = Present_Value_Relinquish(pObject, priority);
        new_priority = Present_Value_Priority(pObject);
        if (status && (old_priority != new_priority)) {
            value = Priority_Array_Next_Value(pObject, 0);
            /* we have priority - configure the Lighting Command */
            Lighting_Command_Transition_Default(pObject, new_priority, value);
        }
    }
}

/**
 * @brief Set the lighting command if the priority is active
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Warn_Relinquish(struct object_data *pObject, unsigned priority)
{
    uint8_t current_priority;
    BACNET_LIGHTING_COMMAND_WARN_DATA blink;
    bool halted;

    if (!pObject) {
        return;
    }
    halted = Lighting_Command_Halt_Egress(pObject, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        Lighting_Command_Trim_Apply(pObject, priority);
        if ((Priority_Array_Active(pObject, priority - 1)) &&
            (!is_float_equal(
                Priority_Array_Value(pObject, priority - 1), 0.0)) &&
            /* priority is 1..16. Start the search at the next lower
               slot so the active slot being relinquished is skipped. */
            (is_float_equal(
                Priority_Array_Next_Value(pObject, priority), 0.0)) &&
            pObject->Blink_Warn_Enable) {
            /* The blink-warn notification shall not occur,
                and the value at the specified priority shall be
                relinquished immediately if any of the following
                conditions occur:
                (a) Blink_Warn_Enable is FALSE, or
                (b) The Present_Value is 0.0%, or
                (c) The Present_Value would not evaluate to 0.0% after
                    the priority slot is relinquished. */
            lighting_command_blink_copy(&pObject->Lighting_Command, &blink);
            /* hold the lights at the current level during egress */
            blink.On_Value =
                lighting_command_tracking_value_get(&pObject->Lighting_Command);
            /* egress ends at the held level. The slot action and the
               move to the priority in effect follow in the timer. */
            blink.End_Value = blink.On_Value;
            blink.Duration = pObject->Egress_Time_Seconds * 1000UL;
            blink.Priority = priority;
            blink.Callback = Lighting_Command_Blink_Stop;
            lighting_command_blink_warn(
                &pObject->Lighting_Command, BACNET_LIGHTS_WARN_RELINQUISH,
                &blink);
            halted = false;
        } else {
            /* the value at the specified priority shall be
               relinquished immediately */
            Lighting_Command_Relinquish(pObject, priority);
        }
    } else {
        Present_Value_Relinquish(pObject, priority);
    }
    if (halted) {
        Lighting_Command_Track_Present_If_Stopped(pObject);
    }
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to a value equal to the
 *  Tracking_Value plus the step-increment at the specified priority.
 *  The step-up operation is implemented by writing the Tracking_Value
 *  plus step-increment to the specified slot in the priority array.
 *  If the result of the addition is greater than 100.0%, the value
 *  shall be set to 100.0%.
 *  If the starting level of Tracking_Value is 0.0%, then this
 *  operation is ignored.
 *
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 * @param operation [in] BACnet lighting operation
 * @param step_increment [in] BACnet lighting step increment value
 */
static void Lighting_Command_Step_Up_On(
    struct object_data *pObject,
    unsigned priority,
    BACNET_LIGHTING_OPERATION operation,
    float step_increment)
{
    unsigned current_priority;
    float value;

    if (!pObject) {
        return;
    }
    value = lighting_command_tracking_value_get(&pObject->Lighting_Command);
    if (operation == BACNET_LIGHTS_STEP_UP) {
        if (is_float_equal(value, 0.0)) {
            /* If the starting level of Tracking_Value is 0.0%,
            then this operation is ignored. */
            return;
        }
    }
    if (isless(step_increment, 0.0)) {
        /* ignore negative step increments for step-up operation */
        return;
    }
    value += step_increment;
    if (isgreater(value, 100.0)) {
        value = 100.0;
    }
    (void)Lighting_Command_Halt_Egress(pObject, priority);
    Present_Value_Set(pObject, value, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        /* we have priority - configure the Lighting Command */
        Lighting_Command_Trim_Apply(pObject, priority);
        lighting_command_step(
            &pObject->Lighting_Command, operation, step_increment);
    }
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to a value equal to the
 *  Tracking_Value minus the step-increment at the specified priority.
 *  The step-down operation is implemented by writing the Tracking_Value
 *  minus step-increment to the specified slot in the priority array.
 *  If the result of the addition is less than 1.0%, the value
 *  shall be set to 1.0%.
 *  If the starting level of Tracking_Value is 0.0%, then this
 *  operation is ignored.
 *
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 * @param operation [in] BACnet lighting operation
 * @param step_increment [in] BACnet lighting step increment value
 */
static void Lighting_Command_Step_Down_Off(
    struct object_data *pObject,
    unsigned priority,
    BACNET_LIGHTING_OPERATION operation,
    float step_increment)
{
    unsigned current_priority;
    float value;

    if (!pObject) {
        return;
    }
    value = lighting_command_tracking_value_get(&pObject->Lighting_Command);
    if (is_float_equal(value, 0.0)) {
        /* If the starting level of Tracking_Value is 0.0%,
        then this operation is ignored. */
        return;
    }
    if (isless(step_increment, 0.0)) {
        /* ignore negative step increments for step-down operation */
        return;
    }
    value -= step_increment;
    if (operation == BACNET_LIGHTS_STEP_DOWN) {
        if (isless(value, 1.0)) {
            value = 1.0;
        }
    } else if (operation == BACNET_LIGHTS_STEP_OFF) {
        if (isless(value, 0.0)) {
            value = 0.0;
        }
    }
    (void)Lighting_Command_Halt_Egress(pObject, priority);
    Present_Value_Set(pObject, value, priority);
    current_priority = Present_Value_Priority(pObject);
    if (priority <= current_priority) {
        /* we have priority - configure the Lighting Command */
        Lighting_Command_Trim_Apply(pObject, priority);
        lighting_command_step(
            &pObject->Lighting_Command, operation, step_increment);
    }
}

#if (BACNET_PROTOCOL_REVISION >= 28)
/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to the value of the Last_On_Value property.
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Restore_On(struct object_data *pObject, unsigned priority)
{
    float value;

    if (!pObject) {
        return;
    }
    value = lighting_command_last_on_value_get(&pObject->Lighting_Command);
    Lighting_Command_Transition_Default(pObject, priority, value);
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to the value of the Default_On_Value
 *  property.
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Default_On(struct object_data *pObject, unsigned priority)
{
    float value;

    if (!pObject) {
        return;
    }
    value = lighting_command_default_on_value_get(&pObject->Lighting_Command);
    Lighting_Command_Transition_Default(pObject, priority, value);
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to toggle its Last_On_Value
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Toggle_Restore(struct object_data *pObject, unsigned priority)
{
    float present_value, toggle_value;

    if (!pObject) {
        return;
    }
    present_value = Priority_Array_Next_Value(pObject, 0);
    if (is_float_equal(present_value, 0.0)) {
        /* Prior to the execution of this command, if Present_Value is 0.0%,
           write the Last_On_Value to the specified slot in the priority
           array. */
        toggle_value =
            lighting_command_last_on_value_get(&pObject->Lighting_Command);
    } else {
        /* Prior to the execution of this command, if Present_Value is not 0.0%,
           write 0.0% to the specified slot in the priority array. */
        toggle_value = 0.0f;
    }
    Lighting_Command_Transition_Default(pObject, priority, toggle_value);
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Commands Present_Value to change its “default on” level
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Toggle_Default(struct object_data *pObject, unsigned priority)
{
    float present_value, toggle_value;

    if (!pObject) {
        return;
    }
    present_value = Priority_Array_Next_Value(pObject, 0);
    if (is_float_equal(present_value, 0.0)) {
        /* Prior to the execution of this command, if Present_Value is 0.0%,
           write the Default_On_Value to the specified slot in the priority
           array. */
        toggle_value =
            lighting_command_default_on_value_get(&pObject->Lighting_Command);
    } else {
        /* Prior to the execution of this command, if Present_Value is not 0.0%,
           write 0.0% to the specified slot in the priority array. */
        toggle_value = 0.0f;
    }
    Lighting_Command_Transition_Default(pObject, priority, toggle_value);
}
#endif

/**
 * For a given object instance-number, sets the present-value at a given
 * priority 1..16.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - floating point analog value
 * @param  priority - priority 1..16
 *
 * @return  true if values are within range and present-value is set.
 */
bool Lighting_Output_Present_Value_Set(
    uint32_t object_instance, float value, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (priority && (priority <= BACNET_MAX_PRIORITY) &&
            (priority != 6 /* reserved */)) {
            /*  Note: Writing a special value has the same effect as writing
                the corresponding lighting command and is subject to the same
                restrictions. The special value itself is not written to the
                priority array. */
            if (is_float_equal(value, BACNET_LIGHTING_SPECIAL_VALUE_WARN)) {
                /* Provides the same functionality as the
                   WARN lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr, "LO[%u]: Present-Value@%u Warn\n",
                    object_instance, priority);
                Lighting_Command_Warn(pObject, priority);
                status = true;
            } else if (is_float_equal(
                           value,
                           BACNET_LIGHTING_SPECIAL_VALUE_WARN_RELINQUISH)) {
                /* Provides the same functionality as the
                   WARN_RELINQUISH lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Warn-Relinquish\n",
                    object_instance, priority);
                Lighting_Command_Warn_Relinquish(pObject, priority);
                status = true;
            } else if (is_float_equal(
                           value, BACNET_LIGHTING_SPECIAL_VALUE_WARN_OFF)) {
                /* Provides the same functionality as the
                   WARN_OFF lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Warn-Off\n", object_instance,
                    priority);
                Lighting_Command_Warn_Off(pObject, priority);
                status = true;
#if (BACNET_PROTOCOL_REVISION >= 28)
            } else if (is_float_equal(
                           value, BACNET_LIGHTING_SPECIAL_VALUE_RESTORE_ON)) {
                /* Provides the same functionality as the
                   RESTORE_ON lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Restore-On\n", object_instance,
                    priority);
                Lighting_Command_Restore_On(pObject, priority);
                status = true;
            } else if (is_float_equal(
                           value, BACNET_LIGHTING_SPECIAL_VALUE_DEFAULT_ON)) {
                /* Provides the same functionality as the
                   DEFAULT_ON lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Default-On\n", object_instance,
                    priority);
                Lighting_Command_Default_On(pObject, priority);
                status = true;
            } else if (is_float_equal(
                           value,
                           BACNET_LIGHTING_SPECIAL_VALUE_TOGGLE_RESTORE)) {
                /* Provides the same functionality as the
                   TOGGLE_RESTORE lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Toggle-Restore\n",
                    object_instance, priority);
                Lighting_Command_Toggle_Restore(pObject, priority);
                status = true;
            } else if (is_float_equal(
                           value,
                           BACNET_LIGHTING_SPECIAL_VALUE_TOGGLE_DEFAULT)) {
                /* Provides the same functionality as the
                   TOGGLE_DEFAULT lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u Toggle-Default\n",
                    object_instance, priority);
                Lighting_Command_Toggle_Default(pObject, priority);
                status = true;
#endif
            } else if (
                isgreaterequal(value, 0.0) && islessequal(value, 100.0)) {
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr, "LO[%u]: Present-Value@%u %0.2f\n",
                    object_instance, priority, (double)value);
                (void)Lighting_Command_Halt_Egress(pObject, priority);
                Present_Value_Set(pObject, value, priority);
                Lighting_Command_Transition_Default(pObject, priority, value);
                status = true;
            } else {
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Present-Value@%u %0.2f out-of-range\n",
                    object_instance, priority, (double)value);
            }
        }
    }

    return status;
}

/**
 * For a given object instance-number, writes the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to write
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Present_Value_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;

    if (priority == 6) {
        /* Command priority 6 is reserved for use by Minimum On/Off
            algorithm and may not be used for other purposes in any
            object. */
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    } else if ((priority > 0) && (priority <= BACNET_MAX_PRIORITY)) {
        status =
            Lighting_Output_Present_Value_Set(object_instance, value, priority);
        if (!status) {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief Determine if a priority-array slot is relinquished
 * @param object_instance [in] BACnet network port object instance number
 * @param  priority - priority-array index value 1..16
 * @return true if the priority-array slot is relinquished
 */
bool Lighting_Output_Priority_Array_Relinquished(
    uint32_t object_instance, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if ((priority >= 1) && (priority <= BACNET_MAX_PRIORITY)) {
            if (!Priority_Array_Active(pObject, priority - 1)) {
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief For a given object instance-number, determines the
 *  priority-array value
 * @param object_instance - object-instance number
 * @param priority - priority-array index value 1..16
 * @return priority-array value of the object
 */
float Lighting_Output_Priority_Array_Value(
    uint32_t object_instance, unsigned priority)
{
    float value = 0.0f;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if ((priority >= 1) && (priority <= BACNET_MAX_PRIORITY)) {
            value = pObject->Priority_Array[priority - 1];
        }
    }

    return value;
}

/**
 * For a given object instance-number, relinquishes the present-value
 * at a given priority 1..16.
 *
 * @param  object_instance - object-instance number of the object
 * @param  priority - priority 1..16
 *
 * @return true if the object exists
 */
bool Lighting_Output_Present_Value_Relinquish(
    uint32_t object_instance, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = true;
        Lighting_Command_Relinquish(pObject, priority);
    }

    return status;
}

/**
 * @brief For a given object instance-number, relinquishes the present-value
 * at every priority 1..16.
 * @param  object_instance - object-instance number of the object
 * @return  true if values are within range and present-value is set.
 */
bool Lighting_Output_Present_Value_Relinquish_All(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        Present_Value_Relinquish_All(pObject);
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, relinquishes the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to write
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Present_Value_Relinquish_Write(
    uint32_t object_instance,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;

    if (priority == 6) {
        /* Command priority 6 is reserved for use by Minimum On/Off
            algorithm and may not be used for other purposes in any
            object. */
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    } else if ((priority > 0) && (priority <= BACNET_MAX_PRIORITY)) {
        status =
            Lighting_Output_Present_Value_Relinquish(object_instance, priority);
        if (!status) {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * For a given object instance-number, loads the object-name into
 * a characterstring. Note that the object name must be unique
 * within this device.
 *
 * @param  object_instance - object-instance number of the object
 * @param  object_name - holds the object-name retrieved
 *
 * @return  true if object-name was retrieved
 */
bool Lighting_Output_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;
    struct object_data *pObject;
    int len = 0;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_to_characterstring(
            object_name, &pObject->Object_Name);
        if (!status) {
            len = characterstring_utf8_snprintf(
                object_name, "LIGHTING-OUTPUT-%lu",
                (unsigned long)object_instance);
            if (len > 0) {
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets a BACnet character string
 *  by referencing an ANSI C string.
 * @note The object name must be unique within this device.
 * @param object_instance object-instance number of the object
 * @param new_name Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if object-name was set
 */
bool Lighting_Output_Name_Set(uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_set(&pObject->Object_Name, new_name);
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets the object-name
 *  by duplicating (copying) an ANSI C string.
 * @note The object name must be unique within this device.
 * @param object_instance object-instance number of the object
 * @param new_name ANSI C string to copy, or NULL to clear it.
 * @return true if object-name was set. The object-name is unchanged on
 *  failure (object not found, string too long, or out of memory).
 */
bool Lighting_Output_Name_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Object_Name, new_name, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Return the object name C string
 * @param object_instance [in] BACnet object instance number
 * @return object name or NULL if not found
 */
const char *Lighting_Output_Name_ASCII(uint32_t object_instance)
{
    const char *name = NULL;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        name = bacnet_character_cstring_value_const(&pObject->Object_Name);
    }

    return name;
}

/**
 * For a given object instance-number, returns the description
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return description text or NULL if not found
 */
const char *Lighting_Output_Description(uint32_t object_instance)
{
    const char *name = NULL;
    const struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        name =
            bacnet_character_cstring_value_default(&pObject->Description, "");
    }

    return name;
}

/**
 * @brief For a given object instance-number, sets a BACnet character string
 *  by referencing an ANSI C string.
 * @param object_instance object-instance number of the object
 * @param new_name Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if description was set
 */
bool Lighting_Output_Description_Set(
    uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_set(&pObject->Description, new_name);
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets the description
 *  by duplicating (copying) an ANSI C string.
 * @param object_instance object-instance number of the object
 * @param new_name ANSI C string to copy, or NULL to clear it.
 * @return true if description was set. The description is unchanged on
 *  failure (object not found, string too long, or out of memory).
 */
bool Lighting_Output_Description_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Description, new_name, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Set the lighting command if the priority is active
 * @details Stops any FADE_TO or RAMP_TO command in progress
 *  at the specified priority and writes the current value of
 *  Tracking_Value to that slot in the priority array and sets
 *  In_Progress to IDLE.
 *  Cancels any WARN_RELINQUISH or WARN_OFF command in progress
 *  at the specified priority and cancels the blink-warn egress
 *  timer. The value in the priority array at the specified
 *  priority remains unchanged.
 *  If there is no fade, ramp, or warn command currently executing
 *  at the specified priority, then this operation is ignored.
 * @param object [in] BACnet object instance
 * @param priority [in] BACnet priority array value 1..16
 */
static void
Lighting_Command_Stop(struct object_data *pObject, unsigned priority)
{
    unsigned current_priority;
    float value;

    if (!pObject) {
        return;
    }
    current_priority = Present_Value_Priority(pObject);
    if (priority == current_priority) {
        if (lighting_command_active(&pObject->Lighting_Command)) {
            /* fade, ramp, or warn command is currently
               executing at the specified priority.
               A warning leaves the slot unchanged. */
            if (!lighting_command_blink_egress_active(
                    &pObject->Lighting_Command)) {
                value = lighting_command_tracking_value_get(
                    &pObject->Lighting_Command);
                Present_Value_Set(pObject, value, priority);
            }
            /* configure the Lighting Command */
            lighting_command_stop(&pObject->Lighting_Command);
        }
    }
}

/**
 * For a given object instance-number, sets the object-name
 *
 * @param  wp_data - WriteProperty data containing the object instance
 *  and target value.
 * @param  cstring - holds the object-name to be set
 *
 * @return true if object-name was set
 */
static bool Lighting_Output_Object_Name_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_valid(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Object_Name, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * For a given object instance-number, sets the description property value
 *
 * @param  wp_data - WriteProperty data containing the object instance
 *  and target value.
 * @param  cstring - holds the description to be set
 *
 * @return true if description was set
 */
static bool Lighting_Output_Description_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_valid(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Description, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * For a given object instance-number, writes the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to write
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Lighting_Command_Write(
    uint32_t object_instance,
    const BACNET_LIGHTING_COMMAND *value,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    unsigned priority;

    if (!value) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return status;
    }
    if (value->use_priority) {
        priority = value->priority;
        if ((priority < BACNET_MIN_PRIORITY) ||
            (priority > BACNET_MAX_PRIORITY)) {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
            return status;
        }
    }
    if (value->operation >= BACNET_LIGHTS_RESERVED_MIN) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return status;
    }
    status = Lighting_Output_Lighting_Command_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * For a given object instance-number, gets the lighting-command.
 *
 * @note The Lighting_Command property shall indicate the last written
 *  value or NONE if it has not yet been written.
 *
 * @param object_instance - object-instance number of the object
 * @param value - holds the lighting command value
 *
 * @return true if lighting command was retrieved
 */
bool Lighting_Output_Lighting_Command(
    uint32_t object_instance, BACNET_LIGHTING_COMMAND *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = lighting_command_copy(value, &pObject->Last_Lighting_Command);
    }

    return status;
}

/**
 * For a given object instance-number, sets the lighting-command.
 *
 * @param object_instance - object-instance number of the object
 * @param value - holds the lighting command value
 *
 * @return  true if lighting command was set
 */
bool Lighting_Output_Lighting_Command_Set(
    uint32_t object_instance, const BACNET_LIGHTING_COMMAND *value)
{
    bool status = false;
    struct object_data *pObject;
    unsigned priority;
    float ramp_rate, step_increment;
    uint32_t fade_time;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (value->use_priority) {
            priority = value->priority;
        } else {
            priority = pObject->Lighting_Command_Default_Priority;
        }
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr, "LO[%u]: Lighting-Command@%u: %s\n",
            object_instance, priority,
            bactext_lighting_operation_name(value->operation));
        switch (value->operation) {
            case BACNET_LIGHTS_NONE:
                status = true;
                break;
            case BACNET_LIGHTS_FADE_TO:
                if (!value->use_target_level) {
                    /* Error if the Target_Level is not specified */
                    break;
                }
                if (value->use_fade_time) {
                    fade_time = value->fade_time;
                } else {
                    fade_time = pObject->Default_Fade_Time;
                }
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Fade-To "
                    "Target=%f Fade=%u\n",
                    object_instance, priority, (double)value->target_level,
                    (unsigned)fade_time);
                Lighting_Command_Fade_To(
                    pObject, priority, value->target_level, fade_time);
                status = true;
                break;
            case BACNET_LIGHTS_RAMP_TO:
                if (!value->use_target_level) {
                    /* Error if the Target_Level is not specified */
                    break;
                }
                if (value->use_ramp_rate) {
                    ramp_rate = value->ramp_rate;
                } else {
                    ramp_rate = pObject->Default_Ramp_Rate;
                }
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Ramp-To "
                    "Target=%f Ramp-Rate=%f\n",
                    object_instance, priority, (double)value->target_level,
                    (double)ramp_rate);
                Lighting_Command_Ramp_To(
                    pObject, priority, value->target_level, ramp_rate);
                status = true;
                break;
            case BACNET_LIGHTS_STEP_UP:
            case BACNET_LIGHTS_STEP_ON:
                if (value->use_step_increment) {
                    step_increment = value->step_increment;
                } else {
                    step_increment = pObject->Default_Step_Increment;
                }
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Step "
                    "Step-Increment=%f\n",
                    object_instance, priority, (double)step_increment);
                Lighting_Command_Step_Up_On(
                    pObject, priority, value->operation, step_increment);
                status = true;
                break;
            case BACNET_LIGHTS_STEP_DOWN:
            case BACNET_LIGHTS_STEP_OFF:
                if (value->use_step_increment) {
                    step_increment = value->step_increment;
                } else {
                    step_increment = pObject->Default_Step_Increment;
                }
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Step "
                    "Step-Increment=%f\n",
                    object_instance, priority, (double)step_increment);
                Lighting_Command_Step_Down_Off(
                    pObject, priority, value->operation, step_increment);
                status = true;
                break;
            case BACNET_LIGHTS_WARN:
                /* Provides the same functionality as the
                   WARN lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Warn\n", object_instance,
                    priority);
                Lighting_Command_Warn(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_WARN_OFF:
                /* Provides the same functionality as the
                   WARN_OFF lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Warn-Off\n", object_instance,
                    priority);
                Lighting_Command_Warn_Off(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_WARN_RELINQUISH:
                /* Provides the same functionality as the
                   WARN_RELINQUISH lighting command. */
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Warn-Relinquish\n",
                    object_instance, priority);
                Lighting_Command_Warn_Relinquish(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_STOP:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Stop\n", object_instance,
                    priority);
                Lighting_Command_Stop(pObject, priority);
                status = true;
                break;
#if (BACNET_PROTOCOL_REVISION >= 28)
            case BACNET_LIGHTS_RESTORE_ON:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Restore-On\n", object_instance,
                    priority);
                Lighting_Command_Restore_On(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_DEFAULT_ON:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Default-On\n", object_instance,
                    priority);
                Lighting_Command_Default_On(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_TOGGLE_RESTORE:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Toggle-Restore\n",
                    object_instance, priority);
                Lighting_Command_Toggle_Restore(pObject, priority);
                status = true;
                break;
            case BACNET_LIGHTS_TOGGLE_DEFAULT:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u Toggle-Default\n",
                    object_instance, priority);
                Lighting_Command_Toggle_Default(pObject, priority);
                status = true;
                break;
#endif
            default:
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "LO[%u]: Lighting-Command@%u %u out-of-range\n",
                    object_instance, priority, value->operation);
                break;
        }
        if (status) {
            lighting_command_copy(&pObject->Last_Lighting_Command, value);
        }
    }

    return status;
}

/**
 * @brief For a given object instance-number, refreshes the tracking-value
 * to the current lighting command value.
 * @param object_instance - object-instance number of the object
 * @return  true if lighting command was set
 */
bool Lighting_Output_Lighting_Command_Refresh(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_refresh(&pObject->Lighting_Command);
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the in-progress property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the in-progress value of this object instance.
 */
BACNET_LIGHTING_IN_PROGRESS
Lighting_Output_In_Progress(uint32_t object_instance)
{
    BACNET_LIGHTING_IN_PROGRESS value = BACNET_LIGHTING_IDLE;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = lighting_command_in_progress_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * For a given object instance-number, sets the in-progress value of the
 * object.
 *
 * @param object_instance - object-instance number of the object
 * @param in_progress - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_In_Progress_Set(
    uint32_t object_instance, BACNET_LIGHTING_IN_PROGRESS in_progress)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_in_progress_set(
            &pObject->Lighting_Command, in_progress);
    }

    return status;
}

/**
 * For a given object instance-number, gets the tracking-value property
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the tracking-value of this object instance.
 */
float Lighting_Output_Tracking_Value(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = lighting_command_tracking_value_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * For a given object instance-number, sets the in-progress value of the
 * object.
 *
 * @param object_instance - object-instance number of the object
 * @param in_progress - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Tracking_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_tracking_value_set(&pObject->Lighting_Command, value);
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the blink-warn-enable
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the blink-warn-enable property value of this object
 */
bool Lighting_Output_Blink_Warn_Enable(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Blink_Warn_Enable;
    }

    return value;
}

/**
 * For a given object instance-number, sets the blink-warn-enable
 * property value in the object.
 *
 * @param object_instance - object-instance number of the object
 * @param enable - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Blink_Warn_Enable_Set(
    uint32_t object_instance, bool enable)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Blink_Warn_Enable = enable;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, sets the blink-warn-enable
 * property value in the object.
 *
 * @param object_instance - object-instance number of the object
 * @param off_value - the value during the blinking when OFF: 0.0%..99.9%
 * @param interval - the amount of milliseconds between blinks: 0..65535
 * @param count - number of blinks: 1..65534, or 0 or 65535 to blink
 *  until the Egress_Time expires
 * @note Blinking starts when a WARN, WARN_OFF, or WARN_RELINQUISH
 *  is executed. After count blinks, the lights are held at the current
 *  level until the Egress_Time expires. A WARN operation with a limited
 *  count ends after the blinks; with unlimited count it ends after the
 *  Egress_Time.
 * @details Here are some examples:
 *  blink warn - defaults
 *      off_Value = 0.0, interval = 0, count = 65535
 *  blink warn - blink to dimmest instead of off
 *      off_Value = 1.0, interval = 0, count = 65535
 *  blink warn - on/off every 500ms for duration:
 *      off_Value = 0.0, interval = 500, count = 65535
 *  blink warn - on/off 3 times quickly, then hold until egress expires
 *      off_Value = 0.0, interval = 500, count = 3
 *  blink warn - dim down/up 3 times quickly, then hold until egress expires
 *      off_Value = 50.0, interval = 500, count = 3
 * @return true if values are set
 */
bool Lighting_Output_Blink_Warn_Feature_Set(
    uint32_t object_instance,
    float off_value,
    uint16_t interval,
    uint16_t count)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        /* clamp the value */
        if (isless(off_value, 0.0)) {
            off_value = 0.0f;
        } else if (isgreater(off_value, 100.0)) {
            off_value = 100.0f;
        }
        lighting_command_blink_warn_feature_set(
            &pObject->Lighting_Command, off_value, interval, count);
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the blink-warn feature
 * values used by the next WARN, WARN_OFF, or WARN_RELINQUISH.
 *
 * @param object_instance - object-instance number of the object
 * @param off_value - the value during the blinking when OFF: 0.0%..100.0%
 * @param interval - the amount of milliseconds between blinks: 0..65535
 * @param count - number of blinks: 0..65535
 * @return true if the object was found
 */
bool Lighting_Output_Blink_Warn_Feature(
    uint32_t object_instance,
    float *off_value,
    uint16_t *interval,
    uint16_t *count)
{
    bool status = false;
    struct object_data *pObject;
    BACNET_LIGHTING_COMMAND_WARN_DATA blink = { 0 };

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_blink_copy(&pObject->Lighting_Command, &blink);
        if (off_value) {
            *off_value = blink.Off_Value;
        }
        if (interval) {
            *interval = blink.Target_Interval;
        }
        if (count) {
            *count = blink.Target_Count;
        }
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the egress-time
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the egress-time property value of this object
 */
uint32_t Lighting_Output_Egress_Time(uint32_t object_instance)
{
    uint32_t value = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Egress_Time_Seconds;
    }

    return value;
}

/**
 * For a given object instance-number, sets the egress-time
 * property value of the object.
 *
 * @param object_instance - object-instance number of the object
 * @param seconds - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Egress_Time_Set(uint32_t object_instance, uint32_t seconds)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Egress_Time_Seconds = seconds;
        status = true;
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Egress_Time_Write(
    uint32_t object_instance,
    BACNET_UNSIGNED_INTEGER value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if (value <= UINT32_MAX) {
            pObject->Egress_Time_Seconds = value;
            status = true;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * For a given object instance-number, gets the egress-active
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the egress-active property value of this object
 */
bool Lighting_Output_Egress_Active(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value =
            lighting_command_blink_egress_active(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * For a given object instance-number, gets the fade-time
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the fade-time property value of this object
 */
uint32_t Lighting_Output_Default_Fade_Time(uint32_t object_instance)
{
    uint32_t value = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Default_Fade_Time;
    }

    return value;
}

/**
 * For a given object instance-number, sets the fade-time
 * property value of the object.
 *
 * @param object_instance - object-instance number of the object
 * @param milliseconds - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Default_Fade_Time_Set(
    uint32_t object_instance, uint32_t milliseconds)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if ((milliseconds >= 100UL) && (milliseconds <= 86400000UL)) {
            pObject->Default_Fade_Time = milliseconds;
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Default_Fade_Time_Write(
    uint32_t object_instance,
    uint32_t value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if ((value >= 100UL) && (value <= 86400000UL)) {
            pObject->Default_Fade_Time = value;
            status = true;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    }

    return status;
}

/**
 * For a given object instance-number, gets the ramp-rate
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the ramp-rate property value of this object
 */
float Lighting_Output_Default_Ramp_Rate(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Default_Ramp_Rate;
    }

    return value;
}

/**
 * For a given object instance-number, sets the ramp-rate value of the
 * object.
 *
 * @param object_instance - object-instance number of the object
 * @param percent_per_second - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Default_Ramp_Rate_Set(
    uint32_t object_instance, float percent_per_second)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(percent_per_second, 0.1f) &&
            islessequal(percent_per_second, 100.0f)) {
            pObject->Default_Ramp_Rate = percent_per_second;
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  percent_per_second - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Default_Ramp_Rate_Write(
    uint32_t object_instance,
    float percent_per_second,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if (isgreaterequal(percent_per_second, 0.1f) &&
            islessequal(percent_per_second, 100.0f)) {
            pObject->Default_Ramp_Rate = percent_per_second;
            status = true;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    }

    return status;
}

/**
 * For a given object instance-number, gets the default-step-increment
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the default-step-increment property value of this object
 */
float Lighting_Output_Default_Step_Increment(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Default_Step_Increment;
    }

    return value;
}

/**
 * For a given object instance-number, sets the default-step-increment
 * property value of the object.
 *
 * @param object_instance - object-instance number of the object
 * @param step_increment - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Default_Step_Increment_Set(
    uint32_t object_instance, float step_increment)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(step_increment, 0.1f) &&
            islessequal(step_increment, 100.0f)) {
            pObject->Default_Step_Increment = step_increment;
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Default_Step_Increment_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if (isgreaterequal(value, 0.1f) && islessequal(value, 100.0f)) {
            pObject->Default_Step_Increment = value;
            status = true;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    }

    return status;
}

/**
 * For a given object instance-number, gets the
 * lighting-command-default-priority
 * property value
 *
 * @param object_instance - object-instance number of the object
 *
 * @return the lighting-command-default-priority property value of
 * this object
 */
unsigned Lighting_Output_Default_Priority(uint32_t object_instance)
{
    unsigned value = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Lighting_Command_Default_Priority;
    }

    return value;
}

/**
 * @brief For a given object instance-number, gets the minimum-actual-value
 * property value
 * @param object_instance - object-instance number of the object
 * @return the minimum-actual-value property value of this object
 */
float Lighting_Output_Min_Actual_Value(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value =
            lighting_command_min_actual_value_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the minimum-actual-value
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - the minimum-actual-value property value to be set
 * @return true if the minimum-actual-value property value was set
 */
bool Lighting_Output_Min_Actual_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;
    float max_actual_value;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(value, 1.0f) && islessequal(value, 100.0f)) {
            /* Min_Actual_Value shall always be a positive number
               in the range 1.0% to 100.0%.*/
            max_actual_value = lighting_command_max_actual_value_get(
                &pObject->Lighting_Command);
            if (value > max_actual_value) {
                /* Changing Min_Actual_Value to a value greater than
                Max_Actual_Value shall force Max_Actual_Value
                to become equal to Min_Actual_Value. */
                value = max_actual_value;
            }
            lighting_command_min_actual_value_set(
                &pObject->Lighting_Command, value);
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Min_Actual_Value_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    (void)priority;
    status = Lighting_Output_Min_Actual_Value_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief For a given object instance-number, gets the maximum-actual-value
 * property value
 * @param object_instance - object-instance number of the object
 * @return the maximum-actual-value property value of this object
 */
float Lighting_Output_Max_Actual_Value(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value =
            lighting_command_max_actual_value_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the maximum-actual-value
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - the maximum-actual-value property value to be set
 * @return true if the maximum-actual-value property value was set
 */
bool Lighting_Output_Max_Actual_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;
    float min_actual_value;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(value, 1.0f) && islessequal(value, 100.0f)) {
            /* Max_Actual_Value shall always be a positive number
               in the range 1.0% to 100.0%.*/
            min_actual_value = lighting_command_min_actual_value_get(
                &pObject->Lighting_Command);
            if (value < min_actual_value) {
                /* Changing Max_Actual_Value to a value less than
                   Min_Actual_Value shall force Min_Actual_Value
                   to become equal to Max_Actual_Value. */
                lighting_command_min_actual_value_set(
                    &pObject->Lighting_Command, value);
            }
            lighting_command_max_actual_value_set(
                &pObject->Lighting_Command, value);
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Max_Actual_Value_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;

    (void)priority;
    status = Lighting_Output_Max_Actual_Value_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * For a given object instance-number, sets the
 * lighting-command-default-priority property value of the object.
 *
 * @param object_instance - object-instance number of the object
 * @param priority - holds the value to be set
 *
 * @return true if value was set
 */
bool Lighting_Output_Default_Priority_Set(
    uint32_t object_instance, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if ((priority >= BACNET_MIN_PRIORITY) &&
            (priority <= BACNET_MAX_PRIORITY)) {
            pObject->Lighting_Command_Default_Priority = priority;
            status = true;
        }
    }

    return status;
}

/**
 * For a given object instance-number, returns the out-of-service
 * property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  out-of-service property value
 */
bool Lighting_Output_Out_Of_Service(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = lighting_command_out_of_service_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * For a given object instance-number, sets the out-of-service property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - boolean out-of-service value
 *
 * @return true if the out-of-service property value was set
 */
void Lighting_Output_Out_Of_Service_Set(uint32_t object_instance, bool value)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_out_of_service_set(&pObject->Lighting_Command, value);
    }
}

/**
 * For a given object instance-number, returns the relinquish-default
 * property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  relinquish-default property value
 */
float Lighting_Output_Relinquish_Default(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    value = Relinquish_Default_Value(pObject);

    return value;
}

/**
 * For a given object instance-number, sets the relinquish-default
 * property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - floating point relinquish-default value
 *
 * @return true if the relinquish-default property value was set
 */
bool Lighting_Output_Relinquish_Default_Set(
    uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(value, 0.0) && islessequal(value, 100.0)) {
            pObject->Relinquish_Default = value;
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Relinquish_Default_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if (isgreaterequal(value, 0.0) && islessequal(value, 100.0)) {
            pObject->Relinquish_Default = value;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_OBJECT;
        *error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the last-on-value
 * property value
 * @param  object_instance - object-instance number of the object
 * @return  last-on-value property value
 */
float Lighting_Output_Last_On_Value(uint32_t object_instance)
{
    float value = 100.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = lighting_command_last_on_value_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the last-on-value
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - floating point last-on-value value
 * @return true if the last-on-value property value was set
 */
bool Lighting_Output_Last_On_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(value, 1.0) && islessequal(value, 100.0)) {
            lighting_command_last_on_value_set(
                &pObject->Lighting_Command, value);
            status = true;
        }
    }

    return status;
}

/**
 * @brief Handle a WriteProperty to the last-on-value property value
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 * @return  true if values are within range and property value is set.
 */
static bool Lighting_Output_Last_On_Value_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status;

    (void)priority;
    status = Lighting_Output_Last_On_Value_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the default-on-value
 * property value
 * @param  object_instance - object-instance number of the object
 * @return  default-on-value property value
 */
float Lighting_Output_Default_On_Value(uint32_t object_instance)
{
    float value = 100.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value =
            lighting_command_default_on_value_get(&pObject->Lighting_Command);
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the default-on-value
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - floating point default-on-value value
 * @return true if the default-on-value property value was set
 */
bool Lighting_Output_Default_On_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (isgreaterequal(value, 1.0) && islessequal(value, 100.0)) {
            lighting_command_default_on_value_set(
                &pObject->Lighting_Command, value);
            status = true;
        }
    }

    return status;
}

/**
 * @brief Handle a WriteProperty to the default-on-value property value
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 * @return  true if values are within range and property value is set.
 */
static bool Lighting_Output_Default_On_Value_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status;

    (void)priority;
    status = Lighting_Output_Default_On_Value_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the high-end-trim
 * property value
 * @param  object_instance - object-instance number of the object
 * @return  high=end-trim property value
 */
float Lighting_Output_High_End_Trim(uint32_t object_instance)
{
    float value = 100.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->High_End_Trim;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the high-end-trim
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - floating point high-end-trim value
 * @return true if the high-end-trim property value was set
 */
bool Lighting_Output_High_End_Trim_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        /* High_End_Trim shall always be a positive number
           in the normalized range 1.0% to 100.0%. */
        if (isgreaterequal(value, 1.0) && islessequal(value, 100.0)) {
            pObject->High_End_Trim = value;
            Lighting_Command_Trim_Apply(
                pObject, Present_Value_Priority(pObject));
            lighting_command_refresh(&pObject->Lighting_Command);
            status = true;
        }
    }

    return status;
}

/**
 * @brief Handle a WriteProperty to the high-end-trim property value
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 * @return  true if values are within range and property value is set.
 */
static bool Lighting_Output_High_End_Trim_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status;

    (void)priority;
    status = Lighting_Output_High_End_Trim_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the low-end-trim
 * property value
 * @param  object_instance - object-instance number of the object
 * @return  low-end-trim property value
 */
float Lighting_Output_Low_End_Trim(uint32_t object_instance)
{
    float value = 100.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Low_End_Trim;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the low-end-trim
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - floating point low-end-trim value
 * @return true if the low-end-trim property value was set
 */
bool Lighting_Output_Low_End_Trim_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        /* Low_End_Trim shall always be a positive number
           in the normalized range 1.0% to 100.0%. */
        if (isgreaterequal(value, 1.0) && islessequal(value, 100.0)) {
            pObject->Low_End_Trim = value;
            Lighting_Command_Trim_Apply(
                pObject, Present_Value_Priority(pObject));
            lighting_command_refresh(&pObject->Lighting_Command);
            status = true;
        }
    }

    return status;
}

/**
 * @brief Handle a WriteProperty to the low-end-trim property value
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 * @return  true if values are within range and property value is set.
 */
static bool Lighting_Output_Low_End_Trim_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status;

    (void)priority;
    status = Lighting_Output_Low_End_Trim_Set(object_instance, value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the trim-fade-time
 * property value
 * @param  object_instance - object-instance number of the object
 * @return  trim-fade-time property value
 */
uint32_t Lighting_Output_Trim_Fade_Time(uint32_t object_instance)
{
    uint32_t value = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Trim_Fade_Time;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the trim-fade-time
 * property value
 * @param object_instance - object-instance number of the object
 * @param value - trim-fade-time value
 * @return true if the trim-fade-time property value was set
 */
bool Lighting_Output_Trim_Fade_Time_Set(
    uint32_t object_instance, uint32_t value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (value <= 86400000UL) {
            /* The range of allowable fade-time values
               is 0 ms to 86400000 ms (1 day) inclusive. */
            pObject->Trim_Fade_Time = value;
            Lighting_Command_Trim_Apply(
                pObject, Present_Value_Priority(pObject));
            lighting_command_refresh(&pObject->Lighting_Command);
            status = true;
        }
    }

    return status;
}

/**
 * @brief Handle a WriteProperty to the trim-fade-time property value
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 * @return  true if values are within range and property value is set.
 */
static bool Lighting_Output_Trim_Fade_Time_Write(
    uint32_t object_instance,
    float value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status;

    (void)priority;
    status =
        Lighting_Output_Trim_Fade_Time_Set(object_instance, (uint32_t)value);
    if (!status) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }

    return status;
}

/**
 * @brief Set the overridden state of the lighting output
 * @note For HOA (hand off-auto) control where the override
 * is permanent and prevents lighting-command or present-value
 * control of the output.
 * @param object_instance [in] BACnet object instance
 * @param value [in] new value to set
 * @return true if successful, false if not
 */
bool Lighting_Output_Overridden_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_override_set(&pObject->Lighting_Command, value);
        status = true;
    }

    return status;
}

/**
 * @brief Set the overridden state of the lighting output and ramp to a value
 * @note For HOA (hand off-auto) control where the override
 * is permanent and prevents lighting-command or present-value
 * control of the output.
 * @param object_instance [in] BACnet object instance
 * @param value [in] new value to set
 * @param ramp_rate [in] ramp rate to apply
 * @return true if successful, false if not
 */
bool Lighting_Output_Overridden_Ramp(
    uint32_t object_instance, float value, float ramp_rate)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_override_ramp(
            &pObject->Lighting_Command, value, ramp_rate);
        status = true;
    }

    return status;
}

/**
 * @brief Clear the overridden state of the lighting output
 * @note For HOA (hand off-auto) control where the override
 * is permanent and prevents lighting-command or present-value
 * control of the output.
 * @param object_instance [in] BACnet object instance
 * @return true if successful, false if not
 */
bool Lighting_Output_Overridden_Clear(uint32_t object_instance)
{
    bool status = false;
    float value;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = Priority_Array_Next_Value(pObject, 0);
        lighting_command_override_clear(&pObject->Lighting_Command, value);
        status = true;
    }

    return status;
}

/**
 * @brief Set the overridden state of the lighting output
 * @note For HOA (hand off-auto) control where the override
 * is temporary until the next lighting-command or present-value
 * is received from BACnet services.
 * @param object_instance [in] BACnet object instance
 * @param value [in] new value to set
 * @return true if successful, false if not
 */
bool Lighting_Output_Overridden_Momentary(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        /* set the override */
        lighting_command_override_momentary(&pObject->Lighting_Command, value);
        status = true;
    }

    return status;
}

/**
 * @brief Check if the lighting output is overridden
 * @note From 135-2024-12.54.9 Status_Flags
 *  OVERRIDDEN Logical TRUE (1) if the point has been overridden
 *             by some mechanism local to the BACnet device.
 *             In this context, "overridden" is taken to mean
 *             that the Present_Value property is not changeable
 *             through BACnet services. Otherwise, the value is
 *             logical FALSE (0).
 *
 * @param object_instance [in] BACnet object instance
 * @return true if overridden, false if not
 */
bool Lighting_Output_Overridden_Status(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        status = lighting_command_overridden_status(&pObject->Lighting_Command);
    }

    return status;
}

/**
 * For a given object instance-number, gets the property value
 *
 * @param object_instance - object-instance number of the object
 * @return property value
 */
BACNET_LIGHTING_TRANSITION Lighting_Output_Transition(uint32_t object_instance)
{
    BACNET_LIGHTING_TRANSITION value = BACNET_LIGHTING_TRANSITION_NONE;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Transition;
    }

    return value;
}

/**
 * For a given object instance-number, sets the property value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - BACNET_COLOR_TRANSITION
 * @return  true if values are within range and value is set.
 */
bool Lighting_Output_Transition_Set(
    uint32_t object_instance, BACNET_LIGHTING_TRANSITION value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (value <= BACNET_LIGHTING_TRANSITION_PROPRIETARY_MAX) {
            pObject->Transition = value;
            status = true;
        }
    }

    return status;
}

/**
 * Handle a WriteProperty to a specific property.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - property value to be written
 * @param  priority - priority-array index value 1..16
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Lighting_Output_Transition_Write(
    uint32_t object_instance,
    uint32_t value,
    uint8_t priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        (void)priority;
        if (value < BACNET_LIGHTING_TRANSITION_PROPRIETARY_MAX) {
            pObject->Transition = value;
            status = true;
        } else {
            *error_class = ERROR_CLASS_PROPERTY;
            *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
    } else {
        *error_class = ERROR_CLASS_OBJECT;
        *error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * For a given object instance-number, returns the color-override
 * property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return color-override property value
 */
bool Lighting_Output_Color_Override(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Color_Override;
    }

    return value;
}

/**
 * For a given object instance-number, sets the color-override
 * property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - color-override boolean value
 *
 * @return true if the color-override property value was set
 */
bool Lighting_Output_Color_Override_Set(uint32_t object_instance, bool value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Color_Override = value;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the property value
 *
 * This property, of type BACnetObjectIdentifier, when present,
 * shall specify the object identifier of a Color or Color Temperature
 * object within the same device that controls the color aspects
 * of this Lighting Output. If the object instance portion of
 * the object identifier has the value 4194303, then there is no color
 * companion object associated with this output. In that case the
 * applicable color or color temperature shall be a local matter.
 *
 * @param object_instance - object-instance number of the object
 * @param value - holds the property value
 *
 * @return true if property was retrieved
 */
bool Lighting_Output_Color_Reference(
    uint32_t object_instance, BACNET_OBJECT_ID *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (value) {
            value->type = pObject->Color_Reference.type;
            value->instance = pObject->Color_Reference.instance;
        }
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, sets the property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - property value to set
 *
 * @return  true if property value was set
 */
bool Lighting_Output_Color_Reference_Set(
    uint32_t object_instance, const BACNET_OBJECT_ID *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Color_Reference.type = value->type;
        pObject->Color_Reference.instance = value->instance;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, gets the property value
 *
 * This property, of type BACnetObjectIdentifier, when present, shall
 * specify the object identifier of a Color or Color Temperature
 * object within the same device that controls the color override
 * aspects of this Lighting Output. Color override occurs
 * when the Color_Override property of the Lighting Output is
 * written with TRUE. In this case the Override_Color_Reference points
 * to an object whose color shall be used to control the actual color
 * of the lighting output. While color-overridden, any fade that may
 * be in progress for the Color_Reference object, shall continue without
 * interruption, except that the actual color output shall use the
 * override color instead. See Clause 12.55 for a description of
 * color override. Color override shall cease when Color_Override
 * is written with FALSE.
 *
 * @param object_instance - object-instance number of the object
 * @param value - holds the property value
 *
 * @return true if property was retrieved
 */
bool Lighting_Output_Override_Color_Reference(
    uint32_t object_instance, BACNET_OBJECT_ID *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (value) {
            value->type = pObject->Override_Color_Reference.type;
            value->instance = pObject->Override_Color_Reference.instance;
        }
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, sets the property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - property value to set
 *
 * @return  true if property value was set
 */
bool Lighting_Output_Override_Color_Reference_Set(
    uint32_t object_instance, const BACNET_OBJECT_ID *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Override_Color_Reference.type = value->type;
        pObject->Override_Color_Reference.instance = value->instance;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, gets the feedback value property
 * @param object_instance - object-instance number of the object
 * @return the feedback value of this object instance.
 */
float Lighting_Output_Feedback_Value(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Feedback_Value;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the feedback value
 *  of the object.
 * @param object_instance - object-instance number of the object
 * @param value - holds the value to be set
 * @return true if feedback value was set
 */
bool Lighting_Output_Feedback_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Feedback_Value = value;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, gets the power value property
 * @param object_instance - object-instance number of the object
 * @return the power value of this object instance.
 */
float Lighting_Output_Power(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Power;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the power value
 *  of the object.
 * @param object_instance - object-instance number of the object
 * @param value - holds the value to be set
 * @return true if power value was set
 */
bool Lighting_Output_Power_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Power = value;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, gets the instantaneous power value
 * property
 * @param object_instance - object-instance number of the object
 * @return the instantaneous power value of this object instance.
 */
float Lighting_Output_Instantaneous_Power(uint32_t object_instance)
{
    float value = 0.0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        value = pObject->Instantaneous_Power;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the instantaneous power value
 *  of the object.
 * @param object_instance - object-instance number of the object
 * @param value - holds the instantaneous power value to be set
 * @return true if instantaneous power value was set
 */
bool Lighting_Output_Instantaneous_Power_Set(
    uint32_t object_instance, float value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Instantaneous_Power = value;
        status = true;
    }

    return status;
}

/**
 * ReadProperty handler for this object.  For the given ReadProperty
 * data, the application_data is loaded or the error flags are set.
 *
 * @param  rpdata - ReadProperty data, including requested data and
 * data for the reply, or error response.
 *
 * @return number of APDU bytes in the response, or
 * BACNET_STATUS_ERROR on error.
 */
int Lighting_Output_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    int apdu_size = 0;
    BACNET_BIT_STRING bit_string;
    BACNET_CHARACTER_STRING char_string;
    BACNET_LIGHTING_COMMAND lighting_command;
    BACNET_OBJECT_ID object_id = { 0 };
    float real_value = (float)1.414;
    uint32_t unsigned_value = 0;
    unsigned i = 0;
    bool state = false;
    uint8_t *apdu = NULL;

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    if (!property_lists_member(
            Properties_Required, Properties_Optional, Properties_Proprietary,
            rpdata->object_property)) {
        rpdata->error_class = ERROR_CLASS_PROPERTY;
        rpdata->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
        return BACNET_STATUS_ERROR;
    }
    apdu = rpdata->application_data;
    apdu_size = rpdata->application_data_len;
    switch (rpdata->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            apdu_len = encode_application_object_id(
                &apdu[0], OBJECT_LIGHTING_OUTPUT, rpdata->object_instance);
            break;
        case PROP_OBJECT_NAME:
            Lighting_Output_Object_Name(rpdata->object_instance, &char_string);
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len =
                encode_application_enumerated(&apdu[0], OBJECT_LIGHTING_OUTPUT);
            break;
        case PROP_PRESENT_VALUE:
            real_value = Lighting_Output_Present_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_TRACKING_VALUE:
            real_value =
                Lighting_Output_Tracking_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_LIGHTING_COMMAND:
            Lighting_Output_Lighting_Command(
                rpdata->object_instance, &lighting_command);
            apdu_len = lighting_command_encode(&apdu[0], &lighting_command);
            break;
        case PROP_IN_PROGRESS:
            unsigned_value =
                Lighting_Output_In_Progress(rpdata->object_instance);
            apdu_len = encode_application_enumerated(&apdu[0], unsigned_value);
            break;
        case PROP_STATUS_FLAGS:
            bitstring_init(&bit_string);
            bitstring_set_bit(&bit_string, STATUS_FLAG_IN_ALARM, false);
            bitstring_set_bit(&bit_string, STATUS_FLAG_FAULT, false);
            state = Lighting_Output_Overridden_Status(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OVERRIDDEN, state);
            state = Lighting_Output_Out_Of_Service(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OUT_OF_SERVICE, state);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_OUT_OF_SERVICE:
            state = Lighting_Output_Out_Of_Service(rpdata->object_instance);
            apdu_len = encode_application_boolean(&apdu[0], state);
            break;
        case PROP_BLINK_WARN_ENABLE:
            state = Lighting_Output_Blink_Warn_Enable(rpdata->object_instance);
            apdu_len = encode_application_boolean(&apdu[0], state);
            break;
        case PROP_EGRESS_TIME:
            unsigned_value =
                Lighting_Output_Egress_Time(rpdata->object_instance);
            apdu_len = encode_application_unsigned(&apdu[0], unsigned_value);
            break;
        case PROP_EGRESS_ACTIVE:
            state = Lighting_Output_Egress_Active(rpdata->object_instance);
            apdu_len = encode_application_boolean(&apdu[0], state);
            break;
        case PROP_DEFAULT_FADE_TIME:
            unsigned_value =
                Lighting_Output_Default_Fade_Time(rpdata->object_instance);
            apdu_len = encode_application_unsigned(&apdu[0], unsigned_value);
            break;
        case PROP_DEFAULT_RAMP_RATE:
            real_value =
                Lighting_Output_Default_Ramp_Rate(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_DEFAULT_STEP_INCREMENT:
            real_value =
                Lighting_Output_Default_Step_Increment(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_TRANSITION:
            apdu_len = encode_application_enumerated(
                apdu, Lighting_Output_Transition(rpdata->object_instance));
            break;
        case PROP_MIN_ACTUAL_VALUE:
            real_value =
                Lighting_Output_Min_Actual_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_MAX_ACTUAL_VALUE:
            real_value =
                Lighting_Output_Max_Actual_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_PRIORITY_ARRAY:
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Lighting_Output_Priority_Array_Encode, BACNET_MAX_PRIORITY,
                apdu, apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_RELINQUISH_DEFAULT:
            real_value =
                Lighting_Output_Relinquish_Default(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_LIGHTING_COMMAND_DEFAULT_PRIORITY:
            unsigned_value =
                Lighting_Output_Default_Priority(rpdata->object_instance);
            apdu_len = encode_application_unsigned(&apdu[0], unsigned_value);
            break;
        case PROP_CURRENT_COMMAND_PRIORITY:
            i = Lighting_Output_Present_Value_Priority(rpdata->object_instance);
            if ((i >= BACNET_MIN_PRIORITY) && (i <= BACNET_MAX_PRIORITY)) {
                apdu_len = encode_application_unsigned(&apdu[0], i);
            } else {
                apdu_len = encode_application_null(&apdu[0]);
            }
            break;
        case PROP_LAST_ON_VALUE:
            real_value = Lighting_Output_Last_On_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_DEFAULT_ON_VALUE:
            real_value =
                Lighting_Output_Default_On_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_HIGH_END_TRIM:
            real_value = Lighting_Output_High_End_Trim(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_LOW_END_TRIM:
            real_value = Lighting_Output_Low_End_Trim(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_TRIM_FADE_TIME:
            unsigned_value =
                Lighting_Output_Trim_Fade_Time(rpdata->object_instance);
            apdu_len = encode_application_unsigned(&apdu[0], unsigned_value);
            break;
        case PROP_COLOR_OVERRIDE:
            apdu_len = encode_application_boolean(
                &apdu[0],
                Lighting_Output_Color_Override(rpdata->object_instance));
            break;
        case PROP_COLOR_REFERENCE:
            (void)Lighting_Output_Color_Reference(
                rpdata->object_instance, &object_id);
            apdu_len = encode_application_object_id(
                &apdu[0], object_id.type, object_id.instance);
            break;
        case PROP_OVERRIDE_COLOR_REFERENCE:
            (void)Lighting_Output_Override_Color_Reference(
                rpdata->object_instance, &object_id);
            apdu_len = encode_application_object_id(
                &apdu[0], object_id.type, object_id.instance);
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(
                &char_string,
                Lighting_Output_Description(rpdata->object_instance));
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_FEEDBACK_VALUE:
            real_value =
                Lighting_Output_Feedback_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_POWER:
            real_value = Lighting_Output_Power(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_INSTANTANEOUS_POWER:
            real_value =
                Lighting_Output_Instantaneous_Power(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        default:
            rpdata->error_class = ERROR_CLASS_PROPERTY;
            rpdata->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            apdu_len = BACNET_STATUS_ERROR;
            break;
    }

    return apdu_len;
}

/**
 * WriteProperty handler for this object.  For the given WriteProperty
 * data, the application_data is loaded or the error flags are set.
 *
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 *
 * @return false if an error is loaded, true if no errors
 */
bool Lighting_Output_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    /* Valid data? */
    if (wp_data == NULL) {
        return false;
    }
    /* decode the some of the request */
    len = bacapp_decode_known_property(
        wp_data->application_data, wp_data->application_data_len, &value,
        wp_data->object_type, wp_data->object_property);
    /* note: len < application_data_len means there is more data,
       such as an array or list */
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    switch (wp_data->object_property) {
        case PROP_PRESENT_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Present_Value_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            } else {
                status = write_property_type_valid(
                    wp_data, &value, BACNET_APPLICATION_TAG_NULL);
                if (status) {
                    status = Lighting_Output_Present_Value_Relinquish_Write(
                        wp_data->object_instance, wp_data->priority,
                        &wp_data->error_class, &wp_data->error_code);
                }
            }
            break;
        case PROP_OBJECT_NAME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Lighting_Output_Object_Name_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_DESCRIPTION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Lighting_Output_Description_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_LIGHTING_COMMAND:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_LIGHTING_COMMAND);
            if (status) {
                status = Lighting_Output_Lighting_Command_Write(
                    wp_data->object_instance, &value.type.Lighting_Command,
                    &wp_data->error_class, &wp_data->error_code);
            }
            break;
        case PROP_OUT_OF_SERVICE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Lighting_Output_Out_Of_Service_Set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_DEFAULT_FADE_TIME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = Lighting_Output_Default_Fade_Time_Write(
                    wp_data->object_instance, value.type.Unsigned_Int,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_DEFAULT_RAMP_RATE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Default_Ramp_Rate_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_DEFAULT_STEP_INCREMENT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Default_Step_Increment_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_TRANSITION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_ENUMERATED);
            if (status) {
                status = Lighting_Output_Transition_Write(
                    wp_data->object_instance, value.type.Enumerated,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_MIN_ACTUAL_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Min_Actual_Value_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_MAX_ACTUAL_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Max_Actual_Value_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_RELINQUISH_DEFAULT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Relinquish_Default_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_LAST_ON_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Last_On_Value_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_DEFAULT_ON_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Default_On_Value_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_HIGH_END_TRIM:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_High_End_Trim_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_LOW_END_TRIM:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Low_End_Trim_Write(
                    wp_data->object_instance, value.type.Real,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_TRIM_FADE_TIME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = Lighting_Output_Trim_Fade_Time_Write(
                    wp_data->object_instance, value.type.Unsigned_Int,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_BLINK_WARN_ENABLE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Lighting_Output_Blink_Warn_Enable_Set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_EGRESS_TIME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = Lighting_Output_Egress_Time_Write(
                    wp_data->object_instance, value.type.Unsigned_Int,
                    wp_data->priority, &wp_data->error_class,
                    &wp_data->error_code);
            }
            break;
        case PROP_LIGHTING_COMMAND_DEFAULT_PRIORITY:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = Lighting_Output_Default_Priority_Set(
                    wp_data->object_instance, value.type.Unsigned_Int);
                if (!status) {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_FEEDBACK_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Feedback_Value_Set(
                    wp_data->object_instance, value.type.Real);
            }
            break;
        case PROP_POWER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Power_Set(
                    wp_data->object_instance, value.type.Real);
            }
            break;
        case PROP_INSTANTANEOUS_POWER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                status = Lighting_Output_Instantaneous_Power_Set(
                    wp_data->object_instance, value.type.Real);
            }
            break;
        default:
            if (property_lists_member(
                    Properties_Required, Properties_Optional,
                    Properties_Proprietary, wp_data->object_property)) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            } else {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            }
            break;
    }
    if (status && (wp_data->object_property != PROP_PRESENT_VALUE)) {
        BACnet_Write_Property_Notification(
            OBJECT_LIGHTING_OUTPUT, wp_data->object_instance);
    }

    return status;
}

/**
 * @brief Updates the lighting object tracking value per ramp or fade or step
 * @param  object_instance - object-instance number of the object
 * @param milliseconds - number of milliseconds elapsed since previously
 * called.  Suggest that this is called every 10 milliseconds.
 */
void Lighting_Output_Timer(uint32_t object_instance, uint16_t milliseconds)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        lighting_command_timer(&pObject->Lighting_Command, milliseconds);
    }
}

static void Lighting_Output_Tracking_Value_Callback(
    uint32_t object_instance, float old_value, float value)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (Lighting_Command_Tracking_Value_Callback) {
            Lighting_Command_Tracking_Value_Callback(
                object_instance, old_value, value);
        }
    }
}

/**
 * @brief Sets a callback used when present-value is written from BACnet
 * @param cb - callback used to provide indications
 */
void Lighting_Output_Write_Present_Value_Callback_Set(
    lighting_command_tracking_value_callback cb)
{
    Lighting_Command_Tracking_Value_Callback = cb;
}

/**
 * @brief Callback for lighting command event notifications
 * @param  object_instance - object-instance number of the object
 * @param  operation - BACnet lighting operation
 * @param  target_value - operation target value (e.g., value for fade/ramp,
 * step increment for step operations, interval for WARN operations)
 * @param  modifier_value - operation modifier value (e.g., ramp rate for ramp,
 * fade time for fade, duration for WARN operations)
 */
static void Lighting_Output_Lighting_Command_Callback(
    uint32_t object_instance,
    BACNET_LIGHTING_OPERATION operation,
    float target_value,
    float modifier_value)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (Lighting_Command_Event_Callback) {
            Lighting_Command_Event_Callback(
                object_instance, operation, target_value, modifier_value);
        }
    }
}

/**
 * @brief Sets a callback used when lighting-command is written from BACnet
 * @param cb - callback used to provide indications
 */
void Lighting_Output_Write_Lighting_Command_Callback_Set(
    lighting_command_event_callback cb)
{
    Lighting_Command_Event_Callback = cb;
}

/**
 * @brief Install the lighting-command lock callbacks for one object
 * @param object_instance - object-instance number of the object
 * @param lock_callback - called before shared lighting-command access
 * @param unlock_callback - called after shared lighting-command access
 * @return true if the callbacks were stored
 */
bool Lighting_Output_Command_Lock_Set(
    uint32_t object_instance,
    lighting_command_lock_callback lock_callback,
    lighting_command_lock_callback unlock_callback)
{
    struct object_data *pObject;
    bool status = false;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Lighting_Command.Lock = lock_callback;
        pObject->Lighting_Command.Unlock = unlock_callback;
        status = true;
    }

    return status;
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void *Lighting_Output_Context_Get(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        return pObject->Context;
    }

    return NULL;
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void Lighting_Output_Context_Set(uint32_t object_instance, void *context)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Context = context;
    }
}

/**
 * @brief Get the lighting command data for a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @return pointer to the lighting command data, or NULL if not found
 */
BACNET_LIGHTING_COMMAND_DATA *
Lighting_Output_Lighting_Command_Data(uint32_t object_instance)
{
    BACNET_LIGHTING_COMMAND_DATA *data = NULL;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        data = &pObject->Lighting_Command;
    }

    return data;
}

/**
 * @brief Creates a Color object
 * @param object_instance - object-instance number of the object
 * @return the object-instance that was created, or BACNET_MAX_INSTANCE
 */
uint32_t Lighting_Output_Create(uint32_t object_instance)
{
    struct object_data *pObject = NULL;
    int index = 0;
    unsigned p = 0;

    if (!Object_List) {
        Object_List = Keylist_Create();
    }
    if (object_instance > BACNET_MAX_INSTANCE) {
        return BACNET_MAX_INSTANCE;
    } else if (object_instance == BACNET_MAX_INSTANCE) {
        /* wildcard instance */
        /* the Object_Identifier property of the newly created object
            shall be initialized to a value that is unique within the
            responding BACnet-user device. The method used to generate
            the object identifier is a local matter.*/
        object_instance = Keylist_Next_Empty_Key(Object_List, 1);
    }
    pObject = Keylist_Data(Object_List, object_instance);
    if (!pObject) {
        pObject = calloc(1, sizeof(struct object_data));
        if (!pObject) {
            return BACNET_MAX_INSTANCE;
        }
        pObject->Present_Value = 0.0f;
        lighting_command_init(&pObject->Lighting_Command);
        lighting_command_key_set(&pObject->Lighting_Command, object_instance);
        lighting_command_tracking_value_callback_set(
            &pObject->Lighting_Command,
            Lighting_Output_Tracking_Value_Callback);
        lighting_command_event_callback_set(
            &pObject->Lighting_Command,
            Lighting_Output_Lighting_Command_Callback);
        pObject->Last_Lighting_Command.operation = BACNET_LIGHTS_NONE;
        pObject->Last_Lighting_Command.use_target_level = false;
        pObject->Last_Lighting_Command.use_ramp_rate = false;
        pObject->Last_Lighting_Command.use_step_increment = false;
        pObject->Last_Lighting_Command.use_fade_time = false;
        pObject->Last_Lighting_Command.use_priority = false;
        pObject->Blink_Warn_Enable = false;
        pObject->High_End_Trim = 100.0f;
        pObject->Low_End_Trim = 1.0f;
        lighting_command_trim_set(
            &pObject->Lighting_Command, pObject->High_End_Trim,
            pObject->Low_End_Trim, pObject->Trim_Fade_Time);
        pObject->Trim_Fade_Time = 0;
        pObject->Egress_Time_Seconds = 0;
        pObject->Default_Fade_Time = 100;
        pObject->Default_Ramp_Rate = 100.0;
        pObject->Default_Step_Increment = 1.0f;
        pObject->Transition = BACNET_LIGHTING_TRANSITION_FADE;
        pObject->Feedback_Value = 0.0f;
        for (p = 0; p < BACNET_MAX_PRIORITY; p++) {
            pObject->Priority_Array[p] = 0.0f;
            BIT_CLEAR(pObject->Priority_Active_Bits, p);
        }
        pObject->Relinquish_Default = 0.0f;
        pObject->Power = 0.0f;
        pObject->Instantaneous_Power = 0.0f;
        pObject->Lighting_Command_Default_Priority = 16;
        pObject->Color_Override = false;
        pObject->Color_Reference.type = OBJECT_COLOR;
        pObject->Color_Reference.instance = BACNET_MAX_INSTANCE;
        pObject->Override_Color_Reference.type = OBJECT_COLOR;
        pObject->Override_Color_Reference.instance = BACNET_MAX_INSTANCE;
        /* add to list */
        index = Keylist_Data_Add(Object_List, object_instance, pObject);
        if (index < 0) {
            free(pObject);
            return BACNET_MAX_INSTANCE;
        }
    }

    return object_instance;
}

/**
 * Deletes an object instance
 * @param object_instance - object-instance number of the object
 * @return true if the object is deleted
 */
bool Lighting_Output_Delete(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject = NULL;

    pObject = Keylist_Data_Delete(Object_List, object_instance);
    if (pObject) {
        bacnet_character_cstring_free(&pObject->Object_Name);
        bacnet_character_cstring_free(&pObject->Description);
        free(pObject);
        status = true;
    }

    return status;
}

/**
 * Deletes all the objects and their data
 */
void Lighting_Output_Cleanup(void)
{
    struct object_data *pObject;
    uint16_t dev_id;
#ifdef BAC_ROUTING
    uint16_t current_dev_id = Routed_Device_Object_Index();
#endif

    for (dev_id = 0; dev_id < MAX_NUM_DEVICES; dev_id++) {
#ifdef BAC_ROUTING
        Set_Routed_Device_Object_Index(dev_id);
#endif
        if (Object_List) {
            do {
                pObject = Keylist_Data_Pop(Object_List);
                if (pObject) {
                    bacnet_character_cstring_free(&pObject->Object_Name);
                    bacnet_character_cstring_free(&pObject->Description);
                    free(pObject);
                }
            } while (pObject);
            Keylist_Delete(Object_List);
            Object_List = NULL;
        }
    }

#ifdef BAC_ROUTING
    Set_Routed_Device_Object_Index(current_dev_id);
#endif
}

/**
 * Initializes the object list
 */
void Lighting_Output_Init(void)
{
    uint16_t dev_id;
#ifdef BAC_ROUTING
    uint16_t current_dev_id = Routed_Device_Object_Index();
#endif

    for (dev_id = 0; dev_id < MAX_NUM_DEVICES; dev_id++) {
#ifdef BAC_ROUTING
        Set_Routed_Device_Object_Index(dev_id);
#endif
        if (!Object_List) {
            Object_List = Keylist_Create();
        }
    }

#ifdef BAC_ROUTING
    Set_Routed_Device_Object_Index(current_dev_id);
#endif
}
