/**
 * @file
 * @brief Datalink environment variables used for the BACnet command line tools
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2009
 * @copyright SPDX-License-Identifier: MIT
 * @ingroup DataLink
 */
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/apdu.h"
#include "bacnet/bacstr.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/filename.h"
#include "bacnet/basic/tsm/tsm.h"
#include "bacnet/basic/bbmd/h_bbmd.h"
#include "bacnet/basic/bbmd6/h_bbmd6.h"
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/object/netport.h"
#include "bacnet/basic/object/bacfile.h"
#include "bacnet/basic/object/sc_netport.h"
#include "bacnet/datalink/bip.h"
#include "bacnet/datalink/bsc/bvlc-sc.h"
#include "bacnet/datalink/bsc/bsc-util.h"
#include "bacnet/datalink/bsc/bsc-datalink.h"
#include "bacnet/datalink/bsc/bsc-event.h"
#include "bacnet/datalink/bvlc.h"
#include "bacnet/datalink/bvlc6.h"
#include "bacnet/datalink/datalink.h"
#include "bacnet/datalink/dlenv.h"
#include "bacnet/datalink/dlmstp.h"
#if defined(BACDL_BSC)
#include "bacfile-init.h"
#endif

/* enable debugging */
static uint16_t Datalink_Debug_Timer_Seconds;
/* timer used to renew Foreign Device Registration */
static uint16_t BBMD_Timer_Seconds;
static uint16_t BBMD_TTL_Seconds = 60000;
/* BBMD variables */
static BACNET_IP_ADDRESS BBMD_Address;
static bool BBMD_Address_Valid;
/** BBMD Result:
 * Positive number (of bytes sent) if registration was successful,
 * 0 if no registration request was made, or
 * -1 if registration attempt failed.
 */
static int BBMD_Result;
#if defined(BACDL_BIP) && BBMD_ENABLED
static BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY BBMD_Table_Entry;
#endif
static uint32_t Network_Port_Instance = 1;

/**
 * @brief Enabled debug printing of BACnet/IPv4 DL
 */
void dlenv_debug_enable(void)
{
    debug_log_severity_set(DEBUG_LOG_DEBUG);
}

/**
 * @brief Disable debug printing of BACnet/IPv4 DL
 */
void dlenv_debug_disable(void)
{
    debug_log_severity_set(DEBUG_LOG_ERROR);
}

/* Simple setters for BBMD registration variables. */

/**
 * @brief Sets the IPv4 address for BBMD registration.
 *
 *  If not set here or provided by Environment variables,
 *  no BBMD registration will occur.
 *
 * @param address - IPv4 address (uint32_t) of BBMD to register with,
 *  in network byte order.
 */
void dlenv_bbmd_address_set(const BACNET_IP_ADDRESS *address)
{
    bvlc_address_copy(&BBMD_Address, address);
    BBMD_Address_Valid = true;
}

/** Set the Lease Time (Time-to-Live) for BBMD registration.
 * Default if not set is 60000 (1000 minutes).
 * @param ttl_secs - The Lease Time, in seconds.
 */
void dlenv_bbmd_ttl_set(uint16_t ttl_secs)
{
    BBMD_TTL_Seconds = ttl_secs;
}

/** Get the result of the last attempt to register with the indicated BBMD.
 * If we sent a foreign registration request, then see if we've received
 * a NAK in our BVLC handler.
 *
 * @return Positive number (of bytes sent) if registration was successful,
 *         0 if no registration request was made, or
 *         -1 if registration attempt failed.
 */
int dlenv_bbmd_result(void)
{
    if (BBMD_Result > 0) {
#if defined(BACDL_BIP) && BBMD_CLIENT_ENABLED
        if (bvlc_get_last_result() == BVLC_RESULT_REGISTER_FOREIGN_DEVICE_NAK) {
            return -1;
        }
#endif
    }
    /* Else, show our send: */
    return BBMD_Result;
}

/** Register as a Foreign Device with the designated BBMD.
 * @ingroup DataLink
 * The BBMD's address, port, and lease time must be provided by
 * internal variables or Environment variables.
 * If no address for the BBMD is provided, no BBMD registration will occur.
 *
 * The Environment Variables depend on define of BACDL_BIP:
 *     - BACNET_BBMD_PORT - 0..65535, defaults to 47808
 *     - BACNET_BBMD_TIMETOLIVE - 0..65535 seconds, defaults to 60000
 *     - BACNET_BBMD_ADDRESS - dotted IPv4 address
 * @return Positive number (of bytes sent) on success,
 *         0 if no registration request is sent, or
 *         -1 if registration fails.
 */
static int bbmd_register_as_foreign_device(void)
{
    int registration = 0;
#if defined(BACDL_BIP) && BBMD_CLIENT_ENABLED
    char *pEnv = NULL;
    long long_value = 0;
#if BBMD_ENABLED
    bool bdt_entry_valid = false;
    uint16_t bdt_entry_port = 0;
    unsigned a[4] = { 0 };
    char bbmd_env[32] = "";
    unsigned entry_number = 0;
    int c;
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt_table = NULL;
#endif

    BBMD_Address.port = 0xBAC0;
    pEnv = getenv("BACNET_BBMD_PORT");
    if (pEnv) {
        long_value = strtol(pEnv, NULL, 0);
        if (long_value <= 0xFFFF) {
            BBMD_Address.port = (uint16_t)long_value;
        }
    }
    pEnv = getenv("BACNET_BBMD_TIMETOLIVE");
    if (pEnv) {
        long_value = strtol(pEnv, NULL, 0);
        if (long_value <= 0xFFFF) {
            BBMD_TTL_Seconds = (uint16_t)long_value;
        } else {
            BBMD_TTL_Seconds = 0xFFFF;
        }
    }
    pEnv = getenv("BACNET_BBMD_ADDRESS");
    if (pEnv) {
        BBMD_Address_Valid = bip_get_addr_by_name(pEnv, &BBMD_Address);
    }
    if (BBMD_Address_Valid) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Registering with BBMD at %u.%u.%u.%u:%u for %u seconds\n",
            (unsigned)BBMD_Address.address[0],
            (unsigned)BBMD_Address.address[1],
            (unsigned)BBMD_Address.address[2],
            (unsigned)BBMD_Address.address[3], (unsigned)BBMD_Address.port,
            (unsigned)BBMD_TTL_Seconds);
        registration = bvlc_register_with_bbmd(&BBMD_Address, BBMD_TTL_Seconds);
        if (registration < 0) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "FAILED to Register with BBMD at %u.%u.%u.%u:%u\n",
                (unsigned)BBMD_Address.address[0],
                (unsigned)BBMD_Address.address[1],
                (unsigned)BBMD_Address.address[2],
                (unsigned)BBMD_Address.address[3], (unsigned)BBMD_Address.port);
        }
        BBMD_Timer_Seconds = BBMD_TTL_Seconds;
    }
