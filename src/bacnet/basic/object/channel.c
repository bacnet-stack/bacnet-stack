/**
 * @file
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2013
 * @brief The Channel object is a command object without a priority array,
 * and the present-value property proxies an ANY data type (sort of)
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacdcode.h"
#include "bacnet/bacapp.h"
#include "bacnet/bacstr.h"
#include "bacnet/wp.h"
#include "bacnet/basic/services.h"
#include "bacnet/proplist.h"
#include "bacnet/property.h"
#include "bacnet/bactext.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/keylist.h"
#if defined(CHANNEL_LIGHTING_COMMAND) || defined(CHANNEL_COLOR_COMMAND)
#include "bacnet/lighting.h"
#endif
/* BACnet Stack Objects */
#include "bacnet/basic/object/device.h"
/* me! */
#include "bacnet/basic/object/channel.h"

/* maximum number of Control_Groups elements, including through resizing */
#ifndef CONTROL_GROUPS_MAX
#define CONTROL_GROUPS_MAX 8
#endif

/* maximum number of List_Of_Object_Property_References elements,
   including through resizing */
#ifndef CHANNEL_MEMBERS_MAX
#define CHANNEL_MEMBERS_MAX 8
#endif

struct object_data {
    bool Out_Of_Service : 1;
    bool Writeback_Active : 1;
    BACNET_CHANNEL_VALUE Present_Value;
    unsigned Last_Priority;
    BACNET_WRITE_STATUS Write_Status;
    /* keyed 0..N-1, data is BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE* */
    OS_Keylist Members;
    uint16_t Channel_Number;
    /* keyed 0..N-1, data is uint16_t* */
    OS_Keylist Control_Groups;
    BACNET_CHARACTER_CSTRING Object_Name;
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
/* Internal write property callback */
static write_property_function Write_Property_Internal_Callback;
static write_property_encoded_function Write_Property_Queue_Callback;
/* request records for the queued path; one slot per nested invocation */
static BACNET_WRITE_PROPERTY_DATA
    Channel_Queue_Write_Data[BACNET_WRITE_PROPERTY_NESTING_MAX];
static uint8_t Channel_Queue_Nesting;
/* Write Property notification callbacks for logging or other purposes */
static struct channel_write_property_notification
    Write_Property_Notification_Head;

/* These arrays are used by the ReadPropertyMultiple handler
   property-list property (as of protocol-revision 14) */
static const int32_t Channel_Properties_Required[] = {
    PROP_OBJECT_IDENTIFIER,
    PROP_OBJECT_NAME,
    PROP_OBJECT_TYPE,
    PROP_PRESENT_VALUE,
    PROP_LAST_PRIORITY,
    PROP_WRITE_STATUS,
    PROP_STATUS_FLAGS,
    PROP_OUT_OF_SERVICE,
    PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES,
    PROP_CHANNEL_NUMBER,
    PROP_CONTROL_GROUPS,
    -1
};

static const int32_t Channel_Properties_Optional[] = { PROP_DESCRIPTION, -1 };

static const int32_t Channel_Properties_Proprietary[] = { -1 };

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.  */
static const int32_t Writable_Properties[] = {
    /* unordered list of always writable properties */
    PROP_PRESENT_VALUE,
    PROP_OUT_OF_SERVICE,
    PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES,
    PROP_CHANNEL_NUMBER,
    PROP_CONTROL_GROUPS,
    PROP_OBJECT_NAME,
    PROP_DESCRIPTION,
    -1
};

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
void Channel_Property_Lists(
    const int32_t **pRequired,
    const int32_t **pOptional,
    const int32_t **pProprietary)
{
    if (pRequired) {
        *pRequired = Channel_Properties_Required;
    }
    if (pOptional) {
        *pOptional = Channel_Properties_Optional;
    }
    if (pProprietary) {
        *pProprietary = Channel_Properties_Proprietary;
    }

    return;
}

/**
 * @brief Get the list of writable properties for a Channel object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void Channel_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    (void)object_instance;
    if (properties) {
        *properties = Writable_Properties;
    }
}

/**
 * @brief Get a Channel object
 * @param object_instance [in] BACnet object instance number
 * @return pointer to the object data structure, or NULL if not present
 */
struct object_data *Object_Data(uint32_t object_instance)
{
    return Keylist_Data(Object_List, object_instance);
}

/**
 * Determines if a given Channel instance is valid
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  true if the instance is valid, and false if not
 */
bool Channel_Valid_Instance(uint32_t object_instance)
{
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        return true;
    }

    return false;
}

/**
 * Determines the number of Channel objects
 *
 * @return  Number of Channel objects
 */
unsigned Channel_Count(void)
{
    return Keylist_Count(Object_List);
}

/**
 * Determines the object instance-number for a given 0..N index
 * of Channel objects where N is Channel_Count().
 *
 * @param  index - 0..BACNET_CHANNELS_MAX value
 *
 * @return  object instance-number for the given index
 */
uint32_t Channel_Index_To_Instance(unsigned index)
{
    KEY key = UINT32_MAX;

    Keylist_Index_Key(Object_List, index, &key);

    return key;
}

/**
 * For a given object instance-number, determines a 0..N index
 * of Channel objects where N is Channel_Count().
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return  index for the given instance-number, or BACNET_CHANNELS_MAX
 * if not valid.
 */
unsigned Channel_Instance_To_Index(uint32_t object_instance)
{
    return Keylist_Index(Object_List, object_instance);
}

/**
 * For a given object instance-number, determines the present-value
 *
 * @param  object_instance - object-instance number of the object
 * @return pointer to the BACNET_CHANNEL_VALUE present-value
 */
BACNET_CHANNEL_VALUE *Channel_Present_Value(uint32_t object_instance)
{
    BACNET_CHANNEL_VALUE *cvalue = NULL;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        cvalue = &pObject->Present_Value;
    }

    return cvalue;
}

/**
 * For a given object instance-number, determines the last priority.
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return priority - priority 1..16
 */
unsigned Channel_Last_Priority(uint32_t object_instance)
{
    unsigned priority = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        priority = pObject->Last_Priority;
    }

    return priority;
}

/**
 * For a given object instance-number, determines the write status.
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return BACNET_WRITE_STATUS value
 */
BACNET_WRITE_STATUS Channel_Write_Status(uint32_t object_instance)
{
    BACNET_WRITE_STATUS write_status = BACNET_WRITE_STATUS_IDLE;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        write_status = pObject->Write_Status;
    }

    return write_status;
}

/**
 * @brief For a given object instance-number, determines the channel-number
 * property value
 * @param  object_instance - object-instance number of the object
 * @return channel-number property value
 */
uint16_t Channel_Number(uint32_t object_instance)
{
    uint16_t value = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        value = pObject->Channel_Number;
    }

    return value;
}

/**
 * For a given object instance-number, sets the channel-number
 * property value
 *
 * @param object_instance - object-instance number of the object
 * @param value - channel-number value to set
 *
 * @return true if set
 */
bool Channel_Number_Set(uint32_t object_instance, uint16_t value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        pObject->Channel_Number = value;
        status = true;
    }

    return status;
}

