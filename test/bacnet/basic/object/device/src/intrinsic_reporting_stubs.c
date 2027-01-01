/**
 * @file
 * @brief Intrinsic reporting stubs for the Device object test
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <bacnet/basic/object/nc.h>
#include <bacnet/basic/service/h_alarm_ack.h>
#include <bacnet/basic/service/h_get_alarm_sum.h>
#include <bacnet/basic/service/h_getevent.h>

void Notification_Class_Init(void)
{
}

uint32_t Notification_Class_Create(uint32_t object_instance)
{
    return object_instance;
}

bool Notification_Class_Delete(uint32_t object_instance)
{
    (void)object_instance;
    return false;
}

bool Notification_Class_Valid_Instance(uint32_t object_instance)
{
    (void)object_instance;
    return false;
}

unsigned Notification_Class_Count(void)
{
    return 0;
}

uint32_t Notification_Class_Index_To_Instance(unsigned index)
{
    return index;
}

bool Notification_Class_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    (void)object_instance;
    (void)object_name;
    return false;
}

int Notification_Class_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    (void)rpdata;
    return 0;
}

bool Notification_Class_Write_Property(BACNET_WRITE_PROPERTY_DATA *wpdata)
{
    (void)wpdata;
    return false;
}

void Notification_Class_Property_Lists(
    const int32_t **required,
    const int32_t **optional,
    const int32_t **proprietary)
{
    (void)required;
    (void)optional;
    (void)proprietary;
}

int Notification_Class_Add_List_Element(BACNET_LIST_ELEMENT_DATA *list_element)
{
    (void)list_element;
    return 0;
}

int Notification_Class_Remove_List_Element(
    BACNET_LIST_ELEMENT_DATA *list_element)
{
    (void)list_element;
    return 0;
}

void Notification_Class_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    static const int32_t property_list[] = { -1 };

    (void)object_instance;
    *properties = property_list;
}

void Notification_Class_common_reporting_function(
    BACNET_EVENT_NOTIFICATION_DATA *event_data)
{
    (void)event_data;
}

void Notification_Class_Get_Priorities(
    uint32_t object_instance, uint32_t *priorities)
{
    (void)object_instance;
    (void)priorities;
}

void handler_get_event_information_set(
    BACNET_OBJECT_TYPE object_type, get_event_info_function callback)
{
    (void)object_type;
    (void)callback;
}

void handler_alarm_ack_set(
    BACNET_OBJECT_TYPE object_type, alarm_ack_function callback)
{
    (void)object_type;
    (void)callback;
}

void handler_get_alarm_summary_set(
    BACNET_OBJECT_TYPE object_type, get_alarm_summary_function callback)
{
    (void)object_type;
    (void)callback;
}
