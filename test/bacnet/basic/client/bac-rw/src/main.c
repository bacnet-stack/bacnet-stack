/**
 * @file
 * @brief Unit test for bac-rw local drain and remote queue handling
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/abort.h>
#include <bacnet/bacdef.h>
#include <bacnet/bacdcode.h>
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
static bool Local_Write_Fail;
static BACNET_ERROR_CLASS Local_Write_Error_Class;
static BACNET_ERROR_CODE Local_Write_Error_Code;
static bool Bind_Remote;
static BACNET_ADDRESS Remote_Address;
static bool Invoke_Free;
static error_function Write_Error_Handler;
static unsigned Error_Callback_Count;
static BACNET_ERROR_CODE Error_Callback_Code;
static unsigned Result_Callback_Count;
static bool Nested_Write_Done;
static bool Guard_From_Error_Callback;
static unsigned Guard_Task_Reentry_Count;
#ifdef BAC_ROUTING
static uint16_t Routed_Index;
#endif

unsigned long mstimer_now(void)
{
    return Fake_Milliseconds;
}

uint32_t Device_Object_Instance_Number(void)
{
#ifdef BAC_ROUTING
    return 100U + Routed_Index;
#else
    return 100;
#endif
}

#ifdef BAC_ROUTING
uint16_t Routed_Device_Object_Index(void)
{
    return Routed_Index;
}

bool Set_Routed_Device_Object_Index(uint16_t index)
{
    Routed_Index = index;
    return true;
}
#endif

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
    if (service_choice == SERVICE_CONFIRMED_WRITE_PROPERTY) {
        Write_Error_Handler = pFunction;
    }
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
    if (!Bind_Remote) {
        return false;
    }
    if (max_apdu) {
        *max_apdu = 480;
    }
    if (src) {
        *src = Remote_Address;
    }

    return true;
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
    return Invoke_Free;
}

bool tsm_invoke_id_failed(uint8_t invokeID)
{
    (void)invokeID;
    return false;
}

void tsm_free_invoke_id(uint8_t invokeID)
{
    (void)invokeID;
    Invoke_Free = true;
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
    Invoke_Free = false;

    return 1;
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
        if (Local_Write_Fail) {
            wp_data->error_class = Local_Write_Error_Class;
            wp_data->error_code = Local_Write_Error_Code;
            return false;
        }
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_SUCCESS;
    }

    return true;
}

static void test_value_callback(
    uint32_t device_instance,
    BACNET_READ_PROPERTY_DATA *rp_data,
    BACNET_APPLICATION_DATA_VALUE *value)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool executed = false;

    (void)device_instance;
    (void)value;
    Error_Callback_Count++;
    if (rp_data) {
        Error_Callback_Code = rp_data->error_code;
    }
    if (Guard_From_Error_Callback) {
        len = encode_application_real(application_data, 5.0f);
        (void)bacnet_write_property_encoded_queue(
            BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 5, PROP_PRESENT_VALUE,
            application_data, (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed,
            NULL, NULL);
        Guard_Task_Reentry_Count++;
        bacnet_read_write_task();
    }
}

static void test_result_callback(
    uint32_t device_instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool executed = false;
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_PROPERTY;
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;

    (void)device_instance;
    (void)status;
    (void)wp_data;
    Result_Callback_Count++;
    if (!Nested_Write_Done) {
        Nested_Write_Done = true;
        Local_Write_Fail = true;
        Local_Write_Error_Class = ERROR_CLASS_OBJECT;
        Local_Write_Error_Code = ERROR_CODE_UNKNOWN_OBJECT;
        len = encode_application_real(application_data, 2.0f);
        (void)bacnet_write_property_encoded_queue(
            BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 2, PROP_PRESENT_VALUE,
            application_data, (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed,
            &error_class, &error_code);
        Local_Write_Fail = false;
    }
}

static void bac_rw_test_reset(void)
{
    Local_Write_Count = 0;
    Local_Write_Object_Instance = 0;
    Local_Write_Fail = false;
    Local_Write_Error_Class = ERROR_CLASS_PROPERTY;
    Local_Write_Error_Code = ERROR_CODE_SUCCESS;
    Bind_Remote = false;
    Invoke_Free = true;
    Write_Error_Handler = NULL;
    Error_Callback_Count = 0;
    Error_Callback_Code = ERROR_CODE_SUCCESS;
    Result_Callback_Count = 0;
    Nested_Write_Done = false;
    Guard_From_Error_Callback = false;
    Guard_Task_Reentry_Count = 0;
#ifdef BAC_ROUTING
    Routed_Index = 0;
#endif
    memset(&Remote_Address, 0, sizeof(Remote_Address));
    Remote_Address.mac_len = 6;
    Remote_Address.mac[0] = 192;
    Remote_Address.mac[1] = 168;
    Remote_Address.mac[2] = 0;
    Remote_Address.mac[3] = 10;
    Remote_Address.mac[4] = 0xBA;
    Remote_Address.mac[5] = 0xC0;
    bacnet_read_write_init();
    bacnet_read_write_local_write_callback_set(Local_Write_Property);
    bacnet_read_write_value_callback_set(test_value_callback);
    bacnet_read_write_result_callback_set(NULL);
}

static void bac_rw_run_until_waiting(void)
{
    unsigned i;

    for (i = 0; i < 8; i++) {
        bacnet_read_write_task();
        if (!Invoke_Free) {
            break;
        }
    }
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
    bool executed = false;

    bac_rw_test_reset();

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
        BACNET_ARRAY_ALL, &executed, NULL, NULL);
    zassert_true(status, NULL);
    zassert_true(executed, NULL);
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
 * @brief Immediate local write must keep a pending remote error
 */
