/**
 * @file
 * @author Steve Karg
 * @date April 2020
 * @brief Test file for a basic BBMD for BVLC IPv6 handler
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdio.h> /* for standard i/o, like printing */
#include <stdint.h> /* for standard integer types uint8_t etc. */
#include <stdbool.h> /* for the standard bool type. */
#include <string.h> /* for memcpy */
#include <assert.h>
#include <string.h>
#include "bacnet/bacdcode.h"
#include "bacnet/iam.h"
#include "bacnet/npdu.h"
#include "bacnet/datalink/bip6.h"
#include "bacnet/datalink/bvlc6.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/bbmd6/h_bbmd6.h"
#include "bacnet/basic/bbmd6/vmac.h"

struct device_info_t {
    uint32_t Device_ID;
    BACNET_IP6_ADDRESS BIP6_Addr;
    BACNET_IP6_ADDRESS BIP6_Broadcast_Addr;
    BACNET_ADDRESS BACnet_Address;
};
static struct device_info_t TD;
static struct device_info_t IUT;

#ifndef MAX_MPDU
#define MAX_MPDU 1497
#endif

/* for the reply sent from the handler */
static uint8_t Test_Sent_Message_Type;
static uint16_t Test_Sent_Message_Length;
static uint8_t Test_Sent_Message_Buffer[MAX_MPDU];
static uint16_t Test_Sent_Message_Buffer_Length;
static BACNET_IP6_ADDRESS Test_Sent_Message_Dest;
static unsigned int Test_Sent_Count;

/* network stub functions */
/**
 * BACnet/IP Datalink Receive handler.
 *
 * @param src - returns the source address
 * @param npdu - returns the NPDU buffer
 * @param max_npdu -maximum size of the NPDU buffer
 * @param timeout - number of milliseconds to wait for a packet
 *
 * @return Number of bytes received, or 0 if none or timeout.
 */
uint16_t bip6_receive(
    BACNET_ADDRESS *src, uint8_t *npdu, uint16_t max_npdu, unsigned timeout)
{
    (void)src;
    (void)npdu;
    (void)max_npdu;
    (void)timeout;

    return 0;
}

/**
 * The send function for BACnet/IPv6 driver layer
 *
 * @param dest - Points to a BACNET_IP6_ADDRESS structure containing the
 *  destination address.
 * @param mtu - the bytes of data to send
 * @param mtu_len - the number of bytes of data to send
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
int bip6_send_mpdu(
    const BACNET_IP6_ADDRESS *dest, const uint8_t *mtu, uint16_t mtu_len)
{
    uint8_t message_type = 0;
    uint16_t message_length = 0;
    int header_len = 0;

    header_len =
        bvlc6_decode_header(mtu, mtu_len, &message_type, &message_length);
    Test_Sent_Count++;
    Test_Sent_Message_Type = message_type;
    Test_Sent_Message_Length = message_length;
    bvlc6_address_copy(&Test_Sent_Message_Dest, dest);
    if ((header_len == 4) && (mtu_len >= 4)) {
        memcpy(&Test_Sent_Message_Buffer[0], &mtu[4], mtu_len - 4);
        Test_Sent_Message_Buffer_Length = mtu_len - 4;
    } else {
        Test_Sent_Message_Buffer_Length = 0;
    }

    return (int)mtu_len;
}

/**
 * @brief Leave a multicast group
 */
void bip6_leave_group(void)
{
    return;
}

/** Return the Object Instance number for our (single) Device Object.
 * This is a key function, widely invoked by the handler code, since
 * it provides "our" (ie, local) address.
 *
 * @return The Instance number used in the BACNET_OBJECT_ID for the Device.
 */
uint32_t Device_Object_Instance_Number(void)
{
    return IUT.Device_ID;
}

/**
 * Get the BACnet/IP address
 *
 * @return BACnet/IP address
 */
bool bip6_get_addr(BACNET_IP6_ADDRESS *addr)
{
    return bvlc6_address_copy(addr, &IUT.BIP6_Addr);
}

/**
 * Get the BACnet/IP address
 *
 * @return BACnet/IP address
 */
bool bip6_get_broadcast_addr(BACNET_IP6_ADDRESS *addr)
{
    return bvlc6_address_copy(addr, &IUT.BIP6_Broadcast_Addr);
}

static void test_setup(void)
{
    Test_Sent_Count = 0;
    Test_Sent_Message_Type = 0;
    Test_Sent_Message_Length = 0;
    Test_Sent_Message_Buffer_Length = 0;
    memset(&Test_Sent_Message_Dest, 0, sizeof(Test_Sent_Message_Dest));
    bvlc6_init();
    /* BACnet_IPv6_Multicast_Address is FF02::BAC0 */
    bvlc6_address_set(
        &TD.BIP6_Broadcast_Addr, BIP6_MULTICAST_LINK_LOCAL, 0, 0, 0, 0, 0, 0,
        BIP6_MULTICAST_GROUP_ID);
    bvlc6_address_set(
        &TD.BIP6_Addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 0,
        BIP6_MULTICAST_GROUP_ID);
    TD.Device_ID = 12345;
    bvlc6_vmac_address_set(&TD.BACnet_Address, TD.Device_ID);

    /* BACnet_IPv6_Multicast_Address is FF02::BAC0 */
    bvlc6_address_set(
        &IUT.BIP6_Broadcast_Addr, BIP6_MULTICAST_LINK_LOCAL, 0, 0, 0, 0, 0, 0,
        BIP6_MULTICAST_GROUP_ID);
    bvlc6_address_set(
        &IUT.BIP6_Addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 1,
        BIP6_MULTICAST_GROUP_ID);
    IUT.Device_ID = 54321;
    bvlc6_vmac_address_set(&IUT.BACnet_Address, IUT.Device_ID);
}

