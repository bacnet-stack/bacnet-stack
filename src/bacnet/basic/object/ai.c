/**
 * @file
 * @brief A basic BACnet Analog Input Object implementation.
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @author Krzysztof Malorny <malornykrzysztof@gmail.com>
 * @date 2005, 2011
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacapp.h"
#include "bacnet/bacdcode.h"
#include "bacnet/bacstr.h"
#include "bacnet/bactext.h"
#include "bacnet/datetime.h"
#include "bacnet/proplist.h"
#include "bacnet/timestamp.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/basic/sys/debug.h"
/* BACnet Stack Objects */
#include "bacnet/basic/object/device.h"
/* me! */
#include "bacnet/basic/object/ai.h"

/* Key List for storing the object data sorted by instance number  */
static OS_Keylist Object_Lists[MAX_NUM_DEVICES];
#ifdef BAC_ROUTING
#define Object_List (Object_Lists[Routed_Device_Object_Index()])
#else
#define Object_List (Object_Lists[0])
#endif
/* common object type */
static const BACNET_OBJECT_TYPE Object_Type = OBJECT_ANALOG_INPUT;

/* These three arrays are used by the ReadPropertyMultiple handler */
static const int32_t Properties_Required[] = {
    /* unordered list of required properties */
    PROP_OBJECT_IDENTIFIER, PROP_OBJECT_NAME,  PROP_OBJECT_TYPE,
    PROP_PRESENT_VALUE,     PROP_STATUS_FLAGS, PROP_EVENT_STATE,
    PROP_OUT_OF_SERVICE,    PROP_UNITS,        -1
};

static const int32_t Properties_Optional[] = {
    /* unordered list of optional properties */
    PROP_DESCRIPTION,
    PROP_RELIABILITY,
    PROP_COV_INCREMENT,
    PROP_MIN_PRES_VALUE,
    PROP_MAX_PRES_VALUE,
#if defined(INTRINSIC_REPORTING)
    PROP_TIME_DELAY,
    PROP_NOTIFICATION_CLASS,
    PROP_HIGH_LIMIT,
    PROP_LOW_LIMIT,
    PROP_DEADBAND,
    PROP_LIMIT_ENABLE,
    PROP_EVENT_ENABLE,
    PROP_ACKED_TRANSITIONS,
    PROP_NOTIFY_TYPE,
    PROP_EVENT_TIME_STAMPS,
    PROP_EVENT_DETECTION_ENABLE,
    PROP_EVENT_MESSAGE_TEXTS,
#endif
    -1
};

static const int32_t Properties_Proprietary[] = { -1 };

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.
   Properties that are only conditionally writable, for example,
   a Present_Value property whose writability is conditionally
   based on the Out_Of_Service property value, shall not be included. */
static const int32_t Writable_Properties[] = {
    /* unordered list of always writable properties */
    PROP_OUT_OF_SERVICE,
    PROP_UNITS,
    PROP_OBJECT_NAME,
    PROP_DESCRIPTION,
    PROP_COV_INCREMENT,
#if defined(INTRINSIC_REPORTING)
    PROP_TIME_DELAY,
    PROP_NOTIFICATION_CLASS,
    PROP_HIGH_LIMIT,
    PROP_LOW_LIMIT,
    PROP_DEADBAND,
    PROP_LIMIT_ENABLE,
    PROP_EVENT_ENABLE,
    PROP_NOTIFY_TYPE,
#endif
    -1
};

/**
 * Initialize the pointers for the required, the optional and the properitary
 * value properties.
 *
 * @param pRequired - Pointer to the pointer of required values.
 * @param pOptional - Pointer to the pointer of optional values.
 * @param pProprietary - Pointer to the pointer of properitary values.
 */
void Analog_Input_Property_Lists(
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
 * @brief Get the list of writable properties for an Analog Input object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void Analog_Input_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    (void)object_instance;
    if (properties) {
        *properties = Writable_Properties;
    }
}

/**
 * @brief Gets an object from the list using an instance number as the key
 * @param  object_instance - object-instance number of the object
 * @return object found in the list, or NULL if not found
 */
static struct analog_input_descr *Analog_Input_Object(uint32_t object_instance)
{
    return Keylist_Data(Object_List, object_instance);
}

#if defined(INTRINSIC_REPORTING)
/**
 * @brief Gets an object from the list using its index in the list
 * @param index - index of the object in the list
 * @return object found in the list, or NULL if not found
 */
static struct analog_input_descr *Analog_Input_Object_Index(int index)
{
    return Keylist_Data_Index(Object_List, index);
}
#endif

/**
 * @brief Determines if a given object instance is valid
 * @param  object_instance - object-instance number of the object
 * @return  true if the instance is valid, and false if not
 */
bool Analog_Input_Valid_Instance(uint32_t object_instance)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        return true;
    }

    return false;
}

/**
 * @brief Determines the number of objects
 * @return  Number of objects
 */
unsigned Analog_Input_Count(void)
{
    return Keylist_Count(Object_List);
}

/**
 * @brief Determines the object instance-number for a given 0..(N-1) index
 * of objects where N is Analog_Input_Count().
 * @param  index - 0..(N-1) where N is Analog_Input_Count().
 * @return  object instance-number for the given index
 */
uint32_t Analog_Input_Index_To_Instance(unsigned index)
{
    KEY key = UINT32_MAX;

    Keylist_Index_Key(Object_List, index, &key);

    return key;
}

/**
 * @brief For a given object instance-number, determines a 0..(N-1) index
 * of objects where N is Analog_Input_Count().
 * @param  object_instance - object-instance number of the object
 * @return  index for the given instance-number, or >= Analog_Input_Count()
 * if not valid.
 */
unsigned Analog_Input_Instance_To_Index(uint32_t object_instance)
{
    return Keylist_Index(Object_List, object_instance);
}

/**
 * @brief For a given object instance-number, determines the present-value
 * @param  object_instance - object-instance number of the object
 * @return  present-value of the object
 */
float Analog_Input_Present_Value(uint32_t object_instance)
{
    float value = 0.0f;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->Present_Value;
    }

    return value;
}

/**
 * This function is used to detect a value change,
 * using the new value compared against the prior
 * value, using a delta as threshold.
 *
 * This method will update the COV-changed attribute.
 *
 * @param index  Object index
 * @param value  Given present value.
 */
static void
Analog_Input_COV_Detect(struct analog_input_descr *pObject, float value)
{
    float prior_value = 0.0f;
    float cov_increment = 0.0f;
    float cov_delta = 0.0f;

    if (pObject) {
        prior_value = pObject->Prior_Value;
        cov_increment = pObject->COV_Increment;
        if (prior_value > value) {
            cov_delta = prior_value - value;
        } else {
            cov_delta = value - prior_value;
        }
        if (cov_delta >= cov_increment) {
            pObject->Changed = true;
            pObject->Prior_Value = value;
        }
    }
}

/**
 * For a given object instance-number, sets the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - floating point analog value
 * @return  true if values are within range and present-value is set.
 */
bool Analog_Input_Present_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        Analog_Input_COV_Detect(pObject, value);
        pObject->Present_Value = value;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, return the name.
 *
 * Note: the object name must be unique within this device
 *
 * @param  object_instance - object-instance number of the object
 * @param  object_name - object name/string pointer
 *
 * @return  true/false
 */
bool Analog_Input_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;
    struct analog_input_descr *pObject;
    int length = 0;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_to_characterstring(
            object_name, &pObject->Object_Name);
        if (!status) {
            length = characterstring_utf8_snprintf(
                object_name, "ANALOG-INPUT-%lu",
                (unsigned long)object_instance);
            if (length > 0) {
                status = true;
            }
        }
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets a BACnet character string
 *  by referencing an ANSI C string.
 * @param object_instance - object-instance number of the object
 * @param new_name Holds a pointer to a static constant ANSI C string for
 *  zero copy, or NULL to clear it.
 * @return true if object-name was set
 */
bool Analog_Input_Name_Set(uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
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
bool Analog_Input_Name_Duplicate(uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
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
const char *Analog_Input_Name_ASCII(uint32_t object_instance)
{
    const char *name = NULL;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        name = bacnet_character_cstring_value_const(&pObject->Object_Name);
    }

    return name;
}

/**
 * For a given object instance-number, gets the event-state property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  event-state property value
 */
unsigned Analog_Input_Event_State(uint32_t object_instance)
{
    unsigned state = EVENT_STATE_NORMAL;
#if defined(INTRINSIC_REPORTING)
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        state = pObject->Event_State;
    }
#else
    (void)object_instance;
#endif

    return state;
}