#if BBMD_ENABLED
    else {
        for (entry_number = 1; entry_number <= 128; entry_number++) {
            bdt_entry_valid = false;
            snprintf(
                bbmd_env, sizeof(bbmd_env), "BACNET_BDT_ADDR_%u", entry_number);
            pEnv = getenv(bbmd_env);
            if (pEnv) {
                bdt_entry_valid =
                    bip_get_addr_by_name(pEnv, &BBMD_Table_Entry.dest_address);
                if (entry_number == 1) {
                    debug_log_fprintf(
                        DEBUG_LOG_DEBUG, stderr,
                        "BBMD 1 address overridden %s=%s!\n", bbmd_env, pEnv);
                }
            } else if (entry_number == 1) {
                /* BDT 1 is self (note: can be overridden) */
                bdt_entry_valid = bip_get_addr(&BBMD_Table_Entry.dest_address);
            }
            if (bdt_entry_valid) {
                bdt_entry_port = 0xBAC0;
                snprintf(
                    bbmd_env, sizeof(bbmd_env), "BACNET_BDT_PORT_%u",
                    entry_number);
                pEnv = getenv(bbmd_env);
                if (pEnv) {
                    bdt_entry_port = strtol(pEnv, NULL, 0);
                    if (entry_number == 1) {
                        debug_log_fprintf(
                            DEBUG_LOG_DEBUG, stderr,
                            "BBMD 1 port overridden %s=%s!\n", bbmd_env, pEnv);
                    }
                } else if (entry_number == 1) {
                    /* BDT 1 is self (note: can be overridden) */
                    bdt_entry_port = bip_get_port();
                }
                BBMD_Table_Entry.dest_address.port = bdt_entry_port;
                /* broadcast mask */
                bvlc_broadcast_distribution_mask_from_host(
                    &BBMD_Table_Entry.broadcast_mask, 0xFFFFFFFF);
                snprintf(
                    bbmd_env, sizeof(bbmd_env), "BACNET_BDT_MASK_%u",
                    entry_number);
                pEnv = getenv(bbmd_env);
                if (pEnv) {
                    c = sscanf(
                        pEnv, "%3u.%3u.%3u.%3u", &a[0], &a[1], &a[2], &a[3]);
                    if (c == 4) {
                        bvlc_broadcast_distribution_mask_set(
                            &BBMD_Table_Entry.broadcast_mask, a[0], a[1], a[2],
                            a[3]);
                    }
                }
                bdt_table = bvlc_bdt_list();
                bvlc_broadcast_distribution_table_entry_append(
                    bdt_table, &BBMD_Table_Entry);
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "BBMD %4u: %u.%u.%u.%u:%u %u.%u.%u.%u\n", entry_number,
                    (unsigned)BBMD_Table_Entry.dest_address.address[0],
                    (unsigned)BBMD_Table_Entry.dest_address.address[1],
                    (unsigned)BBMD_Table_Entry.dest_address.address[2],
                    (unsigned)BBMD_Table_Entry.dest_address.address[3],
                    (unsigned)BBMD_Table_Entry.dest_address.port,
                    (unsigned)BBMD_Table_Entry.broadcast_mask.address[0],
                    (unsigned)BBMD_Table_Entry.broadcast_mask.address[1],
                    (unsigned)BBMD_Table_Entry.broadcast_mask.address[2],
                    (unsigned)BBMD_Table_Entry.broadcast_mask.address[3]);
            }
        }
    }
#endif
#endif
    BBMD_Result = registration;

    return registration;
}

/** Register as a Foreign Device with the designated BBMD.
 * @ingroup DataLink
 * The BBMD's address, port, and lease time must be provided by
 * internal variables or Environment variables.
 * If no address for the BBMD is provided, no BBMD registration will occur.
 *
 * The Environment Variables depend on define of BACDL_BIP:
 *     - BACNET_BBMD6_PORT - 0..65535, defaults to 47808
 *     - BACNET_BBMD6_TIMETOLIVE - 0..65535 seconds, defaults to 60000
 *     - BACNET_BBMD6_ADDRESS - IPv6 address
 * @return Positive number (of bytes sent) on success,
 *         0 if no registration request is sent, or
 *         -1 if registration fails.
 */
static int bbmd6_register_as_foreign_device(void)
{
    int registration = 0;
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    char *pEnv = NULL;
    long long_value = 0;
    BACNET_IP6_ADDRESS bip6_addr = { 0 };
    uint16_t bip6_port = 0xBAC0;

    pEnv = getenv("BACNET_BBMD6_PORT");
    if (pEnv) {
        long_value = strtol(pEnv, NULL, 0);
        if (long_value <= UINT16_MAX) {
            bip6_port = (uint16_t)long_value;
        }
    }
    pEnv = getenv("BACNET_BBMD6_TIMETOLIVE");
    if (pEnv) {
        long_value = strtol(pEnv, NULL, 0);
        if (long_value <= 60000) {
            BBMD_TTL_Seconds = (uint16_t)long_value;
        }
    }
    pEnv = getenv("BACNET_BBMD6_ADDRESS");
    if (bvlc6_address_from_ascii(&bip6_addr, pEnv)) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Registering with BBMD6 at %s:0x%04x for %u seconds\n", pEnv,
            (unsigned)bip6_port, (unsigned)BBMD_TTL_Seconds);
        registration = bvlc6_register_with_bbmd(&bip6_addr, BBMD_TTL_Seconds);
        if (registration < 0) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "FAILED to Register with BBMD6 at %s:%u\n", pEnv,
                (unsigned)bip6_port);
        }
        BBMD_Timer_Seconds = BBMD_TTL_Seconds;
    }
#endif
    BBMD_Result = registration;

    return registration;
}

/**
 * @brief
 *
 * @param instance
 */
static void bip_network_port_activate_changes(uint32_t instance)
{
#if defined(BACDL_BIP)
    bvlc_bbmd_accept_fd_registrations_set(
        Network_Port_BBMD_Accept_FD_Registrations(instance));
#else
    /* if we are not using BIP, then we don't have any changes to discard */
    (void)instance;
#endif
}

/**
 * @brief
 *
 * @param instance
 */
static void bip_network_port_discard_changes(uint32_t instance)
{
#if defined(BACDL_BIP)
    Network_Port_BBMD_Accept_FD_Registrations_Set(
        instance, bvlc_bbmd_accept_fd_registrations());
#else
    /* if we are not using BIP, then we don't have any changes to discard */
    (void)instance;
#endif
}

/**
 * Datalink network port object settings
 *
 * Don't forget to later call dlenv_network_port_bip_update after datalink
 * is initialized.
 */
static void dlenv_network_port_bip_init(uint32_t instance)
{
#if defined(BACDL_BIP)
    BACNET_IP_ADDRESS addr = { 0 };
    uint8_t addr0, addr1, addr2, addr3;
    uint16_t port;
    char *pEnv = NULL;
    BACNET_IP_FOREIGN_DEVICE_TABLE_ENTRY *fdt_table = NULL;
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt_table = NULL;
#endif

    Network_Port_Object_Instance_Number_Set(0, instance);
    Network_Port_Name_Set(instance, "BACnet/IP Port");
    Network_Port_Type_Set(instance, PORT_TYPE_BIP);

#if defined(BACDL_BIP)
    if (getenv("BACNET_IP_DEBUG")) {
        bip_debug_enable();
        bvlc_debug_enable();
        dlenv_debug_enable();
    }
    pEnv = getenv("BACNET_IP_PORT");
    if (pEnv) {
        if (bacnet_string_to_uint16(pEnv, &port)) {
            bip_set_port(port);
        } else {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr, "Invalid BACNET_IP_PORT value: %s\n",
                pEnv);
        }
    } else {
        /* BIP_Port is statically initialized to 0xBAC0,
         * so if it is different, then it was programmatically altered,
         * and we shouldn't just stomp on it here.
         * Unless it is set below 1024, since:
         * "The range for well-known ports managed by the IANA is 0-1023."
         */
        if (bip_get_port() < 1024) {
            bip_set_port(0xBAC0);
        }
    }
    pEnv = getenv("BACNET_IP_BROADCAST_PORT");
    if (pEnv) {
        bip_set_broadcast_port((uint16_t)strtol(pEnv, NULL, 0));
    }
    pEnv = getenv("BACNET_IP_BROADCAST_BIND_ADDR");
    if (pEnv) {
        bip_set_broadcast_binding(pEnv);
    }
    pEnv = getenv("BACNET_IP_NAT_ADDR");
    if (pEnv) {
        if (bip_get_addr_by_name(pEnv, &addr)) {
            addr.port = 0xBAC0;
            pEnv = getenv("BACNET_IP_NAT_PORT");
            if (pEnv) {
                addr.port = strtol(pEnv, NULL, 0);
            }
            bvlc_set_global_address_for_nat(&addr);
        }
    }
    Network_Port_Link_Speed_Set(instance, 0.0);