/**
 * @brief Encode a BACnetARRAY property element
 * @param object_instance [in] BACnet object instance number
 * @param array_index [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Channel_Reference_List_Member_Element_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX array_index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *value;
    unsigned count = 0;

    count = Channel_Reference_List_Member_Count(object_instance);
    if (array_index < count) {
        value = Channel_Reference_List_Member_Element(
            object_instance, array_index + 1);
        apdu_len = bacapp_encode_device_obj_property_ref(apdu, value);
    }

    return apdu_len;
}

/**
 * For a given object instance-number, determines if the member is non-empty
 *
 * 12.53.11.1 Empty References
 * Elements of the List_Of_Object_Property_References array containing
 * object or device instance numbers equal to 4194303 are considered to
 * be 'empty' or 'uninitialized'.
 *
 * @param  pMember - object property reference element
 * @return member count
 */
static bool Channel_Reference_List_Member_Empty(
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember)
{
    bool status = false;

    if (!pMember) {
        return false;
    }
    if ((pMember->objectIdentifier.instance == BACNET_MAX_INSTANCE) ||
        (pMember->deviceIdentifier.instance == BACNET_MAX_INSTANCE)) {
        status = true;
    }

    return status;
}

/**
 * For a given object instance-number, determines the member count
 *
 * @param  object_instance - object-instance number of the object
 *
 * @return member count
 */
unsigned Channel_Reference_List_Member_Count(uint32_t object_instance)
{
    unsigned count = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        count = (unsigned)Keylist_Count(pObject->Members);
    }

    return count;
}

/**
 * For a given object instance-number, returns the member element
 *
 * @param object_instance - object-instance number of the object
 * @param  array_index - 1-based array index
 *
 * @return pointer to member element or NULL if not found
 */
BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *Channel_Reference_List_Member_Element(
    uint32_t object_instance, unsigned array_index)
{
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember = NULL;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject && (array_index > 0)) {
        pMember = Keylist_Data_Index(pObject->Members, (int)(array_index - 1));
    }

    return pMember;
}

/**
 * @brief Set a member element, or append one when index equals the count
 * @param pObject - object in which to set the value
 * @param index - 0-based array index
 * @param pMember - pointer to member value, or NULL to set it empty
 * @return true if set, false if not set
 */
static bool List_Of_Object_Property_References_Set(
    struct object_data *pObject,
    unsigned index,
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember)
{
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pEntry = NULL;
    unsigned count = 0;

    if (!pObject) {
        return false;
    }
    count = (unsigned)Keylist_Count(pObject->Members);
    if (index < count) {
        pEntry = Keylist_Data_Index(pObject->Members, (int)index);
        if (!pEntry) {
            return false;
        }
    } else if ((index == count) && (count < CHANNEL_MEMBERS_MAX)) {
        pEntry = calloc(1, sizeof(BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE));
        if (!pEntry) {
            return false;
        }
        if (Keylist_Data_Add(pObject->Members, (KEY)index, pEntry) < 0) {
            free(pEntry);
            return false;
        }
    } else {
        return false;
    }
    if (pMember) {
        memcpy(
            pEntry, pMember, sizeof(BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE));
    } else {
        pEntry->objectIdentifier.type = OBJECT_LIGHTING_OUTPUT;
        pEntry->objectIdentifier.instance = BACNET_MAX_INSTANCE;
        pEntry->propertyIdentifier = PROP_PRESENT_VALUE;
        pEntry->arrayIndex = BACNET_ARRAY_ALL;
        pEntry->deviceIdentifier.type = OBJECT_DEVICE;
        pEntry->deviceIdentifier.instance = BACNET_MAX_INSTANCE;
    }

    return true;
}

/**
 * @brief Resize the member list, growing with empty elements or
 *  shrinking from the end
 * @param pObject - object in which to resize the list
 * @param array_size - new number of elements
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE List_Of_Object_Property_References_Resize(
    struct object_data *pObject, BACNET_UNSIGNED_INTEGER array_size)
{
    unsigned count = 0;

    if (array_size > CHANNEL_MEMBERS_MAX) {
        return ERROR_CODE_VALUE_OUT_OF_RANGE;
    }
    count = (unsigned)Keylist_Count(pObject->Members);
    while (count > array_size) {
        free(Keylist_Data_Pop(pObject->Members));
        count--;
    }
    while (count < array_size) {
        if (!List_Of_Object_Property_References_Set(pObject, count, NULL)) {
            return ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
        }
        count++;
    }

    return ERROR_CODE_SUCCESS;
}

/**
 * @brief For a given object instance-number, set the member element value,
 *  or append it when array_index is one more than the member count
 * @param object_instance - object-instance number of the object
 * @param array_index - 1-based array index
 * @param pMember - pointer to member value, or NULL to set it empty
 * @return true if set, false if not set
 */
bool Channel_Reference_List_Member_Element_Set(
    uint32_t object_instance,
    unsigned array_index,
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject && (array_index > 0)) {
        array_index--;
        status = List_Of_Object_Property_References_Set(
            pObject, array_index, pMember);
    }

    return status;
}

/**
 * @brief For a given object instance-number, adds a member element to the
 * first empty element, or appends it if there is no empty element
 * @param object_instance - object-instance number of the object
 * @param pNewMember - pointer to a object property reference element
 *
 * @return array_index - 1-based array index value for added element, or
 * zero if not added
 */
unsigned Channel_Reference_List_Member_Element_Add(
    uint32_t object_instance,
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pNewMember)
{
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember = NULL;
    unsigned array_index = 0;
    unsigned m = 0;
    unsigned count = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject && pNewMember) {
        count = (unsigned)Keylist_Count(pObject->Members);
        for (m = 0; m < count; m++) {
            pMember = Keylist_Data_Index(pObject->Members, (int)m);
            if (Channel_Reference_List_Member_Empty(pMember)) {
                /* first empty element */
                array_index = 1 + m;
                memcpy(
                    pMember, pNewMember,
                    sizeof(BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE));
                break;
            }
        }
        if (array_index == 0) {
            if (List_Of_Object_Property_References_Set(
                    pObject, count, pNewMember)) {
                array_index = 1 + count;
            }
        }
    }

    return array_index;
}

/**
 * @brief For a given object instance-number, determines the number of
 *  control-groups elements
 * @param  object_instance - object-instance number of the object
 * @return control-groups element count
 */
unsigned Channel_Control_Groups_Count(uint32_t object_instance)
{
    unsigned count = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        count = (unsigned)Keylist_Count(pObject->Control_Groups);
    }

    return count;
}

/**
 * @brief For a given object instance-number and index, gets the
 *  control-groups value
 * @param  object_instance - object-instance number of the object
 * @param  array_index - 1-based array index
 * @return control-groups value for the given index
 */
uint16_t
Channel_Control_Groups_Element(uint32_t object_instance, int32_t array_index)
{
    uint16_t value = 0;
    const uint16_t *pValue;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject && (array_index > 0)) {
        pValue = Keylist_Data_Index(pObject->Control_Groups, array_index - 1);
        if (pValue) {
            value = *pValue;
        }
    }

    return value;
}

