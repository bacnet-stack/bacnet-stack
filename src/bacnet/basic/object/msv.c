/**
 * @file
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2009
 * @brief Multi-State object is an object with a present-value that
 * uses an integer data type with a sequence of 1 to N values.
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacdcode.h"
#include "bacnet/bacerror.h"
#include "bacnet/bacapp.h"
#include "bacnet/bacstr.h"
#include "bacnet/rp.h"
#include "bacnet/wp.h"
#include "bacnet/proplist.h"
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/basic/sys/state_name.h"
#include "bacnet/basic/services.h"
/* BACnet Stack Objects */
#include "bacnet/basic/object/device.h"
/* me! */
#include "bacnet/basic/object/msv.h"

struct object_data {
    bool Out_Of_Service : 1;
    bool Change_Of_Value : 1;
    bool Write_Enabled : 1;
    /* when commandable, the resolved value of the priority array */
    uint32_t Present_Value;
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
    uint32_t Priority_Array[BACNET_MAX_PRIORITY];
    uint16_t Priority_Active_Bits;
    uint32_t Relinquish_Default;
#endif
    uint8_t Reliability;
    BACNET_CHARACTER_CSTRING Object_Name;
    OS_Keylist State_List;
    BACNET_CHARACTER_CSTRING Description;
    void *Context;
};
/* Key List for storing the object data sorted by instance number  */
static OS_Keylist Object_Lists[MAX_NUM_DEVICES];
#ifdef BAC_ROUTING
#define Object_List (Object_Lists[Routed_Device_Object_Index()])
#else
#define Object_List (Object_Lists[0])
#endif
/* common object type */
static const BACNET_OBJECT_TYPE Object_Type = OBJECT_MULTI_STATE_VALUE;
/* callback for present value writes */
static multistate_value_write_present_value_callback
    Multistate_Value_Write_Present_Value_Callback;
/* default state text when none is specified */
static const char *Default_State_Text = "State 1\0"
                                        "State 2\0"
                                        "State 3\0";

/* These three arrays are used by the ReadPropertyMultiple handler */
static const int32_t Properties_Required[] = {
    /* unordered list of required properties */
    PROP_OBJECT_IDENTIFIER, PROP_OBJECT_NAME,      PROP_OBJECT_TYPE,
    PROP_PRESENT_VALUE,     PROP_STATUS_FLAGS,     PROP_EVENT_STATE,
    PROP_OUT_OF_SERVICE,    PROP_NUMBER_OF_STATES, -1
};

static const int32_t Properties_Optional[] = {
    /* unordered list of required properties */
    PROP_DESCRIPTION,
    PROP_RELIABILITY,
    PROP_STATE_TEXT,
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
    PROP_PRIORITY_ARRAY,
    PROP_RELINQUISH_DEFAULT,
#if (BACNET_PROTOCOL_REVISION >= 17)
    PROP_CURRENT_COMMAND_PRIORITY,
#endif
#endif
    -1
};

static const int32_t Properties_Proprietary[] = { -1 };

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.  */
static const int32_t Writable_Properties[] = {
    /* first property is present-value so it can be skipped if not writable */
    PROP_PRESENT_VALUE,
    /* unordered list of always writable properties */
    PROP_OUT_OF_SERVICE, PROP_STATE_TEXT, PROP_OBJECT_NAME, PROP_DESCRIPTION,
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
    PROP_RELINQUISH_DEFAULT,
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
void Multistate_Value_Property_Lists(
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
 * @brief Get the list of writable properties for a Multi-State Value object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void Multistate_Value_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    struct object_data *pObject;

    if (!properties) {
        return;
    }
    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject && (!pObject->Write_Enabled)) {
        /* skip present-value property */
        *properties = &Writable_Properties[1];
    } else {
        *properties = Writable_Properties;
    }
}

/**
 * @brief Gets an object from the list using an instance number as the key
 * @param  object_instance - object-instance number of the object
 * @return object found in the list, or NULL if not found
 */
static struct object_data *Multistate_Value_Object(uint32_t object_instance)
{
    return Keylist_Data(Object_List, object_instance);
}

/**
 * @brief For a given object instance-number, determines a 0..N index
 * of Multistate objects where N is count.
 * @param  object_instance - object-instance number of the object
 * @return  index for the given instance-number, or count (object not found)
 */
unsigned Multistate_Value_Instance_To_Index(uint32_t object_instance)
{
    return Keylist_Index(Object_List, object_instance);
}

/**
 * @brief Determines the object instance-number for a given 0..N index
 * of objects where N is the count.
 * @param  index - 0..N value
 * @return  object instance-number for a valid given index, or UINT32_MAX
 */