static void test_cleanup(void)
{
    bvlc6_cleanup();
}

/**
 * @brief Test 15.2.1.1 Initiate Original-Broadcast-NPDU
 */
static void test_Initiate_Original_Broadcast_NPDU(void)
{
    uint8_t pdu[MAX_MPDU] = { 0 };
    int npdu_len = 0;
    int apdu_len = 0;
    int pdu_len = 0;
    BACNET_ADDRESS dest = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    uint8_t test_pdu[MAX_MPDU] = { 0 };
    uint16_t test_pdu_len = 0;
    uint32_t test_vmac_src = 0;
    int function_len = 0;

    test_setup();
    /* MAKE(the IUT send a broadcast) */
    dest.net = BACNET_BROADCAST_NETWORK;
    npdu_encode_npdu_data(&npdu_data, false, MESSAGE_PRIORITY_NORMAL);
    npdu_len = npdu_encode_pdu(&pdu[0], &dest, &IUT.BACnet_Address, &npdu_data);
    apdu_len = iam_encode_apdu(
        &pdu[npdu_len], IUT.Device_ID, MAX_APDU, SEGMENTATION_NONE,
        BACNET_VENDOR_ID);
    pdu_len = npdu_len + apdu_len;
    bvlc6_send_pdu(&dest, &npdu_data, pdu, pdu_len);
    /* DA=Link Local Multicast Address */
    assert(!bvlc6_address_different(
        &TD.BIP6_Broadcast_Addr, &Test_Sent_Message_Dest));
    /* SA = IUT - done in port layer */
    /* Original-Broadcast-NPDU */
    assert(Test_Sent_Message_Type == BVLC6_ORIGINAL_BROADCAST_NPDU);
    if (Test_Sent_Message_Type == BVLC6_ORIGINAL_BROADCAST_NPDU) {
        function_len = bvlc6_decode_original_broadcast(
            Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length,
            &test_vmac_src, test_pdu, sizeof(test_pdu), &test_pdu_len);
        assert(function_len > 0);
        /* Source-Virtual-Address = IUT */
        assert(test_vmac_src == IUT.Device_ID);
        /* (any valid BACnet-Unconfirmed-Request-PDU,
            with any valid broadcast network options */
        assert(test_pdu_len == pdu_len);
    }
    test_cleanup();
}

/**
 * @brief Test 15.1.2 Execute Virtual-Address-Resolution
 */
static void test_Execute_Virtual_Address_Resolution(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;
    uint32_t test_vmac_src = 0;
    uint32_t test_vmac_dst = 0;
    uint32_t old_device_id = 0;
    int result = 0;
    int function_len = 0;
    unsigned int count = 0;
    int index = 0;
    bool status = false;

    test_setup();
    mtu_len = bvlc6_encode_virtual_address_resolution(
        &mtu[0], sizeof(mtu), TD.Device_ID);
    result = bvlc6_bbmd_disabled_handler(
        &TD.BIP6_Addr, &TD.BACnet_Address, &mtu[0], mtu_len);
    assert(result == 0);
    assert(bvlc6_get_function_code() == BVLC6_VIRTUAL_ADDRESS_RESOLUTION);
    assert(Test_Sent_Message_Type == BVLC6_VIRTUAL_ADDRESS_RESOLUTION_ACK);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);
    if (Test_Sent_Message_Type == BVLC6_VIRTUAL_ADDRESS_RESOLUTION_ACK) {
        function_len = bvlc6_decode_virtual_address_resolution_ack(
            Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length,
            &test_vmac_src, &test_vmac_dst);
        assert(function_len > 0);
        assert(test_vmac_src == IUT.Device_ID);
        assert(test_vmac_dst == TD.Device_ID);
    }
    /* change Device ID */
    old_device_id = TD.Device_ID;
    TD.Device_ID += 42;
    mtu_len = bvlc6_encode_virtual_address_resolution(
        &mtu[0], sizeof(mtu), TD.Device_ID);
    result = bvlc6_bbmd_disabled_handler(
        &TD.BIP6_Addr, &TD.BACnet_Address, &mtu[0], mtu_len);
    assert(result == 0);
    assert(bvlc6_get_function_code() == BVLC6_VIRTUAL_ADDRESS_RESOLUTION);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);
    assert(VMAC_Find_By_Key(old_device_id) == NULL);
    /* change IPv6 address */
    mtu_len = bvlc6_encode_virtual_address_resolution(
        &mtu[0], sizeof(mtu), TD.Device_ID);
    bvlc6_address_set(
        &TD.BIP6_Addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 42,
        BIP6_MULTICAST_GROUP_ID);
    result = bvlc6_bbmd_disabled_handler(
        &TD.BIP6_Addr, &TD.BACnet_Address, &mtu[0], mtu_len);
    assert(result == 0);
    assert(bvlc6_get_function_code() == BVLC6_VIRTUAL_ADDRESS_RESOLUTION);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);
    /* repeat with same device ID and address */
    /* change IPv6 address */
    mtu_len = bvlc6_encode_virtual_address_resolution(
        &mtu[0], sizeof(mtu), TD.Device_ID);
    result = bvlc6_bbmd_disabled_handler(
        &TD.BIP6_Addr, &TD.BACnet_Address, &mtu[0], mtu_len);
    assert(result == 0);
    assert(bvlc6_get_function_code() == BVLC6_VIRTUAL_ADDRESS_RESOLUTION);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);

    count = VMAC_Count();
    for (index = 0; index < count; index++) {
        status = VMAC_Entry_By_Index(index, &test_vmac_src, NULL);
        assert(status);
        assert(VMAC_Find_By_Key(test_vmac_src) != NULL);
    }

    test_cleanup();
}