/**
 * @brief Set a control-groups element, or append one when the index
 *  is one more than the count
 * @param pObject - object in which to set the value
 * @param array_index - 1-based array index
 * @param value - control group value 0..65535
 *
 * @return true if parameters are valid and control group is set
 */
static bool Control_Groups_Element_Set(
    struct object_data *pObject, int32_t array_index, uint16_t value)
{
    uint16_t *pValue = NULL;
    unsigned index = 0;
    unsigned count = 0;

    if (!pObject || (array_index < 1)) {
        return false;
    }
    index = (unsigned)(array_index - 1);
    count = (unsigned)Keylist_Count(pObject->Control_Groups);
    if (index < count) {
        pValue = Keylist_Data_Index(pObject->Control_Groups, (int)index);
        if (!pValue) {
            return false;
        }
    } else if ((index == count) && (count < CONTROL_GROUPS_MAX)) {
        pValue = calloc(1, sizeof(uint16_t));
        if (!pValue) {
            return false;
        }
        if (Keylist_Data_Add(pObject->Control_Groups, (KEY)index, pValue) < 0) {
            free(pValue);
            return false;
        }
    } else {
        return false;
    }
    *pValue = value;

    return true;
}

/**
 * @brief Resize the control-groups list, growing with zero elements or
 *  shrinking from the end
 * @param pObject - object in which to resize the list
 * @param array_size - new number of elements
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE Control_Groups_Resize(
    struct object_data *pObject, BACNET_UNSIGNED_INTEGER array_size)
{
    unsigned count = 0;

    if (array_size > CONTROL_GROUPS_MAX) {
        return ERROR_CODE_VALUE_OUT_OF_RANGE;
    }
    count = (unsigned)Keylist_Count(pObject->Control_Groups);
    while (count > array_size) {
        free(Keylist_Data_Pop(pObject->Control_Groups));
        count--;
    }
    while (count < array_size) {
        if (!Control_Groups_Element_Set(pObject, (int32_t)(count + 1), 0)) {
            return ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
        }
        count++;
    }

    return ERROR_CODE_SUCCESS;
}

/**
 * @brief For a given object instance-number, sets the control-groups value,
 *  or appends it when array_index is one more than the element count
 *
 * @param object_instance - object-instance number of the object
 * @param array_index - 1-based array index
 * @param value - control group value 0..65535
 *
 * @return true if parameters are valid and control group is set
 */
bool Channel_Control_Groups_Element_Set(
    uint32_t object_instance, int32_t array_index, uint16_t value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        status = Control_Groups_Element_Set(pObject, array_index, value);
    }

    return status;
}

/**
 * @brief Encode a BACnetARRAY property element
 * @param object_instance [in] BACnet network port object instance number
 * @param array_index [in] array index requested:
 *    0 to N for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
static int Channel_Control_Groups_Element_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX array_index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    uint16_t value = 1;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject &&
        (array_index <
         (BACNET_ARRAY_INDEX)Keylist_Count(pObject->Control_Groups))) {
        value =
            Channel_Control_Groups_Element(object_instance, array_index + 1);
        apdu_len = encode_application_unsigned(apdu, value);
    }

    return apdu_len;
}

/**
 * @brief Encode a Channel value for a member, with coercion to the datatype
 *  of the member property when the property is a known commandable property
 * @param object_type - object type of the member
 * @param object_property - property identifier of the member
 * @param array_index - array index of the member, or BACNET_ARRAY_ALL
 * @param value - BACnetChannelValue
 * @param application_data [out] buffer for the encoded value
 * @param application_data_size - size of the buffer
 * @return number of bytes encoded, or BACNET_STATUS_ERROR
 */
static int Channel_Write_Member_Value_Encode(
    BACNET_OBJECT_TYPE object_type,
    BACNET_PROPERTY_ID object_property,
    BACNET_ARRAY_INDEX array_index,
    const BACNET_CHANNEL_VALUE *value,
    uint8_t *application_data,
    int application_data_size)
{
    int apdu_len = BACNET_STATUS_ERROR;

    if (!application_data || !value || (application_data_size <= 0)) {
        return BACNET_STATUS_ERROR;
    }
    if (((object_type == OBJECT_ANALOG_OUTPUT) ||
         (object_type == OBJECT_ANALOG_VALUE)) &&
        ((object_property == PROP_PRESENT_VALUE) ||
         (object_property == PROP_RELINQUISH_DEFAULT)) &&
        (array_index == BACNET_ARRAY_ALL)) {
        apdu_len = bacnet_channel_value_coerce_data_encode(
            application_data, application_data_size, value,
            BACNET_APPLICATION_TAG_REAL);
    } else if (
        ((object_type == OBJECT_BINARY_OUTPUT) ||
         (object_type == OBJECT_BINARY_VALUE)) &&
        ((object_property == PROP_PRESENT_VALUE) ||
         (object_property == PROP_RELINQUISH_DEFAULT)) &&
        (array_index == BACNET_ARRAY_ALL)) {
        apdu_len = bacnet_channel_value_coerce_data_encode(
            application_data, application_data_size, value,
            BACNET_APPLICATION_TAG_ENUMERATED);
    } else if (
        ((object_type == OBJECT_MULTI_STATE_OUTPUT) ||
         (object_type == OBJECT_MULTI_STATE_VALUE)) &&
        ((object_property == PROP_PRESENT_VALUE) ||
         (object_property == PROP_RELINQUISH_DEFAULT)) &&
        (array_index == BACNET_ARRAY_ALL)) {
        apdu_len = bacnet_channel_value_coerce_data_encode(
            application_data, application_data_size, value,
            BACNET_APPLICATION_TAG_UNSIGNED_INT);
    } else if (
        (object_type == OBJECT_LIGHTING_OUTPUT) &&
        ((object_property == PROP_PRESENT_VALUE) ||
         (object_property == PROP_RELINQUISH_DEFAULT)) &&
        (array_index == BACNET_ARRAY_ALL)) {
        apdu_len = bacnet_channel_value_coerce_data_encode(
            application_data, application_data_size, value,
            BACNET_APPLICATION_TAG_REAL);
    } else if (
        (object_type == OBJECT_COLOR_TEMPERATURE) &&
        ((object_property == PROP_PRESENT_VALUE) ||
         (object_property == PROP_DEFAULT_COLOR_TEMPERATURE)) &&
        (array_index == BACNET_ARRAY_ALL)) {
        apdu_len = bacnet_channel_value_coerce_data_encode(
            application_data, application_data_size, value,
            BACNET_APPLICATION_TAG_UNSIGNED_INT);
    } else {
        /* no coercion */
        apdu_len = bacnet_channel_value_no_coerce_encode(
            application_data, application_data_size, value);
        if (apdu_len <= 0) {
            apdu_len = BACNET_STATUS_ERROR;
        }
    }

    return apdu_len;
}

