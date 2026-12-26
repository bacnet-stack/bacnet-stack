/**
 * @file
 * @brief Read properties from other BACnet devices, and store their values
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2022
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "bacnet/abort.h"
#include "bacnet/apdu.h"
#include "bacnet/bacdcode.h"
#include "bacnet/iam.h"
#include "bacnet/reject.h"
#include "bacnet/rp.h"
#include "bacnet/wp.h"
#include "bacnet/datalink/datalink.h"
#include "bacnet/basic/binding/address.h"
#include "bacnet/basic/sys/mstimer.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/sys/ringbuf.h"
#include "bacnet/basic/tsm/tsm.h"
/* me */
#include "bacnet/basic/client/bac-rw.h"

/* timer for address cache */
static struct mstimer Cache_Timer;
#define CACHE_CYCLE_SECONDS 60
/* timeout timer for read-write task */
static struct mstimer Read_Write_Timer;
/* where the write success callback is stored */
static bacnet_read_write_success_callback_t bacnet_read_write_success_callback;
/* where the local write callback is stored (e.g. Device_Write_Property) */
static write_property_function Local_Write_Callback;
/* where local write completion notifications are stored */
static bacnet_read_write_result_callback_t bacnet_read_write_result_callback;
/* where the data from the read is stored */
static bacnet_read_write_value_callback_t bacnet_read_write_value_callback;
/* where the data from the I-Am is called */
static bacnet_read_write_device_callback_t bacnet_read_write_device_callback;

/* maximum inline encoded bytes copied per queued write request */
#ifndef BACNET_READ_WRITE_DATA_SIZE
#define BACNET_READ_WRITE_DATA_SIZE 64
#endif
/* maximum local writes drained per call to prevent cyclic write loops */
#ifndef BACNET_READ_WRITE_DRAIN_LIMIT
#define BACNET_READ_WRITE_DRAIN_LIMIT 32
#endif

/* states for client task */
typedef enum {
    BACNET_CLIENT_IDLE,
    BACNET_CLIENT_BIND,
    BACNET_CLIENT_BINDING,
    BACNET_CLIENT_SEND,
    BACNET_CLIENT_WAITING,
    BACNET_CLIENT_FINISHED
} BACNET_CLIENT_STATE;
/* data queue */
typedef struct target_data_t {
    bool write_property;
    bool encoded_data;
    uint32_t device_id;
    uint32_t object_instance;
    BACNET_OBJECT_TYPE object_type;
    BACNET_PROPERTY_ID object_property;
    int32_t array_index;
    uint8_t priority;
#ifdef BAC_ROUTING
    bool routed_index_valid;
    uint16_t routed_index;
#endif
    /* application tag data type for writing */
    uint8_t tag;
    union {
        /* only supporting limited values for writing */
        bool Boolean;
        float Real;
        double Double;
        uint32_t Enumerated;
        uint32_t Unsigned_Int;
        int32_t Signed_Int;
        struct {
            const uint8_t *value;
            uint16_t length;
        } Abstract_Syntax;
        struct {
            uint8_t value[BACNET_READ_WRITE_DATA_SIZE];
            uint16_t length;
        } Encoded;
    } type;
} TARGET_DATA;
#define TARGET_DATA_QUEUE_SIZE (sizeof(struct target_data_t))
/* Minimum queue capacity, rounded up to a power of 2 for ringbuf. */
#ifndef TARGET_DATA_QUEUE_COUNT
#define TARGET_DATA_QUEUE_COUNT 8
#endif
static TARGET_DATA Target_Data_Buffer[NEXT_POWER_OF_2(TARGET_DATA_QUEUE_COUNT)];
static RING_BUFFER Target_Data_Queue;
/* local storage - keeps it off the c-stack */
static BACNET_APPLICATION_DATA_VALUE Target_Decoded_Property_Value;
static BACNET_WRITE_PROPERTY_DATA
    Local_Write_Nest[BACNET_WRITE_PROPERTY_NESTING_MAX];
#define Local_Write_Data Local_Write_Nest[0]
/* prevent re-entry while a local write or result callback is running */
static bool Local_Write_Processing;
static uint8_t Local_Write_Nesting;
/* the invoke id is needed to filter incoming messages */
static uint8_t Request_Invoke_ID;
static BACNET_ADDRESS Target_Address;
static uint32_t Target_Device_ID;
static uint16_t Target_Vendor_ID;
static bool Error_Detected = false;
static BACNET_ERROR_CLASS Error_Class;
static BACNET_ERROR_CODE Error_Code;
static BACNET_CLIENT_STATE RW_State = BACNET_CLIENT_IDLE;

/**
 * @brief Largest encoded payload that local execution can accept
 * @return maximum byte count
 */
static uint16_t bacnet_read_write_payload_limit(void)
{
    uint16_t limit = BACNET_READ_WRITE_DATA_SIZE;

    if (limit > sizeof(Local_Write_Data.application_data)) {
        limit = (uint16_t)sizeof(Local_Write_Data.application_data);
    }

    return limit;
}

/**
 * @brief Capture the routed-device index for a queued local write
 * @param target [in,out] queue entry
 */
static void bacnet_read_write_capture_route(TARGET_DATA *target)
{
#ifdef BAC_ROUTING
    if (target) {
        target->routed_index_valid = true;
        target->routed_index = Routed_Device_Object_Index();
    }
#else
    (void)target;
#endif
}

/**
 * @brief Queue one TARGET_DATA entry and capture the routed-device index
 * @param target [in,out] queue entry
 * @return true if the entry was added
 */
