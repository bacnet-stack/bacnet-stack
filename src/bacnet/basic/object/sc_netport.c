/**
 * @file
 * @brief Helper Network port objects for implement secure connect attributes
 * @author Mikhail Antropov <michail.antropov@dsr-corporation.com>
 * @date June 2022
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <bacnet/config.h>
#include <bacnet/basic/binding/address.h>
#include <bacnet/bacdef.h>
#include <bacnet/bacapp.h>
#include <bacnet/bacint.h>
#include <bacnet/bacstr.h>
#include <bacnet/bacdcode.h>
#include <bacnet/npdu.h>
#include <bacnet/apdu.h>
#include <bacnet/datalink/datalink.h>
#include <bacnet/basic/object/device.h>
#include <bacnet/basic/sys/debug.h>
#include <bacnet/basic/sys/filename.h>
#include <bacnet/timestamp.h>
/* me */
#include <bacnet/basic/object/bacfile.h>
#include <bacnet/basic/object/netport.h>
#include <bacnet/basic/object/sc_netport.h>
#include <bacnet/basic/object/netport_internal.h>
#include <bacnet/datalink/bsc/bsc-util.h>

#define SC_MIN_RECONNECT_MIN 2
#define SC_MIN_RECONNECT_MAX 300

#define SC_MAX_RECONNECT_MIN 2
#define SC_MAX_RECONNECT_MAX 600

#define SC_WAIT_CONNECT_MIN 5
#define SC_WAIT_CONNECT_MAX 300

/* Designed maximum for one certificate File object. Apply and discard
   copy at most this many octets. A larger AtomicWriteFile is FILE_FULL
   (135-2024 Clause 14.2). */
#define SC_CERT_FILE_COPY_MAX 65536U
/* Discard can restore a leftover dirty file past the designed copy
   limit. Keep that backup bounded so a huge leftover cannot exhaust
   memory. A larger leftover fails discard before any write. */
#define SC_CERT_FILE_BACKUP_MAX 1048576U

static void sc_binding_parse(char *str, uint16_t *port, char **ifname)
{
    char *p = NULL;

    *port = 0;
    *ifname = NULL;

    if (str != NULL) {
        for (p = str; (*p != 0) && (*p != BACNET_SC_BINDING_SEPARATOR); ++p)
            ;

        if (p != str) {
            if (*p == BACNET_SC_BINDING_SEPARATOR) {
                *p = 0;
                *port = (uint16_t)strtol(p + 1, NULL, 0);
                *ifname = (char *)str;
            } else {
                *port = (uint16_t)strtol(str, NULL, 0);
                *ifname = NULL;
            }
        }
    }
}

BACNET_UNSIGNED_INTEGER
Network_Port_Max_BVLC_Length_Accepted(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER max_length = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        max_length = params->Max_BVLC_Length_Accepted;
    }

    return max_length;
}

bool Network_Port_Max_BVLC_Length_Accepted_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Max_BVLC_Length_Accepted = value;

    return true;
}

bool Network_Port_Max_BVLC_Length_Accepted_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Max_BVLC_Length_Accepted_dirty = value;

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_Max_NPDU_Length_Accepted(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER max_length = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        max_length = params->Max_NPDU_Length_Accepted;
    }

    return max_length;
}

bool Network_Port_Max_NPDU_Length_Accepted_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Max_NPDU_Length_Accepted = value;

    return true;
}

bool Network_Port_Max_NPDU_Length_Accepted_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Max_NPDU_Length_Accepted_dirty = value;

    return true;
}

bool Network_Port_SC_Primary_Hub_URI(
    uint32_t object_instance, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        status = characterstring_init_ansi(str, params->SC_Primary_Hub_URI);
    }

    return status;
}

const char *Network_Port_SC_Primary_Hub_URI_char(uint32_t object_instance)
{
    char *p = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params && params->SC_Primary_Hub_URI[0]) {
        p = params->SC_Primary_Hub_URI;
    }

    return p;
}

bool Network_Port_SC_Primary_Hub_URI_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Primary_Hub_URI, sizeof(params->SC_Primary_Hub_URI),
            "%s", str);
    } else {
        params->SC_Primary_Hub_URI[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Primary_Hub_URI_Dirty_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Primary_Hub_URI_dirty,
            sizeof(params->SC_Primary_Hub_URI_dirty), "%s", str);
    } else {
        params->SC_Primary_Hub_URI_dirty[0] = 0;
    }

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

bool Network_Port_SC_Failover_Hub_URI(
    uint32_t object_instance, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        status = characterstring_init_ansi(str, params->SC_Failover_Hub_URI);
    }

    return status;
}

const char *Network_Port_SC_Failover_Hub_URI_char(uint32_t object_instance)
{
    char *p = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params && params->SC_Failover_Hub_URI[0]) {
        p = params->SC_Failover_Hub_URI;
    }

    return p;
}

bool Network_Port_SC_Failover_Hub_URI_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Failover_Hub_URI, sizeof(params->SC_Failover_Hub_URI),
            "%s", str);
    } else {
        params->SC_Failover_Hub_URI[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Failover_Hub_URI_Dirty_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Failover_Hub_URI_dirty,
            sizeof(params->SC_Failover_Hub_URI_dirty), "%s", str);
    } else {
        params->SC_Failover_Hub_URI_dirty[0] = 0;
    }

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_SC_Minimum_Reconnect_Time(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER timeout = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        timeout = params->SC_Minimum_Reconnect_Time;
    }

    return timeout;
}

bool Network_Port_SC_Minimum_Reconnect_Time_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_MIN_RECONNECT_MIN) || (value > SC_MIN_RECONNECT_MAX)) {
        return false;
    }

    params->SC_Minimum_Reconnect_Time = value;

    return true;
}

bool Network_Port_SC_Minimum_Reconnect_Time_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_MIN_RECONNECT_MIN) || (value > SC_MIN_RECONNECT_MAX)) {
        return false;
    }

    params->SC_Minimum_Reconnect_Time_dirty = value;

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_SC_Maximum_Reconnect_Time(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER timeout = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        timeout = params->SC_Maximum_Reconnect_Time;
    }

    return timeout;
}

bool Network_Port_SC_Maximum_Reconnect_Time_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_MAX_RECONNECT_MIN) || (value > SC_MAX_RECONNECT_MAX)) {
        return false;
    }

    params->SC_Maximum_Reconnect_Time = value;

    return true;
}

bool Network_Port_SC_Maximum_Reconnect_Time_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_MAX_RECONNECT_MIN) || (value > SC_MAX_RECONNECT_MAX)) {
        return false;
    }

    params->SC_Maximum_Reconnect_Time_dirty = value;

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_SC_Connect_Wait_Timeout(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER timeout = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        timeout = params->SC_Connect_Wait_Timeout;
    }

    return timeout;
}

bool Network_Port_SC_Connect_Wait_Timeout_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_WAIT_CONNECT_MIN) || (value > SC_WAIT_CONNECT_MAX)) {
        return false;
    }

    params->SC_Connect_Wait_Timeout = value;

    return true;
}

bool Network_Port_SC_Connect_Wait_Timeout_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if ((value < SC_WAIT_CONNECT_MIN) || (value > SC_WAIT_CONNECT_MAX)) {
        return false;
    }

    params->SC_Connect_Wait_Timeout_dirty = value;

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_SC_Disconnect_Wait_Timeout(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER timeout = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        timeout = params->SC_Disconnect_Wait_Timeout;
    }

    return timeout;
}

bool Network_Port_SC_Disconnect_Wait_Timeout_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Disconnect_Wait_Timeout = value;

    return true;
}

bool Network_Port_SC_Disconnect_Wait_Timeout_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Disconnect_Wait_Timeout_dirty = value;

    return true;
}

BACNET_UNSIGNED_INTEGER
Network_Port_SC_Heartbeat_Timeout(uint32_t object_instance)
{
    BACNET_UNSIGNED_INTEGER timeout = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        timeout = params->SC_Heartbeat_Timeout;
    }

    return timeout;
}

bool Network_Port_SC_Heartbeat_Timeout_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Heartbeat_Timeout = value;

    return true;
}

bool Network_Port_SC_Heartbeat_Timeout_Dirty_Set(
    uint32_t object_instance, BACNET_UNSIGNED_INTEGER value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Heartbeat_Timeout_dirty = value;

    return true;
}

BACNET_SC_HUB_CONNECTOR_STATE
Network_Port_SC_Hub_Connector_State(uint32_t object_instance)
{
    BACNET_SC_HUB_CONNECTOR_STATE state =
        BACNET_SC_HUB_CONNECTOR_STATE_NO_HUB_CONNECTION;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        state = params->SC_Hub_Connector_State;
    }

    return state;
}

bool Network_Port_SC_Hub_Connector_State_Set(
    uint32_t object_instance, BACNET_SC_HUB_CONNECTOR_STATE value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Hub_Connector_State = value;

    return true;
}

uint32_t Network_Port_Operational_Certificate_File(uint32_t object_instance)
{
    uint32_t id = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        id = params->Operational_Certificate_File;
    }

    return id;
}

bool Network_Port_Operational_Certificate_File_Set(
    uint32_t object_instance, uint32_t value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Operational_Certificate_File = value;
    (void)bacfile_capacity_set(value, SC_CERT_FILE_COPY_MAX);

    return true;
}

uint32_t
Network_Port_Issuer_Certificate_File(uint32_t object_instance, uint8_t index)
{
    uint32_t id = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params && (index < BACNET_ISSUER_CERT_FILE_MAX)) {
        id = params->Issuer_Certificate_Files[index];
    }

    return id;
}

bool Network_Port_Issuer_Certificate_File_Set(
    uint32_t object_instance, uint8_t index, uint32_t value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params || (index >= BACNET_ISSUER_CERT_FILE_MAX)) {
        return false;
    }

    params->Issuer_Certificate_Files[index] = value;
    (void)bacfile_capacity_set(value, SC_CERT_FILE_COPY_MAX);

    return true;
}

/**
 * @brief Check whether a Network Port object is a BACnet/SC port.
 *  Network_Port_Type() returns PORT_TYPE_BSC_INTERIM for protocol revisions
 *  17 through 23. This function is correct for every protocol revision.
 * @param object_instance Network Port instance.
 * @return true when the port is a BACnet/SC port.
 */
bool Network_Port_Type_SC(uint32_t object_instance)
{
    return Network_Port_SC_Params(object_instance) != NULL;
}

/**
 * @brief Store a local certificate path and deny it as a BACnet File target.
 * @param dest Destination buffer.
 * @param dest_size Size of dest, including the NUL.
 * @param pathname Path to store, or NULL to clear.
 * @return true when dest was updated.
 */
static bool
sc_store_denied_path(char *dest, size_t dest_size, const char *pathname)
{
    size_t len = 0;

    if (!dest || (dest_size == 0)) {
        return false;
    }
    if (!pathname || (pathname[0] == '\0')) {
        dest[0] = '\0';
        return true;
    }
    len = strlen(pathname);
    if (len >= dest_size) {
        return false;
    }
    /* Register the denied path before the function stores it. */
    if (!filename_denied_path_add(pathname)) {
        return false;
    }
    memcpy(dest, pathname, len + 1U);

    return true;
}

const char *
Network_Port_Operational_Certificate_File_Path(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params) {
        return NULL;
    }

    return params->Operational_Certificate_File_Path;
}

bool Network_Port_Operational_Certificate_File_Path_Set(
    uint32_t object_instance, const char *pathname)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params) {
        return false;
    }

    return sc_store_denied_path(
        params->Operational_Certificate_File_Path,
        sizeof(params->Operational_Certificate_File_Path), pathname);
}

const char *Network_Port_Issuer_Certificate_File_Path(
    uint32_t object_instance, uint8_t index)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params || (index >= BACNET_ISSUER_CERT_FILE_MAX)) {
        return NULL;
    }

    return params->Issuer_Certificate_File_Path[index];
}

bool Network_Port_Issuer_Certificate_File_Path_Set(
    uint32_t object_instance, uint8_t index, const char *pathname)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params || (index >= BACNET_ISSUER_CERT_FILE_MAX)) {
        return false;
    }

    return sc_store_denied_path(
        params->Issuer_Certificate_File_Path[index],
        sizeof(params->Issuer_Certificate_File_Path[index]), pathname);
}

/**
 * @brief File object of a certificate slot.
 * @param object_instance Network Port instance.
 * @param slot 0 for the operational certificate, or 1 + the issuer index.
 * @return File object-instance, or BACNET_MAX_INSTANCE when it is unset.
 */
static uint32_t sc_certificate_slot_file(uint32_t object_instance, uint8_t slot)
{
    if (slot == 0) {
        return Network_Port_Operational_Certificate_File(object_instance);
    }

    return Network_Port_Issuer_Certificate_File(
        object_instance, (uint8_t)(slot - 1));
}

/**
 * @brief Live PEM pathname that the datalink loads for a certificate slot.
 *  When a slot has a live pathname, that file is the live PEM, and the File
 *  object pathname is the dirty temp file. A slot without one uses the File
 *  object directly. But when another slot of this port has the same File
 *  object and a live pathname, the File object holds staged data, so the
 *  slot uses that live PEM. Another port can use the same File object, so
 *  only the slots of this port are used.
 * @param object_instance Network Port instance.
 * @param slot 0 for the operational certificate, or 1 + the issuer index.
 * @param live_slot Receives the slot that has the live pathname, or the same
 *  slot when the function returns NULL. Can be NULL.
 * @return live pathname, or NULL when the datalink reads the File object.
 */
