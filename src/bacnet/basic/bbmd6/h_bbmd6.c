/**
 * @file
 * @brief BBMD (BACnet Broadcast Management Device) for BACnet/IPv6
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2016
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <stdio.h> /* for standard i/o, like printing */
#include <stdint.h> /* for standard integer types uint8_t etc. */
#include <stdbool.h> /* for the standard bool type. */
#include <string.h> /* for memcpy */
#include "bacnet/bacdcode.h"
#include "bacnet/datalink/bip6.h"
#include "bacnet/datalink/bvlc6.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/bbmd6/vmac.h"
#include "bacnet/basic/bbmd6/h_bbmd6.h"

static bool BVLC6_Debug;
#if PRINT_ENABLED
#include <stdarg.h>
#include <stdio.h>
static int printf_stderr(const char *format, ...)
{
    int length = 0;
    va_list ap;

    if (BVLC6_Debug) {
        va_start(ap, format);
        length = vfprintf(stderr, format, ap);
        va_end(ap);
        fflush(stderr);
    }

    return length;
}
#else
static int printf_stderr(const char *format, ...)
{
    (void)format;
    return 0;
}
#endif
#define PRINTF printf_stderr
/** result from a client request */
static uint16_t BVLC6_Result_Code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
/** incoming function */
static uint8_t BVLC6_Function_Code = BVLC6_RESULT;

/** if we are a foreign device, store the remote BBMD address/port here */
static BACNET_IP6_ADDRESS Remote_BBMD;
/** if we are a foreign device, store the Time-To-Live Seconds here */
static uint16_t Remote_BBMD_TTL_Seconds;
/**
 * 135-2024 §12.56.39. TRUE when this BBMD accepts foreign device
 * registrations. The value becomes active when changes are activated.
 */
static bool BBMD6_Accept_FD_Registrations = true;
#ifndef BVLC6_PENDING_PDU_MAX
#define BVLC6_PENDING_PDU_MAX 4
#endif
#ifndef BVLC6_PENDING_PDU_TTL_SECONDS
#define BVLC6_PENDING_PDU_TTL_SECONDS 5
#endif
#if (BVLC6_PENDING_PDU_MAX > 0)
struct bvlc6_pending_pdu {
    bool valid;
    uint32_t vmac_dst;
    uint16_t ttl_seconds;
    uint16_t mtu_len;
    uint8_t mtu[BIP6_MPDU_MAX];
};
static struct bvlc6_pending_pdu Pending_PDU_Table[BVLC6_PENDING_PDU_MAX];
#endif
#if defined(BACDL_BIP6) && BBMD6_ENABLED
/* local buffer & length for sending */
static uint8_t BVLC6_Buffer[BIP6_MPDU_MAX];
static uint16_t BVLC6_Buffer_Len;
/* Broadcast Distribution Table */
#ifndef MAX_BBMD6_ENTRIES
#define MAX_BBMD6_ENTRIES 128
#endif
static BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY
    BBMD_Table[MAX_BBMD6_ENTRIES];
/* Foreign Device Table */
#ifndef MAX_FD6_ENTRIES
#define MAX_FD6_ENTRIES 128
#endif
static BACNET_IP6_FOREIGN_DEVICE_TABLE_ENTRY FD_Table[MAX_FD6_ENTRIES];
#endif

/**
 * @brief Enable debugging if print is enabled
 */
void bvlc6_debug_enable(void)
{
    BVLC6_Debug = true;
    VMAC_Debug_Enable();
}

/**
 * @brief Queue a BVLC6 MTU awaiting VMAC address resolution
 *
 * @param vmac_dst - Target Virtual MAC address
 * @param mtu - Encoded BVLC6 MTU bytes
 * @param mtu_len - Length of the encoded MTU in bytes
 */
static void
bbmd6_pending_pdu_add(uint32_t vmac_dst, const uint8_t *mtu, uint16_t mtu_len)
{
#if (BVLC6_PENDING_PDU_MAX > 0)
    unsigned i = 0;
    int slot = -1;
    int oldest = 0;

    if (!mtu || (mtu_len == 0) || (mtu_len > BIP6_MPDU_MAX)) {
        return;
    }
    for (i = 0; i < BVLC6_PENDING_PDU_MAX; i++) {
        if (Pending_PDU_Table[i].valid &&
            (Pending_PDU_Table[i].vmac_dst == vmac_dst)) {
            slot = (int)i;
            break;
        }
        if (!Pending_PDU_Table[i].valid && (slot < 0)) {
            slot = (int)i;
        }
        if (Pending_PDU_Table[i].ttl_seconds <
            Pending_PDU_Table[oldest].ttl_seconds) {
            oldest = (int)i;
        }
    }
    if (slot < 0) {
        slot = oldest;
    }
    Pending_PDU_Table[slot].valid = true;
    Pending_PDU_Table[slot].vmac_dst = vmac_dst;
    Pending_PDU_Table[slot].ttl_seconds = BVLC6_PENDING_PDU_TTL_SECONDS;
    Pending_PDU_Table[slot].mtu_len = mtu_len;
    memcpy(Pending_PDU_Table[slot].mtu, mtu, mtu_len);
#else
    (void)vmac_dst;
    (void)mtu;
    (void)mtu_len;
#endif
}

/**
 * @brief Transmit any queued BVLC6 MTU waiting for a resolved VMAC
 *
 * @param vmac_dst - Resolved Virtual MAC address
 * @param addr - Resolved BACnet/IPv6 destination address
 */
static void
bbmd6_pending_pdu_flush(uint32_t vmac_dst, const BACNET_IP6_ADDRESS *addr)
{
#if (BVLC6_PENDING_PDU_MAX > 0)
    unsigned i = 0;

    if (!addr) {
        return;
    }
    for (i = 0; i < BVLC6_PENDING_PDU_MAX; i++) {
        if (Pending_PDU_Table[i].valid &&
            (Pending_PDU_Table[i].vmac_dst == vmac_dst)) {
            Pending_PDU_Table[i].valid = false;
            bip6_send_mpdu(
                addr, Pending_PDU_Table[i].mtu, Pending_PDU_Table[i].mtu_len);
        }
    }
#else
    (void)vmac_dst;
    (void)addr;
#endif
}

/**
 * @brief Age out pending BVLC6 MTUs whose address resolution timed out
 *
 * @param seconds - Elapsed seconds since the last timer tick
 */
static void bbmd6_pending_pdu_timer(uint16_t seconds)
{
#if (BVLC6_PENDING_PDU_MAX > 0)
    unsigned i = 0;

    for (i = 0; i < BVLC6_PENDING_PDU_MAX; i++) {
        if (Pending_PDU_Table[i].valid) {
            if (Pending_PDU_Table[i].ttl_seconds <= seconds) {
                Pending_PDU_Table[i].ttl_seconds = 0;
                Pending_PDU_Table[i].valid = false;
            } else {
                Pending_PDU_Table[i].ttl_seconds -= seconds;
            }
        }
    }
#else
    (void)seconds;
#endif
}

/** A timer function that is called about once a second.
 *
 * @param seconds - number of elapsed seconds since the last call
 */
void bvlc6_maintenance_timer(uint16_t seconds)
{
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    unsigned i = 0;

    for (i = 0; i < MAX_FD6_ENTRIES; i++) {
        if (FD_Table[i].valid) {
            if (FD_Table[i].ttl_seconds_remaining) {
                if (FD_Table[i].ttl_seconds_remaining < seconds) {
                    FD_Table[i].ttl_seconds_remaining = 0;
                } else {
                    FD_Table[i].ttl_seconds_remaining -= seconds;
                }
                if (FD_Table[i].ttl_seconds_remaining == 0) {
                    FD_Table[i].valid = false;
                }
            }
        }
    }
#endif
    bbmd6_pending_pdu_timer(seconds);
    VMAC_Maintenance_Timer(seconds);
}