#if defined(INTRINSIC_REPORTING)
/**
 * @brief For a given object instance-number, returns the time-delay property
 * value
 * @param object_instance - object-instance number of the object
 * @return time-delay property value
 */
uint32_t Analog_Input_Time_Delay(uint32_t object_instance)
{
    uint32_t time_delay = 0;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        time_delay = pObject->Time_Delay;
    }

    return time_delay;
}

/**
 * @brief For a given object instance-number, sets the time-delay property
 * value, and restarts the remaining time delay
 * @param object_instance - object-instance number of the object
 * @param time_delay - time-delay property value
 * @return true if the time-delay property value was set
 */
bool Analog_Input_Time_Delay_Set(uint32_t object_instance, uint32_t time_delay)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->Time_Delay = time_delay;
        pObject->Remaining_Time_Delay = time_delay;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, returns the notification_class property
 * value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  notification_class property value
 */
uint32_t Analog_Input_Notification_Class(uint32_t object_instance)
{
    uint32_t notification_class = BACNET_MAX_INSTANCE;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        notification_class = pObject->Notification_Class;
    }

    return notification_class;
}

/**
 * For a given object instance-number, sets the notification_class property
 * value
 *
 * @param object_instance - object-instance number of the object
 * @param notification_class - notification_class property value
 *
 * @return true if the notification_class property value was set
 */
bool Analog_Input_Notification_Class_Set(
    uint32_t object_instance, uint32_t notification_class)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->Notification_Class = notification_class;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the high-limit property
 * value
 * @param object_instance - object-instance number of the object
 * @return high-limit property value
 */
float Analog_Input_High_Limit(uint32_t object_instance)
{
    float high_limit = 0.0f;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        high_limit = pObject->High_Limit;
    }

    return high_limit;
}

/**
 * @brief For a given object instance-number, sets the high-limit property
 * value
 * @param object_instance - object-instance number of the object
 * @param high_limit - high-limit property value
 * @return true if the high-limit property value was set
 */
bool Analog_Input_High_Limit_Set(uint32_t object_instance, float high_limit)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->High_Limit = high_limit;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the low-limit property
 * value
 * @param object_instance - object-instance number of the object
 * @return low-limit property value
 */
float Analog_Input_Low_Limit(uint32_t object_instance)
{
    float low_limit = 0.0f;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        low_limit = pObject->Low_Limit;
    }

    return low_limit;
}

/**
 * @brief For a given object instance-number, sets the low-limit property value
 * @param object_instance - object-instance number of the object
 * @param low_limit - low-limit property value
 * @return true if the low-limit property value was set
 */
bool Analog_Input_Low_Limit_Set(uint32_t object_instance, float low_limit)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->Low_Limit = low_limit;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the deadband property
 * value
 * @param object_instance - object-instance number of the object
 * @return deadband property value
 */
float Analog_Input_Deadband(uint32_t object_instance)
{
    float deadband = 0.0f;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        deadband = pObject->Deadband;
    }

    return deadband;
}

/**
 * @brief For a given object instance-number, sets the deadband property value
 * @param object_instance - object-instance number of the object
 * @param deadband - deadband property value
 * @return true if the deadband property value was set
 */
bool Analog_Input_Deadband_Set(uint32_t object_instance, float deadband)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->Deadband = deadband;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the limit_enable property
 * value
 * @param object_instance - object-instance number of the object
 * @return limit_enable property value
 */
BACNET_LIMIT_ENABLE Analog_Input_Limit_Enable(uint32_t object_instance)
{
    uint32_t limit_enable = 0;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        limit_enable = pObject->Limit_Enable;
    }

    return limit_enable;
}

/**
 * @brief For a given object instance-number, sets the limit_enable property
 * value
 * @param object_instance - object-instance number of the object
 * @param limit_enable - limit_enable property value - the combination of bits:
 *                       EVENT_LOW_LIMIT_ENABLE, EVENT_HIGH_LIMIT_ENABLE
 * @return true if the limit_enable property value was set
 */
bool Analog_Input_Limit_Enable_Set(
    uint32_t object_instance, BACNET_LIMIT_ENABLE limit_enable)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        if (!(limit_enable &
              ~(EVENT_LOW_LIMIT_ENABLE | EVENT_HIGH_LIMIT_ENABLE))) {
            pObject->Limit_Enable = limit_enable;
            status = true;
        }
    }

    return status;
}

/**
 * For a given object instance-number, returns the event_enable property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  event_enable property value
 */
BACNET_EVENT_ENABLE Analog_Input_Event_Enable(uint32_t object_instance)
{
    uint32_t event_enable = 0;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        event_enable = pObject->Event_Enable;
    }

    return event_enable;
}

/**
 * For a given object instance-number, sets the event_enable property value
 *
 * @param object_instance - object-instance number of the object
 * @param event_enable - event_enable property value - the combination of bits:
 *                       EVENT_ENABLE_TO_OFFNORMAL, EVENT_ENABLE_TO_FAULT,
 * EVENT_ENABLE_TO_NORMAL
 * @return true if the event_enable property value was set
 */
bool Analog_Input_Event_Enable_Set(
    uint32_t object_instance, BACNET_EVENT_ENABLE event_enable)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        if (!(event_enable &
              ~(EVENT_ENABLE_TO_OFFNORMAL | EVENT_ENABLE_TO_FAULT |
                EVENT_ENABLE_TO_NORMAL))) {
            pObject->Event_Enable = event_enable;
            status = true;
        }
    }

    return status;
}

/**
 * For a given object instance-number, returns the notify_type property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  notify_type property value
 */
BACNET_NOTIFY_TYPE Analog_Input_Notify_Type(uint32_t object_instance)
{
    BACNET_NOTIFY_TYPE notify_type = NOTIFY_EVENT;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        notify_type = pObject->Notify_Type;
    }

    return notify_type;
}

/**
 * For a given object instance-number, sets the notify_type property value
 *
 * @param object_instance - object-instance number of the object
 * @param notify_type - notify_type property value from the set <NOTIFY_EVENT,
 * NOTIFY_ALARM>
 *
 * @return true if the notify_type property value was set
 */
bool Analog_Input_Notify_Type_Set(
    uint32_t object_instance, BACNET_NOTIFY_TYPE notify_type)
{
    bool status = false;
    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        if ((notify_type == NOTIFY_EVENT) || (notify_type == NOTIFY_ALARM)) {
            pObject->Notify_Type = notify_type;
            status = true;
        }
    }

    return status;
}

static void
Analog_Input_Reset_Event_Properties(struct analog_input_descr *pObject)
{
    unsigned j;
    /* initialize Event time stamps using wildcards
            and set Acked_transitions */
    for (j = 0; j < MAX_BACNET_EVENT_TRANSITION; j++) {
        datetime_wildcard_set(&pObject->Event_Time_Stamps[j]);
        pObject->Acked_Transitions[j].bIsAcked = true;
        pObject->Event_Message_Texts[j] = NULL;
    }
    pObject->Event_State = EVENT_STATE_NORMAL;
    pObject->Last_ToFault_Event_Reliability = RELIABILITY_NO_FAULT_DETECTED;
}

/**
 * For a given object instance-number, gets the event-detection-enable property
 * value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  event-detection-enable property value
 */
bool Analog_Input_Event_Detection_Enable(uint32_t object_instance)
{
    bool retval = false;

    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        retval = pObject->Event_Detection_Enable;
    }

    return retval;
}

/**
 * For a given object instance-number, sets the event-detection-enable property
 * value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  event-detection-enable property value
 */
bool Analog_Input_Event_Detection_Enable_Set(
    uint32_t object_instance, bool value)
{
    bool retval = false;

    struct analog_input_descr *pObject = Analog_Input_Object(object_instance);

    if (pObject) {
        pObject->Event_Detection_Enable = value;
        if (!pObject->Event_Detection_Enable) {
            /*When this property is FALSE, Event_State shall be NORMAL, and the
            properties Acked_Transitions, Event_Time_Stamps, and
            Event_Message_Texts shall be equal to their respective initial
            conditions.*/
            Analog_Input_Reset_Event_Properties(pObject);
        }
        retval = true;
    }

    return retval;
}
#endif