static void test_BBMD_Header_BufferTooSmall(void)
{
    uint8_t pdu[4] = { 0 };
    int len = 0;

    len = bvlc6_encode_header(pdu, 3, BVLC6_RESULT, 9);
    assert(len == 0);
    len = bvlc6_encode_header(pdu, 2, BVLC6_RESULT, 9);
    assert(len == 0);
}

static void test_BBMD_Result(void)
{
    int result = 0;
    uint32_t vmac_src = 0x1234;
    uint16_t result_code[6] = {
        BVLC6_RESULT_SUCCESSFUL_COMPLETION,
        BVLC6_RESULT_ADDRESS_RESOLUTION_NAK,
        BVLC6_RESULT_VIRTUAL_ADDRESS_RESOLUTION_NAK,
        BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK,
        BVLC6_RESULT_DELETE_FOREIGN_DEVICE_NAK,
        BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK
    };
    uint16_t test_result_code = 0;
    uint8_t test_function_code = 0;
    BACNET_IP6_ADDRESS addr;
    BACNET_ADDRESS src;
    unsigned int i = 0;
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;

    bvlc6_address_set(
        &addr, BIP6_MULTICAST_LINK_LOCAL, 0, 0, 0, 0, 0, 0,
        BIP6_MULTICAST_GROUP_ID);
    addr.port = 0xBAC0U;
    bvlc6_vmac_address_set(&src, vmac_src);
    for (i = 0; i < 6; i++) {
        mtu_len =
            bvlc6_encode_result(&mtu[0], sizeof(mtu), vmac_src, result_code[i]);
        result = bvlc6_bbmd_disabled_handler(&addr, &src, &mtu[0], mtu_len);
        /* validate that the result is handled (0) */
        assert(result == 0);
        test_result_code = bvlc6_get_last_result();
        assert(test_result_code == result_code[i]);
        test_function_code = bvlc6_get_function_code();
        assert(test_function_code == BVLC6_RESULT);
    }
}

static void test_VMAC_Table_Bound_And_LRU(void)
{
    struct vmac_data vmac = { 0 };
    uint32_t i = 0;
    uint32_t id = 0;

    test_setup();
    vmac.mac_len = VMAC_MAC_MAX;
    for (i = 1; i <= VMAC_TABLE_SIZE_MAX; i++) {
        encode_unsigned32(&vmac.mac[0], i);
        assert(VMAC_Add(i, &vmac));
    }
    assert(VMAC_Count() == VMAC_TABLE_SIZE_MAX);

    /* Touch entry 1 so entry 2 becomes the least-recently-used entry */
    assert(VMAC_Find_By_Key(1) != NULL);

    /* Adding one more entry must evict entry 2 and keep table bounded */
    id = VMAC_TABLE_SIZE_MAX + 1;
    encode_unsigned32(&vmac.mac[0], id);
    assert(VMAC_Add(id, &vmac));
    assert(VMAC_Count() == VMAC_TABLE_SIZE_MAX);
    assert(VMAC_Find_By_Key(1) != NULL);
    assert(VMAC_Find_By_Key(2) == NULL);
    assert(VMAC_Find_By_Key(id) != NULL);

    test_cleanup();
}