const char *Network_Port_SC_Certificate_Live_Path(
    uint32_t object_instance, uint8_t slot, uint8_t *live_slot)
{
    const uint8_t slot_max = 1 + BACNET_ISSUER_CERT_FILE_MAX;
    const char *pathname = NULL;
    uint32_t file_instance = 0;
    uint8_t i = 0;
    uint8_t n = 0;

    if (live_slot) {
        *live_slot = slot;
    }
    if (slot >= slot_max) {
        return NULL;
    }
    file_instance = sc_certificate_slot_file(object_instance, slot);
    /* 4194303 is not a File object (135-2024 Clause 12). */
    if (file_instance == BACNET_MAX_INSTANCE) {
        return NULL;
    }
    for (n = 0; n < slot_max; n++) {
        /* start with the slot itself */
        i = (uint8_t)((slot + n) % slot_max);
        if (sc_certificate_slot_file(object_instance, i) != file_instance) {
            continue;
        }
        if (i == 0) {
            pathname =
                Network_Port_Operational_Certificate_File_Path(object_instance);
        } else {
            pathname = Network_Port_Issuer_Certificate_File_Path(
                object_instance, (uint8_t)(i - 1));
        }
        if (pathname && (pathname[0] != '\0')) {
            if (live_slot) {
                *live_slot = i;
            }
            return pathname;
        }
    }

    return NULL;
}

/**
 * @brief Check if the datalink must reload the certificate files.
 * @param object_instance Network Port instance.
 * @return true when a reload is pending and possible. While a live file can
 *  be incomplete, the reload stays pending and this is false.
 */
bool Network_Port_SC_Certificate_File_Reload(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params) {
        return false;
    }

    return params->Certificate_File_Reload && !params->Live_Files_Invalid;
}

void Network_Port_SC_Certificate_File_Reload_Set(
    uint32_t object_instance, bool reload)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        params->Certificate_File_Reload = reload;
    }
}

/**
 * @brief Encode one BACnetARRAY property element; a function template
 * @param object_instance [in] BACnet network port object instance number
 * @param index [in] array index requested:
 *    0 to n for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for invalid array index
 */
int Network_Port_Issuer_Certificate_File_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = 0;
    uint32_t file_instance = 0;

    if (index >= BACNET_ISSUER_CERT_FILE_MAX) {
        apdu_len = BACNET_STATUS_ERROR;
    } else {
        file_instance =
            Network_Port_Issuer_Certificate_File(object_instance, index);
        apdu_len =
            encode_application_object_id(apdu, OBJECT_FILE, file_instance);
    }

    return apdu_len;
}

uint32_t Network_Port_Certificate_Signing_Request_File(uint32_t object_instance)
{
    uint32_t id = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        id = params->Certificate_Signing_Request_File;
    }

    return id;
}

bool Network_Port_Certificate_Signing_Request_File_Set(
    uint32_t object_instance, uint32_t value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->Certificate_Signing_Request_File = value;

    return true;
}

#ifdef BACNET_SECURE_CONNECT_ROUTING_TABLE

#if 0
/* This function will needed if the Network_Port_Routing_Table_Find()
    or Network_Port_Routing_Table_Get() will return individual fields,
     not the entire struct. */
static bool MAC_Address_Get(uint8_t network_type, uint8_t *mac,
    BACNET_OCTET_STRING *mac_address)
{
    bool status = false;
    uint8_t ip_mac[4 + 2] = { 0 };
    size_t mac_len = 0;

    switch (network_type) {
        case PORT_TYPE_ETHERNET:
            mac_len = 6;
            break;
        case PORT_TYPE_MSTP:
            mac_len = 1;
            break;
        case PORT_TYPE_BIP:
            memcpy(&ip_mac[0], mac, 4);
            /* convert port from host-byte-order to network-byte-order */
            encode_unsigned16(&ip_mac[4], *(uint16_t*)(mac + 4));
            mac = &ip_mac[0];
            mac_len = sizeof(ip_mac);
            break;
        case PORT_TYPE_BIP6:
            mac_len = 3;
            break;
        default:
            break;
    }
    if (mac) {
        status = octetstring_init(mac_address, mac, mac_len);
    }
    return status;
}
#endif

static bool MAC_Address_Set(
    uint8_t network_type, uint8_t *mac_dest, uint8_t *mac_src, uint8_t mac_len)
{
    bool status = false;
    size_t mac_size = 0;
    uint8_t ip_mac[4 + 2] = { 0 };

    switch (network_type) {
        case PORT_TYPE_ETHERNET:
            mac_size = 6;
            break;
        case PORT_TYPE_MSTP:
            mac_size = 1;
            break;
        case PORT_TYPE_BIP:
            memcpy(&ip_mac[0], mac_src, 4);
            /* convert port from host-byte-order to network-byte-order */
            decode_unsigned16(&mac_src[4], (uint16_t *)&ip_mac[4]);
            mac_src = &ip_mac[0];
            mac_len = sizeof(ip_mac);
            break;
        case PORT_TYPE_BIP6:
            mac_size = 3;
            break;
        default:
            break;
    }
    if (mac_src && mac_dest && (mac_len == mac_size)) {
        memcpy(mac_dest, mac_src, mac_size);
        status = true;
    }
    return status;
}

BACNET_ROUTER_ENTRY *Network_Port_Routing_Table_Find(
    uint32_t object_instance, uint16_t network_number)
{
    BACNET_ROUTER_ENTRY *entry = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return entry;
    }

    entry = Keylist_Data(params->Routing_Table, network_number);

    return entry;
}

BACNET_ROUTER_ENTRY *
Network_Port_Routing_Table_Get(uint32_t object_instance, uint8_t index)
{
    BACNET_ROUTER_ENTRY *entry = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return entry;
    }

    entry = Keylist_Data_Index(params->Routing_Table, index);

    return entry;
}

bool Network_Port_Routing_Table_Add(
    uint32_t object_instance,
    uint16_t network_number,
    uint8_t *mac,
    uint8_t mac_len,
    uint8_t status,
    uint8_t performance_index)
{
    int index;
    uint8_t network_type;
    BACNET_ROUTER_ENTRY *entry;
    BACNET_SC_PARAMS *params;

    params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }
    network_type = Network_Port_Type(object_instance);
    entry = calloc(1, sizeof(BACNET_ROUTER_ENTRY));
    if (!entry) {
        return false;
    }
    entry->Network_Number = network_number;
    MAC_Address_Set(network_type, entry->Mac_Address, mac, mac_len);
    entry->Status = status;
    entry->Performance_Index = performance_index;
    index = Keylist_Data_Add(params->Routing_Table, network_number, entry);
    if (index < 0) {
        free(entry);
        return false;
    }

    return true;
}

bool Network_Port_Routing_Table_Delete(
    uint32_t object_instance, uint16_t network_number)
{
    BACNET_ROUTER_ENTRY *entry;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    entry = Keylist_Data_Delete(params->Routing_Table, network_number);
    free(entry);

    return true;
}

bool Network_Port_Routing_Table_Delete_All(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (params->Routing_Table) {
        Keylist_Data_Free(params->Routing_Table);
        Keylist_Delete(params->Routing_Table);
    }
    params->Routing_Table = Keylist_Create();

    return true;
}

uint8_t Network_Port_Routing_Table_Count(uint32_t object_instance)
{
    uint8_t count = 0;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return 0;
    }

    count = Keylist_Count(params->Routing_Table);

    return count;
}

/**
 * @brief Handle a request to encode all the routing table entries
 * @param apdu [out] Buffer in which the APDU contents are built.
 * @param max_apdu [in] Max length of the APDU buffer.
 *
 * @return How many bytes were encoded in the buffer, or
 *   BACNET_STATUS_ABORT if the response would not fit within the buffer.
 */
int Network_Port_Routing_Table_Encode(
    uint32_t object_instance, uint8_t *apdu, int max_apdu)
{
    BACNET_ROUTER_ENTRY *entry = NULL;
    int apdu_len = 0;
    unsigned index = 0;
    unsigned size = 0;

    size = Network_Port_Routing_Table_Count(object_instance);
    for (index = 0; index < size; index++) {
        entry = Network_Port_Routing_Table_Get(object_instance, index);
        apdu_len += bacapp_encode_RouterEntry(NULL, entry);
    }
    if (apdu_len > max_apdu) {
        return BACNET_STATUS_ABORT;
    }
    apdu_len = 0;
    for (index = 0; index < size; index++) {
        entry = Network_Port_Routing_Table_Get(object_instance, index);
        apdu_len += bacapp_encode_RouterEntry(&apdu[apdu_len], entry);
    }

    return apdu_len;
}

#endif /* BACNET_SECURE_CONNECT_ROUTING_TABLE */

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0

BACNET_SC_HUB_CONNECTION_STATUS *
Network_Port_SC_Primary_Hub_Connection_Status(uint32_t object_instance)
{
    BACNET_SC_HUB_CONNECTION_STATUS *connection = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        connection = &params->SC_Primary_Hub_Connection_Status;
    }

    return connection;
}

bool Network_Port_SC_Primary_Hub_Connection_Status_Set(
    uint32_t object_instance,
    BACNET_SC_CONNECTION_STATE state,
    BACNET_DATE_TIME *connect_ts,
    BACNET_DATE_TIME *disconnect_ts,
    BACNET_ERROR_CODE error,
    const char *error_details)
{
    BACNET_SC_HUB_CONNECTION_STATUS *st;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    st = &params->SC_Primary_Hub_Connection_Status;
    st->State = state;
    st->Connect_Timestamp = *connect_ts;
    st->Disconnect_Timestamp = *disconnect_ts;
    st->Error = error;
    if (error_details) {
        bsc_copy_str(
            st->Error_Details, error_details, sizeof(st->Error_Details));
    } else {
        st->Error_Details[0] = 0;
    }

    return true;
}

BACNET_SC_HUB_CONNECTION_STATUS *
Network_Port_SC_Failover_Hub_Connection_Status(uint32_t object_instance)
{
    BACNET_SC_HUB_CONNECTION_STATUS *connection = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        connection = &params->SC_Failover_Hub_Connection_Status;
    }

    return connection;
}

bool Network_Port_SC_Failover_Hub_Connection_Status_Set(
    uint32_t object_instance,
    BACNET_SC_CONNECTION_STATE state,
    BACNET_DATE_TIME *connect_ts,
    BACNET_DATE_TIME *disconnect_ts,
    BACNET_ERROR_CODE error,
    const char *error_details)
{
    BACNET_SC_HUB_CONNECTION_STATUS *st;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    st = &params->SC_Failover_Hub_Connection_Status;
    st->State = state;
    st->Connect_Timestamp = *connect_ts;
    st->Disconnect_Timestamp = *disconnect_ts;
    st->Error = error;
    if (error_details) {
        bsc_copy_str(
            st->Error_Details, error_details, sizeof(st->Error_Details));
    } else {
        st->Error_Details[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Hub_Function_Enable(uint32_t object_instance)
{
    bool enable = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        enable = params->SC_Hub_Function_Enable;
    }

    return enable;
}

bool Network_Port_SC_Hub_Function_Enable_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Hub_Function_Enable = value;

    return true;
}

bool Network_Port_SC_Hub_Function_Enable_Dirty_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Hub_Function_Enable_dirty = value;

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

bool Network_Port_SC_Hub_Function_Accept_URI(
    uint32_t object_instance, uint8_t index, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    int idx[BACNET_SC_DIRECT_ACCEPT_URI_MAX + 1] = { 0 };
    int len;

    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params && (index < BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        len = bacnet_splite(
            params->SC_Hub_Function_Accept_URIs, ' ', idx,
            BACNET_SC_DIRECT_ACCEPT_URI_MAX);
        if (index < len) {
            status = characterstring_init_ansi_safe(
                str, params->SC_Hub_Function_Accept_URIs + idx[index],
                idx[index + 1] - idx[index] - 1);
        } else {
            status = characterstring_init_ansi(str, "");
        }
    }

    return status;
}

bool Network_Port_SC_Hub_Function_Accept_URI_Set(
    uint32_t object_instance, uint8_t index, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params || (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        return false;
    }

    return bacnet_subsstr(
        params->SC_Hub_Function_Accept_URIs,
        sizeof(params->SC_Hub_Function_Accept_URIs), index, str);
}

/**
 * @brief Encode a BACnetARRAY property element; a function template
 * @param object_instance [in] BACnet network port object instance number
 * @param index [in] array index requested:
 *    0 to n for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for invalid array index
 */
int Network_Port_SC_Hub_Function_Accept_URI_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = 0;
    BACNET_CHARACTER_STRING uri = { 0 };

    if (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX) {
        apdu_len = BACNET_STATUS_ERROR;
    } else {
        if (Network_Port_SC_Hub_Function_Accept_URI(
                object_instance, index, &uri)) {
            apdu_len = encode_application_character_string(apdu, &uri);
        }
    }

    return apdu_len;
}

bool Network_Port_SC_Hub_Function_Accept_URI_Dirty_Set(
    uint32_t object_instance, uint8_t index, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params || (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        return false;
    }

    return bacnet_subsstr(
        params->SC_Hub_Function_Accept_URIs_dirty,
        sizeof(params->SC_Hub_Function_Accept_URIs_dirty), index, str);
}

const char *
Network_Port_SC_Hub_Function_Accept_URIs_char(uint32_t object_instance)
{
    char *p = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        p = params->SC_Hub_Function_Accept_URIs;
    }

    return p;
}