uint32_t Multistate_Value_Index_To_Instance(unsigned index)
{
    uint32_t instance = UINT32_MAX;

    (void)Keylist_Index_Key(Object_List, index, &instance);

    return instance;
}

/**
 * @brief Determines the number of Multistate Input objects
 * @return  Number of Multistate Input objects
 */
unsigned Multistate_Value_Count(void)
{
    return Keylist_Count(Object_List);
}

/**
 * @brief Determines if a given Multistate Input instance is valid
 * @param  object_instance - object-instance number of the object
 * @return  true if the instance is valid, and false if not
 */
bool Multistate_Value_Valid_Instance(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        return true;
    }

    return false;
}

/**
 * @brief For a given object instance-number, determines number of states
 * @param  object_instance - object-instance number of the object
 * @return  number of states 1..N
 */
uint32_t Multistate_Value_Max_States(uint32_t object_instance)
{
    uint32_t count = 0;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        count = state_name_list_count(pObject->State_List);
    }

    return count;
}

/**
 * @brief For a given object instance-number, determines the state index
 * from a state text.
 * @param  object_instance - object-instance number of the object
 * @param  state_text - C string of the state text
 * @return  state index 1..N, or 0 if not found
 */
uint32_t Multistate_Value_State_From_Text(
    uint32_t object_instance, const char *state_text)
{
    unsigned index = 0;
    const struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        index = state_name_list_index(pObject->State_List, state_text);
    }

    return index;
}

/**
 * @brief For a given object instance-number, returns the state-text in
 *  a C string.
 * @param  object_instance - object-instance number of the object
 * @param  state_index - state index number 1..N of the text requested
 * @return  C string retrieved
 */
const char *
Multistate_Value_State_Text(uint32_t object_instance, uint32_t state_index)
{
    const char *pName = NULL; /* return value */
    const struct object_data *pObject;
    KEY key;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (state_index > 0) {
            key = state_index;
            pName = Keylist_Data(pObject->State_List, key);
        }
    }

    return pName;
}

/**
 * @brief Encode a BACnetARRAY property element
 * @param object_instance [in] BACnet network port object instance number
 * @param index [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Multistate_Value_State_Text_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    const char *pName = NULL; /* return value */
    BACNET_CHARACTER_STRING char_string = { 0 };
    uint32_t state_index = 1;

    state_index += index;
    pName = Multistate_Value_State_Text(object_instance, state_index);
    if (pName) {
        characterstring_init_ansi(&char_string, pName);
        apdu_len = encode_application_character_string(apdu, &char_string);
    }

    return apdu_len;
}

/**
 * @brief For a given object instance-number, sets the list of state-text from
 * a C string array. The state_text_list consists of C strings separated
 * by '\0'. For example:
 * {@code
 * static const char *baud_rate_names = {
 *     "9600\0"
 *     "19200\0"
 *     "38400\0"
 *     "57600\0"
 *     "76800\0"
 *     "115200\0"
 * };
 *
 * @param  object_instance - object-instance number of the object
 * @param  state_text_list - array of state names to use in this object
 * @return true if the state text was set
 */
bool Multistate_Value_State_Text_List_Set(
    uint32_t object_instance, const char *state_text_list)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        if (!pObject->State_List) {
            pObject->State_List = Keylist_Create();
        }
        status = state_name_list_init(pObject->State_List, state_text_list);
    }

    return status;
}

/**
 * @brief For a given object instance-number, determines the present-value
 * @param  object_instance - object-instance number of the object
 * @return  present-value 1..N of the object
 */
uint32_t Multistate_Value_Present_Value(uint32_t object_instance)
{
    uint32_t value = 1;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        value = pObject->Present_Value;
    }

    return value;
}

/**
 * @brief For a given object instance-number, checks the present-value for COV
 * @param  pObject - specific object with valid data
 * @param  value - multistate value
 */
static void Multistate_Value_Present_Value_COV_Detect(
    struct object_data *pObject, uint32_t value)
{
    if (pObject) {
        if (pObject->Present_Value != value) {
            pObject->Change_Of_Value = true;
        }
    }
}

#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
/**
 * @brief Resolve the present-value from the priority array, or from
 *  relinquish-default when every slot is relinquished, and notify
 *  COV detection and the write callback when it changes.
 * @param object_instance - object-instance number of the object
 * @param pObject - pointer to the object data
 */