static bool bacnet_read_write_queue_put(TARGET_DATA *target)
{
    if (!target) {
        return false;
    }
    if (target->write_property) {
        bacnet_read_write_capture_route(target);
    }

    return Ringbuf_Put(&Target_Data_Queue, (uint8_t *)target);
}

/**
 * @brief Handler for an Error PDU.
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param invoke_id [in] the invokeID from the rejected message
 * @param error_class [in] the error class
 * @param error_code [in] the error code
 */
static void MyErrorHandler(
    BACNET_ADDRESS *src,
    uint8_t invoke_id,
    BACNET_ERROR_CLASS error_class,
    BACNET_ERROR_CODE error_code)
{
    if (address_match(&Target_Address, src) &&
        (invoke_id == Request_Invoke_ID)) {
        Error_Detected = true;
        Error_Class = error_class;
        Error_Code = error_code;
    }
}

/**
 * @brief Handler for an Abort PDU.
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param invoke_id [in] the invokeID from the rejected message
 * @param abort_reason [in] the reason for the message abort
 * @param server
 */
static void MyAbortHandler(
    BACNET_ADDRESS *src, uint8_t invoke_id, uint8_t abort_reason, bool server)
{
    (void)server;
    if (address_match(&Target_Address, src) &&
        (invoke_id == Request_Invoke_ID)) {
        Error_Detected = true;
        Error_Class = ERROR_CLASS_SERVICES;
        Error_Code = abort_convert_to_error_code(abort_reason);
    }
}

/**
 * @brief Handler for a Reject PDU.
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param invoke_id [in] the invokeID from the rejected message
 * @param reject_reason [in] the reason for the rejection
 */
static void
MyRejectHandler(BACNET_ADDRESS *src, uint8_t invoke_id, uint8_t reject_reason)
{
    if (address_match(&Target_Address, src) &&
        (invoke_id == Request_Invoke_ID)) {
        Error_Detected = true;
        Error_Class = ERROR_CLASS_SERVICES;
        Error_Code = reject_convert_to_error_code(reject_reason);
    }
}

/**
 * @brief Handler for I-Am responses
 * @param service_request [in] The received message to be handled.
 * @param service_len [in] Length of the service_request message.
 * @param src [in] The BACNET_ADDRESS of the message's source.
 */
static void My_I_Am_Bind(
    uint8_t *service_request, uint16_t service_len, BACNET_ADDRESS *src)
{
    int len = 0;
    uint32_t device_id = 0;
    unsigned max_apdu = 0;
    int segmentation = 0;
    uint16_t vendor_id = 0;
    bool found = false;
    bool bind = false;

    len = bacnet_iam_request_decode(
        service_request, service_len, &device_id, &max_apdu, &segmentation,
        &vendor_id);
    if (len > 0) {
        found = address_bind_request(device_id, NULL, NULL);
        if (!found) {
            if (Target_Vendor_ID != 0) {
                if (Target_Vendor_ID == vendor_id) {
                    /* limit binding to specific vendor ID */
                    bind = true;
                }
            } else {
                bind = true;
            }
            if (bind) {
                address_add_binding(device_id, max_apdu, src);
                if (bacnet_read_write_device_callback) {
                    bacnet_read_write_device_callback(
                        device_id, max_apdu, segmentation, vendor_id);
                }
            }
        }
    }

    return;
}

/** Handler for a Simple ACK PDU.
 *
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param invoke_id [in] the invokeID from the rejected message
 */
static void
MyWritePropertySimpleAckHandler(BACNET_ADDRESS *src, uint8_t invoke_id)
{
    uint32_t device_id = 0;

    if (address_match(&Target_Address, src) &&
        (invoke_id == Request_Invoke_ID)) {
        if (!address_get_device_id(src, &device_id)) {
            device_id = Target_Device_ID;
        }
        /* call the callback for the SimpleAck */
        if (bacnet_read_write_success_callback) {
            bacnet_read_write_success_callback(device_id);
        }
    }
}

/**
 * @brief Process a ReadProperty-ACK message
 * @param device_id [in] The device ID of the source of the message
 * @param rp_data [in] The contents of the service request.
 */
static void bacnet_read_property_ack_process(
    uint32_t device_id, BACNET_READ_PROPERTY_DATA *rp_data)
{
    BACNET_APPLICATION_DATA_VALUE *value;
    uint8_t *apdu;
    int apdu_len, len;
    BACNET_ARRAY_INDEX array_index = 0;

    if (rp_data) {
        value = &Target_Decoded_Property_Value;
        /* check for property error */
        if (rp_data->error_code != ERROR_CODE_SUCCESS) {
            if (bacnet_read_write_value_callback) {
                bacnet_read_write_value_callback(device_id, rp_data, NULL);
            }
            return;
        }
        /* check for empty list */
        if (rp_data->application_data_len == 0) {
            bacapp_value_list_init(value, 1);
            value->tag = BACNET_APPLICATION_TAG_EMPTYLIST;
            rp_data->error_class = ERROR_CLASS_SERVICES;
            rp_data->error_code = ERROR_CODE_SUCCESS;
            if (bacnet_read_write_value_callback) {
                bacnet_read_write_value_callback(device_id, rp_data, value);
            }
            return;
        }
        apdu = rp_data->application_data;
        apdu_len = rp_data->application_data_len;
        while (apdu_len) {
            bacapp_value_list_init(value, 1);
            len = bacapp_decode_known_array_property(
                apdu, (unsigned)apdu_len, value, rp_data->object_type,
                rp_data->object_property, rp_data->array_index);
            if (len > 0) {
                if ((len < apdu_len) &&
                    (rp_data->array_index == BACNET_ARRAY_ALL)) {
                    /* assume that since there is more data that this
                       is an array and split full array of elements
                       into separate RP Acks */
                    array_index = 1;
                }
                rp_data->error_class = ERROR_CLASS_SERVICES;
                rp_data->error_code = ERROR_CODE_SUCCESS;
                if (array_index) {
                    rp_data->array_index = array_index;
                }
                if (bacnet_read_write_value_callback) {
                    bacnet_read_write_value_callback(device_id, rp_data, value);
                }
                /* see if there is any more data */
                if (len < apdu_len) {
                    apdu += len;
                    apdu_len -= len;
                    if (array_index) {
                        array_index++;
                    }
                } else {
                    break;
                }
            } else {
                rp_data->error_class = ERROR_CLASS_SERVICES;
                if (len < 0) {
                    rp_data->error_code = ERROR_CODE_OTHER;
                } else {
                    rp_data->error_code = ERROR_CODE_SUCCESS;
                }
                if (bacnet_read_write_value_callback) {
                    bacnet_read_write_value_callback(device_id, rp_data, NULL);
                }
                break;
            }
        }
    }
}