#if BBMD_ENABLED
    bdt_table = bvlc_bdt_list();
    fdt_table = bvlc_fdt_list();
#endif
    Network_Port_BBMD_BD_Table_Set(instance, bdt_table);
    Network_Port_BBMD_FD_Table_Set(instance, fdt_table);
    /* foreign device registration */
    bvlc_address_get(&BBMD_Address, &addr0, &addr1, &addr2, &addr3);
    Network_Port_Remote_BBMD_IP_Address_Set(
        instance, addr0, addr1, addr2, addr3);
    Network_Port_Remote_BBMD_BIP_Port_Set(instance, BBMD_Address.port);
    Network_Port_Remote_BBMD_BIP_Lifetime_Set(instance, BBMD_TTL_Seconds);
    Network_Port_BBMD_Accept_FD_Registrations_Set(
        instance, bvlc_bbmd_accept_fd_registrations());
#endif
    /* common NP data */
    Network_Port_Reliability_Set(instance, RELIABILITY_NO_FAULT_DETECTED);
    Network_Port_Out_Of_Service_Set(instance, false);
    Network_Port_Quality_Set(instance, PORT_QUALITY_UNKNOWN);
    Network_Port_APDU_Length_Set(instance, MAX_APDU);
    Network_Port_Network_Number_Set(instance, 0);
    /* last thing - clear pending changes - we don't want to set these
       since they are already set */
    Network_Port_Changes_Pending_Set(instance, false);
    Network_Port_Changes_Pending_Activate_Callback_Set(
        instance, bip_network_port_activate_changes);
    Network_Port_Changes_Pending_Discard_Callback_Set(
        instance, bip_network_port_discard_changes);
}

/**
 * @brief Refresh Network Port BACnet/IP address, port, subnet and gateway
 *
 * Do nothing if BACnet/IP support is not built or is not enabled.
 *
 * This function must be called after datalink_init has bound the socket,
 * since only then is the real interface address known.
 */
static void dlenv_network_port_bip_update(uint32_t instance)
{
#if defined(BACDL_BIP)
    BACNET_IP_ADDRESS addr = { 0 };
    uint8_t prefix = 0;

    /* IP Address */
    bip_get_addr(&addr);
    prefix = bip_get_subnet_prefix();
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr,
        "BIP: Setting Network Port %lu address %u.%u.%u.%u:%u/%u\n",
        (unsigned long)instance, (unsigned)addr.address[0],
        (unsigned)addr.address[1], (unsigned)addr.address[2],
        (unsigned)addr.address[3], (unsigned)addr.port, (unsigned)prefix);
    Network_Port_BIP_Port_Set(instance, addr.port);
    Network_Port_IP_Address_Set(
        instance, addr.address[0], addr.address[1], addr.address[2],
        addr.address[3]);
    Network_Port_IP_Subnet_Prefix_Set(instance, prefix);

    /* IP Gateway */
    if (bip_get_gateway_addr(&addr)) {
        Network_Port_IP_Gateway_Set(
            instance, addr.address[0], addr.address[1], addr.address[2],
            addr.address[3]);
    } else {
        Network_Port_IP_Gateway_Set(instance, 0, 0, 0, 0);
    }
#else
    (void)instance;
#endif
}

/**
 * Datalink network port object settings
 */
void dlenv_network_port_mstp_init(uint32_t instance)
{
    uint8_t mac[1] = { 0 };
    uint16_t parsed_mac;
    char *pEnv = NULL;
    long max_master = 127;
    long max_info_frames = 1;
    long baud_rate = 38400;
    long mac_address = 127;

    pEnv = getenv("BACNET_MSTP_DEBUG");
    if (pEnv) {
        dlenv_debug_enable();
    }
    pEnv = getenv("BACNET_MAX_INFO_FRAMES");
    if (pEnv) {
        max_info_frames = strtol(pEnv, NULL, 0);
    }
    pEnv = getenv("BACNET_MAX_MASTER");
    if (pEnv) {
        max_master = strtol(pEnv, NULL, 0);
    }
    pEnv = getenv("BACNET_MSTP_BAUD");
    if (pEnv) {
        baud_rate = strtol(pEnv, NULL, 0);
    }
    pEnv = getenv("BACNET_MSTP_MAC");
    if (pEnv) {
        if (bacnet_string_to_uint16(pEnv, &parsed_mac) && parsed_mac <= 127) {
            mac_address = parsed_mac;
        } else {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr, "Invalid BACNET_MSTP_MAC value: %s\n",
                pEnv);
        }
    }
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr,
        "Network Port[%lu] mode=MSTP bitrate=%ld mac[0]=%ld "
        "max_info_frames=%ld, max_master=%ld\n",
        (unsigned long)instance, baud_rate, mac_address, max_info_frames,
        max_master);
#ifdef BACDL_MSTP
    dlmstp_set_max_info_frames(max_info_frames);
    dlmstp_set_max_master(max_master);
    dlmstp_set_baud_rate(baud_rate);
    dlmstp_set_mac_address(mac_address);
#endif

    Network_Port_Object_Instance_Number_Set(0, instance);
    Network_Port_Name_Set(instance, "MS/TP Port");
    Network_Port_Type_Set(instance, PORT_TYPE_MSTP);
    Network_Port_MSTP_Max_Master_Set(instance, max_master);
    Network_Port_MSTP_Max_Info_Frames_Set(instance, max_info_frames);
    Network_Port_Link_Speed_Set(instance, baud_rate);
    mac[0] = mac_address;
    Network_Port_MAC_Address_Set(instance, &mac[0], 1);
    /* common NP data */
    Network_Port_Reliability_Set(instance, RELIABILITY_NO_FAULT_DETECTED);
    Network_Port_Out_Of_Service_Set(instance, false);
    Network_Port_Quality_Set(instance, PORT_QUALITY_UNKNOWN);
    Network_Port_APDU_Length_Set(instance, MAX_APDU);
    Network_Port_Network_Number_Set(instance, 0);
    /* last thing - clear pending changes - we don't want to set these
       since they are already set */
    Network_Port_Changes_Pending_Set(instance, false);
}

#if defined(BACDL_BIP6) && BBMD6_ENABLED
/**
 * Copy the activated BBMD_Accept_FD_Registrations value into the BBMD.
 * 135-2024 §12.56.39.
 */
static void bip6_network_port_activate_changes(uint32_t instance)
{
    bvlc6_bbmd_accept_fd_registrations_set(
        Network_Port_BBMD_Accept_FD_Registrations(instance));
    /* 135-2024 §12.56.15: the object now matches the active port. */
    Network_Port_Changes_Pending_Set(instance, false);
}

/**
 * Restore the network port property from the active BBMD setting.
 */
static void bip6_network_port_discard_changes(uint32_t instance)
{
    Network_Port_BBMD_Accept_FD_Registrations_Set(
        instance, bvlc6_bbmd_accept_fd_registrations());
}
#endif

/**
 * Datalink network port object settings
 */