bool Network_Port_SC_Hub_Function_Accept_URIs_Set(
    uint32_t object_instance, const char *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        if (str) {
            snprintf(
                params->SC_Hub_Function_Accept_URIs,
                sizeof(params->SC_Hub_Function_Accept_URIs), "%s", str);
        } else {
            params->SC_Hub_Function_Accept_URIs[0] = 0;
        }
    }

    return status;
}

bool Network_Port_SC_Hub_Function_Binding(
    uint32_t object_instance, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    char tmp[sizeof(params->SC_Hub_Function_Binding)];

    if (params) {
        snprintf(
            tmp, sizeof(tmp), "%s:%d",
            params->SC_Hub_Function_Binding + sizeof(uint16_t),
            *(uint16_t *)params->SC_Hub_Function_Binding);

        status = characterstring_init_ansi(str, tmp);
    }

    return status;
}

void Network_Port_SC_Hub_Function_Binding_get(
    uint32_t object_instance, uint16_t *port, char **ifname)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    *port = 0;
    *ifname = NULL;

    if (params && params->SC_Hub_Function_Binding[0]) {
        *port = *(uint16_t *)params->SC_Hub_Function_Binding;
        *ifname = params->SC_Hub_Function_Binding + sizeof(uint16_t);
        if (**ifname == 0) {
            *ifname = NULL;
        }
    }
}

bool Network_Port_SC_Hub_Function_Binding_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    uint16_t port;
    char *ifname;
    char tmp[BACNET_BINDING_STRING_LENGTH];

    if (!params) {
        return false;
    }

    if (str && str[0]) {
        bsc_copy_str(tmp, str, sizeof(tmp));
        sc_binding_parse(tmp, &port, &ifname);
        *(uint16_t *)params->SC_Hub_Function_Binding = port;
        if (ifname) {
            bsc_copy_str(
                params->SC_Hub_Function_Binding + sizeof(uint16_t), ifname,
                sizeof(params->SC_Hub_Function_Binding) - sizeof(uint16_t));
        } else {
            *(params->SC_Hub_Function_Binding + sizeof(uint16_t)) = 0;
        }
    } else {
        memset(
            params->SC_Hub_Function_Binding, 0,
            sizeof(params->SC_Hub_Function_Binding));
    }

    return true;
}

bool Network_Port_SC_Hub_Function_Binding_Dirty_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Hub_Function_Binding_dirty,
            sizeof(params->SC_Hub_Function_Binding_dirty), "%s", str);
    } else {
        params->SC_Hub_Function_Binding_dirty[0] = 0;
    }

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

BACNET_SC_HUB_FUNCTION_CONNECTION_STATUS *
Network_Port_SC_Hub_Function_Connection_Status_Get(
    uint32_t object_instance, uint8_t index)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (!params) {
        return NULL;
    }

    if (index >= params->SC_Hub_Function_Connection_Status_Count) {
        return NULL;
    }

    return &params->SC_Hub_Function_Connection_Status[index];
}

bool Network_Port_SC_Hub_Function_Connection_Status_Add(
    uint32_t object_instance,
    BACNET_SC_CONNECTION_STATE state,
    BACNET_DATE_TIME *connect_ts,
    BACNET_DATE_TIME *disconnect_ts,
    BACNET_HOST_N_PORT_DATA *peer_address,
    uint8_t *peer_VMAC,
    uint8_t *peer_UUID,
    BACNET_ERROR_CODE error,
    const char *error_details)
{
    BACNET_SC_HUB_FUNCTION_CONNECTION_STATUS *st;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (params->SC_Hub_Function_Connection_Status_Count + 1 >
        ARRAY_SIZE(params->SC_Hub_Function_Connection_Status)) {
        return false;
    }

    st = &params->SC_Hub_Function_Connection_Status
              [params->SC_Hub_Function_Connection_Status_Count];
    params->SC_Hub_Function_Connection_Status_Count += 1;

    st->State = state;
    st->Connect_Timestamp = *connect_ts;
    st->Disconnect_Timestamp = *disconnect_ts;
    st->Peer_Address = *peer_address;
    memcpy(st->Peer_VMAC, peer_VMAC, sizeof(st->Peer_VMAC));
    memcpy(
        st->Peer_UUID.uuid.uuid128, peer_UUID,
        sizeof(st->Peer_UUID.uuid.uuid128));
    st->Error = error;
    if (error_details) {
        bsc_copy_str(
            st->Error_Details, error_details, sizeof(st->Error_Details));
    } else {
        st->Error_Details[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Hub_Function_Connection_Status_Delete_All(
    uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Hub_Function_Connection_Status_Count = 0;

    return true;
}

int Network_Port_SC_Hub_Function_Connection_Status_Count(
    uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return 0;
    }

    return params->SC_Hub_Function_Connection_Status_Count;
}

/**
 * @brief Handle a request to encode all the entries
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [out] Buffer in which the APDU contents are built.
 * @param max_apdu [in] Max length of the APDU buffer.
 *
 * @return How many bytes were encoded in the buffer, or
 *   BACNET_STATUS_ABORT if the response would not fit within the buffer.
 */
int Network_Port_SC_Hub_Function_Connection_Status_Encode(
    uint32_t object_instance, uint8_t *apdu, int max_apdu)
{
    BACNET_SC_HUB_FUNCTION_CONNECTION_STATUS *entry = NULL;
    int apdu_len = 0;
    unsigned index = 0;
    unsigned size = 0;

    size =
        Network_Port_SC_Hub_Function_Connection_Status_Count(object_instance);
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Hub_Function_Connection_Status_Get(
            object_instance, index);
        apdu_len += bacapp_encode_SCHubFunctionConnection(NULL, entry);
    }
    if (apdu_len > max_apdu) {
        return BACNET_STATUS_ABORT;
    }
    apdu_len = 0;
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Hub_Function_Connection_Status_Get(
            object_instance, index);
        apdu_len +=
            bacapp_encode_SCHubFunctionConnection(&apdu[apdu_len], entry);
    }

    return apdu_len;
}

#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */

#if BSC_CONF_HUB_CONNECTORS_NUM != 0

bool Network_Port_SC_Direct_Connect_Initiate_Enable(uint32_t object_instance)
{
    bool enable = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        enable = params->SC_Direct_Connect_Initiate_Enable;
    }

    return enable;
}

bool Network_Port_SC_Direct_Connect_Initiate_Enable_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Direct_Connect_Initiate_Enable = value;

    return true;
}
bool Network_Port_SC_Direct_Connect_Initiate_Enable_Dirty_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Direct_Connect_Initiate_Enable_dirty = value;

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

bool Network_Port_SC_Direct_Connect_Accept_Enable(uint32_t object_instance)
{
    bool enable = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        enable = params->SC_Direct_Connect_Accept_Enable;
    }

    return enable;
}

bool Network_Port_SC_Direct_Connect_Accept_Enable_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Direct_Connect_Accept_Enable = value;

    return true;
}

bool Network_Port_SC_Direct_Connect_Accept_Enable_Dirty_Set(
    uint32_t object_instance, bool value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Direct_Connect_Accept_Enable_dirty = value;

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

bool Network_Port_SC_Direct_Connect_Accept_URI(
    uint32_t object_instance, uint8_t index, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    int idx[BACNET_SC_DIRECT_ACCEPT_URI_MAX + 1] = { 0 };
    int len;

    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params && (index < BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        len = bacnet_splite(
            params->SC_Direct_Connect_Accept_URIs, ' ', idx,
            BACNET_SC_DIRECT_ACCEPT_URI_MAX);
        if (index < len) {
            status = characterstring_init_ansi_safe(
                str, params->SC_Direct_Connect_Accept_URIs + idx[index],
                idx[index + 1] - idx[index] - 1);
        } else {
            status = characterstring_init_ansi(str, "");
        }
    }

    return status;
}

bool Network_Port_SC_Direct_Connect_Accept_URI_Set(
    uint32_t object_instance, uint8_t index, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params || (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        return false;
    }

    return bacnet_subsstr(
        params->SC_Direct_Connect_Accept_URIs,
        sizeof(params->SC_Direct_Connect_Accept_URIs), index, str);
}

/**
 * @brief Encode a BACnetARRAY property element; a function template
 * @param object_instance [in] BACnet network port object instance number
 * @param index [in] array index requested:
 *    0 to n for individual array members
 * @param apdu [out] Buffer in which the APDU contents are built, or NULL to
 * return the length of buffer if it had been built
 * @return The length of the apdu encoded or
 *   BACNET_STATUS_ERROR for ERROR_CODE_INVALID_ARRAY_INDEX
 */
int Network_Port_SC_Direct_Connect_Accept_URI_Encode(
    uint32_t object_instance, BACNET_ARRAY_INDEX index, uint8_t *apdu)
{
    int apdu_len = 0;
    BACNET_CHARACTER_STRING uri = { 0 };

    if (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX) {
        apdu_len = BACNET_STATUS_ERROR;
    } else {
        if (Network_Port_SC_Direct_Connect_Accept_URI(
                object_instance, index, &uri)) {
            apdu_len = encode_application_character_string(apdu, &uri);
        }
    }

    return apdu_len;
}

bool Network_Port_SC_Direct_Connect_Accept_URI_Dirty_Set(
    uint32_t object_instance, uint8_t index, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params || (index >= BACNET_SC_DIRECT_ACCEPT_URI_MAX)) {
        return false;
    }

    return bacnet_subsstr(
        params->SC_Direct_Connect_Accept_URIs_dirty,
        sizeof(params->SC_Direct_Connect_Accept_URIs_dirty), index, str);
}

char *Network_Port_SC_Direct_Connect_Accept_URIs_char(uint32_t object_instance)
{
    char *p = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        p = params->SC_Direct_Connect_Accept_URIs;
    }

    return p;
}

bool Network_Port_SC_Direct_Connect_Accept_URIs_Set(
    uint32_t object_instance, const char *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    if (params) {
        if (str) {
            snprintf(
                params->SC_Direct_Connect_Accept_URIs,
                sizeof(params->SC_Direct_Connect_Accept_URIs), "%s", str);
        } else {
            params->SC_Direct_Connect_Accept_URIs[0] = 0;
        }
    }

    return status;
}

bool Network_Port_SC_Direct_Connect_Binding(
    uint32_t object_instance, BACNET_CHARACTER_STRING *str)
{
    bool status = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    char tmp[sizeof(params->SC_Direct_Connect_Binding)];

    if (params) {
        snprintf(
            tmp, sizeof(tmp), "%s:%d",
            params->SC_Direct_Connect_Binding + sizeof(uint16_t),
            *(uint16_t *)params->SC_Direct_Connect_Binding);

        status = characterstring_init_ansi(str, tmp);
    }

    return status;
}

void Network_Port_SC_Direct_Connect_Binding_get(
    uint32_t object_instance, uint16_t *port, char **ifname)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);

    *port = 0;
    *ifname = NULL;
    if (params && params->SC_Direct_Connect_Binding[0]) {
        *port = *(uint16_t *)params->SC_Direct_Connect_Binding;
        *ifname = params->SC_Direct_Connect_Binding + sizeof(uint16_t);
        if (**ifname == 0) {
            *ifname = NULL;
        }
    }
}

bool Network_Port_SC_Direct_Connect_Binding_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    uint16_t port;
    char *ifname;
    char tmp[BACNET_BINDING_STRING_LENGTH];

    if (!params) {
        return false;
    }

    if (str && str[0]) {
        bsc_copy_str(tmp, str, sizeof(tmp));
        sc_binding_parse(tmp, &port, &ifname);
        *(uint16_t *)params->SC_Direct_Connect_Binding = port;
        if (ifname) {
            bsc_copy_str(
                params->SC_Direct_Connect_Binding + sizeof(uint16_t), ifname,
                sizeof(params->SC_Direct_Connect_Binding) - sizeof(uint16_t));
        } else {
            *(params->SC_Direct_Connect_Binding + sizeof(uint16_t)) = 0;
        }
    } else {
        memset(
            params->SC_Direct_Connect_Binding, 0,
            sizeof(params->SC_Direct_Connect_Binding));
    }

    return true;
}

bool Network_Port_SC_Direct_Connect_Binding_Dirty_Set(
    uint32_t object_instance, const char *str)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (str) {
        snprintf(
            params->SC_Direct_Connect_Binding_dirty,
            sizeof(params->SC_Direct_Connect_Binding_dirty), "%s", str);
    } else {
        params->SC_Direct_Connect_Binding_dirty[0] = 0;
    }

    Network_Port_Changes_Pending_Set(object_instance, true);

    return true;
}

BACNET_SC_DIRECT_CONNECTION_STATUS *
Network_Port_SC_Direct_Connect_Connection_Status_Get(
    uint32_t object_instance, uint8_t index)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return NULL;
    }

    if (index >= params->SC_Direct_Connect_Connection_Status_Count) {
        return NULL;
    }

    return &params->SC_Direct_Connect_Connection_Status[index];
}