/** Handler for a ReadProperty ACK.
 *  Saves the data from a matching read-property request
 *
 * @param service_request [in] The contents of the service request.
 * @param service_len [in] The length of the service_request.
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param service_data [in] The BACNET_CONFIRMED_SERVICE_DATA information
 * decoded from the APDU header of this message.
 */
static void My_Read_Property_Ack_Handler(
    uint8_t *service_request,
    uint16_t service_len,
    BACNET_ADDRESS *src,
    BACNET_CONFIRMED_SERVICE_ACK_DATA *service_data)
{
    int len = 0;
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint32_t device_id = 0;

    if (address_match(&Target_Address, src) &&
        (service_data->invoke_id == Request_Invoke_ID)) {
        address_get_device_id(src, &device_id);
        rp_data.error_code = ERROR_CODE_SUCCESS;
        len = rp_ack_decode_service_request(
            service_request, service_len, &rp_data);
        if (len < 0) {
            /* unable to decode value */
            Error_Detected = true;
            Error_Class = ERROR_CLASS_SERVICES;
            Error_Code = ERROR_CODE_INTERNAL_ERROR;
        } else {
            bacnet_read_property_ack_process(device_id, &rp_data);
        }
    }
}

/** Handler for a ReadPropertyMultiple ACK.
 *  Saves the data from a matching read-property-multiple request
 *
 * @param service_request [in] The contents of the service request.
 * @param service_len [in] The length of the service_request.
 * @param src [in] BACNET_ADDRESS of the source of the message
 * @param service_data [in] The BACNET_CONFIRMED_SERVICE_DATA information
 * decoded from the APDU header of this message.
 */
static void My_Read_Property_Multiple_Ack_Handler(
    uint8_t *apdu,
    uint16_t apdu_len,
    BACNET_ADDRESS *src,
    BACNET_CONFIRMED_SERVICE_ACK_DATA *service_data)
{
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint32_t device_id = 0;

    address_get_device_id(src, &device_id);
    if (address_match(&Target_Address, src) &&
        (service_data->invoke_id == Request_Invoke_ID)) {
        rp_data.error_code = ERROR_CODE_SUCCESS;
        rpm_ack_object_property_process(
            apdu, apdu_len, device_id, &rp_data,
            bacnet_read_property_ack_process);
    }
}

/**
 * @brief Sends a ReadPropertyMultiple service request
 * @param device_id [in] The contents of the service request.
 * @param object_type [in] The contents of the service request.
 * @param object_instance [in] The contents of the service request.
 * @return invoke_id of request
 */
static uint8_t Send_RPM_All_Request(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance)
{
    BACNET_READ_ACCESS_DATA read_access_data = { 0 };
    BACNET_PROPERTY_REFERENCE property_list = { 0 };
    uint8_t pdu[MAX_PDU] = { 0 };

    /* configure the property list */
    property_list.error.error_class = ERROR_CLASS_DEVICE;
    property_list.error.error_code = ERROR_CODE_OTHER;
    property_list.value = NULL;
    property_list.propertyArrayIndex = BACNET_ARRAY_ALL;
    property_list.propertyIdentifier = PROP_ALL;
    property_list.next = NULL;
    /* configure the read access data */
    read_access_data.listOfProperties = &property_list;
    read_access_data.object_instance = object_instance;
    read_access_data.object_type = object_type;
    read_access_data.next = NULL;

    return Send_Read_Property_Multiple_Request(
        pdu, sizeof(pdu), device_id, &read_access_data);
}

/**
 * @brief Encode a queued TARGET_DATA write payload into a request record
 * @param target [in] queued write request
 * @param wp_data [out] request record that holds the encoded payload
 * @return encoded byte length, or BACNET_STATUS_ERROR if unsupported/invalid.
 *  An Abstract Syntax payload can have a length of 0, such as an empty list.
 */