static void test_VMAC_Ageing(void)
{
    struct vmac_data vmac = { 0 };

    test_setup();
    vmac.mac_len = VMAC_MAC_MAX;
    encode_unsigned32(&vmac.mac[0], 100);
    assert(VMAC_Add(100, &vmac));
    encode_unsigned32(&vmac.mac[0], 200);
    assert(VMAC_Add(200, &vmac));
    assert(VMAC_Count() == 2);

    /* Advance half the TTL: both entries remain */
    bvlc6_maintenance_timer(VMAC_TTL_SECONDS / 2);
    assert(VMAC_Count() == 2);

    /* Touch entry 100 to refresh its TTL */
    assert(VMAC_Find_By_Key(100) != NULL);

    /* Advance remaining TTL: entry 200 expires, entry 100 survives */
    bvlc6_maintenance_timer((VMAC_TTL_SECONDS - (VMAC_TTL_SECONDS / 2)) + 1);
    assert(VMAC_Count() == 1);
    assert(VMAC_Find_By_Key(200) == NULL);
    assert(VMAC_Find_By_Key(100) != NULL);

    /* Advance full TTL: entry 100 expires */
    bvlc6_maintenance_timer(VMAC_TTL_SECONDS);
    assert(VMAC_Count() == 0);

    test_cleanup();
}

static void test_Forwarded_NPDU_Flood_Bounded(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint8_t npdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    uint16_t mtu_len = 0;
    BACNET_IP6_ADDRESS fwd_addr = { 0 };
    BACNET_ADDRESS src = { 0 };
    uint32_t i = 0;
    const uint32_t total = VMAC_TABLE_SIZE_MAX * 4;
    int offset = 0;

    test_setup();
    for (i = 1; i <= total; i++) {
        bvlc6_address_set(
            &fwd_addr, 0xFD00, 0, 0, 0, 0, 0, (uint16_t)(i >> 16),
            (uint16_t)(i & 0xFFFFU));
        fwd_addr.port = 0xBAC0U;
        mtu_len = bvlc6_encode_forwarded_npdu(
            mtu, sizeof(mtu), i, &fwd_addr, npdu, sizeof(npdu));
        assert(mtu_len > 0);
        offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
        assert(offset > 0);
        assert(VMAC_Count() <= VMAC_TABLE_SIZE_MAX);
    }
    assert(VMAC_Count() == VMAC_TABLE_SIZE_MAX);
    assert(VMAC_Find_By_Key(1) == NULL);
    assert(VMAC_Find_By_Key(total) != NULL);

    test_cleanup();
}

static void test_Forwarded_NPDU_Foreign_Device_Filter(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint8_t npdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    uint16_t mtu_len = 0;
    BACNET_IP6_ADDRESS bbmd_addr = { 0 };
    BACNET_IP6_ADDRESS rogue_addr = { 0 };
    BACNET_IP6_ADDRESS fwd_addr = { 0 };
    BACNET_ADDRESS src = { 0 };
    int offset = 0;

    test_setup();
    bvlc6_address_set(
        &bbmd_addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 0x0010, 0x0001);
    bbmd_addr.port = 0xBAC0U;
    bvlc6_address_set(
        &rogue_addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 0x0099, 0x0099);
    rogue_addr.port = 0xBAC0U;
    bvlc6_address_set(&fwd_addr, 0xFD00, 0, 0, 0, 0, 0, 0, 0x0042);
    fwd_addr.port = 0xBAC0U;

    /* Register as a foreign device with bbmd_addr */
    bvlc6_register_with_bbmd(&bbmd_addr, 60);

    mtu_len = bvlc6_encode_forwarded_npdu(
        mtu, sizeof(mtu), 4242, &fwd_addr, npdu, sizeof(npdu));
    assert(mtu_len > 0);

    /* Forwarded-NPDU from a non-BBMD host must be ignored */
    offset = bvlc6_bbmd_disabled_handler(&rogue_addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(VMAC_Find_By_Key(4242) == NULL);

    /* Forwarded-NPDU from our registered BBMD must be accepted */
    offset = bvlc6_bbmd_disabled_handler(&bbmd_addr, &src, mtu, mtu_len);
    assert(offset > 0);
    assert(VMAC_Find_By_Key(4242) != NULL);

    test_cleanup();
}

/**
 * 135-2024 §5.4 ConfirmedBroadcastReceived.
 * A non-BBMD discards a confirmed request in a Forwarded-NPDU.
 * The BBMD still forwards that request.
 */
static void test_Forwarded_NPDU_Confirmed_Discard(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    /* Local confirmed request. No DNET. */
    uint8_t confirmed_npdu[4] = { 0x01, 0x04, 0x00, 0x0C };
    uint8_t unconfirmed_npdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    uint16_t mtu_len = 0;
    BACNET_IP6_ADDRESS fwd_addr = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt = NULL;
    int offset = 0;
    unsigned sent_before = 0;

    test_setup();
    bvlc6_address_set(&fwd_addr, 0xFD00, 0, 0, 0, 0, 0, 0, 0x0042);
    fwd_addr.port = 0xBAC0U;
    mtu_len = bvlc6_encode_forwarded_npdu(
        mtu, sizeof(mtu), 4242, &fwd_addr, confirmed_npdu,
        sizeof(confirmed_npdu));
    assert(mtu_len > 0);
    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(VMAC_Find_By_Key(4242) != NULL);

    mtu_len = bvlc6_encode_forwarded_npdu(
        mtu, sizeof(mtu), 4243, &fwd_addr, unconfirmed_npdu,
        sizeof(unconfirmed_npdu));
    assert(mtu_len > 0);
    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset > 0);
    assert(VMAC_Find_By_Key(4243) != NULL);

    test_setup();
    TD.BIP6_Addr.port = 0xBAC0U;
    bvlc6_register_with_bbmd(&TD.BIP6_Addr, 60);
    mtu_len = bvlc6_encode_forwarded_npdu(
        mtu, sizeof(mtu), 4242, &fwd_addr, confirmed_npdu,
        sizeof(confirmed_npdu));
    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(VMAC_Find_By_Key(4242) != NULL);

    test_setup();
    bdt = bvlc6_bdt_list();
    assert(bdt);
    bdt->valid = true;
    bvlc6_address_copy(&bdt->bip6_address, &TD.BIP6_Addr);
    mtu_len = bvlc6_encode_original_broadcast(
        mtu, sizeof(mtu), TD.Device_ID, confirmed_npdu, sizeof(confirmed_npdu));
    assert(mtu_len > 0);
    sent_before = Test_Sent_Count;
    offset = bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count > sent_before);
    assert(Test_Sent_Message_Type == BVLC6_FORWARDED_NPDU);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);

    test_cleanup();
}