static void Multistate_Value_Command_Resolve(
    uint32_t object_instance, struct object_data *pObject)
{
    uint32_t old_value, new_value;
    unsigned p;

    new_value = pObject->Relinquish_Default;
    for (p = 0; p < BACNET_MAX_PRIORITY; p++) {
        if (BIT_CHECK(pObject->Priority_Active_Bits, p)) {
            new_value = pObject->Priority_Array[p];
            break;
        }
    }
    old_value = pObject->Present_Value;
    Multistate_Value_Present_Value_COV_Detect(pObject, new_value);
    pObject->Present_Value = new_value;
    if ((old_value != new_value) && !pObject->Out_Of_Service &&
        Multistate_Value_Write_Present_Value_Callback) {
        Multistate_Value_Write_Present_Value_Callback(
            object_instance, old_value, new_value);
    }
}

/**
 * @brief Command the present-value at a priority 1..16 (6 is reserved)
 * @param object_instance - object-instance number of the object
 * @param value - multistate value 1..Number_Of_States
 * @param priority - priority 1..16
 * @return true if the object exists and the priority and value are valid
 */
bool Multistate_Value_Present_Value_Priority_Set(
    uint32_t object_instance, uint32_t value, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (priority >= BACNET_MIN_PRIORITY) &&
        (priority <= BACNET_MAX_PRIORITY) && (priority != 6) && (value >= 1) &&
        (value <= state_name_list_count(pObject->State_List))) {
        pObject->Priority_Array[priority - 1] = value;
        BIT_SET(pObject->Priority_Active_Bits, priority - 1);
        Multistate_Value_Command_Resolve(object_instance, pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Relinquish the command at a priority 1..16 (6 is reserved)
 * @param object_instance - object-instance number of the object
 * @param priority - priority 1..16
 * @return true if the object exists and the priority is valid
 */
bool Multistate_Value_Present_Value_Relinquish(
    uint32_t object_instance, unsigned priority)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (priority >= BACNET_MIN_PRIORITY) &&
        (priority <= BACNET_MAX_PRIORITY) && (priority != 6)) {
        BIT_CLEAR(pObject->Priority_Active_Bits, priority - 1);
        pObject->Priority_Array[priority - 1] = 0;
        Multistate_Value_Command_Resolve(object_instance, pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Determine the priority the present-value is resolved from
 * @param object_instance - object-instance number of the object
 * @return active priority 1..16, or 0 if every slot is relinquished
 */
unsigned Multistate_Value_Present_Value_Priority(uint32_t object_instance)
{
    unsigned p;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        for (p = 0; p < BACNET_MAX_PRIORITY; p++) {
            if (BIT_CHECK(pObject->Priority_Active_Bits, p)) {
                return p + 1;
            }
        }
    }

    return 0;
}

/**
 * @brief Determine if a priority-array slot is relinquished
 * @param object_instance - object-instance number of the object
 * @param priority - priority-array index value 1..16
 * @return true if the slot is relinquished (or the object is unknown)
 */
bool Multistate_Value_Priority_Array_Relinquished(
    uint32_t object_instance, unsigned priority)
{
    bool status = true;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (priority >= BACNET_MIN_PRIORITY) &&
        (priority <= BACNET_MAX_PRIORITY)) {
        status = !BIT_CHECK(pObject->Priority_Active_Bits, priority - 1);
    }

    return status;
}

/**
 * @brief Get the value of a priority-array slot
 * @param object_instance - object-instance number of the object
 * @param priority - priority-array index value 1..16
 * @return value of the slot, or 0 if relinquished or unknown
 */
uint32_t Multistate_Value_Priority_Array_Value(
    uint32_t object_instance, unsigned priority)
{
    uint32_t value = 0;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (priority >= BACNET_MIN_PRIORITY) &&
        (priority <= BACNET_MAX_PRIORITY) &&
        BIT_CHECK(pObject->Priority_Active_Bits, priority - 1)) {
        value = pObject->Priority_Array[priority - 1];
    }

    return value;
}

/**
 * @brief Get the relinquish-default value
 * @param object_instance - object-instance number of the object
 * @return relinquish-default value, or 0 if the object is unknown
 */
uint32_t Multistate_Value_Relinquish_Default(uint32_t object_instance)
{
    uint32_t value = 0;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        value = pObject->Relinquish_Default;
    }

    return value;
}

/**
 * @brief Set the relinquish-default value
 * @param object_instance - object-instance number of the object
 * @param value - relinquish-default value 1..Number_Of_States
 * @return true if the object exists and the value is a valid state
 */