static int bacnet_read_write_encode_local(
    volatile const TARGET_DATA *target, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    int len = BACNET_STATUS_ERROR;
    uint16_t i;

    if (!target || !wp_data) {
        return BACNET_STATUS_ERROR;
    }
    if (target->encoded_data) {
        if ((target->type.Encoded.length > 0) &&
            (target->type.Encoded.length <=
             sizeof(wp_data->application_data))) {
            for (i = 0; i < target->type.Encoded.length; i++) {
                wp_data->application_data[i] = target->type.Encoded.value[i];
            }
            len = (int)target->type.Encoded.length;
        }
        return len;
    }
    switch (target->tag) {
        case BACNET_APPLICATION_TAG_NULL:
            len = encode_application_null(wp_data->application_data);
            break;
        case BACNET_APPLICATION_TAG_BOOLEAN:
            len = encode_application_boolean(
                wp_data->application_data, target->type.Boolean);
            break;
        case BACNET_APPLICATION_TAG_REAL:
            len = encode_application_real(
                wp_data->application_data, target->type.Real);
            break;
        case BACNET_APPLICATION_TAG_DOUBLE:
#if BACNET_USE_DOUBLE
            len = encode_application_double(
                wp_data->application_data, target->type.Double);
#endif
            break;
        case BACNET_APPLICATION_TAG_UNSIGNED_INT:
            len = encode_application_unsigned(
                wp_data->application_data, target->type.Unsigned_Int);
            break;
        case BACNET_APPLICATION_TAG_SIGNED_INT:
#if BACNET_USE_SIGNED
            len = encode_application_signed(
                wp_data->application_data, target->type.Signed_Int);
#endif
            break;
        case BACNET_APPLICATION_TAG_ENUMERATED:
            len = encode_application_enumerated(
                wp_data->application_data, target->type.Enumerated);
            break;
        case BACNET_APPLICATION_TAG_ABSTRACT_SYNTAX:
            if (target->type.Abstract_Syntax.length == 0) {
                /* an empty list has no payload */
                len = 0;
            } else if (
                target->type.Abstract_Syntax.value &&
                (target->type.Abstract_Syntax.length <=
                 sizeof(wp_data->application_data))) {
                memcpy(
                    wp_data->application_data,
                    target->type.Abstract_Syntax.value,
                    target->type.Abstract_Syntax.length);
                len = (int)target->type.Abstract_Syntax.length;
            }
            break;
        default:
            break;
    }

    return len;
}

/**
 * @brief Execute a queued local WriteProperty using static Local_Write_Data
 *  so callers avoid placing BACNET_WRITE_PROPERTY_DATA on the C stack.
 * @param target [in] queued write request targeting the local device
 * @param executed [out] true if the local write ran, or NULL
 * @param error_class [out] optional WriteProperty error class
 * @param error_code [out] optional WriteProperty error code
 * @return true if the local write succeeded
 */
static bool bacnet_read_write_execute_local(
    volatile const TARGET_DATA *target,
    bool *executed,
    BACNET_ERROR_CLASS *error_class,
    BACNET_ERROR_CODE *error_code)
{
    bool status = false;
    int len = 0;
    uint32_t device_id;
    BACNET_WRITE_PROPERTY_DATA *wp_data;
    BACNET_ERROR_CLASS result_error_class = ERROR_CLASS_PROPERTY;
    BACNET_ERROR_CODE result_error_code = ERROR_CODE_SUCCESS;
#ifdef BAC_ROUTING
    uint16_t saved_index = 0;
#endif

    if (executed) {
        *executed = false;
    }
    if (!target || !Local_Write_Callback) {
        return false;
    }
    if (Local_Write_Nesting >= BACNET_WRITE_PROPERTY_NESTING_MAX) {
        return false;
    }
    wp_data = &Local_Write_Nest[Local_Write_Nesting];
    Local_Write_Nesting++;
    memset(wp_data, 0, sizeof(*wp_data));
    wp_data->object_type = target->object_type;
    wp_data->object_instance = target->object_instance;
    wp_data->object_property = target->object_property;
    wp_data->array_index = target->array_index;
    if (target->priority == BACNET_NO_PRIORITY) {
        /* Match WriteProperty decoding: omitted priority uses 16 */
        wp_data->priority = BACNET_MAX_PRIORITY;
    } else {
        wp_data->priority = target->priority;
    }
    wp_data->error_class = ERROR_CLASS_PROPERTY;
    wp_data->error_code = ERROR_CODE_SUCCESS;
#ifdef BAC_ROUTING
    saved_index = Routed_Device_Object_Index();
    if (target->routed_index_valid) {
        (void)Set_Routed_Device_Object_Index(target->routed_index);
    }
#endif
    /* the write runs on this device, even if the request names another */
    device_id = Device_Object_Instance_Number();
    len = bacnet_read_write_encode_local(target, wp_data);
    if (len >= 0) {
        wp_data->application_data_len = len;
        status = write_property_bacnet_array_valid(wp_data);
        if (status) {
            status = Local_Write_Callback(wp_data);
            if (status) {
                wp_data->error_code = ERROR_CODE_SUCCESS;
            }
        }
    } else {
        wp_data->error_code = ERROR_CODE_INVALID_DATA_TYPE;
    }
    /* Local writes report completion via bacnet_read_write_result_callback.
       Keep a remote transaction error intact while that request is active. */
    if ((RW_State == BACNET_CLIENT_IDLE) ||
        (RW_State == BACNET_CLIENT_FINISHED)) {
        Error_Detected = false;
        Error_Class = wp_data->error_class;
        Error_Code = wp_data->error_code;
    }
    result_error_class = wp_data->error_class;
    result_error_code = wp_data->error_code;
    if (executed) {
        *executed = true;
    }
    if (error_class) {
        *error_class = result_error_class;
    }
    if (error_code) {
        *error_code = result_error_code;
    }
    if (bacnet_read_write_result_callback) {
        bacnet_read_write_result_callback(device_id, status, wp_data);
    }
    /* Nested callbacks may run another local write; restore this result. */
    if (executed) {
        *executed = true;
    }
    if (error_class) {
        *error_class = result_error_class;
    }
    if (error_code) {
        *error_code = result_error_code;
    }
#ifdef BAC_ROUTING
    (void)Set_Routed_Device_Object_Index(saved_index);
#endif
    Local_Write_Nesting--;

    return status;
}