/**
 * For a given object instance-number, sets the present-value at a given
 * priority 1..16.
 *
 * @param  wp_data - all of the WriteProperty data structure
 * @param value - BACnetChannelValue
 *
 * @return  true if values are within range and present-value is sent.
 */
bool Channel_Write_Member_Value(
    BACNET_WRITE_PROPERTY_DATA *wp_data, const BACNET_CHANNEL_VALUE *value)
{
    bool status = false;
    int apdu_len = 0;

    if (wp_data && value) {
        apdu_len = Channel_Write_Member_Value_Encode(
            wp_data->object_type, wp_data->object_property,
            wp_data->array_index, value, wp_data->application_data,
            wp_data->application_data_len);
        if (apdu_len != BACNET_STATUS_ERROR) {
            wp_data->application_data_len = apdu_len;
            status = true;
        }
    }

    return status;
}

/**
 * @brief Write the Channel value to each member with the direct callback.
 *  Separate from the queued path to keep the request record off its C stack.
 * @param pObject - object instance data
 * @param object_instance - object-instance number of the object
 * @param value - application value
 * @param priority - BACnet priority 0=none,1..16
 * @param member_busy [out] set to true when a member Channel reports BUSY
 * @return true if the last member write is successful
 */
static bool Channel_Write_Members_Direct(
    struct object_data *pObject,
    uint32_t object_instance,
    const BACNET_CHANNEL_VALUE *value,
    uint8_t priority,
    bool *member_busy)
{
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status = false;
    unsigned m = 0;
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember = NULL;

    for (m = 0; m < (unsigned)Keylist_Count(pObject->Members); m++) {
        pMember = Keylist_Data_Index(pObject->Members, (int)m);
        /* NOTE: our implementation is for internal objects only */
        /* NOTE: we could check to match our Device ID, but then
            we would need to update all channels when our device ID
            changed.  Instead, we'll just screen when members are
            set. */
        if (pMember && (pMember->deviceIdentifier.type == OBJECT_DEVICE) &&
            (pMember->deviceIdentifier.instance != BACNET_MAX_INSTANCE) &&
            (pMember->objectIdentifier.instance != BACNET_MAX_INSTANCE)) {
            wp_data.object_type = pMember->objectIdentifier.type;
            wp_data.object_instance = pMember->objectIdentifier.instance;
            wp_data.object_property = pMember->propertyIdentifier;
            wp_data.array_index = pMember->arrayIndex;
            wp_data.error_class = ERROR_CLASS_PROPERTY;
            wp_data.error_code = ERROR_CODE_SUCCESS;
            wp_data.priority = priority;
            wp_data.application_data_len = sizeof(wp_data.application_data);
            status = Channel_Write_Member_Value(&wp_data, value);
            if (status) {
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "channel[%lu].Channel_Write_Member[%u] coerced\n",
                    (unsigned long)object_instance, m);
                if (Write_Property_Internal_Callback) {
                    status = write_property_bacnet_array_valid(&wp_data);
                    if (status) {
                        status = Write_Property_Internal_Callback(&wp_data);
                        if (status) {
                            wp_data.error_code = ERROR_CODE_SUCCESS;
                        }
                    }
                    if (!status && (wp_data.object_type == OBJECT_CHANNEL) &&
                        (wp_data.error_class == ERROR_CLASS_OBJECT) &&
                        (wp_data.error_code == ERROR_CODE_BUSY)) {
                        *member_busy = true;
                    }
                    debug_log_fprintf(
                        DEBUG_LOG_DEBUG, stderr,
                        "channel[%lu].Channel_Write_Member[%u] "
                        "%s-%u %s %s\n",
                        (unsigned long)object_instance, m,
                        bactext_object_type_name(wp_data.object_type),
                        wp_data.object_instance,
                        bactext_property_name(wp_data.object_property),
                        bactext_error_code_name(wp_data.error_code));
                    if (!status) {
                        if ((bacnet_null_application_decode(
                                 wp_data.application_data,
                                 wp_data.application_data_len) > 0) &&
                            ((wp_data.error_code ==
                              ERROR_CODE_REJECT_INVALID_PARAMETER_DATA_TYPE) ||
                             (wp_data.error_code ==
                              ERROR_CODE_INVALID_DATA_TYPE))) {
                            /* A special exception shall be the writing of
                            a Null value. If a Null value is written and
                            WriteProperty or WritePropertyMultiple services
                            subsequently receive an ERROR_INVALID_DATATYPE or
                            REJECT_INVALID_PARAMETER_DATA_TYPE,
                            it shall not be treated as a FAILED value.
                            This is specifically to allow Channel objects
                            to point to both commandable and non-commandable
                            properties with the same channel.*/
                        } else {
                            /* The FAILED value indicates that the Channel
                               object has processed a property in and received
                               an error, reject, or abort for at least one
                               of the writes. */
                            pObject->Write_Status = BACNET_WRITE_STATUS_FAILED;
                        }
                    }
                } else {
                    /* NOTE: internal callback not valid,
                       so ignore the writes and report no error */
                }
            } else {
                /* coercion failed */
                wp_data.error_code = ERROR_CODE_PARAMETER_OUT_OF_RANGE;
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "channel[%lu].Channel_Write_Member[%u] "
                    "coercion failed!\n",
                    (unsigned long)object_instance, m);
                /* The FAILED value indicates that the Channel object
                   has processed all of the properties in
                   List_Of_Object_Property_References and
                   encountered a coercion failure, or received an error,
                   reject, or abort for at least one of the writes.*/
                pObject->Write_Status = BACNET_WRITE_STATUS_FAILED;
            }
            Channel_Write_Property_Notify(object_instance, status, &wp_data);
        } else {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr,
                "channel[%lu].Channel_Write_Member[%u] invalid!\n",
                (unsigned long)object_instance, m);
        }
    }

    return status;
}

/**
 * For a given object instance-number, sets the present-value at a given
 * priority 1..16.
 *
 * @param pObject - object instance data
 * @param value - application value
 * @param priority - BACnet priority 0=none,1..16
 * @param busy - set to true when Channel re-entry is encountered
 *
 * @return  true if values are within range and present-value is sent.
 */
