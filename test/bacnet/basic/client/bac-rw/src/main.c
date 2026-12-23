/**
 * @file
 * @brief Unit test for bac-rw local drain and remote queue handling
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/abort.h>
#include <bacnet/bacdef.h>
#include <bacnet/bacenum.h>
#include <bacnet/iam.h>
#include <bacnet/reject.h>
#include <bacnet/rp.h>
#include <bacnet/rpm.h>
#include <bacnet/wp.h>
#include <bacnet/basic/binding/address.h>
#include <bacnet/basic/client/bac-rw.h>
#include <bacnet/basic/service/h_apdu.h>
#include <bacnet/basic/service/s_rp.h>
#include <bacnet/basic/service/s_rpm.h>
#include <bacnet/basic/service/s_whois.h>
#include <bacnet/basic/service/s_wp.h>
#include <bacnet/basic/sys/mstimer.h>
#include <bacnet/basic/tsm/tsm.h>
#include <string.h>

static unsigned Local_Write_Count;
static uint32_t Local_Write_Object_Instance;
static unsigned long Fake_Milliseconds;

unsigned long mstimer_now(void)
{
    return Fake_Milliseconds;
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
    uint32_t device_id, uint32_t *max_apdu, BACNET_ADDRESS *src)
{
    (void)device_id;
    (void)max_apdu;
    (void)src;
    return false;
}

void address_add_binding(
    uint32_t device_id, uint32_t max_apdu, const BACNET_ADDRESS *src)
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

static bool Local_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    Local_Write_Count++;
    if (wp_data) {
        Local_Write_Object_Instance = wp_data->object_instance;
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_SUCCESS;
    }

    return true;
}

/**
 * @brief Drain executes local writes and leaves a remote write queued
 */
static void test_BacRW_Drain_Leaves_Remote_Write(void)
{
    uint8_t application_data[8] = { 0 };
    int application_data_len = 0;
    unsigned drained = 0;
    bool status = false;

    Local_Write_Count = 0;
    Local_Write_Object_Instance = 0;
    bacnet_read_write_init();
    bacnet_read_write_local_write_callback_set(Local_Write_Property);

    status = bacnet_write_property_real_queue(
        200, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, 1.0f,
        BACNET_MAX_PRIORITY, BACNET_ARRAY_ALL);
    zassert_true(status, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    drained = bacnet_read_write_drain_local();
    zassert_equal(drained, 0, NULL);
    zassert_equal(Local_Write_Count, 0, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    application_data_len = encode_application_real(application_data, 2.0f);
    zassert_true(application_data_len > 0, NULL);
    status = bacnet_write_property_encoded_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 2, PROP_PRESENT_VALUE,
        application_data, (uint16_t)application_data_len, BACNET_MAX_PRIORITY,
        BACNET_ARRAY_ALL, NULL, NULL);
    zassert_true(status, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 2, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    drained = bacnet_read_write_drain_local();
    zassert_equal(drained, 0, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    bacnet_read_write_local_write_callback_set(NULL);
}

/**
 * @}
 */

void test_main(void)
{
    ztest_test_suite(
        bac_rw_tests, ztest_unit_test(test_BacRW_Drain_Leaves_Remote_Write));

    ztest_run_test_suite(bac_rw_tests);
}
