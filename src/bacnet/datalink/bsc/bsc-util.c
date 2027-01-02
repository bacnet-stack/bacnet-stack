/**
 * @file
 * @brief module for common function for BACnet/SC implementation
 * @author Kirill Neznamov <kirill.neznamov@dsr-corporation.com>
 * @date Jule 2022
 * SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <stdlib.h>
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/object/netport.h"
#include "bacnet/basic/object/sc_netport.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/datalink/bsc/bsc-util.h"
#include "bacnet/datalink/bsc/bsc-datalink.h"

/**
 * @brief Map websocket return code to BACnet/SC return code
 * @param ret - websocket return code
 * @return BACnet/SC return code
 */
BSC_SC_RET bsc_map_websocket_retcode(BSC_WEBSOCKET_RET ret)
{
    switch (ret) {
        case BSC_WEBSOCKET_SUCCESS:
            return BSC_SC_SUCCESS;
        case BSC_WEBSOCKET_NO_RESOURCES:
            return BSC_SC_NO_RESOURCES;
        case BSC_WEBSOCKET_BAD_PARAM:
            return BSC_SC_BAD_PARAM;
        case BSC_WEBSOCKET_INVALID_OPERATION:
        default:
            return BSC_SC_INVALID_OPERATION;
    }
}

/**
 * @brief Copy BACnet Secure Connect VMAC address
 * @param dst - destination VMAC address
 * @param src - source VMAC address
 */
void bsc_copy_vmac(BACNET_SC_VMAC_ADDRESS *dst, BACNET_SC_VMAC_ADDRESS *src)
{
    memcpy(dst->address, src->address, sizeof(src->address));
}

/**
 * @brief Copy the BACnet Secure Connect UUID
 * @param dst - destination UUID
 * @param src - source UUID
 */
void bsc_copy_uuid(BACNET_SC_UUID *dst, const BACNET_SC_UUID *src)
{
    memcpy(dst->uuid, src->uuid, sizeof(src->uuid));
}

/**
 * @brief Convert BACnet Secure Connect VMAC address to string
 * @param vmac - VMAC address
 * @return string representation of VMAC address
 */
char *bsc_vmac_to_string(BACNET_SC_VMAC_ADDRESS *vmac)
{
    static char buf[128];
    snprintf(
        buf, sizeof(buf), "%02x%02x%02x%02x%02x%02x", vmac->address[0],
        vmac->address[1], vmac->address[2], vmac->address[3], vmac->address[4],
        vmac->address[5]);
    return buf;
}

/**
 * @brief Convert BACnet Secure Connect UUID to string
 * @param uuid - UUID
 * @return string representation of UUID
 */
char *bsc_uuid_to_string(const BACNET_SC_UUID *uuid)
{
    static char buf[128];
    snprintf(
        buf, sizeof(buf),
        "%02x%02x%02x%02x-%02x%02x%02x%02x-%02x%02x%02x%02x-%02x%02x%02x%02x",
        uuid->uuid[0], uuid->uuid[1], uuid->uuid[2], uuid->uuid[3],
        uuid->uuid[4], uuid->uuid[5], uuid->uuid[6], uuid->uuid[7],
        uuid->uuid[8], uuid->uuid[9], uuid->uuid[10], uuid->uuid[11],
        uuid->uuid[12], uuid->uuid[13], uuid->uuid[14], uuid->uuid[15]);
    return buf;
}

/*
 * bsc_node_load_cert_bacfile loads one credentional file from bacfile object
 * Note: the function adds null-terminated byte to loaded file
 * (certificate, certificate key).
 * The MbedTLS PEM parser requires data to be null-terminated.
 */
#ifdef CONFIG_MBEDTLS
#define ZERO_BYTE 1
#else
#define ZERO_BYTE 0
#endif

/* certificate slots of a Network Port: the operational certificate, and then
   each issuer certificate */
#define BSC_CERT_SLOT_OPERATIONAL 0
#define BSC_CERT_SLOT_ISSUER(index) ((index) + 1)
#define BSC_CERT_SLOT_MAX (BACNET_ISSUER_CERT_FILE_MAX + 1)

/**
 * @brief File object of a certificate slot.
 * @param netport_instance - Network Port instance
 * @param slot - certificate slot
 * @return File object-instance, or BACNET_MAX_INSTANCE when it is unset
 */