static void test_VMAC_Cache_Miss_Address_Resolution(void)
{
    uint8_t pdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint8_t test_pdu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;
    uint16_t test_pdu_len = 0;
    BACNET_NPDU_DATA npdu_data = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_IP6_ADDRESS bbmd_addr = { 0 };
    uint32_t test_vmac_src = 0;
    uint32_t test_vmac_dst = 0;
    int function_len = 0;
    int offset = 0;

    test_setup();
    TD.BIP6_Addr.port = 0xBAC0U;

    /* Unicast send when TD VMAC is absent triggers Address-Resolution */
    bvlc6_send_pdu(&TD.BACnet_Address, &npdu_data, pdu, sizeof(pdu));
    assert(Test_Sent_Count == 1);
    assert(Test_Sent_Message_Type == BVLC6_ADDRESS_RESOLUTION);
    assert(!bvlc6_address_different(
        &IUT.BIP6_Broadcast_Addr, &Test_Sent_Message_Dest));
    function_len = bvlc6_decode_address_resolution(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length,
        &test_vmac_src, &test_vmac_dst);
    assert(function_len > 0);
    assert(test_vmac_src == IUT.Device_ID);
    assert(test_vmac_dst == TD.Device_ID);

    /* Address-Resolution-ACK relearns VMAC and flushes the queued unicast */
    mtu_len = bvlc6_encode_address_resolution_ack(
        mtu, sizeof(mtu), TD.Device_ID, IUT.Device_ID);
    assert(mtu_len > 0);
    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);
    assert(Test_Sent_Count == 2);
    assert(Test_Sent_Message_Type == BVLC6_ORIGINAL_UNICAST_NPDU);
    assert(!bvlc6_address_different(&TD.BIP6_Addr, &Test_Sent_Message_Dest));
    function_len = bvlc6_decode_original_unicast(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length,
        &test_vmac_src, &test_vmac_dst, test_pdu, sizeof(test_pdu),
        &test_pdu_len);
    assert(function_len > 0);
    assert(test_vmac_src == IUT.Device_ID);
    assert(test_vmac_dst == TD.Device_ID);
    assert(test_pdu_len == sizeof(pdu));
    assert(memcmp(test_pdu, pdu, sizeof(pdu)) == 0);

    /* Expire VMAC entry and verify pending PDU ages out if unacknowledged */
    bvlc6_maintenance_timer(VMAC_TTL_SECONDS);
    assert(VMAC_Find_By_Key(TD.Device_ID) == NULL);
    Test_Sent_Count = 0;
    bvlc6_send_pdu(&TD.BACnet_Address, &npdu_data, pdu, sizeof(pdu));
    assert(Test_Sent_Count == 1);
    assert(Test_Sent_Message_Type == BVLC6_ADDRESS_RESOLUTION);
    bvlc6_maintenance_timer(10);
    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);
    /* Expired pending PDU must not be transmitted on late ACK */
    assert(Test_Sent_Count == 1);

    /* Foreign device sends Address-Resolution unicast to Remote_BBMD */
    bvlc6_maintenance_timer(VMAC_TTL_SECONDS);
    bvlc6_address_set(
        &bbmd_addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0, 0, 0x0010, 0x0001);
    bbmd_addr.port = 0xBAC0U;
    bvlc6_register_with_bbmd(&bbmd_addr, 60);
    Test_Sent_Count = 0;
    bvlc6_send_pdu(&TD.BACnet_Address, &npdu_data, pdu, sizeof(pdu));
    assert(Test_Sent_Count == 1);
    assert(Test_Sent_Message_Type == BVLC6_ADDRESS_RESOLUTION);
    assert(!bvlc6_address_different(&bbmd_addr, &Test_Sent_Message_Dest));

    test_cleanup();
}