bool Multistate_Value_Relinquish_Default_Set(
    uint32_t object_instance, uint32_t value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (value >= 1) &&
        (value <= state_name_list_count(pObject->State_List))) {
        pObject->Relinquish_Default = value;
        Multistate_Value_Command_Resolve(object_instance, pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Encode a Priority_Array element
 * @param object_instance [in] BACnet object instance number
 * @param index [in] array index requested: 0 to N-1
 * @param apdu [out] Buffer for the encoding, or NULL for length only
 * @return The length of the apdu encoded, or BACNET_STATUS_ERROR
 */
static int Multistate_Value_Priority_Array_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject && (index < BACNET_MAX_PRIORITY)) {
        if (BIT_CHECK(pObject->Priority_Active_Bits, index)) {
            apdu_len = encode_application_unsigned(
                apdu, pObject->Priority_Array[index]);
        } else {
            apdu_len = encode_application_null(apdu);
        }
    }

    return apdu_len;
}
#endif

/**
 * @brief For a given object instance-number, sets the present-value
 * @param  object_instance - object-instance number of the object
 * @param  value - integer multi-state value 1..N
 * @return  true if values are within range and present-value is set.
 */
bool Multistate_Value_Present_Value_Set(
    uint32_t object_instance, uint32_t value)
{
    bool status = false;
    struct object_data *pObject;
    unsigned max_states = 0;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
        unsigned priority;

        (void)max_states;
        /* no priority given: write where the value currently resolves */
        priority = Multistate_Value_Present_Value_Priority(object_instance);
        if (priority) {
            status = Multistate_Value_Present_Value_Priority_Set(
                object_instance, value, priority);
        } else {
            status =
                Multistate_Value_Relinquish_Default_Set(object_instance, value);
        }
#else
        max_states = state_name_list_count(pObject->State_List);
        if ((value >= 1) && (value <= max_states)) {
            Multistate_Value_Present_Value_COV_Detect(pObject, value);
            pObject->Present_Value = value;
            status = true;
        }
#endif
    }

    return status;
}

/**
 * @brief For a given object instance-number, sets the present-value
 * @param  object_instance - object-instance number of the object
 * @param  state_name - state name to set the present value to
 * @return  true if value is within range and present-value is set.
 */
bool Multistate_Value_Present_Value_By_Name_Set(
    uint32_t object_instance, const char *state_name)
{
    bool status = false;
    struct object_data *pObject;
    unsigned max_states = 0;
    unsigned value = 0;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        max_states = state_name_list_count(pObject->State_List);
        value = state_name_list_index(pObject->State_List, state_name);
        if ((value >= 1) && (value <= max_states)) {
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
            status = Multistate_Value_Present_Value_Set(object_instance, value);
#else
            Multistate_Value_Present_Value_COV_Detect(pObject, value);
            pObject->Present_Value = value;
            status = true;
#endif
        }
    }

    return status;
}

/**
 * For a given object instance-number, sets the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @param  value - multistate value
 * @param  error_class - the BACnet error class
 * @param  error_code - BACnet Error code
 *
 * @return  true if values are within range and present-value is set.
 */