static uint32_t bsc_node_cert_file(uint32_t netport_instance, unsigned slot)
{
    if (slot == BSC_CERT_SLOT_OPERATIONAL) {
        return Network_Port_Operational_Certificate_File(netport_instance);
    }

    return Network_Port_Issuer_Certificate_File(
        netport_instance, (uint8_t)(slot - 1));
}

/**
 * @brief Active PEM path of a certificate slot, if configured.
 *  When an active path is configured, that file is the live PEM and the
 *  File object pathname is the dirty temp file. When NULL is returned,
 *  the caller falls back to the BACnet File object callbacks directly.
 *  Another port can use the same File object, so only the slots of this
 *  port are used. Another slot of this port with the same File object and
 *  an active path shows that the File object holds staged data.
 * @param netport_instance - Network Port instance
 * @param slot - certificate slot
 * @return active pathname, or NULL when no active path is configured
 */
static const char *
bsc_node_cert_active_pathname(uint32_t netport_instance, unsigned slot)
{
    const char *pathname = NULL;
    uint32_t file_instance = 0;
    unsigned i = 0;
    unsigned n = 0;

    file_instance = bsc_node_cert_file(netport_instance, slot);
    /* 4194303 is not a File object (135-2024 Clause 12). */
    if (file_instance == BACNET_MAX_INSTANCE) {
        return NULL;
    }
    for (n = 0; n < BSC_CERT_SLOT_MAX; n++) {
        /* start with the slot itself */
        i = (slot + n) % BSC_CERT_SLOT_MAX;
        if (bsc_node_cert_file(netport_instance, i) != file_instance) {
            continue;
        }
        if (i == BSC_CERT_SLOT_OPERATIONAL) {
            pathname = Network_Port_Operational_Certificate_File_Path(
                netport_instance);
        } else {
            pathname = Network_Port_Issuer_Certificate_File_Path(
                netport_instance, (uint8_t)(i - 1));
        }
        if (pathname && (pathname[0] != '\0')) {
            return pathname;
        }
    }

    return NULL;
}

/**
 * @brief Load certificate from the active PEM, or from the File object
 *  when no active path is configured.
 * @param netport_instance - Network Port instance
 * @param slot - certificate slot
 * @param pbuf - pointer to the buffer. NULL when the file is empty and
 *  allow_empty is true.
 * @param psize - pointer to the size
 * @param allow_empty - true when a File_Size of 0 means no certificate
 *  and is not a failure
 * @return true if successful, else false
 */
static bool bsc_node_load_cert_bacfile(
    uint32_t netport_instance,
    unsigned slot,
    uint8_t **pbuf,
    size_t *psize,
    bool allow_empty)
{
    const uint32_t file_instance = bsc_node_cert_file(netport_instance, slot);
    const char *pathname;
    const char *log_path;
    BACNET_UNSIGNED_INTEGER file_size = 0;
    uint32_t file_length;
    uint8_t *buf;

    *pbuf = NULL;
    *psize = 0;
    pathname = bsc_node_cert_active_pathname(netport_instance, slot);
    if (pathname) {
        if (!bacfile_pathname_file_size(pathname, &file_size)) {
            return false;
        }
    } else {
        file_size = bacfile_file_size(file_instance);
    }
    if (file_size == 0) {
        return allow_empty;
    }
    *psize = (size_t)file_size + ZERO_BYTE;

    buf = calloc(1, *psize);
    if (buf == NULL) {
        *psize = 0;
        return false;
    }

    if (pathname) {
        file_length = bacfile_pathname_read(
            pathname, buf, (uint32_t)(*psize - ZERO_BYTE));
    } else {
        file_length =
            bacfile_read(file_instance, buf, (uint32_t)(*psize - ZERO_BYTE));
    }
#ifdef CONFIG_MBEDTLS
    buf[*psize - 1] = 0;
#endif
    if (file_length == 0) {
        log_path = pathname ? pathname : bacfile_pathname(file_instance);
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "BSC: Can't read %s file\n",
            log_path ? log_path : "(null)");
        free(buf);
        *psize = 0;
        return false;
    }
    *pbuf = buf;
    return true;
}

/**
 * @brief Return the PEM length of one certificate buffer.
 *  Issuer certificate files hold PEM text (135-2024
 *  Issuer_Certificate_Files). A trailing NUL is not part of that text.
 * @param buf Certificate bytes.
 * @param size Number of certificate bytes, without the TLS terminator.
 * @return Number of PEM bytes.
 */