void dlenv_network_port_bip6_init(uint32_t instance)
{
    uint8_t prefix = 0;
    BACNET_ADDRESS addr = { 0 };
    BACNET_IP6_ADDRESS addr6 = { 0 };
    uint16_t port = 0xBAC0;
    char *pEnv = NULL;

    pEnv = getenv("BACNET_BIP6_DEBUG");
    if (pEnv) {
#if defined(BACDL_BIP6)
        bip6_debug_enable();
        bvlc6_debug_enable();
#endif
        dlenv_debug_enable();
    }
    pEnv = getenv("BACNET_BIP6_BROADCAST");
    if (pEnv) {
        bvlc6_address_set(
            &addr6, (uint16_t)strtol(pEnv, NULL, 0), 0, 0, 0, 0, 0, 0,
            BIP6_MULTICAST_GROUP_ID);
    } else {
        bvlc6_address_set(
            &addr6, BIP6_MULTICAST_SITE_LOCAL, 0, 0, 0, 0, 0, 0,
            BIP6_MULTICAST_GROUP_ID);
    }
    pEnv = getenv("BACNET_BIP6_PORT");
    if (pEnv) {
        port = (uint16_t)strtol(pEnv, NULL, 0);
    }
#if defined(BACDL_BIP6)
    bip6_set_broadcast_addr(&addr6);
    bip6_set_port(port);
    bip6_get_my_address(&addr);
    bip6_get_addr(&addr6);
#endif
    Network_Port_Object_Instance_Number_Set(0, instance);
    Network_Port_Name_Set(instance, "BACnet/IPv6 Port");
    Network_Port_Type_Set(instance, PORT_TYPE_BIP6);
    Network_Port_BIP6_Port_Set(instance, port);
    Network_Port_MAC_Address_Set(instance, &addr.mac[0], addr.mac_len);
    Network_Port_IPv6_Address_Set(instance, &addr6.address[0]);
    Network_Port_IPv6_Multicast_Address_Set(instance, &addr6.address[0]);
    Network_Port_IPv6_Subnet_Prefix_Set(instance, prefix);
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    /* the property and the BBMD forwarding table share the same list */
    Network_Port_BBMD_IP6_BD_Table_Set(instance, bvlc6_bdt_list());
    Network_Port_BBMD_IP6_FD_Table_Set(instance, bvlc6_fdt_list());
    Network_Port_BBMD_Accept_FD_Registrations_Set(
        instance, bvlc6_bbmd_accept_fd_registrations());
    Network_Port_Changes_Pending_Activate_Callback_Set(
        instance, bip6_network_port_activate_changes);
    Network_Port_Changes_Pending_Discard_Callback_Set(
        instance, bip6_network_port_discard_changes);
#endif

    Network_Port_Reliability_Set(instance, RELIABILITY_NO_FAULT_DETECTED);
    Network_Port_Link_Speed_Set(instance, 0.0);
    Network_Port_Out_Of_Service_Set(instance, false);
    Network_Port_Quality_Set(instance, PORT_QUALITY_UNKNOWN);
    Network_Port_APDU_Length_Set(instance, MAX_APDU);
    Network_Port_Network_Number_Set(instance, 0);
    /* last thing - clear pending changes - we don't want to set these
       since they are already set */
    Network_Port_Changes_Pending_Set(instance, false);
}

/**
 * Datalink network port object settings
 */
void dlenv_network_port_zigbee_init(uint32_t instance)
{
    BACNET_ADDRESS addr = { 0 };
    char *pEnv = NULL;

    pEnv = getenv("BACNET_ZIGBEE_DEBUG");
    if (pEnv) {
        dlenv_debug_enable();
    }
    Network_Port_Object_Instance_Number_Set(0, instance);
    Network_Port_Name_Set(instance, "BACnet Zigbee Link Layer Port");
    Network_Port_Type_Set(instance, PORT_TYPE_ZIGBEE);
    addr.mac_len = encode_unsigned24(&addr.mac[0], instance);
    Network_Port_MAC_Address_Set(instance, &addr.mac[0], addr.mac_len);
    Network_Port_Reliability_Set(instance, RELIABILITY_NO_FAULT_DETECTED);
    Network_Port_Link_Speed_Set(instance, 0.0);
    Network_Port_Out_Of_Service_Set(instance, false);
    Network_Port_Quality_Set(instance, PORT_QUALITY_UNKNOWN);
    Network_Port_APDU_Length_Set(instance, MAX_APDU);
    Network_Port_Network_Number_Set(instance, 0);
    /* last thing - clear pending changes - we don't want to set these
       since they are already set */
    Network_Port_Changes_Pending_Set(instance, false);
}

#if defined(BACDL_BSC)
static bool dlenv_hub_connection_status_check(uint32_t instance)
{
    BACNET_SC_HUB_CONNECTION_STATUS *status;

    status = Network_Port_SC_Primary_Hub_Connection_Status(instance);
    if (status && status->State == BACNET_SC_CONNECTION_STATE_CONNECTED) {
        return true;
    }

    status = Network_Port_SC_Failover_Hub_Connection_Status(instance);
    if (status && status->State == BACNET_SC_CONNECTION_STATE_CONNECTED) {
        return true;
    }

    return false;
}
#endif

#ifdef BACDL_BSC
/**
 * @brief Register the parent directory of a relative certificate pathname in
 *  the filename allowlist when BACNET_FILE_ALLOWED_DIRS is not explicitly set.
 * @param pathname Certificate file pathname (e.g., "certs/ca_cert.pem").
 */
static void dlenv_bsc_allow_cert_parent_dir(const char *pathname)
{
    const char *env_dirs = getenv("BACNET_FILE_ALLOWED_DIRS");

    if (env_dirs && (env_dirs[0] != '\0')) {
        return;
    }
    (void)filename_allowed_parent_dir_add(pathname);
}

/* ".", slot of 1 digit, ".", device instance of up to 10 digits, ".dirty" */
#define DLENV_BSC_DIRTY_SUFFIX_SIZE 24
#define DLENV_BSC_DIRTY_PATH_SIZE \
    (BACNET_SC_CERT_FILE_PATH_SIZE + DLENV_BSC_DIRTY_SUFFIX_SIZE)
/* operational certificate plus each issuer certificate */
static char DLENV_BSC_Dirty_Path[1 + BACNET_ISSUER_CERT_FILE_MAX]
                                [DLENV_BSC_DIRTY_PATH_SIZE];

/**
 * @brief Build the dirty pathname for an active certificate file.
 *  The dirty file is the BACnet File object. The active file stays local.
 *  Processes on one host can share an active file, such as the issuer
 *  certificate of a server and its clients. Each process removes its dirty
 *  files at startup, so the device instance is part of the name. A client
 *  then does not remove a certificate that is staged in a server.
 *  A filename that is too long for the suffix is made shorter. Two long
 *  filenames can then be the same, so the slot is also part of that name.
 * @param active_path Active PEM pathname.
 * @param slot 0 for the operational certificate, or 1 + the issuer index.
 * @param dirty_path Buffer for the dirty pathname.
 * @param dirty_size Size of dirty_path.
 * @return true when dirty_path was written.
 */