/**
 * @brief For a given object instance-number, returns the description
 * @param  object_instance - object-instance number of the object
 * @return description text or NULL if not found
 */
const char *Analog_Input_Description(uint32_t object_instance)
{
    const char *name = NULL;
    const struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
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
bool Analog_Input_Description_Set(
    uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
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
bool Analog_Input_Description_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Description, new_name, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Set the object-name property value using write-property context.
 * @param wp_data [in,out] Write property request/response context.
 * @param cstring [in] New object-name value.
 * @return true if object-name was set.
 */
static bool Analog_Input_Object_Name_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(wp_data->object_instance);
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
 * @brief Set the description property value using write-property context.
 * @param wp_data [in,out] Write property request/response context.
 * @param cstring [in] New description value.
 * @return true if description was set.
 */
static bool Analog_Input_Description_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(wp_data->object_instance);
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
 * @brief For a given object instance-number, returns the reliability
 * @param  object_instance - object-instance number of the object
 * @return reliability property value
 */
BACNET_RELIABILITY Analog_Input_Reliability(uint32_t object_instance)
{
    BACNET_RELIABILITY value = RELIABILITY_NO_FAULT_DETECTED;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->Reliability;
    }

    return value;
}

/**
 * @brief For a given object, gets the Fault status flag
 * @param  object_instance - object-instance number of the object
 * @return  true the status flag is in Fault
 */
static bool Analog_Input_Object_Fault(const struct analog_input_descr *pObject)
{
    bool fault = false;

    if (pObject) {
        if (pObject->Reliability != RELIABILITY_NO_FAULT_DETECTED) {
            fault = true;
        }
    }

    return fault;
}

/**
 * @brief For a given object instance-number, sets the reliability
 * @param  object_instance - object-instance number of the object
 * @param  value - reliability property value
 * @return  true if the reliability property value was set
 */
bool Analog_Input_Reliability_Set(
    uint32_t object_instance, BACNET_RELIABILITY value)
{
    bool status = false;
    bool fault = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        fault = Analog_Input_Object_Fault(pObject);
        pObject->Reliability = value;
        if (fault != Analog_Input_Object_Fault(pObject)) {
            pObject->Changed = true;
        }
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, gets the Fault status flag
 * @param  object_instance - object-instance number of the object
 * @return  true the status flag is in Fault
 */
static bool Analog_Input_Fault(uint32_t object_instance)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);

    return Analog_Input_Object_Fault(pObject);
}

/**
 * @brief For a given object instance-number, determines the COV status
 * @param  object_instance - object-instance number of the object
 * @return  true if the COV flag is set
 */
bool Analog_Input_Change_Of_Value(uint32_t object_instance)
{
    bool changed = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        changed = pObject->Changed;
    }

    return changed;
}

/**
 * @brief For a given object instance-number, clears the COV flag
 * @param  object_instance - object-instance number of the object
 */
void Analog_Input_Change_Of_Value_Clear(uint32_t object_instance)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        pObject->Changed = false;
    }
}

/**
 * For a given object instance-number, loads the value_list with the COV data.
 *
 * @param  object_instance - object-instance number of the object
 * @param  value_list - list of COV data
 *
 * @return  true if the value list is encoded
 */
bool Analog_Input_Encode_Value_List(
    uint32_t object_instance, BACNET_PROPERTY_VALUE *value_list)
{
    bool status = false;
    bool in_alarm = false;
    bool out_of_service = false;
    bool fault = false;
    const bool overridden = false;
    float present_value = 0.0f;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        if (pObject->Event_State != EVENT_STATE_NORMAL) {
            in_alarm = true;
        }
        if (pObject->Reliability != RELIABILITY_NO_FAULT_DETECTED) {
            fault = true;
        }
        out_of_service = pObject->Out_Of_Service;
        present_value = pObject->Present_Value;
        status = cov_value_list_encode_real(
            value_list, present_value, in_alarm, fault, overridden,
            out_of_service);
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the COV-Increment value
 * @param  object_instance - object-instance number of the object
 * @return  COV-Increment value
 */
float Analog_Input_COV_Increment(uint32_t object_instance)
{
    float value = 0.0f;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->COV_Increment;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the COV-Increment value
 * @param  object_instance - object-instance number of the object
 * @param  value - COV-Increment value
 */
void Analog_Input_COV_Increment_Set(uint32_t object_instance, float value)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        pObject->COV_Increment = value;
        Analog_Input_COV_Detect(pObject, pObject->Present_Value);
    }
}

/**
 * @brief For a given object instance-number, returns the min-pres-value
 * @param  object_instance - object-instance number of the object
 * @return value or 0.0 if not found
 */
float Analog_Input_Min_Pres_Value(uint32_t object_instance)
{
    float value = 0.0f;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->Min_Pres_Value;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the min-pres-value
 * @param  object_instance - object-instance number of the object
 * @param  value - value to be set
 * @return true if the object-instance exists and the value was set
 */
bool Analog_Input_Min_Pres_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        pObject->Min_Pres_Value = value;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the max-pres-value
 * @param  object_instance - object-instance number of the object
 * @return value or 0.0 if not found
 */
float Analog_Input_Max_Pres_Value(uint32_t object_instance)
{
    float value = 0.0f;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->Max_Pres_Value;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the max-pres-value
 * @param  object_instance - object-instance number of the object
 * @param  value - value to be set
 * @return true if the object-instance exists and the value was set
 */
bool Analog_Input_Max_Pres_Value_Set(uint32_t object_instance, float value)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        pObject->Max_Pres_Value = value;
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, returns the units property value
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  units property value
 */
BACNET_ENGINEERING_UNITS Analog_Input_Units(uint32_t object_instance)
{
    BACNET_ENGINEERING_UNITS units = UNITS_NO_UNITS;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        units = pObject->Units;
    }

    return units;
}

/**
 * For a given object instance-number, sets the units property value
 *
 * @param object_instance - object-instance number of the object
 * @param units - units property value
 *
 * @return true if the units property value was set
 */
bool Analog_Input_Units_Set(
    uint32_t object_instance, BACNET_ENGINEERING_UNITS units)
{
    bool status = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        pObject->Units = units;
        status = true;
    }

    return status;
}

/**
 * @brief For a given object instance-number, returns the out-of-service
 * property value
 * @param object_instance - object-instance number of the object
 * @return out-of-service property value
 */
bool Analog_Input_Out_Of_Service(uint32_t object_instance)
{
    bool value = false;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        value = pObject->Out_Of_Service;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the out-of-service property
 * value
 * @param object_instance - object-instance number of the object
 * @param value - boolean out-of-service value
 * @return true if the out-of-service property value was set
 */
void Analog_Input_Out_Of_Service_Set(uint32_t object_instance, bool value)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        if (pObject->Out_Of_Service != value) {
            pObject->Changed = true;
        }
        pObject->Out_Of_Service = value;
    }
}

#if defined(INTRINSIC_REPORTING)

/**
 * @brief For a given object instance-number and event transition, returns the
 * event message text
 * @param  object_instance - object-instance number of the object
 * @param  transition - transition type
 * @return event message text or NULL if object not found or transition invalid
 */
const char *Analog_Input_Event_Message_Text(
    const uint32_t object_instance,
    const enum BACnetEventTransitionBits transition)
{
    const char *text = NULL;
    const struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject && transition < MAX_BACNET_EVENT_TRANSITION) {
        text = pObject->Event_Message_Texts[transition];
        if (!text) {
            text = "";
        }
    }

    return text;
}

/**
 * @brief For a given object instance-number and event transition, sets the
 * custom event message text
 * NOTE: Event_Message_Text will be generated on event if custom_text is null
 * @param  object_instance - object-instance number of the object
 * @param  transition - transition type
 * @param  custom_text - holds the event message text to be set
 * @return  true if custom event message text was set
 */

bool Analog_Input_Event_Message_Text_Custom_Set(
    const uint32_t object_instance,
    const enum BACnetEventTransitionBits transition,
    const char *const custom_text)
{
    bool status = false; /* return value */
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject && transition < MAX_BACNET_EVENT_TRANSITION) {
        pObject->Event_Message_Texts_Custom[transition] = custom_text;
        status = true;
    }

    return status;
}