static size_t bsc_pem_payload_len(const uint8_t *buf, size_t size)
{
    while ((size > 0) && (buf[size - 1] == 0)) {
        size--;
    }

    return size;
}

/**
 * @brief Load the issuer certificates of a port into one PEM chain.
 *  An issuer reference of 4194303 is unset (135-2024 Clause 12).
 *  An issuer slot with a File_Size of 0 holds no certificate and is
 *  skipped (135-2024 Clause 12.56.101). At least one slot must hold one.
 * @param netport_instance - Network Port instance
 * @param pbuf - receives the allocated chain
 * @param psize - receives the chain size, including the terminating
 *  zero byte when the TLS library needs one
 * @return true if at least one issuer certificate was loaded, else false
 */
static bool bsc_node_load_issuer_chain(
    uint32_t netport_instance, uint8_t **pbuf, size_t *psize)
{
    uint8_t *slot_buf[BACNET_ISSUER_CERT_FILE_MAX] = { NULL };
    size_t slot_size[BACNET_ISSUER_CERT_FILE_MAX] = { 0 };
    uint8_t *chain;
    size_t total = 0;
    size_t len;
    unsigned index;
    uint32_t file_instance = 0;
    bool status = true;

    *pbuf = NULL;
    *psize = 0;
    for (index = 0; index < BACNET_ISSUER_CERT_FILE_MAX; index++) {
        file_instance =
            Network_Port_Issuer_Certificate_File(netport_instance, index);
        if (file_instance == BACNET_MAX_INSTANCE) {
            continue;
        }
        status = bsc_node_load_cert_bacfile(
            netport_instance, BSC_CERT_SLOT_ISSUER(index), &slot_buf[index],
            &slot_size[index], true);
        if (!status) {
            break;
        }
        if (slot_buf[index]) {
            len = bsc_pem_payload_len(
                slot_buf[index], slot_size[index] - ZERO_BYTE);
            if (len > 0) {
                /* payload plus room for a separating newline */
                total += len + 1;
            }
        }
    }
    if (status && (total > 0)) {
        chain = calloc(1, total + ZERO_BYTE);
        if (chain) {
            total = 0;
            for (index = 0; index < BACNET_ISSUER_CERT_FILE_MAX; index++) {
                if (!slot_buf[index]) {
                    continue;
                }
                len = bsc_pem_payload_len(
                    slot_buf[index], slot_size[index] - ZERO_BYTE);
                if (len == 0) {
                    continue;
                }
                memcpy(&chain[total], slot_buf[index], len);
                total += len;
                if (chain[total - 1] != '\n') {
                    /* keep each PEM block on its own line */
                    chain[total++] = '\n';
                }
            }
            *pbuf = chain;
            *psize = total + ZERO_BYTE;
        }
    }
    for (index = 0; index < BACNET_ISSUER_CERT_FILE_MAX; index++) {
        free(slot_buf[index]);
    }

    return *pbuf != NULL;
}

/**
 * @brief Load private key via the bacfile backend without exposing it
 *  as a BACnet File object
 * @param pathname - path to the private key file
 * @param pbuf - pointer to the allocated buffer
 * @param psize - pointer to the buffer size
 * @return true if successful, else false
 */
static bool
bsc_node_load_key_file(const char *pathname, uint8_t **pbuf, size_t *psize)
{
    uint32_t file_length;
    uint8_t *buf;
    BACNET_UNSIGNED_INTEGER file_size;

    if (!bacfile_pathname_file_size(pathname, &file_size) || (file_size == 0)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "BSC: Can't read key file %s\n",
            pathname ? pathname : "(null)");
        return false;
    }
    *psize = (size_t)file_size + ZERO_BYTE;
    buf = calloc(1, *psize);
    if (buf == NULL) {
        *psize = 0;
        return false;
    }
    file_length =
        bacfile_pathname_read(pathname, buf, (uint32_t)(*psize - ZERO_BYTE));
#ifdef CONFIG_MBEDTLS
    buf[*psize - 1] = 0;
#endif
    if (file_length == 0) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "BSC: Can't read %s file\n", pathname);
        free(buf);
        *psize = 0;
        return false;
    }
    *pbuf = buf;

    return true;
}

/**
 * @brief Fill BACnet/SC node configuration from network port object
 * @param bsc_conf - pointer to the BACnet/SC node configuration
 * @param event_func - event function
 * @return true if successful, else false
 */