static bool Multistate_Value_Present_Value_Write(
    uint32_t object_instance,
    uint32_t value,
    unsigned priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;
    uint32_t old_value = 1;
    unsigned max_states = 0;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        max_states = state_name_list_count(pObject->State_List);
        if ((value >= 1) && (value <= max_states)) {
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
            if (priority == 6) {
                /* Command priority 6 is reserved for use by Minimum On/Off
                    algorithm and may not be used for other purposes in any
                    object. */
                *error_class = ERROR_CLASS_PROPERTY;
                *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
#else
            if (!pObject->Write_Enabled && !pObject->Out_Of_Service) {
#endif
                *error_class = ERROR_CLASS_PROPERTY;
                *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            } else {
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
                (void)old_value;
                /* note: an absent priority is decoded as 16 */
                if (Multistate_Value_Present_Value_Priority_Set(
                        object_instance, value, priority)) {
                    status = true;
                } else {
                    *error_class = ERROR_CLASS_PROPERTY;
                    *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
#else
                (void)priority;
                old_value = pObject->Present_Value;
                Multistate_Value_Present_Value_COV_Detect(pObject, value);
                pObject->Present_Value = value;
                if (pObject->Out_Of_Service) {
                    /* The physical point that the object represents
                        is not in service. This means that changes to the
                        Present_Value property are decoupled from the
                        physical point when the value of Out_Of_Service
                        is true. */
                } else if (Multistate_Value_Write_Present_Value_Callback) {
                    Multistate_Value_Write_Present_Value_Callback(
                        object_instance, old_value, value);
                }
                status = true;
#endif
            }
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

#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
/**
 * @brief Relinquish a command written by a BACnet client (NULL value)
 * @param object_instance - object-instance number of the object
 * @param priority - priority 1..16 from the request
 * @param error_class - the BACnet error class
 * @param error_code - BACnet Error code
 * @return true if the command was relinquished
 */
static bool Multistate_Value_Present_Value_Relinquish_Write(
    uint32_t object_instance,
    unsigned priority,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (!pObject) {
        *error_class = ERROR_CLASS_OBJECT;
        *error_code = ERROR_CODE_UNKNOWN_OBJECT;
    } else if (priority == 6) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    } else if (!pObject->Write_Enabled && !pObject->Out_Of_Service) {
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    } else if (
        (priority < BACNET_MIN_PRIORITY) || (priority > BACNET_MAX_PRIORITY)) {
        /* note: an absent priority is decoded as 16 */
        *error_class = ERROR_CLASS_PROPERTY;
        *error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    } else {
        status = Multistate_Value_Present_Value_Relinquish(
            object_instance, priority);
    }

    return status;
}
#endif

/**
 * @brief For a given object instance-number, determines the
 *  out-of-service state
 * @param  object_instance - object-instance number of the object
 * @return  out-of-service state of the object
 */
bool Multistate_Value_Out_Of_Service(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        value = pObject->Out_Of_Service;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the out-of-service state
 * @param  object_instance - object-instance number of the object
 * @param  value - out-of-service state
 */
void Multistate_Value_Out_Of_Service_Set(uint32_t object_instance, bool value)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        if (pObject->Out_Of_Service != value) {
            pObject->Change_Of_Value = true;
        }
        pObject->Out_Of_Service = value;
    }

    return;
}

/**
 * @brief For a given object instance-number, loads the object-name into
 *  a characterstring. Note that the object name must be unique
 *  within this device.
 * @param  object_instance - object-instance number of the object
 * @param  object_name - holds the object-name retrieved
 *
 * @return  true if object-name was retrieved
 */
bool Multistate_Value_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;
    struct object_data *pObject;
    int len = 0;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_to_characterstring(
            object_name, &pObject->Object_Name);
        if (!status) {
            len = characterstring_utf8_snprintf(
                object_name, "MULTI-STATE-VALUE-%lu",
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
bool Multistate_Value_Name_Set(uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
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
bool Multistate_Value_Name_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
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
const char *Multistate_Value_Name_ASCII(uint32_t object_instance)
{
    const char *name = NULL;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        name = bacnet_character_cstring_value_const(&pObject->Object_Name);
    }

    return name;
}

/**
 * @brief For a given object instance-number, gets the reliability.
 * @param  object_instance - object-instance number of the object
 * @return reliability value
 */
BACNET_RELIABILITY Multistate_Value_Reliability(uint32_t object_instance)
{
    BACNET_RELIABILITY reliability = RELIABILITY_NO_FAULT_DETECTED;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        reliability = (BACNET_RELIABILITY)pObject->Reliability;
    }

    return reliability;
}

/**
 * @brief For a given object instance-number, gets the Fault status flag
 * @param  object_instance - object-instance number of the object
 * @return  true the status flag is in Fault
 */
static bool Multistate_Value_Object_Fault(const struct object_data *pObject)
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
 * @param  value - reliability enumerated value
 * @return  true if values are within range and property is set.
 */
bool Multistate_Value_Reliability_Set(
    uint32_t object_instance, BACNET_RELIABILITY value)
{
    struct object_data *pObject;
    bool status = false;
    bool fault = false;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        fault = Multistate_Value_Object_Fault(pObject);
        pObject->Reliability = value;
        if (fault != Multistate_Value_Object_Fault(pObject)) {
            pObject->Change_Of_Value = true;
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
static bool Multistate_Value_Fault(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);

    return Multistate_Value_Object_Fault(pObject);
}

/**
 * @brief For a given object instance-number, returns the description
 * @param  object_instance - object-instance number of the object
 * @return description text or NULL if not found
 */
const char *Multistate_Value_Description(uint32_t object_instance)
{
    const char *name = NULL;
    const struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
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
bool Multistate_Value_Description_Set(
    uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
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
bool Multistate_Value_Description_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Description, new_name, SIZE_MAX);
    }

    return status;
}

/**
 * @brief Get the COV change flag status
 * @param object_instance - object-instance number of the object
 * @return the COV change flag status
 */
bool Multistate_Value_Change_Of_Value(uint32_t object_instance)
{
    bool changed = false;

    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        changed = pObject->Change_Of_Value;
    }

    return changed;
}

/**
 * @brief Clear the COV change flag
 * @param object_instance - object-instance number of the object
 */
void Multistate_Value_Change_Of_Value_Clear(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        pObject->Change_Of_Value = false;
    }
}

/**
 * @brief Encode the Value List for Present-Value and Status-Flags
 * @param object_instance - object-instance number of the object
 * @param  value_list - #BACNET_PROPERTY_VALUE with at least 2 entries
 * @return true if values were encoded
 */
bool Multistate_Value_Encode_Value_List(
    uint32_t object_instance, BACNET_PROPERTY_VALUE *value_list)
{
    bool status = false;
    struct object_data *pObject;
    const bool in_alarm = false;
    bool fault = false;
    const bool overridden = false;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        fault = Multistate_Value_Object_Fault(pObject);
        status = cov_value_list_encode_unsigned(
            value_list, pObject->Present_Value, in_alarm, fault, overridden,
            pObject->Out_Of_Service);
    }
    return status;
}

