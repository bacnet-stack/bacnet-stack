/**
 * @file
 * @brief Base "class" for handling all BACnet objects belonging
 * to a BACnet device, as well as Device-specific properties.
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2005
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacdcode.h"
#include "bacnet/bacapp.h"
#include "bacnet/datetime.h"
#include "bacnet/apdu.h"
#include "bacnet/wp.h" /* WriteProperty handling */
#include "bacnet/rp.h" /* ReadProperty handling */
#include "bacnet/dcc.h" /* DeviceCommunicationControl handling */
#include "bacnet/version.h"
#if defined(BACDL_MSTP)
#include "bacnet/datalink/dlmstp.h"
#endif
#include "bacnet/basic/services.h"
#include "bacnet/basic/binding/address.h"
/* include the device object */
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/object/acc.h"
#include "bacnet/basic/object/access_credential.h"
#include "bacnet/basic/object/access_door.h"
#include "bacnet/basic/object/access_point.h"
#include "bacnet/basic/object/access_rights.h"
#include "bacnet/basic/object/access_user.h"
#include "bacnet/basic/object/access_zone.h"
#include "bacnet/basic/object/ai.h"
#include "bacnet/basic/object/ao.h"
#include "bacnet/basic/object/av.h"
#include "bacnet/basic/object/alert_enrollment.h"
#include "bacnet/basic/object/averaging.h"
#include "bacnet/basic/object/auditlog.h"
#include "bacnet/basic/object/bi.h"
#include "bacnet/basic/object/bo.h"
#include "bacnet/basic/object/bv.h"
#include "bacnet/basic/object/calendar.h"
#include "bacnet/basic/object/command.h"
#include "bacnet/basic/object/credential_data_input.h"
#include "bacnet/basic/object/program.h"
#include "bacnet/basic/object/lc.h"
#include "bacnet/basic/object/lsp.h"
#include "bacnet/basic/object/lsz.h"
#include "bacnet/basic/object/ms-input.h"
#include "bacnet/basic/object/mso.h"
#include "bacnet/basic/object/msv.h"
#include "bacnet/basic/object/osv.h"
#include "bacnet/basic/object/piv.h"
#include "bacnet/basic/object/schedule.h"
#include "bacnet/basic/object/structured_view.h"
#include "bacnet/basic/object/trendlog.h"
#include "bacnet/basic/object/nc.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/object/bitstring_value.h"
#include "bacnet/basic/object/csv.h"
#include "bacnet/basic/object/iv.h"
#include "bacnet/basic/object/time_value.h"
#include "bacnet/basic/object/timer.h"
#include "bacnet/basic/object/loop.h"
#include "bacnet/basic/object/channel.h"
#include "bacnet/basic/object/program.h"
#include "bacnet/basic/object/lo.h"
#include "bacnet/basic/object/blo.h"
#include "bacnet/basic/object/netport.h"
#include "bacnet/basic/object/color_object.h"
#include "bacnet/basic/object/color_temperature.h"
/* for debug */
#include "bacnet/basic/sys/debug.h"
#include "bacnet/bactext.h"

#if DEBUG_ENABLED
#define LOG_FPRINTF debug_log_fprintf
#else
#define LOG_FPRINTF debug_log_fprintf_disabled
#endif

/* external prototypes */
extern int Routed_Device_Read_Property_Local(BACNET_READ_PROPERTY_DATA *rpdata);
extern bool
Routed_Device_Write_Property_Local(BACNET_WRITE_PROPERTY_DATA *wp_data);

/* may be overridden by outside table */
static object_functions_t *Object_Table;

static object_functions_t Default_Object_Table[] = {
    { OBJECT_DEVICE,
      NULL /* Init - don't init Device or it will recourse! */,
      Device_Count,
      Device_Index_To_Instance,
      Device_Valid_Object_Instance_Number,
      Device_Object_Name,
      Device_Read_Property_Local,
      Device_Write_Property_Local,
      Device_Property_Lists,
      DeviceGetRRInfo,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Device_Writable_Property_List },
#if (BACNET_PROTOCOL_REVISION >= 17)
    { OBJECT_NETWORK_PORT,
      Network_Port_Init,
      Network_Port_Count,
      Network_Port_Index_To_Instance,
      Network_Port_Valid_Instance,
      Network_Port_Object_Name,
      Network_Port_Read_Property,
      Network_Port_Write_Property,
      Network_Port_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Network_Port_Writable_Property_List },
    { OBJECT_TIMER,
      Timer_Init,
      Timer_Count,
      Timer_Index_To_Instance,
      Timer_Valid_Instance,
      Timer_Object_Name,
      Timer_Read_Property,
      Timer_Write_Property,
      Timer_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      Timer_Add_List_Element,
      Timer_Remove_List_Element,
      Timer_Create,
      Timer_Delete,
      Timer_Task,
      Timer_Writable_Property_List },
#endif
    { OBJECT_ANALOG_INPUT,
      Analog_Input_Init,
      Analog_Input_Count,
      Analog_Input_Index_To_Instance,
      Analog_Input_Valid_Instance,
      Analog_Input_Object_Name,
      Analog_Input_Read_Property,
      Analog_Input_Write_Property,
      Analog_Input_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Analog_Input_Encode_Value_List,
      Analog_Input_Change_Of_Value,
      Analog_Input_Change_Of_Value_Clear,
      Analog_Input_Intrinsic_Reporting,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Analog_Input_Create,
      Analog_Input_Delete,
      NULL /* Timer */,
      Analog_Input_Writable_Property_List },
    { OBJECT_ANALOG_OUTPUT,
      Analog_Output_Init,
      Analog_Output_Count,
      Analog_Output_Index_To_Instance,
      Analog_Output_Valid_Instance,
      Analog_Output_Object_Name,
      Analog_Output_Read_Property,
      Analog_Output_Write_Property,
      Analog_Output_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Analog_Output_Encode_Value_List,
      Analog_Output_Change_Of_Value,
      Analog_Output_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Analog_Output_Create,
      Analog_Output_Delete,
      NULL /* Timer */,
      Analog_Output_Writable_Property_List },
    { OBJECT_ANALOG_VALUE,
      Analog_Value_Init,
      Analog_Value_Count,
      Analog_Value_Index_To_Instance,
      Analog_Value_Valid_Instance,
      Analog_Value_Object_Name,
      Analog_Value_Read_Property,
      Analog_Value_Write_Property,
      Analog_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Analog_Value_Encode_Value_List,
      Analog_Value_Change_Of_Value,
      Analog_Value_Change_Of_Value_Clear,
      Analog_Value_Intrinsic_Reporting,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Analog_Value_Create,
      Analog_Value_Delete,
      NULL /* Timer */,
      Analog_Value_Writable_Property_List },
    { OBJECT_AVERAGING,
      Averaging_Init,
      Averaging_Count,
      Averaging_Index_To_Instance,
      Averaging_Valid_Instance,
      Averaging_Object_Name,
      Averaging_Read_Property,
      Averaging_Write_Property,
      Averaging_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Averaging_Create,
      Averaging_Delete,
      Averaging_Timer,
      Averaging_Writable_Property_List },
    { OBJECT_BINARY_INPUT,
      Binary_Input_Init,
      Binary_Input_Count,
      Binary_Input_Index_To_Instance,
      Binary_Input_Valid_Instance,
      Binary_Input_Object_Name,
      Binary_Input_Read_Property,
      Binary_Input_Write_Property,
      Binary_Input_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Binary_Input_Encode_Value_List,
      Binary_Input_Change_Of_Value,
      Binary_Input_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Binary_Input_Create,
      Binary_Input_Delete,
      NULL /* Timer */,
      Binary_Input_Writable_Property_List },
    { OBJECT_BINARY_OUTPUT,
      Binary_Output_Init,
      Binary_Output_Count,
      Binary_Output_Index_To_Instance,
      Binary_Output_Valid_Instance,
      Binary_Output_Object_Name,
      Binary_Output_Read_Property,
      Binary_Output_Write_Property,
      Binary_Output_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Binary_Output_Encode_Value_List,
      Binary_Output_Change_Of_Value,
      Binary_Output_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Binary_Output_Create,
      Binary_Output_Delete,
      NULL /* Timer */,
      Binary_Output_Writable_Property_List },
    { OBJECT_BINARY_VALUE,
      Binary_Value_Init,
      Binary_Value_Count,
      Binary_Value_Index_To_Instance,
      Binary_Value_Valid_Instance,
      Binary_Value_Object_Name,
      Binary_Value_Read_Property,
      Binary_Value_Write_Property,
      Binary_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Binary_Value_Encode_Value_List,
      Binary_Value_Change_Of_Value,
      Binary_Value_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Binary_Value_Create,
      Binary_Value_Delete,
      NULL /* Timer */,
      Binary_Value_Writable_Property_List },
    { OBJECT_CALENDAR,
      Calendar_Init,
      Calendar_Count,
      Calendar_Index_To_Instance,
      Calendar_Valid_Instance,
      Calendar_Object_Name,
      Calendar_Read_Property,
      Calendar_Write_Property,
      Calendar_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Calendar_Create,
      Calendar_Delete,
      NULL /* Timer */,
      Calendar_Writable_Property_List },
#if (BACNET_PROTOCOL_REVISION >= 10)
    { OBJECT_BITSTRING_VALUE,
      BitString_Value_Init,
      BitString_Value_Count,
      BitString_Value_Index_To_Instance,
      BitString_Value_Valid_Instance,
      BitString_Value_Object_Name,
      BitString_Value_Read_Property,
      BitString_Value_Write_Property,
      BitString_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      BitString_Value_Encode_Value_List,
      BitString_Value_Change_Of_Value,
      BitString_Value_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      BitString_Value_Create,
      BitString_Value_Delete,
      NULL /* Timer */,
      BitString_Value_Writable_Property_List },
    { OBJECT_CHARACTERSTRING_VALUE,
      CharacterString_Value_Init,
      CharacterString_Value_Count,
      CharacterString_Value_Index_To_Instance,
      CharacterString_Value_Valid_Instance,
      CharacterString_Value_Object_Name,
      CharacterString_Value_Read_Property,
      CharacterString_Value_Write_Property,
      CharacterString_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      CharacterString_Value_Encode_Value_List,
      CharacterString_Value_Change_Of_Value,
      CharacterString_Value_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      CharacterString_Value_Create,
      CharacterString_Value_Delete,
      NULL /* Timer */,
      CharacterString_Value_Writable_Property_List },
    { OBJECT_OCTETSTRING_VALUE,
      OctetString_Value_Init,
      OctetString_Value_Count,
      OctetString_Value_Index_To_Instance,
      OctetString_Value_Valid_Instance,
      OctetString_Value_Object_Name,
      OctetString_Value_Read_Property,
      OctetString_Value_Write_Property,
      OctetString_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      OctetString_Value_Create,
      OctetString_Value_Delete,
      NULL /* Timer */,
      OctetString_Value_Writable_Property_List },
    { OBJECT_POSITIVE_INTEGER_VALUE,
      PositiveInteger_Value_Init,
      PositiveInteger_Value_Count,
      PositiveInteger_Value_Index_To_Instance,
      PositiveInteger_Value_Valid_Instance,
      PositiveInteger_Value_Object_Name,
      PositiveInteger_Value_Read_Property,
      PositiveInteger_Value_Write_Property,
      PositiveInteger_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      PositiveInteger_Value_Create,
      PositiveInteger_Value_Delete,
      NULL /* Timer */,
      PositiveInteger_Value_Writable_Property_List },
    { OBJECT_TIME_VALUE,
      Time_Value_Init,
      Time_Value_Count,
      Time_Value_Index_To_Instance,
      Time_Value_Valid_Instance,
      Time_Value_Object_Name,
      Time_Value_Read_Property,
      Time_Value_Write_Property,
      Time_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Time_Value_Create,
      Time_Value_Delete,
      NULL /* Timer */,
      Time_Value_Writable_Property_List },
    { OBJECT_INTEGER_VALUE,
      Integer_Value_Init,
      Integer_Value_Count,
      Integer_Value_Index_To_Instance,
      Integer_Value_Valid_Instance,
      Integer_Value_Object_Name,
      Integer_Value_Read_Property,
      Integer_Value_Write_Property,
      Integer_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Integer_Value_Create,
      Integer_Value_Delete,
      NULL /* Timer */,
      Integer_Value_Writable_Property_List },
#endif
    { OBJECT_COMMAND,
      Command_Init,
      Command_Count,
      Command_Index_To_Instance,
      Command_Valid_Instance,
      Command_Object_Name,
      Command_Read_Property,
      Command_Write_Property,
      Command_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Command_Create,
      Command_Delete,
      Command_Timer,
      Command_Writable_Property_List },
#if defined(INTRINSIC_REPORTING)
    { OBJECT_NOTIFICATION_CLASS,
      Notification_Class_Init,
      Notification_Class_Count,
      Notification_Class_Index_To_Instance,
      Notification_Class_Valid_Instance,
      Notification_Class_Object_Name,
      Notification_Class_Read_Property,
      Notification_Class_Write_Property,
      Notification_Class_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      Notification_Class_Add_List_Element,
      Notification_Class_Remove_List_Element,
      Notification_Class_Create,
      Notification_Class_Delete,
      NULL /* Timer */,
      Notification_Class_Writable_Property_List },
#endif
    { OBJECT_LIFE_SAFETY_POINT,
      Life_Safety_Point_Init,
      Life_Safety_Point_Count,
      Life_Safety_Point_Index_To_Instance,
      Life_Safety_Point_Valid_Instance,
      Life_Safety_Point_Object_Name,
      Life_Safety_Point_Read_Property,
      Life_Safety_Point_Write_Property,
      Life_Safety_Point_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Life_Safety_Point_Create,
      Life_Safety_Point_Delete,
      NULL /* Timer */,
      Life_Safety_Point_Writable_Property_List },
    { OBJECT_LIFE_SAFETY_ZONE,
      Life_Safety_Zone_Init,
      Life_Safety_Zone_Count,
      Life_Safety_Zone_Index_To_Instance,
      Life_Safety_Zone_Valid_Instance,
      Life_Safety_Zone_Object_Name,
      Life_Safety_Zone_Read_Property,
      Life_Safety_Zone_Write_Property,
      Life_Safety_Zone_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Life_Safety_Zone_Create,
      Life_Safety_Zone_Delete,
      NULL /* Timer */,
      Life_Safety_Zone_Writable_Property_List },
    { OBJECT_LOAD_CONTROL,
      Load_Control_Init,
      Load_Control_Count,
      Load_Control_Index_To_Instance,
      Load_Control_Valid_Instance,
      Load_Control_Object_Name,
      Load_Control_Read_Property,
      Load_Control_Write_Property,
      Load_Control_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Load_Control_Create,
      Load_Control_Delete,
      Load_Control_Timer,
      Load_Control_Writable_Property_List },
    { OBJECT_MULTI_STATE_INPUT,
      Multistate_Input_Init,
      Multistate_Input_Count,
      Multistate_Input_Index_To_Instance,
      Multistate_Input_Valid_Instance,
      Multistate_Input_Object_Name,
      Multistate_Input_Read_Property,
      Multistate_Input_Write_Property,
      Multistate_Input_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Multistate_Input_Encode_Value_List,
      Multistate_Input_Change_Of_Value,
      Multistate_Input_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Multistate_Input_Create,
      Multistate_Input_Delete,
      NULL /* Timer */,
      Multistate_Input_Writable_Property_List },
    { OBJECT_MULTI_STATE_OUTPUT,
      Multistate_Output_Init,
      Multistate_Output_Count,
      Multistate_Output_Index_To_Instance,
      Multistate_Output_Valid_Instance,
      Multistate_Output_Object_Name,
      Multistate_Output_Read_Property,
      Multistate_Output_Write_Property,
      Multistate_Output_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Multistate_Output_Encode_Value_List,
      Multistate_Output_Change_Of_Value,
      Multistate_Output_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Multistate_Output_Create,
      Multistate_Output_Delete,
      NULL /* Timer */,
      Multistate_Output_Writable_Property_List },
    { OBJECT_MULTI_STATE_VALUE,
      Multistate_Value_Init,
      Multistate_Value_Count,
      Multistate_Value_Index_To_Instance,
      Multistate_Value_Valid_Instance,
      Multistate_Value_Object_Name,
      Multistate_Value_Read_Property,
      Multistate_Value_Write_Property,
      Multistate_Value_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Multistate_Value_Encode_Value_List,
      Multistate_Value_Change_Of_Value,
      Multistate_Value_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Multistate_Value_Create,
      Multistate_Value_Delete,
      NULL /* Timer */,
      Multistate_Value_Writable_Property_List },
    { OBJECT_TRENDLOG,
      Trend_Log_Init,
      Trend_Log_Count,
      Trend_Log_Index_To_Instance,
      Trend_Log_Valid_Instance,
      Trend_Log_Object_Name,
      Trend_Log_Read_Property,
      Trend_Log_Write_Property,
      Trend_Log_Property_Lists,
      TrendLogGetRRInfo,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Trend_Log_Writable_Property_List },
#if (BACNET_PROTOCOL_REVISION >= 14)
    { OBJECT_LIGHTING_OUTPUT,
      Lighting_Output_Init,
      Lighting_Output_Count,
      Lighting_Output_Index_To_Instance,
      Lighting_Output_Valid_Instance,
      Lighting_Output_Object_Name,
      Lighting_Output_Read_Property,
      Lighting_Output_Write_Property,
      Lighting_Output_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Lighting_Output_Create,
      Lighting_Output_Delete,
      Lighting_Output_Timer,
      Lighting_Output_Writable_Property_List },
    { OBJECT_CHANNEL,
      Channel_Init,
      Channel_Count,
      Channel_Index_To_Instance,
      Channel_Valid_Instance,
      Channel_Object_Name,
      Channel_Read_Property,
      Channel_Write_Property,
      Channel_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Channel_Create,
      Channel_Delete,
      NULL /* Timer */,
      Channel_Writable_Property_List },
#endif
#if (BACNET_PROTOCOL_REVISION >= 16)
    { OBJECT_BINARY_LIGHTING_OUTPUT,
      Binary_Lighting_Output_Init,
      Binary_Lighting_Output_Count,
      Binary_Lighting_Output_Index_To_Instance,
      Binary_Lighting_Output_Valid_Instance,
      Binary_Lighting_Output_Object_Name,
      Binary_Lighting_Output_Read_Property,
      Binary_Lighting_Output_Write_Property,
      Binary_Lighting_Output_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Binary_Lighting_Output_Create,
      Binary_Lighting_Output_Delete,
      Binary_Lighting_Output_Timer,
      Binary_Lighting_Output_Writable_Property_List },
#endif
#if (BACNET_PROTOCOL_REVISION >= 24)
    { OBJECT_COLOR,
      Color_Init,
      Color_Count,
      Color_Index_To_Instance,
      Color_Valid_Instance,
      Color_Object_Name,
      Color_Read_Property,
      Color_Write_Property,
      Color_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Color_Create,
      Color_Delete,
      Color_Timer,
      Color_Writable_Property_List },
    { OBJECT_COLOR_TEMPERATURE,
      Color_Temperature_Init,
      Color_Temperature_Count,
      Color_Temperature_Index_To_Instance,
      Color_Temperature_Valid_Instance,
      Color_Temperature_Object_Name,
      Color_Temperature_Read_Property,
      Color_Temperature_Write_Property,
      Color_Temperature_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Color_Temperature_Create,
      Color_Temperature_Delete,
      Color_Temperature_Timer,
      Color_Temperature_Writable_Property_List },
#endif
    { OBJECT_FILE,
      bacfile_init,
      bacfile_count,
      bacfile_index_to_instance,
      bacfile_valid_instance,
      bacfile_object_name,
      bacfile_read_property,
      bacfile_write_property,
      BACfile_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      bacfile_create,
      bacfile_delete,
      NULL /* Timer */,
      BACfile_Writable_Property_List },
    { OBJECT_SCHEDULE,
      Schedule_Init,
      Schedule_Count,
      Schedule_Index_To_Instance,
      Schedule_Valid_Instance,
      Schedule_Object_Name,
      Schedule_Read_Property,
      Schedule_Write_Property,
      Schedule_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      Schedule_Add_List_Element,
      Schedule_Remove_List_Element,
      Schedule_Create,
      Schedule_Delete,
      Schedule_Timer /* Timer */,
      Schedule_Writable_Property_List },
    { OBJECT_STRUCTURED_VIEW,
      Structured_View_Init,
      Structured_View_Count,
      Structured_View_Index_To_Instance,
      Structured_View_Valid_Instance,
      Structured_View_Object_Name,
      Structured_View_Read_Property,
      Structured_View_Write_Property,
      Structured_View_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Structured_View_Create,
      Structured_View_Delete,
      NULL /* Timer */,
      Structured_View_Writable_Property_List },
    { OBJECT_ACCUMULATOR,
      Accumulator_Init,
      Accumulator_Count,
      Accumulator_Index_To_Instance,
      Accumulator_Valid_Instance,
      Accumulator_Object_Name,
      Accumulator_Read_Property,
      Accumulator_Write_Property,
      Accumulator_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      Accumulator_Encode_Value_List,
      Accumulator_Change_Of_Value,
      Accumulator_Change_Of_Value_Clear,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Accumulator_Writable_Property_List },
    { OBJECT_LOOP,
      Loop_Init,
      Loop_Count,
      Loop_Index_To_Instance,
      Loop_Valid_Instance,
      Loop_Object_Name,
      Loop_Read_Property,
      Loop_Write_Property,
      Loop_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Loop_Create,
      Loop_Delete,
      Loop_Timer,
      Loop_Writable_Property_List },
    { OBJECT_PROGRAM,
      Program_Init,
      Program_Count,
      Program_Index_To_Instance,
      Program_Valid_Instance,
      Program_Object_Name,
      Program_Read_Property,
      Program_Write_Property,
      Program_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Program_Create,
      Program_Delete,
      Program_Timer,
      Program_Writable_Property_List },
#if (BACNET_PROTOCOL_REVISION >= 9)
    { OBJECT_ACCESS_CREDENTIAL,
      Access_Credential_Init,
      Access_Credential_Count,
      Access_Credential_Index_To_Instance,
      Access_Credential_Valid_Instance,
      Access_Credential_Object_Name,
      Access_Credential_Read_Property,
      Access_Credential_Write_Property,
      Access_Credential_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_Credential_Writable_Property_List },
    { OBJECT_ACCESS_DOOR,
      Access_Door_Init,
      Access_Door_Count,
      Access_Door_Index_To_Instance,
      Access_Door_Valid_Instance,
      Access_Door_Object_Name,
      Access_Door_Read_Property,
      Access_Door_Write_Property,
      Access_Door_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_Door_Writable_Property_List },
    { OBJECT_ACCESS_POINT,
      Access_Point_Init,
      Access_Point_Count,
      Access_Point_Index_To_Instance,
      Access_Point_Valid_Instance,
      Access_Point_Object_Name,
      Access_Point_Read_Property,
      Access_Point_Write_Property,
      Access_Point_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_Point_Writable_Property_List },
    { OBJECT_ACCESS_RIGHTS,
      Access_Rights_Init,
      Access_Rights_Count,
      Access_Rights_Index_To_Instance,
      Access_Rights_Valid_Instance,
      Access_Rights_Object_Name,
      Access_Rights_Read_Property,
      Access_Rights_Write_Property,
      Access_Rights_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_Rights_Writable_Property_List },
    { OBJECT_ACCESS_USER,
      Access_User_Init,
      Access_User_Count,
      Access_User_Index_To_Instance,
      Access_User_Valid_Instance,
      Access_User_Object_Name,
      Access_User_Read_Property,
      Access_User_Write_Property,
      Access_User_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_User_Writable_Property_List },
    { OBJECT_ACCESS_ZONE,
      Access_Zone_Init,
      Access_Zone_Count,
      Access_Zone_Index_To_Instance,
      Access_Zone_Valid_Instance,
      Access_Zone_Object_Name,
      Access_Zone_Read_Property,
      Access_Zone_Write_Property,
      Access_Zone_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Access_Zone_Writable_Property_List },
    { OBJECT_CREDENTIAL_DATA_INPUT,
      Credential_Data_Input_Init,
      Credential_Data_Input_Count,
      Credential_Data_Input_Index_To_Instance,
      Credential_Data_Input_Valid_Instance,
      Credential_Data_Input_Object_Name,
      Credential_Data_Input_Read_Property,
      Credential_Data_Input_Write_Property,
      Credential_Data_Input_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      Credential_Data_Input_Writable_Property_List },
#endif
#if (BACNET_PROTOCOL_REVISION >= 20)
    { OBJECT_AUDIT_LOG,
      Audit_Log_Init,
      Audit_Log_Count,
      Audit_Log_Index_To_Instance,
      Audit_Log_Valid_Instance,
      Audit_Log_Object_Name,
      Audit_Log_Read_Property,
      Audit_Log_Write_Property,
      Audit_Log_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Audit_Log_Create,
      Audit_Log_Delete,
      NULL /* Timer */,
      Audit_Log_Writable_Property_List },
#endif
#if BACNET_EVENT_EXTENDED_ENABLED && defined(INTRINSIC_REPORTING)
    { OBJECT_ALERT_ENROLLMENT,
      Alert_Enrollment_Init,
      Alert_Enrollment_Count,
      Alert_Enrollment_Index_To_Instance,
      Alert_Enrollment_Valid_Instance,
      Alert_Enrollment_Object_Name,
      Alert_Enrollment_Read_Property,
      Alert_Enrollment_Write_Property,
      Alert_Enrollment_Property_Lists,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      Alert_Enrollment_Intrinsic_Reporting,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      Alert_Enrollment_Create,
      Alert_Enrollment_Delete,
      NULL /* Timer */,
      Alert_Enrollment_Writable_Property_List },
#endif
    { /** @note The array of object functions must be terminated
       *  with an entry with an Object_Type of MAX_BACNET_OBJECT_TYPE
       *  or greater, which will signal the end of the array.
       */
      MAX_BACNET_OBJECT_TYPE,
      NULL /* Init */,
      NULL /* Count */,
      NULL /* Index_To_Instance */,
      NULL /* Valid_Instance */,
      NULL /* Object_Name */,
      NULL /* Read_Property */,
      NULL /* Write_Property */,
      NULL /* Property_Lists */,
      NULL /* ReadRangeInfo */,
      NULL /* Iterator */,
      NULL /* Value_Lists */,
      NULL /* COV */,
      NULL /* COV Clear */,
      NULL /* Intrinsic Reporting */,
      NULL /* Add_List_Element */,
      NULL /* Remove_List_Element */,
      NULL /* Create */,
      NULL /* Delete */,
      NULL /* Timer */,
      NULL /* Writable_Property_List */ }
};