static bool Channel_Write_Members(
    struct object_data *pObject,
    uint32_t object_instance,
    const BACNET_CHANNEL_VALUE *value,
    uint8_t priority,
    bool *busy)
{
    int application_data_len = 0;
    bool status = false;
    bool member_busy = false;
    unsigned m = 0;
    uint8_t nest = 0;
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *pMember = NULL;
    uint8_t *application_data = NULL;
    BACNET_WRITE_PROPERTY_DATA *wp_data = NULL;
    bool executed = false;
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_PROPERTY;
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;

    if (!pObject) {
        return false;
    }
    if (!value) {
        return false;
    }
    if (pObject->Writeback_Active) {
        if (busy) {
            *busy = true;
        }
        return false;
    }
    pObject->Writeback_Active = true;
    pObject->Write_Status = BACNET_WRITE_STATUS_IN_PROGRESS;
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "channel[%lu].Channel_Write_Members\n",
        (unsigned long)object_instance);

    if (Write_Property_Queue_Callback) {
        if (Channel_Queue_Nesting >= BACNET_WRITE_PROPERTY_NESTING_MAX) {
            pObject->Write_Status = BACNET_WRITE_STATUS_FAILED;
            pObject->Writeback_Active = false;
            if (busy) {
                *busy = true;
            }
            return false;
        }
        nest = Channel_Queue_Nesting;
        Channel_Queue_Nesting++;
        wp_data = &Channel_Queue_Write_Data[nest];
        application_data = wp_data->application_data;
        for (m = 0; m < (unsigned)Keylist_Count(pObject->Members); m++) {
            pMember = Keylist_Data_Index(pObject->Members, (int)m);
            if (pMember && (pMember->deviceIdentifier.type == OBJECT_DEVICE) &&
                (pMember->deviceIdentifier.instance != BACNET_MAX_INSTANCE) &&
                (pMember->objectIdentifier.instance != BACNET_MAX_INSTANCE)) {
                memset(wp_data, 0, sizeof(*wp_data));
                wp_data->object_type = pMember->objectIdentifier.type;
                wp_data->object_instance = pMember->objectIdentifier.instance;
                wp_data->object_property = pMember->propertyIdentifier;
                wp_data->array_index = pMember->arrayIndex;
                wp_data->priority = priority;
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_SUCCESS;
                application_data_len = Channel_Write_Member_Value_Encode(
                    pMember->objectIdentifier.type, pMember->propertyIdentifier,
                    pMember->arrayIndex, value, application_data, MAX_APDU);
                if (application_data_len > 0) {
                    wp_data->application_data_len = application_data_len;
                    executed = false;
                    error_class = ERROR_CLASS_PROPERTY;
                    error_code = ERROR_CODE_SUCCESS;
                    status = Write_Property_Queue_Callback(
                        pMember->deviceIdentifier.instance,
                        pMember->objectIdentifier.type,
                        pMember->objectIdentifier.instance,
                        pMember->propertyIdentifier, application_data,
                        (uint16_t)application_data_len, priority,
                        pMember->arrayIndex, &executed, &error_class,
                        &error_code);
                    if (!status && !executed &&
                        Write_Property_Internal_Callback) {
                        status = write_property_bacnet_array_valid(wp_data);
                        if (status) {
                            status = Write_Property_Internal_Callback(wp_data);
                            if (status) {
                                wp_data->error_code = ERROR_CODE_SUCCESS;
                            }
                        }
                    } else if (!status) {
                        wp_data->error_class = error_class;
                        wp_data->error_code = error_code;
                    }
                    if (!status && (wp_data->object_type == OBJECT_CHANNEL) &&
                        (wp_data->error_class == ERROR_CLASS_OBJECT) &&
                        (wp_data->error_code == ERROR_CODE_BUSY)) {
                        member_busy = true;
                    }
                    if (!status) {
                        if ((bacnet_null_application_decode(
                                 application_data, application_data_len) > 0) &&
                            ((wp_data->error_code ==
                              ERROR_CODE_REJECT_INVALID_PARAMETER_DATA_TYPE) ||
                             (wp_data->error_code ==
                              ERROR_CODE_INVALID_DATA_TYPE))) {
                            /* A special exception shall be the writing of
                            a Null value. If a Null value is written and
                            WriteProperty or WritePropertyMultiple services
                            subsequently receive an ERROR_INVALID_DATATYPE or
                            REJECT_INVALID_PARAMETER_DATA_TYPE,
                            it shall not be treated as a FAILED value.
                            This is specifically to allow Channel objects
                            to point to both commandable and non-commandable
                            properties with the same channel.*/
                        } else {
                            pObject->Write_Status = BACNET_WRITE_STATUS_FAILED;
                        }
                    }
                } else {
                    status = false;
                    wp_data->error_code = ERROR_CODE_PARAMETER_OUT_OF_RANGE;
                    pObject->Write_Status = BACNET_WRITE_STATUS_FAILED;
                }
                Channel_Write_Property_Notify(object_instance, status, wp_data);
            }
        }
        Channel_Queue_Nesting--;
    } else {
        status = Channel_Write_Members_Direct(
            pObject, object_instance, value, priority, &member_busy);
    }
    if (pObject->Write_Status == BACNET_WRITE_STATUS_IN_PROGRESS) {
        /* the Write_Status property shall be set to either
           SUCCESSFUL or FAILED. The SUCCESSFUL value indicates
           that the Channel object has processed all of the properties
           in List_Of_Object_Property_References and did not have
           any coercion errors, and did not receive any errors,
           rejects, or aborts. */
        pObject->Write_Status = BACNET_WRITE_STATUS_SUCCESSFUL;
    }
    pObject->Writeback_Active = false;
    if (member_busy) {
        /* a later member must not hide a BUSY error from a previous member */
        status = false;
        if (busy) {
            *busy = true;
        }
    }

    return status;
}

/**
 * For a given object instance-number, sets the present-value at a given
 * priority 1..16.
 *
 * @param wp_data - all of the WriteProperty data structure
 * @param value - application value
 * @return true if values are within range and present-value is sent.
 */
bool Channel_Present_Value_Set(
    uint32_t object_instance,
    uint8_t priority,
    const BACNET_CHANNEL_VALUE *value)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        if ((priority > 0) && (priority <= BACNET_MAX_PRIORITY)) {
            if (!pObject->Writeback_Active) {
                bacnet_channel_value_copy(&pObject->Present_Value, value);
                status = Channel_Write_Members(
                    pObject, object_instance, value, priority, NULL);
                if (status) {
                    pObject->Last_Priority = priority;
                }
            }
        }
    }

    return status;
}

/**
 * For a given object instance-number, sets the present-value at a given
 * priority 1..16.
 *
 * @param wp_data - all of the WriteProperty data structure
 * @param value - application value
 * @return true if the write request is accepted, even if a member write
 *  failed (see Write_Status); false with OBJECT/BUSY if a write is already
 *  in progress, or with a PROPERTY error if priority is invalid.
 */