/**
 * @brief ReadProperty handler for this object.  For the given ReadProperty
 *  data, the application_data is loaded or the error flags are set.
 * @param  rpdata - BACNET_READ_PROPERTY_DATA data, including
 *  requested data and space for the reply, or error response.
 * @return number of APDU bytes in the response, or
 *  BACNET_STATUS_ERROR on error.
 */
int Multistate_Value_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    int apdu_size = 0;
    BACNET_BIT_STRING bit_string;
    BACNET_CHARACTER_STRING char_string;
    uint32_t present_value = 0;
    uint32_t max_states = 0;
    bool state = false;
    uint8_t *apdu = NULL;

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    apdu = rpdata->application_data;
    apdu_size = rpdata->application_data_len;
    switch (rpdata->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            apdu_len = encode_application_object_id(
                &apdu[0], Object_Type, rpdata->object_instance);
            break;
            /* note: Name and Description don't have to be the same.
               You could make Description writable and different */
        case PROP_OBJECT_NAME:
            Multistate_Value_Object_Name(rpdata->object_instance, &char_string);
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len = encode_application_enumerated(&apdu[0], Object_Type);
            break;
        case PROP_PRESENT_VALUE:
            present_value =
                Multistate_Value_Present_Value(rpdata->object_instance);
            apdu_len = encode_application_unsigned(&apdu[0], present_value);
            break;
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
        case PROP_PRIORITY_ARRAY:
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Multistate_Value_Priority_Array_Encode, BACNET_MAX_PRIORITY,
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
            apdu_len = encode_application_unsigned(
                &apdu[0],
                Multistate_Value_Relinquish_Default(rpdata->object_instance));
            break;
#if (BACNET_PROTOCOL_REVISION >= 17)
        case PROP_CURRENT_COMMAND_PRIORITY:
            present_value = Multistate_Value_Present_Value_Priority(
                rpdata->object_instance);
            if (present_value) {
                apdu_len = encode_application_unsigned(&apdu[0], present_value);
            } else {
                apdu_len = encode_application_null(&apdu[0]);
            }
            break;
#endif
#endif
        case PROP_STATUS_FLAGS:
            /* note: see the details in the standard on how to use these */
            bitstring_init(&bit_string);
            bitstring_set_bit(&bit_string, STATUS_FLAG_IN_ALARM, false);
            state = Multistate_Value_Fault(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_FAULT, state);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OVERRIDDEN, false);
            state = Multistate_Value_Out_Of_Service(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OUT_OF_SERVICE, state);
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_RELIABILITY:
            apdu_len = encode_application_enumerated(
                &apdu[0],
                Multistate_Value_Reliability(rpdata->object_instance));
            break;
        case PROP_EVENT_STATE:
            /* note: see the details in the standard on how to use this */
            apdu_len =
                encode_application_enumerated(&apdu[0], EVENT_STATE_NORMAL);
            break;
        case PROP_OUT_OF_SERVICE:
            state = Multistate_Value_Out_Of_Service(rpdata->object_instance);
            apdu_len = encode_application_boolean(&apdu[0], state);
            break;
        case PROP_NUMBER_OF_STATES:
            apdu_len = encode_application_unsigned(
                &apdu[apdu_len],
                Multistate_Value_Max_States(rpdata->object_instance));
            break;
        case PROP_STATE_TEXT:
            max_states = Multistate_Value_Max_States(rpdata->object_instance);
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Multistate_Value_State_Text_Encode, max_states, apdu,
                apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(
                &char_string,
                Multistate_Value_Description(rpdata->object_instance));
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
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
 * @brief Decode a BACnetARRAY property element to determine the length
 *  used by BACnetARRAY write utility function
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [in] Buffer in which the APDU contents are extracted
 * @param apdu_size [in] The size of the APDU buffer
 * @return number of bytes decoded, or:
 *    zero if the tag does not match (INVALID_DATA_TYPE)
 *    BACNET_STATUS_ERANGE if decoded but is out-of-range (VALUE_OUT_OF_RANGE)
 *    negative if the element is malformed (INVALID_DATA_ENCODING)
 */
