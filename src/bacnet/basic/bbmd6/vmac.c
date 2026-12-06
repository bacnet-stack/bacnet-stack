/**
 * @file
 * @brief Virtual MAC (VMAC) for BACnet/IPv6 neighbors
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2016
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bacnet/bacdef.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/sys/keylist.h"
/* me! */
#include "bacnet/basic/bbmd6/vmac.h"

/* internal table entry: vmac must be first so struct vmac_data * aliases it */
struct vmac_entry {
    struct vmac_data vmac;
    uint32_t last_seen;
    uint32_t ttl_seconds;
};

/* enable debugging */
static bool VMAC_Debug = false;
/* monotonic access counter for LRU eviction */
static uint32_t VMAC_Access_Seq;

/**
 * @brief Enable debugging if print is enabled
 */
void VMAC_Debug_Enable(void)
{
    VMAC_Debug = true;
}

/** @file
    Handle VMAC address binding */

/* This module is used to handle the virtual MAC address binding that */
/* occurs in BACnet for ZigBee or IPv6. */

/* Key List for storing the object data sorted by instance number  */
static OS_Keylist VMAC_List;

/**
 * @brief Returns the next access sequence number, normalizing on wraparound
 */
static uint32_t vmac_next_seq(void)
{
    int count = 0;
    int index = 0;
    struct vmac_entry *entry = NULL;

    VMAC_Access_Seq++;
    if (VMAC_Access_Seq == 0) {
        count = Keylist_Count(VMAC_List);
        for (index = 0; index < count; index++) {
            entry = Keylist_Data_Index(VMAC_List, index);
            if (entry) {
                entry->last_seen = 0;
            }
        }
        VMAC_Access_Seq = 1;
    }

    return VMAC_Access_Seq;
}

/**
 * @brief Refreshes the LRU timestamp and TTL of a VMAC entry
 */
static void vmac_entry_touch(struct vmac_entry *entry)
{
    if (entry) {
        entry->last_seen = vmac_next_seq();
        entry->ttl_seconds = VMAC_TTL_SECONDS;
    }
}

/**
 * @brief Detaches and returns the least-recently-used VMAC entry for reuse
 */
static struct vmac_entry *vmac_evict_oldest(void)
{
    int count = 0;
    int index = 0;
    int oldest_index = -1;
    uint32_t oldest_seq = 0;
    struct vmac_entry *entry = NULL;
    KEY evicted_key = 0;

    count = Keylist_Count(VMAC_List);
    for (index = 0; index < count; index++) {
        entry = Keylist_Data_Index(VMAC_List, index);
        if (entry) {
            if ((oldest_index < 0) || (entry->last_seen < oldest_seq)) {
                oldest_seq = entry->last_seen;
                oldest_index = index;
            }
        }
    }
    if (oldest_index >= 0) {
        if (VMAC_Debug) {
            Keylist_Index_Key(VMAC_List, oldest_index, &evicted_key);
        }
        entry = Keylist_Data_Delete_By_Index(VMAC_List, oldest_index);
        if (entry && VMAC_Debug) {
            debug_fprintf(
                stderr, "VMAC %u evicted.\n", (unsigned int)evicted_key);
        }
        return entry;
    }

    return NULL;
}

/**
 * Returns the number of VMAC in the list
 */
unsigned int VMAC_Count(void)
{
    return (unsigned int)Keylist_Count(VMAC_List);
}

/**
 * Adds a VMAC to the list
 *
 * @param device_id - BACnet device object instance number
 * @param src - BACnet/IPv6 address
 *
 * @return true if the device ID and MAC are added
 */