static bool Channel_Present_Value_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, const BACNET_CHANNEL_VALUE *value)
{
    bool status = false;
    bool busy = false;
    struct object_data *pObject;

    pObject = Object_Data(wp_data->object_instance);
    if (pObject) {
        if ((wp_data->priority > 0) &&
            (wp_data->priority <= BACNET_MAX_PRIORITY)) {
            if (wp_data->priority != 6 /* reserved */) {
                if (pObject->Writeback_Active) {
                    wp_data->error_class = ERROR_CLASS_OBJECT;
                    wp_data->error_code = ERROR_CODE_BUSY;
                    status = false;
                } else {
                    bacnet_channel_value_copy(&pObject->Present_Value, value);
                    status = Channel_Write_Members(
                        pObject, wp_data->object_instance, value,
                        wp_data->priority, &busy);
                    if (busy) {
                        wp_data->error_class = ERROR_CLASS_OBJECT;
                        wp_data->error_code = ERROR_CODE_BUSY;
                        status = false;
                    } else {
                        if (status) {
                            pObject->Last_Priority = wp_data->priority;
                        }
                        /* member write or coercion failures are reported
                           via Write_Status and Reliability, not as an
                           error to the WriteProperty request */
                        wp_data->error_class = ERROR_CLASS_PROPERTY;
                        wp_data->error_code = ERROR_CODE_SUCCESS;
                        status = true;
                    }
                }
            } else {
                /* Command priority 6 is reserved for use by Minimum On/Off
                   algorithm and may not be used for other purposes in any
                   object. */
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            }
        } else {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        }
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
bool Channel_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;
    struct object_data *pObject;
    int len = 0;

    pObject = Object_Data(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_to_characterstring(
            object_name, &pObject->Object_Name);
        if (!status) {
            len = characterstring_utf8_snprintf(
                object_name, "CHANNEL-%lu", (unsigned long)object_instance);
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
bool Channel_Name_Set(uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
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
bool Channel_Name_Duplicate(uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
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
const char *Channel_Name_ASCII(uint32_t object_instance)
{
    const char *name = NULL;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        name = bacnet_character_cstring_value_const(&pObject->Object_Name);
    }

    return name;
}

/**
 * @brief For a given object instance-number, returns the description
 * @param  object_instance - object-instance number of the object
 * @return description text or NULL if not found
 */
const char *Channel_Description(uint32_t object_instance)
{
    const char *name = NULL;
    const struct object_data *pObject;

    pObject = Object_Data(object_instance);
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
bool Channel_Description_Set(uint32_t object_instance, const char *new_name)
{
    bool status = false; /* return value */
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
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
bool Channel_Description_Duplicate(
    uint32_t object_instance, const char *new_name)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        status = bacnet_character_cstring_strndup(
            &pObject->Description, new_name, SIZE_MAX);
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
bool Channel_Out_Of_Service(uint32_t object_instance)
{
    bool value = false;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        value = pObject->Out_Of_Service;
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
void Channel_Out_Of_Service_Set(uint32_t object_instance, bool value)
{
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        pObject->Out_Of_Service = value;
    }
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
int Channel_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    BACNET_BIT_STRING bit_string;
    BACNET_CHARACTER_STRING char_string;
    const BACNET_CHANNEL_VALUE *cvalue = NULL;
    uint32_t unsigned_value = 0;
    unsigned count = 0;
    bool state = false;
    int apdu_size = 0;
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
                apdu, OBJECT_CHANNEL, rpdata->object_instance);
            break;
        case PROP_OBJECT_NAME:
            Channel_Object_Name(rpdata->object_instance, &char_string);
            apdu_len = encode_application_character_string(apdu, &char_string);
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(
                &char_string, Channel_Description(rpdata->object_instance));
            apdu_len = encode_application_character_string(apdu, &char_string);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len = encode_application_enumerated(apdu, OBJECT_CHANNEL);
            break;
        case PROP_PRESENT_VALUE:
            cvalue = Channel_Present_Value(rpdata->object_instance);
            apdu_len = bacnet_channel_value_encode(apdu, apdu_size, cvalue);
            if (apdu_len == 0) {
                apdu_len = encode_application_null(apdu);
            }
            break;
        case PROP_LAST_PRIORITY:
            unsigned_value = Channel_Last_Priority(rpdata->object_instance);
            apdu_len = encode_application_unsigned(apdu, unsigned_value);
            break;
        case PROP_WRITE_STATUS:
            unsigned_value = (BACNET_WRITE_STATUS)Channel_Write_Status(
                rpdata->object_instance);
            apdu_len = encode_application_enumerated(apdu, unsigned_value);
            break;
        case PROP_STATUS_FLAGS:
            bitstring_init(&bit_string);
            bitstring_set_bit(&bit_string, STATUS_FLAG_IN_ALARM, false);
            bitstring_set_bit(&bit_string, STATUS_FLAG_FAULT, false);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OVERRIDDEN, false);
            state = Channel_Out_Of_Service(rpdata->object_instance);
            bitstring_set_bit(&bit_string, STATUS_FLAG_OUT_OF_SERVICE, state);
            apdu_len = encode_application_bitstring(apdu, &bit_string);
            break;
        case PROP_OUT_OF_SERVICE:
            state = Channel_Out_Of_Service(rpdata->object_instance);
            apdu_len = encode_application_boolean(apdu, state);
            break;
        case PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES:
            count =
                Channel_Reference_List_Member_Count(rpdata->object_instance);
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Channel_Reference_List_Member_Element_Encode, count, apdu,
                apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_CHANNEL_NUMBER:
            unsigned_value = Channel_Number(rpdata->object_instance);
            apdu_len = encode_application_unsigned(apdu, unsigned_value);
            break;
        case PROP_CONTROL_GROUPS:
            count = Channel_Control_Groups_Count(rpdata->object_instance);
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Channel_Control_Groups_Element_Encode, count, apdu, apdu_size);
            if (apdu_len == BACNET_STATUS_ABORT) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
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
 * @brief For a given object instance-number and reference, determines if the
 * reference is for a direct self present-value reference
 * @param channel_instance [in] BACnet channel object instance number
 * @param ref [in] BACnet device object property reference
 * @return true if the reference is for a direct self present-value
 */
static bool Channel_Member_Is_Direct_Self_Present_Value(
    uint32_t channel_instance,
    const BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE *ref)
{
    if (!ref) {
        return false;
    }

    return (ref->objectIdentifier.type == OBJECT_CHANNEL) &&
        (ref->objectIdentifier.instance == channel_instance) &&
        (ref->propertyIdentifier == PROP_PRESENT_VALUE);
}

/**
 * @brief Decode a BACnetARRAY property element to determine the length
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [in] Buffer in which the APDU contents are extracted
 * @param apdu_size [in] The size of the APDU buffer
 * @return The length of the decoded apdu, or BACNET_STATUS_ERROR on error
 */
static int Channel_List_Of_Object_Property_References_Length(
    uint32_t object_instance, uint8_t *apdu, size_t apdu_size)
{
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE value = { 0 };
    int len = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        len = bacnet_device_object_property_reference_decode(
            apdu, apdu_size, &value);
        if (len > 0) {
            if (Channel_Member_Is_Direct_Self_Present_Value(
                    object_instance, &value)) {
                len = BACNET_STATUS_ERANGE;
            }
        }
    }

    return len;
}

/**
 * @brief Write a value to a BACnetARRAY property element value
 * @param object_instance [in] BACnet network port object instance number
 * @param array_index [in] array index to write:
 *    0=array size, 1 to N for individual array members
 * @param array_size [in] number of elements in the array, if writing array size
 * @param application_data [in] encoded element value
 * @param application_data_len [in] The size of the encoded element value
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE Channel_List_Of_Object_Property_References_Write(
    uint32_t object_instance,
    BACNET_ARRAY_INDEX array_index,
    BACNET_UNSIGNED_INTEGER array_size,
    uint8_t *application_data,
    size_t application_data_len)
{
    BACNET_ERROR_CODE error_code = ERROR_CODE_UNKNOWN_OBJECT;
    BACNET_DEVICE_OBJECT_PROPERTY_REFERENCE value = { 0 };
    int len = 0;
    bool status;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        if (array_index == 0) {
            /* resize, within CHANNEL_MEMBERS_MAX */
            error_code =
                List_Of_Object_Property_References_Resize(pObject, array_size);
        } else if (
            array_index > (BACNET_ARRAY_INDEX)Keylist_Count(pObject->Members)) {
            error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
        } else {
            len = bacnet_device_object_property_reference_decode(
                application_data, application_data_len, &value);
            if (len > 0) {
                status = Channel_Member_Is_Direct_Self_Present_Value(
                    object_instance, &value);
                if (status) {
                    error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                } else {
                    status = List_Of_Object_Property_References_Set(
                        pObject, array_index - 1, &value);
                    if (status) {
                        error_code = ERROR_CODE_SUCCESS;
                    } else {
                        error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
                    }
                }
            } else if (len == 0) {
                error_code = ERROR_CODE_INVALID_DATA_TYPE;
            } else {
                error_code = ERROR_CODE_ABORT_OTHER;
            }
        }
    }

    return error_code;
}

/**
 * @brief Decode a BACnetARRAY property element to determine the length
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [in] Buffer in which the APDU contents are extracted
 * @param apdu_size [in] The size of the APDU buffer
 * @return The length of the decoded apdu, or BACNET_STATUS_ERROR on error
 */
static int Channel_Control_Groups_Length(
    uint32_t object_instance, uint8_t *apdu, size_t apdu_size)
{
    BACNET_UNSIGNED_INTEGER value_unsigned = 0;
    int len = 0;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        len = bacnet_unsigned_application_decode(
            apdu, apdu_size, &value_unsigned);
        if (len > 0) {
            if (value_unsigned > UINT16_MAX) {
                len = BACNET_STATUS_ERANGE;
            }
        }
    }

    return len;
}