bool Network_Port_SC_Direct_Connect_Connection_Status_Add(
    uint32_t object_instance,
    const char *uri,
    BACNET_SC_CONNECTION_STATE state,
    BACNET_DATE_TIME *connect_ts,
    BACNET_DATE_TIME *disconnect_ts,
    BACNET_HOST_N_PORT_DATA *peer_address,
    uint8_t *peer_VMAC,
    uint8_t *peer_UUID,
    BACNET_ERROR_CODE error,
    const char *error_details)
{
    BACNET_SC_DIRECT_CONNECTION_STATUS *st;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (params->SC_Direct_Connect_Connection_Status_Count + 1 >
        ARRAY_SIZE(params->SC_Direct_Connect_Connection_Status)) {
        return false;
    }

    st = &params->SC_Direct_Connect_Connection_Status
              [params->SC_Direct_Connect_Connection_Status_Count];
    params->SC_Direct_Connect_Connection_Status_Count += 1;

    if (uri) {
        bsc_copy_str(st->URI, uri, sizeof(st->URI));
    } else {
        st->URI[0] = 0;
    }
    st->State = state;
    st->Connect_Timestamp = *connect_ts;
    st->Disconnect_Timestamp = *disconnect_ts;

    memcpy(&st->Peer_Address, peer_address, sizeof(st->Peer_Address));
    memcpy(st->Peer_VMAC, peer_VMAC, sizeof(st->Peer_VMAC));
    memcpy(
        st->Peer_UUID.uuid.uuid128, peer_UUID,
        sizeof(st->Peer_UUID.uuid.uuid128));
    st->Error = error;
    if (error_details) {
        bsc_copy_str(
            st->Error_Details, error_details, sizeof(st->Error_Details));
    } else {
        st->Error_Details[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Direct_Connect_Connection_Status_Delete_All(
    uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Direct_Connect_Connection_Status_Count = 0;

    return true;
}

int Network_Port_SC_Direct_Connect_Connection_Status_Count(
    uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return 0;
    }

    return params->SC_Direct_Connect_Connection_Status_Count;
}

/**
 * @brief Handle a request to encode all the entries
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [out] Buffer in which the APDU contents are built.
 * @param max_apdu [in] Max length of the APDU buffer.
 *
 * @return How many bytes were encoded in the buffer, or
 *   BACNET_STATUS_ABORT if the response would not fit within the buffer.
 */
int Network_Port_SC_Direct_Connect_Connection_Status_Encode(
    uint32_t object_instance, uint8_t *apdu, int max_apdu)
{
    BACNET_SC_DIRECT_CONNECTION_STATUS *entry = NULL;
    int apdu_len = 0;
    unsigned index = 0;
    unsigned size = 0;

    size =
        Network_Port_SC_Direct_Connect_Connection_Status_Count(object_instance);
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Direct_Connect_Connection_Status_Get(
            object_instance, index);
        apdu_len += bacapp_encode_SCDirectConnection(NULL, entry);
    }
    if (apdu_len > max_apdu) {
        return BACNET_STATUS_ABORT;
    }
    apdu_len = 0;
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Direct_Connect_Connection_Status_Get(
            object_instance, index);
        apdu_len += bacapp_encode_SCDirectConnection(&apdu[apdu_len], entry);
    }

    return apdu_len;
}
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

BACNET_SC_FAILED_CONNECTION_REQUEST *
Network_Port_SC_Failed_Connection_Requests_Get(
    uint32_t object_instance, uint8_t index)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return NULL;
    }

    if (index >= params->SC_Failed_Connection_Requests_Count) {
        return NULL;
    }

    return &params->SC_Failed_Connection_Requests[index];
}

bool Network_Port_SC_Failed_Connection_Requests_Add(
    uint32_t object_instance,
    BACNET_DATE_TIME *ts,
    BACNET_HOST_N_PORT_DATA *peer_address,
    uint8_t *peer_VMAC,
    uint8_t *peer_UUID,
    BACNET_ERROR_CODE error,
    const char *error_details)
{
    BACNET_SC_FAILED_CONNECTION_REQUEST *entry;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    if (params->SC_Failed_Connection_Requests_Count + 1 >
        ARRAY_SIZE(params->SC_Failed_Connection_Requests)) {
        return false;
    }

    entry = &params->SC_Failed_Connection_Requests
                 [params->SC_Failed_Connection_Requests_Count];
    params->SC_Failed_Connection_Requests_Count += 1;

    entry->Timestamp = *ts;
    memcpy(&entry->Peer_Address, peer_address, sizeof(entry->Peer_Address));
    memcpy(entry->Peer_VMAC, peer_VMAC, sizeof(entry->Peer_VMAC));
    memcpy(
        entry->Peer_UUID.uuid.uuid128, peer_UUID,
        sizeof(entry->Peer_UUID.uuid.uuid128));
    entry->Error = error;
    if (error_details) {
        bsc_copy_str(
            entry->Error_Details, error_details, sizeof(entry->Error_Details));
    } else {
        entry->Error_Details[0] = 0;
    }

    return true;
}

bool Network_Port_SC_Failed_Connection_Requests_Delete_All(
    uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    params->SC_Failed_Connection_Requests_Count = 0;

    return true;
}

int Network_Port_SC_Failed_Connection_Requests_Count(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return 0;
    }

    return params->SC_Failed_Connection_Requests_Count;
}

/**
 * @brief Handle a request to encode all the entries
 * @param object_instance [in] BACnet network port object instance number
 * @param apdu [out] Buffer in which the APDU contents are built.
 * @param max_apdu [in] Max length of the APDU buffer.
 * @return How many bytes were encoded in the buffer, or
 *   BACNET_STATUS_ABORT if the response would not fit within the buffer.
 */
int Network_Port_SC_Failed_Connection_Requests_Encode(
    uint32_t object_instance, uint8_t *apdu, int max_apdu)
{
    BACNET_SC_FAILED_CONNECTION_REQUEST *entry = NULL;
    int apdu_len = 0;
    unsigned index = 0;
    unsigned size = 0;

    size = Network_Port_SC_Failed_Connection_Requests_Count(object_instance);
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Failed_Connection_Requests_Get(
            object_instance, index);
        apdu_len += bacapp_encode_SCFailedConnectionRequest(NULL, entry);
    }
    if (apdu_len > max_apdu) {
        return BACNET_STATUS_ABORT;
    }
    apdu_len = 0;
    for (index = 0; index < size; index++) {
        entry = Network_Port_SC_Failed_Connection_Requests_Get(
            object_instance, index);
        apdu_len +=
            bacapp_encode_SCFailedConnectionRequest(&apdu[apdu_len], entry);
    }

    return apdu_len;
}

/**
 * @brief Get the local-only operational private key file path for a
 *  BACnet/SC Network Port object.
 * @param object_instance [in] BACnet network port object instance number
 * @return Pointer to the NUL-terminated path string, or NULL if not found.
 */
const char *Network_Port_Certificate_Key_File_Path(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return NULL;
    }

    return params->Certificate_Key_File_Path;
}

/**
 * @brief Set the local-only operational private key file path for a
 *  BACnet/SC Network Port object.
 * @param object_instance [in] BACnet network port object instance number
 * @param pathname [in] Path to the private key file, or NULL to clear.
 * @return true if set successfully, false otherwise.
 * @note The function registers pathname on the denied-path list before it
 *  stores the path. If registration fails, the configured key stays unchanged.
 */
bool Network_Port_Certificate_Key_File_Path_Set(
    uint32_t object_instance, const char *pathname)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    size_t len;

    if (!params) {
        return false;
    }
    if (!pathname || (pathname[0] == '\0')) {
        params->Certificate_Key_File_Path[0] = '\0';
        return true;
    }
    len = strlen(pathname);
    if (len >= sizeof(params->Certificate_Key_File_Path)) {
        return false;
    }
    /* Register the denied path before the function stores it.
       If registration fails, leave the configured key unchanged. */
    if (!filename_denied_path_add(pathname)) {
        return false;
    }
    memcpy(params->Certificate_Key_File_Path, pathname, len + 1U);

    return true;
}

const BACNET_UUID *Network_Port_SC_Local_UUID(uint32_t object_instance)
{
    const BACNET_UUID *uuid = NULL;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return NULL;
    }

    uuid = &params->Local_UUID;

    return uuid;
}

bool Network_Port_SC_Local_UUID_Set(
    uint32_t object_instance, BACNET_UUID *value)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return false;
    }

    memcpy(&params->Local_UUID, value, sizeof(*value));

    return true;
}

#define SC_CERT_FILE_SLOTS (1 + BACNET_ISSUER_CERT_FILE_MAX)

struct sc_cert_copy {
    const char *src;
    const char *dst;
    uint8_t *new_buf;
    uint8_t *old_buf;
    size_t new_len;
    size_t old_len;
    /* an empty source must not replace a destination that has data */
    bool keep_data;
    /* one of the entries with this flag must keep data */
    bool issuer;
    /* the destination is not written, and must keep its data */
    bool read_only;
    /* read the destination with the File object callbacks */
    bool file_object;
    uint32_t file_instance;
    /* the destination data is known, and is checked after the last write */
    bool verify;
    /* the destination did not exist before the copy */
    bool created;
    bool replace;
    bool changed;
    bool written;
};

static void sc_cert_copy_free(struct sc_cert_copy *copy, unsigned count)
{
    unsigned i = 0;

    for (i = 0; i < count; i++) {
        free(copy[i].new_buf);
        free(copy[i].old_buf);
        copy[i].new_buf = NULL;
        copy[i].old_buf = NULL;
    }
}

/**
 * @brief Read a whole device-local file into a new buffer.
 * @param pathname File to read.
 * @param buffer Receives the allocated buffer (NULL for an empty file).
 *  The caller frees it.
 * @param length Receives the number of bytes read.
 * @param exists Optional flag set to true when the file was opened and read.
 * @param allow_missing When false, a missing or unreadable file fails.
 *  When true, only a missing file is accepted as empty. An existing
 *  unreadable file still fails so discard can keep the staged bytes.
 * @param max_size Maximum number of octets that this load accepts.
 * @return false when the file cannot be read completely.
 */
static bool sc_local_file_load(
    const char *pathname,
    uint8_t **buffer,
    size_t *length,
    bool *exists,
    bool allow_missing,
    size_t max_size)
{
    BACNET_UNSIGNED_INTEGER size = 0;
    uint8_t *buf = NULL;

    *buffer = NULL;
    *length = 0;
    if (exists) {
        *exists = false;
    }
    if (!bacfile_pathname_file_size(pathname, &size)) {
        /* The size callback returns false for a missing file and for an
           existing unreadable file. Discard may create a missing dirty
           file. It must not treat an unreadable dirty file as empty. */
        if (allow_missing && !bacfile_pathname_file_exists(pathname)) {
            return true;
        }
        return false;
    }
    if (size > (BACNET_UNSIGNED_INTEGER)max_size) {
        return false;
    }
    if (size == 0) {
        if (exists) {
            *exists = true;
        }
        return true;
    }
    buf = calloc(1, (size_t)size);
    if (!buf) {
        return false;
    }
    if (bacfile_pathname_read(pathname, buf, (uint32_t)size) !=
        (uint32_t)size) {
        free(buf);
        return false;
    }
    *buffer = buf;
    *length = (size_t)size;
    if (exists) {
        *exists = true;
    }

    return true;
}

/**
 * @brief Check if a local file has the given data.
 * @param pathname Local file path.
 * @param buf Data to compare.
 * @param len Number of octets in buf.
 * @return true when the file can be read and has the same data.
 */
static bool
sc_local_file_same(const char *pathname, const uint8_t *buf, size_t len)
{
    BACNET_UNSIGNED_INTEGER size = 0;
    uint8_t *check = NULL;
    size_t check_len = 0;
    bool status = false;

    if (!bacfile_pathname_file_size(pathname, &size) || (size != len)) {
        return false;
    }
    if (len == 0) {
        return true;
    }
    if (sc_local_file_load(
            pathname, &check, &check_len, NULL, false,
            SC_CERT_FILE_BACKUP_MAX)) {
        status = (check_len == len) && (memcmp(check, buf, len) == 0);
    }
    free(check);

    return status;
}

/**
 * @brief Write bytes onto a device-local file and verify the result.
 * @return true when the file holds exactly the bytes afterwards.
 */
static bool
sc_local_file_store(const char *pathname, const uint8_t *buf, size_t len)
{
    if (len == 0) {
        if (!bacfile_pathname_file_size_set(pathname, 0)) {
            return false;
        }
    } else if (
        bacfile_pathname_write(pathname, buf, (uint32_t)len) != (uint32_t)len) {
        return false;
    }

    return sc_local_file_same(pathname, buf, len);
}

/**
 * @brief Check whether PEM data holds a private key block.
 *  The label of each private key type ends with the same text, for example
 *  "-----BEGIN RSA PRIVATE KEY-----".
 * @param buf File data.
 * @param len Number of bytes in buf.
 * @return true when the data holds a private key block.
 */
static bool sc_buffer_has_private_key(const uint8_t *buf, size_t len)
{
    static const char label[] = "PRIVATE KEY-----";
    const size_t label_len = sizeof(label) - 1;
    size_t i = 0;

    if (!buf) {
        return false;
    }
    for (i = 0; (i + label_len) <= len; i++) {
        if (memcmp(&buf[i], label, label_len) == 0) {
            return true;
        }
    }

    return false;
}

/**
 * @brief Check whether certificate data is more than NUL characters.
 *  The datalink ignores NUL characters at the end of an issuer certificate.
 * @param buf File data.
 * @param len Number of bytes in buf.
 * @return true when the data is not empty.
 */
static bool sc_buffer_has_data(const uint8_t *buf, size_t len)
{
    while (buf && (len > 0)) {
        len--;
        if (buf[len] != 0) {
            return true;
        }
    }

    return false;
}

/**
 * @brief Read the destination of an entry.
 *  The datalink reads an issuer certificate without an active pathname with
 *  the File object callbacks, which can use a different storage than the
 *  device-local callbacks. Read the same data here.
 * @param copy Entry to read.
 * @param buf Receives the allocated data, or NULL when there is no data.
 * @param len Receives the number of bytes.
 * @return true when the destination was read.
 */