/**
 * @brief Determine whether a queued request targets the local device
 * @param target [in] queued request
 * @return true if the request targets this device
 */
static bool
bacnet_read_write_target_is_local(volatile const TARGET_DATA *target)
{
    bool local_target = false;
#ifdef BAC_ROUTING
    uint16_t saved_index = 0;
#endif

    if (!target) {
        return false;
    }
#ifdef BAC_ROUTING
    saved_index = Routed_Device_Object_Index();
    if (target->routed_index_valid) {
        (void)Set_Routed_Device_Object_Index(target->routed_index);
    }
#endif
    local_target = (target->device_id == BACNET_MAX_INSTANCE) ||
        (target->device_id == Device_Object_Instance_Number());
#ifdef BAC_ROUTING
    (void)Set_Routed_Device_Object_Index(saved_index);
#endif

    return local_target;
}

/**
 * @brief Handles the ReadProperty process
 * @param service_request [in] The contents of the service request.
 * @return true if the process is finished
 */
static bool bacnet_read_write_process(volatile const TARGET_DATA *target)
{
    bool found = false;
    unsigned max_apdu = 0;
    uint8_t application_data[16] = { 0 };
    int application_data_len = 0;
    bool send_write_request = false;

    switch (RW_State) {
        case BACNET_CLIENT_IDLE:
            mstimer_set(&Read_Write_Timer, apdu_timeout());
            if (target->write_property && Local_Write_Callback &&
                bacnet_read_write_target_is_local(target)) {
                (void)bacnet_read_write_execute_local(target, NULL, NULL, NULL);
                return true;
            }
            /* do not report the error of a previous request */
            Error_Detected = false;
            if (target->device_id < BACNET_MAX_INSTANCE) {
                RW_State = BACNET_CLIENT_BIND;
            } else {
                RW_State = BACNET_CLIENT_FINISHED;
            }
            break;
        case BACNET_CLIENT_BIND:
            /* exclude our device - in case our ID changed */
            address_own_device_id_set(Device_Object_Instance_Number());
            /* try to bind with the device */
            found = address_bind_request(
                target->device_id, &max_apdu, &Target_Address);
            if (found) {
                Target_Device_ID = target->device_id;
                RW_State = BACNET_CLIENT_SEND;
            } else {
                Send_WhoIs(target->device_id, target->device_id);
                RW_State = BACNET_CLIENT_BINDING;
            }
            break;
        case BACNET_CLIENT_BINDING:
            found = address_bind_request(
                target->device_id, &max_apdu, &Target_Address);
            if (found) {
                Target_Device_ID = target->device_id;
                mstimer_set(&Read_Write_Timer, apdu_timeout());
                RW_State = BACNET_CLIENT_SEND;
            } else if (mstimer_expired(&Read_Write_Timer)) {
                /* unable to bind within APDU timeout */
                Error_Detected = true;
                Error_Class = ERROR_CLASS_SERVICES;
                Error_Code = ERROR_CODE_TIMEOUT;
                RW_State = BACNET_CLIENT_FINISHED;
            }
            break;
        case BACNET_CLIENT_SEND:
            if (target->write_property) {
                if (target->encoded_data) {
                    application_data_len = bacnet_read_write_encode_local(
                        target, &Local_Write_Data);
                    if (application_data_len > 0) {
                        Request_Invoke_ID = Send_Write_Property_Request_Data(
                            target->device_id, target->object_type,
                            target->object_instance, target->object_property,
                            Local_Write_Data.application_data,
                            application_data_len, target->priority,
                            target->array_index);
                    }
                    send_write_request = false;
                } else {
                    switch (target->tag) {
                        case BACNET_APPLICATION_TAG_NULL:
                            application_data_len =
                                encode_application_null(&application_data[0]);
                            send_write_request = true;
                            break;
                        case BACNET_APPLICATION_TAG_BOOLEAN:
                            application_data_len = encode_application_boolean(
                                &application_data[0], target->type.Boolean);
                            send_write_request = true;
                            break;
                        case BACNET_APPLICATION_TAG_REAL:
                            application_data_len = encode_application_real(
                                &application_data[0], target->type.Real);
                            send_write_request = true;
                            break;
                        case BACNET_APPLICATION_TAG_DOUBLE:
#if BACNET_USE_DOUBLE
                            application_data_len = encode_application_double(
                                &application_data[0], target->type.Double);
                            send_write_request = true;
#endif
                            break;
                        case BACNET_APPLICATION_TAG_UNSIGNED_INT:
                            application_data_len = encode_application_unsigned(
                                &application_data[0],
                                target->type.Unsigned_Int);
                            send_write_request = true;
                            break;
                        case BACNET_APPLICATION_TAG_SIGNED_INT:
#if BACNET_USE_SIGNED
                            application_data_len = encode_application_signed(
                                &application_data[0], target->type.Signed_Int);
                            send_write_request = true;
#endif
                            break;
                        case BACNET_APPLICATION_TAG_ENUMERATED:
                            application_data_len =
                                encode_application_enumerated(
                                    &application_data[0],
                                    target->type.Enumerated);
                            send_write_request = true;
                            break;
                        case BACNET_APPLICATION_TAG_ABSTRACT_SYNTAX:
                            Request_Invoke_ID =
                                Send_Write_Property_Request_Data(
                                    target->device_id, target->object_type,
                                    target->object_instance,
                                    target->object_property,
                                    target->type.Abstract_Syntax.value,
                                    target->type.Abstract_Syntax.length,
                                    target->priority, target->array_index);
                            send_write_request = false;
                            break;
                        default:
                            break;
                    }
                }
                if (send_write_request) {
                    Request_Invoke_ID = Send_Write_Property_Request_Data(
                        target->device_id, target->object_type,
                        target->object_instance, target->object_property,
                        &application_data[0], application_data_len,
                        target->priority, target->array_index);
                }
            } else {
                if (target->object_property == PROP_ALL) {
                    Request_Invoke_ID = Send_RPM_All_Request(
                        target->device_id, target->object_type,
                        target->object_instance);
                } else {
                    Request_Invoke_ID = Send_Read_Property_Request(
                        target->device_id, target->object_type,
                        target->object_instance, target->object_property,
                        target->array_index);
                }
            }
            if (Request_Invoke_ID == 0) {
                if (mstimer_expired(&Read_Write_Timer)) {
                    /* TSM Timeout - no invokeIDs available */
                    Error_Detected = true;
                    Error_Class = ERROR_CLASS_SERVICES;
                    Error_Code = ERROR_CODE_TIMEOUT;
                    RW_State = BACNET_CLIENT_FINISHED;
                }
            } else {
                RW_State = BACNET_CLIENT_WAITING;
            }
            break;
        case BACNET_CLIENT_WAITING:
            if (Error_Detected) {
                RW_State = BACNET_CLIENT_FINISHED;
            } else if (tsm_invoke_id_free(Request_Invoke_ID)) {
                Error_Detected = false;
                RW_State = BACNET_CLIENT_FINISHED;
            } else if (tsm_invoke_id_failed(Request_Invoke_ID)) {
                Error_Detected = true;
                Error_Class = ERROR_CLASS_SERVICES;
                Error_Code = ERROR_CODE_ABORT_TSM_TIMEOUT;
                RW_State = BACNET_CLIENT_FINISHED;
                tsm_free_invoke_id(Request_Invoke_ID);
            }
            break;
        case BACNET_CLIENT_FINISHED:
            RW_State = BACNET_CLIENT_IDLE;
            break;
        default:
            break;
    }

    return (RW_State == BACNET_CLIENT_FINISHED);
}