/**
 * @brief Write a value to a BACnetARRAY property element value
 * @param object_instance [in] BACnet network port object instance number
 * @param array_index [in] array index to write:
 *    0=array size, 1 to N for individual array members
 * @param array_size [in] number of elements in the array, if writing array size
 * @param application_data [in] encoded element value
 * @param application_data_len [in] The size of the encoded element value
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE Channel_Control_Groups_Write(
    uint32_t object_instance,
    BACNET_ARRAY_INDEX array_index,
    BACNET_UNSIGNED_INTEGER array_size,
    uint8_t *application_data,
    size_t application_data_len)
{
    BACNET_ERROR_CODE error_code = ERROR_CODE_UNKNOWN_OBJECT;
    BACNET_UNSIGNED_INTEGER value_unsigned = 0;
    uint16_t control_group;
    int len = 0;
    bool status;
    struct object_data *pObject;

    pObject = Object_Data(object_instance);
    if (pObject) {
        if (array_index == 0) {
            /* resize, within CONTROL_GROUPS_MAX */
            error_code = Control_Groups_Resize(pObject, array_size);
        } else if (
            array_index >
            (BACNET_ARRAY_INDEX)Keylist_Count(pObject->Control_Groups)) {
            error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
        } else {
            len = bacnet_unsigned_application_decode(
                application_data, application_data_len, &value_unsigned);
            if (len > 0) {
                if (value_unsigned > UINT16_MAX) {
                    error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                } else {
                    control_group = (uint16_t)value_unsigned;
                    status = Control_Groups_Element_Set(
                        pObject, array_index, control_group);
                    if (status) {
                        error_code = ERROR_CODE_SUCCESS;
                    } else {
                        error_code = ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY;
                    }
                }
            } else if (len == 0) {
                error_code = ERROR_CODE_INVALID_DATA_TYPE;
            } else {
                error_code = ERROR_CODE_ABORT_OTHER;
            }
        }
    }

    return error_code;
}

/**
 * For a given object instance-number, sets the object-name
 *
 * @param  object_instance - object-instance number of the object
 * @param  cstring - holds the object-name to be set
 *
 * @return true if object-name was set
 */
static bool Channel_Object_Name_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_printable(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Object_Name, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_RESOURCES;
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
 * @param  object_instance - object-instance number of the object
 * @param  cstring - holds the description to be set
 *
 * @return true if description was set
 */
static bool Channel_Description_Write(
    BACNET_WRITE_PROPERTY_DATA *wp_data, BACNET_CHARACTER_STRING *cstring)
{
    bool status = false;
    struct object_data *pObject;

    pObject = Object_Data(wp_data->object_instance);
    if (pObject) {
        if (characterstring_utf8_printable(cstring)) {
            status = bacnet_character_cstring_from_characterstring_strdup(
                &pObject->Description, cstring);
            if (!status) {
                wp_data->error_class = ERROR_CLASS_RESOURCES;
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
 * WriteProperty handler for this object.  For the given WriteProperty
 * data, the application_data is loaded or the error flags are set.
 *
 * @param  wp_data - BACNET_WRITE_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 *
 * @return false if an error is loaded, true if no errors
 */
bool Channel_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };

    /* Valid data? */
    if (wp_data == NULL) {
        return false;
    }
    /* decode the first value of the request */
    len = bacapp_decode_known_property(
        wp_data->application_data, wp_data->application_data_len, &value,
        wp_data->object_type, wp_data->object_property);
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    switch (wp_data->object_property) {
        case PROP_OBJECT_NAME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Channel_Object_Name_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_DESCRIPTION:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHARACTER_STRING);
            if (status) {
                status = Channel_Description_Write(
                    wp_data, &value.type.Character_String);
            }
            break;
        case PROP_PRESENT_VALUE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_CHANNEL_VALUE);
            if (status) {
                status = Channel_Present_Value_Write(
                    wp_data, &value.type.Channel_Value);
            }
            break;
        case PROP_OUT_OF_SERVICE:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Channel_Out_Of_Service_Set(
                    wp_data->object_instance, value.type.Boolean);
            }
            break;
        case PROP_LIST_OF_OBJECT_PROPERTY_REFERENCES:
            wp_data->error_code = bacnet_array_write_resizable(
                wp_data->object_instance, wp_data->array_index,
                Channel_List_Of_Object_Property_References_Length,
                Channel_List_Of_Object_Property_References_Write,
                Channel_Reference_List_Member_Count(wp_data->object_instance),
                wp_data->application_data, wp_data->application_data_len);
            if (wp_data->error_code == ERROR_CODE_SUCCESS) {
                status = true;
            } else if (
                wp_data->error_code == ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY) {
                wp_data->error_class = ERROR_CLASS_RESOURCES;
            }
            break;
        case PROP_CHANNEL_NUMBER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    Channel_Number_Set(
                        wp_data->object_instance, value.type.Unsigned_Int);
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    status = false;
                }
            }
            break;
        case PROP_CONTROL_GROUPS:
            wp_data->error_code = bacnet_array_write_resizable(
                wp_data->object_instance, wp_data->array_index,
                Channel_Control_Groups_Length, Channel_Control_Groups_Write,
                Channel_Control_Groups_Count(wp_data->object_instance),
                wp_data->application_data, wp_data->application_data_len);
            if (wp_data->error_code == ERROR_CODE_SUCCESS) {
                status = true;
            } else if (
                wp_data->error_code == ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY) {
                wp_data->error_class = ERROR_CLASS_RESOURCES;
            }
            break;
        default:
            if (property_lists_member(
                    Channel_Properties_Required, Channel_Properties_Optional,
                    Channel_Properties_Proprietary, wp_data->object_property)) {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            } else {
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            }
            break;
    }

    return status;
}