static bool dlenv_bsc_dirty_pathname(
    const char *active_path, unsigned slot, char *dirty_path, size_t dirty_size)
{
    char suffix[DLENV_BSC_DIRTY_SUFFIX_SIZE] = { 0 };
    unsigned long instance = Device_Object_Instance_Number();
    size_t keep = 0;
    int len = 0;

    if (!active_path || (active_path[0] == '\0') || !dirty_path ||
        (dirty_size == 0)) {
        return false;
    }
    (void)snprintf(suffix, sizeof(suffix), ".%lu.dirty", instance);
    keep = filename_length_limit(
        active_path, BACNET_FILE_NAME_LEN_MAX - strlen(suffix));
    if (active_path[keep] != '\0') {
        (void)snprintf(suffix, sizeof(suffix), ".%u.%lu.dirty", slot, instance);
        keep = filename_length_limit(
            active_path, BACNET_FILE_NAME_LEN_MAX - strlen(suffix));
    }
    len = snprintf(
        dirty_path, dirty_size, "%.*s%s", (int)keep, active_path, suffix);

    return (len > 0) && ((size_t)len < dirty_size);
}

/**
 * @brief Check whether a BACnet client can write to the File objects.
 *  All client applications use the device instance 4194303, and have no
 *  handler for AtomicWriteFile. They need no dirty file. With one, all clients
 *  that use the same certificates would also replace the same dirty file. A
 *  server without a configured device instance has the handler.
 * @return true when the certificate File objects need a dirty file.
 */
static bool dlenv_bsc_dirty_files_used(void)
{
    return (Device_Object_Instance_Number() != BACNET_MAX_INSTANCE) ||
        apdu_service_supported(SERVICE_SUPPORTED_ATOMIC_WRITE_FILE);
}

/**
 * @brief Point a certificate File object at its dirty temp file.
 *  The active PEM is stored as a denied local path. Apply copies the
 *  dirty file onto that path (135-2024 Clause 12.56). In a client
 *  application, the File object has no pathname.
 * @param port_instance Network Port instance.
 * @param file_instance File object instance.
 * @param active_path Active PEM pathname.
 * @param issuer true when this is an issuer certificate slot.
 * @param issuer_index Issuer array index. Ignored when issuer is false.
 * @return false when the path cannot be protected or the File object fails.
 */
static bool dlenv_bsc_bind_certificate_file(
    uint32_t port_instance,
    uint32_t file_instance,
    const char *active_path,
    bool issuer,
    uint8_t issuer_index)
{
    char *dirty_path;
    unsigned slot;
    bool stored = false;

    /* bacfile_pathname_set retains the pointer, so each slot needs
       storage that outlives this call. */
    if (issuer && (issuer_index >= BACNET_ISSUER_CERT_FILE_MAX)) {
        return false;
    }
    slot = issuer ? (1U + issuer_index) : 0U;
    dirty_path = DLENV_BSC_Dirty_Path[slot];
    if (!dlenv_bsc_dirty_files_used()) {
        dirty_path[0] = '\0';
    } else if (!dlenv_bsc_dirty_pathname(
                   active_path, slot, dirty_path, DLENV_BSC_DIRTY_PATH_SIZE)) {
        return false;
    }
    if (issuer) {
        stored = Network_Port_Issuer_Certificate_File_Path_Set(
            port_instance, issuer_index, active_path);
    } else {
        stored = Network_Port_Operational_Certificate_File_Path_Set(
            port_instance, active_path);
    }
    if (!stored) {
        return false;
    }
    if (bacfile_create(file_instance) != file_instance) {
        return false;
    }
    if (!bacfile_pathname_set(file_instance, dirty_path)) {
        return false;
    }
    (void)bacfile_delete_locked_set(file_instance, true);
    dlenv_bsc_allow_cert_parent_dir(active_path);
    if (issuer) {
        (void)Network_Port_Issuer_Certificate_File_Set(
            port_instance, issuer_index, file_instance);
    } else {
        (void)Network_Port_Operational_Certificate_File_Set(
            port_instance, file_instance);
    }
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "Certificate file %u active=%s dirty=%s\n",
        file_instance, active_path, dirty_path);

    return true;
}

/**
 * @brief A certificate File object changed. Mark any owning BSC network port
 *  as having changes pending.
 * @param file_instance File object instance that changed.
 */
static void dlenv_bsc_certificate_file_changed(uint32_t file_instance)
{
    unsigned port_index = 0;
    unsigned port_count = 0;
    uint32_t port_instance = 0;
    uint8_t index = 0;

    port_count = Network_Port_Count();
    for (port_index = 0; port_index < port_count; port_index++) {
        port_instance = Network_Port_Index_To_Instance(port_index);
        if (!Network_Port_Type_SC(port_instance)) {
            continue;
        }
        if (file_instance ==
            Network_Port_Operational_Certificate_File(port_instance)) {
            (void)Network_Port_Changes_Pending_Set(port_instance, true);
            continue;
        }
        for (index = 0; index < BACNET_ISSUER_CERT_FILE_MAX; index++) {
            if (file_instance ==
                Network_Port_Issuer_Certificate_File(port_instance, index)) {
                (void)Network_Port_Changes_Pending_Set(port_instance, true);
                break;
            }
        }
    }
}
#endif

/**
 * Datalink network port object settings for BACnet/SC
 */