static bool sc_cert_copy_dst_load(
    const struct sc_cert_copy *copy, uint8_t **buf, size_t *len)
{
    const char *pathname = NULL;
    BACNET_UNSIGNED_INTEGER size = 0;

    if (!copy->file_object) {
        return sc_local_file_load(
            copy->dst, buf, len, NULL, false,
            copy->read_only ? UINT32_MAX : SC_CERT_FILE_BACKUP_MAX);
    }
    *buf = NULL;
    *len = 0;
    size = bacfile_file_size(copy->file_instance);
    if (size == 0) {
        /* An issuer slot with a File_Size of 0 holds no certificate. A file
           that is not readable also has that size. */
        pathname = bacfile_pathname(copy->file_instance);
        return !pathname || bacfile_pathname_file_size(pathname, &size) ||
            !bacfile_pathname_file_exists(pathname);
    }
    if ((uint32_t)size != size) {
        return false;
    }
    *buf = calloc(1, (size_t)size);
    if (!*buf) {
        return false;
    }
    *len = bacfile_read(copy->file_instance, *buf, (uint32_t)size);
    if (*len != (size_t)size) {
        free(*buf);
        *buf = NULL;
        *len = 0;
        return false;
    }

    return true;
}

/**
 * @brief Check all destinations after the last write.
 *  Two pathnames can name one file, for example through a hard link. Then a
 *  later write also changes a destination that was already written, or one
 *  that is not written.
 * @param copy Array of source and destination pairs.
 * @param count Number of entries in copy.
 * @return true when each destination holds the expected data.
 */
static bool sc_cert_copy_verify(const struct sc_cert_copy *copy, unsigned count)
{
    const uint8_t *expected = NULL;
    size_t expected_len = 0;
    uint8_t *check = NULL;
    size_t check_len = 0;
    unsigned i = 0;
    bool ok = true;

    for (i = 0; ok && (i < count); i++) {
        if (!copy[i].verify) {
            continue;
        }
        expected = copy[i].replace ? copy[i].new_buf : copy[i].old_buf;
        expected_len = copy[i].replace ? copy[i].new_len : copy[i].old_len;
        ok = sc_cert_copy_dst_load(&copy[i], &check, &check_len) &&
            (check_len == expected_len) &&
            ((check_len == 0) || (memcmp(check, expected, check_len) == 0));
        free(check);
        check = NULL;
        if (!ok) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Certificate file %s was changed by the write of another "
                "certificate file.\n",
                copy[i].dst);
        }
    }

    return ok;
}

/* An activation stores the data of the live files that it replaces in this
   file before it writes the first live file, and removes it after the last
   one. When the file remains, the process stopped or the rollback failed. The
   next startup, activation, or discard then restores the live files. That is
   the set that the datalink used, so no other check is necessary.
   The file has the identifier, the entries, and a 32-bit checksum. An entry
   has the 32-bit lengths of the pathname and of the data, the pathname, and
   the data. */
#define SC_CERT_FILE_APPLY_SUFFIX ".apply"
#define SC_CERT_FILE_APPLY_ID "BACnet/SC certificate backup 1\n"
#define SC_CERT_FILE_APPLY_ID_LEN (sizeof(SC_CERT_FILE_APPLY_ID) - 1)
#define SC_CERT_FILE_APPLY_MAX \
    ((size_t)SC_CERT_FILE_SLOTS * (SC_CERT_FILE_COPY_MAX + 8192U))

enum sc_apply_mark_state {
    /* no mark, or a mark that was not complete before a live file changed */
    SC_APPLY_MARK_NONE,
    SC_APPLY_MARK_COMPLETE,
    /* another file has the pathname of the mark */
    SC_APPLY_MARK_OTHER_FILE
};

/**
 * @brief Calculate the checksum of a mark (FNV-1a). It finds a mark that was
 *  not fully stored.
 * @param buf Data of the mark.
 * @param len Number of octets in buf.
 * @return checksum
 */
static uint32_t sc_apply_mark_checksum(const uint8_t *buf, size_t len)
{
    uint32_t sum = 2166136261UL;
    size_t i = 0;

    for (i = 0; i < len; i++) {
        sum ^= buf[i];
        sum *= 16777619UL;
    }

    return sum;
}

/**
 * @brief Read the mark of an activation.
 * @param mark Pathname of the mark.
 * @param buffer Data of a complete mark, or NULL. The caller frees it.
 * @param length Number of octets in buffer.
 * @return state of the mark
 */
static enum sc_apply_mark_state
sc_apply_mark_load(const char *mark, uint8_t **buffer, size_t *length)
{
    enum sc_apply_mark_state state = SC_APPLY_MARK_NONE;
    uint32_t sum = 0;
    size_t id_len = SC_CERT_FILE_APPLY_ID_LEN;

    if (!sc_local_file_load(
            mark, buffer, length, NULL, true, SC_CERT_FILE_APPLY_MAX)) {
        return SC_APPLY_MARK_OTHER_FILE;
    }
    if (sc_buffer_has_data(*buffer, *length)) {
        if (*length < id_len) {
            id_len = *length;
        }
        if (memcmp(*buffer, SC_CERT_FILE_APPLY_ID, id_len) != 0) {
            state = SC_APPLY_MARK_OTHER_FILE;
        } else if (*length >= SC_CERT_FILE_APPLY_ID_LEN + sizeof(sum)) {
            (void)decode_unsigned32(&(*buffer)[*length - sizeof(sum)], &sum);
            if (sum == sc_apply_mark_checksum(*buffer, *length - sizeof(sum))) {
                state = SC_APPLY_MARK_COMPLETE;
            }
        }
    }
    if (state != SC_APPLY_MARK_COMPLETE) {
        free(*buffer);
        *buffer = NULL;
        *length = 0;
    }

    return state;
}

/**
 * @brief Add a suffix to a dirty pathname.
 *  A filename that is too long for the suffix is made shorter. Two long
 *  filenames can then be the same, for example when only the device instance
 *  at the end is different. So that name also has a checksum of the complete
 *  filename.
 * @param dirty Dirty pathname.
 * @param suffix Suffix to add.
 * @return allocated pathname, or NULL.
 */
static char *sc_dirty_pathname_suffix(const char *dirty, const char *suffix)
{
    /* ".", and 8 hexadecimal digits */
    char id[10] = { 0 };
    const size_t suffix_len = strlen(suffix);
    size_t len =
        filename_length_limit(dirty, BACNET_FILE_NAME_LEN_MAX - suffix_len);
    const char *name = NULL;
    char *pathname = NULL;
    size_t size = 0;

    if (dirty[len] != '\0') {
        name = &dirty[filename_length_limit(dirty, 0)];
        (void)snprintf(
            id, sizeof(id), ".%08lx",
            (unsigned long)sc_apply_mark_checksum(
                (const uint8_t *)name, strlen(name)));
        len = filename_length_limit(
            dirty, BACNET_FILE_NAME_LEN_MAX - suffix_len - strlen(id));
    }
    size = len + strlen(id) + suffix_len + 1;
    pathname = calloc(1, size);
    if (pathname) {
        memcpy(pathname, dirty, len);
        (void)snprintf(&pathname[len], size - len, "%s%s", id, suffix);
    }

    return pathname;
}

/**
 * @brief Make the pathname of the file that marks an incomplete activation.
 * @param dirty Dirty pathname of the first staged slot.
 * @param exists Set to true when an activation is not complete.
 * @return allocated pathname, or NULL when another file has the pathname. The
 *  caller removes the mark, and must not remove that file.
 */
static char *sc_apply_mark_pathname(const char *dirty, bool *exists)
{
    enum sc_apply_mark_state state = SC_APPLY_MARK_NONE;
    uint8_t *buf = NULL;
    size_t buf_len = 0;
    char *mark = sc_dirty_pathname_suffix(dirty, SC_CERT_FILE_APPLY_SUFFIX);

    *exists = false;
    if (mark) {
        state = sc_apply_mark_load(mark, &buf, &buf_len);
        free(buf);
        *exists = (state == SC_APPLY_MARK_COMPLETE);
        /* a link to another file with data has the state OTHER_FILE, so only
           the name is checked here */
        if ((state == SC_APPLY_MARK_OTHER_FILE) ||
            filename_path_denied_name(mark)) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "File %s is not from a certificate activation. Move it to "
                "another name.\n",
                mark);
            free(mark);
            mark = NULL;
        }
    }

    return mark;
}

/**
 * @brief Store the data of the live files before an activation writes them.
 * @param mark Pathname of the mark.
 * @param copy Array of source and destination pairs, with the loaded data.
 * @param count Number of entries in copy.
 * @return true when the mark is stored.
 */
static bool sc_apply_mark_set(
    const char *mark, const struct sc_cert_copy *copy, unsigned count)
{
    size_t size = SC_CERT_FILE_APPLY_ID_LEN + sizeof(uint32_t);
    size_t len = SC_CERT_FILE_APPLY_ID_LEN;
    size_t path_len = 0;
    size_t data_len = 0;
    uint8_t *buf = NULL;
    bool status = false;
    unsigned i = 0;

    for (i = 0; i < count; i++) {
        if (copy[i].replace) {
            size +=
                (2 * sizeof(uint32_t)) + strlen(copy[i].dst) + copy[i].old_len;
        }
    }
    if (size > SC_CERT_FILE_APPLY_MAX) {
        return false;
    }
    buf = calloc(1, size);
    if (!buf) {
        return false;
    }
    memcpy(buf, SC_CERT_FILE_APPLY_ID, SC_CERT_FILE_APPLY_ID_LEN);
    for (i = 0; i < count; i++) {
        if (!copy[i].replace) {
            continue;
        }
        path_len = strlen(copy[i].dst);
        data_len = copy[i].old_len;
        len += (size_t)encode_unsigned32(&buf[len], (uint32_t)path_len);
        len += (size_t)encode_unsigned32(&buf[len], (uint32_t)data_len);
        memcpy(&buf[len], copy[i].dst, path_len);
        len += path_len;
        if (data_len > 0) {
            memcpy(&buf[len], copy[i].old_buf, data_len);
            len += data_len;
        }
    }
    len +=
        (size_t)encode_unsigned32(&buf[len], sc_apply_mark_checksum(buf, len));
    /* remove a link, or the write would change the link target */
    status = bacfile_pathname_file_delete(mark) &&
        sc_local_file_store(mark, buf, len) && bacfile_pathname_file_sync(mark);
    free(buf);

    return status;
}

/**
 * @brief Check if the mark still has the data of the live files.
 * @param mark Pathname of the mark.
 * @return true when the live files can be restored from the mark.
 */
static bool sc_apply_mark_complete(const char *mark)
{
    uint8_t *buf = NULL;
    size_t len = 0;
    bool status = false;

    status = (sc_apply_mark_load(mark, &buf, &len) == SC_APPLY_MARK_COMPLETE);
    free(buf);

    return status;
}

/**
 * @brief Mark that no live file is incomplete.
 * @param mark Pathname of the mark.
 * @return true when no mark remains, also after a power failure. When false,
 *  the mark can be empty already. See sc_apply_mark_complete().
 */
static bool sc_apply_mark_clear(const char *mark)
{
    /* A deleted file can be there again after a power failure. An empty file
       is not a mark, so store that first. */
    if (!sc_local_file_store(mark, NULL, 0) ||
        !bacfile_pathname_file_sync(mark)) {
        return false;
    }
    (void)bacfile_pathname_file_delete(mark);

    return true;
}

/**
 * @brief Copy a set of local files all-or-nothing.
 *  A read-only entry is not written. It must keep its data.
 *  Every source is read before any destination changes. A failed write
 *  restores the destinations that were already modified, and removes
 *  the destinations that did not exist before the copy.
 *  Uses the device-local file API, so a denied active path can be updated
 *  and the File changed callback is not invoked.
 * @param copy Array of source and destination pairs.
 * @param count Number of entries in copy.
 * @param allow_missing_dst true when a missing destination is a dirty
 *  file that discard can create. An existing unreadable destination
 *  still fails before any write. false when the destination is a live
 *  file that must be backed up before it is replaced.
 * @param mark File that marks an incomplete activation, or NULL.
 * @param changed Set when at least one destination's bytes changed.
 * @param damaged Set when a destination can be incomplete.
 * @return false when the copy cannot be completed. The destinations are
 *  restored when this happens. When changed is set, they have the new data,
 *  and only the mark cannot be removed. When damaged is set, a destination
 *  could not be restored.
 */