/**
 * Sets the IPv6 source address from a VMAC address structure
 *
 * @param addr - IPv6 source address
 * @param vmac - VMAC address that will be use for holding the IPv6 address
 *
 * @return true if the address was set
 */
static bool
bbmd6_address_from_vmac(BACNET_IP6_ADDRESS *addr, const struct vmac_data *vmac)
{
    bool status = false;
    unsigned int i = 0;

    if (vmac && addr && (vmac->mac_len == 18)) {
        for (i = 0; i < IP6_ADDRESS_MAX; i++) {
            addr->address[i] = vmac->mac[i];
        }
        decode_unsigned16(&vmac->mac[16], &addr->port);
        status = true;
    }

    return status;
}

/**
 * Sets the IPv6 source address to a VMAC address structure
 *
 * @param vmac - VMAC address that will be use for holding the IPv6 address
 * @param addr - IPv6 source address
 *
 * @return true if the address was set
 */
static bool
bbmd6_address_to_vmac(struct vmac_data *vmac, const BACNET_IP6_ADDRESS *addr)
{
    bool status = false;
    unsigned int i = 0;

    if (vmac && addr) {
        for (i = 0; i < IP6_ADDRESS_MAX; i++) {
            vmac->mac[i] = addr->address[i];
        }
        encode_unsigned16(&vmac->mac[16], addr->port);
        vmac->mac_len = 18;
        status = true;
    }

    return status;
}

/**
 * Adds an IPv6 source address and Device ID key to a VMAC address cache
 *
 * @param device_id - device ID used as the key-pair
 * @param addr - IPv6 source address
 */
static void bbmd6_add_vmac(uint32_t device_id, const BACNET_IP6_ADDRESS *addr)
{
    uint32_t list_device_id = 0;
    struct vmac_data *vmac;
    struct vmac_data new_vmac;
    unsigned i = 0;

    if (bbmd6_address_to_vmac(&new_vmac, addr)) {
        vmac = VMAC_Find_By_Key(device_id);
        if (vmac && VMAC_Match(vmac, &new_vmac)) {
            /* valid VMAC entry already exists (and was refreshed). */
            bbmd6_pending_pdu_flush(device_id, addr);
            return;
        }
        if (VMAC_Find_By_Data(&new_vmac, &list_device_id)) {
            if (list_device_id != device_id) {
                /* VMAC exists, but device ID changed */
                VMAC_Delete(list_device_id);
                PRINTF(
                    "BVLC6: VMAC existed for %u [",
                    (unsigned int)list_device_id);
                for (i = 0; i < new_vmac.mac_len; i++) {
                    PRINTF("%02X", new_vmac.mac[i]);
                }
                PRINTF("]\n");
                PRINTF(
                    "BVLC6: Removed VMAC for %lu.\n",
                    (unsigned long)list_device_id);
            }
        }
        if (vmac) {
            /* device ID already exists. Update MAC. */
            memmove(vmac, &new_vmac, sizeof(struct vmac_data));
            PRINTF("BVLC6: VMAC for %u [", (unsigned int)device_id);
            for (i = 0; i < new_vmac.mac_len; i++) {
                PRINTF("%02X", new_vmac.mac[i]);
            }
            PRINTF("]\n");
            PRINTF("BVLC6: Updated VMAC for %lu.\n", (unsigned long)device_id);
        } else {
            /* new entry - add it! */
            VMAC_Add(device_id, &new_vmac);
            PRINTF("BVLC6: VMAC for %u [", (unsigned int)device_id);
            for (i = 0; i < new_vmac.mac_len; i++) {
                PRINTF("%02X", new_vmac.mac[i]);
            }
            PRINTF("]\n");
            PRINTF("BVLC6: Added VMAC for %lu.\n", (unsigned long)device_id);
        }
        bbmd6_pending_pdu_flush(device_id, addr);
    }
}

/**
 * Compares the IPv6 source address to my VMAC
 *
 * @param addr - IPv6 source address
 *
 * @return true if the IPv6 from sin match me
 */
static bool bbmd6_address_match_self(const BACNET_IP6_ADDRESS *addr)
{
    BACNET_IP6_ADDRESS my_addr = { 0 };
    bool status = false;

    if (bip6_get_addr(&my_addr)) {
        if (!bvlc6_address_different(&my_addr, addr)) {
            status = true;
        }
    }

    return status;
}

/**
 * Finds the BACNET_IP6_ADDRESS for the #BACNET_ADDRESS via VMAC
 *
 * @param addr - IPv6 address
 * @param vmac_src - VMAC address (Device ID)
 * @param baddr - Points to a #BACNET_ADDRESS structure containing the
 *  VMAC address.
 *
 * @return true if the address was in the VMAC table
 */
static bool bbmd6_address_from_bacnet_address(
    BACNET_IP6_ADDRESS *addr, uint32_t *vmac_src, const BACNET_ADDRESS *baddr)
{
    struct vmac_data *vmac;
    bool status = false;
    uint32_t device_id = 0;

    if (addr && baddr && bvlc6_vmac_address_get(baddr, &device_id)) {
        if (vmac_src) {
            *vmac_src = device_id;
        }
        vmac = VMAC_Find_By_Key(device_id);
        if (vmac) {
            PRINTF(
                "BVLC6: Found VMAC %lu (len=%u).\n", (unsigned long)device_id,
                (unsigned)vmac->mac_len);
            status = bbmd6_address_from_vmac(addr, vmac);
        }
    }

    return status;
}