void dlenv_network_port_bsc_init(uint32_t instance)
{
#ifdef BACDL_BSC
    BACNET_SC_UUID uuid = { 0 };
    BACNET_SC_VMAC_ADDRESS vmac = { 0 };
    char *primary_hub_uri;
    char *failover_hub_uri;
    char *filename_ca_1_cert;
    char *filename_ca_2_cert;
    char *filename_cert;
    char *filename_key;
    char *direct_binding;
    char *hub_binding;
    char *direct_connect_initiate;
    char *direct_connect_accept_urls;
    char *selfsigned_enabled;
    char c;

    primary_hub_uri = getenv("BACNET_SC_PRIMARY_HUB_URI");
    failover_hub_uri = getenv("BACNET_SC_FAILOVER_HUB_URI");
    filename_ca_1_cert = getenv("BACNET_SC_ISSUER_1_CERTIFICATE_FILE");
    filename_ca_2_cert = getenv("BACNET_SC_ISSUER_2_CERTIFICATE_FILE");
    filename_cert = getenv("BACNET_SC_OPERATIONAL_CERTIFICATE_FILE");
    filename_key = getenv("BACNET_SC_OPERATIONAL_CERTIFICATE_PRIVATE_KEY_FILE");
    direct_binding = getenv("BACNET_SC_DIRECT_CONNECT_BINDING");
    hub_binding = getenv("BACNET_SC_HUB_FUNCTION_BINDING");
    direct_connect_initiate = getenv("BACNET_SC_DIRECT_CONNECT_INITIATE");
    direct_connect_accept_urls = getenv("BACNET_SC_DIRECT_CONNECT_ACCEPT_URLS");
    selfsigned_enabled = getenv("BACNET_SC_SELFSIGNED_ENABLED");
    /* Local-only runtime toggle: never exposed as a Network_Port
       property, since that would allow a remote WriteProperty to
       weaken TLS certificate validation. */
    c = selfsigned_enabled ? selfsigned_enabled[0] : '0';
    bws_cli_set_selfsigned_enabled((c != '0') && (c != 'n') && (c != 'N'));
#endif
    if (getenv("BACNET_SC_DEBUG")) {
        dlenv_debug_enable();
    }
    srand((unsigned int)instance);
    Network_Port_Object_Instance_Number_Set(0, instance);
    Network_Port_Name_Set(instance, "BACnet/BSC Port");
    Network_Port_Type_Set(instance, PORT_TYPE_BSC);

    /* common NP data */
    Network_Port_Reliability_Set(instance, RELIABILITY_NO_FAULT_DETECTED);
    Network_Port_Out_Of_Service_Set(instance, false);
    Network_Port_Quality_Set(instance, PORT_QUALITY_UNKNOWN);
    Network_Port_APDU_Length_Set(instance, MAX_APDU);
    Network_Port_Network_Number_Set(instance, 0);

    /* SC parameters */
#ifdef BACDL_BSC
    bsc_generate_random_uuid(&uuid);
    Network_Port_SC_Local_UUID_Set(instance, (BACNET_UUID *)&uuid);
    bsc_generate_random_vmac(&vmac);
    Network_Port_MAC_Address_Set(instance, vmac.address, sizeof(vmac));
    Network_Port_Max_BVLC_Length_Accepted_Set(instance, SC_NETPORT_BVLC_MAX);
    Network_Port_Max_NPDU_Length_Accepted_Set(instance, SC_NETPORT_NPDU_MAX);
    Network_Port_SC_Connect_Wait_Timeout_Set(
        instance, SC_NETPORT_CONNECT_TIMEOUT);
    Network_Port_SC_Heartbeat_Timeout_Set(
        instance, SC_NETPORT_HEARTBEAT_TIMEOUT);
    Network_Port_SC_Disconnect_Wait_Timeout_Set(
        instance, SC_NETPORT_DISCONNECT_TIMEOUT);
    Network_Port_SC_Maximum_Reconnect_Time_Set(
        instance, SC_NETPORT_RECONNECT_TIME);
    if (filename_ca_1_cert == NULL) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BACNET_SC_ISSUER_1_CERTIFICATE_FILE must be set\n");
        return;
    }
    if (!dlenv_bsc_bind_certificate_file(
            instance, BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE,
            filename_ca_1_cert, true, 0)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Failed to protect issuer certificate 1 %s\n", filename_ca_1_cert);
        exit(1);
    }

    if (filename_ca_2_cert) {
        if (!dlenv_bsc_bind_certificate_file(
                instance, BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE,
                filename_ca_2_cert, true, 1)) {
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "Failed to protect issuer certificate 2 %s\n",
                filename_ca_2_cert);
            exit(1);
        }
    }

    if (filename_cert == NULL) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BACNET_SC_OPERATIONAL_CERTIFICATE_FILE must be set\n");
        return;
    }
    if (!dlenv_bsc_bind_certificate_file(
            instance, BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE, filename_cert,
            false, 0)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Failed to protect operational certificate %s\n", filename_cert);
        exit(1);
    }

    if (filename_key == NULL) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "BACNET_SC_OPERATIONAL_CERTIFICATE_PRIVATE_KEY_FILE must be set\n");
        return;
    }
    /* Local-only private key: never registered as a BACnet File object
       (ANSI/ASHRAE 135-2024 AB.7.4.1.3). The setter denies the path.
       Stop startup when that registration fails. */
    if (!Network_Port_Certificate_Key_File_Path_Set(instance, filename_key)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Failed to protect "
            "BACNET_SC_OPERATIONAL_CERTIFICATE_PRIVATE_KEY_FILE path!\n");
        exit(1);
    }
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "Certificate Key file path=%s\n",
        filename_key);
    /* A leftover dirty file can be a link to a live file. Remove it before
       a BACnet client can use the File objects. */
    if (!Network_Port_SC_Certificate_Dirty_Files_Reset(instance)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "Failed to replace the dirty certificate files!\n");
        exit(1);
    }

    if ((primary_hub_uri == NULL) && (failover_hub_uri == NULL) &&
        (direct_binding == NULL) && (hub_binding == NULL)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "At least must be set:\n"
            "BACNET_SC_HUB_FUNCTION_BINDING for HUB or\n"
            "BACNET_SC_PRIMARY_HUB_URI and BACNET_SC_FAILOVER_HUB_URI for node "
            "or\n"
            "BACNET_SC_DIRECT_CONNECT_BINDING for direct connect.\n");
        return;
    }
    Network_Port_SC_Primary_Hub_URI_Set(instance, primary_hub_uri);
    Network_Port_SC_Failover_Hub_URI_Set(instance, failover_hub_uri);

    Network_Port_SC_Direct_Connect_Binding_Set(instance, direct_binding);
    Network_Port_SC_Direct_Connect_Accept_Enable_Set(
        instance, direct_binding != NULL);

    c = direct_connect_initiate ? direct_connect_initiate[0] : '0';
    if ((c != '0') && (c != 'n') && (c != 'N')) {
        Network_Port_SC_Direct_Connect_Initiate_Enable_Set(instance, true);
    } else {
        Network_Port_SC_Direct_Connect_Initiate_Enable_Set(instance, false);
    }

    Network_Port_SC_Direct_Connect_Accept_URIs_Set(
        instance, direct_connect_accept_urls);

    /* HUB parameters */
    Network_Port_SC_Hub_Function_Binding_Set(instance, hub_binding);
    Network_Port_SC_Hub_Function_Enable_Set(instance, hub_binding != NULL);
    bacfile_data_changed_callback_set(dlenv_bsc_certificate_file_changed);
#endif
    /* last thing - clear pending changes - we don't want to set these
       since they are already set */
    Network_Port_Changes_Pending_Set(instance, false);

#if defined(BACDL_BSC)
    if (!bsc_cert_files_check(instance)) {
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "BSC Certificate files missing.\n");
        exit(1);
    }
#endif
}

/**
 * Check if BACnet/SC hub connection is established.
 *
 * If no hub URIs (primary or failover) are configured, connection/registration
 * is not required and this function returns true, consistent with
 * bsc_register_as_node().
 */
bool dlenv_is_bsc_hub_connected(void)
{
#if defined(BACDL_BSC)
    const char *primary_uri =
        Network_Port_SC_Primary_Hub_URI_char(Network_Port_Instance);
    const char *failover_uri =
        Network_Port_SC_Failover_Hub_URI_char(Network_Port_Instance);
    if (!primary_uri && !failover_uri) {
        /* No hub URIs configured: registration/connection not required. */
        return true;
    }
    return dlenv_hub_connection_status_check(Network_Port_Instance);
#else
    return true;
#endif
}

static bool bsc_register_as_node(uint32_t instance, bool wait_until_connected)
{
#if defined(BACDL_BSC)
    bool is_connected = false;
    const char *primary_uri =
        Network_Port_SC_Primary_Hub_URI_char(Network_Port_Instance);
    const char *failover_uri =
        Network_Port_SC_Failover_Hub_URI_char(Network_Port_Instance);
    if (primary_uri || failover_uri) {
        debug_log_fprintf(
            DEBUG_LOG_DEBUG, stderr,
            "Waiting for a BACnet/SC connection to hub...\n");
        is_connected = dlenv_hub_connection_status_check(instance);
        if (!is_connected) {
            do {
                bsc_wait(1);
                bsc_maintenance_timer(1);
                is_connected = dlenv_hub_connection_status_check(instance);
            } while (wait_until_connected && !is_connected);
        }
        if (is_connected) {
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr, "Connected to a BACnet/SC hub!\n");
        }
    } else {
        /* No primary/failover hub URI configured: registration/connection
         * not required.
         */
        is_connected = true;
    }
    return is_connected;
#else
    (void)instance;
    (void)wait_until_connected;
    return true;
#endif
}

/** Datalink maintenance timer
 * @ingroup DataLink
 *
 * Call this function to renew our Foreign Device Registration
 * @param elapsed_seconds Number of seconds that have elapsed since last called.
 */