static void test_BacRW_Preserve_Remote_Error(void)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool status;
    bool executed = false;
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_PROPERTY;
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;

    bac_rw_test_reset();
    Bind_Remote = true;
    zassert_true(
        bacnet_write_property_real_queue(
            22, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, 1.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    bac_rw_run_until_waiting();
    zassert_not_null(Write_Error_Handler, NULL);
    Write_Error_Handler(
        &Remote_Address, 1, ERROR_CLASS_PROPERTY,
        ERROR_CODE_WRITE_ACCESS_DENIED);
    Invoke_Free = true;
    len = encode_application_real(application_data, 3.0f);
    status = bacnet_write_property_encoded_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 3, PROP_PRESENT_VALUE,
        application_data, (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed,
        &error_class, &error_code);
    zassert_true(status, NULL);
    zassert_true(executed, NULL);
    bacnet_read_write_task();
    zassert_equal(Error_Callback_Count, 1, NULL);
    zassert_equal(Error_Callback_Code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
}

/**
 * @brief Nested callbacks must not replace this request's result
 */
static void test_BacRW_Per_Request_Result(void)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool status;
    bool executed = false;
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_PROPERTY;
    BACNET_ERROR_CODE error_code = ERROR_CODE_SUCCESS;

    bac_rw_test_reset();
    bacnet_read_write_result_callback_set(test_result_callback);
    Local_Write_Fail = true;
    Local_Write_Error_Class = ERROR_CLASS_OBJECT;
    Local_Write_Error_Code = ERROR_CODE_BUSY;
    len = encode_application_real(application_data, 1.0f);
    status = bacnet_write_property_encoded_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE,
        application_data, (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed,
        &error_class, &error_code);
    zassert_false(status, NULL);
    zassert_true(executed, NULL);
    zassert_equal(error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(error_code, ERROR_CODE_BUSY, NULL);
}

/**
 * @brief Drain local writes after a remote transaction finishes
 */
static void test_BacRW_Drain_After_Finished(void)
{
    unsigned drained;

    bac_rw_test_reset();
    Bind_Remote = true;
    zassert_true(
        bacnet_write_property_real_queue(
            22, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, 1.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    bac_rw_run_until_waiting();
    Invoke_Free = true;
    bacnet_read_write_task();
    zassert_true(bacnet_read_write_idle(), NULL);
    zassert_true(
        bacnet_write_property_real_queue(
            BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 4, PROP_PRESENT_VALUE,
            4.0f, 16, BACNET_ARRAY_ALL),
        NULL);
    drained = bacnet_read_write_drain_local();
    zassert_equal(drained, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 4, NULL);
}

/**
 * @brief Error callback writes must leave the task guard in place
 */
static void test_BacRW_Task_Guard(void)
{
    bac_rw_test_reset();
    Bind_Remote = true;
    zassert_true(
        bacnet_write_property_real_queue(
            22, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, 1.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    bac_rw_run_until_waiting();
    zassert_not_null(Write_Error_Handler, NULL);
    Write_Error_Handler(
        &Remote_Address, 1, ERROR_CLASS_PROPERTY,
        ERROR_CODE_WRITE_ACCESS_DENIED);
    Invoke_Free = true;
    Guard_From_Error_Callback = true;
    bacnet_read_write_task();
    zassert_equal(Error_Callback_Count, 1, NULL);
    zassert_equal(Guard_Task_Reentry_Count, 1, NULL);
    zassert_true(bacnet_read_write_idle(), NULL);
    zassert_equal(Local_Write_Object_Instance, 5, NULL);
}

/**
 * @brief Immediate local writes leave unrelated queued writes for drain
 */
static void test_BacRW_Encoded_Write_Leaves_Queued_Local_Write(void)
{
    uint8_t application_data[8] = { 0 };
    int application_data_len = 0;
    unsigned drained = 0;
    bool status = false;
    bool executed = false;

    bac_rw_test_reset();

    status = bacnet_write_property_real_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 8, PROP_PRESENT_VALUE, 8.0f,
        BACNET_MAX_PRIORITY, BACNET_ARRAY_ALL);
    zassert_true(status, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    application_data_len = encode_application_real(application_data, 9.0f);
    zassert_true(application_data_len > 0, NULL);
    status = bacnet_write_property_encoded_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 9, PROP_PRESENT_VALUE,
        application_data, (uint16_t)application_data_len, BACNET_MAX_PRIORITY,
        BACNET_ARRAY_ALL, &executed, NULL, NULL);
    zassert_true(status, NULL);
    zassert_true(executed, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 9, NULL);
    zassert_false(bacnet_read_write_idle(), NULL);

    drained = bacnet_read_write_drain_local();
    zassert_equal(drained, 1, NULL);
    zassert_equal(Local_Write_Count, 2, NULL);
    zassert_equal(Local_Write_Object_Instance, 8, NULL);
    zassert_true(bacnet_read_write_idle(), NULL);
}

/**
 * @brief A local-marker write needs a local executor
 */
static void test_BacRW_Reject_Local_Without_Callback(void)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool status;
    bool executed = true;

    bac_rw_test_reset();
    bacnet_read_write_local_write_callback_set(NULL);
    len = encode_application_real(application_data, 1.0f);
    zassert_true(len > 0, NULL);
    status = bacnet_write_property_encoded_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE,
        application_data, (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed, NULL,
        NULL);
    zassert_false(status, NULL);
    zassert_false(executed, NULL);
    zassert_true(bacnet_read_write_idle(), NULL);
    zassert_equal(Local_Write_Count, 0, NULL);
}

static uint32_t Result_Callback_Device_Instance;

static void test_result_device_callback(
    uint32_t device_instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)status;
    (void)wp_data;
    Result_Callback_Device_Instance = device_instance;
}

/**
 * @brief The result callback reports the device that executed the write
 */
static void test_BacRW_Result_Callback_Device(void)
{
    uint8_t application_data[8] = { 0 };
    int len;
    bool executed = false;

    bac_rw_test_reset();
    Result_Callback_Device_Instance = 0;
    bacnet_read_write_result_callback_set(test_result_device_callback);
    len = encode_application_real(application_data, 1.0f);
    zassert_true(
        bacnet_write_property_encoded_queue(
            200, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, application_data,
            (uint16_t)len, 16, BACNET_ARRAY_ALL, &executed, NULL, NULL),
        NULL);
    zassert_true(executed, NULL);
    zassert_equal(
        Result_Callback_Device_Instance, Device_Object_Instance_Number(), NULL);
}

/**
 * @brief A signed write queues only when signed support is enabled
 */
static void test_BacRW_Signed_Queue(void)
{
    bool status = false;

    bac_rw_test_reset();
    status = bacnet_write_property_signed_queue(
        BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 8, PROP_PRESENT_VALUE, -12,
        16, BACNET_ARRAY_ALL);
#if BACNET_USE_SIGNED
    zassert_true(status, NULL);
    zassert_equal(bacnet_read_write_drain_local(), 1, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 8, NULL);
#else
    zassert_false(status, NULL);
    zassert_equal(Local_Write_Count, 0, NULL);
#endif
}

/**
 * @brief A local Abstract Syntax write can carry an empty list
 */
static void test_BacRW_Local_Empty_List(void)
{
    uint8_t application_data[1] = { 0 };

    bac_rw_test_reset();
    zassert_true(
        bacnet_write_property_abstract_syntax_queue(
            BACNET_MAX_INSTANCE, OBJECT_NOTIFICATION_CLASS, 6,
            PROP_RECIPIENT_LIST, application_data, 0, 16, BACNET_ARRAY_ALL),
        NULL);
    zassert_equal(bacnet_read_write_drain_local(), 1, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 6, NULL);
    /* a missing payload with a length is not an empty list */
    zassert_true(
        bacnet_write_property_abstract_syntax_queue(
            BACNET_MAX_INSTANCE, OBJECT_NOTIFICATION_CLASS, 6,
            PROP_RECIPIENT_LIST, NULL, 1, 16, BACNET_ARRAY_ALL),
        NULL);
    zassert_equal(bacnet_read_write_drain_local(), 1, NULL);
    zassert_equal(Local_Write_Count, 1, NULL);
}

/**
 * @brief A local-marker request must not report an earlier remote error
 */
static void test_BacRW_Stale_Remote_Error(void)
{
    unsigned i;

    bac_rw_test_reset();
    bacnet_read_write_local_write_callback_set(NULL);
    Bind_Remote = true;
    zassert_true(
        bacnet_write_property_real_queue(
            22, OBJECT_ANALOG_OUTPUT, 1, PROP_PRESENT_VALUE, 1.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    bac_rw_run_until_waiting();
    zassert_not_null(Write_Error_Handler, NULL);
    Write_Error_Handler(
        &Remote_Address, 1, ERROR_CLASS_PROPERTY,
        ERROR_CODE_WRITE_ACCESS_DENIED);
    Invoke_Free = true;
    bacnet_read_write_task();
    zassert_equal(Error_Callback_Count, 1, NULL);
    zassert_true(
        bacnet_write_property_real_queue(
            BACNET_MAX_INSTANCE, OBJECT_ANALOG_OUTPUT, 2, PROP_PRESENT_VALUE,
            2.0f, 16, BACNET_ARRAY_ALL),
        NULL);
    for (i = 0; (i < 8) && !bacnet_read_write_idle(); i++) {
        bacnet_read_write_task();
    }
    zassert_true(bacnet_read_write_idle(), NULL);
    zassert_equal(Error_Callback_Count, 1, NULL);
}

#ifdef BAC_ROUTING
static uint16_t Result_Callback_Routed_Index;

static void test_result_route_callback(
    uint32_t device_instance, bool status, BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)device_instance;
    (void)status;
    (void)wp_data;
    Result_Callback_Routed_Index = Routed_Device_Object_Index();
}

/**
 * @brief Result callback runs under the captured routed-device index
 */
static void test_BacRW_Result_Callback_Route(void)
{
    bac_rw_test_reset();
    Result_Callback_Routed_Index = 0;
    bacnet_read_write_result_callback_set(test_result_route_callback);
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    zassert_true(
        bacnet_write_property_real_queue(
            101, OBJECT_ANALOG_OUTPUT, 3, PROP_PRESENT_VALUE, 3.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
    bacnet_read_write_task();
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Result_Callback_Routed_Index, 1, NULL);
    zassert_equal(Routed_Device_Object_Index(), 0, NULL);
}

/**
 * @brief Locality uses the routed-device index captured at queue time
 */
static void test_BacRW_Routed_Locality(void)
{
    bac_rw_test_reset();
    zassert_true(Set_Routed_Device_Object_Index(1), NULL);
    zassert_true(
        bacnet_write_property_real_queue(
            101, OBJECT_ANALOG_OUTPUT, 7, PROP_PRESENT_VALUE, 7.0f, 16,
            BACNET_ARRAY_ALL),
        NULL);
    zassert_true(Set_Routed_Device_Object_Index(0), NULL);
    bacnet_read_write_task();
    bacnet_read_write_task();
    zassert_equal(Local_Write_Count, 1, NULL);
    zassert_equal(Local_Write_Object_Instance, 7, NULL);
    zassert_equal(Routed_Device_Object_Index(), 0, NULL);
}
#endif

/**
 * @}
 */

void test_main(void)
{
#ifdef BAC_ROUTING
    ztest_test_suite(
        bac_rw_tests, ztest_unit_test(test_BacRW_Drain_Leaves_Remote_Write),
        ztest_unit_test(test_BacRW_Preserve_Remote_Error),
        ztest_unit_test(test_BacRW_Per_Request_Result),
        ztest_unit_test(test_BacRW_Drain_After_Finished),
        ztest_unit_test(test_BacRW_Task_Guard),
        ztest_unit_test(test_BacRW_Encoded_Write_Leaves_Queued_Local_Write),
        ztest_unit_test(test_BacRW_Reject_Local_Without_Callback),
        ztest_unit_test(test_BacRW_Result_Callback_Device),
        ztest_unit_test(test_BacRW_Signed_Queue),
        ztest_unit_test(test_BacRW_Local_Empty_List),
        ztest_unit_test(test_BacRW_Stale_Remote_Error),
        ztest_unit_test(test_BacRW_Routed_Locality),
        ztest_unit_test(test_BacRW_Result_Callback_Route));
#else
    ztest_test_suite(
        bac_rw_tests, ztest_unit_test(test_BacRW_Drain_Leaves_Remote_Write),
        ztest_unit_test(test_BacRW_Preserve_Remote_Error),
        ztest_unit_test(test_BacRW_Per_Request_Result),
        ztest_unit_test(test_BacRW_Drain_After_Finished),
        ztest_unit_test(test_BacRW_Task_Guard),
        ztest_unit_test(test_BacRW_Encoded_Write_Leaves_Queued_Local_Write),
        ztest_unit_test(test_BacRW_Reject_Local_Without_Callback),
        ztest_unit_test(test_BacRW_Result_Callback_Device),
        ztest_unit_test(test_BacRW_Signed_Queue),
        ztest_unit_test(test_BacRW_Local_Empty_List),
        ztest_unit_test(test_BacRW_Stale_Remote_Error));
#endif
    ztest_run_test_suite(bac_rw_tests);
}