/**
 * The Address Resolution send function for BACnet/IPv6 application layer
 *
 * @param vmac_src - Source-Virtual-Address
 * @param vmac_target - Target-Virtual-Address
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
static int
bvlc6_send_address_resolution(uint32_t vmac_src, uint32_t vmac_target)
{
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;

    if (Remote_BBMD.port) {
        bvlc6_address_copy(&bvlc_dest, &Remote_BBMD);
    } else {
        bip6_get_broadcast_addr(&bvlc_dest);
    }
    mtu_len = bvlc6_encode_address_resolution(
        &mtu[0], sizeof(mtu), vmac_src, vmac_target);
    if (mtu_len == 0) {
        return -1;
    }

    return bip6_send_mpdu(&bvlc_dest, mtu, mtu_len);
}

/**
 * The common send function for BACnet/IPv6 application layer
 *
 * @param dest - Points to a #BACNET_ADDRESS structure containing the
 *  destination address.
 * @param npdu_data - Points to a BACNET_NPDU_DATA structure containing the
 *  destination network layer control flags and data.
 * @param pdu - the bytes of data to send
 * @param pdu_len - the number of bytes of data to send
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
int bvlc6_send_pdu(
    const BACNET_ADDRESS *dest,
    const BACNET_NPDU_DATA *npdu_data,
    const uint8_t *pdu,
    unsigned pdu_len)
{
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;
    bool found = false;

    /* this datalink doesn't need to know the npdu data */
    (void)npdu_data;
    /* handle various broadcasts: */
    if ((dest->net == BACNET_BROADCAST_NETWORK) || (dest->mac_len == 0)) {
        /* mac_len = 0 is a broadcast address */
        /* net = 0 indicates local, net = 65535 indicates global */
        if (Remote_BBMD.port) {
            /* we are a foreign device */
            bvlc6_address_copy(&bvlc_dest, &Remote_BBMD);
            vmac_src = Device_Object_Instance_Number();
            mtu_len = bvlc6_encode_distribute_broadcast_to_network(
                mtu, sizeof(mtu), vmac_src, pdu, pdu_len);
            PRINTF("BVLC6: Sent Distribute-Broadcast-to-Network.\n");
        } else {
            bip6_get_broadcast_addr(&bvlc_dest);
            vmac_src = Device_Object_Instance_Number();
            mtu_len = bvlc6_encode_original_broadcast(
                mtu, sizeof(mtu), vmac_src, pdu, pdu_len);
            PRINTF("BVLC6: Sent Original-Broadcast-NPDU.\n");
        }
    } else if ((dest->net > 0) && (dest->len == 0)) {
        /* net > 0 and net < 65535 are network specific broadcast if len = 0 */
        vmac_src = Device_Object_Instance_Number();
        mtu_len = bvlc6_encode_original_broadcast(
            mtu, sizeof(mtu), vmac_src, pdu, pdu_len);
        if (mtu_len == 0) {
            return -1;
        }
        if (dest->mac_len == 3) {
            /* network specific broadcast to address */
            found =
                bbmd6_address_from_bacnet_address(&bvlc_dest, &vmac_dst, dest);
            if (!found) {
                bbmd6_pending_pdu_add(vmac_dst, mtu, mtu_len);
                PRINTF(
                    "BVLC6: VMAC %lu not found, sending Address-Resolution.\n",
                    (unsigned long)vmac_dst);
                return bvlc6_send_address_resolution(vmac_src, vmac_dst);
            }
        } else {
            bip6_get_broadcast_addr(&bvlc_dest);
        }
        PRINTF("BVLC6: Sent Original-Broadcast-NPDU.\n");
    } else if (dest->mac_len == 3) {
        /* valid unicast */
        found = bbmd6_address_from_bacnet_address(&bvlc_dest, &vmac_dst, dest);
        vmac_src = Device_Object_Instance_Number();
        mtu_len = bvlc6_encode_original_unicast(
            mtu, sizeof(mtu), vmac_src, vmac_dst, pdu, pdu_len);
        if (mtu_len == 0) {
            return -1;
        }
        if (!found) {
            bbmd6_pending_pdu_add(vmac_dst, mtu, mtu_len);
            PRINTF(
                "BVLC6: VMAC %lu not found, sending Address-Resolution.\n",
                (unsigned long)vmac_dst);
            return bvlc6_send_address_resolution(vmac_src, vmac_dst);
        }
        PRINTF("BVLC6: Sending to VMAC %lu.\n", (unsigned long)vmac_dst);
        PRINTF("BVLC6: Sent Original-Unicast-NPDU.\n");
    } else {
        PRINTF("BVLC6: Send failure. Invalid Address.\n");
        return -1;
    }

    return bip6_send_mpdu(&bvlc_dest, mtu, mtu_len);
}

#if defined(BACDL_BIP6) && BBMD6_ENABLED
/**
 * Checks if an IPv6 address is in the Broadcast Distribution Table
 *
 * @param addr - IPv6 address to check
 *
 * @return true if the address matches a valid BDT entry
 */
static bool bbmd6_address_in_bdt(const BACNET_IP6_ADDRESS *addr)
{
    unsigned i = 0;

    if (addr) {
        for (i = 0; i < MAX_BBMD6_ENTRIES; i++) {
            if (BBMD_Table[i].valid &&
                !bvlc6_address_different(addr, &BBMD_Table[i].bip6_address)) {
                return true;
            }
        }
    }

    return false;
}

/**
 * The send function for Broadcast Distribution Table
 *
 * @param addr - Points to a #BACNET_IP6_ADDRESS structure containing the
 *  source IPv6 address.
 * @param vmac_src - Source-Virtual-Address
 * @param npdu - the bytes of NPDU+APDU data to send
 * @param npdu_len - the number of bytes of NPDU+APDU data to send
 */
static void bbmd6_send_pdu_bdt(uint8_t *mtu, unsigned int mtu_len)
{
    BACNET_IP6_ADDRESS my_addr = { 0 };
    unsigned i = 0; /* loop counter */

    if (mtu) {
        bip6_get_addr(&my_addr);
        for (i = 0; i < MAX_BBMD6_ENTRIES; i++) {
            if (BBMD_Table[i].valid) {
                if (bvlc6_address_different(
                        &my_addr, &BBMD_Table[i].bip6_address)) {
                    bip6_send_mpdu(&BBMD_Table[i].bip6_address, mtu, mtu_len);
                }
            }
        }
    }
}

/**
 * Unicast a BVLL message to each foreign device in the FDT.
 *
 * @param mtu - encoded BVLL message
 * @param mtu_len - number of bytes in mtu
 * @param exclude - FDT address to skip, or NULL to send to every entry
 */
static void bbmd6_send_pdu_fdt(
    const uint8_t *mtu, unsigned int mtu_len, const BACNET_IP6_ADDRESS *exclude)
{
    BACNET_IP6_ADDRESS my_addr = { 0 };
    unsigned i = 0; /* loop counter */

    if (mtu) {
        bip6_get_addr(&my_addr);
        for (i = 0; i < MAX_FD6_ENTRIES; i++) {
            if (FD_Table[i].valid) {
                if (exclude &&
                    !bvlc6_address_different(
                        exclude, &FD_Table[i].bip6_address)) {
                    continue;
                }
                if (bvlc6_address_different(
                        &my_addr, &FD_Table[i].bip6_address)) {
                    bip6_send_mpdu(&FD_Table[i].bip6_address, mtu, mtu_len);
                }
            }
        }
    }
}

/**
 * @param addr - B/IPv6 address of a foreign device
 * @return true when addr is a valid FDT entry
 */
