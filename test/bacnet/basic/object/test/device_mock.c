/**
 * @file
 * @brief mock Device object functions
 * @author Mikhail Antropov
 * @date July 2022
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <zephyr/ztest.h>
#include <bacnet/bactext.h>
#include <bacnet/basic/object/device.h>
#include <string.h>

bool Device_Valid_Object_Name(
    const BACNET_CHARACTER_STRING *object_name,
    BACNET_OBJECT_TYPE *object_type,
    uint32_t *object_instance)
{
    (void)object_name;
    (void)object_type;
    (void)object_instance;
    return true;
}

void Device_Inc_Database_Revision(void)
{
}

uint32_t Device_Object_Instance_Number(void)
{
    return 0;
}

bool Device_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    (void)wp_data;
    return false;
}

bool Bacnet_Read_Write_Local_Write_Executed;
BACNET_ERROR_CLASS Bacnet_Read_Write_Local_Error_Class = ERROR_CLASS_PROPERTY;
BACNET_ERROR_CODE Bacnet_Read_Write_Local_Error_Code = ERROR_CODE_SUCCESS;

bool bacnet_read_write_local_write_executed(void)
{
    return Bacnet_Read_Write_Local_Write_Executed;
}

void bacnet_read_write_local_write_result_get(
    BACNET_ERROR_CLASS *error_class, BACNET_ERROR_CODE *error_code)
{
    if (error_class) {
        *error_class = Bacnet_Read_Write_Local_Error_Class;
    }
    if (error_code) {
        *error_code = Bacnet_Read_Write_Local_Error_Code;
    }
}

static BACNET_DATE_TIME Mock_Current_DateTime;
static bool Mock_Current_DateTime_Valid;

/**
 * @brief Test hook: control the value returned by Device_getCurrentDateTime()
 * @param datetime - value to return, or NULL to restore the default no-op
 */
void Device_getCurrentDateTime_Value_Set(const BACNET_DATE_TIME *datetime)
{
    if (datetime) {
        Mock_Current_DateTime = *datetime;
        Mock_Current_DateTime_Valid = true;
    } else {
        Mock_Current_DateTime_Valid = false;
    }
}

void Device_getCurrentDateTime(BACNET_DATE_TIME *DateTime)
{
    if (!DateTime) {
        return;
    }
    if (Mock_Current_DateTime_Valid) {
        *DateTime = Mock_Current_DateTime;
    } else {
        /* deterministic default so callers never see an indeterminate
         * date/time before the test hook has been used */
        memset(DateTime, 0, sizeof(*DateTime));
    }
}

static read_property_function Mock_Read_Property;
static object_cov_function Mock_COV;
static object_cov_clear_function Mock_COV_Clear;
static object_value_list_function Mock_Value_List;

/**
 * @brief Test hook: route the Device COV functions to object functions
 * @param read_property - ReadProperty function, or NULL for the default
 * @param cov - COV function, or NULL for the default
 * @param cov_clear - COV clear function, or NULL for the default
 * @param value_list - value list function, or NULL for the default
 */
void Device_COV_Functions_Set(
    read_property_function read_property,
    object_cov_function cov,
    object_cov_clear_function cov_clear,
    object_value_list_function value_list)
{
    Mock_Read_Property = read_property;
    Mock_COV = cov;
    Mock_COV_Clear = cov_clear;
    Mock_Value_List = value_list;
}

int Device_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    if (Mock_Read_Property) {
        return Mock_Read_Property(rpdata);
    }
    return 0;
}

bool Device_Valid_Object_Id(
    BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    (void)object_type;
    (void)object_instance;
    return true;
}

bool Device_Value_List_Supported(BACNET_OBJECT_TYPE object_type)
{
    (void)object_type;
    return true;
}

bool Device_COV(BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    (void)object_type;
    if (Mock_COV) {
        return Mock_COV(object_instance);
    }
    return false;
}

void Device_COV_Clear(BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    (void)object_type;
    if (Mock_COV_Clear) {
        Mock_COV_Clear(object_instance);
    }
}

bool Device_Encode_Value_List(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_VALUE *value_list)
{
    (void)object_type;
    if (Mock_Value_List) {
        return Mock_Value_List(object_instance, value_list);
    }
    return true;
}

static uint16_t Current_Device_Index;
static uint16_t Num_Managed_Devices = 1;

uint16_t Routed_Device_Object_Index(void)
{
    return Current_Device_Index;
}

bool Set_Routed_Device_Object_Index(uint16_t index)
{
    if (index >= MAX_NUM_DEVICES) {
        return false;
    }
    Current_Device_Index = index;
    return true;
}

uint16_t Get_Num_Managed_Devices(void)
{
    return Num_Managed_Devices;
}

/**
 * @brief Test hook: set the value returned by Get_Num_Managed_Devices()
 * @param count - managed device count
 */
void Set_Num_Managed_Devices(uint16_t count)
{
    Num_Managed_Devices = count;
}