/**
 * @brief Encode a EventTimeStamps property element
 * @param object_instance [in] BACnet network port object instance number
 * @param index [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Analog_Input_Event_Time_Stamps_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = 0, len = 0;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object(object_instance);
    if (pObject) {
        if (index < MAX_BACNET_EVENT_TRANSITION) {
            len = encode_opening_tag(apdu, TIME_STAMP_DATETIME);
            apdu_len += len;
            if (apdu) {
                apdu += len;
            }
            len = encode_application_date(
                apdu, &pObject->Event_Time_Stamps[index].date);
            apdu_len += len;
            if (apdu) {
                apdu += len;
            }
            len = encode_application_time(
                apdu, &pObject->Event_Time_Stamps[index].time);
            apdu_len += len;
            if (apdu) {
                apdu += len;
            }
            len = encode_closing_tag(apdu, TIME_STAMP_DATETIME);
            apdu_len += len;
        } else {
            apdu_len = BACNET_STATUS_ERROR;
        }
    } else {
        apdu_len = BACNET_STATUS_ERROR;
    }

    return apdu_len;
}

/**
 * @brief Encode a BACnetARRAY property element
 * @param object_instance [in] object instance number
 * @param index [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Analog_Input_Event_Message_Texts_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    const char *text = NULL; /* return value */
    BACNET_CHARACTER_STRING char_string = { 0 };

    text = Analog_Input_Event_Message_Text(object_instance, index);
    if (text) {
        characterstring_init_ansi(&char_string, text);
        apdu_len = encode_application_character_string(apdu, &char_string);
    }

    return apdu_len;
}
#endif

/**
 * @brief For a given object instance-number, handles the ReadProperty service
 * @param  rpdata Property requested, see for BACNET_READ_PROPERTY_DATA details.
 * @return apdu len, or BACNET_STATUS_ERROR on error
 */
int Analog_Input_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    uint8_t *apdu = NULL;
    BACNET_BIT_STRING bit_string;
    BACNET_CHARACTER_STRING char_string;
    float real_value = 1.414f;
    bool state = false;
#if defined(INTRINSIC_REPORTING)
    int apdu_size = 0;
#endif
    struct analog_input_descr *pObject;

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    pObject = Analog_Input_Object(rpdata->object_instance);
    if (!pObject) {
        return BACNET_STATUS_ERROR;
    }
    apdu = rpdata->application_data;
#if defined(INTRINSIC_REPORTING)
    apdu_size = rpdata->application_data_len;
#endif
    switch ((int)rpdata->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            apdu_len = encode_application_object_id(
                &apdu[0], Object_Type, rpdata->object_instance);
            break;
        case PROP_OBJECT_NAME:
            Analog_Input_Object_Name(rpdata->object_instance, &char_string);
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len = encode_application_enumerated(&apdu[0], Object_Type);
            break;
        case PROP_PRESENT_VALUE:
            real_value = Analog_Input_Present_Value(rpdata->object_instance);
            apdu_len = encode_application_real(&apdu[0], real_value);
            break;
        case PROP_STATUS_FLAGS:
            bitstring_init(&bit_string);
            bitstring_set_bit(
                &bit_string, STATUS_FLAG_IN_ALARM,
                pObject->Event_State != EVENT_STATE_NORMAL);
            state = Analog_Input_Fault(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_FAULT, state);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OVERRIDDEN, false);
            state = Analog_Input_Out_Of_Service(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OUT_OF_SERVICE, state);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_EVENT_STATE:
            apdu_len = encode_application_enumerated(
                &apdu[0], Analog_Input_Event_State(rpdata->object_instance));
            break;
        case PROP_RELIABILITY:
            apdu_len =
                encode_application_enumerated(&apdu[0], pObject->Reliability);
            break;
        case PROP_OUT_OF_SERVICE:
            apdu_len =
                encode_application_boolean(&apdu[0], pObject->Out_Of_Service);
            break;
        case PROP_UNITS:
            apdu_len = encode_application_enumerated(&apdu[0], pObject->Units);
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(
                &char_string,
                Analog_Input_Description(rpdata->object_instance));
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_COV_INCREMENT:
            apdu_len =
                encode_application_real(&apdu[0], pObject->COV_Increment);
            break;
        case PROP_MIN_PRES_VALUE:
            apdu_len =
                encode_application_real(&apdu[0], pObject->Min_Pres_Value);
            break;
        case PROP_MAX_PRES_VALUE:
            apdu_len =
                encode_application_real(&apdu[0], pObject->Max_Pres_Value);
            break;
#if defined(INTRINSIC_REPORTING)
        case PROP_TIME_DELAY:
            apdu_len =
                encode_application_unsigned(&apdu[0], pObject->Time_Delay);
            break;
        case PROP_NOTIFICATION_CLASS:
            apdu_len = encode_application_unsigned(
                &apdu[0], pObject->Notification_Class);
            break;
        case PROP_HIGH_LIMIT:
            apdu_len = encode_application_real(&apdu[0], pObject->High_Limit);
            break;
        case PROP_LOW_LIMIT:
            apdu_len = encode_application_real(&apdu[0], pObject->Low_Limit);
            break;
        case PROP_DEADBAND:
            apdu_len = encode_application_real(&apdu[0], pObject->Deadband);
            break;
        case PROP_LIMIT_ENABLE:
            bitstring_init(&bit_string);
            bitstring_set_bit(
                &bit_string, 0,
                (pObject->Limit_Enable & EVENT_LOW_LIMIT_ENABLE) ? true
                                                                 : false);
            bitstring_set_bit(
                &bit_string, 1,
                (pObject->Limit_Enable & EVENT_HIGH_LIMIT_ENABLE) ? true
                                                                  : false);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_EVENT_ENABLE:
            bitstring_init(&bit_string);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_OFFNORMAL,
                (pObject->Event_Enable & EVENT_ENABLE_TO_OFFNORMAL) ? true
                                                                    : false);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_FAULT,
                (pObject->Event_Enable & EVENT_ENABLE_TO_FAULT) ? true : false);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_NORMAL,
                (pObject->Event_Enable & EVENT_ENABLE_TO_NORMAL) ? true
                                                                 : false);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_EVENT_DETECTION_ENABLE:
            apdu_len = encode_application_boolean(
                &apdu[0], pObject->Event_Detection_Enable);
            break;
        case PROP_ACKED_TRANSITIONS:
            bitstring_init(&bit_string);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_OFFNORMAL,
                pObject->Acked_Transitions[TRANSITION_TO_OFFNORMAL].bIsAcked);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_FAULT,
                pObject->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked);
            bitstring_set_bit(
                &bit_string, TRANSITION_TO_NORMAL,
                pObject->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_NOTIFY_TYPE:
            apdu_len = encode_application_enumerated(
                &apdu[0], pObject->Notify_Type ? NOTIFY_EVENT : NOTIFY_ALARM);
            break;
        case PROP_EVENT_TIME_STAMPS:
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Analog_Input_Event_Time_Stamps_Encode,
                MAX_BACNET_EVENT_TRANSITION, apdu, apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_EVENT_MESSAGE_TEXTS:
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Analog_Input_Event_Message_Texts_Encode,
                MAX_BACNET_EVENT_TRANSITION, apdu, apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
#endif
        default:
            rpdata->error_class = ERROR_CLASS_PROPERTY;
            rpdata->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            apdu_len = BACNET_STATUS_ERROR;
            break;
    }

    return apdu_len;
}

/**
 * @brief WriteProperty handler for this object.  For the given WriteProperty
 * data, the application_data is loaded or the error flags are set.
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return false if an error is loaded, true if no errors
 */