static bool sc_local_files_copy(
    struct sc_cert_copy *copy,
    unsigned count,
    bool allow_missing_dst,
    const char *mark,
    bool *changed,
    bool *damaged)
{
    bool mark_set = false;
    unsigned i = 0;
    bool dst_exists = false;
    bool same_bytes = false;
    bool issuer_before = false;
    bool issuer_after = false;
    bool ok = true;
    bool restored = true;
    bool applied = false;
    size_t dest_max = SC_CERT_FILE_COPY_MAX;

    *changed = false;
    *damaged = false;
    if (allow_missing_dst) {
        dest_max = SC_CERT_FILE_BACKUP_MAX;
    }
    for (i = 0; ok && (i < count); i++) {
        if (copy[i].read_only) {
            copy[i].verify = sc_cert_copy_dst_load(
                &copy[i], &copy[i].old_buf, &copy[i].old_len);
            if (!copy[i].verify &&
                (copy[i].issuer || copy[i].keep_data || copy[i].file_object ||
                 bacfile_pathname_file_exists(copy[i].dst))) {
                /* The datalink cannot start when this read fails. The file
                   can also be a link to a file that is written here. Only a
                   missing file is not a failure. */
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "Certificate file %s cannot be read.\n", copy[i].dst);
                ok = false;
            } else if (
                copy[i].keep_data &&
                !sc_buffer_has_data(copy[i].old_buf, copy[i].old_len)) {
                /* the datalink cannot start without this certificate */
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr, "Certificate file %s is empty.\n",
                    copy[i].dst);
                ok = false;
            }
            if (copy[i].issuer &&
                sc_buffer_has_data(copy[i].old_buf, copy[i].old_len)) {
                issuer_before = true;
                issuer_after = true;
            }
            continue;
        }
        ok = sc_local_file_load(
            copy[i].src, &copy[i].new_buf, &copy[i].new_len, NULL, false,
            SC_CERT_FILE_COPY_MAX);
        if (ok && sc_buffer_has_private_key(copy[i].new_buf, copy[i].new_len)) {
            /* A discard would put the key into the readable dirty file. An
               activation would make a live file that the next startup
               discard refuses. */
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Certificate file %s holds a private key. Store the key in "
                "a separate file.\n",
                copy[i].src);
            ok = false;
        }
        if (ok) {
            /* Discard keeps an oversized dirty file in the backup so a
               later write failure can restore those staged bytes. */
            ok = sc_local_file_load(
                copy[i].dst, &copy[i].old_buf, &copy[i].old_len, &dst_exists,
                allow_missing_dst, dest_max);
        }
        if (ok) {
            copy[i].created = !dst_exists;
            if (mark &&
                sc_buffer_has_private_key(copy[i].old_buf, copy[i].old_len)) {
                /* the backup of the live file can have weaker permissions */
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "Certificate file %s holds a private key. Store the key "
                    "in a separate file.\n",
                    copy[i].dst);
                ok = false;
            }
            /* Only NUL characters are not a certificate. Two empty files are
               not a change, so that is not a failure. */
            if (copy[i].keep_data &&
                !sc_buffer_has_data(copy[i].new_buf, copy[i].new_len) &&
                ((copy[i].new_len > 0) || (copy[i].old_len > 0))) {
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "Certificate file %s has no certificate.\n", copy[i].src);
                ok = false;
            }
        }
        if (ok && copy[i].issuer) {
            if (sc_buffer_has_data(copy[i].old_buf, copy[i].old_len)) {
                issuer_before = true;
            }
            if (sc_buffer_has_data(copy[i].new_buf, copy[i].new_len)) {
                issuer_after = true;
            }
        }
        if (ok) {
            same_bytes = (copy[i].new_len == copy[i].old_len) &&
                ((copy[i].new_len == 0) ||
                 (memcmp(copy[i].new_buf, copy[i].old_buf, copy[i].new_len) ==
                  0));
            if (same_bytes && dst_exists) {
                /* identical bytes: leave the destination alone */
                free(copy[i].new_buf);
                copy[i].new_buf = NULL;
            } else {
                copy[i].replace = true;
                copy[i].changed = !same_bytes;
            }
            copy[i].verify = true;
        }
    }
    if (ok && issuer_before && !issuer_after) {
        /* the datalink cannot start without an issuer certificate */
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "The last issuer certificate cannot be cleared.\n");
        ok = false;
    }
    for (i = 0; mark && (i < count); i++) {
        if (copy[i].replace) {
            mark_set = true;
        }
    }
    if (mark_set) {
        ok = ok && sc_apply_mark_set(mark, copy, count);
    }
    for (i = 0; ok && (i < count); i++) {
        if (!copy[i].replace) {
            continue;
        }
        copy[i].written = true;
        ok = sc_local_file_store(copy[i].dst, copy[i].new_buf, copy[i].new_len);
    }
    if (ok) {
        ok = sc_cert_copy_verify(copy, count);
    }
    for (i = 0; mark && ok && (i < count); i++) {
        if (copy[i].written) {
            ok = bacfile_pathname_file_sync(copy[i].dst);
        }
    }
    if (ok && mark_set && !sc_apply_mark_clear(mark)) {
        ok = false;
        /* Without the backup, a failed rollback could not be repaired. All
           new live files are stored and verified, so keep them. */
        applied = !sc_apply_mark_complete(mark);
        if (applied) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "The certificate files are applied, but %s cannot be "
                "removed. Activate the changes again.\n",
                mark);
        }
    }
    if (ok || applied) {
        for (i = 0; i < count; i++) {
            if (copy[i].changed) {
                *changed = true;
            }
        }
    } else {
        /* Restore in reverse write order. A later file can hold the space
           that an earlier file needs when the storage is full. */
        for (i = count; i-- > 0;) {
            if (!copy[i].written) {
                continue;
            }
            if (copy[i].created) {
                /* An empty file is a cleared certificate. Do not leave
                   one where no file existed, because the next activation
                   would clear the live PEM. */
                restored =
                    bacfile_pathname_file_delete(copy[i].dst) && restored;
            } else {
                /* A file that cannot be written can still have its data. A
                   short write can also leave the same data, but not yet in
                   the storage, so always sync the file. */
                restored =
                    (sc_local_file_same(
                         copy[i].dst, copy[i].old_buf, copy[i].old_len) ||
                     sc_local_file_store(
                         copy[i].dst, copy[i].old_buf, copy[i].old_len)) &&
                    bacfile_pathname_file_sync(copy[i].dst) && restored;
            }
        }
        /* Keep the mark when a live file is not restored. The mark then
           holds the only complete data. */
        *damaged = !restored;
        if (mark_set && restored) {
            (void)sc_apply_mark_clear(mark);
        }
    }
    sc_cert_copy_free(copy, count);

    return ok;
}

/**
 * @brief Check whether a certificate file is also the private key file.
 *  Two pathnames can name the same file, for example through "./", letter
 *  case, a symbolic link, or a hard link. The same file always has the same
 *  bytes, so this function compares the data and not only the pathnames.
 *  That works with every file backend, and it also finds a copy of a
 *  combined certificate and key file.
 * @param pathname Certificate file, active or dirty.
 * @param key Private key file, or NULL.
 * @return true when the files are the same or hold the same data, and also
 *  when the private key file cannot be read, because then the files cannot be
 *  compared. The caller must not copy the certificate file.
 */
static bool sc_file_is_private_key(const char *pathname, const char *key)
{
    uint8_t *file_buf = NULL;
    uint8_t *key_buf = NULL;
    size_t file_len = 0;
    size_t key_len = 0;
    bool same = false;

    if (!key || (key[0] == '\0')) {
        return false;
    }
    if (strcmp(pathname, key) == 0) {
        return true;
    }
    if (!sc_local_file_load(
            key, &key_buf, &key_len, NULL, false, SC_CERT_FILE_BACKUP_MAX)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Private key file %s cannot be read. Certificate files are not "
            "copied.\n",
            key);
        return true;
    }
    if (sc_local_file_load(
            pathname, &file_buf, &file_len, NULL, false,
            SC_CERT_FILE_BACKUP_MAX)) {
        same = (key_len > 0) && (key_len == file_len) &&
            (memcmp(key_buf, file_buf, key_len) == 0);
    }
    free(key_buf);
    free(file_buf);

    return same;
}

/**
 * @brief Get the active and dirty pathnames of one certificate slot.
 * @param object_instance Network Port instance.
 * @param index 0 is the operational certificate, 1..N are the issuers.
 * @param active Receives the pathname of the live PEM.
 * @param dirty Receives the pathname of the File object.
 * @return true when the slot is configured.
 */
static bool sc_certificate_paths(
    uint32_t object_instance,
    uint8_t index,
    const char **active,
    const char **dirty)
{
    uint32_t file_instance = 0;

    if (index == 0) {
        file_instance =
            Network_Port_Operational_Certificate_File(object_instance);
        *active =
            Network_Port_Operational_Certificate_File_Path(object_instance);
    } else {
        file_instance =
            Network_Port_Issuer_Certificate_File(object_instance, index - 1);
        *active = Network_Port_Issuer_Certificate_File_Path(
            object_instance, index - 1);
    }
    *dirty = bacfile_pathname(file_instance);

    /* 4194303 is unset (135-2024 Clause 12). Instance 0 is valid. */
    return (file_instance != BACNET_MAX_INSTANCE) && *active &&
        ((*active)[0] != '\0') && *dirty && ((*dirty)[0] != '\0');
}

/* A dirty file gets this suffix while the reset checks the live files. The
   last character can be each digit. */
#define SC_CERT_FILE_RESET_SUFFIX ".reset0"

/**
 * @brief Make the first name for a renamed dirty file. The last character is
 *  a digit, so there are ten names.
 * @param dirty Dirty pathname.
 * @return allocated pathname, or NULL.
 */
static char *sc_dirty_file_aside_first(const char *dirty)
{
    return sc_dirty_pathname_suffix(dirty, SC_CERT_FILE_RESET_SUFFIX);
}

/**
 * @brief Make a pathname for the renamed dirty file that no file has.
 *  An interrupted reset can leave a renamed file, and a live pathname can be
 *  a link to it. So never replace or remove an existing file.
 * @param dirty Dirty pathname.
 * @return allocated pathname, or NULL when no name is free.
 */
static char *sc_dirty_file_aside(const char *dirty)
{
    char *aside = sc_dirty_file_aside_first(dirty);
    char *digit = NULL;

    if (!aside) {
        return NULL;
    }
    digit = &aside[strlen(aside) - 1];
    for (*digit = '0'; *digit <= '9'; (*digit)++) {
        if (!filename_path_denied_name(aside) &&
            !bacfile_pathname_file_exists(aside)) {
            return aside;
        }
    }
    *digit = '9';
    debug_log_fprintf(
        DEBUG_LOG_ERROR, stderr,
        "No free name to rename %s. Remove the old files with a name like "
        "%s.\n",
        dirty, aside);
    free(aside);

    return NULL;
}

/* a file that the datalink loads, which the reset must not remove */
struct sc_protected_file {
    /* live PEM or private key, or NULL to read the File object */
    const char *pathname;
    uint32_t file_instance;
    /* A file of another port. It can be missing before the first use. */
    bool other_port;
    /* data that sc_dirty_file_remove() compares */
    bool skip;
    uint8_t *buf;
    size_t len;
};

/* largest number of files that the datalinks of all ports load */
#define SC_PROTECTED_FILES_MAX \
    ((size_t)(SC_CERT_FILE_SLOTS + 1) * Network_Port_Count())

/**
 * @brief Add the files that the datalink of one port loads.
 * @param port Network Port instance.
 * @param other_port true when this is not the port with the dirty files.
 * @param protect Receives the files. It has space for all files of the port.
 * @return number of files added.
 */
static unsigned sc_protected_files_add(
    uint32_t port, bool other_port, struct sc_protected_file *protect)
{
    const char *pathname = Network_Port_Certificate_Key_File_Path(port);
    uint32_t file_instance = 0;
    uint8_t live_slot = 0;
    uint8_t slot = 0;
    unsigned count = 0;

    if (pathname && (pathname[0] != '\0')) {
        protect[count].pathname = pathname;
        protect[count].other_port = other_port;
        count++;
    }
    for (slot = 0; slot < SC_CERT_FILE_SLOTS; slot++) {
        file_instance = sc_certificate_slot_file(port, slot);
        /* The datalink can also load a file without a dirty file. A slot
           with the File object of another slot uses the live file of that
           slot, which is protected already. */
        pathname =
            Network_Port_SC_Certificate_Live_Path(port, slot, &live_slot);
        if ((file_instance != BACNET_MAX_INSTANCE) && (live_slot == slot)) {
            protect[count].pathname = pathname;
            protect[count].file_instance = file_instance;
            protect[count].other_port = other_port;
            count++;
        }
    }

    return count;
}

/**
 * @brief Add the files that the datalinks of the other ports load.
 * @param object_instance Network Port instance that has the dirty files.
 * @param protect Receives the files. It has space for all files of the ports.
 * @return number of files added.
 */
static unsigned sc_protected_files_add_others(
    uint32_t object_instance, struct sc_protected_file *protect)
{
    uint32_t port = 0;
    unsigned count = 0;
    unsigned i = 0;

    for (i = 0; i < Network_Port_Count(); i++) {
        port = Network_Port_Index_To_Instance(i);
        if ((port != object_instance) && Network_Port_SC_Params(port)) {
            count += sc_protected_files_add(port, true, &protect[count]);
        }
    }

    return count;
}

/**
 * @brief Read a protected file.
 * @param file Protected file.
 * @param buf Receives the data, or NULL when there is none. The caller frees
 *  it.
 * @param len Receives the number of octets.
 * @return true when the file was read. A File object without data is an empty
 *  file, the same as for the datalink.
 */
static bool sc_protected_file_load(
    const struct sc_protected_file *file, uint8_t **buf, size_t *len)
{
    struct sc_cert_copy copy = { 0 };

    if (file->pathname) {
        return sc_local_file_load(
            file->pathname, buf, len, NULL, false, SC_CERT_FILE_BACKUP_MAX);
    }
    copy.file_object = true;
    copy.file_instance = file->file_instance;

    return sc_cert_copy_dst_load(&copy, buf, len);
}

/**
 * @brief Count the protected files that are missing or not accessible.
 * @param protect Files that the datalink loads.
 * @param count Number of entries in protect.
 * @return number of files without a known size
 */