static int State_Text_Element_Length(
    uint32_t object_instance, uint8_t *apdu, size_t apdu_size)
{
    BACNET_CHARACTER_STRING_BUFFER value = { 0 };
    int len = 0;

    (void)object_instance;
    len = bacnet_character_string_buffer_application_decode(
        apdu, apdu_size, &value);
    if (len > 0) {
        if (value.encoding != CHARACTER_UTF8) {
            len = BACNET_STATUS_ERANGE;
        }
    }

    return len;
}

/**
 * @brief Write a value to a BACnetARRAY property element value
 *  used by BACnetARRAY write utility function
 * @param object_instance [in] BACnet object instance number
 * @param array_index [in] array index to write:
 *    0=array size, 1 to N for individual array members
 * @param array_size [in] The total number of elements in the array,
 *  if writing array size
 * @param application_data [in] encoded element value
 * @param application_data_len [in] The size of the encoded element value
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE State_Text_Element_Write_Resizable(
    uint32_t object_instance,
    BACNET_ARRAY_INDEX array_index,
    BACNET_UNSIGNED_INTEGER array_size,
    uint8_t *application_data,
    size_t application_data_len)
{
    BACNET_ERROR_CODE error_code = ERROR_CODE_UNKNOWN_OBJECT;
    struct object_data *pObject = NULL;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        error_code = state_name_list_write_resizable(
            pObject->State_List, array_index, array_size, application_data,
            application_data_len);
    }

    return error_code;
}

/**
 * @brief WriteProperty handler for this object.  For the given WriteProperty
 *  data, the application_data is loaded or the error flags are set.
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return false if an error is loaded, true if no errors
 */
static bool Multistate_Value_Object_Name_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(wp_data->object_instance);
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
 * @brief WriteProperty handler for this object.  For the given WriteProperty
 *  data, the application_data is loaded or the error flags are set.
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @param  cstring - BACnet character string to write
 * @return false if an error is loaded, true if no errors
 */
static bool Multistate_Value_Description_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(wp_data->object_instance);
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
 * @brief WriteProperty handler for this object.  For the given WriteProperty
 *  data, the application_data is loaded or the error flags are set.
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 * @return false if an error is loaded, true if no errors
 */
bool Multistate_Value_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_RELIABILITY reliability = RELIABILITY_NO_FAULT_DETECTED;
    unsigned count;

    /* Valid data? */
    if (wp_data == NULL) {
        return false;
    }
    /* decode the some of the request */
    len = bacapp_decode_application_data(
        wp_data->application_data, wp_data->application_data_len, &value);
    /* len < application_data_len: extra data for arrays only */
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    if (wp_data->application_data_len == 0) {
        /* an empty payload is not a Null value */
        if (!property_list_empty_write_member(
                wp_data->object_type, wp_data->object_property,
                wp_data->array_index)) {
            wp_data->error_class = ERROR_CLASS_SERVICES;
            wp_data->error_code = ERROR_CODE_INVALID_TAG;
            return false;
        }
        value.tag = BACNET_APPLICATION_TAG_EMPTYLIST;
    }
    switch (wp_data->object_property) {
        case PROP_PRESENT_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = false;
                if (value.type.Unsigned_Int <= UINT32_MAX) {
                    status = Multistate_Value_Present_Value_Write(
                        wp_data->object_instance,
                        (uint32_t)value.type.Unsigned_Int, wp_data->priority,
                        &wp_data->error_class, &wp_data->error_code);
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
            else {
                status = write_property_type_valid(
                    wp_data, &value, BACNET_APPLICATION_TAG_NULL);
                if (status) {
                    status = Multistate_Value_Present_Value_Relinquish_Write(
                        wp_data->object_instance, wp_data->priority,
                        &wp_data->error_class, &wp_data->error_code);
                }
            }
#endif
            break;
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
        case PROP_RELINQUISH_DEFAULT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                status = (value.type.Unsigned_Int <= UINT32_MAX) &&
                    Multistate_Value_Relinquish_Default_Set(
                             wp_data->object_instance,
                             (uint32_t)value.type.Unsigned_Int);
                if (!status) {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
#endif
        case PROP_OBJECT_NAME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Multistate_Value_Object_Name_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_DESCRIPTION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Multistate_Value_Description_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_RELIABILITY:
            status = write_property_reliability_decode(
                wp_data,
                Multistate_Value_Out_Of_Service(wp_data->object_instance),
                &reliability, UINT8_MAX);
            if (status) {
                status = Multistate_Value_Reliability_Set(
                    wp_data->object_instance, reliability);
            }
            break;
        case PROP_OUT_OF_SERVICE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Multistate_Value_Out_Of_Service_Set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_STATE_TEXT:
            if ((wp_data->array_index == BACNET_ARRAY_ALL) &&
                (wp_data->application_data_len == 0)) {
                /* a multistate object has at least one state */
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_INVALID_ARRAY_SIZE;
                break;
            }
            count = Multistate_Value_Max_States(wp_data->object_instance);
            wp_data->error_code = bacnet_array_write_resizable(
                wp_data->object_instance, wp_data->array_index,
                State_Text_Element_Length, State_Text_Element_Write_Resizable,
                count, wp_data->application_data,
                wp_data->application_data_len);
            if (wp_data->error_code == ERROR_CODE_SUCCESS) {
                status = true;
            } else {
                wp_data->error_class = bacerror_code_class(wp_data->error_code);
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
            OBJECT_MULTI_STATE_VALUE, wp_data->object_instance);
    }

    return status;
}

/**
 * @brief Sets a callback used when present-value is written from BACnet
 * @param cb - callback used to provide indications
 */
void Multistate_Value_Write_Present_Value_Callback_Set(
    multistate_value_write_present_value_callback cb)
{
    Multistate_Value_Write_Present_Value_Callback = cb;
}

/**
 * @brief Determines a object write-enabled flag state
 * @param object_instance - object-instance number of the object
 * @return  write-enabled status flag
 */
bool Multistate_Value_Write_Enabled(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        value = pObject->Write_Enabled;
    }

    return value;
}