static void test_BVLC6_Address_To_ASCII(void)
{
    BACNET_IP6_ADDRESS addr = { 0 };
    char buf[64] = { 0 };
    const char *full_expected = "2001:dbb:ac10:fe01:1:2:3:4";
    const char *compressed_expected = "fe80::1";
    size_t expected_len = 0;
    size_t size = 0;
    size_t i = 0;
    int status = 0;

    bvlc6_address_set(
        &addr, 0x2001, 0x0DBB, 0xAC10, 0xFE01, 0x0001, 0x0002, 0x0003, 0x0004);

    /* Null argument guards */
    status = bvlc6_address_to_ascii(NULL, buf, sizeof(buf));
    assert(status == 0);
    status = bvlc6_address_to_ascii(&addr, NULL, sizeof(buf));
    assert(status == 0);

    /* Zero-size buffer must not write any bytes */
    memset(buf, 0x5A, sizeof(buf));
    status = bvlc6_address_to_ascii(&addr, buf, 0);
    assert(status != 0);
    for (i = 0; i < sizeof(buf); i++) {
        assert(buf[i] == 0x5A);
    }

    /* Full-size buffer formats the complete address */
    memset(buf, 0x5A, sizeof(buf));
    status = bvlc6_address_to_ascii(&addr, buf, sizeof(buf));
    assert(status != 0);
    assert(strcmp(buf, full_expected) == 0);

    /* Short buffers truncate cleanly without writing past buf[size - 1] */
    expected_len = strlen(full_expected);
    for (size = 1; size <= (expected_len + 1); size++) {
        memset(buf, 0x5A, sizeof(buf));
        status = bvlc6_address_to_ascii(&addr, buf, size);
        assert(status != 0);
        assert(buf[size - 1] == '\0');
        assert(strncmp(buf, full_expected, size - 1) == 0);
        for (i = size; i < sizeof(buf); i++) {
            assert(buf[i] == 0x5A);
        }
    }

    /* Zero-compressed address with full and short buffers */
    bvlc6_address_set(&addr, 0xFE80, 0, 0, 0, 0, 0, 0, 0x0001);
    expected_len = strlen(compressed_expected);
    for (size = 1; size <= (expected_len + 1); size++) {
        memset(buf, 0x5A, sizeof(buf));
        status = bvlc6_address_to_ascii(&addr, buf, size);
        assert(status != 0);
        assert(buf[size - 1] == '\0');
        assert(strncmp(buf, compressed_expected, size - 1) == 0);
        for (i = size; i < sizeof(buf); i++) {
            assert(buf[i] == 0x5A);
        }
    }
}

/**
 * 135-2024 §U.4.4, §U.4.5.3, §U.4.5.4, §U.4.5.5, §U.5.
 * BBMD registration, deletion, and Forwarded-NPDU source address.
 */
static void test_BBMD_Enabled_Foreign_Device_And_Forward(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;
    uint16_t result_code = 0;
    uint32_t vmac_src = 0;
    uint16_t npdu_len = 0;
    int function_len = 0;
    int offset = 0;
    BACNET_ADDRESS src = { 0 };
    BACNET_IP6_ADDRESS orig_addr = { 0 };
    BACNET_IP6_ADDRESS decoded_addr = { 0 };
    BACNET_IP6_FOREIGN_DEVICE_TABLE_ENTRY *fdt = NULL;
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt = NULL;
    uint8_t npdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    unsigned sent_before = 0;

    test_setup();
    bvlc6_bbmd_accept_fd_registrations_set(true);
    mtu_len = bvlc6_encode_register_foreign_device(
        mtu, sizeof(mtu), TD.Device_ID, 60);
    offset = bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Message_Type == BVLC6_RESULT);
    function_len = bvlc6_decode_result(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &result_code);
    assert(function_len > 0);
    assert(result_code == BVLC6_RESULT_SUCCESSFUL_COMPLETION);
    fdt = bvlc6_fdt_list();
    assert(fdt);
    assert(fdt->valid);
    assert(fdt->ttl_seconds == 60);
    assert(fdt->ttl_seconds_remaining == 90);
    assert(!bvlc6_address_different(&fdt->bip6_address, &TD.BIP6_Addr));

    bvlc6_maintenance_timer(90);
    assert(!fdt->valid);

    mtu_len = bvlc6_encode_register_foreign_device(
        mtu, sizeof(mtu), TD.Device_ID, 60);
    bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(fdt->valid);
    mtu_len = bvlc6_encode_delete_foreign_device(
        mtu, sizeof(mtu), IUT.Device_ID, &TD.BIP6_Addr);
    bvlc6_bbmd_enabled_handler(&IUT.BIP6_Addr, &src, mtu, mtu_len);
    function_len = bvlc6_decode_result(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &result_code);
    assert(function_len > 0);
    assert(result_code == BVLC6_RESULT_SUCCESSFUL_COMPLETION);
    assert(!fdt->valid);

    sent_before = Test_Sent_Count;
    mtu_len = bvlc6_encode_distribute_broadcast_to_network(
        mtu, sizeof(mtu), TD.Device_ID, npdu, sizeof(npdu));
    offset = bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count > sent_before);
    assert(Test_Sent_Message_Type == BVLC6_RESULT);
    function_len = bvlc6_decode_result(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &result_code);
    assert(function_len > 0);
    assert(result_code == BVLC6_RESULT_DISTRIBUTE_BROADCAST_TO_NETWORK_NAK);

    bvlc6_bbmd_accept_fd_registrations_set(false);
    mtu_len = bvlc6_encode_register_foreign_device(
        mtu, sizeof(mtu), TD.Device_ID, 60);
    bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    function_len = bvlc6_decode_result(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &result_code);
    assert(function_len > 0);
    assert(result_code == BVLC6_RESULT_REGISTER_FOREIGN_DEVICE_NAK);
    assert(!fdt->valid);

    test_setup();
    bdt = bvlc6_bdt_list();
    assert(bdt);
    bdt->valid = true;
    bvlc6_address_copy(&bdt->bip6_address, &TD.BIP6_Addr);
    bvlc6_address_set(&orig_addr, 0x2001, 0x0DBB, 0, 0, 0, 0, 0, 0x0099);
    orig_addr.port = 0xBAC0;
    mtu_len = bvlc6_encode_forwarded_npdu(
        mtu, sizeof(mtu), TD.Device_ID, &orig_addr, npdu, sizeof(npdu));
    offset = bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset > 0);
    assert(Test_Sent_Message_Type == BVLC6_FORWARDED_NPDU);
    assert(!bvlc6_address_different(
        &Test_Sent_Message_Dest, &IUT.BIP6_Broadcast_Addr));
    function_len = bvlc6_decode_forwarded_npdu(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &decoded_addr, NULL, 0, &npdu_len);
    assert(function_len > 0);
    assert(vmac_src == TD.Device_ID);
    assert(!bvlc6_address_different(&decoded_addr, &orig_addr));

    sent_before = Test_Sent_Count;
    mtu_len = bvlc6_encode_forwarded_address_resolution(
        mtu, sizeof(mtu), TD.Device_ID, 1, &orig_addr);
    offset = bvlc6_bbmd_enabled_handler(&orig_addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == sent_before);
}