/**
 * @brief Callback for WriteGroup-Request iterator
 * @param data [in] The contents of the WriteGroup-Request message
 * @param change_list_index [in] index of the current value in the change-list
 * @param change_list [in] The current value in the change-list
 */
void Channel_Write_Group(
    BACNET_WRITE_GROUP_DATA *data,
    uint32_t change_list_index,
    BACNET_GROUP_CHANNEL_VALUE *change_list)
{
    struct object_data *pObject;
    const uint16_t *pGroup = NULL;
    unsigned count = 0;
    unsigned g = 0;
    unsigned groups = 0;
    unsigned priority = 0;
    uint32_t instance;
    int index;
    bool status = false, found = false;

    if (!data || !change_list) {
        return;
    }
    (void)change_list_index;
    /* iterate through all channels to find
       a) matching group number, and
       b) matching channel number
       Then write the value to the channel */
    count = Keylist_Count(Object_List);
    for (index = 0; index < count; index++) {
        pObject = Keylist_Data_Index(Object_List, index);
        if (!pObject) {
            continue;
        }
        instance = Channel_Index_To_Instance(index);
        groups = (unsigned)Keylist_Count(pObject->Control_Groups);
        for (g = 0; g < groups; g++) {
            pGroup = Keylist_Data_Index(pObject->Control_Groups, (int)g);
            if (!pGroup || (*pGroup == 0)) {
                continue;
            }
            if ((*pGroup == data->group_number) &&
                (pObject->Channel_Number == change_list->channel)) {
                priority = change_list->overriding_priority;
                if ((priority > BACNET_MAX_PRIORITY) ||
                    (priority < BACNET_MIN_PRIORITY)) {
                    priority = data->write_priority;
                }
                /* note: inhibit delay is ignored because this
                   implementation does not support the execution-delay
                   property */
                status = Channel_Write_Members(
                    pObject, instance, &change_list->value, priority, NULL);
                if (status) {
                    pObject->Last_Priority = priority;
                }
                found = true;
            }
        }
    }
    if (!found) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Channel Objects: group_number=%u, channel=%u not found\n",
            data->group_number, change_list->channel);
    }
}

/**
 * @brief Sets a callback used when present-value is written from BACnet
 * @param cb - callback used to provide indications
 */
void Channel_Write_Property_Internal_Callback_Set(write_property_function cb)
{
    Write_Property_Internal_Callback = cb;
}

/**
 * @brief Sets the callback used to queue encoded WriteProperty requests
 *  without allocating BACNET_WRITE_PROPERTY_DATA on the C stack.
 * @param cb - pointer to the queue callback function
 */
void Channel_Write_Property_Queue_Callback_Set(
    write_property_encoded_function cb)
{
    Write_Property_Queue_Callback = cb;
}

/**
 * @brief Add a Channel notification callback
 * @param notification - pointer to the notification structure
 */
void Channel_Write_Property_Notification_Add(
    struct channel_write_property_notification *notification)
{
    struct channel_write_property_notification *head;

    head = &Write_Property_Notification_Head;
    do {
        if (head->next == notification) {
            /* already here! */
            break;
        } else if (!head->next) {
            /* first available node */
            head->next = notification;
            break;
        }
        head = head->next;
    } while (head);
}

/**
 * @brief call the channel WriteProperty notification callbacks
 * @param instance - object instance number
 * @param status - status of the write
 * @param wp_data - write property data
 */
void Channel_Write_Property_Notify(
    uint32_t instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    struct channel_write_property_notification *head;

    head = &Write_Property_Notification_Head;
    do {
        if (head->callback) {
            head->callback(instance, status, wp_data);
        }
        head = head->next;
    } while (head);
}

/**
 * @brief Set the context used with a specific object instance
 * @param object_instance [in] BACnet object instance number
 * @param context [in] pointer to the context
 */
void *Channel_Context_Get(uint32_t object_instance)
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
void Channel_Context_Set(uint32_t object_instance, void *context)
{
    struct object_data *pObject;

    pObject = Keylist_Data(Object_List, object_instance);
    if (pObject) {
        pObject->Context = context;
    }
}

/**
 * @brief Frees an object and all of its dynamically allocated data
 * @param pObject - object data to free
 */
static void Channel_Object_Free(struct object_data *pObject)
{
    if (!pObject) {
        return;
    }
    Keylist_Data_Free(pObject->Members);
    Keylist_Delete(pObject->Members);
    Keylist_Data_Free(pObject->Control_Groups);
    Keylist_Delete(pObject->Control_Groups);
    bacnet_character_cstring_free(&pObject->Object_Name);
    bacnet_character_cstring_free(&pObject->Description);
    free(pObject);
}

/**
 * @brief Creates a new object
 * @param object_instance - object-instance number of the object
 * @return the object-instance that was created, or BACNET_MAX_INSTANCE
 */
uint32_t Channel_Create(uint32_t object_instance)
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

    pObject = Object_Data(object_instance);
    if (!pObject) {
        pObject = calloc(1, sizeof(struct object_data));
        if (pObject) {
            pObject->Members = Keylist_Create();
            pObject->Control_Groups = Keylist_Create();
            if (!pObject->Members || !pObject->Control_Groups) {
                Channel_Object_Free(pObject);
                return BACNET_MAX_INSTANCE;
            }
            /* channel defaults */
            pObject->Present_Value.tag = BACNET_APPLICATION_TAG_EMPTYLIST;
            pObject->Out_Of_Service = false;
            pObject->Last_Priority = BACNET_NO_PRIORITY;
            pObject->Write_Status = BACNET_WRITE_STATUS_IDLE;
            pObject->Writeback_Active = false;
            pObject->Channel_Number = 0;
            /* add to list */
            index = Keylist_Data_Add(Object_List, object_instance, pObject);
            if (index < 0) {
                Channel_Object_Free(pObject);
                return BACNET_MAX_INSTANCE;
            }
        } else {
            return BACNET_MAX_INSTANCE;
        }
    }

    return object_instance;
}

/**
 * Deletes a dynamically created object
 * @param object_instance - object-instance number of the object
 * @return true if the object is deleted
 */
bool Channel_Delete(uint32_t object_instance)
{
    bool status = false;
    struct object_data *pObject = NULL;

    pObject = Keylist_Data_Delete(Object_List, object_instance);
    if (pObject) {
        Channel_Object_Free(pObject);
        status = true;
    }

    return status;
}

/**
 * Deletes all the dynamic objects and their data
 */
void Channel_Cleanup(void)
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
                    Channel_Object_Free(pObject);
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
 * Initializes the object data
 */
void Channel_Init(void)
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