/**
 * @brief For a given object instance-number, sets the write-enabled flag
 * @param object_instance - object-instance number of the object
 */
void Multistate_Value_Write_Enable(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        pObject->Write_Enabled = true;
    }
}

/**
 * @brief For a given object instance-number, clears the write-enabled flag
 * @param object_instance - object-instance number of the object
 */
void Multistate_Value_Write_Disable(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Multistate_Value_Object(object_instance);
    if (pObject) {
        pObject->Write_Enabled = false;
    }
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void *Multistate_Value_Context_Get(uint32_t object_instance)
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
void Multistate_Value_Context_Set(uint32_t object_instance, void *context)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Context = context;
    }
}

/**
 * @brief Creates a new object and adds it to the object list
 * @param  object_instance - object-instance number of the object
 * @return the object-instance that was created, or BACNET_MAX_INSTANCE
 */
uint32_t Multistate_Value_Create(uint32_t object_instance)
{
    struct object_data *pObject = NULL;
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
        pObject = calloc(1, sizeof(struct object_data));
        if (pObject) {
            pObject->Out_Of_Service = false;
            pObject->Reliability = RELIABILITY_NO_FAULT_DETECTED;
            pObject->Change_Of_Value = false;
            pObject->Present_Value = 1;
#if defined(BACNET_OBJECT_MULTISTATE_VALUE_COMMANDABLE)
            pObject->Relinquish_Default = 1;
#endif
            pObject->Write_Enabled = true;
            pObject->State_List = Keylist_Create();
            if (!pObject->State_List) {
                free(pObject);
                return BACNET_MAX_INSTANCE;
            }
            if (!state_name_list_init(
                    pObject->State_List, Default_State_Text)) {
                Keylist_Data_Free(pObject->State_List);
                Keylist_Delete(pObject->State_List);
                free(pObject);
                return BACNET_MAX_INSTANCE;
            }
            /* add to list */
            index = Keylist_Data_Add(Object_List, object_instance, pObject);
            if (index < 0) {
                Keylist_Data_Free(pObject->State_List);
                Keylist_Delete(pObject->State_List);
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
 * @brief Delete an object and its data from the object list
 * @param  object_instance - object-instance number of the object
 * @return true if the object is deleted
 */
bool Multistate_Value_Delete(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject = NULL;

    pObject = Keylist_Data_Delete(Object_List, object_instance);
    if (pObject) {
        bacnet_character_cstring_free(&pObject->Description);
        bacnet_character_cstring_free(&pObject->Object_Name);
        Keylist_Data_Free(pObject->State_List);
        Keylist_Delete(pObject->State_List);
        free(pObject);
        status = true;
    }

    return status;
}

/**
 * @brief Cleans up the object list and its data
 */
void Multistate_Value_Cleanup(void)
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
                    bacnet_character_cstring_free(&pObject->Description);
                    bacnet_character_cstring_free(&pObject->Object_Name);
                    (void)state_name_list_init(pObject->State_List, NULL);
                    Keylist_Delete(pObject->State_List);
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
 * @brief Initializes the object list
 */
void Multistate_Value_Init(void)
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