static bool bbmd6_address_in_fdt(const BACNET_IP6_ADDRESS *addr)
{
    unsigned i = 0;

    if (addr) {
        for (i = 0; i < MAX_FD6_ENTRIES; i++) {
            if (FD_Table[i].valid &&
                !bvlc6_address_different(addr, &FD_Table[i].bip6_address)) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Add or refresh an FDT entry.
 * 135-2024 §U.4.5.5: remaining time is the supplied TTL plus 30 seconds.
 *
 * @param addr - B/IPv6 address of the foreign device
 * @param ttl_seconds - Time-to-Live from the registration
 * @return true when the entry is stored
 */
static bool bbmd6_fdt_add(const BACNET_IP6_ADDRESS *addr, uint16_t ttl_seconds)
{
    unsigned i = 0;
    int empty = -1;
    uint16_t ttl_remaining = 0;

    if (!addr) {
        return false;
    }
    if (ttl_seconds < (UINT16_MAX - 30)) {
        ttl_remaining = (uint16_t)(ttl_seconds + 30);
    } else {
        ttl_remaining = UINT16_MAX;
    }
    for (i = 0; i < MAX_FD6_ENTRIES; i++) {
        if (FD_Table[i].valid &&
            !bvlc6_address_different(addr, &FD_Table[i].bip6_address)) {
            FD_Table[i].ttl_seconds = ttl_seconds;
            FD_Table[i].ttl_seconds_remaining = ttl_remaining;
            return true;
        }
        if (!FD_Table[i].valid && (empty < 0)) {
            empty = (int)i;
        }
    }
    if (empty < 0) {
        return false;
    }
    bvlc6_address_copy(&FD_Table[empty].bip6_address, addr);
    FD_Table[empty].ttl_seconds = ttl_seconds;
    FD_Table[empty].ttl_seconds_remaining = ttl_remaining;
    FD_Table[empty].valid = true;

    return true;
}

/**
 * @param addr - B/IPv6 address to remove from the FDT
 * @return true when a matching entry was cleared
 */
static bool bbmd6_fdt_delete(const BACNET_IP6_ADDRESS *addr)
{
    unsigned i = 0;

    if (addr) {
        for (i = 0; i < MAX_FD6_ENTRIES; i++) {
            if (FD_Table[i].valid &&
                !bvlc6_address_different(addr, &FD_Table[i].bip6_address)) {
                FD_Table[i].valid = false;
                FD_Table[i].ttl_seconds = 0;
                FD_Table[i].ttl_seconds_remaining = 0;
                return true;
            }
        }
    }

    return false;
}

/**
 * 135-2024 §U.4.5.3 and §U.4.5.5. Register a foreign device.
 */
static void bbmd6_register_foreign_device(
    const BACNET_IP6_ADDRESS *addr,
    const uint8_t *pdu,
    uint16_t pdu_len,
    uint16_t *result_code,
    bool *send_result)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint16_t ttl_seconds = 0;

    if (!addr || !pdu || !result_code || !send_result) {
        return;
    }
    if (!BBMD6_Accept_FD_Registrations) {
        *result_code = BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK;
        *send_result = true;
        return;
    }
    function_len = bvlc6_decode_register_foreign_device(
        pdu, pdu_len, &vmac_src, &ttl_seconds);
    if (function_len && bbmd6_fdt_add(addr, ttl_seconds)) {
        bbmd6_add_vmac(vmac_src, addr);
        *result_code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
    } else {
        *result_code = BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK;
    }
    *send_result = true;
}

/**
 * 135-2024 §U.4.5.4. Delete one FDT entry by B/IPv6 address.
 */
static void bbmd6_delete_foreign_device(
    const BACNET_IP6_ADDRESS *addr,
    const uint8_t *pdu,
    uint16_t pdu_len,
    uint16_t *result_code,
    bool *send_result)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    BACNET_IP6_ADDRESS fdt_addr = { 0 };

    if (!addr || !pdu || !result_code || !send_result) {
        return;
    }
    function_len =
        bvlc6_decode_delete_foreign_device(pdu, pdu_len, &vmac_src, &fdt_addr);
    if (function_len) {
        bbmd6_add_vmac(vmac_src, addr);
        if (bbmd6_fdt_delete(&fdt_addr)) {
            *result_code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
        } else {
            *result_code = BVLC6_RESULT_DELETE_FOREIGN_DEVICE_NAK;
        }
    } else {
        *result_code = BVLC6_RESULT_DELETE_FOREIGN_DEVICE_NAK;
    }
    *send_result = true;
}

static int bvlc6_send_address_resolution_ack(
    const BACNET_IP6_ADDRESS *dest_addr, uint32_t vmac_src, uint32_t vmac_dst);

/**
 * 135-2024 §U.4.4. Distribute a foreign device broadcast.
 */
static void bbmd6_distribute_broadcast(
    BACNET_IP6_ADDRESS *addr,
    BACNET_ADDRESS *src,
    const uint8_t *pdu,
    uint16_t pdu_len,
    int header_len,
    uint16_t *result_code,
    bool *send_result,
    uint16_t *offset)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    const uint8_t *npdu = NULL;
    uint16_t npdu_len = 0;
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };
    int sent = 0;

    if (!addr || !pdu || !result_code || !send_result || !offset) {
        return;
    }
    if (!bbmd6_address_in_fdt(addr)) {
        *result_code = BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK;
        *send_result = true;
        *offset = 0;
        return;
    }
    function_len = bvlc6_decode_distribute_broadcast_to_network(
        pdu, pdu_len, &vmac_src, NULL, 0, &npdu_len);
    if (!function_len) {
        *result_code = BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK;
        *send_result = true;
        *offset = 0;
        return;
    }
    *offset = (uint16_t)(header_len + (function_len - npdu_len));
    npdu = &pdu[function_len - npdu_len];
    /* 135-2024 §U.4.4: build a Forwarded-NPDU and distribute it. */
    BVLC6_Buffer_Len = bvlc6_encode_forwarded_npdu(
        &BVLC6_Buffer[0], sizeof(BVLC6_Buffer), vmac_src, addr, npdu, npdu_len);
    if (BVLC6_Buffer_Len <= 0) {
        *result_code = BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK;
        *send_result = true;
        *offset = 0;
        return;
    }
    bip6_get_broadcast_addr(&bvlc_dest);
    sent = bip6_send_mpdu(&bvlc_dest, &BVLC6_Buffer[0], BVLC6_Buffer_Len);
    if (sent <= 0) {
        *result_code = BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK;
        *send_result = true;
        *offset = 0;
        return;
    }
    bbmd6_send_pdu_bdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len);
    bbmd6_send_pdu_fdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len, addr);
    bbmd6_add_vmac(vmac_src, addr);
    if (src) {
        bvlc6_vmac_address_set(src, vmac_src);
    }
    /* Discard a confirmed-service APDU locally. Still forward the BVLL.
       135-2024 §U.3 carries each directed NPDU in Original-Unicast-NPDU. */
    if (npdu_confirmed_service_pdu(npdu, npdu_len)) {
        *offset = 0;
    }
}

/**
 * 135-2024 §U.4.4 and §U.5. Forward Address-Resolution, or answer it.
 */
static void bbmd6_forward_address_resolution(
    const BACNET_IP6_ADDRESS *addr,
    const uint8_t *pdu,
    uint16_t pdu_len,
    uint16_t *result_code,
    bool *send_result)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_target = 0;
    uint32_t vmac_me = 0;
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };
    int sent = 0;
    bool from_foreign_device = false;
    bool from_self = false;

    if (!addr || !pdu || !result_code || !send_result) {
        return;
    }
    from_self = bbmd6_address_match_self(addr);
    function_len =
        bvlc6_decode_address_resolution(pdu, pdu_len, &vmac_src, &vmac_target);
    if (!function_len) {
        return;
    }
    /* 135-2024 §U.5: do not learn this node's own looped-back request. */
    if (!from_self) {
        bbmd6_add_vmac(vmac_src, addr);
    }
    vmac_me = Device_Object_Instance_Number();
    if (vmac_target == vmac_me) {
        if (!from_self) {
            bvlc6_send_address_resolution_ack(addr, vmac_me, vmac_src);
        }
        return;
    }
    /* 135-2024 §U.4.4: a local Address-Resolution, including this node's
       own multicast, is unicast to the BDT and the FDT. */
    if (!from_self) {
        from_foreign_device = bbmd6_address_in_fdt(addr);
    }
    BVLC6_Buffer_Len = bvlc6_encode_forwarded_address_resolution(
        &BVLC6_Buffer[0], sizeof(BVLC6_Buffer), vmac_src, vmac_target, addr);
    if (BVLC6_Buffer_Len <= 0) {
        if (from_foreign_device) {
            *result_code = BVLC6_RESULT_ADDRESS_RESOLUTION_NAK;
            *send_result = true;
        }
        return;
    }
    if (from_foreign_device) {
        bip6_get_broadcast_addr(&bvlc_dest);
        sent = bip6_send_mpdu(&bvlc_dest, &BVLC6_Buffer[0], BVLC6_Buffer_Len);
        bbmd6_send_pdu_bdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len);
        bbmd6_send_pdu_fdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len, addr);
        if (sent <= 0) {
            *result_code = BVLC6_RESULT_ADDRESS_RESOLUTION_NAK;
            *send_result = true;
        }
    } else {
        /* Local multicast domain. Do not NAK this path. */
        bbmd6_send_pdu_bdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len);
        bbmd6_send_pdu_fdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len, NULL);
    }
}

/**
 * 135-2024 §U.4.4 and §U.5. Forward or answer Forwarded-Address-Resolution.
 * A message that is not from a BDT peer is discarded with no BVLC-Result.
 */