bool bsc_node_conf_fill_from_netport(
    BSC_NODE_CONF *bsc_conf, BSC_NODE_EVENT_FUNC event_func)
{
    uint32_t instance;
    const char *key_path;

    instance = Network_Port_Index_To_Instance(0);
    bsc_conf->ca_cert_chain = NULL;
    bsc_conf->cert_chain = NULL;
    bsc_conf->key = NULL;

    if (!bsc_node_load_issuer_chain(
            instance, &bsc_conf->ca_cert_chain,
            &bsc_conf->ca_cert_chain_size)) {
        bsc_node_conf_cleanup(bsc_conf);
        return false;
    }

    if (!bsc_node_load_cert_bacfile(
            instance, BSC_CERT_SLOT_OPERATIONAL, &bsc_conf->cert_chain,
            &bsc_conf->cert_chain_size, false)) {
        bsc_node_conf_cleanup(bsc_conf);
        return false;
    }

    key_path = Network_Port_Certificate_Key_File_Path(instance);
    if (!bsc_node_load_key_file(
            key_path, &bsc_conf->key, &bsc_conf->key_size)) {
        bsc_node_conf_cleanup(bsc_conf);
        return false;
    }
    bsc_conf->local_uuid =
        (const BACNET_SC_UUID *)Network_Port_SC_Local_UUID(instance);
    Network_Port_MAC_Address_Value(
        instance, bsc_conf->local_vmac.address,
        sizeof(bsc_conf->local_vmac.address));
    bsc_conf->max_local_bvlc_len =
        (uint16_t)Network_Port_Max_BVLC_Length_Accepted(instance);
    bsc_conf->max_local_npdu_len =
        (uint16_t)Network_Port_Max_NPDU_Length_Accepted(instance);
    bsc_conf->connect_timeout_s =
        (uint16_t)Network_Port_SC_Connect_Wait_Timeout(instance);
    bsc_conf->heartbeat_timeout_s =
        (uint16_t)Network_Port_SC_Heartbeat_Timeout(instance);
    bsc_conf->disconnect_timeout_s =
        (uint16_t)Network_Port_SC_Disconnect_Wait_Timeout(instance);
    bsc_conf->reconnnect_timeout_s =
        (uint16_t)Network_Port_SC_Maximum_Reconnect_Time(instance);
    bsc_conf->address_resolution_timeout_s = bsc_conf->connect_timeout_s;
    bsc_conf->address_resolution_freshness_timeout_s =
        bsc_conf->connect_timeout_s;
    bsc_conf->primaryURL = Network_Port_SC_Primary_Hub_URI_char(instance);
    bsc_conf->failoverURL = Network_Port_SC_Failover_Hub_URI_char(instance);
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    bsc_conf->direct_connect_initiate_enable =
        Network_Port_SC_Direct_Connect_Initiate_Enable(instance);
    bsc_conf->direct_connect_accept_enable =
        Network_Port_SC_Direct_Connect_Accept_Enable(instance);
    Network_Port_SC_Direct_Connect_Binding_get(
        instance, &bsc_conf->direct_server_port, &bsc_conf->direct_iface);
#endif
#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    Network_Port_SC_Hub_Function_Binding_get(
        instance, &bsc_conf->hub_server_port, &bsc_conf->hub_iface);
    bsc_conf->hub_function_enabled =
        Network_Port_SC_Hub_Function_Enable(instance);
#endif

#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    bsc_conf->direct_connection_accept_uris =
        Network_Port_SC_Direct_Connect_Accept_URIs_char(instance);
    bsc_conf->direct_connection_accept_uris_len =
        strlen(bsc_conf->direct_connection_accept_uris);
#endif
    bsc_conf->event_func = event_func;
    return true;
}

/**
 * @brief Cleanup BACnet/SC node configuration
 * @param bsc_conf - pointer to the BACnet/SC node configuration
 */
void bsc_node_conf_cleanup(BSC_NODE_CONF *bsc_conf)
{
    bsc_conf->ca_cert_chain_size = 0;
    if (bsc_conf->ca_cert_chain) {
        free(bsc_conf->ca_cert_chain);
    }
    bsc_conf->cert_chain_size = 0;
    if (bsc_conf->cert_chain) {
        free(bsc_conf->cert_chain);
    }
    bsc_conf->key_size = 0;
    if (bsc_conf->key) {
        free(bsc_conf->key);
    }
}