bool VMAC_Add(uint32_t device_id, const struct vmac_data *src)
{
    bool status = false;
    struct vmac_entry *entry = NULL;
    int index = 0;
    size_t i = 0;
    uint8_t mac_len = 0;

    if (!VMAC_List || !src || (VMAC_TABLE_SIZE_MAX == 0)) {
        return false;
    }
    entry = Keylist_Data(VMAC_List, device_id);
    if (!entry) {
        while (Keylist_Count(VMAC_List) >= VMAC_TABLE_SIZE_MAX) {
            struct vmac_entry *evicted = vmac_evict_oldest();
            if (!evicted) {
                break;
            }
            if (!entry) {
                entry = evicted;
                memset(entry, 0, sizeof(struct vmac_entry));
            } else {
                free(evicted);
            }
        }
        if (!entry) {
            entry = calloc(1, sizeof(struct vmac_entry));
        }
        if (entry) {
            mac_len = src->mac_len;
            if (mac_len > VMAC_MAC_MAX) {
                mac_len = VMAC_MAC_MAX;
            }
            /* copy the MAC into the data store */
            for (i = 0; i < mac_len; i++) {
                entry->vmac.mac[i] = src->mac[i];
            }
            entry->vmac.mac_len = mac_len;
            vmac_entry_touch(entry);
            index = Keylist_Data_Add(VMAC_List, device_id, entry);
            if (index >= 0) {
                status = true;
                if (VMAC_Debug) {
                    debug_fprintf(
                        stderr, "VMAC %u added.\n", (unsigned int)device_id);
                }
            } else {
                free(entry);
            }
        }
    }

    return status;
}

/**
 * Finds a VMAC in the list by seeking the Device ID, and deletes it.
 *
 * @param device_id - BACnet device object instance number
 *
 * @return true if the VMAC was found and deleted
 */
bool VMAC_Delete(uint32_t device_id)
{
    bool status = false;
    struct vmac_entry *entry;

    entry = Keylist_Data_Delete(VMAC_List, device_id);
    if (entry) {
        free(entry);
        status = true;
    }

    return status;
}

/**
 * Finds a VMAC in the list by seeking the Device ID.
 *
 * @param device_id - BACnet device object instance number
 *
 * @return pointer to the VMAC data from the list
 */
struct vmac_data *VMAC_Find_By_Key(uint32_t device_id)
{
    struct vmac_entry *entry;

    entry = Keylist_Data(VMAC_List, device_id);
    if (entry) {
        vmac_entry_touch(entry);
        return &entry->vmac;
    }

    return NULL;
}

/**
 * Finds a VMAC in the list by seeking the list index
 *
 * @param index - Index that shall be returned
 * @param device_id - BACnet device object instance number
 *
 * @return true if the device_id and vmac are found
 */
bool VMAC_Entry_By_Index(int index, uint32_t *device_id, struct vmac_data *vmac)
{
    bool status = false;
    struct vmac_entry *entry;
    KEY key = 0;
    uint8_t i;

    entry = Keylist_Data_Index(VMAC_List, index);
    if (entry) {
        /* virtual MAC is the Device ID */
        status = Keylist_Index_Key(VMAC_List, index, &key);
        if (status) {
            if (device_id) {
                *device_id = key;
            }
            if (vmac) {
                for (i = 0; i < sizeof(vmac->mac); i++) {
                    if (i < entry->vmac.mac_len) {
                        vmac->mac[i] = entry->vmac.mac[i];
                    } else {
                        break;
                    }
                }
                vmac->mac_len = entry->vmac.mac_len;
            }
        }
    }

    return status;
}

/** Compare the VMAC address
 *
 * @param vmac1 - VMAC address that will be compared to vmac2
 * @param vmac2 - VMAC address that will be compared to vmac1
 *
 * @return true if the addresses are different
 */
bool VMAC_Different(
    const struct vmac_data *vmac1, const struct vmac_data *vmac2)
{
    bool status = false;
    unsigned int i = 0;
    unsigned int mac_len = VMAC_MAC_MAX;

    if (vmac1 && vmac2) {
        if (vmac1->mac_len != vmac2->mac_len) {
            status = true;
        } else {
            if (vmac1->mac_len < mac_len) {
                mac_len = (unsigned int)vmac1->mac_len;
            }
            for (i = 0; i < mac_len; i++) {
                if (vmac1->mac[i] != vmac2->mac[i]) {
                    status = true;
                }
            }
        }
    }

    return status;
}

/** Compare the VMAC address
 *
 * @param vmac1 - VMAC address that will be compared to vmac2
 * @param vmac2 - VMAC address that will be compared to vmac1
 *
 * @return true if the addresses are the same
 */