/**
 * @brief Sets the callback for local WriteProperty execution
 *
 * @param callback - function for callback (typically Device_Write_Property)
 */
void bacnet_read_write_local_write_callback_set(
    write_property_function callback)
{
    Local_Write_Callback = callback;
}

/**
 * @brief Sets the callback for local WriteProperty completion results
 *
 * @param callback - function for callback
 */
void bacnet_read_write_result_callback_set(
    bacnet_read_write_result_callback_t callback)
{
    bacnet_read_write_result_callback = callback;
}

/**
 * @brief Sets the callback for when a write-property request succeeds
 *
 * @param callback - function for callback
 */
void bacnet_read_write_success_callback_set(
    bacnet_read_write_success_callback_t callback)
{
    bacnet_read_write_success_callback = callback;
}

/**
 * @brief Sets the callback for when a read-property returns data
 *
 * @param callback - function for callback
 */
void bacnet_read_write_value_callback_set(
    bacnet_read_write_value_callback_t callback)
{
    bacnet_read_write_value_callback = callback;
}

/**
 * @brief Sets the callback for when an I-Am returns device data
 *
 * @param callback - function for callback
 */
void bacnet_read_write_device_callback_set(
    bacnet_read_write_device_callback_t callback)
{
    bacnet_read_write_device_callback = callback;
}

/**
 * @brief Handles the ReadProperty repetitive task
 */
void bacnet_read_write_task(void)
{
    volatile TARGET_DATA *target;
    bool status = false;
    BACNET_READ_PROPERTY_DATA rp_data;

    if (!Local_Write_Processing && !Ringbuf_Empty(&Target_Data_Queue)) {
        Local_Write_Processing = true;
        target = (volatile TARGET_DATA *)Ringbuf_Peek(&Target_Data_Queue);
        status = bacnet_read_write_process(target);
        if (status) {
            if (Error_Detected) {
                if (bacnet_read_write_value_callback) {
                    rp_data.error_class = Error_Class;
                    rp_data.error_code = Error_Code;
                    rp_data.object_type = target->object_type;
                    rp_data.object_instance = target->object_instance;
                    rp_data.object_property = target->object_property;
                    rp_data.array_index = target->array_index;
                    bacnet_read_write_value_callback(
                        target->device_id, &rp_data, NULL);
                }
            }
            Ringbuf_Pop(&Target_Data_Queue, NULL);
        }
        Local_Write_Processing = false;
    }
    if (mstimer_expired(&Cache_Timer)) {
        mstimer_reset(&Cache_Timer);
        address_cache_timer(CACHE_CYCLE_SECONDS);
    }
}

/**
 * @brief Adds a Read Property request remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_read_property_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = false;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.array_index = array_index;
    status = Ringbuf_Put(&Target_Data_Queue, (uint8_t *)&target);

    return status;
}

/**
 * @brief Adds a WriteProperty request to a remote data point - REAL
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type REAL (float)
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_real_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    float value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_REAL;
    target.type.Real = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds a WriteProperty request to a device data point - DOUBLE
 * @param device_id - ID of the destination device, or BACNET_MAX_INSTANCE
 *  for the local device
 * @param object_type - Type of the object whose property is to be written.
 * @param object_instance - Instance # of the object to be written.
 * @param object_property - Property to be written, but not ALL, REQUIRED, or
 *  OPTIONAL.
 * @param value - property value of type DOUBLE
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional array index or BACNET_ARRAY_ALL
 * @return true if added, false if not added
 */
bool bacnet_write_property_double_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    double value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;