bool Analog_Input_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_RELIABILITY reliability = RELIABILITY_NO_FAULT_DETECTED;
    struct analog_input_descr *pObject;

    /* Valid data? */
    if (wp_data == NULL) {
        return false;
    }
    /* decode the some of the request */
    len = bacapp_decode_application_data(
        wp_data->application_data, wp_data->application_data_len, &value);
    /* FIXME: len < application_data_len: more data? */
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    pObject = Analog_Input_Object(wp_data->object_instance);
    if (!pObject) {
        return false;
    }
    switch (wp_data->object_property) {
        case PROP_OBJECT_NAME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Analog_Input_Object_Name_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_DESCRIPTION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Analog_Input_Description_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_PRESENT_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                if (pObject->Out_Of_Service == true) {
                    Analog_Input_Present_Value_Set(
                        wp_data->object_instance, value.type.Real);
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                    status = false;
                }
            }
            break;
        case PROP_RELIABILITY:
            status = write_property_reliability_decode(
                wp_data, Analog_Input_Out_Of_Service(wp_data->object_instance),
                &reliability, RELIABILITY_PROPRIETARY_MAX);
            if (status) {
                status = Analog_Input_Reliability_Set(
                    wp_data->object_instance, reliability);
            }
            break;
        case PROP_OUT_OF_SERVICE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Analog_Input_Out_Of_Service_Set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_UNITS:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_ENUMERATED);
            if (status) {
                if (value.type.Enumerated <= UINT16_MAX) {
                    pObject->Units = value.type.Enumerated;
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_COV_INCREMENT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                if (value.type.Real >= 0.0f) {
                    Analog_Input_COV_Increment_Set(
                        wp_data->object_instance, value.type.Real);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
#if defined(INTRINSIC_REPORTING)
        case PROP_TIME_DELAY:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                pObject->Time_Delay = value.type.Unsigned_Int;
                pObject->Remaining_Time_Delay = pObject->Time_Delay;
            }
            break;
        case PROP_NOTIFICATION_CLASS:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                pObject->Notification_Class = value.type.Unsigned_Int;
            }
            break;
        case PROP_HIGH_LIMIT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                pObject->High_Limit = value.type.Real;
            }
            break;
        case PROP_LOW_LIMIT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                pObject->Low_Limit = value.type.Real;
            }
            break;
        case PROP_DEADBAND:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_REAL);
            if (status) {
                pObject->Deadband = value.type.Real;
            }
            break;
        case PROP_LIMIT_ENABLE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BIT_STRING);
            if (status) {
                if (value.type.Bit_String.bits_used == 2) {
                    pObject->Limit_Enable = value.type.Bit_String.value[0];
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    status = false;
                }
            }
            break;
        case PROP_EVENT_ENABLE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BIT_STRING);
            if (status) {
                if (value.type.Bit_String.bits_used == 3) {
                    pObject->Event_Enable = value.type.Bit_String.value[0];
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    status = false;
                }
            }
            break;
        case PROP_NOTIFY_TYPE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_ENUMERATED);
            if (status) {
                switch ((BACNET_NOTIFY_TYPE)value.type.Enumerated) {
                    case NOTIFY_EVENT:
                        pObject->Notify_Type = 1;
                        break;
                    case NOTIFY_ALARM:
                        pObject->Notify_Type = 0;
                        break;
                    default:
                        wp_data->error_class = ERROR_CLASS_PROPERTY;
                        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                        status = false;
                        break;
                }
            }
            break;
#endif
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
            OBJECT_ANALOG_INPUT, wp_data->object_instance);
    }

    return status;
}

#if defined(INTRINSIC_REPORTING)
static const char *Analog_Input_Event_Message(
    struct analog_input_descr *pObject,
    enum BACnetEventTransitionBits transition,
    const char *default_text)
{
    if (pObject && transition < MAX_BACNET_EVENT_TRANSITION &&
        pObject->Event_Message_Texts_Custom[transition]) {
        return pObject->Event_Message_Texts_Custom[transition];
    }
    return default_text;
}
#endif

/**
 * @brief Handles the Intrinsic Reporting Service for the Analog Input Object
 * @param  object_instance - object-instance number of the object
 */