bool VMAC_Match(const struct vmac_data *vmac1, const struct vmac_data *vmac2)
{
    bool status = false;
    unsigned int i = 0;
    unsigned int mac_len = VMAC_MAC_MAX;

    if (vmac1 && vmac2 && vmac1->mac_len) {
        status = true;
        if (vmac1->mac_len != vmac2->mac_len) {
            status = false;
        } else {
            if (vmac1->mac_len < mac_len) {
                mac_len = (unsigned int)vmac1->mac_len;
            }
            for (i = 0; i < mac_len; i++) {
                if (vmac1->mac[i] != vmac2->mac[i]) {
                    status = false;
                }
            }
        }
    }

    return status;
}

/**
 * Finds a VMAC in the list by seeking a matching VMAC address
 *
 * @param vmac - VMAC address that will be sought
 * @param device_id - BACnet device object instance number
 *
 * @return true if the VMAC address was found
 */
bool VMAC_Find_By_Data(const struct vmac_data *vmac, uint32_t *device_id)
{
    bool status = false;
    struct vmac_entry *entry;
    int count = 0;
    int index = 0;

    count = Keylist_Count(VMAC_List);
    while (count) {
        index = count - 1;
        entry = Keylist_Data_Index(VMAC_List, index);
        if (entry) {
            if (VMAC_Match(vmac, &entry->vmac)) {
                vmac_entry_touch(entry);
                status = Keylist_Index_Key(VMAC_List, index, device_id);
                break;
            }
        }
        count--;
    }

    return status;
}

/**
 * Ages VMAC entries and removes expired entries from the table
 *
 * @param seconds - number of elapsed seconds since the last call
 */
void VMAC_Maintenance_Timer(uint16_t seconds)
{
    int count = 0;
    int index = 0;
    struct vmac_entry *entry = NULL;

    if (!VMAC_List || (seconds == 0)) {
        return;
    }
    count = Keylist_Count(VMAC_List);
    for (index = count - 1; index >= 0; index--) {
        entry = Keylist_Data_Index(VMAC_List, index);
        if (!entry) {
            continue;
        }
        if (entry->ttl_seconds > 0) {
            if (entry->ttl_seconds <= seconds) {
                entry = Keylist_Data_Delete_By_Index(VMAC_List, index);
                free(entry);
            } else {
                entry->ttl_seconds -= seconds;
            }
        }
    }
}

/**
 * Cleans up the memory used by the VMAC list data
 */
void VMAC_Cleanup(void)
{
    struct vmac_entry *entry;
    const int index = 0;
    unsigned i = 0;

    if (VMAC_List) {
        do {
            uint32_t device_id;
            if (VMAC_Debug) {
                Keylist_Index_Key(VMAC_List, index, &device_id);
            }
            entry = Keylist_Data_Delete_By_Index(VMAC_List, index);
            if (entry) {
                if (VMAC_Debug) {
                    debug_fprintf(
                        stderr, "VMAC List: %lu [", (unsigned long)device_id);
                    /* print the MAC */
                    for (i = 0; i < entry->vmac.mac_len; i++) {
                        debug_fprintf(stderr, "%02X", entry->vmac.mac[i]);
                    }
                    debug_fprintf(stderr, "]\n");
                }
                free(entry);
            }
        } while (entry);
        Keylist_Delete(VMAC_List);
        VMAC_List = NULL;
    }
    VMAC_Access_Seq = 0;
}

/**
 * Initializes the VMAC list data
 */
void VMAC_Init(void)
{
    static bool VMAC_Cleanup_Registered;

    if (VMAC_List) {
        /* re-initializing would otherwise leak the existing list */
        VMAC_Cleanup();
    }
    VMAC_Access_Seq = 0;
    VMAC_List = Keylist_Create();
    if (VMAC_List) {
        if (!VMAC_Cleanup_Registered) {
            atexit(VMAC_Cleanup);
            VMAC_Cleanup_Registered = true;
        }
        debug_fprintf(stderr, "VMAC List initialized.\n");
    }
}