static void bbmd6_forwarded_address_resolution(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_target = 0;
    uint32_t vmac_me = 0;
    BACNET_IP6_ADDRESS orig_addr = { 0 };
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };

    if (!addr || !pdu || !bbmd6_address_in_bdt(addr)) {
        return;
    }
    function_len = bvlc6_decode_forwarded_address_resolution(
        pdu, pdu_len, &vmac_src, &vmac_target, &orig_addr);
    if (!function_len) {
        return;
    }
    bbmd6_add_vmac(vmac_src, &orig_addr);
    vmac_me = Device_Object_Instance_Number();
    if (vmac_target == vmac_me) {
        bvlc6_send_address_resolution_ack(&orig_addr, vmac_me, vmac_src);
        return;
    }
    BVLC6_Buffer_Len = bvlc6_encode_forwarded_address_resolution(
        &BVLC6_Buffer[0], sizeof(BVLC6_Buffer), vmac_src, vmac_target,
        &orig_addr);
    if (BVLC6_Buffer_Len <= 0) {
        return;
    }
    bip6_get_broadcast_addr(&bvlc_dest);
    bip6_send_mpdu(&bvlc_dest, &BVLC6_Buffer[0], BVLC6_Buffer_Len);
    bbmd6_send_pdu_fdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len, NULL);
}
#endif

/**
 * The Result Code send function for BACnet/IPv6 application layer
 *
 * @param dest_addr - Points to a #BACNET_IP6_ADDRESS structure containing the
 *  destination IPv6 address.
 * @param vmac_src - Source-Virtual-Address
 * @param result_code - BVLC result code
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
static int bvlc6_send_result(
    const BACNET_IP6_ADDRESS *dest_addr,
    uint32_t vmac_src,
    uint16_t result_code)
{
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;

    mtu_len = bvlc6_encode_result(&mtu[0], sizeof(mtu), vmac_src, result_code);

    return bip6_send_mpdu(dest_addr, mtu, mtu_len);
}

/**
 * The Address Resolution Ack send function for BACnet/IPv6 application layer
 *
 * @param dest_addr - Points to a #BACNET_IP6_ADDRESS structure containing the
 *  destination IPv6 address.
 * @param vmac_src - Source-Virtual-Address
 * @param vmac_dst - Destination-Virtual-Address
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
static int bvlc6_send_address_resolution_ack(
    const BACNET_IP6_ADDRESS *dest_addr, uint32_t vmac_src, uint32_t vmac_dst)
{
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;

    mtu_len = bvlc6_encode_address_resolution_ack(
        &mtu[0], sizeof(mtu), vmac_src, vmac_dst);

    return bip6_send_mpdu(dest_addr, mtu, mtu_len);
}

/**
 * The Virtual Address Resolution Ack send function for BACnet/IPv6
 * application layer
 *
 * @param dest_addr - Points to a #BACNET_IP6_ADDRESS structure containing the
 *  destination IPv6 address.
 * @param vmac_src - Source-Virtual-Address
 * @param vmac_dst - Destination-Virtual-Address
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
static int bvlc6_send_virtual_address_resolution_ack(
    const BACNET_IP6_ADDRESS *dest_addr, uint32_t vmac_src, uint32_t vmac_dst)
{
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;

    mtu_len = bvlc6_encode_virtual_address_resolution_ack(
        &mtu[0], sizeof(mtu), vmac_src, vmac_dst);

    return bip6_send_mpdu(dest_addr, mtu, mtu_len);
}

/**
 * Handler for Virtual-Address-Resolution
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param pdu - The received NPDU+APDU buffer.
 * @param pdu_len - How many bytes in NPDU+APDU buffer.
 */
static void bbmd6_virtual_address_resolution_handler(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_me = 0;

    if (addr && pdu) {
        PRINTF("BIP6: Received Virtual-Address-Resolution.\n");
        if (bbmd6_address_match_self(addr)) {
            /* ignore messages from my IPv6 address */
        } else {
            function_len = bvlc6_decode_virtual_address_resolution(
                pdu, pdu_len, &vmac_src);
            if (function_len) {
                bbmd6_add_vmac(vmac_src, addr);
                /* The Address-Resolution-ACK message is unicast
                   to the B/IPv6 node that originally initiated
                   the Address-Resolution message. */
                vmac_me = Device_Object_Instance_Number();
                bvlc6_send_virtual_address_resolution_ack(
                    addr, vmac_me, vmac_src);
            }
        }
    }
}

/**
 * Handler for Virtual-Address-Resolution-ACK
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param pdu - The received NPDU+APDU buffer.
 * @param pdu_len - How many bytes in NPDU+APDU buffer.
 */
static void bbmd6_virtual_address_resolution_ack_handler(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;

    if (addr && pdu) {
        PRINTF("BIP6: Received Virtual-Address-Resolution-ACK.\n");
        if (bbmd6_address_match_self(addr)) {
            /* ignore messages from my IPv6 address */
        } else {
            function_len = bvlc6_decode_virtual_address_resolution_ack(
                pdu, pdu_len, &vmac_src, &vmac_dst);
            if (function_len) {
                bbmd6_add_vmac(vmac_src, addr);
            }
        }
    }
}

/**
 * Handler for Address-Resolution
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param pdu - The received NPDU+APDU buffer.
 * @param pdu_len - How many bytes in NPDU+APDU buffer.
 */
static void bbmd6_address_resolution_handler(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_target = 0;
    uint32_t vmac_me = 0;

    if (addr && pdu) {
        PRINTF("BIP6: Received Address-Resolution.\n");
        if (bbmd6_address_match_self(addr)) {
            /* ignore messages from my IPv6 address */
        } else {
            function_len = bvlc6_decode_address_resolution(
                pdu, pdu_len, &vmac_src, &vmac_target);
            if (function_len) {
                bbmd6_add_vmac(vmac_src, addr);
                vmac_me = Device_Object_Instance_Number();
                if (vmac_target == vmac_me) {
                    /* The Address-Resolution-ACK message is unicast
                       to the B/IPv6 node that originally initiated
                       the Address-Resolution message. */
                    bvlc6_send_address_resolution_ack(addr, vmac_me, vmac_src);
                }
            }
        }
    }
}

/**
 * Handler for Address-Resolution-ACK
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param pdu - The received NPDU+APDU buffer.
 * @param pdu_len - How many bytes in NPDU+APDU buffer.
 */
static void bbmd6_address_resolution_ack_handler(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;

    if (addr && pdu) {
        PRINTF("BIP6: Received Address-Resolution-ACK.\n");
        if (bbmd6_address_match_self(addr)) {
            /* ignore messages from my IPv6 address */
        } else {
            function_len = bvlc6_decode_address_resolution_ack(
                pdu, pdu_len, &vmac_src, &vmac_dst);
            if (function_len) {
                bbmd6_add_vmac(vmac_src, addr);
            }
        }
    }
}

/**
 * 135-2024 §U.2.6 and §U.5. Answer Forwarded-Address-Resolution when this
 * node is the target. A node that is not a BBMD stays silent otherwise.
 * The ACK goes to the original B/IPv6 address in the message.
 *
 * @param addr - B/IPv6 source address of the received message
 * @param pdu - BVLL payload after the header
 * @param pdu_len - number of bytes in pdu
 */
static void bbmd6_forwarded_address_resolution_answer(
    const BACNET_IP6_ADDRESS *addr, const uint8_t *pdu, uint16_t pdu_len)
{
    int function_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_target = 0;
    uint32_t vmac_me = 0;
    BACNET_IP6_ADDRESS orig_addr = { 0 };

    if (!addr || !pdu) {
        return;
    }
    /* 135-2024 §U.2.5: a foreign device receives this unicast from its BBMD. */
    if ((Remote_BBMD.port != 0) &&
        bvlc6_address_different(&Remote_BBMD, addr)) {
        return;
    }
    function_len = bvlc6_decode_forwarded_address_resolution(
        pdu, pdu_len, &vmac_src, &vmac_target, &orig_addr);
    if (!function_len) {
        return;
    }
    bbmd6_add_vmac(vmac_src, &orig_addr);
    vmac_me = Device_Object_Instance_Number();
    if (vmac_target == vmac_me) {
        bvlc6_send_address_resolution_ack(&orig_addr, vmac_me, vmac_src);
    }
}