void Analog_Input_Intrinsic_Reporting(uint32_t object_instance)
{
#if defined(INTRINSIC_REPORTING)
    BACNET_EVENT_NOTIFICATION_DATA event_data = { 0 };
    const char *msgText = NULL;
    BACNET_CHARACTER_STRING msgCharString = { 0 };
    struct analog_input_descr *CurrentAI = NULL;
    uint8_t FromState = 0;
    uint8_t ToState = 0;
    float ExceededLimit = 0.0f;
    float PresentVal = 0.0f;
    BACNET_RELIABILITY Reliability = RELIABILITY_NO_FAULT_DETECTED;
    BACNET_PROPERTY_VALUE propertyValues = { 0 };
    bool SendNotify = false;

    CurrentAI = Analog_Input_Object(object_instance);
    if (!CurrentAI) {
        return;
    }

    /* check whether Intrinsic reporting is enabled */
    if (!CurrentAI->Event_Detection_Enable) {
        return; /* limits are not configured */
    }

    if (CurrentAI->Ack_notify_data.bSendAckNotify) {
        /* clean bSendAckNotify flag */
        CurrentAI->Ack_notify_data.bSendAckNotify = false;
        /* copy toState */
        ToState = CurrentAI->Ack_notify_data.EventState;
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Analog-Input[%d]: Send AckNotification.\n", object_instance);
        msgText = "AckNotification";
        /* Notify Type */
        event_data.notifyType = NOTIFY_ACK_NOTIFICATION;
        /* Send EventNotification. */
        SendNotify = true;
    } else {
        PresentVal = CurrentAI->Present_Value;
        FromState = CurrentAI->Event_State;
        Reliability = CurrentAI->Reliability;
        if (Reliability != RELIABILITY_NO_FAULT_DETECTED) {
            /*Fault detection takes precedence over the detection of normal and
            offnormal states. As such, when Reliability has a value other than
            NO_FAULT_DETECTED, the event-state-detection process will determine
            the object's event state to be FAULT.*/
            CurrentAI->Event_State = EVENT_STATE_FAULT;
        } else if (FromState == EVENT_STATE_FAULT) {
            CurrentAI->Event_State = EVENT_STATE_NORMAL;
        } else {
            switch (CurrentAI->Event_State) {
                case EVENT_STATE_NORMAL:
                    /* A TO-OFFNORMAL event is generated under these conditions:
                    (a) the Present_Value must exceed the High_Limit for a
                    minimum period of time, specified in the Time_Delay
                    property, and (b) the HighLimitEnable flag must be set in
                    the Limit_Enable property, and (c) the TO-OFFNORMAL flag
                    must be set in the Event_Enable property. */
                    if ((PresentVal > CurrentAI->High_Limit) &&
                        ((CurrentAI->Limit_Enable & EVENT_HIGH_LIMIT_ENABLE) ==
                         EVENT_HIGH_LIMIT_ENABLE) &&
                        ((CurrentAI->Event_Enable &
                          EVENT_ENABLE_TO_OFFNORMAL) ==
                         EVENT_ENABLE_TO_OFFNORMAL)) {
                        if (!CurrentAI->Remaining_Time_Delay) {
                            CurrentAI->Event_State = EVENT_STATE_HIGH_LIMIT;
                        } else {
                            CurrentAI->Remaining_Time_Delay--;
                        }
                        break;
                    }
                    /* A TO-OFFNORMAL event is generated under these conditions:
                    (a) the Present_Value must exceed the Low_Limit plus the
                    Deadband for a minimum period of time, specified in the
                    Time_Delay property, and (b) the LowLimitEnable flag must be
                    set in the Limit_Enable property, and
                    (c) the TO-NORMAL flag must be set in the Event_Enable
                    property. */
                    if ((PresentVal < CurrentAI->Low_Limit) &&
                        ((CurrentAI->Limit_Enable & EVENT_LOW_LIMIT_ENABLE) ==
                         EVENT_LOW_LIMIT_ENABLE) &&
                        ((CurrentAI->Event_Enable &
                          EVENT_ENABLE_TO_OFFNORMAL) ==
                         EVENT_ENABLE_TO_OFFNORMAL)) {
                        if (!CurrentAI->Remaining_Time_Delay) {
                            CurrentAI->Event_State = EVENT_STATE_LOW_LIMIT;
                        } else {
                            CurrentAI->Remaining_Time_Delay--;
                        }
                        break;
                    }
                    /* value of the object is still in the same event state */
                    CurrentAI->Remaining_Time_Delay = CurrentAI->Time_Delay;
                    break;
                case EVENT_STATE_HIGH_LIMIT:
                    /* Once exceeded, the Present_Value must fall below the
                    High_Limit minus the Deadband before a TO-NORMAL event is
                    generated under these conditions: (a) the Present_Value must
                    fall below the High_Limit minus the Deadband for a minimum
                    period of time, specified in the Time_Delay property, and
                    (b) the HighLimitEnable flag must be set in the Limit_Enable
                    property, and (c) the TO-NORMAL flag must be set in the
                    Event_Enable property. */
                    if (((PresentVal <
                          CurrentAI->High_Limit - CurrentAI->Deadband) &&
                         ((CurrentAI->Limit_Enable & EVENT_HIGH_LIMIT_ENABLE) ==
                          EVENT_HIGH_LIMIT_ENABLE) &&
                         ((CurrentAI->Event_Enable & EVENT_ENABLE_TO_NORMAL) ==
                          EVENT_ENABLE_TO_NORMAL)) ||
                        /* 13.3.6 (c) If pCurrentState is HIGH_LIMIT, and the
                         * HighLimitEnable flag of pLimitEnable is FALSE, then
                         * indicate a transition to the NORMAL event state. */
                        (!(CurrentAI->Limit_Enable &
                           EVENT_HIGH_LIMIT_ENABLE))) {
                        if ((!CurrentAI->Remaining_Time_Delay) ||
                            (!(CurrentAI->Limit_Enable &
                               EVENT_HIGH_LIMIT_ENABLE))) {
                            CurrentAI->Event_State = EVENT_STATE_NORMAL;
                        } else {
                            CurrentAI->Remaining_Time_Delay--;
                        }
                        break;
                    }
                    /* value of the object is still in the same event state */
                    CurrentAI->Remaining_Time_Delay = CurrentAI->Time_Delay;
                    break;
                case EVENT_STATE_LOW_LIMIT:
                    /* Once the Present_Value has fallen below the Low_Limit,
                    the Present_Value must exceed the Low_Limit plus the
                    Deadband before a TO-NORMAL event is generated under these
                    conditions: (a) the Present_Value must exceed the Low_Limit
                    plus the Deadband for a minimum period of time, specified in
                    the Time_Delay property, and (b) the LowLimitEnable flag
                    must be set in the Limit_Enable property, and (c) the
                    TO-NORMAL flag must be set in the Event_Enable property. */
                    if (((PresentVal >
                          CurrentAI->Low_Limit + CurrentAI->Deadband) &&
                         ((CurrentAI->Limit_Enable & EVENT_LOW_LIMIT_ENABLE) ==
                          EVENT_LOW_LIMIT_ENABLE) &&
                         ((CurrentAI->Event_Enable & EVENT_ENABLE_TO_NORMAL) ==
                          EVENT_ENABLE_TO_NORMAL)) ||
                        /* 13.3.6 (f) If pCurrentState is LOW_LIMIT, and the
                         * LowLimitEnable flag of pLimitEnable is FALSE, then
                         * indicate a transition to the NORMAL event state. */
                        (!(CurrentAI->Limit_Enable & EVENT_LOW_LIMIT_ENABLE))) {
                        if ((!CurrentAI->Remaining_Time_Delay) ||
                            (!(CurrentAI->Limit_Enable &
                               EVENT_LOW_LIMIT_ENABLE))) {
                            CurrentAI->Event_State = EVENT_STATE_NORMAL;
                        } else {
                            CurrentAI->Remaining_Time_Delay--;
                        }
                        break;
                    }
                    /* value of the object is still in the same event state */
                    CurrentAI->Remaining_Time_Delay = CurrentAI->Time_Delay;
                    break;
                default:
                    return; /* shouldn't happen */
            } /* switch (FromState) */
        }
        ToState = CurrentAI->Event_State;
        if (FromState != ToState ||
            (ToState == EVENT_STATE_FAULT &&
             Reliability != CurrentAI->Last_ToFault_Event_Reliability)) {
            /* Event_State has changed.
               Need to fill only the basic parameters of this type of event.
               Other parameters will be filled in common function. */
            switch (ToState) {
                case EVENT_STATE_HIGH_LIMIT:
                    ExceededLimit = CurrentAI->High_Limit;
                    msgText = Analog_Input_Event_Message(
                        CurrentAI, TRANSITION_TO_OFFNORMAL,
                        "Goes to high limit");
                    break;

                case EVENT_STATE_LOW_LIMIT:
                    ExceededLimit = CurrentAI->Low_Limit;
                    msgText = Analog_Input_Event_Message(
                        CurrentAI, TRANSITION_TO_OFFNORMAL,
                        "Goes to low limit");
                    break;

                case EVENT_STATE_NORMAL:
                    if (FromState == EVENT_STATE_HIGH_LIMIT) {
                        ExceededLimit = CurrentAI->High_Limit;
                        msgText = Analog_Input_Event_Message(
                            CurrentAI, TRANSITION_TO_NORMAL,
                            "Back to normal state from high limit");
                    } else if (FromState == EVENT_STATE_LOW_LIMIT) {
                        ExceededLimit = CurrentAI->Low_Limit;
                        msgText = Analog_Input_Event_Message(
                            CurrentAI, TRANSITION_TO_NORMAL,
                            "Back to normal state from low limit");
                    } else {
                        ExceededLimit = 0;
                        msgText = Analog_Input_Event_Message(
                            CurrentAI, TRANSITION_TO_NORMAL,
                            "Back to normal state from fault");
                    }
                    break;

                case EVENT_STATE_FAULT:
                    ExceededLimit = 0;
                    msgText = Analog_Input_Event_Message(
                        CurrentAI, TRANSITION_TO_FAULT,
                        bactext_reliability_name(Reliability));
                    CurrentAI->Last_ToFault_Event_Reliability = Reliability;
                    break;

                default:
                    ExceededLimit = 0;
                    break;
            } /* switch (ToState) */
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr,
                "Analog-Input[%d]: Event_State goes from %s to %s.\n",
                object_instance, bactext_event_state_name(FromState),
                bactext_event_state_name(ToState));
            /* Notify Type */
            event_data.notifyType = CurrentAI->Notify_Type;

            /* Send EventNotification. */
            SendNotify = true;
        }
    }
    if (SendNotify) {
        /* Event Object Identifier */
        event_data.eventObjectIdentifier.type = Object_Type;
        event_data.eventObjectIdentifier.instance = object_instance;
        /* Time Stamp */
        event_data.timeStamp.tag = TIME_STAMP_DATETIME;
        if (event_data.notifyType != NOTIFY_ACK_NOTIFICATION) {
            datetime_local(
                &event_data.timeStamp.value.dateTime.date,
                &event_data.timeStamp.value.dateTime.time, NULL, NULL);
            /* set eventType and fill Event_Time_Stamps and
             * Event_Message_Texts*/
            switch (ToState) {
                case EVENT_STATE_HIGH_LIMIT:
                case EVENT_STATE_LOW_LIMIT:
                    event_data.eventType = EVENT_OUT_OF_RANGE;
                    datetime_copy(
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_OFFNORMAL],
                        &event_data.timeStamp.value.dateTime);
                    CurrentAI->Event_Message_Texts[TRANSITION_TO_OFFNORMAL] =
                        msgText;
                    break;
                case EVENT_STATE_FAULT:
                    event_data.eventType = EVENT_CHANGE_OF_RELIABILITY;
                    datetime_copy(
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_FAULT],
                        &event_data.timeStamp.value.dateTime);
                    CurrentAI->Event_Message_Texts[TRANSITION_TO_FAULT] =
                        msgText;
                    break;
                case EVENT_STATE_NORMAL:
                    event_data.eventType = FromState == EVENT_STATE_FAULT
                        ? EVENT_CHANGE_OF_RELIABILITY
                        : EVENT_OUT_OF_RANGE;
                    datetime_copy(
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_NORMAL],
                        &event_data.timeStamp.value.dateTime);
                    CurrentAI->Event_Message_Texts[TRANSITION_TO_NORMAL] =
                        msgText;
                    break;
                default:
                    break;
            }
        } else {
            /* fill event_data timeStamp */
            switch (ToState) {
                case EVENT_STATE_HIGH_LIMIT:
                case EVENT_STATE_LOW_LIMIT:
                    event_data.eventType = EVENT_OUT_OF_RANGE;
                    datetime_copy(
                        &event_data.timeStamp.value.dateTime,
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_OFFNORMAL]);
                    break;
                case EVENT_STATE_FAULT:
                    event_data.eventType = EVENT_CHANGE_OF_RELIABILITY;
                    datetime_copy(
                        &event_data.timeStamp.value.dateTime,
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_FAULT]);
                    break;
                case EVENT_STATE_NORMAL:
                    event_data.eventType = FromState == EVENT_STATE_FAULT
                        ? EVENT_CHANGE_OF_RELIABILITY
                        : EVENT_OUT_OF_RANGE;
                    datetime_copy(
                        &event_data.timeStamp.value.dateTime,
                        &CurrentAI->Event_Time_Stamps[TRANSITION_TO_NORMAL]);
                    break;
                default:
                    break;
            }
        }
        /* Notification Class */
        event_data.notificationClass = CurrentAI->Notification_Class;
        /* Message Text */
        characterstring_init_ansi(&msgCharString, msgText);
        event_data.messageText = &msgCharString;
        /* Notify Type */
        /* filled before */
        /* From State */
        if (event_data.notifyType != NOTIFY_ACK_NOTIFICATION) {
            event_data.fromState = FromState;
        }
        /* To State */
        event_data.toState = CurrentAI->Event_State;
        /* Event Values */
        if (event_data.notifyType != NOTIFY_ACK_NOTIFICATION) {
            if (event_data.eventType == EVENT_OUT_OF_RANGE) {
                /* Value that exceeded a limit. */
                event_data.notificationParams.outOfRange.exceedingValue =
                    PresentVal;
                /* Status_Flags of the referenced object. */
                bitstring_init(
                    &event_data.notificationParams.outOfRange.statusFlags);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_IN_ALARM,
                    CurrentAI->Event_State != EVENT_STATE_NORMAL);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_FAULT, false);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_OVERRIDDEN, false);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_OUT_OF_SERVICE, CurrentAI->Out_Of_Service);
                /* Deadband used for limit checking. */
                event_data.notificationParams.outOfRange.deadband =
                    CurrentAI->Deadband;
                /* Limit that was exceeded. */
                event_data.notificationParams.outOfRange.exceededLimit =
                    ExceededLimit;
            } else {
                event_data.notificationParams.changeOfReliability.reliability =
                    Reliability;

                propertyValues.propertyIdentifier = PROP_PRESENT_VALUE;
                propertyValues.propertyArrayIndex = BACNET_ARRAY_ALL;
                propertyValues.value.tag = BACNET_APPLICATION_TAG_REAL;
                propertyValues.value.type.Real = PresentVal;
                event_data.notificationParams.changeOfReliability
                    .propertyValues = &propertyValues;

                bitstring_init(&event_data.notificationParams
                                    .changeOfReliability.statusFlags);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_IN_ALARM, false);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_FAULT,
                    CurrentAI->Event_State != EVENT_STATE_NORMAL);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_OVERRIDDEN, false);
                bitstring_set_bit(
                    &event_data.notificationParams.outOfRange.statusFlags,
                    STATUS_FLAG_OUT_OF_SERVICE, CurrentAI->Out_Of_Service);
            }
        }
        /* add data from notification class */
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Analog-Input[%d]: Notification Class[%d]-%s "
            "%u/%u/%u-%u:%u:%u.%u!\n",
            object_instance, event_data.notificationClass,
            bactext_event_type_name(event_data.eventType),
            (unsigned)event_data.timeStamp.value.dateTime.date.year,
            (unsigned)event_data.timeStamp.value.dateTime.date.month,
            (unsigned)event_data.timeStamp.value.dateTime.date.day,
            (unsigned)event_data.timeStamp.value.dateTime.time.hour,
            (unsigned)event_data.timeStamp.value.dateTime.time.min,
            (unsigned)event_data.timeStamp.value.dateTime.time.sec,
            (unsigned)event_data.timeStamp.value.dateTime.time.hundredths);
        Notification_Class_common_reporting_function(&event_data);
        /* Ack required */
        if ((event_data.notifyType != NOTIFY_ACK_NOTIFICATION) &&
            (event_data.ackRequired == true)) {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr, "Analog-Input[%d]: Ack Required!\n",
                object_instance);
            switch (event_data.toState) {
                case EVENT_STATE_OFFNORMAL:
                case EVENT_STATE_HIGH_LIMIT:
                case EVENT_STATE_LOW_LIMIT:
                    CurrentAI->Acked_Transitions[TRANSITION_TO_OFFNORMAL]
                        .bIsAcked = false;
                    CurrentAI->Acked_Transitions[TRANSITION_TO_OFFNORMAL]
                        .Time_Stamp = event_data.timeStamp.value.dateTime;
                    break;
                case EVENT_STATE_FAULT:
                    CurrentAI->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked =
                        false;
                    CurrentAI->Acked_Transitions[TRANSITION_TO_FAULT]
                        .Time_Stamp = event_data.timeStamp.value.dateTime;
                    break;
                case EVENT_STATE_NORMAL:
                    CurrentAI->Acked_Transitions[TRANSITION_TO_NORMAL]
                        .bIsAcked = false;
                    CurrentAI->Acked_Transitions[TRANSITION_TO_NORMAL]
                        .Time_Stamp = event_data.timeStamp.value.dateTime;
                    break;
                default: /* shouldn't happen */
                    break;
            }
        }
    }