#if BACNET_USE_DOUBLE
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_DOUBLE;
    target.type.Double = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);
#else
    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)value;
    (void)priority;
    (void)array_index;
#endif

    return status;
}

/**
 * @brief Adds a Write Property request to a remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type NULL
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_null_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_NULL;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds a Write Property request to a remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type ENUMERATED
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_enumerated_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    unsigned int value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_ENUMERATED;
    target.type.Enumerated = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds a Write Property request to a remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type UNSIGNED INT
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_unsigned_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    unsigned int value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_UNSIGNED_INT;
    target.type.Unsigned_Int = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds a Write Property request to a remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type SIGNED INT
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_signed_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    signed int value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;

#if BACNET_USE_SIGNED
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_SIGNED_INT;
    target.type.Signed_Int = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);
#else
    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)value;
    (void)priority;
    (void)array_index;
#endif

    return status;
}

/**
 * @brief Adds a Write Property request to a remote data point
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be read.
 * @param object_instance - Instance # of the object to be read.
 * @param object_property - Property to be read, but not ALL, REQUIRED, or
 * OPTIONAL.
 * @param value - property value of type SIGNED INT
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_boolean_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    bool value,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_BOOLEAN;
    target.type.Boolean = value;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds a WriteProperty request to a remote data point - Abstract
 * Syntax
 * @param device_id - ID of the destination device
 * @param object_type - Type of the object whose property is to be written.
 * @param object_instance - Instance # of the object to be written.
 * @param object_property - Property to be written, but not ALL, REQUIRED,
 *   or OPTIONAL.
 * @param value - pointer to the Abstract Syntax value bytes, already encoded
 *   as BACnet application data for this type and sent as provided by the
 *   write path
 * @param value_length - number of bytes available at @p value
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional: if the Property is an array,
 *   - 0 for the array size
 *   - 1 to n for individual array members
 *   - BACNET_ARRAY_ALL (~0) for the full array to be read.
 * @return true if added, false if not added
 */