/**
 * Use this handler when you are not a BBMD.
 * Sets the BVLC6_Function_Code in case it is needed later.
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param src - BACnet style the source address interpreted VMAC
 * @param mtu - The received MTU buffer.
 * @param mtu_len - How many bytes in MTU buffer.
 *
 * @return number of bytes offset into the NPDU for APDU, or 0 if handled
 */
int bvlc6_bbmd_disabled_handler(
    BACNET_IP6_ADDRESS *addr,
    BACNET_ADDRESS *src,
    uint8_t *mtu,
    uint16_t mtu_len)
{
    uint16_t result_code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;
    uint8_t message_type = 0;
    uint16_t message_length = 0;
    int header_len = 0;
    int function_len = 0;
    uint8_t *pdu = NULL;
    uint16_t pdu_len = 0;
    uint8_t *npdu = NULL;
    uint16_t npdu_len = 0;
    bool send_result = false;
    uint16_t offset = 0;
    BACNET_IP6_ADDRESS fwd_address = { 0 };

    header_len =
        bvlc6_decode_header(mtu, mtu_len, &message_type, &message_length);
    if (header_len == 4) {
        BVLC6_Function_Code = message_type;
        pdu = &mtu[header_len];
        pdu_len = mtu_len - header_len;
        switch (BVLC6_Function_Code) {
            case BVLC6_RESULT:
                function_len =
                    bvlc6_decode_result(pdu, pdu_len, &vmac_src, &result_code);
                if (function_len) {
                    BVLC6_Result_Code = result_code;
                    /* The Virtual MAC address table shall be updated
                       using the respective parameter values of the
                       incoming messages. */
                    bbmd6_add_vmac(vmac_src, addr);
                    bvlc6_vmac_address_set(src, vmac_src);
                    PRINTF(
                        "BIP6: Received Result Code=%d\n", BVLC6_Result_Code);
                }
                break;
            case BVLC6_REGISTER_FOREIGN_DEVICE:
                result_code = BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK;
                send_result = true;
                break;
            case BVLC6_DELETE_FOREIGN_DEVICE:
                result_code = BVLC6_RESULT_DELETE_FOREIGN_DEVICE_NAK;
                send_result = true;
                break;
            case BVLC6_DISTRIBUTE_BROADCAST_TO_NETWORK:
                result_code = BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK;
                send_result = true;
                break;
            case BVLC6_ORIGINAL_UNICAST_NPDU:
                /* This message is used to send directed NPDUs to
                   another B/IPv6 node or router. */
                PRINTF("BIP6: Received Original-Unicast-NPDU.\n");
                if (bbmd6_address_match_self(addr)) {
                    /* ignore messages from my IPv6 address */
                    PRINTF("BIP6: Original-Unicast-NPDU is me!.\n");
                } else {
                    function_len = bvlc6_decode_original_unicast(
                        pdu, pdu_len, &vmac_src, &vmac_dst, NULL, 0, &npdu_len);
                    if (function_len) {
                        if (vmac_dst == Device_Object_Instance_Number()) {
                            /* The Virtual MAC address table shall be updated
                               using the respective parameter values of the
                               incoming messages. */
                            bbmd6_add_vmac(vmac_src, addr);
                            bvlc6_vmac_address_set(src, vmac_src);
                            offset = header_len + (function_len - npdu_len);
                        } else {
                            PRINTF("BIP6: Original-Unicast-NPDU: "
                                   "VMAC is not me!\n");
                        }
                    } else {
                        PRINTF(
                            "BIP6: Original-Unicast-NPDU: Unable to decode!\n");
                    }
                }
                break;
            case BVLC6_ORIGINAL_BROADCAST_NPDU:
                PRINTF("BIP6: Received Original-Broadcast-NPDU.\n");
                if (Remote_BBMD.port) {
                    PRINTF("BIP6: Ignore Original-Broadcast-NPDU when "
                           "registered as a foreign device.\n");
                } else if (bbmd6_address_match_self(addr)) {
                    PRINTF("BIP6: Ignore Original-Broadcast-NPDU from self!\n");
                } else {
                    function_len = bvlc6_decode_original_broadcast(
                        pdu, pdu_len, &vmac_src, NULL, 0, &npdu_len);
                    if (function_len) {
                        /* The Virtual MAC address table shall be updated
                           using the respective parameter values of the
                           incoming messages. */
                        bbmd6_add_vmac(vmac_src, addr);
                        bvlc6_vmac_address_set(src, vmac_src);
                        offset = header_len + (function_len - npdu_len);
                        /* BTL test: verifies that the IUT will quietly
                           discard any Confirmed-Request-PDU, whose
                           destination address is a multicast or
                           broadcast address, received from the
                           network layer. */
                        npdu = &mtu[offset];
                        if (npdu_confirmed_service_pdu(npdu, npdu_len)) {
                            offset = 0;
                            PRINTF("BIP6: Original-Broadcast-NPDU: "
                                   "Confirmed Service! Discard!");
                        }
                    } else {
                        PRINTF("BIP6: Original-Broadcast-NPDU: Unable to "
                               "decode!\n");
                    }
                }
                break;
            case BVLC6_FORWARDED_NPDU:
                PRINTF("BIP6: Received Forwarded-NPDU.\n");
                if (bbmd6_address_match_self(addr)) {
                    /* ignore messages from my IPv6 address */
                    PRINTF("BIP6: Forwarded-NPDU is me!\n");
                } else if (
                    Remote_BBMD.port &&
                    bvlc6_address_different(&Remote_BBMD, addr)) {
                    /* ignore Forwarded-NPDU from hosts other than our
                       registered BBMD when operating as a foreign device */
                    PRINTF("BIP6: Forwarded-NPDU not from Remote BBMD!\n");
                } else {
                    function_len = bvlc6_decode_forwarded_npdu(
                        pdu, pdu_len, &vmac_src, &fwd_address, NULL, 0,
                        &npdu_len);
                    if (function_len) {
                        /* The Virtual MAC address table shall be updated
                           using the respective parameter values of the
                           incoming messages. */
                        bbmd6_add_vmac(vmac_src, &fwd_address);
                        bvlc6_vmac_address_set(src, vmac_src);
                        offset = header_len + (function_len - npdu_len);
                        /* 135-2024 §5.4 discards a confirmed request sent
                           to a broadcast. §U.3 carries a directed reply in
                           Original-Unicast-NPDU, so a confirmed-service
                           reply in this BVLL is discarded too. */
                        npdu = &mtu[offset];
                        if (npdu_confirmed_service_pdu(npdu, npdu_len)) {
                            offset = 0;
                            PRINTF("BIP6: Forwarded-NPDU: "
                                   "Confirmed Service! Discard!");
                        }
                    } else {
                        PRINTF("BIP6: Forwarded-NPDU: Unable to decode!\n");
                    }
                }
                break;
            case BVLC6_FORWARDED_ADDRESS_RESOLUTION:
                /* 135-2024 §U.5: ACK when the target is this node.
                   Do not NAK. A non-BBMD does not forward this message. */
                bbmd6_forwarded_address_resolution_answer(addr, pdu, pdu_len);
                break;
            case BVLC6_ADDRESS_RESOLUTION:
                bbmd6_address_resolution_handler(addr, pdu, pdu_len);
                break;
            case BVLC6_ADDRESS_RESOLUTION_ACK:
                bbmd6_address_resolution_ack_handler(addr, pdu, pdu_len);
                break;
            case BVLC6_VIRTUAL_ADDRESS_RESOLUTION:
                bbmd6_virtual_address_resolution_handler(addr, pdu, pdu_len);
                break;
            case BVLC6_VIRTUAL_ADDRESS_RESOLUTION_ACK:
                bbmd6_virtual_address_resolution_ack_handler(
                    addr, pdu, pdu_len);
                break;
            case BVLC6_SECURE_BVLL:
                break;
            default:
                break;
        }
        if (send_result) {
            vmac_src = Device_Object_Instance_Number();
            bvlc6_send_result(addr, vmac_src, result_code);
            PRINTF("BIP6: sent result code=%d\n", result_code);
        }
    }

    return offset;
}