/* Proprietary property callback functions to enable proprietary
   properties while reusing the basic objects as-is. */
static property_list_function Property_List_Proprietary_Callback;
static write_property_function Write_Property_Proprietary_Callback;
static read_property_function Read_Property_Proprietary_Callback;

/**
 * @brief Sets a callback used when the object supports proprietary properties.
 * @param cb - callback used to provide proprietary properties service handling.
 */
void Device_Property_List_Proprietary_Callback_Set(property_list_function cb)
{
    Property_List_Proprietary_Callback = cb;
}

/**
 * @brief Sets a callback used when the object supports proprietary properties.
 * @param cb - callback used to provide proprietary properties service handling.
 */
void Device_Read_Property_Proprietary_Callback_Set(read_property_function cb)
{
    Read_Property_Proprietary_Callback = cb;
}

/**
 * @brief Sets a callback used when the object supports proprietary properties.
 * @param cb - callback used to provide proprietary properties service handling.
 */
void Device_Write_Property_Proprietary_Callback_Set(write_property_function cb)
{
    Write_Property_Proprietary_Callback = cb;
}

/**
 * @brief Checks if the given property is a member of the proprietary property
 *  list for the given object type and instance.
 * @param object_type - the type of the object.
 * @param object_instance - the instance number of the object.
 * @param object_property - the property to check for membership in the
 *  proprietary property list.
 * @return true if the property is a member of the proprietary property list,
 *  false otherwise.
 */
static bool Device_Property_Proprietary_Member(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property)
{
    bool status = false;
    const int32_t *proprietary_property_list = NULL;

    if (Property_List_Proprietary_Callback) {
        status = Property_List_Proprietary_Callback(
            object_type, object_instance, &proprietary_property_list);
    }
    if (status) {
        status =
            property_list_member(proprietary_property_list, object_property);
    }

    return status;
}

/** Glue function to let the Device object, when called by a handler,
 * lookup which Object type needs to be invoked.
 * @ingroup ObjHelpers
 * @param Object_Type [in] The type of BACnet Object the handler wants to
 * access.
 * @return Pointer to the group of object helper functions that implement this
 *         type of Object.
 */
struct object_functions *
Device_Object_Functions_Find(BACNET_OBJECT_TYPE Object_Type)
{
    struct object_functions *pObject = NULL;

    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        /* handle each object type */
        if (pObject->Object_Type == Object_Type) {
            return (pObject);
        }
        pObject++;
    }

    return (NULL);
}

/**
 * @brief Get the number of object functions elements in the Device object list.
 * @return The count of object functions elements.
 */
unsigned Device_Object_Functions_Count(void)
{
    struct object_functions *pObject = NULL;
    unsigned count = 0;

    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        /* handle each object type */
        pObject++;
        count++;
    }

    return (count);
}

/**
 * @brief Gets an object functions element from the Device object list
 *  using its index in the list.
 * @param  index - index of the object functions element in the list
 * @return object functions element found in the list, or NULL if not found
 */
struct object_functions *Device_Object_Functions_Index(unsigned index)
{
    struct object_functions *pObject = NULL;
    unsigned count = 0;

    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        /* handle each object type */
        if (count == index) {
            return (pObject);
        }
        pObject++;
        count++;
    }

    return (NULL);
}

/**
 * @brief Add an object functions element to the Device object list
 *  functions table using its object type as the key.
 * @param element [in] structure containing the object functions for a
 *  BACnet object type. Each Child Object must provide some implementation
 *  of each of these functions in order to properly support the default
 *  handlers.
 * @return true if the element was added; false otherwise.
 */
bool Device_Object_Functions_Add(object_functions_t *element)
{
    (void)element;
    return false;
}

/**
 * @brief Initialize the Device Object List with the given array of object
 * functions.
 * @param object_table [in] array of structure with object functions.
 *  Each Child Object must provide some implementation of each of these
 *  functions in order to properly support the default handlers.
 */
void Device_Object_Functions_Init(object_functions_t *object_table)
{
    if (object_table) {
        Object_Table = object_table;
    } else {
        Object_Table = &Default_Object_Table[0];
    }
}

/** Try to find a rr_info_function helper function for the requested object
 * type.
 * @ingroup ObjIntf
 *
 * @param object_type [in] The type of BACnet Object the handler wants to
 * access.
 * @return Pointer to the object helper function that implements the
 *         ReadRangeInfo function, Object_RR_Info, for this type of Object on
 *         success, else a NULL pointer if the type of Object isn't supported
 *         or doesn't have a ReadRangeInfo function.
 */
rr_info_function Device_Objects_RR_Info(BACNET_OBJECT_TYPE object_type)
{
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    return (pObject != NULL ? pObject->Object_RR_Info : NULL);
}

/** For a given object type, returns the special property list.
 * This function is used for ReadPropertyMultiple calls which want
 * just Required, just Optional, or All properties.
 * @ingroup ObjIntf
 *
 * @param object_type [in] The desired BACNET_OBJECT_TYPE whose properties
 *            are to be listed.
 * @param pPropertyList [out] Reference to the structure which will, on return,
 *            list, separately, the Required, Optional, and Proprietary object
 *            properties with their counts.
 */
void Device_Objects_Property_List(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    struct special_property_list_t *pPropertyList)
{
    struct object_functions *pObject = NULL;
    const int32_t *proprietary_property_list = NULL;

    pPropertyList->Required.pList = NULL;
    pPropertyList->Optional.pList = NULL;
    pPropertyList->Proprietary.pList = NULL;

    /* If we can find an entry for the required object type
     * and there is an Object_List_RPM fn ptr then call it
     * to populate the pointers to the individual list counters.
     */

    pObject = Device_Object_Functions_Find(object_type);
#if (BACNET_PROTOCOL_REVISION >= 17)
    if ((pObject != NULL) &&
        (pObject->Object_RPM_List == Network_Port_Property_Lists)) {
        /* the optional properties of a Network Port object depend on
           its network type, so use the lists of this instance */
        Network_Port_Property_List(
            object_instance, &pPropertyList->Required.pList,
            &pPropertyList->Optional.pList, &pPropertyList->Proprietary.pList);
        pObject = NULL;
    }
#else
    (void)object_instance;
#endif
    if ((pObject != NULL) && (pObject->Object_RPM_List != NULL)) {
        pObject->Object_RPM_List(
            &pPropertyList->Required.pList, &pPropertyList->Optional.pList,
            &pPropertyList->Proprietary.pList);
    }

    /* Fetch the counts if available otherwise zero them */
    pPropertyList->Required.count = pPropertyList->Required.pList == NULL
        ? 0
        : property_list_count(pPropertyList->Required.pList);

    pPropertyList->Optional.count = pPropertyList->Optional.pList == NULL
        ? 0
        : property_list_count(pPropertyList->Optional.pList);

    if (Property_List_Proprietary_Callback) {
        if (Property_List_Proprietary_Callback(
                object_type, object_instance, &proprietary_property_list)) {
            pPropertyList->Proprietary.pList = proprietary_property_list;
        }
    }
    pPropertyList->Proprietary.count = pPropertyList->Proprietary.pList == NULL
        ? 0
        : property_list_count(pPropertyList->Proprietary.pList);

    return;
}

/**
 * @brief Get the Writeable Property List for an object type
 * @param object_type - object type of the object
 * @param object_instance - object-instance number of the object
 * @param properties - pointer to the list of writable properties
 * @return The number of properties in the writable property list
 */
uint32_t Device_Objects_Writable_Property_List(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    const int32_t **properties)
{
    uint32_t count = 0;
    struct object_functions *pObject = NULL;

    (void)object_instance;
    pObject = Device_Object_Functions_Find(object_type);
    if ((pObject != NULL) && (pObject->Object_Writable_Property_List != NULL)) {
        pObject->Object_Writable_Property_List(object_instance, properties);
        count = property_list_count(*properties);
    }

    return count;
}