/**
 * @brief Copy string
 * @param dst - destination string
 * @param src - source string
 * @param dst_len - destination string length
 */
void bsc_copy_str(char *dst, const char *src, size_t dst_len)
{
    size_t len;
    if (dst_len > 0) {
        len = strlen(src) >= dst_len ? dst_len - 1 : strlen(src);
        memcpy(dst, src, len);
        dst[len] = 0;
    }
}

/**
 * @brief Set timestamp
 * @param timestamp - pointer to the timestamp
 */
void bsc_set_timestamp(BACNET_DATE_TIME *timestamp)
{
    int16_t utc_offset_minutes;
    bool dst_active;
    datetime_local(
        &timestamp->date, &timestamp->time, &utc_offset_minutes, &dst_active);
}

/**
 * @brief Check if BACnet/SC certificate files exist
 * @return true if all files exist, else false
 */
bool bsc_cert_files_check(uint32_t netport_instance)
{
    uint32_t file_instance;
    const char *active_path;
    const char *key_path;
    BACNET_UNSIGNED_INTEGER file_size = 0;
    unsigned issuer_count = 0;
    unsigned index;

    /* an issuer reference of 4194303 is unset (135-2024 Clause 12).
       A slot with a File_Size of 0 holds no certificate, but at
       least one slot shall hold one (135-2024 Clause 12.56.101) */
    for (index = 0; index < BACNET_ISSUER_CERT_FILE_MAX; index++) {
        file_instance =
            Network_Port_Issuer_Certificate_File(netport_instance, index);
        if (file_instance == BACNET_MAX_INSTANCE) {
            continue;
        }
        active_path = bsc_node_cert_active_pathname(
            netport_instance, BSC_CERT_SLOT_ISSUER(index));
        if (active_path) {
            if (!bacfile_pathname_file_size(active_path, &file_size)) {
                debug_log_fprintf(
                    DEBUG_LOG_ERROR, stderr,
                    "BSC: Issuer Certificate file %u unreadable. Path=%s\n",
                    file_instance, active_path);
                return false;
            }
        } else {
            file_size = bacfile_file_size(file_instance);
        }
        if (file_size > 0) {
            issuer_count++;
        }
    }
    if (issuer_count == 0) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BSC: No Issuer Certificate file has data.\n");
        return false;
    }

    file_instance = Network_Port_Operational_Certificate_File(netport_instance);
    active_path = bsc_node_cert_active_pathname(
        netport_instance, BSC_CERT_SLOT_OPERATIONAL);
    if (active_path) {
        if (!bacfile_pathname_file_size(active_path, &file_size) ||
            (file_size == 0)) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "BSC: Operational Certificate file %u size=0. Path=%s\n",
                file_instance, active_path);
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "BSC: Operational Certificate file not exist\n");
            return false;
        }
        if (bacfile_file_size(file_instance) == 0) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "BSC: Operational Certificate dirty file %u size=0. Path=%s\n",
                file_instance, bacfile_pathname(file_instance));
            return false;
        }
    } else if (bacfile_file_size(file_instance) == 0) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BSC: Operational Certificate file %u size=0. Path=%s\n",
            file_instance, bacfile_pathname(file_instance));
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BSC: Operational Certificate file not exist\n");
        return false;
    }

    key_path = Network_Port_Certificate_Key_File_Path(netport_instance);
    if (!bacfile_pathname_file_size(key_path, &file_size) || (file_size == 0)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BSC: Certificate Key file size=0. Path=%s\n",
            key_path ? key_path : "(null)");
        return false;
    }

    return true;
}