bool bacnet_write_property_abstract_syntax_queue(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    const uint8_t *value,
    uint16_t value_length,
    uint8_t priority,
    uint32_t array_index)
{
    bool status = false;
    TARGET_DATA target = { 0 };

    target.write_property = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.tag = BACNET_APPLICATION_TAG_ABSTRACT_SYNTAX;
    target.type.Abstract_Syntax.value = value;
    target.type.Abstract_Syntax.length = value_length;
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Adds an encoded WriteProperty request copied inline into the queue
 *  so callers do not keep a BACNET_WRITE_PROPERTY_DATA buffer on the C stack.
 *  When a local write callback is set, this function executes the write on
 *  the local device and ignores a remote device_id. Remote queueing occurs
 *  only when no local write callback is set.
 * @param device_id - ID of the destination device, or BACNET_MAX_INSTANCE
 *  for the local device
 * @param object_type - Type of the object whose property is to be written.
 * @param object_instance - Instance # of the object to be written.
 * @param object_property - Property to be written.
 * @param application_data - encoded BACnet application data bytes
 * @param application_data_len - number of bytes at @p application_data
 * @param priority - BACnet priority for writing 1..16, or 0 if not set
 * @param array_index [in] Optional array index or BACNET_ARRAY_ALL
 * @param executed [out] true if the local write ran, or NULL
 * @param error_class [out] optional WriteProperty error class
 * @param error_code [out] optional WriteProperty error code
 * @return true if the local write succeeded, or if a remote request was queued
 */
bool bacnet_write_property_encoded_queue(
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
    bool status = false;
    bool acquired_guard = false;
    TARGET_DATA target = { 0 };
    uint16_t payload_limit;

    if (executed) {
        *executed = false;
    }
    if (error_class) {
        *error_class = ERROR_CLASS_PROPERTY;
    }
    if (error_code) {
        *error_code = ERROR_CODE_SUCCESS;
    }
    if (!application_data || (application_data_len == 0)) {
        if (error_code) {
            *error_code = ERROR_CODE_REJECT_MISSING_REQUIRED_PARAMETER;
        }
        return false;
    }
    if (!Local_Write_Callback &&
        ((device_id == BACNET_MAX_INSTANCE) ||
         (device_id == Device_Object_Instance_Number()))) {
        return false;
    }
    payload_limit = bacnet_read_write_payload_limit();
    if (Local_Write_Callback) {
        /* Execute immediately so writer objects keep synchronous results
           without placing BACNET_WRITE_PROPERTY_DATA on the C stack. */
        if (application_data_len > sizeof(Local_Write_Data.application_data)) {
            if (error_code) {
                *error_code = ERROR_CODE_REJECT_BUFFER_OVERFLOW;
            }
            return false;
        }
        if (Local_Write_Nesting >= BACNET_WRITE_PROPERTY_NESTING_MAX) {
            if (error_class) {
                *error_class = ERROR_CLASS_OBJECT;
            }
            if (error_code) {
                *error_code = ERROR_CODE_BUSY;
            }
            return false;
        }
        target.write_property = true;
        target.encoded_data = false;
        target.device_id = device_id;
        target.object_type = object_type;
        target.object_instance = object_instance;
        target.object_property = object_property;
        target.priority = priority;
        target.array_index = array_index;
        target.tag = BACNET_APPLICATION_TAG_ABSTRACT_SYNTAX;
        target.type.Abstract_Syntax.value = application_data;
        target.type.Abstract_Syntax.length = application_data_len;
        bacnet_read_write_capture_route(&target);
        acquired_guard = !Local_Write_Processing;
        if (acquired_guard) {
            Local_Write_Processing = true;
        }
        status = bacnet_read_write_execute_local(
            &target, executed, error_class, error_code);
        if (acquired_guard && (Local_Write_Nesting == 0)) {
            /* Leave queued writes for the event loop. Draining here can
               run while a writer object still holds Writeback_Active. */
            Local_Write_Processing = false;
        }
        return status;
    }
    if (application_data_len > payload_limit) {
        if (error_code) {
            *error_code = ERROR_CODE_REJECT_BUFFER_OVERFLOW;
        }
        return false;
    }
    target.write_property = true;
    target.encoded_data = true;
    target.device_id = device_id;
    target.object_type = object_type;
    target.object_instance = object_instance;
    target.object_property = object_property;
    target.type.Encoded.length = application_data_len;
    memcpy(target.type.Encoded.value, application_data, application_data_len);
    target.priority = priority;
    target.array_index = array_index;
    status = bacnet_read_write_queue_put(&target);

    return status;
}

/**
 * @brief Iteratively drain queued local WriteProperty requests using static
 *  local write buffers. Stops at the first read request, remote write, or
 *  after BACNET_READ_WRITE_DRAIN_LIMIT writes to prevent cyclic write loops.
 * @return number of write requests executed
 */
unsigned bacnet_read_write_drain_local(void)
{
    unsigned count = 0;
    TARGET_DATA target_copy;
    const TARGET_DATA *target;

    if (!Local_Write_Callback || Local_Write_Processing ||
        ((RW_State != BACNET_CLIENT_IDLE) &&
         (RW_State != BACNET_CLIENT_FINISHED))) {
        return 0;
    }
    Local_Write_Processing = true;
    while ((count < BACNET_READ_WRITE_DRAIN_LIMIT) &&
           !Ringbuf_Empty(&Target_Data_Queue)) {
        target = (const TARGET_DATA *)Ringbuf_Peek(&Target_Data_Queue);
        if (!target || !target->write_property ||
            !bacnet_read_write_target_is_local(target)) {
            break;
        }
        memcpy(&target_copy, target, sizeof(target_copy));
        Ringbuf_Pop(&Target_Data_Queue, NULL);
        (void)bacnet_read_write_execute_local(&target_copy, NULL, NULL, NULL);
        count++;
    }
    Local_Write_Processing = false;

    return count;
}

/**
 * @brief Report whether a local write or drain is already running
 * @return true while callbacks may enqueue nested writes
 */
bool bacnet_read_write_local_processing(void)
{
    return Local_Write_Processing;
}

/**
 * @brief Determines if the BACnet ReadProperty queue is empty
 * @return true if the parameter queue is empty, and thus, idle
 */
bool bacnet_read_write_idle(void)
{
    return Ringbuf_Empty(&Target_Data_Queue);
}

/**
 * @brief Determines if the BACnet ReadProperty queue is full
 * @return true if the parameter queue is full, and thus, busy
 */
bool bacnet_read_write_busy(void)
{
    return Ringbuf_Full(&Target_Data_Queue);
}

/**
 * @brief Sets a Vendor ID filter on I-Am bindings to limit the address
 *  cache usage when we are only reading/writing to a specific vendor ID
 * @param vendor_id - vendor ID to filter, 0=no filter
 */
void bacnet_read_write_vendor_id_filter_set(uint16_t vendor_id)
{
    Target_Vendor_ID = vendor_id;
}

/**
 * @brief Gets a Vendor ID filter on I-Am bindings to limit the address
 *  cache usage when we are only reading/writing to a specific vendor ID
 * @return vendor_id - vendor ID to filter, 0=no filter
 */
uint16_t bacnet_read_write_vendor_id_filter(void)
{
    return Target_Vendor_ID;
}

/**
 * @brief Initializes the local write queue without client network handlers
 */
void bacnet_read_write_queue_init(void)
{
    Ringbuf_Initialize(
        &Target_Data_Queue, Target_Data_Buffer, sizeof(Target_Data_Buffer),
        TARGET_DATA_QUEUE_SIZE,
        sizeof(Target_Data_Buffer) / sizeof(Target_Data_Buffer[0]));
}

/**
 * @brief Initializes the ReadProperty module
 */
void bacnet_read_write_init(void)
{
    bacnet_read_write_queue_init();
    /* handle i-am to support binding to other devices */
    apdu_set_unconfirmed_handler(SERVICE_UNCONFIRMED_I_AM, My_I_Am_Bind);
    /* handle the data coming back from confirmed requests */
    apdu_set_confirmed_ack_handler(
        SERVICE_CONFIRMED_READ_PROPERTY, My_Read_Property_Ack_Handler);
    apdu_set_confirmed_ack_handler(
        SERVICE_CONFIRMED_READ_PROP_MULTIPLE,
        My_Read_Property_Multiple_Ack_Handler);
    /* handle the Simple ACK coming back */
    apdu_set_confirmed_simple_ack_handler(
        SERVICE_CONFIRMED_WRITE_PROPERTY, MyWritePropertySimpleAckHandler);
    /* handle any errors coming back */
    apdu_set_error_handler(SERVICE_CONFIRMED_READ_PROPERTY, MyErrorHandler);
    apdu_set_error_handler(SERVICE_CONFIRMED_WRITE_PROPERTY, MyErrorHandler);
    apdu_set_abort_handler(MyAbortHandler);
    apdu_set_reject_handler(MyRejectHandler);
    /* configure the address cache */
    address_init();
    /* start the cyclic 1 second timer for Address Cache */
    mstimer_set(&Cache_Timer, CACHE_CYCLE_SECONDS * 1000);
}