/* These three arrays are used by the ReadPropertyMultiple handler */
static const int32_t Device_Properties_Required[] = {
    /* List of Required properties in this object */
    PROP_OBJECT_IDENTIFIER,
    PROP_OBJECT_NAME,
    PROP_OBJECT_TYPE,
    PROP_SYSTEM_STATUS,
    PROP_VENDOR_NAME,
    PROP_VENDOR_IDENTIFIER,
    PROP_MODEL_NAME,
    PROP_FIRMWARE_REVISION,
    PROP_APPLICATION_SOFTWARE_VERSION,
    PROP_PROTOCOL_VERSION,
    PROP_PROTOCOL_REVISION,
    PROP_PROTOCOL_SERVICES_SUPPORTED,
    PROP_PROTOCOL_OBJECT_TYPES_SUPPORTED,
    PROP_OBJECT_LIST,
    PROP_MAX_APDU_LENGTH_ACCEPTED,
    PROP_SEGMENTATION_SUPPORTED,
    PROP_APDU_TIMEOUT,
    PROP_NUMBER_OF_APDU_RETRIES,
    PROP_DEVICE_ADDRESS_BINDING,
    PROP_DATABASE_REVISION,
    -1
};

static const int32_t Device_Properties_Optional[] = {
/* List of Optional properties in this object */
#if defined(BACDL_MSTP)
    PROP_MAX_MASTER,
    PROP_MAX_INFO_FRAMES,
#endif
    PROP_DESCRIPTION,
    PROP_LOCAL_TIME,
    PROP_UTC_OFFSET,
    PROP_LOCAL_DATE,
    PROP_DAYLIGHT_SAVINGS_STATUS,
    PROP_LOCATION,
    PROP_ACTIVE_COV_SUBSCRIPTIONS,
    PROP_SERIAL_NUMBER,
    PROP_TIME_OF_DEVICE_RESTART,
    PROP_LAST_RESTART_REASON,
#if defined(BACNET_TIME_MASTER)
    PROP_TIME_SYNCHRONIZATION_RECIPIENTS,
    PROP_TIME_SYNCHRONIZATION_INTERVAL,
    PROP_ALIGN_INTERVALS,
    PROP_INTERVAL_OFFSET,
#endif
#if defined(BACNET_BACKUP_RESTORE)
    PROP_CONFIGURATION_FILES,
    PROP_BACKUP_FAILURE_TIMEOUT,
    PROP_BACKUP_PREPARATION_TIME,
    PROP_RESTORE_PREPARATION_TIME,
    PROP_RESTORE_COMPLETION_TIME,
    PROP_BACKUP_AND_RESTORE_STATE,
#endif
    -1
};

static const int32_t Device_Properties_Proprietary[] = {
    /* List of Proprietary properties in this object */
    -1
};

/* Every object shall have a Writable Property_List property
   which is a BACnetARRAY of property identifiers,
   one property identifier for each property within this object
   that is always writable.  */
static const int32_t Writable_Properties[] = {
    /* unordered list of writable properties */
    PROP_OBJECT_IDENTIFIER,
    PROP_OBJECT_NAME,
    PROP_SYSTEM_STATUS,
    PROP_VENDOR_IDENTIFIER,
    PROP_MODEL_NAME,
    PROP_LOCATION,
    PROP_DESCRIPTION,
    PROP_APDU_TIMEOUT,
    PROP_NUMBER_OF_APDU_RETRIES,
    PROP_UTC_OFFSET,
#if defined(BACNET_TIME_MASTER)
    PROP_TIME_SYNCHRONIZATION_INTERVAL,
    PROP_ALIGN_INTERVALS,
    PROP_INTERVAL_OFFSET,
#endif
#if defined(BACDL_MSTP)
    PROP_MAX_INFO_FRAMES,
    PROP_MAX_MASTER,
#endif
#if defined(BACNET_BACKUP_RESTORE)
    PROP_CONFIGURATION_FILES,
    PROP_BACKUP_FAILURE_TIMEOUT,
    PROP_BACKUP_PREPARATION_TIME,
    PROP_RESTORE_PREPARATION_TIME,
#endif
#if defined(BACAPP_TIMESTAMP)
    PROP_TIME_OF_DEVICE_RESTART,
#endif
    PROP_LAST_RESTART_REASON,
    -1
};

/**
 * @brief Returns the list of required, optional, and proprietary properties
 *       for the Device object.
 * @param pRequired [out] Pointer to the list of required properties
 * @param pOptional [out] Pointer to the list of optional properties
 * @param pProprietary [out] Pointer to the list of proprietary properties
 * @note The lists are terminated with -1.
 * @note The lists are not allocated, so do not free them.
 * @note The lists are static, so do not modify them.
 * @ingroup ObjIntf
 */
void Device_Property_Lists(
    const int32_t **pRequired,
    const int32_t **pOptional,
    const int32_t **pProprietary)
{
    if (pRequired) {
        *pRequired = Device_Properties_Required;
    }
    if (pOptional) {
        *pOptional = Device_Properties_Optional;
    }
    if (pProprietary) {
        *pProprietary = Device_Properties_Proprietary;
    }

    return;
}

/**
 * @brief Get the list of writable properties for a Device object
 * @param  object_instance - object-instance number of the object
 * @param  properties - Pointer to the pointer of writable properties.
 */
void Device_Writable_Property_List(
    uint32_t object_instance, const int32_t **properties)
{
    (void)object_instance;
    if (properties) {
        *properties = Writable_Properties;
    }
}

/**
 * @brief Determine if the object property is a member of this object instance
 * @param object_type - object type of the object
 * @param object_instance - object-instance number of the object
 * @param object_property - object-property to be checked
 * @return true if the property is a member of this object instance
 */
bool Device_Objects_Property_List_Member(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_ID object_property)
{
    bool found = false;
    struct special_property_list_t property_list = { 0 };

    Device_Objects_Property_List(object_type, object_instance, &property_list);
    found = property_list_member(property_list.Required.pList, object_property);
    if (!found) {
        found =
            property_list_member(property_list.Optional.pList, object_property);
    }
    if (!found) {
        found = property_list_member(
            property_list.Proprietary.pList, object_property);
    }

    return found;
}

/* note: you really only need to define variables for
   properties that are writable or that may change.
   The properties that are constant can be hard coded
   into the read-property encoding. */

static uint32_t Object_Instance_Number = 260001;
static BACNET_CHARACTER_STRING My_Object_Name;
static BACNET_DEVICE_STATUS System_Status = STATUS_OPERATIONAL;
static const char *Vendor_Name = BACNET_VENDOR_NAME;
static uint16_t Vendor_Identifier = BACNET_VENDOR_ID;
static char Model_Name[MAX_DEV_MOD_LEN + 1] = "GNU";
static char Application_Software_Version[MAX_DEV_VER_LEN + 1] = "1.0";
static char Firmware_Revision[MAX_DEV_VER_LEN + 1] = BACNET_VERSION_TEXT;
static char Location[MAX_DEV_LOC_LEN + 1] = "USA";
static char Description[MAX_DEV_DESC_LEN + 1] = "server";
static char Serial_Number[MAX_DEV_DESC_LEN + 1] =
    "BACnetDMcN56RBkeDJuNfxn3M44tfC2Y";
static uint8_t Device_UUID[16];
/* static uint8_t Protocol_Version = 1; - constant, not settable */
/* static uint8_t Protocol_Revision = 4; - constant, not settable */
/* Protocol_Services_Supported - dynamically generated */
/* Protocol_Object_Types_Supported - in RP encoding */
/* Object_List - dynamically generated */
/* static BACNET_SEGMENTATION Segmentation_Supported = SEGMENTATION_NONE; */
/* static uint8_t Max_Segments_Accepted = 0; */
/* VT_Classes_Supported */
/* Active_VT_Sessions */
static BACNET_RESTART_REASON Last_Restart_Reason = RESTART_REASON_UNKNOWN;
static BACNET_TIMESTAMP Time_Of_Device_Restart;
static BACNET_TIME Local_Time; /* rely on OS, if there is one */
static BACNET_DATE Local_Date; /* rely on OS, if there is one */
/* NOTE: BACnet UTC Offset is inverse of common practice.
   If your UTC offset is -5hours of GMT,
   then BACnet UTC offset is +5hours.
   BACnet UTC offset is expressed in minutes. */
static int16_t UTC_Offset = 5 * 60;
static bool Daylight_Savings_Status = false; /* rely on OS */
#if defined(BACNET_TIME_MASTER)
static bool Align_Intervals;
static uint32_t Interval_Minutes;
static uint32_t Interval_Offset_Minutes;
/* Time_Synchronization_Recipients */
#endif
/* List_Of_Session_Keys */
/* Max_Master - rely on MS/TP subsystem, if there is one */
/* Max_Info_Frames - rely on MS/TP subsystem, if there is one */
/* Device_Address_Binding - required, but relies on binding cache */
static uint32_t Database_Revision = 0;
/* Active_COV_Subscriptions */
/* Slave_Proxy_Enable */
/* Manual_Slave_Address_Binding */
/* Auto_Slave_Discovery */
/* Slave_Address_Binding */
/* Profile_Name */
static BACNET_DEVICE_REINITIALIZE_DATA Reinitialize_Data;
static write_property_function Device_Write_Property_Store_Callback;
static list_element_function Device_Add_List_Element_Callback;
static list_element_function Device_Remove_List_Element_Callback;
/* backup and restore */
#if defined BACNET_BACKUP_RESTORE

/* device A will read the Configuration_Files property of the Device object.
   This property will be used to determine the files to read and in what
   order the files will be read. The value of the Configuration_Files
   property is not guaranteed to contain a complete or correct set of
   configuration File object references before the backup request is
   accepted by device B. */
static uint32_t Configuration_Files[BACNET_BACKUP_FILE_COUNT];
/* If the restore is successful, no other actions by device A shall
   be required, and device B will update the Last_Restore_Time property
   in its Device object. */
static BACNET_TIMESTAMP Last_Restore_Time;
/* If device B does not receive any messages related to the restore
   procedure from device A for the number of seconds specified
   in the Backup_Failure_Timeout property of its Device object,
   device B should assume that the restore procedure has been aborted,
   and device B should exit restore mode.*/
static uint16_t Backup_Failure_Timeout = 60 * 60;
static uint32_t Backup_Failure_Timeout_Milliseconds;
/* This property indicates the amount of time in seconds
   that the device might remain unresponsive after the sending
   of a ReinitializeDevice-ACK at the start of a backup procedure.
   The device that initiated the backup shall either wait the
   period of time specified by this property or be prepared
   to encounter communication timeouts during this period. */
static uint16_t Backup_Preparation_Time;
/* This property indicates the amount of time in seconds that the device
   is allowed to remain unresponsive after the sending of a
   ReinitializeDevice-ACK at the start of a restore procedure.
   The restoring device shall either wait or be prepared to
   encounter communication timeouts during this period.*/
static uint16_t Restore_Preparation_Time;
/* This property indicates the amount of time in seconds that
   the device is allowed to remain unresponsive after the sending
   of a ReinitializeDevice-ACK at the end of a restore procedure.
   The restoring device shall either wait or be prepared to
   encounter communication timeouts during this period. */
static uint16_t Restore_Completion_Time;
/* This property indicates a server device's backup and restore state. */
static BACNET_BACKUP_STATE Backup_State = BACKUP_STATE_IDLE;
#endif

#ifdef BAC_ROUTING
static bool Device_Router_Mode = false;

static DEVICE_OBJECT_DATA *Device_Routed_Data(void)
{
    if (Device_Router_Mode) {
        return Get_Routed_Device_Object(-1);
    }

    return NULL;
}

static bool Device_Routed_Virtual_Device(void)
{
    return Device_Router_Mode && (Routed_Device_Object_Index() > 0);
}

#endif

static BACNET_DEVICE_REINITIALIZE_DATA *Device_Reinitialize_Data(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Reinitialize;
    }
#endif

    return &Reinitialize_Data;
}

#if defined(BACNET_BACKUP_RESTORE)
static uint32_t *Device_Configuration_Files_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return pDev->Backup.Configuration_Files;
    }
#endif

    return Configuration_Files;
}

static BACNET_TIMESTAMP *Device_Last_Restore_Time_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Last_Restore_Time;
    }
#endif

    return &Last_Restore_Time;
}

static uint16_t *Device_Backup_Failure_Timeout_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Backup_Failure_Timeout;
    }
#endif

    return &Backup_Failure_Timeout;
}

static uint32_t *Device_Backup_Failure_Timeout_Milliseconds_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Backup_Failure_Timeout_Milliseconds;
    }
#endif

    return &Backup_Failure_Timeout_Milliseconds;
}

static uint16_t *Device_Backup_Preparation_Time_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Backup_Preparation_Time;
    }
#endif

    return &Backup_Preparation_Time;
}

static uint16_t *Device_Restore_Preparation_Time_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Restore_Preparation_Time;
    }
#endif

    return &Restore_Preparation_Time;
}

static uint16_t *Device_Restore_Completion_Time_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Restore_Completion_Time;
    }
#endif

    return &Restore_Completion_Time;
}

static BACNET_BACKUP_STATE *Device_Backup_State_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->Backup.Backup_State;
    }
#endif

    return &Backup_State;
}
#endif

/**
 * @brief Sets the ReinitializeDevice password
 *
 * The password shall be a null terminated C string of up to
 * 20 ASCII characters for those devices that require the password.
 *
 * For those devices that do not require a password, set to NULL or
 * point to a zero length C string (null terminated).
 *
 * @param the ReinitializeDevice password; can be NULL or empty string
 */
bool Device_Reinitialize_Password_Set(const char *password)
{
    BACNET_DEVICE_REINITIALIZE_DATA *reinitialize_data =
        Device_Reinitialize_Data();

    reinitialize_data->Password = password;

    return true;
}

/** Commands a Device re-initialization, to a given state.
 * The request's password must match for the operation to succeed.
 * This implementation provides a framework, but doesn't
 * actually *DO* anything.
 * @note You could use a mix of states and passwords to multiple outcomes.
 * @note You probably want to restart *after* the simple ack has been sent
 *       from the return handler, so just set a local flag here.
 * @ingroup ObjIntf
 *
 * @param rd_data [in,out] The information from the RD request.
 *                         On failure, the error class and code will be set.
 * @return True if succeeds (password is correct), else False.
 */
bool Device_Reinitialize(BACNET_REINITIALIZE_DEVICE_DATA *rd_data)
{
    bool status = false;
    bool password_success = false;
    unsigned i;
    size_t length;
    BACNET_DEVICE_REINITIALIZE_DATA *reinitialize_data =
        Device_Reinitialize_Data();
    BACNET_REINITIALIZED_STATE *reinitialize_state = &reinitialize_data->State;
    const char *reinit_password = reinitialize_data->Password;
#if defined BACNET_BACKUP_RESTORE
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();
#endif

    /* From 16.4.1.1.2 Password
        This optional parameter shall be a CharacterString of up to
        20 characters. For those devices that require the password as a
        protection, the service request shall be denied if the parameter
        is absent or if the password is incorrect. For those devices that
        do not require a password, this parameter shall be ignored.*/
    if (reinit_password && strlen(reinit_password) > 0) {
        if (characterstring_encoding(&rd_data->password) == CHARACTER_UTF8) {
            length = characterstring_utf8_length(&rd_data->password);
        } else {
            length = characterstring_length(&rd_data->password);
        }
        if (length > 20) {
            rd_data->error_class = ERROR_CLASS_SERVICES;
            rd_data->error_code = ERROR_CODE_PARAMETER_OUT_OF_RANGE;
        } else if (characterstring_ansi_same(
                       &rd_data->password, reinit_password)) {
            password_success = true;
        } else {
            rd_data->error_class = ERROR_CLASS_SECURITY;
            rd_data->error_code = ERROR_CODE_PASSWORD_FAILURE;
        }
    } else {
        password_success = true;
    }
    LOG_FPRINTF(
        DEBUG_LOG_DEBUG, stderr,
        "Device_Reinitialize: password %s for state=%u\n",
        password_success ? "accepted" : "rejected", rd_data->state);
    if (password_success) {
#if defined(BAC_ROUTING)
        if (Device_Routed_Virtual_Device() &&
            ((rd_data->state == BACNET_REINIT_COLDSTART) ||
             (rd_data->state == BACNET_REINIT_WARMSTART) ||
             (rd_data->state == BACNET_REINIT_ACTIVATE_CHANGES))) {
            rd_data->error_class = ERROR_CLASS_SERVICES;
            rd_data->error_code =
                ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED;
            return false;
        }
#endif
        switch (rd_data->state) {
            case BACNET_REINIT_COLDSTART:
                dcc_set_status_duration(COMMUNICATION_ENABLE, 0);
                /* note: you probably want to restart *after* the
                   simple ack has been sent from the return handler
                   so just set a flag from here */
                *reinitialize_state = rd_data->state;
                status = true;
                break;
            case BACNET_REINIT_WARMSTART:
                dcc_set_status_duration(COMMUNICATION_ENABLE, 0);
                for (i = 0; i < Network_Port_Count(); i++) {
                    Network_Port_Changes_Pending_Activate(
                        Network_Port_Index_To_Instance(i));
                }
                /* note: you probably want to restart *after* the
                   simple ack has been sent from the return handler
                   so just set a flag from here */
                *reinitialize_state = rd_data->state;
                status = true;
                break;
#if defined BACNET_BACKUP_RESTORE
            case BACNET_REINIT_STARTBACKUP:
                if (Device_Backup_State_In_Progress(*backup_state)) {
                    rd_data->error_class = ERROR_CLASS_DEVICE;
                    rd_data->error_code = ERROR_CODE_CONFIGURATION_IN_PROGRESS;
                    break;
                }
                *backup_state = BACKUP_STATE_PREPARING_FOR_BACKUP;
                Device_Backup_Failure_Timeout_Restart();
                Device_Start_Backup();
                *reinitialize_state = rd_data->state;
                status = true;
                break;
            case BACNET_REINIT_STARTRESTORE:
                if (Device_Backup_State_In_Progress(*backup_state)) {
                    rd_data->error_class = ERROR_CLASS_DEVICE;
                    rd_data->error_code = ERROR_CODE_CONFIGURATION_IN_PROGRESS;
                    break;
                }
                *backup_state = BACKUP_STATE_PREPARING_FOR_RESTORE;
                Device_Backup_Failure_Timeout_Restart();
                Device_Start_Restore();
                *reinitialize_state = rd_data->state;
                status = true;
                break;
            case BACNET_REINIT_ENDRESTORE:
                if (*backup_state != BACKUP_STATE_PERFORMING_A_RESTORE) {
                    rd_data->error_class = ERROR_CLASS_DEVICE;
                    rd_data->error_code = ERROR_CODE_CONFIGURATION_IN_PROGRESS;
                    break;
                }
                Device_Backup_Failure_Timeout_Restart();
                Device_End_Restore();
                *reinitialize_state = rd_data->state;
                status = true;
                break;
            case BACNET_REINIT_ENDBACKUP:
            case BACNET_REINIT_ABORTRESTORE:
                *backup_state = BACKUP_STATE_IDLE;
                Device_Backup_Failure_Timeout_Reset();
                *reinitialize_state = rd_data->state;
                status = true;
                break;
#else
            case BACNET_REINIT_STARTBACKUP:
            case BACNET_REINIT_STARTRESTORE:
            case BACNET_REINIT_ENDBACKUP:
            case BACNET_REINIT_ENDRESTORE:
            case BACNET_REINIT_ABORTRESTORE:
                if (dcc_communication_disabled()) {
                    rd_data->error_class = ERROR_CLASS_SERVICES;
                    rd_data->error_code = ERROR_CODE_COMMUNICATION_DISABLED;
                } else {
                    rd_data->error_class = ERROR_CLASS_SERVICES;
                    rd_data->error_code =
                        ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED;
                }
                break;
#endif
            case BACNET_REINIT_ACTIVATE_CHANGES:
                /* note: activate changes *after* the simple ack is sent */
                for (i = 0; i < Network_Port_Count(); i++) {
                    Network_Port_Changes_Pending_Activate(
                        Network_Port_Index_To_Instance(i));
                }
                *reinitialize_state = rd_data->state;
                status = true;
                break;
            default:
                rd_data->error_class = ERROR_CLASS_SERVICES;
                rd_data->error_code = ERROR_CODE_PARAMETER_OUT_OF_RANGE;
                break;
        }
    }

    return status;
}