/**
 * 135-2024 §U.4.4 and §U.5.
 * A looped-back Original-Broadcast is forwarded, and a non-BBMD answers
 * Forwarded-Address-Resolution only when it is the target.
 */
static void test_BBMD_Own_Broadcast_And_Client_Resolution(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_dst = 0;
    uint16_t npdu_len = 0;
    int function_len = 0;
    int offset = 0;
    BACNET_ADDRESS src = { 0 };
    BACNET_IP6_ADDRESS fwd_addr = { 0 };
    BACNET_IP6_ADDRESS decoded_addr = { 0 };
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt = NULL;
    uint8_t npdu[4] = { 0x01, 0x00, 0x10, 0x08 };
    unsigned sent_before = 0;

    test_setup();
    bdt = bvlc6_bdt_list();
    assert(bdt);
    bdt->valid = true;
    bvlc6_address_copy(&bdt->bip6_address, &TD.BIP6_Addr);
    mtu_len = bvlc6_encode_original_broadcast(
        mtu, sizeof(mtu), IUT.Device_ID, npdu, sizeof(npdu));
    assert(mtu_len > 0);
    sent_before = Test_Sent_Count;
    offset = bvlc6_bbmd_enabled_handler(&IUT.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == (sent_before + 1));
    assert(Test_Sent_Message_Type == BVLC6_FORWARDED_NPDU);
    assert(!bvlc6_address_different(&Test_Sent_Message_Dest, &TD.BIP6_Addr));
    function_len = bvlc6_decode_forwarded_npdu(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &decoded_addr, NULL, 0, &npdu_len);
    assert(function_len > 0);
    assert(vmac_src == IUT.Device_ID);
    assert(!bvlc6_address_different(&decoded_addr, &IUT.BIP6_Addr));
    assert(VMAC_Find_By_Key(IUT.Device_ID) == NULL);

    mtu_len = bvlc6_encode_original_broadcast(
        mtu, sizeof(mtu), TD.Device_ID, npdu, sizeof(npdu));
    offset = bvlc6_bbmd_enabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset > 0);
    assert(Test_Sent_Message_Type == BVLC6_FORWARDED_NPDU);
    assert(VMAC_Find_By_Key(TD.Device_ID) != NULL);

    test_setup();
    bvlc6_address_set(&fwd_addr, 0x2001, 0x0DBB, 0, 0, 0, 0, 0, 0x0010);
    fwd_addr.port = 0xBAC0;
    TD.BIP6_Addr.port = 0xBAC0;
    mtu_len = bvlc6_encode_forwarded_address_resolution(
        mtu, sizeof(mtu), TD.Device_ID, IUT.Device_ID, &TD.BIP6_Addr);
    assert(mtu_len > 0);
    sent_before = Test_Sent_Count;
    offset = bvlc6_bbmd_disabled_handler(&fwd_addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == (sent_before + 1));
    assert(Test_Sent_Message_Type == BVLC6_ADDRESS_RESOLUTION_ACK);
    assert(!bvlc6_address_different(&Test_Sent_Message_Dest, &TD.BIP6_Addr));
    function_len = bvlc6_decode_address_resolution_ack(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &vmac_dst);
    assert(function_len > 0);
    assert(vmac_src == IUT.Device_ID);
    assert(vmac_dst == TD.Device_ID);

    sent_before = Test_Sent_Count;
    mtu_len = bvlc6_encode_forwarded_address_resolution(
        mtu, sizeof(mtu), TD.Device_ID, 1, &TD.BIP6_Addr);
    offset = bvlc6_bbmd_disabled_handler(&fwd_addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == sent_before);
    assert(Test_Sent_Message_Type != BVLC6_RESULT);
}