#if defined(BACDL_BIP6) && BBMD6_ENABLED
/**
 * Use this handler when you are a BBMD.
 * Sets the BVLC6_Function_Code in case it is needed later.
 *
 * @param addr - BACnet/IPv6 source address any NAK or reply back to.
 * @param src - BACnet style the source address interpreted VMAC
 * @param mtu - The received MTU buffer.
 * @param mtu_len - How many bytes in MTU buffer.
 *
 * @return number of bytes offset into the NPDU for APDU, or 0 if handled
 */
int bvlc6_bbmd_enabled_handler(
    BACNET_IP6_ADDRESS *addr,
    BACNET_ADDRESS *src,
    uint8_t *mtu,
    uint16_t mtu_len)
{
    uint16_t result_code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;
    uint8_t message_type = 0;
    uint16_t message_length = 0;
    int header_len = 0;
    int function_len = 0;
    uint8_t *pdu = NULL;
    uint16_t pdu_len = 0;
    uint8_t *npdu = NULL;
    uint16_t npdu_len = 0;
    bool send_result = false;
    uint16_t offset = 0;
    BACNET_IP6_ADDRESS fwd_address = { 0 };
    BACNET_IP6_ADDRESS bvlc_dest = { 0 };

    header_len =
        bvlc6_decode_header(mtu, mtu_len, &message_type, &message_length);
    if (header_len == 4) {
        BVLC6_Function_Code = message_type;
        pdu = &mtu[header_len];
        pdu_len = mtu_len - header_len;
        switch (BVLC6_Function_Code) {
            case BVLC6_RESULT:
                function_len =
                    bvlc6_decode_result(pdu, pdu_len, &vmac_src, &result_code);
                if (function_len) {
                    BVLC6_Result_Code = result_code;
                    /* The Virtual MAC address table shall be updated
                       using the respective parameter values of the
                       incoming messages. */
                    bbmd6_add_vmac(vmac_src, addr);
                    bvlc6_vmac_address_set(src, vmac_src);
                    PRINTF(
                        "BIP6: Received Result Code=%d\n", BVLC6_Result_Code);
                }
                break;
            case BVLC6_REGISTER_FOREIGN_DEVICE:
                bbmd6_register_foreign_device(
                    addr, pdu, pdu_len, &result_code, &send_result);
                break;
            case BVLC6_DELETE_FOREIGN_DEVICE:
                bbmd6_delete_foreign_device(
                    addr, pdu, pdu_len, &result_code, &send_result);
                break;
            case BVLC6_DISTRIBUTE_BROADCAST_TO_NETWORK:
                bbmd6_distribute_broadcast(
                    addr, src, pdu, pdu_len, header_len, &result_code,
                    &send_result, &offset);
                break;
            case BVLC6_ORIGINAL_UNICAST_NPDU:
                /* This message is used to send directed NPDUs to
                   another B/IPv6 node or router. */
                PRINTF("BIP6: Received Original-Unicast-NPDU.\n");
                if (bbmd6_address_match_self(addr)) {
                    PRINTF("BIP6: Dropped Original-Unicast-NPDU.\n");
                    /* ignore messages from my IPv6 address */
                    offset = 0;
                } else {
                    function_len = bvlc6_decode_original_unicast(
                        pdu, pdu_len, &vmac_src, &vmac_dst, NULL, 0, &npdu_len);
                    if (function_len) {
                        if (vmac_dst == Device_Object_Instance_Number()) {
                            /* The Virtual MAC address table shall be updated
                               using the respective parameter values of the
                               incoming messages. */
                            bbmd6_add_vmac(vmac_src, addr);
                            bvlc6_vmac_address_set(src, vmac_src);
                            offset = header_len + (function_len - npdu_len);
                        }
                    }
                }
                break;
            case BVLC6_ORIGINAL_BROADCAST_NPDU:
                PRINTF("BIP6: Received Original-Broadcast-NPDU.\n");
                if (Remote_BBMD.port) {
                    PRINTF("BIP6: Ignore Original-Broadcast-NPDU when "
                           "registered as a foreign device.\n");
                    break;
                }
                function_len = bvlc6_decode_original_broadcast(
                    pdu, pdu_len, &vmac_src, NULL, 0, &npdu_len);
                if (function_len) {
                    offset = header_len + (function_len - npdu_len);
                    npdu = &mtu[offset];
                    /* 135-2024 §U.4.4: forward every local broadcast.
                       bvlc6_send_pdu() multicasts only, so a looped-back
                       broadcast from this node is forwarded here. */
                    BVLC6_Buffer_Len = bvlc6_encode_forwarded_npdu(
                        &BVLC6_Buffer[0], sizeof(BVLC6_Buffer), vmac_src, addr,
                        npdu, npdu_len);
                    if (BVLC6_Buffer_Len > 0) {
                        bbmd6_send_pdu_bdt(&BVLC6_Buffer[0], BVLC6_Buffer_Len);
                        bbmd6_send_pdu_fdt(
                            &BVLC6_Buffer[0], BVLC6_Buffer_Len, NULL);
                    }
                    if (bbmd6_address_match_self(addr)) {
                        /* Do not deliver this NPDU again. */
                        offset = 0;
                        PRINTF("BIP6: Original-Broadcast-NPDU from me.\n");
                    } else {
                        /* Discard a confirmed request locally. */
                        if (npdu_confirmed_service_pdu(npdu, npdu_len)) {
                            offset = 0;
                            PRINTF("BIP6: Original-Broadcast-NPDU: "
                                   "Confirmed Service! Discard!");
                        }
                        /* 135-2024 §U.5: update the VMAC table. */
                        bbmd6_add_vmac(vmac_src, addr);
                        bvlc6_vmac_address_set(src, vmac_src);
                    }
                }
                break;
            case BVLC6_FORWARDED_NPDU:
                PRINTF("BIP6: Received Forwarded-NPDU.\n");
                if (!bbmd6_address_in_bdt(addr)) {
                    PRINTF("BIP6: Forwarded-NPDU not from BDT peer!\n");
                    break;
                }
                function_len = bvlc6_decode_forwarded_npdu(
                    pdu, pdu_len, &vmac_src, &fwd_address, NULL, 0, &npdu_len);
                if (function_len) {
                    offset = header_len + (function_len - npdu_len);
                    npdu = &mtu[offset];
                    /*  Upon receipt of a BVLL Forwarded-NPDU message
                        from a BBMD which is in the receiving BBMD's BDT,
                        a BBMD shall construct a BVLL Forwarded-NPDU and
                        transmit it via multicast to B/IPv6 devices in the
                        local multicast domain. */
                    /* Keep the original source address from the message. */
                    BVLC6_Buffer_Len = bvlc6_encode_forwarded_npdu(
                        &BVLC6_Buffer[0], sizeof(BVLC6_Buffer), vmac_src,
                        &fwd_address, npdu, npdu_len);
                    if (BVLC6_Buffer_Len > 0) {
                        bip6_get_broadcast_addr(&bvlc_dest);
                        bip6_send_mpdu(
                            &bvlc_dest, &BVLC6_Buffer[0], BVLC6_Buffer_Len);
                        bbmd6_send_pdu_fdt(
                            &BVLC6_Buffer[0], BVLC6_Buffer_Len, NULL);
                    } else {
                        offset = 0;
                    }
                    if (npdu_confirmed_service_pdu(npdu, npdu_len)) {
                        offset = 0;
                    }
                    /* 135-2024 §U.5: the original node, not the peer BBMD. */
                    bbmd6_add_vmac(vmac_src, &fwd_address);
                    bvlc6_vmac_address_set(src, vmac_src);
                }
                break;
            case BVLC6_FORWARDED_ADDRESS_RESOLUTION:
                bbmd6_forwarded_address_resolution(addr, pdu, pdu_len);
                break;
            case BVLC6_ADDRESS_RESOLUTION:
                bbmd6_forward_address_resolution(
                    addr, pdu, pdu_len, &result_code, &send_result);
                break;
            case BVLC6_ADDRESS_RESOLUTION_ACK:
                bbmd6_address_resolution_ack_handler(addr, pdu, pdu_len);
                break;
            case BVLC6_VIRTUAL_ADDRESS_RESOLUTION:
                bbmd6_virtual_address_resolution_handler(addr, pdu, pdu_len);
                break;
            case BVLC6_VIRTUAL_ADDRESS_RESOLUTION_ACK:
                bbmd6_virtual_address_resolution_ack_handler(
                    addr, pdu, pdu_len);
                break;
            case BVLC6_SECURE_BVLL:
                break;
            default:
                break;
        }
        if (send_result) {
            vmac_src = Device_Object_Instance_Number();
            bvlc6_send_result(addr, vmac_src, result_code);
            PRINTF("BIP6: sent result code=%d\n", result_code);
        }
    }

    return offset;
}
#endif