BACNET_REINITIALIZED_STATE Device_Reinitialized_State(void)
{
    return Device_Reinitialize_Data()->State;
}

bool Device_Reinitialize_State_Set(BACNET_REINITIALIZED_STATE state)
{
    Device_Reinitialize_Data()->State = state;

    return true;
}

unsigned Device_Count(void)
{
    return 1;
}

uint32_t Device_Index_To_Instance(unsigned index)
{
    (void)index;
    return Object_Instance_Number;
}

/** Return the Object Instance number for our (single) Device Object.
 * This is a key function, widely invoked by the handler code, since
 * it provides "our" (ie, local) address.
 * @ingroup ObjIntf
 * @return The Instance number used in the BACNET_OBJECT_ID for the Device.
 */
uint32_t Device_Object_Instance_Number(void)
{
#ifdef BAC_ROUTING
    if (Device_Router_Mode) {
        return Routed_Device_Object_Instance_Number();
    } else {
        return Object_Instance_Number;
    }
#else
    return Object_Instance_Number;
#endif
}

bool Device_Set_Object_Instance_Number(uint32_t object_id)
{
    bool status = true; /* return value */

    if (object_id <= BACNET_MAX_INSTANCE) {
        /* Make the change and update the database revision */
        Object_Instance_Number = object_id;
        Device_Inc_Database_Revision();
    } else {
        status = false;
    }

    return status;
}

bool Device_Valid_Object_Instance_Number(uint32_t object_id)
{
    return (Object_Instance_Number == object_id);
}

bool Device_Object_Name(
    uint32_t object_instance, BACNET_CHARACTER_STRING *object_name)
{
    bool status = false;

    if (object_instance == Object_Instance_Number) {
        status = characterstring_copy(object_name, &My_Object_Name);
    }

    return status;
}

bool Device_Set_Object_Name(const BACNET_CHARACTER_STRING *object_name)
{
    bool status = false; /*return value */

    if (!characterstring_same(&My_Object_Name, object_name)) {
        /* Make the change and update the database revision */
        status = characterstring_copy(&My_Object_Name, object_name);
        Device_Inc_Database_Revision();
    }

    return status;
}

/**
 * @brief Initialize the Device Object Name with an ANSI C string
 * @param value [in] The object name as a null-terminated string
 * @return True on success, else False
 */
bool Device_Object_Name_ANSI_Init(const char *value)
{
    return characterstring_init_ansi(&My_Object_Name, value);
}

/**
 * @brief Get the Device Object Name as a C string
 * @return The object name as a null-terminated string
 */
const char *Device_Object_Name_ANSI(void)
{
    return characterstring_value(&My_Object_Name);
}

/**
 * @brief Initialize a UUID for storing the unique identifier of this device
 * @note A Universally Unique IDentifier (UUID) - also called a
 * Global Unique IDentifier (GUID) - is a 128-bit value, see RFC 4122.
 *
 * 4.4.  Algorithms for Creating a UUID from Truly Random or
 *      Pseudo-Random Numbers
 *
 *   The version 4 UUID is meant for generating UUIDs from truly-random or
 *   pseudo-random numbers.
 *
 *   The algorithm is as follows:
 *
 *   o  Set the two most significant bits (bits 6 and 7) of the
 *      clock_seq_hi_and_reserved to zero and one, respectively.
 *
 *   o  Set the four most significant bits (bits 12 through 15) of the
 *      time_hi_and_version field to the 4-bit version number from
 *      Section 4.1.3.
 *
 *   o  Set all the other bits to randomly (or pseudo-randomly) chosen
 *      values.
 */
void Device_UUID_Init(void)
{
    unsigned i = 0;

    /* 1. Generate 16 random bytes = 128 bits */
    for (i = 0; i < sizeof(Device_UUID); i++) {
        Device_UUID[i] = rand() % 256;
    }
    /* 2. Adjust certain bits according to RFC 4122 section 4.4.
       This just means do the following
       (a) set the high nibble of the 7th byte equal to 4 and
       (b) set the two most significant bits of the 9th byte to 10'B,
       so the high nibble will be one of {8,9,A,B}.
       From http://www.cryptosys.net/pki/Uuid.c.html */
    Device_UUID[6] = 0x40 | (Device_UUID[6] & 0x0f);
    Device_UUID[8] = 0x80 | (Device_UUID[8] & 0x3f);
}

/**
 * @brief Set the UUID for this device
 * @param new_uuid [in] The new UUID to set
 * @param length [in] The length of the new UUID
 */
void Device_UUID_Set(const uint8_t *new_uuid, size_t length)
{
    if (new_uuid && (length == sizeof(Device_UUID))) {
        memcpy(Device_UUID, new_uuid, sizeof(Device_UUID));
    }
}

/**
 * @brief Get the UUID for this device
 * @param uuid [out] The UUID of this device
 * @param length [in] The length of the UUID
 */
void Device_UUID_Get(uint8_t *uuid, size_t length)
{
    if (uuid && (length == sizeof(Device_UUID))) {
        memcpy(uuid, Device_UUID, sizeof(Device_UUID));
    }
}

static BACNET_DEVICE_STATUS *Device_System_Status_Value(void)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return &pDev->System_Status;
    }
#endif
    return &System_Status;
}

BACNET_DEVICE_STATUS Device_System_Status(void)
{
    return *Device_System_Status_Value();
}

int Device_Set_System_Status(BACNET_DEVICE_STATUS status, bool local)
{
    int result = 0; /*return value - 0 = ok, -1 = bad value, -2 = not allowed */

    /* We limit the options available depending on whether the source is
     * internal or external. */
    if (local) {
        switch (status) {
            case STATUS_OPERATIONAL:
            case STATUS_OPERATIONAL_READ_ONLY:
            case STATUS_DOWNLOAD_REQUIRED:
            case STATUS_DOWNLOAD_IN_PROGRESS:
            case STATUS_NON_OPERATIONAL:
#if defined BACNET_BACKUP_RESTORE
            case STATUS_BACKUP_IN_PROGRESS:
#endif
                *Device_System_Status_Value() = status;
                break;
#ifndef BACNET_BACKUP_RESTORE
            case STATUS_BACKUP_IN_PROGRESS:
                result = -2;
                break;
#endif
            default:
                result = -1;
                break;
        }
    } else {
        switch (status) {
            case STATUS_OPERATIONAL:
            case STATUS_OPERATIONAL_READ_ONLY:
            case STATUS_NON_OPERATIONAL:
                /* Allow these for the moment as a way to easily alter
                 * overall device operation. The lack of password protection
                 * or other authentication makes allowing writes to this
                 * property a risky facility to provide. */
                *Device_System_Status_Value() = status;
                break;
            case STATUS_DOWNLOAD_REQUIRED:
            case STATUS_DOWNLOAD_IN_PROGRESS:
            case STATUS_BACKUP_IN_PROGRESS:
                /* Don't allow outsider set these - they should probably
                 * be set if the device config is incomplete or
                 * corrupted or perhaps after some sort of operator
                 * wipe operation. */
                result = -2;
                break;
            default:
                result = -1;
                break;
        }
    }

    return (result);
}

const char *Device_Vendor_Name(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Vendor_Name) {
        return pDev->Vendor_Name;
    }
#endif
    return Vendor_Name;
}

bool Device_Set_Vendor_Name(const char *name, size_t length)
{
    (void)length;
    Vendor_Name = name;

    return true;
}

/** Returns the Vendor ID for this Device.
 * See the assignments at
 * https://bacnet.org/assigned-vendor-ids/
 * @return The Vendor ID of this Device.
 */
uint16_t Device_Vendor_Identifier(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Vendor_Identifier_Set) {
        return pDev->Vendor_Identifier;
    }
#endif
    return Vendor_Identifier;
}

void Device_Set_Vendor_Identifier(uint16_t vendor_id)
{
    Vendor_Identifier = vendor_id;
}

const char *Device_Model_Name(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Model_Name_Set) {
        return pDev->Model_Name;
    }
#endif
    return Model_Name;
}

bool Device_Set_Model_Name(const char *name, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Model_Name)) {
        memmove(Model_Name, name, length);
        Model_Name[length] = 0;
        status = true;
    }

    return status;
}

const char *Device_Firmware_Revision(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Firmware_Revision_Set) {
        return pDev->Firmware_Revision;
    }
#endif
    return Firmware_Revision;
}

bool Device_Set_Firmware_Revision(const char *name, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Firmware_Revision)) {
        memmove(Firmware_Revision, name, length);
        Firmware_Revision[length] = 0;
        status = true;
    }

    return status;
}

const char *Device_Application_Software_Version(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Application_Software_Version_Set) {
        return pDev->Application_Software_Version;
    }
#endif
    return Application_Software_Version;
}

bool Device_Set_Application_Software_Version(const char *name, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Application_Software_Version)) {
        memmove(Application_Software_Version, name, length);
        Application_Software_Version[length] = 0;
        status = true;
    }

    return status;
}

const char *Device_Description(void)
{
    return Description;
}

bool Device_Set_Description(const char *name, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Description)) {
        memmove(Description, name, length);
        Description[length] = 0;
        status = true;
    }

    return status;
}

const char *Device_Location(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Location_Set) {
        return pDev->Location;
    }
#endif
    return Location;
}

bool Device_Set_Location(const char *name, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Location)) {
        memmove(Location, name, length);
        Location[length] = 0;
        status = true;
    }

    return status;
}

/**
 * @brief Get the device serial-number property value.
 * @return The device serial-number, as a character string.
 */
const char *Device_Serial_Number(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev && pDev->Serial_Number_Set) {
        return pDev->Serial_Number;
    }
#endif
    return Serial_Number;
}

/**
 * @brief Set the device serial-number property value.
 * @param str [in] The new device serial-number, as a character string.
 * @param length [in] The number of characters in the string.
 * @return true if the device serial-number was set, false if the value was
 *  too long to store in the object.
 */
bool Device_Serial_Number_Set(const char *str, size_t length)
{
    bool status = false; /*return value */

    if (length < sizeof(Serial_Number)) {
        memmove(Serial_Number, str, length);
        Serial_Number[length] = 0;
        status = true;
    }

    return status;
}

/**
 * @brief Set the device last-restart-reason property value.
 * @param restart_reason [in] The new device last-restart-reason, as a
 * BACNET_RESTART_REASON.
 * @return true if the device last-restart-reason was set
 */
bool Device_Last_Restart_Reason_Set(const BACNET_RESTART_REASON restart_reason)
{
    bool status = false; /*return value */

    if (restart_reason < BACNET_RESTART_REASON_MAX) {
        Last_Restart_Reason = restart_reason;
        status = true;
    }

    return status;
}

/**
 * @brief Get the device last-restart-reason property value.
 * @return The device last-restart-reason, as a BACNET_RESTART_REASON.
 */
BACNET_RESTART_REASON Device_Last_Restart_Reason(void)
{
    return Last_Restart_Reason;
}

void Device_Time_Of_Restart(BACNET_TIMESTAMP *time_of_restart)
{
    bacapp_timestamp_copy(time_of_restart, &Time_Of_Device_Restart);
}

bool Device_Set_Time_Of_Restart(const BACNET_TIMESTAMP *time_of_restart)
{
    bool status = false;

    if (time_of_restart) {
        bacapp_timestamp_copy(&Time_Of_Device_Restart, time_of_restart);
        status = true;
    }

    return status;
}

uint8_t Device_Protocol_Version(void)
{
    return BACNET_PROTOCOL_VERSION;
}

uint8_t Device_Protocol_Revision(void)
{
    return BACNET_PROTOCOL_REVISION;
}

BACNET_SEGMENTATION Device_Segmentation_Supported(void)
{
#if BACNET_SEGMENTATION_ENABLED
    return SEGMENTATION_BOTH;
#else
    return SEGMENTATION_NONE;
#endif
}

/**
 * @brief Get the Database Revision property of the Device Object
 * @return The Database Revision property of the Device Object
 */
uint32_t Device_Database_Revision(void)
{
#if defined(BAC_ROUTING)
    const DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        return pDev->Database_Revision;
    }
#endif
    return Database_Revision;
}

/**
 * @brief Set the Database Revision property of the Device Object
 * @param revision [in] The new value for the Database Revision property
 */
void Device_Set_Database_Revision(uint32_t revision)
{
#if defined(BAC_ROUTING)
    DEVICE_OBJECT_DATA *pDev = Device_Routed_Data();

    if (pDev) {
        pDev->Database_Revision = revision;
        return;
    }
#endif
    Database_Revision = revision;
}

/*
 * Shortcut for incrementing database revision as this is potentially
 * the most common operation if changing object names and ids is
 * implemented.
 */
void Device_Inc_Database_Revision(void)
{
#if defined(BAC_ROUTING)
    if (Device_Router_Mode) {
        Routed_Device_Inc_Database_Revision();
        return;
    }
#endif
    Database_Revision++;
}

/** Get the total count of objects supported by this Device Object.
 * @note Since many network clients depend on the object list
 *       for discovery, it must be consistent!
 * @return The count of objects, for all supported Object types.
 */
unsigned Device_Object_List_Count(void)
{
    unsigned count = 0; /* number of objects */
    struct object_functions *pObject = NULL;

    /* initialize the default return values */
    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        if (pObject->Object_Count) {
            count += pObject->Object_Count();
        }
        pObject++;
    }

    return count;
}

/** Lookup the Object at the given array index in the Device's Object List.
 * Even though we don't keep a single linear array of objects in the Device,
 * this method acts as though we do and works through a virtual, concatenated
 * array of all of our object type arrays.
 *
 * @param array_index [in] The desired array index (1 to N)
 * @param object_type [out] The object's type, if found.
 * @param instance [out] The object's instance number, if found.
 * @return True if found, else false.
 */
bool Device_Object_List_Identifier(
    uint32_t array_index, BACNET_OBJECT_TYPE *object_type, uint32_t *instance)
{
    bool status = false;
    uint32_t count = 0;
    uint32_t object_index = 0;
    uint32_t temp_index = 0;
    struct object_functions *pObject = NULL;

    /* array index zero is length - so invalid */
    if (array_index == 0) {
        return status;
    }
    object_index = array_index - 1;
    /* initialize the default return values */
    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        if (pObject->Object_Count) {
            object_index -= count;
            count = pObject->Object_Count();
            if (object_index < count) {
                /* Use the iterator function if available otherwise
                 * look for the index to instance to get the ID */
                if (pObject->Object_Iterator) {
                    /* First find the first object */
                    temp_index = pObject->Object_Iterator(~(unsigned)0);
                    /* Then step through the objects to find the nth */
                    while (object_index != 0) {
                        temp_index = pObject->Object_Iterator(temp_index);
                        object_index--;
                    }
                    /* set the object_index up before falling through to next
                     * bit */
                    object_index = temp_index;
                }
                if (pObject->Object_Index_To_Instance) {
                    *object_type = pObject->Object_Type;
                    *instance = pObject->Object_Index_To_Instance(object_index);
                    status = true;
                    break;
                }
            }
        }
        pObject++;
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
int Device_Object_List_Element_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX array_index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    BACNET_OBJECT_TYPE object_type;
    uint32_t instance;
    bool found;

    if (object_instance == Device_Object_Instance_Number()) {
        /* single element is zero based, add 1 for BACnetARRAY which is one
         * based */
        array_index++;
        found =
            Device_Object_List_Identifier(array_index, &object_type, &instance);
        if (found) {
            apdu_len =
                encode_application_object_id(apdu, object_type, instance);
        }
    }

    return apdu_len;
}