void dlenv_maintenance_timer(uint16_t elapsed_seconds)
{
#ifdef BACDL_MSTP
    struct dlmstp_statistics statistics = { 0 };
#endif

    if (BBMD_Timer_Seconds) {
        if (BBMD_Timer_Seconds <= elapsed_seconds) {
            BBMD_Timer_Seconds = 0;
        } else {
            BBMD_Timer_Seconds -= elapsed_seconds;
        }
        if (BBMD_Timer_Seconds == 0) {
            if (Network_Port_Type(Network_Port_Instance) == PORT_TYPE_BIP) {
                (void)bbmd_register_as_foreign_device();
            } else if (
                Network_Port_Type(Network_Port_Instance) == PORT_TYPE_BIP6) {
                (void)bbmd6_register_as_foreign_device();
            }
            /* If that failed (negative), maybe just a network issue.
             * If nothing happened (0), may be un/misconfigured.
             * Set up to try again later in all cases. */
            BBMD_Timer_Seconds = (uint16_t)BBMD_TTL_Seconds;
        }
    }
    if (Network_Port_Type(Network_Port_Instance) == PORT_TYPE_MSTP) {
        Datalink_Debug_Timer_Seconds += elapsed_seconds;
        if (Datalink_Debug_Timer_Seconds >= 60) {
            Datalink_Debug_Timer_Seconds = 0;
#ifdef BACDL_MSTP
            dlmstp_fill_statistics(&statistics);
            debug_log_fprintf(
                DEBUG_LOG_DEBUG, stderr,
                "MSTP: Frames Rx:%u/%u/%u Tx:%u PDU Rx:%u Tx:%u "
                "Lost:%u BadCRC:%u PFM:%u\n",
                statistics.receive_valid_frame_counter,
                statistics.receive_valid_frame_not_for_us_counter,
                statistics.receive_invalid_frame_counter,
                statistics.transmit_frame_counter,
                statistics.receive_pdu_counter, statistics.transmit_pdu_counter,
                statistics.lost_token_counter, statistics.bad_crc_counter,
                statistics.poll_for_master_counter);
#endif
        }
    }
}

/** Determine the DataLink port type from Environment variables,
 * or else to defaults. In BACDL_MULTIPLE builds, this selection
 * is also used to choose the active Datalink_Transport.
 *
 * @return Detected port type based on environment variables and
 * compile-time configuration, which can be PORT_TYPE_BIP,
 * PORT_TYPE_BIP6, PORT_TYPE_MSTP, PORT_TYPE_BSC, PORT_TYPE_ETHERNET,
 * PORT_TYPE_ARCNET, PORT_TYPE_ZIGBEE, or PORT_TYPE_NON_BACNET.
 */
uint8_t dlenv_get_port_type(void)
{
    uint8_t port_type = PORT_TYPE_BIP;
    char *pEnv = NULL;
    long severity = 0;

    pEnv = getenv("BACNET_DATALINK_DEBUG");
    if (pEnv) {
        severity = strtol(pEnv, NULL, 0);
        debug_log_severity_set(severity);
    }
#if defined(BACDL_MULTIPLE)
    pEnv = getenv("BACNET_DATALINK");
    if (pEnv) {
        datalink_set(pEnv);
        if (bacnet_stricmp("none", pEnv) == 0) {
            port_type = PORT_TYPE_NON_BACNET;
        } else if (bacnet_stricmp("bip", pEnv) == 0) {
            port_type = PORT_TYPE_BIP;
        } else if (bacnet_stricmp("bip6", pEnv) == 0) {
            port_type = PORT_TYPE_BIP6;
        } else if (bacnet_stricmp("ethernet", pEnv) == 0) {
            port_type = PORT_TYPE_ETHERNET;
        } else if (bacnet_stricmp("arcnet", pEnv) == 0) {
            port_type = PORT_TYPE_ARCNET;
        } else if (bacnet_stricmp("mstp", pEnv) == 0) {
            port_type = PORT_TYPE_MSTP;
        } else if (bacnet_stricmp("bsc", pEnv) == 0) {
            port_type = PORT_TYPE_BSC;
        }
    } else {
#if defined(BACDL_BIP)
        datalink_set("bip");
        port_type = PORT_TYPE_BIP;
#elif defined(BACDL_BIP6)
        datalink_set("bip6");
        port_type = PORT_TYPE_BIP6;
#elif defined(BACDL_MSTP)
        datalink_set("mstp");
        port_type = PORT_TYPE_MSTP;
#elif defined(BACDL_ETHERNET)
        datalink_set("ethernet");
        port_type = PORT_TYPE_ETHERNET;
#elif defined(BACDL_ARCNET)
        datalink_set("arcnet");
        port_type = PORT_TYPE_ARCNET;
#elif defined(BACDL_ZIGBEE)
        datalink_set("zigbee");
        port_type = PORT_TYPE_ZIGBEE;
#elif defined(BACDL_BSC)
        datalink_set("bsc");
        port_type = PORT_TYPE_BSC;
#else
        datalink_set("none");
        port_type = PORT_TYPE_NON_BACNET;
#endif
    }
#else
    /* if we are not compiling with multiple datalinks,
       then we are using the only one available */
#if defined(BACDL_BIP)
    port_type = PORT_TYPE_BIP;
#elif defined(BACDL_BIP6)
    port_type = PORT_TYPE_BIP6;
#elif defined(BACDL_MSTP)
    port_type = PORT_TYPE_MSTP;
#elif defined(BACDL_ETHERNET)
    port_type = PORT_TYPE_ETHERNET;
#elif defined(BACDL_ARCNET)
    port_type = PORT_TYPE_ARCNET;
#elif defined(BACDL_ZIGBEE)
    port_type = PORT_TYPE_ZIGBEE;
#elif defined(BACDL_BSC)
    port_type = PORT_TYPE_BSC;
#else
    port_type = PORT_TYPE_NON_BACNET;
#endif
#endif
    return port_type;
}

/**
 * Initialize the Datalink configuration according to the given port type
 * without registering the devices to the network.  This is useful when the
 * device registration needs to be delayed or shall be done separately, e.g. in
 * a different thread.
 *
 * @param port_type Port type to initialize, such as PORT_TYPE_BIP,
 * PORT_TYPE_BIP6, PORT_TYPE_MSTP, PORT_TYPE_BSC, or other supported PORT_TYPE_*
 * values. It should be determined before by calling dlenv_get_port_type()
 */
void dlenv_init_no_device_registration(uint8_t port_type)
{
    char *pEnv = NULL;

    if (filename_allowed_dir_count() == 0U) {
        pEnv = getenv("BACNET_FILE_ALLOWED_DIRS");
        if (!pEnv || (pEnv[0] == '\0') ||
            (filename_allowed_dirs_parse(pEnv) == 0U)) {
            (void)filename_allowed_dir_add("files");
        }
    }

#if defined(BACDL_BSC)
    /* initialize the stdio file objects and the host file-identity check */
    bacfile_port_init();
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "stdio file services initialized.\n");
#endif

    /* === Initialize the Network Port Object Here === */
    Network_Port_Type_Set(Network_Port_Instance, port_type);
    switch (port_type) {
        case PORT_TYPE_BIP:
            dlenv_network_port_bip_init(Network_Port_Instance);
            break;
        case PORT_TYPE_MSTP:
            dlenv_network_port_mstp_init(Network_Port_Instance);
            break;
        case PORT_TYPE_BIP6:
            dlenv_network_port_bip6_init(Network_Port_Instance);
            break;
        case PORT_TYPE_ZIGBEE:
            dlenv_network_port_zigbee_init(Network_Port_Instance);
            break;
        case PORT_TYPE_BSC:
            dlenv_network_port_bsc_init(Network_Port_Instance);
            break;
        default:
            break;
    }
    pEnv = getenv("BACNET_APDU_TIMEOUT");
    if (pEnv) {
        apdu_timeout_set((uint16_t)strtol(pEnv, NULL, 0));
    } else {
        if (port_type == PORT_TYPE_MSTP) {
            apdu_timeout_set(60000);
        }
    }
    pEnv = getenv("BACNET_APDU_RETRIES");
    if (pEnv) {
        apdu_retries_set((uint8_t)strtol(pEnv, NULL, 0));
    }
    /* === INIT - Initialize the Datalink Here === */
    pEnv = getenv("BACNET_IFACE");
    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "BACNET_IFACE=%s\n", pEnv ? pEnv : "none");
    if (!datalink_init(pEnv)) {
        exit(1);
    }
    /* === POST INIT - After the Datalink is Initialized === */
    if (port_type == PORT_TYPE_BIP) {
        dlenv_network_port_bip_update(Network_Port_Instance);
    }
