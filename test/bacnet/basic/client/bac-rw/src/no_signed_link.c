/**
 * @file
 * @brief Link test for bac-rw when signed integer support is disabled
 * @copyright SPDX-License-Identifier: MIT
 */
#include <bacnet/abort.h>
#include <bacnet/bacapp.h>
#include <bacnet/bacdef.h>
#include <bacnet/bacenum.h>
#include <bacnet/iam.h>
#include <bacnet/reject.h>
#include <bacnet/rp.h>
#include <bacnet/rpm.h>
#include <bacnet/wp.h>
#include <bacnet/basic/binding/address.h>
#include <bacnet/basic/client/bac-rw.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/basic/service/h_apdu.h>
#include <bacnet/basic/service/s_rp.h>
#include <bacnet/basic/service/s_rpm.h>
#include <bacnet/basic/service/s_whois.h>
#include <bacnet/basic/service/s_wp.h>
#include <bacnet/basic/tsm/tsm.h>
#include <stddef.h>
#include <stdint.h>

unsigned long mstimer_now(void)
{
    return 0;
}

uint32_t Device_Object_Instance_Number(void)
{
    return 100;
}

uint16_t apdu_timeout(void)
{
    return 1000;
}

void apdu_set_unconfirmed_handler(
    BACNET_UNCONFIRMED_SERVICE service_choice, unconfirmed_function pFunction)
{
    (void)service_choice;
    (void)pFunction;
}

void apdu_set_confirmed_ack_handler(
    BACNET_CONFIRMED_SERVICE service_choice, confirmed_ack_function pFunction)
{
    (void)service_choice;
    (void)pFunction;
}

void apdu_set_confirmed_simple_ack_handler(
    BACNET_CONFIRMED_SERVICE service_choice,
    confirmed_simple_ack_function pFunction)
{
    (void)service_choice;
    (void)pFunction;
}

void apdu_set_error_handler(
    BACNET_CONFIRMED_SERVICE service_choice, error_function pFunction)
{
    (void)service_choice;
    (void)pFunction;
}

void apdu_set_abort_handler(abort_function pFunction)
{
    (void)pFunction;
}

void apdu_set_reject_handler(reject_function pFunction)
{
    (void)pFunction;
}

void address_init(void)
{
}

bool address_bind_request(
    uint32_t device_id, unsigned *max_apdu, BACNET_ADDRESS *src)
{
    (void)device_id;
    (void)max_apdu;
    (void)src;
    return false;
}

void address_add_binding(
    uint32_t device_id, unsigned max_apdu, const BACNET_ADDRESS *src)
{
    (void)device_id;
    (void)max_apdu;
    (void)src;
}

bool address_get_device_id(const BACNET_ADDRESS *src, uint32_t *device_id)
{
    (void)src;
    (void)device_id;
    return false;
}

void address_own_device_id_set(uint32_t own_id)
{
    (void)own_id;
}

void address_cache_timer(uint16_t uSeconds)
{
    (void)uSeconds;
}

bool tsm_invoke_id_free(uint8_t invokeID)
{
    (void)invokeID;
    return true;
}

bool tsm_invoke_id_failed(uint8_t invokeID)
{
    (void)invokeID;
    return false;
}

void tsm_free_invoke_id(uint8_t invokeID)
{
    (void)invokeID;
}

uint8_t Send_Write_Property_Request_Data(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    const uint8_t *application_data,
    int application_data_len,
    uint8_t priority,
    uint32_t array_index)
{
    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)application_data;
    (void)application_data_len;
    (void)priority;
    (void)array_index;
    return 0;
}

uint8_t Send_Read_Property_Request(
    uint32_t device_id,
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property,
    uint32_t array_index)
{
    (void)device_id;
    (void)object_type;
    (void)object_instance;
    (void)object_property;
    (void)array_index;
    return 0;
}

uint8_t Send_Read_Property_Multiple_Request(
    uint8_t *pdu,
    size_t max_pdu,
    uint32_t device_id,
    BACNET_READ_ACCESS_DATA *read_access_data)
{
    (void)pdu;
    (void)max_pdu;
    (void)device_id;
    (void)read_access_data;
    return 0;
}

void Send_WhoIs(int32_t low_limit, int32_t high_limit)
{
    (void)low_limit;
    (void)high_limit;
}

void bacapp_value_list_init(BACNET_APPLICATION_DATA_VALUE *value, size_t count)
{
    (void)value;
    (void)count;
}

int bacapp_decode_known_array_property(
    const uint8_t *apdu,
    int apdu_size,
    BACNET_APPLICATION_DATA_VALUE *value,
    BACNET_OBJECT_TYPE object_type,
    BACNET_PROPERTY_ID property,
    uint32_t array_index)
{
    (void)apdu;
    (void)apdu_size;
    (void)value;
    (void)object_type;
    (void)property;
    (void)array_index;
    return BACNET_STATUS_ERROR;
}

int main(void)
{
    bool status;

    bacnet_read_write_queue_init();
    status = bacnet_write_property_signed_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, -1,
        16, BACNET_ARRAY_ALL);
    if (status) {
        return 1;
    }

    return 0;
}