static unsigned sc_protected_files_missing(
    const struct sc_protected_file *protect, unsigned count)
{
    BACNET_UNSIGNED_INTEGER size = 0;
    unsigned missing = 0;
    unsigned i = 0;

    for (i = 0; i < count; i++) {
        if (!protect[i].pathname) {
            if (bacfile_file_size(protect[i].file_instance) == 0) {
                missing++;
            }
        } else if (!bacfile_pathname_file_size(protect[i].pathname, &size)) {
            missing++;
        }
    }

    return missing;
}

/**
 * @brief Undo a rename that sc_dirty_file_remove() did not complete, because
 *  the process stopped. A live PEM or the private key can be a link to the
 *  dirty file, and is missing until the file has its name again.
 * @param dirty Dirty pathname.
 * @param protect Files that the datalink loads.
 * @param count Number of entries in protect.
 */
static void sc_dirty_file_rename_undo(
    const char *dirty, const struct sc_protected_file *protect, unsigned count)
{
    const unsigned missing = sc_protected_files_missing(protect, count);
    char *aside = NULL;
    char *digit = NULL;
    char found = 0;
    unsigned files = 0;

    if ((missing == 0) || filename_path_denied_name(dirty) ||
        bacfile_pathname_file_exists(dirty)) {
        return;
    }
    aside = sc_dirty_file_aside_first(dirty);
    if (!aside) {
        return;
    }
    digit = &aside[strlen(aside) - 1];
    for (*digit = '0'; *digit <= '9'; (*digit)++) {
        if (!filename_path_denied_name(aside) &&
            bacfile_pathname_file_exists(aside)) {
            found = *digit;
            files++;
        }
    }
    if (files == 1) {
        *digit = found;
        if (bacfile_pathname_file_rename(aside, dirty) &&
            (sc_protected_files_missing(protect, count) >= missing)) {
            /* this file is not the cause */
            (void)bacfile_pathname_file_rename(dirty, aside);
        }
    } else if (files > 1) {
        *digit = found;
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "A live certificate or key file is missing. It can be a link to "
            "%s, which has now one of %u names like %s. Rename the correct "
            "file.\n",
            dirty, files, aside);
    }
    free(aside);
}

/**
 * @brief Check that a protected file still has the same data.
 * @param file Protected file.
 * @param buf Data read before, or NULL when only the size is known.
 * @param len Number of octets read before.
 * @return true when the file is readable and not different.
 */
static bool sc_protected_file_same(
    const struct sc_protected_file *file, const uint8_t *buf, size_t len)
{
    BACNET_UNSIGNED_INTEGER size = 0;
    uint8_t *check = NULL;
    size_t check_len = 0;
    bool same = false;

    if (file->pathname &&
        (!bacfile_pathname_file_size(file->pathname, &size) || (size != len))) {
        return false;
    }
    if (file->pathname && !buf) {
        return true;
    }
    same = sc_protected_file_load(file, &check, &check_len) &&
        (check_len == len) && ((len == 0) || (memcmp(check, buf, len) == 0));
    free(check);

    return same;
}

/**
 * @brief Remove one dirty file, and keep the protected files.
 *  A protected pathname can be a link to the dirty file, and then the
 *  dirty file holds the only data. Rename the dirty file first, and remove
 *  it only when each protected file still has its data. If not, the rename
 *  back restores the same file. A new copy of a private key could get
 *  permissions that let other users read it.
 * @param dirty Dirty pathname.
 * @param protect Files that the datalink loads.
 * @param count Number of protected pathnames.
 * @return true when no dirty file remains and no protected file changed.
 */
static bool sc_dirty_file_remove(
    const char *dirty, struct sc_protected_file *protect, unsigned count)
{
    BACNET_UNSIGNED_INTEGER size = 0;
    char *aside = NULL;
    unsigned i = 0;
    bool readable = true;
    bool ok = false;

    /* Never remove a file that is a protected file by name. A link to a
       protected file is removed below, and the protected file stays. */
    if (filename_path_denied_name(dirty)) {
        return false;
    }
    /* A link is not known when the protected file cannot be read. A file
       that is not accessible also looks like a missing file, so do not use
       the existence check here. The datalink cannot start without these
       files. Only the size is known for a file that is too large. */
    for (i = 0; readable && (i < count); i++) {
        protect[i].skip = false;
        if (!sc_protected_file_load(
                &protect[i], &protect[i].buf, &protect[i].len)) {
            /* another port does not need to have its files yet */
            protect[i].skip = protect[i].other_port && protect[i].pathname &&
                !bacfile_pathname_file_exists(protect[i].pathname);
            if (!protect[i].skip) {
                size = 0;
                readable = protect[i].pathname &&
                    bacfile_pathname_file_size(protect[i].pathname, &size) &&
                    (size > SC_CERT_FILE_BACKUP_MAX);
                protect[i].len = (size_t)size;
            }
        }
    }
    if (!readable) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "A live certificate or key file cannot be read, so %s is kept.\n",
            dirty);
    } else if (!bacfile_pathname_file_exists(dirty)) {
        /* A symbolic link to a missing file also looks like a missing file.
           Remove the link, or a write would create the link target. */
        ok = bacfile_pathname_file_delete(dirty);
    } else {
        aside = sc_dirty_file_aside(dirty);
        ok = aside && bacfile_pathname_file_rename(dirty, aside);
        if (ok) {
            for (i = 0; ok && (i < count); i++) {
                ok = protect[i].skip ||
                    sc_protected_file_same(
                         &protect[i], protect[i].buf, protect[i].len);
            }
            ok = ok && bacfile_pathname_file_delete(aside);
            if (!ok && !bacfile_pathname_file_rename(aside, dirty)) {
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "File %s cannot be restored from %s.\n", dirty, aside);
            }
        }
    }
    free(aside);
    for (i = 0; i < count; i++) {
        free(protect[i].buf);
        protect[i].buf = NULL;
    }

    return ok;
}

/**
 * @brief Check if another port loads the dirty file of this port.
 *  That port can use the File object, or its pathname, without a dirty file.
 *  A write to the dirty file would then change the live file of that port.
 * @param object_instance Network Port instance that has the dirty file.
 * @param index Certificate slot that has the dirty file.
 * @param dirty Dirty pathname of the slot.
 * @return true when the dirty file is a live file of another port.
 */
static bool sc_dirty_file_other_port(
    uint32_t object_instance, uint8_t index, const char *dirty)
{
    const uint32_t dirty_instance =
        sc_certificate_slot_file(object_instance, index);
    uint32_t file_instance = 0;
    uint32_t port = 0;
    const char *live = NULL;
    unsigned i = 0;
    uint8_t slot = 0;

    for (i = 0; i < Network_Port_Count(); i++) {
        port = Network_Port_Index_To_Instance(i);
        if ((port == object_instance) || !Network_Port_SC_Params(port)) {
            continue;
        }
        for (slot = 0; slot < SC_CERT_FILE_SLOTS; slot++) {
            file_instance = sc_certificate_slot_file(port, slot);
            if (file_instance == BACNET_MAX_INSTANCE) {
                continue;
            }
            live = Network_Port_SC_Certificate_Live_Path(port, slot, NULL);
            if (!live) {
                /* this slot uses the File object directly */
                if (file_instance == dirty_instance) {
                    live = dirty;
                } else {
                    live = bacfile_pathname(file_instance);
                }
            }
            if (live && (strcmp(live, dirty) == 0)) {
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "Network Port %lu: dirty certificate file %s is a live "
                    "file of Network Port %lu. Use a different File object.\n",
                    (unsigned long)object_instance, dirty, (unsigned long)port);
                return true;
            }
        }
    }

    return false;
}

/**
 * @brief Find the live file that an entry of a mark names.
 * @param object_instance Network Port instance.
 * @param path Pathname in the entry. It has no NUL at the end.
 * @param path_len Number of characters in path.
 * @return live pathname of a staged slot, or NULL when no slot has it, or
 *  when it is the private key file.
 */
static const char *sc_apply_mark_live_path(
    uint32_t object_instance, const uint8_t *path, size_t path_len)
{
    const char *active = NULL;
    const char *dirty = NULL;
    uint8_t index = 0;

    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        if (sc_certificate_paths(object_instance, index, &active, &dirty) &&
            (strlen(active) == path_len) &&
            (memcmp(active, path, path_len) == 0)) {
            if (sc_file_is_private_key(
                    active,
                    Network_Port_Certificate_Key_File_Path(object_instance))) {
                return NULL;
            }
            return active;
        }
    }

    return NULL;
}

/**
 * @brief Restore the live files of an activation that is not complete.
 * @param object_instance Network Port instance.
 * @param mark Pathname of the mark.
 * @return true when the live files have the data of the mark, and the
 *  mark is removed.
 */
static bool sc_apply_mark_recover(uint32_t object_instance, const char *mark)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    struct {
        const char *active;
        const uint8_t *data;
        size_t len;
    } entry[SC_CERT_FILE_SLOTS];
    uint8_t *buf = NULL;
    size_t buf_len = 0;
    size_t len = 0;
    uint32_t path_len = 0;
    uint32_t data_len = 0;
    unsigned count = 0;
    unsigned i = 0;
    bool ok = true;

    if (sc_apply_mark_load(mark, &buf, &buf_len) != SC_APPLY_MARK_COMPLETE) {
        return false;
    }
    buf_len -= sizeof(uint32_t);
    /* check all entries before a file is written */
    len = SC_CERT_FILE_APPLY_ID_LEN;
    while (ok && (len < buf_len)) {
        if ((count >= SC_CERT_FILE_SLOTS) ||
            ((buf_len - len) < (2 * sizeof(uint32_t)))) {
            ok = false;
            break;
        }
        len += (size_t)decode_unsigned32(&buf[len], &path_len);
        len += (size_t)decode_unsigned32(&buf[len], &data_len);
        if ((path_len > (buf_len - len)) ||
            (data_len > (buf_len - len - path_len))) {
            ok = false;
            break;
        }
        entry[count].active =
            sc_apply_mark_live_path(object_instance, &buf[len], path_len);
        entry[count].data = &buf[len + path_len];
        entry[count].len = data_len;
        ok = (entry[count].active != NULL);
        count++;
        len += (size_t)path_len + data_len;
    }
    /* Restore in reverse write order. A later file can hold the space that
       an earlier file needs when the storage is full. */
    for (i = count; ok && (i-- > 0);) {
        ok = sc_local_file_same(entry[i].active, entry[i].data, entry[i].len) ||
            sc_local_file_store(entry[i].active, entry[i].data, entry[i].len);
    }
    for (i = 0; ok && (i < count); i++) {
        ok = sc_local_file_same(entry[i].active, entry[i].data, entry[i].len) &&
            bacfile_pathname_file_sync(entry[i].active);
    }
    free(buf);
    /* without its data, the mark does not restore the files again */
    ok = ok && (sc_apply_mark_clear(mark) || !sc_apply_mark_complete(mark));
    if (params) {
        params->Live_Files_Invalid = !ok;
    }
    if (ok) {
        debug_log_fprintf(
            DEBUG_LOG_NOTICE, stderr,
            "Network Port %lu: the last activation of the certificate files "
            "was not complete. The live files are restored.\n",
            (unsigned long)object_instance);
    } else {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Network Port %lu: the last activation of the certificate files "
            "is not complete, and the live files cannot be restored. Correct "
            "the live files, and then remove %s.\n",
            (unsigned long)object_instance, mark);
    }

    return ok;
}

/**
 * @brief Remove the dirty files of one port.
 * @param object_instance Network Port instance.
 * @param protect Receives the files of all ports that the datalinks load. It
 *  has space for SC_PROTECTED_FILES_MAX files.
 * @return false when a dirty file cannot be replaced safely.
 */
static bool sc_dirty_files_reset(
    uint32_t object_instance, struct sc_protected_file *protect)
{
    const char *active = NULL;
    const char *dirty = NULL;
    const char *staged = NULL;
    char *mark = NULL;
    bool incomplete = false;
    unsigned count = 0;
    uint8_t index = 0;

    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        if (sc_certificate_paths(object_instance, index, &active, &dirty)) {
            if (sc_dirty_file_other_port(object_instance, index, dirty)) {
                return false;
            }
            if (!staged) {
                staged = dirty;
            }
        }
    }
    if (!staged) {
        return true;
    }
    count = sc_protected_files_add(object_instance, false, protect);
    count += sc_protected_files_add_others(object_instance, &protect[count]);
    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        if (sc_certificate_paths(object_instance, index, &active, &dirty)) {
            sc_dirty_file_rename_undo(dirty, protect, count);
        }
    }
    mark = sc_apply_mark_pathname(staged, &incomplete);
    if (!mark) {
        return false;
    }
    if (!incomplete) {
        /* remove a mark that was not fully stored */
        if (bacfile_pathname_file_exists(mark)) {
            (void)sc_apply_mark_clear(mark);
        }
        (void)bacfile_pathname_file_delete(mark);
    } else {
        incomplete = !sc_apply_mark_recover(object_instance, mark);
    }
    free(mark);
    if (incomplete) {
        return false;
    }
    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        if (!sc_certificate_paths(object_instance, index, &active, &dirty)) {
            continue;
        }
        if (!sc_dirty_file_remove(dirty, protect, count)) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Network Port %lu: dirty certificate file %s cannot be "
                "replaced safely.\n",
                (unsigned long)object_instance, dirty);
            return false;
        }
    }

    return true;
}