#else
    (void)object_instance;
#endif /* defined(INTRINSIC_REPORTING) */
}

#if defined(INTRINSIC_REPORTING)
/**
 * @brief Handles getting the Event Information for the Analog Input Object
 * @param  index - index number of the object 0..count
 * @param  getevent_data - data for the Event Information
 * @return 1 if an active event is found, 0 if no active event, -1 if
 * end of list
 */
int Analog_Input_Event_Information(
    unsigned index, BACNET_GET_EVENT_INFORMATION_DATA *getevent_data)
{
    bool IsNotAckedTransitions;
    bool IsActiveEvent;
    int i;
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object_Index(index);
    if (pObject) {
        /* Event_State not equal to NORMAL */
        IsActiveEvent = (pObject->Event_State != EVENT_STATE_NORMAL);

        /* Acked_Transitions property, which has at least one of the bits
           (TO-OFFNORMAL, TO-FAULT, TONORMAL) set to FALSE. */
        IsNotAckedTransitions =
            (pObject->Acked_Transitions[TRANSITION_TO_OFFNORMAL].bIsAcked ==
             false) ||
            (pObject->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked ==
             false) ||
            (pObject->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked ==
             false);
    } else {
        return -1; /* end of list  */
    }
    if ((IsActiveEvent) || (IsNotAckedTransitions)) {
        /* Object Identifier */
        getevent_data->objectIdentifier.type = Object_Type;
        getevent_data->objectIdentifier.instance =
            Analog_Input_Index_To_Instance(index);
        /* Event State */
        getevent_data->eventState = pObject->Event_State;
        /* Acknowledged Transitions */
        bitstring_init(&getevent_data->acknowledgedTransitions);
        bitstring_set_bit(
            &getevent_data->acknowledgedTransitions, TRANSITION_TO_OFFNORMAL,
            pObject->Acked_Transitions[TRANSITION_TO_OFFNORMAL].bIsAcked);
        bitstring_set_bit(
            &getevent_data->acknowledgedTransitions, TRANSITION_TO_FAULT,
            pObject->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked);
        bitstring_set_bit(
            &getevent_data->acknowledgedTransitions, TRANSITION_TO_NORMAL,
            pObject->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked);
        /* Event Time Stamps */
        for (i = 0; i < 3; i++) {
            getevent_data->eventTimeStamps[i].tag = TIME_STAMP_DATETIME;
            getevent_data->eventTimeStamps[i].value.dateTime =
                pObject->Event_Time_Stamps[i];
        }
        /* Notify Type */
        getevent_data->notifyType = pObject->Notify_Type;
        /* Event Enable */
        bitstring_init(&getevent_data->eventEnable);
        bitstring_set_bit(
            &getevent_data->eventEnable, TRANSITION_TO_OFFNORMAL,
            (pObject->Event_Enable & EVENT_ENABLE_TO_OFFNORMAL) ? true : false);
        bitstring_set_bit(
            &getevent_data->eventEnable, TRANSITION_TO_FAULT,
            (pObject->Event_Enable & EVENT_ENABLE_TO_FAULT) ? true : false);
        bitstring_set_bit(
            &getevent_data->eventEnable, TRANSITION_TO_NORMAL,
            (pObject->Event_Enable & EVENT_ENABLE_TO_NORMAL) ? true : false);
        /* Event Priorities */
        Notification_Class_Get_Priorities(
            pObject->Notification_Class, getevent_data->eventPriorities);

        return 1; /* active event */
    } else {
        return 0; /* no active event at this index */
    }
}

/**
 * @brief Acknowledges the Event Information for the Analog Input Object
 * @param alarmack_data - data for the Event Acknowledgement
 * @param error_code - error code for the Event Acknowledgement
 * @return 1 if successful, -1 if error, -2 if request is out-of-range
 */