/** Determine if we have an object with the given object_name.
 * If the object_type and object_instance pointers are not null,
 * and the lookup succeeds, they will be given the resulting values.
 * @param object_name [in] The desired Object Name to look for.
 * @param object_type [out] The BACNET_OBJECT_TYPE of the matching Object.
 * @param object_instance [out] The object instance number of the matching
 * Object.
 * @return True on success or else False if not found.
 */
bool Device_Valid_Object_Name(
    const BACNET_CHARACTER_STRING *object_name1,
    BACNET_OBJECT_TYPE *object_type,
    uint32_t *object_instance)
{
    bool found = false;
    BACNET_OBJECT_TYPE type = OBJECT_NONE;
    uint32_t instance;
    uint32_t max_objects = 0, i = 0;
    bool check_id = false;
    BACNET_CHARACTER_STRING object_name2;
    struct object_functions *pObject = NULL;

    max_objects = Device_Object_List_Count();
    for (i = 1; i <= max_objects; i++) {
        check_id = Device_Object_List_Identifier(i, &type, &instance);
        if (check_id) {
            pObject = Device_Object_Functions_Find(type);
            if ((pObject != NULL) && (pObject->Object_Name != NULL) &&
                (pObject->Object_Name(instance, &object_name2) &&
                 characterstring_same(object_name1, &object_name2))) {
                found = true;
                if (object_type) {
                    *object_type = type;
                }
                if (object_instance) {
                    *object_instance = instance;
                }
                break;
            }
        }
    }

    return found;
}

/** Determine if we have an object of this type and instance number.
 * @param object_type [in] The desired BACNET_OBJECT_TYPE
 * @param object_instance [in] The object instance number to be looked up.
 * @return True if found, else False if no such Object in this device.
 */
bool Device_Valid_Object_Id(
    BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    bool status = false; /* return value */
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    if ((pObject != NULL) && (pObject->Object_Valid_Instance != NULL)) {
        status = pObject->Object_Valid_Instance(object_instance);
    }

    return status;
}

/** Copy a child object's object_name value, given its ID.
 * @param object_type [in] The BACNET_OBJECT_TYPE of the child Object.
 * @param object_instance [in] The object instance number of the child Object.
 * @param object_name [out] The Object Name found for this child Object.
 * @return True on success or else False if not found.
 */
bool Device_Object_Name_Copy(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_CHARACTER_STRING *object_name)
{
    struct object_functions *pObject = NULL;
    bool found = false;

    pObject = Device_Object_Functions_Find(object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(object_instance)) {
            if (pObject->Object_Name) {
                found = pObject->Object_Name(object_instance, object_name);
            }
        }
    }

    return found;
}

static void Update_Current_Time(void)
{
    datetime_local(
        &Local_Date, &Local_Time, &UTC_Offset, &Daylight_Savings_Status);
}

void Device_getCurrentDateTime(BACNET_DATE_TIME *DateTime)
{
    Update_Current_Time();

    DateTime->date = Local_Date;
    DateTime->time = Local_Time;
}

int32_t Device_UTC_Offset(void)
{
    Update_Current_Time();

    return UTC_Offset;
}

/**
 * @brief Set the UTC offset of the local clock
 * @param offset [in] The UTC offset in minutes
 * @return true if the clock accepted the UTC offset
 */
bool Device_UTC_Offset_Set(int16_t offset)
{
    return datetime_utc_offset_minutes_set(offset);
}

bool Device_Daylight_Savings_Status(void)
{
    return Daylight_Savings_Status;
}

#if defined(BACNET_TIME_MASTER)
/**
 * Sets the time sync interval in minutes
 *
 * @param flag
 * This property, of type BOOLEAN, specifies whether (TRUE)
 * or not (FALSE) clock-aligned periodic time synchronization is
 * enabled. If periodic time synchronization is enabled and the
 * time synchronization interval is a factor of (divides without
 * remainder) an hour or day, then the beginning of the period
 * specified for time synchronization shall be aligned to the hour or
 * day, respectively. If this property is present, it shall be writable.
 */
bool Device_Align_Intervals_Set(bool flag)
{
    Align_Intervals = flag;

    return true;
}

bool Device_Align_Intervals(void)
{
    return Align_Intervals;
}

/**
 * Sets the time sync interval in minutes
 *
 * @param minutes
 * This property, of type Unsigned, specifies the periodic
 * interval in minutes at which TimeSynchronization and
 * UTCTimeSynchronization requests shall be sent. If this
 * property has a value of zero, then periodic time synchronization is
 * disabled. If this property is present, it shall be writable.
 */
bool Device_Time_Sync_Interval_Set(uint32_t minutes)
{
    Interval_Minutes = minutes;

    return true;
}

uint32_t Device_Time_Sync_Interval(void)
{
    return Interval_Minutes;
}

/**
 * Sets the time sync interval offset value.
 *
 * @param minutes
 * This property, of type Unsigned, specifies the offset in
 * minutes from the beginning of the period specified for time
 * synchronization until the actual time synchronization requests
 * are sent. The offset used shall be the value of Interval_Offset
 * modulo the value of Time_Synchronization_Interval;
 * e.g., if Interval_Offset has the value 31 and
 * Time_Synchronization_Interval is 30, the offset used shall be 1.
 * Interval_Offset shall have no effect if Align_Intervals is
 * FALSE. If this property is present, it shall be writable.
 */
bool Device_Interval_Offset_Set(uint32_t minutes)
{
    Interval_Offset_Minutes = minutes;

    return true;
}

uint32_t Device_Interval_Offset(void)
{
    return Interval_Offset_Minutes;
}
#endif

bool Device_Configuration_File_Set(unsigned index, uint32_t instance)
{
    bool status = false;
#if defined(BACNET_BACKUP_RESTORE)
    uint32_t *configuration_files = Device_Configuration_Files_Value();

    if (index < BACNET_BACKUP_FILE_COUNT) {
        configuration_files[index] = instance;
        status = true;
    }
#else
    (void)index;
    (void)instance;
#endif

    return status;
}

uint32_t Device_Configuration_File(unsigned index)
{
    uint32_t instance = BACNET_MAX_INSTANCE + 1;
#if defined(BACNET_BACKUP_RESTORE)
    uint32_t *configuration_files = Device_Configuration_Files_Value();

    if (index < BACNET_BACKUP_FILE_COUNT) {
        instance = configuration_files[index];
    }
#else
    (void)index;
#endif

    return instance;
}

/**
 * @brief Determine if the given file instance number is one of the configured
 *  configuration file object instances.
 * @param instance [in] The object instance number to check
 * @return True if the given instance is one of the configured configuration
 *  file object instances, else False.
 */
bool Device_Is_Configuration_File(uint32_t instance)
{
    bool status = false;
#if defined(BACNET_BACKUP_RESTORE)
    unsigned i;
    uint32_t *configuration_files = Device_Configuration_Files_Value();

    for (i = 0; i < BACNET_BACKUP_FILE_COUNT; i++) {
        if (configuration_files[i] == instance) {
            status = true;
            break;
        }
    }
#else
    (void)instance;
#endif

    return status;
}

#if defined(BACNET_BACKUP_RESTORE)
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
static int Device_Configuration_File_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX array_index, uint8_t *apdu)
{
    int apdu_len = BACNET_STATUS_ERROR;
    uint32_t *configuration_files;

    configuration_files = Device_Configuration_Files_Value();
    if (array_index < BACNET_BACKUP_FILE_COUNT) {
        apdu_len = encode_application_object_id(
            apdu, OBJECT_FILE, configuration_files[array_index]);
    }
    (void)object_instance;

    return apdu_len;
}

/**
 * @brief Decode a BACnetLIST property element to determine the element length
 * @param object_instance [in] BACnet object instance number
 * @param apdu [in] Buffer in which the APDU contents are extracted
 * @param apdu_size [in] The size of the APDU buffer
 * @return The length of the decoded apdu,
 *  BACNET_STATUS_ERANGE if decoded but is not an existing File object,
 *  or BACNET_STATUS_ERROR on error
 */
static int Device_Configuration_File_Length(
    uint32_t object_instance, uint8_t *apdu, size_t apdu_size)
{
    int len = 0;
    uint32_t instance = 0;
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;

    (void)object_instance;
    len = bacnet_object_id_application_decode(
        apdu, apdu_size, &object_type, &instance);
    if (len > 0) {
        if ((object_type != OBJECT_FILE) ||
            !Device_Valid_Object_Id(object_type, instance)) {
            len = BACNET_STATUS_ERANGE;
        }
    }

    return len;
}

/**
 * @brief Write a value to a BACnetLIST property element value
 *  using a BACnetARRAY write utility function
 * @param object_instance [in] BACnet object instance number
 * @param array_index [in] array index to write:
 *    0=array size, 1 to N for individual array members
 * @param array_size [in] The total size of the array, if writing array size
 * @param application_data [in] encoded element value
 * @param application_data_len [in] The size of the encoded element value
 * @return BACNET_ERROR_CODE value
 */
static BACNET_ERROR_CODE Device_Configuration_File_Write(
    uint32_t object_instance,
    BACNET_ARRAY_INDEX array_index,
    BACNET_UNSIGNED_INTEGER array_size,
    uint8_t *application_data,
    size_t application_data_len)
{
    BACNET_ERROR_CODE error_code = ERROR_CODE_UNKNOWN_OBJECT;
    uint32_t instance = 0;
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    int len = 0;

    (void)object_instance;
    if (array_index == 0) {
        /* This array is not required to be resizable
           through BACnet write services */
        (void)array_size;
        error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
    } else if (array_index <= BACNET_BACKUP_FILE_COUNT) {
        len = bacnet_object_id_application_decode(
            application_data, application_data_len, &object_type, &instance);
        if (len > 0) {
            if ((object_type == OBJECT_FILE) &&
                Device_Valid_Object_Id(object_type, instance)) {
                if (Device_Configuration_File_Set(array_index - 1, instance)) {
                    error_code = ERROR_CODE_SUCCESS;
                } else {
                    error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            } else {
                error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
            }
        } else {
            error_code = ERROR_CODE_INVALID_DATA_TYPE;
        }
    } else {
        error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
    }

    return error_code;
}

uint16_t Device_Backup_Failure_Timeout(void)
{
    return *Device_Backup_Failure_Timeout_Value();
}

bool Device_Backup_Failure_Timeout_Set(uint16_t timeout)
{
    uint16_t *backup_failure_timeout = Device_Backup_Failure_Timeout_Value();

    *backup_failure_timeout = timeout;
    return true;
}

uint16_t Device_Backup_Preparation_Time(void)
{
    return *Device_Backup_Preparation_Time_Value();
}

bool Device_Backup_Preparation_Time_Set(uint16_t time)
{
    uint16_t *backup_preparation_time = Device_Backup_Preparation_Time_Value();

    *backup_preparation_time = time;
    return true;
}

uint16_t Device_Restore_Preparation_Time(void)
{
    return *Device_Restore_Preparation_Time_Value();
}

bool Device_Restore_Preparation_Time_Set(uint16_t time)
{
    uint16_t *restore_preparation_time =
        Device_Restore_Preparation_Time_Value();

    *restore_preparation_time = time;
    return true;
}

uint16_t Device_Restore_Completion_Time(void)
{
    return *Device_Restore_Completion_Time_Value();
}

bool Device_Restore_Completion_Time_Set(uint16_t time)
{
    uint16_t *restore_completion_time = Device_Restore_Completion_Time_Value();

    *restore_completion_time = time;
    return true;
}

BACNET_BACKUP_STATE Device_Backup_And_Restore_State(void)
{
    return *Device_Backup_State_Value();
}

bool Device_Backup_And_Restore_State_Set(BACNET_BACKUP_STATE state)
{
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();

    *backup_state = state;
    return true;
}

/**
 * @brief Reset the backup failure timeout countdown to zero
 * @note This should be called when the backup failure timeout is no longer
 *  needed, such as when a backup or restore operation has completed or failed.
 */
void Device_Backup_Failure_Timeout_Reset(void)
{
    uint32_t *backup_failure_timeout_milliseconds =
        Device_Backup_Failure_Timeout_Milliseconds_Value();

    *backup_failure_timeout_milliseconds = 0;
}
#endif

/**
 * @brief Determine if a backup or restore operation is currently in progress
 * @param state The current backup state to check
 * @return True if a backup or restore operation is in progress, else False
 */
bool Device_Backup_State_In_Progress(BACNET_BACKUP_STATE state)
{
    if ((state != BACKUP_STATE_IDLE) &&
        (state != BACKUP_STATE_BACKUP_FAILURE) &&
        (state != BACKUP_STATE_RESTORE_FAILURE)) {
        return true;
    }
    return false;
}

/**
 * @brief Start the backup failure timeout countdown by converting the value to
 *  milliseconds
 * @note This should be called when starting a backup or restore operation, and
 *  the Backup_Failure_Timeout_Milliseconds variable should be decremented in
 * the main loop or a timer interrupt to track the timeout.
 */
void Device_Backup_Failure_Timeout_Restart(void)
{
#if defined(BACNET_BACKUP_RESTORE)
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();
    uint16_t *backup_failure_timeout = Device_Backup_Failure_Timeout_Value();
    uint32_t *backup_failure_timeout_milliseconds =
        Device_Backup_Failure_Timeout_Milliseconds_Value();

    if (Device_Backup_State_In_Progress(*backup_state)) {
        /* service related to backup & restore will reset the backup failure
           timeout during a backup or restore operation */
        *backup_failure_timeout_milliseconds = *backup_failure_timeout * 1000UL;
    }
#endif
}

/**
 * @brief Decrement the backup failure timeout countdown by the given number of
 *  milliseconds, and update the backup state if the timeout has expired.
 * @param milliseconds The number of milliseconds to decrement from the backup
 *  failure timeout countdown.
 * @details If device B does not receive any messages related to the backup
 *  procedure from device A for the number of seconds specified in the
 *  Backup_Failure_Timeout property of its Device object, device B should
 *  assume that the backup procedure has been aborted, and device B should
 *  exit backup mode. A message related to the backup procedure is defined
 *  to be any ReadProperty, ReadPropertyMultiple, WriteProperty,
 *  WritePropertyMultiple, CreateObject, or AtomicReadFile request
 *  that directly accesses a configuration File object.
 */
void Device_Backup_Failure_Timeout_Countdown(uint32_t milliseconds)
{
#if defined(BACNET_BACKUP_RESTORE)
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();
    uint32_t *backup_failure_timeout_milliseconds =
        Device_Backup_Failure_Timeout_Milliseconds_Value();

    if (Device_Backup_State_In_Progress(*backup_state)) {
        /* service related to backup & restore will restart the backup
           failure timer during a backup or restore operation */
        if (*backup_failure_timeout_milliseconds > 0) {
            if (milliseconds >= *backup_failure_timeout_milliseconds) {
                *backup_failure_timeout_milliseconds = 0;
            } else {
                *backup_failure_timeout_milliseconds -= milliseconds;
            }
            if (*backup_failure_timeout_milliseconds == 0) {
                if (*backup_state == BACKUP_STATE_PERFORMING_A_BACKUP) {
                    *backup_state = BACKUP_STATE_BACKUP_FAILURE;
                } else if (*backup_state == BACKUP_STATE_PERFORMING_A_RESTORE) {
                    *backup_state = BACKUP_STATE_RESTORE_FAILURE;
                }
            }
        }
    }
#else
    (void)milliseconds;
#endif
}

/**
 * ReadProperty handler for this object.  For the given ReadProperty
 * data, the application_data is loaded or the error flags are set.
 *
 * @param  rpdata - BACNET_READ_PROPERTY_DATA data, including
 * requested data and space for the reply, or error response.
 *
 * @return number of APDU bytes in the response, zero if no data, or
 * BACNET_STATUS_ERROR on error.
 */
int Device_Read_Property_Local(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = 0; /* return value */
    BACNET_BIT_STRING bit_string = { 0 };
    BACNET_CHARACTER_STRING char_string = { 0 };
    uint32_t i = 0;
    uint32_t count = 0;
    uint8_t *apdu = NULL;
    struct object_functions *pObject = NULL;
    uint16_t apdu_max = 0;

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    apdu = rpdata->application_data;
    apdu_max = rpdata->application_data_len;
    switch (rpdata->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            apdu_len = encode_application_object_id(
                &apdu[0], OBJECT_DEVICE, Object_Instance_Number);
            break;
        case PROP_OBJECT_NAME:
            apdu_len =
                encode_application_character_string(&apdu[0], &My_Object_Name);
            break;
        case PROP_OBJECT_TYPE:
            apdu_len = encode_application_enumerated(&apdu[0], OBJECT_DEVICE);
            break;
        case PROP_DESCRIPTION:
            characterstring_init_ansi(&char_string, Description);
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_SYSTEM_STATUS:
            apdu_len =
                encode_application_enumerated(&apdu[0], Device_System_Status());
            break;
        case PROP_VENDOR_NAME:
            characterstring_init_ansi(&char_string, Device_Vendor_Name());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_VENDOR_IDENTIFIER:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Vendor_Identifier());
            break;
        case PROP_MODEL_NAME:
            characterstring_init_ansi(&char_string, Device_Model_Name());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_FIRMWARE_REVISION:
            characterstring_init_ansi(&char_string, Device_Firmware_Revision());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_APPLICATION_SOFTWARE_VERSION:
            characterstring_init_ansi(
                &char_string, Device_Application_Software_Version());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_LOCATION:
            characterstring_init_ansi(&char_string, Device_Location());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_LOCAL_TIME:
            Update_Current_Time();
            apdu_len = encode_application_time(&apdu[0], &Local_Time);
            break;
        case PROP_UTC_OFFSET:
            Update_Current_Time();
            apdu_len = encode_application_signed(&apdu[0], UTC_Offset);
            break;
        case PROP_LOCAL_DATE:
            Update_Current_Time();
            apdu_len = encode_application_date(&apdu[0], &Local_Date);
            break;
        case PROP_DAYLIGHT_SAVINGS_STATUS:
            Update_Current_Time();
            apdu_len =
                encode_application_boolean(&apdu[0], Daylight_Savings_Status);
            break;
        case PROP_PROTOCOL_VERSION:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Protocol_Version());
            break;
        case PROP_PROTOCOL_REVISION:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Protocol_Revision());
            break;
        case PROP_PROTOCOL_SERVICES_SUPPORTED:
            /* Note: list of services that are executed, not initiated. */
            bitstring_init(&bit_string);
            for (i = 0; i < MAX_BACNET_SERVICES_SUPPORTED; i++) {
                /* automatic lookup based on handlers set */
                bitstring_set_bit(
                    &bit_string, (uint8_t)i,
                    apdu_service_supported((BACNET_SERVICES_SUPPORTED)i));
            }
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_PROTOCOL_OBJECT_TYPES_SUPPORTED:
            /* Note: this is the list of objects that can be in this device,
               not a list of objects that this device can access */
            bitstring_init(&bit_string);
            for (i = 0; i < MAX_ASHRAE_OBJECT_TYPE; i++) {
                /* initialize all the object types to not-supported */
                bitstring_set_bit(&bit_string, (uint8_t)i, false);
            }
            /* set the object types with objects, or that can be
               created by the CreateObject service, to supported */
            pObject = Object_Table;
            while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
                if ((pObject->Object_Type < MAX_ASHRAE_OBJECT_TYPE) &&
                    (pObject->Object_Create ||
                     (pObject->Object_Count &&
                      (pObject->Object_Count() > 0)))) {
                    bitstring_set_bit(
                        &bit_string, (uint8_t)pObject->Object_Type, true);
                }
                pObject++;
            }
            apdu_len = encode_application_bitstring(&apdu[0], &bit_string);
            break;
        case PROP_OBJECT_LIST:
            count = Device_Object_List_Count();
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Device_Object_List_Element_Encode, count, apdu, apdu_max);
            if (apdu_len == BACNET_STATUS_ABORT) {
#if BACNET_SEGMENTATION_ENABLED
                rpdata->error_code = ERROR_CODE_ABORT_BUFFER_OVERFLOW;
#else
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
#endif
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_MAX_APDU_LENGTH_ACCEPTED:
            apdu_len = encode_application_unsigned(&apdu[0], MAX_APDU);
            break;
        case PROP_SEGMENTATION_SUPPORTED:
            apdu_len = encode_application_enumerated(
                &apdu[0], Device_Segmentation_Supported());
            break;
        case PROP_APDU_TIMEOUT:
            apdu_len = encode_application_unsigned(&apdu[0], apdu_timeout());
            break;
        case PROP_NUMBER_OF_APDU_RETRIES:
            apdu_len = encode_application_unsigned(&apdu[0], apdu_retries());
            break;
        case PROP_DEVICE_ADDRESS_BINDING:
            apdu_len = address_list_encode(&apdu[0], apdu_max);
            if (apdu_len < 0) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
                apdu_len = BACNET_STATUS_ABORT;
            }
            break;
        case PROP_DATABASE_REVISION:
            apdu_len = encode_application_unsigned(&apdu[0], Database_Revision);
            break;