/**
 * Use this handler for BACnet/IPv6 BVLC
 *
 * @param addr [in] IPv6 address to send any NAK back to.
 * @param src [out] returns the source address
 * @param npdu [in] The received buffer.
 * @param npdu_len [in] How many bytes in npdu[].
 *
 * @return number of bytes offset into the NPDU for APDU, or 0 if handled
 */
int bvlc6_handler(
    BACNET_IP6_ADDRESS *addr,
    BACNET_ADDRESS *src,
    uint8_t *npdu,
    uint16_t npdu_len)
{
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    return bvlc6_bbmd_enabled_handler(addr, src, npdu, npdu_len);
#else
    return bvlc6_bbmd_disabled_handler(addr, src, npdu, npdu_len);
#endif
}

/** Register as a foreign device with the indicated BBMD.
 * @param bbmd_address - IPv4 address (long) of BBMD to register with,
 *                       in network byte order.
 * @param bbmd_port - Network port of BBMD, in network byte order
 * @param ttl_seconds - Lease time to use when registering.
 * @return Positive number (of bytes sent) on success,
 *         0 if no registration request is sent, or
 *         -1 if registration fails.
 */
int bvlc6_register_with_bbmd(
    const BACNET_IP6_ADDRESS *bbmd_addr, uint16_t ttl_seconds)
{
    int len;
    uint8_t mtu[BIP6_MPDU_MAX] = { 0 };
    uint16_t mtu_len = 0;
    uint32_t vmac_src = 0;

    /* Store the BBMD address and port so that we won't broadcast locally. */
    /* We are a foreign device! */
    bvlc6_address_copy(&Remote_BBMD, bbmd_addr);
    Remote_BBMD_TTL_Seconds = ttl_seconds;
    vmac_src = Device_Object_Instance_Number();
    mtu_len = bvlc6_encode_register_foreign_device(
        &mtu[0], sizeof(mtu), vmac_src, ttl_seconds);
    len = bip6_send_mpdu(bbmd_addr, &mtu[0], mtu_len);
    if (len > 0) {
        bip6_leave_group();
    }

    return len;
}

/** Get the remote BBMD address that was used to Register as a foreign device
 * @param bbmd_addr - IPv6 address of BBMD used to register
 */
void bvlc6_remote_bbmd_address(BACNET_IP6_ADDRESS *bbmd_addr)
{
    bvlc6_address_copy(bbmd_addr, &Remote_BBMD);
}

/**
 * @brief Get the remote BBMD time-to-live seconds used to
 *  Register Foreign Device
 * @return Lease time in seconds to use when registering.
 */
uint16_t bvlc6_remote_bbmd_lifetime(void)
{
    return Remote_BBMD_TTL_Seconds;
}

/** Returns the last BVLL Result we received, either as the result of a BBMD
 * request we sent, or (if not a BBMD or Client), from trying to register
 * as a foreign device.
 *
 * @return BVLC6_RESULT_SUCCESSFUL_COMPLETION on success,
 * BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK if registration failed,
 * or one of the other codes (if we are a BBMD).
 */
uint16_t bvlc6_get_last_result(void)
{
    return BVLC6_Result_Code;
}

/** Returns the current BVLL Function Code we are processing.
 * We have to store this higher layer code for when the lower layers
 * need to know what it is, especially to differentiate between
 * BVLC6_ORIGINAL_UNICAST_NPDU and BVLC6_ORIGINAL_BROADCAST_NPDU.
 *
 * @return A BVLC6_ code, such as BVLC6_ORIGINAL_UNICAST_NPDU.
 */
uint8_t bvlc6_get_function_code(void)
{
    return BVLC6_Function_Code;
}

/**
 * @brief Get BBMD_Accept_FD_Registrations for B/IPv6.
 * @return true when foreign device registration is accepted
 */
bool bvlc6_bbmd_accept_fd_registrations(void)
{
    return BBMD6_Accept_FD_Registrations;
}

/**
 * @brief Set BBMD_Accept_FD_Registrations for B/IPv6.
 * 135-2024 §12.56.39. Apply this when port changes are activated.
 * @param flag - true to accept registrations
 */
void bvlc6_bbmd_accept_fd_registrations_set(bool flag)
{
    BBMD6_Accept_FD_Registrations = flag;
}

/**
 * Cleanup any memory usage
 */
void bvlc6_cleanup(void)
{
#if (BVLC6_PENDING_PDU_MAX > 0)
    memset(Pending_PDU_Table, 0, sizeof(Pending_PDU_Table));
#endif
    VMAC_Cleanup();
}

/**
 * Initialize any tables or other memory
 */
void bvlc6_init(void)
{
    VMAC_Init();
#if (BVLC6_PENDING_PDU_MAX > 0)
    memset(Pending_PDU_Table, 0, sizeof(Pending_PDU_Table));
#endif
    BVLC6_Result_Code = BVLC6_RESULT_SUCCESSFUL_COMPLETION;
    BVLC6_Function_Code = BVLC6_RESULT;
    BBMD6_Accept_FD_Registrations = true;
    bvlc6_address_set(
        &Remote_BBMD, 0, 0, 0, 0, 0, 0, 0, BIP6_MULTICAST_GROUP_ID);
    Remote_BBMD.port = 0;
    Remote_BBMD_TTL_Seconds = 0;
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    memset(&BBMD_Table, 0, sizeof(BBMD_Table));
    bvlc6_broadcast_distribution_table_link_array(
        &BBMD_Table[0], MAX_BBMD6_ENTRIES);
    memset(&FD_Table, 0, sizeof(FD_Table));
    bvlc6_foreign_device_table_link_array(&FD_Table[0], MAX_FD6_ENTRIES);
#endif
}

/**
 * @brief Get handle to the foreign device table (FDT).
 * @return pointer to the first entry of the linked FDT, or NULL
 *  if the BBMD is not enabled
 */
BACNET_IP6_FOREIGN_DEVICE_TABLE_ENTRY *bvlc6_fdt_list(void)
{
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    return &FD_Table[0];
#else
    return NULL;
#endif
}

/**
 * @brief Get handle to the broadcast distribution table (BDT).
 * @return pointer to the first entry of the linked BDT, or NULL
 *  if the BBMD is not enabled
 */
BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bvlc6_bdt_list(void)
{
#if defined(BACDL_BIP6) && BBMD6_ENABLED
    return &BBMD_Table[0];
#else
    return NULL;
#endif
}