int Analog_Input_Alarm_Ack(
    BACNET_ALARM_ACK_DATA *alarmack_data, BACNET_ERROR_CODE *error_code)
{
    struct analog_input_descr *CurrentAI;

    if (!alarmack_data) {
        return -1;
    }
    CurrentAI =
        Analog_Input_Object(alarmack_data->eventObjectIdentifier.instance);
    if (!CurrentAI) {
        *error_code = ERROR_CODE_UNKNOWN_OBJECT;
        return -1;
    }
    switch (alarmack_data->eventStateAcked) {
        case EVENT_STATE_OFFNORMAL:
        case EVENT_STATE_HIGH_LIMIT:
        case EVENT_STATE_LOW_LIMIT:
            if (CurrentAI->Acked_Transitions[TRANSITION_TO_OFFNORMAL]
                    .bIsAcked == false) {
                if (alarmack_data->eventTimeStamp.tag != TIME_STAMP_DATETIME) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                if (datetime_compare(
                        &CurrentAI->Acked_Transitions[TRANSITION_TO_OFFNORMAL]
                             .Time_Stamp,
                        &alarmack_data->eventTimeStamp.value.dateTime) > 0) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                /* Send ack notification */
                CurrentAI->Acked_Transitions[TRANSITION_TO_OFFNORMAL].bIsAcked =
                    true;
            } else if (
                alarmack_data->eventStateAcked == CurrentAI->Event_State) {
                /* Send ack notification */
            } else {
                *error_code = ERROR_CODE_INVALID_EVENT_STATE;
                return -1;
            }
            break;

        case EVENT_STATE_FAULT:
            if (CurrentAI->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked ==
                false) {
                if (alarmack_data->eventTimeStamp.tag != TIME_STAMP_DATETIME) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                if (datetime_compare(
                        &CurrentAI->Acked_Transitions[TRANSITION_TO_FAULT]
                             .Time_Stamp,
                        &alarmack_data->eventTimeStamp.value.dateTime) > 0) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                /* Send ack notification */
                CurrentAI->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked =
                    true;
            } else if (
                alarmack_data->eventStateAcked == CurrentAI->Event_State) {
                /* Send ack notification */
            } else {
                *error_code = ERROR_CODE_INVALID_EVENT_STATE;
                return -1;
            }
            break;

        case EVENT_STATE_NORMAL:
            if (CurrentAI->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked ==
                false) {
                if (alarmack_data->eventTimeStamp.tag != TIME_STAMP_DATETIME) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                if (datetime_compare(
                        &CurrentAI->Acked_Transitions[TRANSITION_TO_NORMAL]
                             .Time_Stamp,
                        &alarmack_data->eventTimeStamp.value.dateTime) > 0) {
                    *error_code = ERROR_CODE_INVALID_TIME_STAMP;
                    return -1;
                }
                /* Send ack notification */
                CurrentAI->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked =
                    true;
            } else if (
                alarmack_data->eventStateAcked == CurrentAI->Event_State) {
                /* Send ack notification */
            } else {
                *error_code = ERROR_CODE_INVALID_EVENT_STATE;
                return -1;
            }
            break;

        default:
            return -2;
    }
    /* Need to send AckNotification. */
    CurrentAI->Ack_notify_data.bSendAckNotify = true;
    CurrentAI->Ack_notify_data.EventState = alarmack_data->eventStateAcked;

    return 1;
}

/**
 * @brief Handles getting the Alarm Summary for the Analog Input Object
 * @param  index - index number of the object 0..count
 * @param  getalarm_data - data for the Alarm Summary
 * @return 1 if an active alarm is found, 0 if no active alarm, -1 if
 * end of list
 */
int Analog_Input_Alarm_Summary(
    unsigned index, BACNET_GET_ALARM_SUMMARY_DATA *getalarm_data)
{
    struct analog_input_descr *pObject;

    pObject = Analog_Input_Object_Index(index);
    if (pObject) {
        /* Event_State is not equal to NORMAL  and
           Notify_Type property value is ALARM */
        if ((pObject->Event_State != EVENT_STATE_NORMAL) &&
            (pObject->Notify_Type == NOTIFY_ALARM)) {
            /* Object Identifier */
            getalarm_data->objectIdentifier.type = Object_Type;
            getalarm_data->objectIdentifier.instance =
                Analog_Input_Index_To_Instance(index);
            /* Alarm State */
            getalarm_data->alarmState = pObject->Event_State;
            /* Acknowledged Transitions */
            bitstring_init(&getalarm_data->acknowledgedTransitions);
            bitstring_set_bit(
                &getalarm_data->acknowledgedTransitions,
                TRANSITION_TO_OFFNORMAL,
                pObject->Acked_Transitions[TRANSITION_TO_OFFNORMAL].bIsAcked);
            bitstring_set_bit(
                &getalarm_data->acknowledgedTransitions, TRANSITION_TO_FAULT,
                pObject->Acked_Transitions[TRANSITION_TO_FAULT].bIsAcked);
            bitstring_set_bit(
                &getalarm_data->acknowledgedTransitions, TRANSITION_TO_NORMAL,
                pObject->Acked_Transitions[TRANSITION_TO_NORMAL].bIsAcked);
            return 1; /* active alarm */
        } else {
            return 0; /* no active alarm at this index */
        }
    } else {
        return -1; /* end of list  */
    }
}
#endif /* defined(INTRINSIC_REPORTING) */

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void *Analog_Input_Context_Get(uint32_t object_instance)
{
    struct analog_input_descr *pObject;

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
void Analog_Input_Context_Set(uint32_t object_instance, void *context)
{
    struct analog_input_descr *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Context = context;
    }
}

/**
 * @brief Creates a Analog Input object
 * @param object_instance - object-instance number of the object
 * @return the object-instance that was created, or BACNET_MAX_INSTANCE
 */
uint32_t Analog_Input_Create(uint32_t object_instance)
{
    struct analog_input_descr *pObject = NULL;
    int index = 0;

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
        pObject = calloc(1, sizeof(struct analog_input_descr));
        if (pObject) {
            pObject->Reliability = RELIABILITY_NO_FAULT_DETECTED;
            pObject->COV_Increment = 1.0f;
            pObject->Min_Pres_Value = -FLT_MAX;
            pObject->Max_Pres_Value = FLT_MAX;
            pObject->Present_Value = 0.0f;
            pObject->Prior_Value = 0.0f;
            pObject->Units = UNITS_PERCENT;
            pObject->Out_Of_Service = false;
            pObject->Changed = false;
            pObject->Event_State = EVENT_STATE_NORMAL;
#if defined(INTRINSIC_REPORTING)
            pObject->Event_Detection_Enable = true;
            pObject->Time_Delay = 0;
            /* notification class not connected */
            pObject->Notification_Class = BACNET_MAX_INSTANCE;
            Analog_Input_Reset_Event_Properties(pObject);
#endif
            /* add to list */
            index = Keylist_Data_Add(Object_List, object_instance, pObject);
            if (index < 0) {
                free(pObject);
                return BACNET_MAX_INSTANCE;
            }
        } else {
            return BACNET_MAX_INSTANCE;
        }
    }

    return object_instance;
}

/**
 * @brief Deletes an Analog Input object
 * @param object_instance - object-instance number of the object
 * @return true if the object-instance was deleted
 */
bool Analog_Input_Delete(uint32_t object_instance)
{
    bool status = false;
    struct analog_input_descr *pObject = NULL;

    pObject = Keylist_Data_Delete(Object_List, object_instance);
    if (pObject) {
        bacnet_character_cstring_free(&pObject->Description);
        bacnet_character_cstring_free(&pObject->Object_Name);
        free(pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Deletes all the Analog Inputs and their data
 */
void Analog_Input_Cleanup(void)
{
    struct analog_input_descr *pObject;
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
                    bacnet_character_cstring_free(&pObject->Description);
                    bacnet_character_cstring_free(&pObject->Object_Name);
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
 * @brief Initializes the Analog Input object data
 */
void Analog_Input_Init(void)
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
#if defined(INTRINSIC_REPORTING)
    /* Set handler for GetEventInformation function */
    handler_get_event_information_set(
        Object_Type, Analog_Input_Event_Information);
    /* Set handler for AcknowledgeAlarm function */
    handler_alarm_ack_set(Object_Type, Analog_Input_Alarm_Ack);
    /* Set handler for GetAlarmSummary Service */
    handler_get_alarm_summary_set(Object_Type, Analog_Input_Alarm_Summary);
#endif
}