#if defined(BACDL_MSTP)
        case PROP_MAX_INFO_FRAMES:
            apdu_len =
                encode_application_unsigned(&apdu[0], dlmstp_max_info_frames());
            break;
        case PROP_MAX_MASTER:
            apdu_len =
                encode_application_unsigned(&apdu[0], dlmstp_max_master());
            break;
#endif
#if defined(BACNET_TIME_MASTER)
        case PROP_TIME_SYNCHRONIZATION_RECIPIENTS:
            apdu_len = handler_timesync_encode_recipients(&apdu[0], apdu_max);
            if (apdu_len < 0) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
                apdu_len = BACNET_STATUS_ABORT;
            }
            break;
        case PROP_TIME_SYNCHRONIZATION_INTERVAL:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Time_Sync_Interval());
            break;
        case PROP_ALIGN_INTERVALS:
            apdu_len =
                encode_application_boolean(&apdu[0], Device_Align_Intervals());
            break;
        case PROP_INTERVAL_OFFSET:
            apdu_len =
                encode_application_unsigned(&apdu[0], Device_Interval_Offset());
            break;
#endif
#if defined(BACNET_BACKUP_RESTORE)
        case PROP_CONFIGURATION_FILES:
            apdu_len = bacnet_array_encode(
                rpdata->object_instance, rpdata->array_index,
                Device_Configuration_File_Encode, BACNET_BACKUP_FILE_COUNT,
                &apdu[0], apdu_max);
            if (apdu_len == BACNET_STATUS_ABORT) {
#if BACNET_SEGMENTATION_ENABLED
                rpdata->error_code = ERROR_CODE_ABORT_BUFFER_OVERFLOW;
#else
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
#endif
            } else if (apdu_len == BACNET_STATUS_ERROR) {
                rpdata->error_class = ERROR_CLASS_PROPERTY;
                rpdata->error_code = ERROR_CODE_INVALID_ARRAY_INDEX;
            }
            break;
        case PROP_BACKUP_FAILURE_TIMEOUT:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Backup_Failure_Timeout());
            break;
        case PROP_BACKUP_PREPARATION_TIME:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Backup_Preparation_Time());
            break;
        case PROP_RESTORE_PREPARATION_TIME:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Restore_Preparation_Time());
            break;
        case PROP_RESTORE_COMPLETION_TIME:
            apdu_len = encode_application_unsigned(
                &apdu[0], Device_Restore_Completion_Time());
            break;
        case PROP_BACKUP_AND_RESTORE_STATE:
            apdu_len = encode_application_enumerated(
                &apdu[0], Device_Backup_And_Restore_State());
            break;
#endif
        case PROP_ACTIVE_COV_SUBSCRIPTIONS:
            apdu_len = handler_cov_encode_subscriptions(&apdu[0], apdu_max);
            if (apdu_len < 0) {
                rpdata->error_code =
                    ERROR_CODE_ABORT_SEGMENTATION_NOT_SUPPORTED;
                apdu_len = BACNET_STATUS_ABORT;
            }
            break;
        case PROP_SERIAL_NUMBER:
            characterstring_init_ansi(&char_string, Device_Serial_Number());
            apdu_len =
                encode_application_character_string(&apdu[0], &char_string);
            break;
        case PROP_TIME_OF_DEVICE_RESTART:
            apdu_len =
                bacapp_encode_timestamp(&apdu[0], &Time_Of_Device_Restart);
            break;
        case PROP_LAST_RESTART_REASON:
            apdu_len =
                encode_application_enumerated(&apdu[0], Last_Restart_Reason);
            break;
        default:
            rpdata->error_class = ERROR_CLASS_PROPERTY;
            rpdata->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            apdu_len = BACNET_STATUS_ERROR;
            break;
    }

    return apdu_len;
}

/** Looks up the common Object and Property, and encodes its Value in an
 * APDU. Sets the error class and code if request is not appropriate.
 * @param pObject - object table
 * @param rpdata [in,out] Structure with the requested Object & Property info
 *  on entry, and APDU message on return.
 * @return number of APDU bytes in the response, zero if no data, or
 * BACNET_STATUS_ERROR on error.
 */
static int Read_Property_Common(
    const struct object_functions *pObject, BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = BACNET_STATUS_ERROR;
    BACNET_CHARACTER_STRING char_string;
    uint8_t *apdu = NULL;
#if (BACNET_PROTOCOL_REVISION >= 14)
    struct special_property_list_t property_list;
#endif

    if ((rpdata == NULL) || (rpdata->application_data == NULL) ||
        (rpdata->application_data_len == 0)) {
        return 0;
    }
    apdu = rpdata->application_data;
    if (property_list_common(rpdata->object_property)) {
        apdu_len = property_list_common_encode(
            rpdata, Device_Object_Instance_Number());
    } else if (rpdata->object_property == PROP_OBJECT_NAME) {
        characterstring_init_ansi(&char_string, "");
        if (pObject->Object_Name) {
            (void)pObject->Object_Name(rpdata->object_instance, &char_string);
        }
        apdu_len = encode_application_character_string(&apdu[0], &char_string);
#if (BACNET_PROTOCOL_REVISION >= 14)
    } else if (rpdata->object_property == PROP_PROPERTY_LIST) {
        Device_Objects_Property_List(
            rpdata->object_type, rpdata->object_instance, &property_list);
        apdu_len = property_list_encode(
            rpdata, property_list.Required.pList, property_list.Optional.pList,
            property_list.Proprietary.pList);
#endif
    } else {
        if (Read_Property_Proprietary_Callback &&
            Device_Property_Proprietary_Member(
                rpdata->object_type, rpdata->object_instance,
                rpdata->object_property)) {
            apdu_len = Read_Property_Proprietary_Callback(rpdata);
        } else {
            if (pObject->Object_Read_Property) {
                apdu_len = pObject->Object_Read_Property(rpdata);
            }
        }
    }

    return apdu_len;
}

/** Looks up the requested Object and Property, and encodes its Value in an
 * APDU.
 * @ingroup ObjIntf
 * If the Object or Property can't be found, sets the error class and code.
 *
 * @param rpdata [in,out] Structure with the desired Object and Property info
 *                 on entry, and APDU message on return.
 * @return The length of the APDU on success, else BACNET_STATUS_ERROR
 */
int Device_Read_Property(BACNET_READ_PROPERTY_DATA *rpdata)
{
    int apdu_len = BACNET_STATUS_ERROR;
    struct object_functions *pObject = NULL;

    if (!rpdata) {
        return 0;
    }
    if ((rpdata->object_type == OBJECT_FILE) &&
        Device_Is_Configuration_File(rpdata->object_instance)) {
        /* only restart the backup timer when reading configuration
           File object properties */
        Device_Backup_Failure_Timeout_Restart();
    }
    /* initialize the default return values */
    rpdata->error_class = ERROR_CLASS_OBJECT;
    rpdata->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    pObject = Device_Object_Functions_Find(rpdata->object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(rpdata->object_instance)) {
            apdu_len = Read_Property_Common(pObject, rpdata);
        } else {
            rpdata->error_class = ERROR_CLASS_OBJECT;
            rpdata->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        }
    } else {
        rpdata->error_class = ERROR_CLASS_OBJECT;
        rpdata->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return apdu_len;
}