/**
 * @brief Remove leftover dirty certificate files at startup.
 *  A leftover dirty file can be a symbolic link or a hard link to the live
 *  PEM or to the private key. A BACnet client could then read or write that
 *  file through the File object. The next discard creates independent dirty
 *  files from the live PEM files.
 *  When the process stopped during an activation, a live file can be
 *  incomplete. Then restore the live files first.
 * @note Call this once before the first discard, after the certificate and
 *  private key pathnames and File objects of all ports are set. Staged data
 * does not survive a restart. The file backend must have a delete callback and
 * a rename callback.
 * @param object_instance Network Port instance.
 * @return false when a dirty file cannot be replaced safely. The caller must
 *  not give BACnet clients access to the File objects.
 */
bool Network_Port_SC_Certificate_Dirty_Files_Reset(uint32_t object_instance)
{
    struct sc_protected_file *protect = NULL;
    bool status = false;

    protect = calloc(SC_PROTECTED_FILES_MAX, sizeof(*protect));
    if (protect) {
        status = sc_dirty_files_reset(object_instance, protect);
        free(protect);
    }

    return status;
}

/**
 * @brief Copy between the dirty File objects and the active certificate paths.
 *  The copy is all-or-nothing across the operational and issuer files.
 * @param object_instance Network Port instance.
 * @param to_active true copies dirty onto active. false copies active onto
 * dirty.
 * @param copy Entries set to zero, for the slots and the files of all ports.
 * @param protect Entries set to zero, for the files of all ports.
 * @return false when a configured certificate file fails to copy. No file
 *  is modified in that case.
 */
static bool sc_certificate_files_copy_all(
    uint32_t object_instance,
    bool to_active,
    struct sc_cert_copy *copy,
    struct sc_protected_file *protect)
{
    unsigned count = 0;
    unsigned others = 0;
    unsigned i = 0;
    uint8_t index = 0;
    const char *active = NULL;
    const char *dirty = NULL;
    const char *key = NULL;
    uint32_t file_instance = 0;
    uint8_t live_slot[SC_CERT_FILE_SLOTS] = { 0 };
    bool keep_data[SC_CERT_FILE_SLOTS] = { false };
    bool issuer[SC_CERT_FILE_SLOTS] = { false };
    const char *staged = NULL;
    char *mark = NULL;
    bool mark_before = false;
    bool changed = false;
    bool damaged = false;
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    bool ok = false;

    /* The datalink can load one live file for more than one slot. The file
       must then keep what each of those slots needs. */
    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        (void)Network_Port_SC_Certificate_Live_Path(
            object_instance, index, &live_slot[index]);
        if (!to_active ||
            (sc_certificate_slot_file(object_instance, index) ==
             BACNET_MAX_INSTANCE)) {
            /* a dirty file can be empty */
            continue;
        }
        if (index == 0) {
            keep_data[live_slot[index]] = true;
        } else {
            issuer[live_slot[index]] = true;
        }
    }
    for (index = 0; index < SC_CERT_FILE_SLOTS; index++) {
        if (!sc_certificate_paths(object_instance, index, &active, &dirty)) {
            file_instance = sc_certificate_slot_file(object_instance, index);
            if ((file_instance != BACNET_MAX_INSTANCE) &&
                (live_slot[index] == index)) {
                /* The datalink uses this file directly. It is not copied, and
                   it must keep its data. */
                copy[count].read_only = true;
                copy[count].keep_data = keep_data[index];
                copy[count].issuer = issuer[index];
                copy[count].file_instance = file_instance;
                copy[count].file_object = !active || (active[0] == '\0');
                copy[count].dst =
                    copy[count].file_object ? "File object" : active;
                count++;
            }
            continue;
        }
        /* One PEM file can hold the certificate and the private key. A
           discard would copy the key into the readable dirty file, and an
           activation would overwrite the key. */
        key = Network_Port_Certificate_Key_File_Path(object_instance);
        if (sc_file_is_private_key(active, key)) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Network Port %lu: certificate file %s is, or can be, the "
                "private key file.\n",
                (unsigned long)object_instance, active);
            return false;
        }
        /* The dirty pathname can match another protected file, such as the
           private key. The device-local file API skips the denied paths,
           so refuse that file here before any copy. */
        if ((strcmp(dirty, active) != 0) &&
            (filename_path_denied(dirty) ||
             sc_file_is_private_key(dirty, key))) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Network Port %lu: certificate file %s is a protected file.\n",
                (unsigned long)object_instance, dirty);
            return false;
        }
        if (!to_active &&
            sc_dirty_file_other_port(object_instance, index, dirty)) {
            return false;
        }
        copy[count].src = to_active ? dirty : active;
        copy[count].dst = to_active ? active : dirty;
        copy[count].read_only = (strcmp(dirty, active) == 0);
        /* File_Size = 0 clears an issuer certificate. The datalink cannot
           start without the operational certificate, so an empty staged
           file does not replace it. */
        copy[count].keep_data = keep_data[index];
        copy[count].issuer = issuer[index];
        count++;
        if (!staged) {
            staged = dirty;
        }
    }
    if (!staged) {
        /* no certificate is copied */
        return true;
    }
    if (!to_active) {
        /* A live file of another port can be a link to a dirty file. Verify
           these files after the copy. */
        others = sc_protected_files_add_others(object_instance, protect);
        for (i = 0; i < others; i++) {
            copy[count].read_only = true;
            copy[count].file_instance = protect[i].file_instance;
            copy[count].file_object = !protect[i].pathname;
            copy[count].dst =
                protect[i].pathname ? protect[i].pathname : "File object";
            count++;
        }
    }
    if (to_active && params && params->Dirty_Files_Invalid) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Network Port %lu: the last discard of the certificate files "
            "failed, and a dirty file can be incomplete. Discard the changes "
            "again before the next activation.\n",
            (unsigned long)object_instance);
        return false;
    }
    mark = sc_apply_mark_pathname(staged, &mark_before);
    if (!mark) {
        return false;
    }
    if (mark_before) {
        mark_before = !sc_apply_mark_recover(object_instance, mark);
    }
    if (mark_before ||
        (bacfile_pathname_file_exists(mark) && !sc_apply_mark_clear(mark))) {
        /* an old mark could be there again after a power failure */
        free(mark);
        return false;
    }
    ok = sc_local_files_copy(
        copy, count, !to_active, to_active ? mark : NULL, &changed, &damaged);
    free(mark);
    if (params && !to_active) {
        if (ok) {
            params->Dirty_Files_Invalid = false;
        } else if (damaged) {
            params->Dirty_Files_Invalid = true;
        }
    } else if (params) {
        if (ok && params->Live_Files_Invalid) {
            /* A live file can already have the new data, and is then not
               written again. It was possibly not synced, and the datalink
               did not load it. */
            for (i = 0; ok && (i < count); i++) {
                if (!copy[i].read_only) {
                    ok = bacfile_pathname_file_sync(copy[i].dst);
                }
            }
            if (ok) {
                params->Live_Files_Invalid = false;
                changed = true;
            }
        } else if (damaged) {
            params->Live_Files_Invalid = true;
        }
    }
    if (!ok && !changed) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Network Port %lu: certificate file %s failed. "
            "Files were not changed.\n",
            (unsigned long)object_instance, to_active ? "apply" : "discard");
    } else if (to_active && changed) {
        Network_Port_SC_Certificate_File_Reload_Set(object_instance, true);
    }

    return ok;
}

/**
 * @brief Copy between the dirty File objects and the active certificate paths.
 *  The copy is all-or-nothing across the operational and issuer files.
 * @param object_instance Network Port instance.
 * @param to_active true copies dirty onto active. false copies active onto
 * dirty.
 * @return false when a configured certificate file fails to copy. No file
 *  is modified in that case.
 */
static bool sc_certificate_files_copy(uint32_t object_instance, bool to_active)
{
    struct sc_cert_copy *copy = NULL;
    struct sc_protected_file *protect = NULL;
    bool status = false;

    copy = calloc(SC_CERT_FILE_SLOTS + SC_PROTECTED_FILES_MAX, sizeof(*copy));
    protect = calloc(SC_PROTECTED_FILES_MAX, sizeof(*protect));
    if (copy && protect) {
        status = sc_certificate_files_copy_all(
            object_instance, to_active, copy, protect);
    }
    free(copy);
    free(protect);

    return status;
}

void Network_Port_SC_Pending_Params_Apply(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    if (!params) {
        return;
    }

    if (!sc_certificate_files_copy(object_instance, true)) {
        /* keep all pending changes until certificate activation succeeds */
        (void)Network_Port_Changes_Pending_Set(object_instance, true);
        return;
    }

    params->Max_BVLC_Length_Accepted = params->Max_BVLC_Length_Accepted_dirty;
    params->Max_NPDU_Length_Accepted = params->Max_NPDU_Length_Accepted_dirty;
    params->SC_Minimum_Reconnect_Time = params->SC_Minimum_Reconnect_Time_dirty;
    params->SC_Maximum_Reconnect_Time = params->SC_Maximum_Reconnect_Time_dirty;
    params->SC_Connect_Wait_Timeout = params->SC_Connect_Wait_Timeout_dirty;
    params->SC_Disconnect_Wait_Timeout =
        params->SC_Disconnect_Wait_Timeout_dirty;
    params->SC_Heartbeat_Timeout = params->SC_Heartbeat_Timeout_dirty;

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    memcpy(
        params->SC_Primary_Hub_URI, params->SC_Primary_Hub_URI_dirty,
        sizeof(params->SC_Primary_Hub_URI));
    memcpy(
        params->SC_Failover_Hub_URI, params->SC_Failover_Hub_URI_dirty,
        sizeof(params->SC_Failover_Hub_URI));

    params->SC_Hub_Function_Enable = params->SC_Hub_Function_Enable_dirty;

    memcpy(
        params->SC_Hub_Function_Accept_URIs,
        params->SC_Hub_Function_Accept_URIs_dirty,
        sizeof(params->SC_Hub_Function_Accept_URIs));

    Network_Port_SC_Hub_Function_Binding_Set(
        object_instance, params->SC_Hub_Function_Binding_dirty);
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */

#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    params->SC_Direct_Connect_Initiate_Enable =
        params->SC_Direct_Connect_Initiate_Enable_dirty;
    params->SC_Direct_Connect_Accept_Enable =
        params->SC_Direct_Connect_Accept_Enable_dirty;

    memcpy(
        params->SC_Direct_Connect_Accept_URIs,
        params->SC_Direct_Connect_Accept_URIs_dirty,
        sizeof(params->SC_Direct_Connect_Accept_URIs));

    Network_Port_SC_Direct_Connect_Binding_Set(
        object_instance, params->SC_Direct_Connect_Binding_dirty);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */
}

void Network_Port_SC_Pending_Params_Discard(uint32_t object_instance)
{
    BACNET_SC_PARAMS *params = Network_Port_SC_Params(object_instance);
    uint16_t port = 0;
    char *ifname = NULL;

    if (!params) {
        return;
    }
    if (!sc_certificate_files_copy(object_instance, false)) {
        /* the staged certificate is still in the dirty file */
        (void)Network_Port_Changes_Pending_Set(object_instance, true);
        if (params->Pending_Params_Valid) {
            /* keep the staged parameters with the staged certificate */
            return;
        }
        /* The first discard sets the pending parameters at startup.
           Without that, an activation would apply zeros. */
    }
    params->Pending_Params_Valid = true;

    params->Max_BVLC_Length_Accepted_dirty = params->Max_BVLC_Length_Accepted;
    params->Max_NPDU_Length_Accepted_dirty = params->Max_NPDU_Length_Accepted;
    params->SC_Minimum_Reconnect_Time_dirty = params->SC_Minimum_Reconnect_Time;
    params->SC_Maximum_Reconnect_Time_dirty = params->SC_Maximum_Reconnect_Time;
    params->SC_Connect_Wait_Timeout_dirty = params->SC_Connect_Wait_Timeout;
    params->SC_Disconnect_Wait_Timeout_dirty =
        params->SC_Disconnect_Wait_Timeout;
    params->SC_Heartbeat_Timeout_dirty = params->SC_Heartbeat_Timeout;
#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    memcpy(
        params->SC_Primary_Hub_URI_dirty, params->SC_Primary_Hub_URI,
        sizeof(params->SC_Primary_Hub_URI_dirty));
    memcpy(
        params->SC_Failover_Hub_URI_dirty, params->SC_Failover_Hub_URI,
        sizeof(params->SC_Failover_Hub_URI_dirty));

    params->SC_Hub_Function_Enable_dirty = params->SC_Hub_Function_Enable;

    memcpy(
        params->SC_Hub_Function_Accept_URIs_dirty,
        params->SC_Hub_Function_Accept_URIs,
        sizeof(params->SC_Hub_Function_Accept_URIs));

    Network_Port_SC_Hub_Function_Binding_get(object_instance, &port, &ifname);
    snprintf(
        params->SC_Hub_Function_Binding_dirty,
        sizeof(params->SC_Hub_Function_Binding_dirty), "%s:%d", ifname, port);
#else
    (void)port;
    (void)ifname;
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */

#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    params->SC_Direct_Connect_Initiate_Enable_dirty =
        params->SC_Direct_Connect_Initiate_Enable;
    params->SC_Direct_Connect_Accept_Enable_dirty =
        params->SC_Direct_Connect_Accept_Enable;

    memcpy(
        params->SC_Direct_Connect_Accept_URIs_dirty,
        params->SC_Direct_Connect_Accept_URIs,
        sizeof(params->SC_Direct_Connect_Accept_URIs));

    Network_Port_SC_Direct_Connect_Binding_get(object_instance, &port, &ifname);
    snprintf(
        params->SC_Direct_Connect_Binding_dirty,
        sizeof(params->SC_Direct_Connect_Binding_dirty), "%s:%d", ifname, port);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */
}