/**
 * 135-2024 §U.4.4 and §U.2.5.
 * Forward this node's Address-Resolution, and accept Forwarded-Address-
 * Resolution on a foreign device only from its registered BBMD.
 */
static void test_BBMD_Self_Address_Resolution_And_FD_Source(void)
{
    uint8_t mtu[MAX_MPDU] = { 0 };
    uint16_t mtu_len = 0;
    uint32_t vmac_src = 0;
    uint32_t vmac_target = 0;
    uint32_t vmac_dst = 0;
    int function_len = 0;
    int offset = 0;
    BACNET_ADDRESS src = { 0 };
    BACNET_IP6_ADDRESS fwd_addr = { 0 };
    BACNET_IP6_ADDRESS decoded_addr = { 0 };
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY *bdt = NULL;
    unsigned sent_before = 0;

    test_setup();
    bdt = bvlc6_bdt_list();
    assert(bdt);
    bdt->valid = true;
    bvlc6_address_copy(&bdt->bip6_address, &TD.BIP6_Addr);
    mtu_len = bvlc6_encode_address_resolution(
        mtu, sizeof(mtu), IUT.Device_ID, TD.Device_ID);
    assert(mtu_len > 0);
    sent_before = Test_Sent_Count;
    offset = bvlc6_bbmd_enabled_handler(&IUT.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == (sent_before + 1));
    assert(Test_Sent_Message_Type == BVLC6_FORWARDED_ADDRESS_RESOLUTION);
    assert(!bvlc6_address_different(&Test_Sent_Message_Dest, &TD.BIP6_Addr));
    function_len = bvlc6_decode_forwarded_address_resolution(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &vmac_target, &decoded_addr);
    assert(function_len > 0);
    assert(vmac_src == IUT.Device_ID);
    assert(vmac_target == TD.Device_ID);
    assert(!bvlc6_address_different(&decoded_addr, &IUT.BIP6_Addr));
    assert(VMAC_Find_By_Key(IUT.Device_ID) == NULL);

    sent_before = Test_Sent_Count;
    mtu_len = bvlc6_encode_address_resolution(
        mtu, sizeof(mtu), IUT.Device_ID, IUT.Device_ID);
    offset = bvlc6_bbmd_enabled_handler(&IUT.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == sent_before);

    test_setup();
    TD.BIP6_Addr.port = 0xBAC0;
    bvlc6_register_with_bbmd(&TD.BIP6_Addr, 60);
    bvlc6_address_set(&fwd_addr, 0x2001, 0x0DBB, 0, 0, 0, 0, 0, 0x0010);
    fwd_addr.port = 0xBAC0;
    mtu_len = bvlc6_encode_forwarded_address_resolution(
        mtu, sizeof(mtu), TD.Device_ID, IUT.Device_ID, &TD.BIP6_Addr);
    assert(mtu_len > 0);
    sent_before = Test_Sent_Count;
    offset = bvlc6_bbmd_disabled_handler(&fwd_addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == sent_before);
    assert(VMAC_Find_By_Key(TD.Device_ID) == NULL);

    offset = bvlc6_bbmd_disabled_handler(&TD.BIP6_Addr, &src, mtu, mtu_len);
    assert(offset == 0);
    assert(Test_Sent_Count == (sent_before + 1));
    assert(Test_Sent_Message_Type == BVLC6_ADDRESS_RESOLUTION_ACK);
    assert(!bvlc6_address_different(&Test_Sent_Message_Dest, &TD.BIP6_Addr));
    function_len = bvlc6_decode_address_resolution_ack(
        Test_Sent_Message_Buffer, Test_Sent_Message_Buffer_Length, &vmac_src,
        &vmac_dst);
    assert(function_len > 0);
    assert(vmac_src == IUT.Device_ID);
    assert(vmac_dst == TD.Device_ID);
}

int main(void)
{
    test_BBMD_Header_BufferTooSmall();
    test_BBMD_Result();
    test_Execute_Virtual_Address_Resolution();
    test_Initiate_Original_Broadcast_NPDU();
    test_VMAC_Table_Bound_And_LRU();
    test_VMAC_Ageing();
    test_Forwarded_NPDU_Flood_Bounded();
    test_Forwarded_NPDU_Foreign_Device_Filter();
    test_Forwarded_NPDU_Confirmed_Discard();
    test_VMAC_Cache_Miss_Address_Resolution();
    test_BVLC6_Address_To_ASCII();
    test_BBMD_Enabled_Foreign_Device_And_Forward();
    test_BBMD_Own_Broadcast_And_Client_Resolution();
    test_BBMD_Self_Address_Resolution_And_FD_Source();

    VMAC_Cleanup();

    return 0;
}