/* returns true if successful */
bool Device_Write_Property_Local(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    uint32_t object_instance = 0;
    int result = 0;
#if defined(BACNET_TIME_MASTER)
    uint32_t minutes = 0;
#endif

    /* decode the some of the request */
    len = bacapp_decode_known_property(
        wp_data->application_data, wp_data->application_data_len, &value,
        wp_data->object_type, wp_data->object_property);
    if (len < 0) {
        /* error while decoding - a value larger than we can handle */
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        return false;
    }
    /* FIXME: len < application_data_len: more data? */
    switch (wp_data->object_property) {
        case PROP_OBJECT_IDENTIFIER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_OBJECT_ID);
            if (status) {
                if ((value.type.Object_Id.type == OBJECT_DEVICE) &&
                    (Device_Set_Object_Instance_Number(
                        value.type.Object_Id.instance))) {
                    /* success! */
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_NUMBER_OF_APDU_RETRIES:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT8_MAX) {
                    apdu_retries_set((uint8_t)value.type.Unsigned_Int);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_APDU_TIMEOUT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    apdu_timeout_set((uint16_t)value.type.Unsigned_Int);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_VENDOR_IDENTIFIER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    Device_Set_Vendor_Identifier(
                        (uint16_t)value.type.Unsigned_Int);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_SYSTEM_STATUS:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_ENUMERATED);
            if (status) {
                result = Device_Set_System_Status(
                    (BACNET_DEVICE_STATUS)value.type.Enumerated, false);
                if (result != 0) {
                    /* result: - 0 = ok, -1 = bad value, -2 = not allowed */
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    if (result == -1) {
                        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    } else {
                        wp_data->error_code =
                            ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED;
                    }
                }
            }
            break;
        case PROP_OBJECT_NAME:
            status = write_property_string_valid(
                wp_data, &value, characterstring_capacity(&My_Object_Name));
            if (status) {
                /* All the object names in a device must be unique */
                if (Device_Valid_Object_Name(
                        &value.type.Character_String, &object_type,
                        &object_instance)) {
                    if ((object_type == wp_data->object_type) &&
                        (object_instance == wp_data->object_instance)) {
                        /* writing same name to same object */
                        status = true;
                    } else {
                        status = false;
                        wp_data->error_class = ERROR_CLASS_PROPERTY;
                        wp_data->error_code = ERROR_CODE_DUPLICATE_NAME;
                    }
                } else {
                    Device_Set_Object_Name(&value.type.Character_String);
                }
            }
            break;
        case PROP_LOCATION:
            status = write_property_empty_string_valid(
                wp_data, &value, MAX_DEV_LOC_LEN);
            if (status) {
                Device_Set_Location(
                    characterstring_value(&value.type.Character_String),
                    characterstring_length(&value.type.Character_String));
            }
            break;

        case PROP_DESCRIPTION:
            status = write_property_empty_string_valid(
                wp_data, &value, MAX_DEV_DESC_LEN);
            if (status) {
                Device_Set_Description(
                    characterstring_value(&value.type.Character_String),
                    characterstring_length(&value.type.Character_String));
            }
            break;
        case PROP_MODEL_NAME:
            status = write_property_empty_string_valid(
                wp_data, &value, MAX_DEV_MOD_LEN);
            if (status) {
                Device_Set_Model_Name(
                    characterstring_value(&value.type.Character_String),
                    characterstring_length(&value.type.Character_String));
            }
            break;
#if defined(BACNET_TIME_MASTER)
        case PROP_TIME_SYNCHRONIZATION_INTERVAL:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int < 65535) {
                    minutes = value.type.Unsigned_Int;
                    Device_Time_Sync_Interval_Set(minutes);
                    status = true;
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_ALIGN_INTERVALS:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_BOOLEAN);
            if (status) {
                Device_Align_Intervals_Set(value.type.Boolean);
                status = true;
            }
            break;
        case PROP_INTERVAL_OFFSET:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int < 65535) {
                    minutes = value.type.Unsigned_Int;
                    Device_Interval_Offset_Set(minutes);
                    status = true;
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
#endif
#if defined(BACNET_BACKUP_RESTORE)
        case PROP_BACKUP_FAILURE_TIMEOUT:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    Device_Backup_Failure_Timeout_Set(
                        (uint16_t)value.type.Unsigned_Int);
                    status = true;
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_BACKUP_PREPARATION_TIME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    Device_Backup_Preparation_Time_Set(
                        (uint16_t)value.type.Unsigned_Int);
                    status = true;
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_RESTORE_PREPARATION_TIME:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if (value.type.Unsigned_Int <= UINT16_MAX) {
                    Device_Restore_Preparation_Time_Set(
                        (uint16_t)value.type.Unsigned_Int);
                    status = true;
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_CONFIGURATION_FILES:
            wp_data->error_code = bacnet_array_write(
                wp_data->object_instance, wp_data->array_index,
                Device_Configuration_File_Length,
                Device_Configuration_File_Write, BACNET_BACKUP_FILE_COUNT,
                wp_data->application_data, wp_data->application_data_len);
            if (wp_data->error_code == ERROR_CODE_SUCCESS) {
                status = true;
            }
            break;
#endif
        case PROP_UTC_OFFSET:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_SIGNED_INT);
            if (status) {
                if ((value.type.Signed_Int <= (24 * 60)) &&
                    (value.type.Signed_Int >= (-24 * 60))) {
                    status =
                        Device_UTC_Offset_Set((int16_t)value.type.Signed_Int);
                    if (!status) {
                        wp_data->error_class = ERROR_CLASS_PROPERTY;
                        wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                    }
                } else {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                    status = false;
                }
            }
            break;
#if defined(BACDL_MSTP)
        case PROP_MAX_INFO_FRAMES:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if ((value.type.Unsigned_Int >= 1) &&
                    (value.type.Unsigned_Int <= 255)) {
                    dlmstp_set_max_info_frames(
                        (uint8_t)value.type.Unsigned_Int);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        case PROP_MAX_MASTER:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_UNSIGNED_INT);
            if (status) {
                if ((value.type.Unsigned_Int > 0) &&
                    (value.type.Unsigned_Int <= 127)) {
                    dlmstp_set_max_master((uint8_t)value.type.Unsigned_Int);
                } else {
                    status = false;
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
#endif
#if defined(BACAPP_TIMESTAMP)
        case PROP_TIME_OF_DEVICE_RESTART:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_TIMESTAMP);
            if (status) {
                bacapp_timestamp_copy(
                    &Time_Of_Device_Restart, &value.type.Time_Stamp);
            }
            break;
#endif
        case PROP_LAST_RESTART_REASON:
            status = write_property_type_valid(
                wp_data, &value, BACNET_APPLICATION_TAG_ENUMERATED);
            if (status) {
                status = Device_Last_Restart_Reason_Set(
                    (BACNET_RESTART_REASON)value.type.Unsigned_Int);
                if (!status) {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
                }
            }
            break;
        default:
            if (property_lists_member(
                    Device_Properties_Required, Device_Properties_Optional,
                    Device_Properties_Proprietary, wp_data->object_property)) {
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
 * @brief Handles the writing of the object name property
 * @param wp_data [in,out] WriteProperty data structure
 * @param Object_Write_Property object specific function to write the property
 * @return True on success, else False if there is an error.
 */
static bool Device_Write_Property_Object_Name(
    BACNET_WRITE_PROPERTY_DATA *wp_data,
    write_property_function Object_Write_Property)
{
    bool status = false; /* return value */
    int len = 0;
    BACNET_CHARACTER_STRING value = { 0 };
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    uint32_t object_instance = 0;
    int apdu_size = 0;
    const uint8_t *apdu = NULL;

    if (!wp_data) {
        return false;
    }
    apdu = wp_data->application_data;
    apdu_size = wp_data->application_data_len;
    len = bacnet_character_string_application_decode(apdu, apdu_size, &value);
    if (len > 0) {
        if ((characterstring_encoding(&value) != CHARACTER_UTF8) ||
            (characterstring_length(&value) == 0) ||
            (!characterstring_utf8_printable(&value))) {
            wp_data->error_class = ERROR_CLASS_PROPERTY;
            wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
        } else {
            status = true;
        }
    } else if (len == 0) {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_INVALID_DATA_TYPE;
    } else {
        wp_data->error_class = ERROR_CLASS_PROPERTY;
        wp_data->error_code = ERROR_CODE_VALUE_OUT_OF_RANGE;
    }
    if (status) {
        /* All the object names in a device must be unique */
        if (Device_Valid_Object_Name(&value, &object_type, &object_instance)) {
            if ((object_type == wp_data->object_type) &&
                (object_instance == wp_data->object_instance)) {
                /* writing same name to same object - but is it writable? */
                status = Object_Write_Property(wp_data);
            } else {
                /* name already exists in some object */
                wp_data->error_class = ERROR_CLASS_PROPERTY;
                wp_data->error_code = ERROR_CODE_DUPLICATE_NAME;
                status = false;
            }
        } else {
            status = Object_Write_Property(wp_data);
            if (status && (wp_data->object_type != OBJECT_DEVICE)) {
                Device_Inc_Database_Revision();
            }
        }
    }

    return status;
}

/**
 * @brief Set the callback for a WriteProperty successful operation
 * @param cb [in] The function to be called, or NULL to disable
 */
void Device_Write_Property_Store_Callback_Set(write_property_function cb)
{
    Device_Write_Property_Store_Callback = cb;
}

/**
 * @brief Store the value of a property when WriteProperty is successful
 */
static void Device_Write_Property_Store(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    if (Device_Write_Property_Store_Callback) {
        (void)Device_Write_Property_Store_Callback(wp_data);
    }
}

/** Looks up the requested Object and Property, and set the new Value in it,
 *  if allowed.
 * If the Object or Property can't be found, sets the error class and code.
 * @ingroup ObjIntf
 *
 * @param wp_data [in,out] Structure with the desired Object and Property info
 *              and new Value on entry, and APDU message on return.
 * @return True on success, else False if there is an error.
 */
static bool Device_Write_Property_Object(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status = false; /* Ever the pessimist! */
    struct object_functions *pObject = NULL;

    /* Valid data? */
    if (wp_data == NULL) {
        return false;
    }
    if ((wp_data->object_type == OBJECT_FILE) &&
        Device_Is_Configuration_File(wp_data->object_instance)) {
        /* only restart the backup timer when writing configuration
           File object properties */
        Device_Backup_Failure_Timeout_Restart();
    }
    /* initialize the default return values */
    wp_data->error_class = ERROR_CLASS_OBJECT;
    wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    pObject = Device_Object_Functions_Find(wp_data->object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(wp_data->object_instance)) {
            if (pObject->Object_Write_Property) {
#if (BACNET_PROTOCOL_REVISION >= 14)
                if (wp_data->object_property == PROP_PROPERTY_LIST) {
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                    return false;
                }
#endif
                if (wp_data->object_property == PROP_OBJECT_NAME) {
                    status = Device_Write_Property_Object_Name(
                        wp_data, pObject->Object_Write_Property);
                } else {
                    if (Write_Property_Proprietary_Callback &&
                        Device_Property_Proprietary_Member(
                            wp_data->object_type, wp_data->object_instance,
                            wp_data->object_property)) {
                        status = Write_Property_Proprietary_Callback(wp_data);
                    } else if (
                        (wp_data->application_data_len == 0) &&
                        !property_list_empty_write_member(
                            wp_data->object_type, wp_data->object_property,
                            wp_data->array_index)) {
                        /* only lists, whole arrays, and sequences with
                           only optional members can be written with
                           an empty application payload */
                        wp_data->error_class = ERROR_CLASS_SERVICES;
                        wp_data->error_code = ERROR_CODE_INVALID_TAG;
                        status = false;
                    } else {
                        status = pObject->Object_Write_Property(wp_data);
                    }
                }
                if (status) {
                    Device_Write_Property_Store(wp_data);
                }
            } else {
                if (Device_Objects_Property_List_Member(
                        wp_data->object_type, wp_data->object_instance,
                        wp_data->object_property)) {
                    /* this property is not writable */
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
                } else {
                    /* this property is not supported */
                    wp_data->error_class = ERROR_CLASS_PROPERTY;
                    wp_data->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
                }
            }
        } else {
            wp_data->error_class = ERROR_CLASS_OBJECT;
            wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        }
    } else {
        wp_data->error_class = ERROR_CLASS_OBJECT;
        wp_data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return (status);
}

/** Current nesting depth of Device_Write_Property() */
static unsigned Write_Property_Nesting;

/** Looks up the requested Object and Property, and set the new Value in it,
 *  if allowed.
 * If the Object or Property can't be found, sets the error class and code.
 * Objects that write to other objects, such as Channel and Timer, call this
 * function recursively. Nesting deeper than BACNET_WRITE_PROPERTY_NESTING_MAX
 * is refused to prevent stack exhaustion from a chain of objects.
 * @ingroup ObjIntf
 *
 * @param wp_data [in,out] Structure with the desired Object and Property info
 *              and new Value on entry, and APDU message on return.
 * @return True on success, else False if there is an error.
 */
bool Device_Write_Property(BACNET_WRITE_PROPERTY_DATA *wp_data)
{
    bool status;

    if (wp_data == NULL) {
        return false;
    }
    if (Write_Property_Nesting >= BACNET_WRITE_PROPERTY_NESTING_MAX) {
        wp_data->error_class = ERROR_CLASS_OBJECT;
        wp_data->error_code = ERROR_CODE_BUSY;
        return false;
    }
    Write_Property_Nesting++;
    status = Device_Write_Property_Object(wp_data);
    Write_Property_Nesting--;

    return status;
}

/**
 * @brief Set the callback for a Add_List_Element successful operation
 * @param cb [in] The function to be called, or NULL to disable
 */
void Device_Add_List_Element_Callback_Set(list_element_function cb)
{
    Device_Add_List_Element_Callback = cb;
}

/**
 * @brief AddListElement from an object list property
 * @param list_element [in] Pointer to the BACnet_List_Element_Data structure,
 * which is packed with the information from the request.
 * @return The length of the apdu encoded or #BACNET_STATUS_ERROR or
 * #BACNET_STATUS_ABORT or #BACNET_STATUS_REJECT.
 */
int Device_Add_List_Element(BACNET_LIST_ELEMENT_DATA *list_element)
{
    int status = BACNET_STATUS_ERROR;
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(list_element->object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(list_element->object_instance)) {
            if (pObject->Object_Add_List_Element) {
                status = pObject->Object_Add_List_Element(list_element);
                if (status) {
                    if (Device_Add_List_Element_Callback) {
                        (void)Device_Add_List_Element_Callback(list_element);
                    }
                }
            } else {
                list_element->error_class = ERROR_CLASS_PROPERTY;
                list_element->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            }
        } else {
            list_element->error_class = ERROR_CLASS_OBJECT;
            list_element->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        }
    } else {
        list_element->error_class = ERROR_CLASS_OBJECT;
        list_element->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/**
 * @brief Set the callback for a Remove_List_Element successful operation
 * @param cb [in] The function to be called, or NULL to disable
 */
void Device_Remove_List_Element_Callback_Set(list_element_function cb)
{
    Device_Remove_List_Element_Callback = cb;
}

/**
 * @brief RemoveListElement from an object list property
 * @param list_element [in] Pointer to the BACnet_List_Element_Data structure,
 * which is packed with the information from the request.
 * @return The length of the apdu encoded or #BACNET_STATUS_ERROR or
 * #BACNET_STATUS_ABORT or #BACNET_STATUS_REJECT.
 */
int Device_Remove_List_Element(BACNET_LIST_ELEMENT_DATA *list_element)
{
    int status = BACNET_STATUS_ERROR;
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(list_element->object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(list_element->object_instance)) {
            if (pObject->Object_Remove_List_Element) {
                status = pObject->Object_Remove_List_Element(list_element);
                if (status) {
                    if (Device_Remove_List_Element_Callback) {
                        (void)Device_Remove_List_Element_Callback(list_element);
                    }
                }
            } else {
                list_element->error_class = ERROR_CLASS_PROPERTY;
                list_element->error_code = ERROR_CODE_WRITE_ACCESS_DENIED;
            }
        } else {
            list_element->error_class = ERROR_CLASS_OBJECT;
            list_element->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        }
    } else {
        list_element->error_class = ERROR_CLASS_OBJECT;
        list_element->error_code = ERROR_CODE_UNKNOWN_OBJECT;
    }

    return status;
}

/** Looks up the requested Object, and fills the Property Value list.
 * If the Object or Property can't be found, returns false.
 * @ingroup ObjHelpers
 * @param [in] The object type to be looked up.
 * @param [in] The object instance number to be looked up.
 * @param [out] The value list
 * @return True if the object instance supports this feature
 *         and was encoded correctly
 */
bool Device_Encode_Value_List(
    BACNET_OBJECT_TYPE object_type,
    uint32_t object_instance,
    BACNET_PROPERTY_VALUE *value_list)
{
    bool status = false; /* Ever the pessimist! */
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(object_instance)) {
            if (pObject->Object_Value_List) {
                status =
                    pObject->Object_Value_List(object_instance, value_list);
            }
        }
    }

    return (status);
}

/** Checks the COV flag in the requested Object
 * @ingroup ObjHelpers
 * @param [in] The object type to be looked up.
 * @param [in] The object instance to be looked up.
 * @return True if the COV flag is set
 */
bool Device_COV(BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    bool status = false; /* Ever the pessamist! */
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(object_instance)) {
            if (pObject->Object_COV) {
                status = pObject->Object_COV(object_instance);
            }
        }
    }

    return (status);
}

/** Clears the COV flag in the requested Object
 * @ingroup ObjHelpers
 * @param [in] The object type to be looked up.
 * @param [in] The object instance to be looked up.
 */
void Device_COV_Clear(BACNET_OBJECT_TYPE object_type, uint32_t object_instance)
{
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(object_instance)) {
            if (pObject->Object_COV_Clear) {
                pObject->Object_COV_Clear(object_instance);
            }
        }
    }
}

static unsigned Device_Create_Object_List_Max_Count =
    BACNET_CREATE_OBJECT_LIST_MAX;
static unsigned Device_Create_Object_Type_Max_Count =
    BACNET_CREATE_OBJECT_TYPE_MAX;
static create_object_approve_function Device_Create_Object_Callback;

/**
 * @brief Get the maximum number of objects allowed in the Device Object_List
 *  when dynamically creating objects.
 * @return maximum number of objects allowed in the Device Object_List
 */
unsigned Device_Create_Object_List_Max(void)
{
    return Device_Create_Object_List_Max_Count;
}

/**
 * @brief Set the maximum number of objects allowed in the Device Object_List
 *  when dynamically creating objects.
 * @param max_count [in] maximum total object count (0 disables CreateObject)
 */
void Device_Create_Object_List_Max_Set(unsigned max_count)
{
    Device_Create_Object_List_Max_Count = max_count;
}

/**
 * @brief Get the maximum number of objects of a single type allowed
 *  when dynamically creating objects.
 * @return maximum number of objects allowed per object type
 */
unsigned Device_Create_Object_Type_Max(void)
{
    return Device_Create_Object_Type_Max_Count;
}

/**
 * @brief Set the maximum number of objects of a single type allowed
 *  when dynamically creating objects.
 * @param max_count [in] maximum object count per type (0 disables CreateObject)
 */
void Device_Create_Object_Type_Max_Set(unsigned max_count)
{
    Device_Create_Object_Type_Max_Count = max_count;
}

/**
 * @brief Set an optional callback to approve or reject CreateObject requests.
 * @param cb [in] callback returning true to allow creation, false to reject
 */
void Device_Create_Object_Callback_Set(create_object_approve_function cb)
{
    Device_Create_Object_Callback = cb;
}

/**
 * @brief Check whether device and per-type capacity allow creating an object.
 * @param pObject [in] object function table entry for the target object type
 * @return true if capacity permits creating a new object, false otherwise
 */
static bool
Device_Create_Object_Space_Available(const struct object_functions *pObject)
{
    if ((pObject == NULL) || (pObject->Object_Count == NULL)) {
        return false;
    }
    if (Device_Object_List_Count() >= Device_Create_Object_List_Max_Count) {
        return false;
    }
    if (pObject->Object_Count() >= Device_Create_Object_Type_Max_Count) {
        return false;
    }

    return true;
}

/**
 * @brief Creates a child object, if supported
 * @ingroup ObjHelpers
 * @param data - CreateObject data, including error codes if failures
 * @return true if object has been created
 */
bool Device_Create_Object(BACNET_CREATE_OBJECT_DATA *data)
{
    bool status = false;
    struct object_functions *pObject = NULL;
    bool object_exists = false;
    bool object_supported = false;
    bool space_available = false;

    if (!data) {
        return false;
    }
    Device_Backup_Failure_Timeout_Restart();
    pObject = Device_Object_Functions_Find(data->object_type);
    if (pObject != NULL) {
        if (pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(data->object_instance)) {
            object_exists = true;
        }
        object_supported = true;
        space_available = Device_Create_Object_Space_Available(pObject);
        status = create_object_bounded_process(
            data, object_supported, object_exists, space_available,
            Device_Create_Object_Callback, pObject->Object_Create,
            pObject->Object_Delete, pObject->Object_Write_Property);
    } else {
        /* fill in the error values */
        status = create_object_bounded_process(
            data, object_supported, object_exists, space_available, NULL, NULL,
            NULL, NULL);
    }
    if (status) {
        Device_Inc_Database_Revision();
    }

    return status;
}

/**
 * @brief Deletes a child object, if supported
 * @ingroup ObjHelpers
 * @param data - DeleteObject data, including error codes if failures
 * @return true if object has been deleted
 */
bool Device_Delete_Object(BACNET_DELETE_OBJECT_DATA *data)
{
    bool status = false;
    struct object_functions *pObject = NULL;

    Device_Backup_Failure_Timeout_Restart();
    pObject = Device_Object_Functions_Find(data->object_type);
    if (pObject != NULL) {
        if (!pObject->Object_Delete) {
            /*  The device supports the object type
                but does not support the deletion of the
                object for some reason.*/
            data->error_class = ERROR_CLASS_OBJECT;
            data->error_code = ERROR_CODE_OBJECT_DELETION_NOT_PERMITTED;
        } else if (
            pObject->Object_Valid_Instance &&
            pObject->Object_Valid_Instance(data->object_instance)) {
            /* The object being deleted must already exist */
            status = pObject->Object_Delete(data->object_instance);
            if (status) {
                Device_Inc_Database_Revision();
            } else {
                /* The object exists but cannot be deleted. */
                data->error_class = ERROR_CLASS_OBJECT;
                data->error_code = ERROR_CODE_OBJECT_DELETION_NOT_PERMITTED;
            }
        } else {
            /* The object to be deleted does not exist. */
            data->error_class = ERROR_CLASS_OBJECT;
            data->error_code = ERROR_CODE_UNKNOWN_OBJECT;
        }
    } else {
        /* The device does not support the specified object type. */
        data->error_class = ERROR_CLASS_OBJECT;
        data->error_code = ERROR_CODE_UNSUPPORTED_OBJECT_TYPE;
    }

    return status;
}

/**
 * @brief Loops through all the children objects and deletes them,
 *  if DeleteObject service is supported by the object type.
 *  Skips the Device object itself and any configuration files.
 */