#if (MAX_TSM_TRANSACTIONS)
    pEnv = getenv("BACNET_INVOKE_ID");
    if (pEnv) {
        tsm_invokeID_set((uint8_t)strtol(pEnv, NULL, 0));
    }
#endif
}

/**
 * Registers a device to the network according to the given port type.
 * As prerequisite, the Datalink configuration should have been initialized by
 * calling dlenv_init_no_device_registration() with the same port type.
 *
 * This function is not thread safe. It must be called only after
 * dlenv_init_no_device_registration() has completed for the same port type,
 * and while no other thread is concurrently using or modifying the datalink
 * or Network Port Object state. The call may be made immediately after init
 * returns or at a later time (including from a different thread), provided
 * these conditions are satisfied.
 *
 * @param port_type
 *     The network port type that determines which registration mechanism
 *     (e.g., BIP, BIP6, BSC) is used. For other port types, no registration
 *     is performed.
 * @param wait_until_connected
 *     Only used for PORT_TYPE_BSC. If true, block until the
 *     device is connected/registered; otherwise return immediately.
 * @return
 *     true if the device was successfully registered or registration is not
 *     required for the given port type; false if registration was attempted
 *     but failed.
 */
bool dlenv_register_device(uint8_t port_type, bool wait_until_connected)
{
    if (port_type == PORT_TYPE_BIP) {
        return (bbmd_register_as_foreign_device() >= 0);
    } else if (port_type == PORT_TYPE_BIP6) {
        return (bbmd6_register_as_foreign_device() >= 0);
    } else if (port_type == PORT_TYPE_BSC) {
        return bsc_register_as_node(
            Network_Port_Instance, wait_until_connected);
    }
    return true;
}

/** Initialize the DataLink configuration from Environment variables,
 * or else to defaults.
 * @ingroup DataLink
 * The items configured depend on which BACDL_ the code is built for,
 * eg, BACDL_BIP.
 *
 * For most items, checks first for an environment variable, and, if
 * found, uses that to set the item's value.  Otherwise, will set
 * to a default value.
 *
 * The Environment Variables, by BACDL_ type, are:
 * - BACDL_ALL: (the general-purpose solution)
 *   - BACNET_DATALINK to set which BACDL_ type we are using.
 * - (Any):
 *   - BACNET_APDU_TIMEOUT - set this value in milliseconds to change
 *     the APDU timeout.  APDU Timeout is how much time a client
 *     waits for a response from a BACnet device.
 *   - BACNET_APDU_RETRIES - indicate the maximum number of times that
 *     an APDU shall be retransmitted.
 *   - BACNET_IFACE - set this value to dotted IP address (Windows) of
 *     the interface (see ipconfig command on Windows) for which you
 *     want to bind.  On Linux, set this to the /dev interface
 *     (i.e. eth0, arc0).  Default is eth0 on Linux, and the default
 *     interface on Windows.  Hence, if there is only a single network
 *     interface on Windows, the applications will choose it, and this
 *     setting will not be needed.
 * - BACDL_BIP: (BACnet/IP)
 *   - BACNET_IP_PORT - UDP/IP port number (0..65535) used for BACnet/IP
 *     communications.  Default is 47808 (0xBAC0).
 *   - BACNET_IP_BROADCAST_PORT - UDP/IP destination port number (0..65535)
 *     used for BACnet/IP broadcasts. Default is BACNET_IP_PORT.
 *   - BACNET_BBMD_PORT - UDP/IP port number (0..65535) used for Foreign
 *       Device Registration.  Defaults to 47808 (0xBAC0).
 *   - BACNET_BBMD_TIMETOLIVE - number of seconds used in Foreign Device
 *       Registration (0..65535). Defaults to 60000 seconds.
 *   - BACNET_BBMD_ADDRESS - dotted IPv4 address of the BBMD or Foreign
 *       Device Registrar.
 *   - BACNET_BDT_ADDR_1 - dotted IPv4 address of the BBMD table entry 1..128
 *   - BACNET_BDT_PORT_1 - UDP port of the BBMD table entry 1..128 (optional)
 *   - BACNET_BDT_MASK_1 - dotted IPv4 mask of the BBMD table
 *       entry 1..128 (optional)
 *   - BACNET_IP_NAT_ADDR - dotted IPv4 address of the public facing router
 *   - BACNET_IP_BROADCAST_BIND_ADDR - dotted IPv4 address to bind broadcasts
 * - BACDL_MSTP: (BACnet MS/TP)
 *   - BACNET_MAX_INFO_FRAMES
 *   - BACNET_MAX_MASTER
 *   - BACNET_MSTP_BAUD
 *   - BACNET_MSTP_MAC
 * - BACDL_BIP6: (BACnet/IPv6)
 *   - BACNET_BIP6_PORT - UDP/IP port number (0..65535) used for BACnet/IPv6
 *     communications.  Default is 47808 (0xBAC0).
 *   - BACNET_BIP6_BROADCAST - FF05::BAC0 or FF02::BAC0 or ...
 *   - BACNET_BBMD6_PORT - UDP/IPv6 port number (0..65535) used for Foreign
 *     Device Registration.  Defaults to 47808 (0xBAC0).
 *   - BACNET_BBMD6_TIMETOLIVE - 0..65535 seconds, defaults to 60000
 *   - BACNET_BBMD6_ADDRESS - IPv6 address
 * - BACDL_BSC: (BACnet Secure Connect)
 *   - BACNET_SC_PRIMARY_HUB_URI
 *   - BACNET_SC_FAILOVER_HUB_URI
 *   - BACNET_SC_ISSUER_1_CERTIFICATE_FILE
 *   - BACNET_SC_ISSUER_2_CERTIFICATE_FILE
 *   - BACNET_SC_OPERATIONAL_CERTIFICATE_FILE
 *   - BACNET_SC_OPERATIONAL_CERTIFICATE_PRIVATE_KEY_FILE
 *   - BACNET_SC_DIRECT_CONNECT_BINDING - pair: interface name (optional) and
 *       TCP/IP port number (0..65535), like "50000" (port only) or
 *       "eth0:50000"(both)
 *   - BACNET_SC_HUB_FUNCTION_BINDING - pair: interface name (optional) and
 *       TCP/IP port number (0..65535), like "50000" (port only) or
 *       "eth0:50000"(both)
 *   - BACNET_SC_DIRECT_CONNECT_INITIATE - if true equal "1", "y", "Y",
 *       otherwise false
 *   - BACNET_SC_DIRECT_CONNECT_ACCEPT_URLS - list of direct connect accept URLs
 *       separated by a space character, e.g.
 *       "wss://192.0.0.1:40000 wss://192.0.0.2:6666"
 */
void dlenv_init(void)
{
    uint8_t port_type = dlenv_get_port_type();
    dlenv_init_no_device_registration(port_type);
    if (!dlenv_register_device(port_type, true)) {
        debug_fprintf(
            stderr, "dlenv_init: failed to register device for port type %u\n",
            (unsigned)port_type);
    }
}