/**
 * @brief Return a return code string for human readable log messages
 * @param ret BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_return_code_to_string(BSC_SC_RET ret)
{
    switch (ret) {
        case BSC_SC_SUCCESS:
            return "SUCCESS";
        case BSC_SC_NO_RESOURCES:
            return "NO_RESOURCES";
        case BSC_SC_BAD_PARAM:
            return "BAD_PARAM";
        case BSC_SC_INVALID_OPERATION:
            return "INVALID_OPERATION";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_socket_event_to_string(BSC_SOCKET_EVENT ev)
{
    switch (ev) {
        case BSC_SOCKET_EVENT_CONNECTED:
            return "CONNECTED";
        case BSC_SOCKET_EVENT_DISCONNECTED:
            return "DISCONNECTED";
        case BSC_SOCKET_EVENT_RECEIVED:
            return "RECEIVED";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_socket_state_to_string(BSC_SOCKET_STATE state)
{
    switch (state) {
        case BSC_SOCK_STATE_IDLE:
            return "IDLE";
        case BSC_SOCK_STATE_AWAITING_WEBSOCKET:
            return "AWAITING_WEBSOCKET";
        case BSC_SOCK_STATE_AWAITING_REQUEST:
            return "AWAITING_REQUEST";
        case BSC_SOCK_STATE_AWAITING_ACCEPT:
            return "AWAITING_ACCEPT";
        case BSC_SOCK_STATE_CONNECTED:
            return "CONNECTED";
        case BSC_SOCK_STATE_DISCONNECTING:
            return "DISCONNECTING";
        case BSC_SOCK_STATE_ERROR:
            return "ERROR";
        case BSC_SOCK_STATE_ERROR_FLUSH_TX:
            return "ERROR_FLUSH_TX";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_websocket_return_to_string(BSC_WEBSOCKET_RET ret)
{
    switch (ret) {
        case BSC_WEBSOCKET_SUCCESS:
            return "SUCCESS";
        case BSC_WEBSOCKET_NO_RESOURCES:
            return "NO_RESOURCES";
        case BSC_WEBSOCKET_BAD_PARAM:
            return "BAD_PARAM";
        case BSC_WEBSOCKET_INVALID_OPERATION:
            return "INVALID_OPERATION";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_websocket_event_to_string(BSC_WEBSOCKET_EVENT event)
{
    switch (event) {
        case BSC_WEBSOCKET_CONNECTED:
            return "CONNECTED";
        case BSC_WEBSOCKET_DISCONNECTED:
            return "DISCONNECTED";
        case BSC_WEBSOCKET_RECEIVED:
            return "RECEIVED";
        case BSC_WEBSOCKET_SENDABLE:
            return "SENDABLE";
        case BSC_WEBSOCKET_SERVER_STARTED:
            return "SERVER_STARTED";
        case BSC_WEBSOCKET_SERVER_STOPPED:
            return "SERVER_STOPPED";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_bvlc_message_type_to_string(BVLC_SC_MESSAGE_TYPE message)
{
    switch (message) {
        case BVLC_SC_RESULT:
            return "RESULT";
        case BVLC_SC_ENCAPSULATED_NPDU:
            return "ENCAPSULATED_NPDU";
        case BVLC_SC_ADDRESS_RESOLUTION:
            return "ADDRESS_RESOLUTION";
        case BVLC_SC_ADDRESS_RESOLUTION_ACK:
            return "ADDRESS_RESOLUTION_ACK";
        case BVLC_SC_ADVERTISIMENT:
            return "ADVERTISIMENT";
        case BVLC_SC_ADVERTISIMENT_SOLICITATION:
            return "ADVERTISIMENT_SOLICITATION";
        case BVLC_SC_CONNECT_REQUEST:
            return "CONNECT_REQUEST";
        case BVLC_SC_CONNECT_ACCEPT:
            return "CONNECT_ACCEPT";
        case BVLC_SC_DISCONNECT_REQUEST:
            return "DISCONNECT_REQUEST";
        case BVLC_SC_DISCONNECT_ACK:
            return "DISCONNECT_ACK";
        case BVLC_SC_HEARTBEAT_REQUEST:
            return "HEARTBEAT_REQUEST";
        case BVLC_SC_HEARTBEAT_ACK:
            return "HEARTBEAT_ACK";
        case BVLC_SC_PROPRIETARY_MESSAGE:
            return "PROPRIETARY_MESSAGE";
        default:
            break;
    }

    return "UNKNOWN";
}

/**
 * @brief Return a string for human readable log messages
 * @param ev BACnet/SC return codes
 * @return return code string for human readable log messages
 */
const char *bsc_context_state_to_string(BSC_CTX_STATE state)
{
    switch (state) {
        case BSC_CTX_STATE_IDLE:
            return "IDLE";
        case BSC_CTX_STATE_INITIALIZING:
            return "INITIALIZING";
        case BSC_CTX_STATE_INITIALIZED:
            return "INITIALIZED";
        case BSC_CTX_STATE_DEINITIALIZING:
            return "DEINITIALIZING";
        default:
            break;
    }

    return "UNKNOWN";
}
