/**
 * @file
 * @brief Helper Network port objects to implement secure connect attributes
 * @author Mikhail Antropov <michail.antropov@dsr-corporation.com>
 * @date December 2022
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_NETPORT_INTERNAL_H
#define BACNET_NETPORT_INTERNAL_H
#include <stdbool.h>
#include <stdint.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/basic/sys/keylist.h"
#include "bacnet/apdu.h"
#include "bacnet/datetime.h"
#include "bacnet/hostnport.h"
#include "bacnet/datalink/bsc/bsc-conf.h"
#include "bacnet/basic/object/sc_netport.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Support
   - SC_Hub_Function_Connection_Status
   - SC_Direct_Connect_Connection_Status
   - SC_FailedConnectionRequests
*/

typedef struct BACnetSCAttributes_T {
    BACNET_UNSIGNED_INTEGER Max_BVLC_Length_Accepted;
    BACNET_UNSIGNED_INTEGER Max_BVLC_Length_Accepted_dirty;
    BACNET_UNSIGNED_INTEGER Max_NPDU_Length_Accepted;
    BACNET_UNSIGNED_INTEGER Max_NPDU_Length_Accepted_dirty;
    char SC_Primary_Hub_URI[BACNET_URI_LENGTH];
    char SC_Primary_Hub_URI_dirty[BACNET_URI_LENGTH];
    char SC_Failover_Hub_URI[BACNET_URI_LENGTH];
    char SC_Failover_Hub_URI_dirty[BACNET_URI_LENGTH];
    BACNET_UNSIGNED_INTEGER SC_Minimum_Reconnect_Time;
    BACNET_UNSIGNED_INTEGER SC_Minimum_Reconnect_Time_dirty;
    BACNET_UNSIGNED_INTEGER SC_Maximum_Reconnect_Time;
    BACNET_UNSIGNED_INTEGER SC_Maximum_Reconnect_Time_dirty;
    BACNET_UNSIGNED_INTEGER SC_Connect_Wait_Timeout;
    BACNET_UNSIGNED_INTEGER SC_Connect_Wait_Timeout_dirty;
    BACNET_UNSIGNED_INTEGER SC_Disconnect_Wait_Timeout;
    BACNET_UNSIGNED_INTEGER SC_Disconnect_Wait_Timeout_dirty;
    BACNET_UNSIGNED_INTEGER SC_Heartbeat_Timeout;
    BACNET_UNSIGNED_INTEGER SC_Heartbeat_Timeout_dirty;
    BACNET_SC_HUB_CONNECTOR_STATE SC_Hub_Connector_State;
    uint32_t Operational_Certificate_File;
    /* Active PEM. The File object pathname is the dirty temp file. */
    char Operational_Certificate_File_Path[BACNET_SC_CERT_FILE_PATH_SIZE];
    uint32_t Issuer_Certificate_Files[BACNET_ISSUER_CERT_FILE_MAX];
    char Issuer_Certificate_File_Path[BACNET_ISSUER_CERT_FILE_MAX]
                                     [BACNET_SC_CERT_FILE_PATH_SIZE];
    uint32_t Certificate_Signing_Request_File;
    /* Set when apply copies a certificate file. The datalink reloads it. */
    bool Certificate_File_Reload;
    /* the pending (dirty) parameters were set from the active values */
    bool Pending_Params_Valid;
    /* A discard and its rollback failed, so a dirty certificate file can be
       incomplete. Do not activate it. */
    bool Dirty_Files_Invalid;
    /* An activation and its rollback failed, so a live certificate file can be
       incomplete. Do not reload until the live files are restored. */
    bool Live_Files_Invalid;
    /* Optional params */
#ifdef BACNET_SECURE_CONNECT_ROUTING_TABLE
    OS_Keylist Routing_Table;
#endif /* BACNET_SECURE_CONNECT_ROUTING_TABLE */
#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    BACNET_SC_HUB_CONNECTION_STATUS SC_Primary_Hub_Connection_Status;
    BACNET_SC_HUB_CONNECTION_STATUS SC_Failover_Hub_Connection_Status;
    bool SC_Hub_Function_Enable;
    bool SC_Hub_Function_Enable_dirty;
    char SC_Hub_Function_Accept_URIs
        [BACNET_SC_HUB_URI_MAX * (BACNET_URI_LENGTH + 1)];
    char SC_Hub_Function_Accept_URIs_dirty
        [BACNET_SC_HUB_URI_MAX * (BACNET_URI_LENGTH + 1)];
    char SC_Hub_Function_Binding[BACNET_BINDING_STRING_LENGTH];
    char SC_Hub_Function_Binding_dirty[BACNET_BINDING_STRING_LENGTH];
    BACNET_SC_HUB_FUNCTION_CONNECTION_STATUS
    SC_Hub_Function_Connection_Status
        [BSC_CONF_HUB_FUNCTION_CONNECTION_STATUS_MAX_NUM];
    uint8_t SC_Hub_Function_Connection_Status_Count;
    uint16_t Hub_Server_Port;
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    bool SC_Direct_Connect_Initiate_Enable;
    bool SC_Direct_Connect_Initiate_Enable_dirty;
    bool SC_Direct_Connect_Accept_Enable;
    bool SC_Direct_Connect_Accept_Enable_dirty;
    char SC_Direct_Connect_Accept_URIs
        [BACNET_SC_DIRECT_ACCEPT_URI_MAX * (BACNET_URI_LENGTH + 1)];
    char SC_Direct_Connect_Accept_URIs_dirty
        [BACNET_SC_DIRECT_ACCEPT_URI_MAX * (BACNET_URI_LENGTH + 1)];
    char SC_Direct_Connect_Binding[BACNET_BINDING_STRING_LENGTH];
    char SC_Direct_Connect_Binding_dirty[BACNET_BINDING_STRING_LENGTH];
    BACNET_SC_DIRECT_CONNECTION_STATUS SC_Direct_Connect_Connection_Status
        [BSC_CONF_NODE_SWITCH_CONNECTION_STATUS_MAX_NUM];
    uint8_t SC_Direct_Connect_Connection_Status_Count;
    uint16_t Direct_Server_Port;
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */
    BACNET_SC_FAILED_CONNECTION_REQUEST SC_Failed_Connection_Requests
        [BSC_CONF_FAILED_CONNECTION_STATUS_MAX_NUM];
    uint8_t SC_Failed_Connection_Requests_Count;
    /* Local-only private key path; never exposed as a BACnet File object
       or Network_Port property (ANSI/ASHRAE 135-2024 AB.7.4.1.3). */
    char Certificate_Key_File_Path[BACNET_SC_CERT_FILE_PATH_SIZE];
    BACNET_UUID Local_UUID;
} BACNET_SC_PARAMS;

BACNET_SC_PARAMS *Network_Port_SC_Params(uint32_t object_instance);
void Network_Port_SC_Pending_Params_Apply(uint32_t object_instance);
void Network_Port_SC_Pending_Params_Discard(uint32_t object_instance);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* NETPORT_INTERNAL_H */