void Device_Delete_Objects(void)
{
    struct object_functions *pObject = NULL;
    uint32_t instance = 0;
    unsigned count = 0;

    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        if (pObject->Object_Type == OBJECT_DEVICE) {
            pObject++;
            continue;
        }
        count = 0;
        if (pObject->Object_Count) {
            count = pObject->Object_Count();
        }
        while (count) {
            count--;
            if ((pObject->Object_Delete) &&
                (pObject->Object_Index_To_Instance)) {
                instance = pObject->Object_Index_To_Instance(count);
                /* keep Backup-Restore Configuration files */
                if (pObject->Object_Type == OBJECT_FILE) {
                    if (Device_Is_Configuration_File(instance)) {
                        continue;
                    }
                }
                pObject->Object_Delete(instance);
            }
        }
        pObject++;
    }
}

#if defined BACNET_BACKUP_RESTORE
struct device_backup_write_context {
    uint32_t file_instance;
    int32_t offset;
    BACNET_OBJECT_TYPE object_type;
    uint32_t object_instance;
    bool write_failed;
};

static bool
device_backup_record_write(const uint8_t *apdu, size_t apdu_len, void *context)
{
    struct device_backup_write_context *ctx =
        (struct device_backup_write_context *)context;
    uint32_t bytes_written = 0;

    if (!ctx || !apdu || (apdu_len == 0)) {
        return false;
    }
    bytes_written = bacfile_write_offset(
        ctx->file_instance, ctx->offset, apdu, (uint32_t)apdu_len);
    if (bytes_written != (uint32_t)apdu_len) {
        LOG_FPRINTF(
            DEBUG_LOG_ERROR, stderr,
            "Device_Start_Backup: wrote %u of %u bytes to "
            "backup file %u for object %u:%u\n",
            bytes_written, (unsigned)apdu_len, ctx->file_instance,
            ctx->object_type, ctx->object_instance);
        ctx->write_failed = true;
        return false;
    }
    LOG_FPRINTF(
        DEBUG_LOG_DEBUG, stderr,
        "Device_Start_Backup: wrote %u bytes to "
        "backup file %u at offset %u for object %u:%u\n",
        bytes_written, ctx->file_instance, (unsigned)ctx->offset,
        ctx->object_type, ctx->object_instance);
    ctx->offset += (int32_t)bytes_written;

    return true;
}
#endif

/**
 * @brief Loop through the Device object-list property and export to
 *  a file as BACnet CreateObject services with List of Initial Values
 *  for every writable property
 * @note An object whose writable properties exceed one APDU is written as
 *  multiple CreateObject records. The backup state is BACKUP_FAILURE when a
 *  single property value does not fit in one APDU record, or when the backup
 *  file does not store every byte of a record. A backup does not report
 *  success with an incomplete image (ANSI/ASHRAE 135-2024 Clause 19,
 *  Preparation for Backup).
 */
void Device_Start_Backup(void)
{
#if defined BACNET_BACKUP_RESTORE
    size_t i = 0;
    uint32_t object_count = 0;
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    uint32_t object_instance = 0;
    const int32_t *writable_properties = NULL;
    struct special_property_list_t property_list = { 0 };
    uint8_t object_apdu[MAX_APDU] = { 0 };
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    struct device_backup_write_context write_ctx = { 0 };
    bool status = false;
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();
    uint32_t *configuration_files = Device_Configuration_Files_Value();

    write_ctx.file_instance = configuration_files[0];
    write_ctx.offset = 0;
    object_count = Device_Object_List_Count();
    LOG_FPRINTF(
        DEBUG_LOG_DEBUG, stderr,
        "Device_Start_Backup: found %u objects to backup\n", object_count);
    for (i = 0; i < object_count; i++) {
        /* get the object type and instance from the device object list */
        status = Device_Object_List_Identifier(
            (uint32_t)(i + 1), &object_type, &object_instance);
        if (status) {
            Device_Objects_Property_List(
                object_type, object_instance, &property_list);
            (void)Device_Objects_Writable_Property_List(
                object_type, object_instance, &writable_properties);
            create_data.object_type = object_type;
            create_data.object_instance = object_instance;
            create_data.application_data_len = 0;
            write_ctx.object_type = object_type;
            write_ctx.object_instance = object_instance;
            write_ctx.write_failed = false;
            if (!create_object_writable_properties_records_encode(
                    object_apdu, sizeof(object_apdu), &create_data,
                    property_list.Required.pList, property_list.Optional.pList,
                    property_list.Proprietary.pList, writable_properties,
                    Device_Read_Property, device_backup_record_write,
                    &write_ctx)) {
                if (!write_ctx.write_failed) {
                    LOG_FPRINTF(
                        DEBUG_LOG_ERROR, stderr,
                        "Device_Start_Backup: unable to encode object %u:%u\n",
                        object_type, object_instance);
                }
                *backup_state = BACKUP_STATE_BACKUP_FAILURE;
                return;
            }
        }
    }
    *backup_state = BACKUP_STATE_PERFORMING_A_BACKUP;
#endif
}

/**
 * @brief Create files for backup and restore, if supported, and set the state
 * to performing a restore
 */
void Device_Start_Restore(void)
{
#if defined BACNET_BACKUP_RESTORE
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();

    *backup_state = BACKUP_STATE_PERFORMING_A_RESTORE;
#endif
}

/**
 * @brief Loop through the Device object-list property and export to
 *  a file as BACnet CreateObject services with List of Initial Values
 *  for every writable property
 */
void Device_End_Restore(void)
{
#if defined BACNET_BACKUP_RESTORE
    BACNET_DATE_TIME bdateTime = { 0 };
    BACNET_CREATE_OBJECT_DATA create_data = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    int32_t apdu_len = 0, offset = 0, file_size = 0;
    int decoded_len = 0;
    BACNET_BACKUP_STATE *backup_state = Device_Backup_State_Value();
    BACNET_TIMESTAMP *last_restore_time = Device_Last_Restore_Time_Value();
    uint32_t *configuration_files = Device_Configuration_Files_Value();

    /* create objects from the backup file */
    file_size = bacfile_file_size(configuration_files[0]);
    while (offset < file_size) {
        apdu_len = bacfile_read_offset(
            configuration_files[0], offset, &apdu[0], sizeof(apdu));
        if (apdu_len > 0) {
            decoded_len = create_object_decode_service_request(
                apdu, apdu_len, &create_data);
            if (decoded_len > 0) {
                if (offset == 0) {
                    /* delete all existing objects before restore
                       after the first record is successfully decoded */
                    Device_Delete_Objects();
                }
                offset += decoded_len;
                create_data.error_class = ERROR_CLASS_PROPERTY;
                create_data.error_code = ERROR_CODE_SUCCESS;
                create_data.continue_on_error = true;
                if (Device_Create_Object(&create_data)) {
                    /* object created and initialized successfully */
                } else {
                    *backup_state = BACKUP_STATE_RESTORE_FAILURE;
                    /* error creating object - keep going */
                }
            } else {
                *backup_state = BACKUP_STATE_RESTORE_FAILURE;
                /* error while decoding object  */
                break;
            }
        } else {
            *backup_state = BACKUP_STATE_RESTORE_FAILURE;
            /* error while reading file  */
            break;
        }
    }
    if (*backup_state != BACKUP_STATE_RESTORE_FAILURE) {
        datetime_local(&bdateTime.date, &bdateTime.time, NULL, NULL);
        bacapp_timestamp_datetime_set(last_restore_time, &bdateTime);
        *backup_state = BACKUP_STATE_IDLE;
    }
#endif
}

#if defined(INTRINSIC_REPORTING)
/**
 * @brief Run intrinsic reporting for each object of the current device
 */
static void device_local_reporting_objects(void)
{
    struct object_functions *pObject = NULL;
    uint32_t objects_count = 0;
    uint32_t object_instance = 0;
    BACNET_OBJECT_TYPE object_type = OBJECT_NONE;
    uint32_t idx = 0;

    objects_count = Device_Object_List_Count();
    for (idx = 1; idx <= objects_count; idx++) {
        Device_Object_List_Identifier(idx, &object_type, &object_instance);
        pObject = Device_Object_Functions_Find(object_type);
        if (pObject != NULL) {
            if (pObject->Object_Valid_Instance &&
                pObject->Object_Valid_Instance(object_instance)) {
                if (pObject->Object_Intrinsic_Reporting) {
                    pObject->Object_Intrinsic_Reporting(object_instance);
                }
            }
        }
    }
}

void Device_local_reporting(void)
{
#ifdef BAC_ROUTING
    uint16_t dev_id = 0;
    uint16_t current_dev_id = 0;

    if (Device_Router_Mode) {
        current_dev_id = Routed_Device_Object_Index();
        for (dev_id = 0; dev_id < Get_Num_Managed_Devices(); dev_id++) {
            Set_Routed_Device_Object_Index(dev_id);
            device_local_reporting_objects();
        }
        Set_Routed_Device_Object_Index(current_dev_id);
    } else {
        /* This device is not a gateway. Scan its objects once. */
        device_local_reporting_objects();
    }
#else
    device_local_reporting_objects();
#endif
}
#endif

/** Looks up the requested Object to see if the functionality is supported.
 * @ingroup ObjHelpers
 * @param [in] The object type to be looked up.
 * @return True if the object instance supports this feature.
 */
bool Device_Value_List_Supported(BACNET_OBJECT_TYPE object_type)
{
    bool status = false; /* Ever the pessamist! */
    struct object_functions *pObject = NULL;

    pObject = Device_Object_Functions_Find(object_type);
    if (pObject != NULL) {
        if (pObject->Object_Value_List) {
            status = true;
        }
    }

    return (status);
}

/**
 * @brief Get the Device object functions table
 * @return the Device object function table
 */
struct object_functions *Device_Object_Functions(void)
{
    return Object_Table;
}

/** Initialize the Device Object.
 Initialize the group of object helper functions for any supported Object.
 Initialize each of the Device Object child Object instances.
 * @ingroup ObjIntf
 * @param object_table [in,out] array of structure with object functions.
 *  Each Child Object must provide some implementation of each of these
 *  functions in order to properly support the default handlers.
 */
void Device_Init(object_functions_t *object_table)
{
    struct object_functions *pObject = NULL;
    characterstring_init_ansi(&My_Object_Name, "SimpleServer");
    datetime_init();
    if (object_table) {
        Device_Object_Functions_Init(object_table);
    } else {
        Device_Object_Functions_Init(&Default_Object_Table[0]);
    }
    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        if (pObject->Object_Init) {
            pObject->Object_Init();
        }
        pObject++;
    }
#if (BACNET_PROTOCOL_REVISION >= 14)
    /* link WriteProperty to Channel object for members */
    Channel_Write_Property_Internal_Callback_Set(Device_Write_Property);
#endif
    /* link ReadProperty and WriteProperty to Loop object for references */
    Loop_Read_Property_Internal_Callback_Set(Device_Read_Property);
    Loop_Write_Property_Internal_Callback_Set(Device_Write_Property);
    /* link ReadProperty to Averaging object for sampled references */
    Averaging_Read_Property_Internal_Callback_Set(Device_Read_Property);
#if BACNET_EXCEPTION_SCHEDULE_SIZE
    /* link ReadProperty to Schedule object for Exception_Schedule
       CalendarReference lookups */
    Schedule_Read_Property_Internal_Callback_Set(Device_Read_Property);
#endif
    /* link WriteProperty to Schedule object for
       List_Of_Object_Property_References */
    Schedule_Write_Property_Internal_Callback_Set(Device_Write_Property);
#if (BACNET_PROTOCOL_REVISION >= 17)
    /* link WriteProperty to Timer object for references */
    Timer_Write_Property_Internal_Callback_Set(Device_Write_Property);
#endif
    /* link WriteProperty to Command object for action execution */
    Command_Write_Property_Internal_Callback_Set(Device_Write_Property);
    Reinitialize_Data.State = BACNET_REINIT_IDLE;
    Reinitialize_Data.Password = "filister";
}

bool DeviceGetRRInfo(
    BACNET_READ_RANGE_DATA *pRequest, /* Info on the request */
    RR_PROP_INFO *pInfo)
{ /* Where to put the response */
    bool status = false; /* return value */

    switch (pRequest->object_property) {
        case PROP_VT_CLASSES_SUPPORTED:
        case PROP_ACTIVE_VT_SESSIONS:
        case PROP_LIST_OF_SESSION_KEYS:
        case PROP_TIME_SYNCHRONIZATION_RECIPIENTS:
        case PROP_MANUAL_SLAVE_ADDRESS_BINDING:
        case PROP_SLAVE_ADDRESS_BINDING:
        case PROP_RESTART_NOTIFICATION_RECIPIENTS:
        case PROP_UTC_TIME_SYNCHRONIZATION_RECIPIENTS:
            pInfo->RequestTypes = RR_BY_POSITION;
            pRequest->error_class = ERROR_CLASS_PROPERTY;
            if (pRequest->array_index == BACNET_ARRAY_ALL) {
                pRequest->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            } else {
                pRequest->error_code = ERROR_CODE_PROPERTY_IS_NOT_AN_ARRAY;
            }
            break;

        case PROP_DEVICE_ADDRESS_BINDING:
            pInfo->RequestTypes = RR_BY_POSITION;
            pInfo->Handler = rr_address_list_encode;
            status = true;
            break;

        case PROP_ACTIVE_COV_SUBSCRIPTIONS:
            pInfo->RequestTypes = RR_BY_POSITION;
            pRequest->error_class = ERROR_CLASS_PROPERTY;
            if (pRequest->array_index == BACNET_ARRAY_ALL) {
                pRequest->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
            } else {
                pRequest->error_code = ERROR_CODE_PROPERTY_IS_NOT_AN_ARRAY;
            }
            break;
        default:
            pRequest->error_class = ERROR_CLASS_SERVICES;
            pRequest->error_code = ERROR_CODE_PROPERTY_IS_NOT_A_LIST;
            if (pRequest->array_index == BACNET_ARRAY_ALL) {
                pRequest->error_code = ERROR_CODE_UNKNOWN_PROPERTY;
                pRequest->error_class = ERROR_CLASS_PROPERTY;
            }
            break;
    }

    return status;
}

/**
 * @brief Updates all the object timers with elapsed milliseconds
 * @param milliseconds - number of milliseconds elapsed
 */
void Device_Timer(uint16_t milliseconds)
{
    struct object_functions *pObject;
    unsigned count = 0;
    uint32_t instance;

#ifdef BAC_ROUTING
    uint16_t dev_id = 0;
    uint16_t current_dev_id = Routed_Device_Object_Index();

    if (Device_Router_Mode) {
        for (dev_id = 0; dev_id < Get_Num_Managed_Devices(); dev_id++) {
            Set_Routed_Device_Object_Index(dev_id);
            Device_Backup_Failure_Timeout_Countdown(milliseconds);
            pObject = Object_Table;
            while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
                count = 0;
                if (pObject->Object_Count) {
                    count = pObject->Object_Count();
                }
                while (count) {
                    count--;
                    if ((pObject->Object_Timer) &&
                        (pObject->Object_Index_To_Instance)) {
                        instance = pObject->Object_Index_To_Instance(count);
                        pObject->Object_Timer(instance, milliseconds);
                    }
                }
                pObject++;
            }
        }
        Set_Routed_Device_Object_Index(current_dev_id);
    } else {
        Device_Backup_Failure_Timeout_Countdown(milliseconds);
        pObject = Object_Table;
        while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
            count = 0;
            if (pObject->Object_Count) {
                count = pObject->Object_Count();
            }
            while (count) {
                count--;
                if ((pObject->Object_Timer) &&
                    (pObject->Object_Index_To_Instance)) {
                    instance = pObject->Object_Index_To_Instance(count);
                    pObject->Object_Timer(instance, milliseconds);
                }
            }
            pObject++;
        }
    }
#else
    Device_Backup_Failure_Timeout_Countdown(milliseconds);
    pObject = Object_Table;
    while (pObject->Object_Type < MAX_BACNET_OBJECT_TYPE) {
        count = 0;
        if (pObject->Object_Count) {
            count = pObject->Object_Count();
        }
        while (count) {
            count--;
            if ((pObject->Object_Timer) &&
                (pObject->Object_Index_To_Instance)) {
                instance = pObject->Object_Index_To_Instance(count);
                pObject->Object_Timer(instance, milliseconds);
            }
        }
        pObject++;
    }
#endif
}

#ifdef BAC_ROUTING
/****************************************************************************
 ************* BACnet Routing Functionality (Optional) **********************
 ****************************************************************************
 * The supporting functions are located in gw_device.c, except for those
 * that need access to local data in this file.
 ****************************************************************************/

/** Initialize the first of our array of Devices with the main Device's
 * information, and then swap out some of the Device object functions and
 * replace with ones appropriate for routing.
 * @ingroup ObjIntf
 * @param first_object_instance Set the first (gateway) Device to this
            instance number.
 */
void Routing_Device_Init(uint32_t first_object_instance)
{
    struct object_functions *pDevObject = NULL;
    Device_Router_Mode = true;

    /* Initialize with our preset strings */
    Routed_Device_Table_Reset();
    Add_Routed_Device(first_object_instance, &My_Object_Name, Description);

    /* Now substitute our routed versions of the main object functions. */
    pDevObject = Object_Table;
    pDevObject->Object_Index_To_Instance = Routed_Device_Index_To_Instance;
    pDevObject->Object_Valid_Instance =
        Routed_Device_Valid_Object_Instance_Number;
    pDevObject->Object_Name = Routed_Device_Name;
    pDevObject->Object_Read_Property = Routed_Device_Read_Property_Local;
    pDevObject->Object_Write_Property = Routed_Device_Write_Property_Local;
}

#endif /* BAC_ROUTING */
