/**
 * @file
 * @brief Unit test for object
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date February 2024
 *
 * @copyright SPDX-License-Identifier: MIT
 */
#include <string.h>
#include <zephyr/ztest.h>
#include <bacnet/readrange.h>
#include <bacnet/basic/object/netport.h>
#include <bacnet/basic/object/sc_netport.h>
#include <bacnet/basic/object/bacfile.h>
#include <bacnet/basic/sys/filename.h>
#include <bacnet/datalink/bsc/bsc-datalink.h>
#include <bacnet/datalink/bsc/bsc-util.h>
#include <bacfile-init.h>
#include <property_test.h>
#ifndef BACDL_BSC
#define BACDL_BSC
#endif
/**
 * @addtogroup bacnet_tests
 * @{
 */

/**
 * @brief Test writable PROP_OBJECT_NAME and PROP_DESCRIPTION.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_name_description_write)
#else
static void test_network_port_name_description_write(void)
#endif
{
    uint32_t object_instance = 123;
    bool status = false;
    int len = 0;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_CHARACTER_STRING cstring = { 0 };
    BACNET_CHARACTER_STRING object_name = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    const char *test_name = "NETWORK-PORT-NAME-WP";
    const char *test_description = "Network port description written via WP";

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);

    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    status = characterstring_init_ansi(&cstring, test_name);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_OBJECT_NAME;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, NULL);

    status = Network_Port_Object_Name(object_instance, &object_name);
    zassert_true(status, NULL);
    status = characterstring_ansi_same(&object_name, test_name);
    zassert_true(status, NULL);

    rp_data.object_type = OBJECT_NETWORK_PORT;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_OBJECT_NAME;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = Network_Port_Read_Property(&rp_data);
    zassert_true(len > 0, NULL);
    len = bacapp_decode_application_data(apdu, len, &value);
    zassert_true(len > 0, NULL);
    zassert_equal(value.tag, BACNET_APPLICATION_TAG_CHARACTER_STRING, NULL);
    status = characterstring_ansi_same(&value.type.Character_String, test_name);
    zassert_true(status, NULL);

    status = characterstring_init_ansi(&cstring, test_description);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, NULL);
    zassert_not_null(Network_Port_Description(object_instance), NULL);
    zassert_equal(
        strcmp(Network_Port_Description(object_instance), test_description), 0,
        NULL);

    status = characterstring_init_ansi(&cstring, "bad\nname");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_OBJECT_NAME;
    wp_data.error_class = ERROR_CLASS_OBJECT;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    zassert_false(Network_Port_Write_Property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_true(Network_Port_Object_Name(object_instance, &object_name), NULL);
    zassert_true(characterstring_ansi_same(&object_name, test_name), NULL);

    status = characterstring_init_ansi(
        &cstring,
        "bad\xC2\x80"
        "desc");
    zassert_true(status, NULL);
    wp_data.object_property = PROP_DESCRIPTION;
    wp_data.error_class = ERROR_CLASS_OBJECT;
    wp_data.error_code = ERROR_CODE_SUCCESS;
    wp_data.application_data_len =
        encode_application_character_string(wp_data.application_data, &cstring);
    zassert_false(Network_Port_Write_Property(&wp_data), NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
    zassert_equal(
        strcmp(Network_Port_Description(object_instance), test_description), 0,
        NULL);

    status = Network_Port_Description_Set(object_instance, NULL);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(Network_Port_Description(object_instance), ""), 0, NULL);

    status = Network_Port_Name_Set(object_instance, NULL);
    zassert_true(status, NULL);
    status = Network_Port_Object_Name(object_instance, &object_name);
    zassert_true(status, NULL);
    zassert_true(characterstring_length(&object_name) > 0, NULL);
    zassert_true(strstr(object_name.value, "NETWORK-PORT-"), NULL);

    Network_Port_Cleanup();
}

/**
 * @brief Write an unsigned value to a property of a Network Port object
 * @param wp_data - WriteProperty data with the object identified
 * @param property - property to write
 * @param value - value to write
 * @return true if the write is accepted
 */
static bool network_port_write_unsigned(
    BACNET_WRITE_PROPERTY_DATA *wp_data,
    BACNET_PROPERTY_ID property,
    BACNET_UNSIGNED_INTEGER value)
{
    wp_data->object_property = property;
    wp_data->error_class = ERROR_CLASS_DEVICE;
    wp_data->error_code = ERROR_CODE_SUCCESS;
    wp_data->application_data_len =
        encode_application_unsigned(wp_data->application_data, value);

    return Network_Port_Write_Property(wp_data);
}

/**
 * @brief Test that WriteProperty of the MS/TP Max_Info_Frames and
 *  Max_Master properties accepts the valid range of values and rejects
 *  the other values with an error.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_mstp_write_range)
#else
static void test_network_port_mstp_write_range(void)
#endif
{
    uint32_t object_instance = 123;
    bool status = false;
    unsigned i = 0;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_good[] = { 1, 2, 255 };
    const BACNET_UNSIGNED_INTEGER max_info_frames_bad[] = { 0, 256, 65536 };
    const BACNET_UNSIGNED_INTEGER max_master_good[] = { 0, 1, 127 };
    const BACNET_UNSIGNED_INTEGER max_master_bad[] = { 128, 255, 256, 65536 };

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_MSTP);
    zassert_true(status, NULL);
    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    /* Max_Info_Frames: 1..255 */
    for (i = 0; i < ARRAY_SIZE(max_info_frames_good); i++) {
        status = network_port_write_unsigned(
            &wp_data, PROP_MAX_INFO_FRAMES, max_info_frames_good[i]);
        zassert_true(status, NULL);
        zassert_equal(
            Network_Port_MSTP_Max_Info_Frames(object_instance),
            max_info_frames_good[i], NULL);
    }
    status = Network_Port_MSTP_Max_Info_Frames_Set(object_instance, 5);
    zassert_true(status, NULL);
    for (i = 0; i < ARRAY_SIZE(max_info_frames_bad); i++) {
        status = network_port_write_unsigned(
            &wp_data, PROP_MAX_INFO_FRAMES, max_info_frames_bad[i]);
        zassert_false(status, NULL);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(
            Network_Port_MSTP_Max_Info_Frames(object_instance), 5, NULL);
    }
    status = Network_Port_MSTP_Max_Info_Frames_Set(object_instance, 0);
    zassert_false(status, NULL);
    zassert_equal(Network_Port_MSTP_Max_Info_Frames(object_instance), 5, NULL);

    /* Max_Master: 0..127 */
    for (i = 0; i < ARRAY_SIZE(max_master_good); i++) {
        status = network_port_write_unsigned(
            &wp_data, PROP_MAX_MASTER, max_master_good[i]);
        zassert_true(status, NULL);
        zassert_equal(
            Network_Port_MSTP_Max_Master(object_instance), max_master_good[i],
            NULL);
    }
    status = Network_Port_MSTP_Max_Master_Set(object_instance, 63);
    zassert_true(status, NULL);
    for (i = 0; i < ARRAY_SIZE(max_master_bad); i++) {
        status = network_port_write_unsigned(
            &wp_data, PROP_MAX_MASTER, max_master_bad[i]);
        zassert_false(status, NULL);
        zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
        zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);
        zassert_equal(Network_Port_MSTP_Max_Master(object_instance), 63, NULL);
    }

    Network_Port_Cleanup();
}

/**
 * @brief Test WriteProperty of FD_BBMD_ADDRESS using the host choice NONE.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_fd_bbmd_address_write_none)
#else
static void test_network_port_fd_bbmd_address_write_none(void)
#endif
{
    uint32_t object_instance = 1234;
    bool status = false;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_APPLICATION_DATA_VALUE value = { 0 };
    BACNET_HOST_N_PORT host_n_port = { 0 };
    const uint8_t ipv6_address[IP6_ADDRESS_MAX] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    };
    const uint16_t port = 47808;

    for (unsigned i = 0; i < 2; i++) {
        const uint32_t network_type = (i == 0) ? PORT_TYPE_BIP : PORT_TYPE_BIP6;

        Network_Port_Init();
        status = Network_Port_Object_Instance_Number_Set(0, object_instance);
        zassert_true(status, NULL);
        status = Network_Port_Type_Set(object_instance, network_type);
        zassert_true(status, NULL);

        if (network_type == PORT_TYPE_BIP) {
            status = Network_Port_BIP_Mode_Set(
                object_instance, BACNET_IP_MODE_FOREIGN);
            zassert_true(status, NULL);
            status = Network_Port_Remote_BBMD_IP_Address_Set(
                object_instance, 1, 2, 3, 4);
            zassert_true(status, NULL);
            status =
                Network_Port_Remote_BBMD_BIP_Port_Set(object_instance, port);
            zassert_true(status, NULL);
        } else {
            status = Network_Port_BIP6_Mode_Set(
                object_instance, BACNET_IP_MODE_FOREIGN);
            zassert_true(status, NULL);
            status = Network_Port_Remote_BBMD_IP6_Address_Set(
                object_instance, ipv6_address);
            zassert_true(status, NULL);
            status =
                Network_Port_Remote_BBMD_BIP6_Port_Set(object_instance, port);
            zassert_true(status, NULL);
        }

        wp_data.object_type = OBJECT_NETWORK_PORT;
        wp_data.object_instance = object_instance;
        wp_data.array_index = BACNET_ARRAY_ALL;
        wp_data.priority = BACNET_NO_PRIORITY;
        wp_data.object_property = PROP_FD_BBMD_ADDRESS;
        value.tag = BACNET_APPLICATION_TAG_HOST_N_PORT;
        value.type.Host_Address.host_ip_address = false;
        value.type.Host_Address.host_name = false;
        value.type.Host_Address.port = port;
        wp_data.application_data_len =
            bacapp_encode_application_data(wp_data.application_data, &value);
        zassert_true(wp_data.application_data_len > 0, NULL);

        status = Network_Port_Write_Property(&wp_data);
        zassert_true(status, NULL);

        status =
            Network_Port_Remote_BBMD_Address(object_instance, &host_n_port);
        zassert_true(status, NULL);
        zassert_false(host_n_port.host_ip_address, NULL);
        zassert_false(host_n_port.host_name, NULL);
        zassert_equal(host_n_port.port, port, NULL);

        Network_Port_Cleanup();
    }
}

/**
 * @brief Test WriteProperty of FD_BBMD_ADDRESS with a port above UINT16_MAX.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_fd_bbmd_address_write_port_range)
#else
static void test_network_port_fd_bbmd_address_write_port_range(void)
#endif
{
    uint32_t object_instance = 1234;
    bool status = false;
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    /* host [0] none, port [1] = 70000 */
    const uint8_t apdu[] = { 0x0E, 0x08, 0x0F, 0x1B, 0x01, 0x11, 0x70 };

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BIP);
    zassert_true(status, NULL);
    status = Network_Port_BIP_Mode_Set(object_instance, BACNET_IP_MODE_FOREIGN);
    zassert_true(status, NULL);

    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.object_property = PROP_FD_BBMD_ADDRESS;
    memcpy(wp_data.application_data, apdu, sizeof(apdu));
    wp_data.application_data_len = sizeof(apdu);
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    Network_Port_Cleanup();
}

/**
 * @brief Test
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port)
#else
static void test_network_port(void)
#endif
{
    unsigned port = 0;
    bool status = false;
    unsigned count = 0;
    uint8_t address[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    };
    uint8_t test_address[16] = { 0 };
    uint8_t mac_len;
    uint8_t max_master, max_info_frames;
    uint8_t ip_prefix;
    uint32_t object_instance = 1234, test_object_instance = 0;
    unsigned object_index = 0, test_object_index = 0;
    BACNET_HOST_N_PORT host_n_port, test_host_n_port = { 0 };
    BACNET_OCTET_STRING ip_address;
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt[2] = {
        { .valid = true,
          .dest_address = { .address = { 1, 2, 3, 4 }, .port = 47808 },
          .broadcast_mask = { .address = { 255, 255, 255, 255 } } },
        { .valid = true,
          .dest_address = { .address = { 5, 6, 7, 8 }, .port = 47808 },
          .broadcast_mask = { .address = { 255, 255, 255, 0 } } }
    };
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY *test_bdt;
    BACNET_IP_FOREIGN_DEVICE_TABLE_ENTRY fdt[2] = {
        { .valid = true,
          .dest_address = { .address = { 1, 2, 3, 4 }, .port = 47808 },
          .ttl_seconds = 30,
          .ttl_seconds_remaining = 30 },
        { .valid = true,
          .dest_address = { .address = { 5, 6, 7, 8 }, .port = 47808 },
          .ttl_seconds = 60,
          .ttl_seconds_remaining = 60 }
    };
    BACNET_IP_FOREIGN_DEVICE_TABLE_ENTRY *test_fdt;
    uint8_t port_type[] = { PORT_TYPE_ETHERNET,   PORT_TYPE_ARCNET,
                            PORT_TYPE_MSTP,       PORT_TYPE_PTP,
                            PORT_TYPE_LONTALK,    PORT_TYPE_BIP,
                            PORT_TYPE_ZIGBEE,     PORT_TYPE_VIRTUAL,
                            PORT_TYPE_NON_BACNET, PORT_TYPE_BIP6,
                            PORT_TYPE_BSC,        PORT_TYPE_MAX };
    const int32_t known_fail_property_list[] = { -1 };

    while (port_type[port] != PORT_TYPE_MAX) {
        Network_Port_Init();
        status = Network_Port_Object_Instance_Number_Set(
            object_index, object_instance);
        zassert_true(status, NULL);
        test_object_index = Network_Port_Instance_To_Index(object_instance);
        zassert_equal(object_index, test_object_index, NULL);
        test_object_instance = Network_Port_Index_To_Instance(object_index);
        zassert_equal(object_instance, test_object_instance, NULL);
        test_object_instance = Network_Port_Index_To_Instance(UINT_MAX);
        zassert_equal(test_object_instance, BACNET_MAX_INSTANCE, NULL);
        status = Network_Port_Type_Set(object_instance, port_type[port]);
        zassert_true(status, NULL);
        count = Network_Port_Count();
        zassert_true(count > 0, NULL);
        status = Network_Port_Description_Set(object_instance, "Test Port");
        zassert_true(status, NULL);
        status = Network_Port_Out_Of_Service_Set(object_instance, true);
        zassert_true(status, NULL);
        status = Network_Port_Out_Of_Service(object_instance);
        zassert_true(status, NULL);
        status = Network_Port_Out_Of_Service_Set(object_instance, false);
        zassert_true(status, NULL);
        status = Network_Port_Out_Of_Service(object_instance);
        zassert_false(status, NULL);
        status = Network_Port_Reliability_Set(
            object_instance, RELIABILITY_NO_FAULT_DETECTED);
        zassert_true(status, NULL);
        status = Network_Port_Network_Number_Set(object_instance, 0);
        zassert_true(status, NULL);
        status =
            Network_Port_Quality_Set(object_instance, PORT_QUALITY_UNKNOWN);
        zassert_true(status, NULL);
        status = Network_Port_MAC_Address_Set(object_instance, NULL, 0);
        zassert_false(status, NULL);
        mac_len = Network_Port_MAC_Address_Value(object_instance, NULL, 0);
        if (mac_len > 0) {
            /* test for ports that have a MAC address */
            zassert_not_equal(mac_len, 0, NULL);
            status =
                Network_Port_MAC_Address_Set(object_instance, address, mac_len);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_MAC_Address_Value(
                    object_instance, test_address, sizeof(test_address)),
                mac_len, NULL);
            zassert_mem_equal(test_address, address, mac_len, NULL);
        }
        status = Network_Port_APDU_Length_Set(object_instance, MAX_APDU);
        zassert_true(status, NULL);
        status = Network_Port_Link_Speed_Set(object_instance, 0);
        zassert_true(status, NULL);
        status = Network_Port_Changes_Pending_Set(object_instance, false);
        zassert_true(status, NULL);
        Network_Port_Changes_Pending_Activate_Callback_Set(
            object_instance, NULL);
        Network_Port_Changes_Pending_Discard(object_instance);
        Network_Port_Changes_Pending_Discard_Callback_Set(
            object_instance, NULL);
        if (port_type[port] == PORT_TYPE_MSTP) {
            status = Network_Port_MSTP_MAC_Address_Set(object_instance, 127);
            zassert_true(status, NULL);
            address[0] = Network_Port_MSTP_MAC_Address(object_instance);
            zassert_equal(address[0], 127, NULL);
            status = Network_Port_MSTP_Max_Info_Frames_Set(object_instance, 1);
            zassert_true(status, NULL);
            max_info_frames =
                Network_Port_MSTP_Max_Info_Frames(object_instance);
            zassert_equal(max_info_frames, 1, NULL);
            Network_Port_MSTP_Max_Master_Set(object_instance, 127);
            max_master = Network_Port_MSTP_Max_Master(object_instance);
            zassert_equal(max_master, 127, NULL);
            Network_Port_Changes_Pending_Set(object_instance, false);
            status = Network_Port_MSTP_Max_Master_Set(object_instance, 63);
            zassert_true(status, NULL);
            max_master = Network_Port_MSTP_Max_Master(object_instance);
            zassert_equal(max_master, 63, NULL);
            zassert_true(Network_Port_Changes_Pending(object_instance), NULL);
        }
        if (port_type[port] == PORT_TYPE_BIP) {
            status = Network_Port_IP_Address_Set(object_instance, 1, 2, 3, 4);
            zassert_true(status, NULL);
            status = Network_Port_IP_Subnet_Prefix_Set(object_instance, 24);
            zassert_true(status, NULL);
            ip_prefix = Network_Port_IP_Subnet_Prefix(object_instance);
            zassert_equal(ip_prefix, 24, NULL);
            status = Network_Port_IP_Gateway_Set(object_instance, 5, 6, 7, 8);
            zassert_true(status, NULL);
            status = Network_Port_IP_DHCP_Enable_Set(object_instance, true);
            zassert_true(status, NULL);
            status = Network_Port_IP_DHCP_Enable(object_instance);
            zassert_true(status, NULL);
            Network_Port_IP_DHCP_Lease_Time_Set(object_instance, 60);
            zassert_equal(
                Network_Port_IP_DHCP_Lease_Time(object_instance), 60, NULL);
            zassert_equal(
                Network_Port_IP_DHCP_Lease_Time_Remaining(object_instance), 60,
                NULL);
            octetstring_init_ascii_hex(&ip_address, "0x0A0B0C0D");
            status =
                Network_Port_IP_DHCP_Server_Set(object_instance, &ip_address);
            zassert_true(status, NULL);
            status = Network_Port_IP_DNS_Server_Set(
                object_instance, 0, 9, 10, 11, 12);
            zassert_true(status, NULL);
            status = Network_Port_BIP_Port_Set(object_instance, 47808);
            zassert_true(status, NULL);
            status = Network_Port_BIP_Mode_Set(
                object_instance, BACNET_IP_MODE_NORMAL);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_BIP_Mode(object_instance), BACNET_IP_MODE_NORMAL,
                NULL);
            status = Network_Port_BBMD_Accept_FD_Registrations_Set(
                object_instance, true);
            zassert_true(status, NULL);
            status = Network_Port_BBMD_BD_Table_Set(object_instance, NULL);
            zassert_true(status, NULL);
            zassert_is_null(Network_Port_BBMD_BD_Table(object_instance), NULL);
            bvlc_broadcast_distribution_table_link_array(bdt, ARRAY_SIZE(bdt));
            status = Network_Port_BBMD_BD_Table_Set(object_instance, bdt);
            zassert_true(status, NULL);
            test_bdt = Network_Port_BBMD_BD_Table(object_instance);
            zassert_not_null(test_bdt, NULL);
            zassert_equal(
                test_bdt->dest_address.address[0],
                bdt[0].dest_address.address[0], NULL);
            status = Network_Port_BBMD_FD_Table_Set(object_instance, NULL);
            zassert_true(status, NULL);
            zassert_is_null(Network_Port_BBMD_FD_Table(object_instance), NULL);
            bvlc_foreign_device_table_link_array(fdt, ARRAY_SIZE(fdt));
            status = Network_Port_BBMD_FD_Table_Set(object_instance, &fdt[0]);
            zassert_true(status, NULL);
            test_fdt = Network_Port_BBMD_FD_Table(object_instance);
            zassert_not_null(test_fdt, NULL);
            zassert_equal(
                test_fdt->dest_address.address[0],
                fdt[0].dest_address.address[0], NULL);
            status = Network_Port_Remote_BBMD_IP_Address(
                object_instance, NULL, NULL, NULL, NULL);
            zassert_false(status, NULL);
            status = Network_Port_Remote_BBMD_IP_Address_Set(
                object_instance, 1, 2, 3, 4);
            zassert_true(status, NULL);
            status = Network_Port_Remote_BBMD_IP_Address(
                object_instance, &test_address[0], &test_address[1],
                &test_address[2], &test_address[3]);
            zassert_true(status, NULL);
            status = Network_Port_Remote_BBMD_IP_Address(
                object_instance, NULL, NULL, NULL, NULL);
            zassert_true(status, NULL);
            zassert_equal(test_address[0], 1, NULL);
            zassert_equal(test_address[1], 2, NULL);
            zassert_equal(test_address[2], 3, NULL);
            zassert_equal(test_address[3], 4, NULL);
            Network_Port_Changes_Pending_Set(object_instance, false);
            status = Network_Port_Remote_BBMD_IP_Address_Set(
                object_instance, 5, 6, 7, 8);
            zassert_true(status, NULL);
            zassert_true(Network_Port_Changes_Pending(object_instance), NULL);
            status =
                Network_Port_Remote_BBMD_BIP_Port_Set(object_instance, 47808);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_Remote_BBMD_BIP_Port(object_instance), 47808,
                NULL);
            Network_Port_Remote_BBMD_Address(object_instance, &host_n_port);
            zassert_false(host_n_port.host_name, NULL);
            zassert_true(host_n_port.host_ip_address, NULL);
            zassert_equal(host_n_port.port, 47808, NULL);
            test_host_n_port.host_ip_address = false;
            test_host_n_port.host_name = true;
            characterstring_init_ansi(
                &test_host_n_port.host.name, "bbmd.example.com");
            test_host_n_port.port = 47808;
            Network_Port_Remote_BBMD_Address_Set(
                object_instance, &test_host_n_port);
            Network_Port_Remote_BBMD_Address(object_instance, &host_n_port);
            zassert_false(host_n_port.host_ip_address, NULL);
            zassert_true(host_n_port.host_name, NULL);
            zassert_equal(host_n_port.port, 47808, NULL);
            characterstring_ansi_same(
                &test_host_n_port.host.name, "bbmd.example.com");
            status =
                Network_Port_Remote_BBMD_BIP_Lifetime_Set(object_instance, 60);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_Remote_BBMD_BIP_Lifetime(object_instance), 60,
                NULL);
        }
        if (port_type[port] == PORT_TYPE_BIP6) {
            status = Network_Port_IPv6_Address_Set(object_instance, address);
            zassert_true(status, NULL);
            status = Network_Port_BBMD_IP6_Accept_FD_Registrations_Set(
                object_instance, true);
            zassert_true(status, NULL);
            zassert_true(
                Network_Port_BBMD_IP6_Accept_FD_Registrations(object_instance),
                NULL);
            status = Network_Port_BBMD_IP6_BD_Table_Set(object_instance, NULL);
            zassert_true(status, NULL);
            zassert_is_null(
                Network_Port_BBMD_IP6_BD_Table(object_instance), NULL);
            status = Network_Port_BBMD_IP6_FD_Table_Set(object_instance, NULL);
            zassert_true(status, NULL);
            zassert_is_null(
                Network_Port_BBMD_IP6_FD_Table(object_instance), NULL);
            status =
                Network_Port_Remote_BBMD_IP6_Address(object_instance, address);
            zassert_false(status, NULL);
            status = Network_Port_Remote_BBMD_IP6_Address_Set(
                object_instance, address);
            zassert_true(status, NULL);
            status =
                Network_Port_Remote_BBMD_BIP6_Port_Set(object_instance, 47808);
            zassert_true(status, NULL);
            status =
                Network_Port_Remote_BBMD_IP6_Address(object_instance, address);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_Remote_BBMD_BIP6_Port(object_instance), 47808,
                NULL);
            Network_Port_Remote_BBMD_Address(object_instance, &host_n_port);
            zassert_true(host_n_port.host_ip_address, NULL);
            zassert_equal(host_n_port.port, 47808, NULL);
            test_host_n_port.host_ip_address = false;
            test_host_n_port.host_name = true;
            characterstring_init_ansi(
                &test_host_n_port.host.name, "bbmd.example.com");
            test_host_n_port.port = 47808;
            Network_Port_Remote_BBMD_Address_Set(
                object_instance, &test_host_n_port);
            Network_Port_Remote_BBMD_Address(object_instance, &host_n_port);
            zassert_false(host_n_port.host_ip_address, NULL);
            zassert_true(host_n_port.host_name, NULL);
            zassert_equal(host_n_port.port, 47808, NULL);
            status =
                Network_Port_Remote_BBMD_BIP6_Lifetime_Set(object_instance, 60);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_Remote_BBMD_BIP6_Lifetime(object_instance), 60,
                NULL);
            status = Network_Port_BIP6_Mode_Set(
                object_instance, BACNET_IP_MODE_NORMAL);
            zassert_true(status, NULL);
            zassert_equal(
                Network_Port_BIP6_Mode(object_instance), BACNET_IP_MODE_NORMAL,
                NULL);
            status = Network_Port_IPv6_Address_Set(object_instance, address);
            zassert_true(status, NULL);
            status = Network_Port_IPv6_Subnet_Prefix_Set(object_instance, 24);
            zassert_true(status, NULL);
            status = Network_Port_IPv6_Gateway_Set(object_instance, address);
            zassert_true(status, NULL);
            status =
                Network_Port_IPv6_DNS_Server_Set(object_instance, 0, address);
            zassert_true(status, NULL);
            status = Network_Port_IPv6_Multicast_Address_Set(
                object_instance, address);
            zassert_true(status, NULL);
            status = Network_Port_IP_DHCP_Enable_Set(object_instance, true);
            zassert_true(status, NULL);
            status = Network_Port_IP_DHCP_Enable(object_instance);
            zassert_true(status, NULL);
            Network_Port_IP_DHCP_Lease_Time_Set(object_instance, 60);
            zassert_equal(
                Network_Port_IP_DHCP_Lease_Time(object_instance), 60, NULL);
            zassert_equal(
                Network_Port_IP_DHCP_Lease_Time_Remaining(object_instance), 60,
                NULL);
            status =
                Network_Port_IPv6_DHCP_Server_Set(object_instance, address);
            octetstring_init(&ip_address, address, sizeof(address));
            status =
                Network_Port_IP_DHCP_Server_Set(object_instance, &ip_address);
            zassert_true(status, NULL);
            status = Network_Port_BIP6_Port_Set(object_instance, 47808);
            zassert_true(status, NULL);
            zassert_equal(Network_Port_BIP6_Port(object_instance), 47808, NULL);
            status = Network_Port_IPv6_Gateway_Zone_Index_Set(
                object_instance, "eth0");
            zassert_true(status, NULL);
            zassert_equal(
                strcmp(
                    Network_Port_IPv6_Zone_Index_ASCII(object_instance),
                    "eth0"),
                0, NULL);
            status = Network_Port_IPv6_Auto_Addressing_Enable_Set(
                object_instance, true);
            zassert_true(status, NULL);
            zassert_true(
                Network_Port_IPv6_Auto_Addressing_Enable(object_instance),
                NULL);
        }
        /* generic R/W property test */
        bacnet_object_properties_read_write_test(
            OBJECT_NETWORK_PORT, object_instance, Network_Port_Property_Lists,
            Network_Port_Read_Property, Network_Port_Write_Property,
            known_fail_property_list);
        bacnet_object_name_ascii_test(
            object_instance, Network_Port_Name_Set,
            Network_Port_Object_Name_ASCII);
        bacnet_object_name_ascii_duplicate_test(
            object_instance, Network_Port_Name_Duplicate,
            Network_Port_Object_Name_ASCII);
        bacnet_object_name_ascii_duplicate_test(
            object_instance, Network_Port_Description_Duplicate,
            Network_Port_Description);
        port++;
        Network_Port_Changes_Activate();
        zassert_false(Network_Port_Changes_Pending(object_instance), NULL);
        Network_Port_Changes_Pending_Set(object_instance, true);
        Network_Port_Changes_Discard();
        zassert_false(Network_Port_Changes_Pending(object_instance), NULL);
        Network_Port_Cleanup();
    }

    return;
}
/**
 * @}
 */

static void test_network_port_pending_param(void)
{
#ifdef BACDL_BSC
    /* for decode value data */
    unsigned count = 0;
    uint32_t object_instance = 0;
    bool status = false;
#if (BSC_CONF_HUB_FUNCTIONS_NUM != 0) || (BSC_CONF_HUB_CONNECTORS_NUM != 0)
    bool val;
    BACNET_CHARACTER_STRING str;
#endif
#define PRIMARY_HUB_URL1 "SC_Primary_Hub_URI_test"
#define PRIMARY_HUB_URL2 "SC_Primary_Hub_URI_test2"
#define FAILOVER_HUB_URL1 "SC_Failover_Hub_URI_test"
#define FAILOVER_HUB_URL2 "SC_Failover_Hub_URI_test2"
#define HUB_BINDING1 "SC_Hub_Function_Binding_test:12345"
#define HUB_BINDING2 "SC_Hub_Function_Binding_test2:11111"
#define DIRECT_BINDING1 "SC_Direct_Connect_Binding_test:54321"
#define DIRECT_BINDING2 "SC_Direct_Connect_Binding_test2:22222"
#define DIRECT_BINDING1 "SC_Direct_Connect_Binding_test:54321"
#define DIRECT_BINDING2 "SC_Direct_Connect_Binding_test2:22222"
#define URL1 "SC_Direct_Connect_Accept_URI1"
#define URL2 "SC_Direct_Connect_Accept_URI2"

    Network_Port_Init();
    object_instance = 1234;
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BSC);
    zassert_true(status, NULL);
    count = Network_Port_Count();
    zassert_true(count > 0, NULL);

    Network_Port_Max_BVLC_Length_Accepted_Set(object_instance, 1200);
    Network_Port_Max_NPDU_Length_Accepted_Set(object_instance, 1100);
    Network_Port_SC_Minimum_Reconnect_Time_Set(object_instance, 2);
    Network_Port_SC_Maximum_Reconnect_Time_Set(object_instance, 5);
    Network_Port_SC_Connect_Wait_Timeout_Set(object_instance, 40);
    Network_Port_SC_Disconnect_Wait_Timeout_Set(object_instance, 10);
    Network_Port_SC_Heartbeat_Timeout_Set(object_instance, 3);

    // write properties
#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    Network_Port_SC_Primary_Hub_URI_Set(object_instance, PRIMARY_HUB_URL1);
    Network_Port_SC_Failover_Hub_URI_Set(object_instance, FAILOVER_HUB_URL1);
    Network_Port_SC_Hub_Function_Enable_Set(object_instance, false);
    Network_Port_SC_Hub_Function_Binding_Set(object_instance, HUB_BINDING1);
    Network_Port_SC_Hub_Function_Accept_URI_Set(object_instance, 0, URL1);
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    Network_Port_SC_Direct_Connect_Initiate_Enable_Set(object_instance, false);
    Network_Port_SC_Direct_Connect_Accept_Enable_Set(object_instance, false);
    Network_Port_SC_Direct_Connect_Binding_Set(
        object_instance, DIRECT_BINDING1);
    Network_Port_SC_Direct_Connect_Accept_URI_Set(object_instance, 0, URL1);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

    // write dirty properties
    Network_Port_Max_BVLC_Length_Accepted_Dirty_Set(object_instance, 1250);
    Network_Port_Max_NPDU_Length_Accepted_Dirty_Set(object_instance, 1150);
    Network_Port_SC_Minimum_Reconnect_Time_Dirty_Set(object_instance, 3);
    Network_Port_SC_Maximum_Reconnect_Time_Dirty_Set(object_instance, 4);
    Network_Port_SC_Connect_Wait_Timeout_Dirty_Set(object_instance, 50);
    Network_Port_SC_Disconnect_Wait_Timeout_Dirty_Set(object_instance, 15);
    Network_Port_SC_Heartbeat_Timeout_Dirty_Set(object_instance, 6);

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    Network_Port_SC_Primary_Hub_URI_Dirty_Set(
        object_instance, PRIMARY_HUB_URL2);
    Network_Port_SC_Failover_Hub_URI_Dirty_Set(
        object_instance, FAILOVER_HUB_URL2);
    Network_Port_SC_Hub_Function_Enable_Dirty_Set(object_instance, true);
    Network_Port_SC_Hub_Function_Binding_Dirty_Set(
        object_instance, HUB_BINDING2);
    Network_Port_SC_Hub_Function_Accept_URI_Dirty_Set(object_instance, 0, URL2);
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    Network_Port_SC_Direct_Connect_Initiate_Enable_Dirty_Set(
        object_instance, true);
    Network_Port_SC_Direct_Connect_Accept_Enable_Dirty_Set(
        object_instance, true);
    Network_Port_SC_Direct_Connect_Binding_Dirty_Set(
        object_instance, DIRECT_BINDING2);
    Network_Port_SC_Direct_Connect_Accept_URI_Dirty_Set(
        object_instance, 0, URL2);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

    // check old value
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted(object_instance) == 1200, NULL);
    zassert_true(
        Network_Port_Max_NPDU_Length_Accepted(object_instance) == 1100, NULL);
    zassert_true(
        Network_Port_SC_Minimum_Reconnect_Time(object_instance) == 2, NULL);
    zassert_true(
        Network_Port_SC_Maximum_Reconnect_Time(object_instance) == 5, NULL);
    zassert_true(
        Network_Port_SC_Connect_Wait_Timeout(object_instance) == 40, NULL);
    zassert_true(
        Network_Port_SC_Disconnect_Wait_Timeout(object_instance) == 10, NULL);
    zassert_true(Network_Port_SC_Heartbeat_Timeout(object_instance) == 3, NULL);

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    Network_Port_SC_Primary_Hub_URI(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), PRIMARY_HUB_URL1,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Failover_Hub_URI(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), FAILOVER_HUB_URL1,
            characterstring_length(&str)) == 0,
        NULL);
    val = Network_Port_SC_Hub_Function_Enable(object_instance);
    zassert_true(val == false, NULL);
    Network_Port_SC_Hub_Function_Binding(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), HUB_BINDING1,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Hub_Function_Accept_URI(object_instance, 0, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL1, characterstring_length(&str)) ==
            0,
        NULL);
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    val = Network_Port_SC_Direct_Connect_Initiate_Enable(object_instance);
    zassert_true(val == false, NULL);
    val = Network_Port_SC_Direct_Connect_Accept_Enable(object_instance);
    zassert_true(val == false, NULL);
    Network_Port_SC_Direct_Connect_Binding(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), DIRECT_BINDING1,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 0, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL1, characterstring_length(&str)) ==
            0,
        NULL);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

    // apply
    Network_Port_Changes_Pending_Activate(object_instance);

    // check new value
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted(object_instance) == 1250, NULL);
    zassert_true(
        Network_Port_Max_NPDU_Length_Accepted(object_instance) == 1150, NULL);
    zassert_true(
        Network_Port_SC_Minimum_Reconnect_Time(object_instance) == 3, NULL);
    zassert_true(
        Network_Port_SC_Maximum_Reconnect_Time(object_instance) == 4, NULL);
    zassert_true(
        Network_Port_SC_Connect_Wait_Timeout(object_instance) == 50, NULL);
    zassert_true(
        Network_Port_SC_Disconnect_Wait_Timeout(object_instance) == 15, NULL);
    zassert_true(Network_Port_SC_Heartbeat_Timeout(object_instance) == 6, NULL);

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0
    Network_Port_SC_Primary_Hub_URI(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), PRIMARY_HUB_URL2,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Failover_Hub_URI(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), FAILOVER_HUB_URL2,
            characterstring_length(&str)) == 0,
        NULL);
    val = Network_Port_SC_Hub_Function_Enable(object_instance);
    zassert_true(val == true, NULL);
    Network_Port_SC_Hub_Function_Binding(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), HUB_BINDING2,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Hub_Function_Accept_URI(object_instance, 0, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL2, characterstring_length(&str)) ==
            0,
        NULL);
#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */
#if BSC_CONF_HUB_CONNECTORS_NUM != 0
    val = Network_Port_SC_Direct_Connect_Initiate_Enable(object_instance);
    zassert_true(val == true, NULL);
    val = Network_Port_SC_Direct_Connect_Accept_Enable(object_instance);
    zassert_true(val == true, NULL);
    Network_Port_SC_Direct_Connect_Binding(object_instance, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), DIRECT_BINDING2,
            characterstring_length(&str)) == 0,
        NULL);
    Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 0, &str);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL2, characterstring_length(&str)) ==
            0,
        NULL);
#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

#endif /* BACDL_BSC */
    Network_Port_Cleanup();
    return;
}

static void test_network_port_sc_direct_connect_accept_uri(void)
{
#if defined(BACDL_BSC) && (BSC_CONF_HUB_CONNECTORS_NUM != 0)
#define URL1 "SC_Direct_Connect_Accept_URI1"
#define URL2 "SC_Direct_Connect_Accept_URI2"
#define URL3 "SC_Direct_Connect_Accept_URI3"
#define URL_SMALL "bla-bla-bla"
#define URL_BIG "big-bla-big-bla-big-bla-big-bla-big-bla"
    char urls0[] = URL1 " " URL2 " " URL3;
    char urls1[] = URL1 " " URL_SMALL " " URL3;
    char urls2[] = URL1 " " URL_BIG " " URL3;
    char urls3[] = URL1 " " URL_BIG " " URL3 " " URL_SMALL;
    char urls4[] = URL1 " " URL_BIG " " URL3 " " URL_SMALL " " URL_BIG;
    /* larger than the whole Accept-URIs storage */
    char big_url[BACNET_SC_DIRECT_ACCEPT_URI_MAX * (BACNET_URI_LENGTH + 1) + 1];

    unsigned count = 0;
    uint32_t object_instance = 0;
    bool status = false;
    BACNET_CHARACTER_STRING str = { 0 };

    Network_Port_Init();
    object_instance = 1234;
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    memset(big_url, 'u', sizeof(big_url) - 1);
    big_url[sizeof(big_url) - 1] = 0;
    count = Network_Port_Count();
    zassert_true(count > 0, NULL);

    // init
    Network_Port_SC_Direct_Connect_Accept_URIs_Set(object_instance, urls0);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls0) == 0,
        NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 0, &str),
        NULL);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL1, characterstring_length(&str)) ==
            0,
        NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 1, &str),
        NULL);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL2, characterstring_length(&str)) ==
            0,
        NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 2, &str),
        NULL);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL3, characterstring_length(&str)) ==
            0,
        NULL);

    // change
    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 1, URL_SMALL),
        NULL);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls1) == 0,
        NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 1, URL_BIG),
        NULL);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls2) == 0,
        NULL);

    // reject a URI containing the separator, or one that does not fit
    zassert_false(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 1, URL_SMALL " " URL_SMALL),
        NULL);
    zassert_false(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 1, big_url),
        NULL);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls2) == 0,
        NULL);

    // append
    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 4, URL_SMALL),
        NULL);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls3) == 0,
        NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI_Set(
            object_instance, 4, URL_BIG),
        NULL);
    zassert_true(
        strcmp(
            Network_Port_SC_Direct_Connect_Accept_URIs_char(object_instance),
            urls4) == 0,
        NULL);

    // check last
    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 0, &str),
        NULL);
    zassert_true(strcmp(characterstring_value(&str), URL1) == 0, NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 1, &str),
        NULL);
    zassert_true(strcmp(characterstring_value(&str), URL_BIG) == 0, NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 2, &str),
        NULL);
    zassert_true(strcmp(characterstring_value(&str), URL3) == 0, NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 3, &str),
        NULL);
    zassert_true(strcmp(characterstring_value(&str), URL_SMALL) == 0, NULL);

    zassert_true(
        Network_Port_SC_Direct_Connect_Accept_URI(object_instance, 4, &str),
        NULL);
    zassert_true(
        strncmp(
            characterstring_value(&str), URL_BIG,
            characterstring_length(&str)) == 0,
        NULL);

#endif /* BACDL_BSC && BSC_CONF_HUB_CONNECTORS_NUM!=0 */

    Network_Port_Cleanup();
    return;
}

#define BACFILE_START 0

static void test_network_port_sc_certificates(void)
{
#ifdef BACDL_BSC
    unsigned count = 0;
    uint32_t instance = 0;
    uint32_t file_instance = 0;
    bool status = false;
    char *filename_ca_cert = "ca_cert.pem";
    char *filename_cert = "cert.pem";
    char *filename_key = "key.pem";

    Network_Port_Init();
    instance = 1234;
    status = Network_Port_Object_Instance_Number_Set(0, instance);
    zassert_true(status, NULL);
    count = Network_Port_Count();
    zassert_true(count > 0, NULL);
    /* 135-2024 Clause 12: 4194303 is unset. Instance 0 is valid. */
    zassert_equal(
        Network_Port_Operational_Certificate_File(instance),
        BACNET_MAX_INSTANCE, NULL);
    zassert_equal(
        Network_Port_Issuer_Certificate_File(instance, 0), BACNET_MAX_INSTANCE,
        NULL);
    zassert_equal(
        Network_Port_Issuer_Certificate_File(instance, 1), BACNET_MAX_INSTANCE,
        NULL);
    zassert_equal(
        Network_Port_Certificate_Signing_Request_File(instance),
        BACNET_MAX_INSTANCE, NULL);

    bacfile_init();
    bacfile_port_init();
    // CA certificate
    status = bacfile_create(BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE);
    zassert_true(status, NULL);
    bacfile_pathname_set(
        BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE, filename_ca_cert);
    status = Network_Port_Issuer_Certificate_File_Set(
        instance, 0, BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE);
    zassert_true(status, NULL);
    file_instance = Network_Port_Issuer_Certificate_File(instance, 0);
    zassert_equal(file_instance, BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE, NULL);

    status = bacfile_create(BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE);
    zassert_true(status, NULL);
    bacfile_pathname_set(
        BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE, filename_cert);
    status = Network_Port_Operational_Certificate_File_Set(
        instance, BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE);
    zassert_true(status, NULL);
    file_instance = Network_Port_Operational_Certificate_File(instance);
    zassert_equal(
        file_instance, BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE, NULL);

    filename_denied_path_clear();
    status = Network_Port_Certificate_Key_File_Path_Set(instance, filename_key);
    zassert_true(status, NULL);
    zassert_equal(
        strcmp(Network_Port_Certificate_Key_File_Path(instance), filename_key),
        0, NULL);
    zassert_true(filename_path_denied(filename_key), NULL);
    zassert_false(
        bacfile_valid_instance(BSC_CERTIFICATE_SIGNING_REQUEST_FILE_INSTANCE),
        NULL);

    /* The same path stays configured when denial registration fails. */
    status = Network_Port_Certificate_Key_File_Path_Set(instance, "bad/key/");
    zassert_false(status, NULL);
    zassert_equal(
        strcmp(Network_Port_Certificate_Key_File_Path(instance), filename_key),
        0, NULL);
    {
        static const char *const fillers[] = {
            "filler_key_0.pem", "filler_key_1.pem", "filler_key_2.pem",
            "filler_key_3.pem", "filler_key_4.pem", "filler_key_5.pem",
            "filler_key_6.pem", "filler_key_7.pem",
        };
        unsigned i;

        for (i = 0; i < (sizeof(fillers) / sizeof(fillers[0])); i++) {
            (void)filename_denied_path_add(fillers[i]);
        }
    }
    status = Network_Port_Certificate_Key_File_Path_Set(instance, filename_key);
    zassert_true(status, NULL);
    status =
        Network_Port_Certificate_Key_File_Path_Set(instance, "new_key.pem");
    zassert_false(status, NULL);
    zassert_equal(
        strcmp(Network_Port_Certificate_Key_File_Path(instance), filename_key),
        0, NULL);
    zassert_true(filename_path_denied(filename_key), NULL);
    zassert_false(filename_path_denied("new_key.pem"), NULL);
    filename_denied_path_clear();

    // reset

    // check bacfile after reset

#endif /* BACDL_BSC */

    Network_Port_Cleanup();
    return;
}

#define TEST_CERT_OVERSIZE 70000
struct test_cert_mem {
    const char *name;
    uint8_t data[TEST_CERT_OVERSIZE];
    size_t len;
    bool exists;
    bool unreadable;
};

#define TEST_CERT_MEM_MAX 7
/* the file that shows that an activation is not complete */
#define TEST_CERT_MEM_APPLY 6
static struct test_cert_mem Test_Cert_Mem[TEST_CERT_MEM_MAX];
static const char *Test_Cert_Write_Fail;
/* a write to this file stores one octet and then fails */
static const char *Test_Cert_Write_Cut;
/* The file that shows that an activation is not complete was deleted while the
   storage had its data. After a power failure it could be there again. */
static bool Test_Cert_Apply_Unsafe;
static size_t Test_Cert_Apply_Stored;
/* The sync of the empty file that shows that an activation is complete fails,
   and each later write to this file stores one octet and then fails. */
static const char *Test_Cert_Clear_Fail;
/* a sync of this file fails, and each later write to it fails */
static const char *Test_Cert_Sync_Fail;
/* octets that all files can use together, or 0 for no limit. This does not
   include the file that shows that an activation is not complete. */
static size_t Test_Cert_Space;
/* a second pathname of the file Test_Cert_Mem[Test_Cert_Alias_Index] */
static const char *Test_Cert_Alias;
static unsigned Test_Cert_Alias_Index;

static struct test_cert_mem *test_cert_mem_find(const char *pathname)
{
    unsigned i = 0;

    if (!pathname) {
        return NULL;
    }
    if (strstr(pathname, ".apply")) {
        return &Test_Cert_Mem[TEST_CERT_MEM_APPLY];
    }
    if (Test_Cert_Alias && (strcmp(Test_Cert_Alias, pathname) == 0)) {
        return &Test_Cert_Mem[Test_Cert_Alias_Index];
    }
    for (i = 0; i < TEST_CERT_MEM_MAX; i++) {
        if (Test_Cert_Mem[i].name &&
            (strcmp(Test_Cert_Mem[i].name, pathname) == 0)) {
            return &Test_Cert_Mem[i];
        }
    }

    return NULL;
}

static bool test_cert_size_get(const char *pathname, size_t *file_size)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);

    if (file_size) {
        *file_size = 0;
    }
    if (!file || !file->exists || file->unreadable) {
        return false;
    }
    if (file_size) {
        *file_size = file->len;
    }

    return true;
}

static bool test_cert_exists(const char *pathname)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);

    return file && file->exists;
}

static bool test_cert_sync(const char *pathname)
{
    if (Test_Cert_Clear_Fail && strstr(pathname, ".apply") &&
        (Test_Cert_Mem[TEST_CERT_MEM_APPLY].len == 0)) {
        Test_Cert_Write_Cut = Test_Cert_Clear_Fail;
        return false;
    }
    if (Test_Cert_Sync_Fail && (strcmp(Test_Cert_Sync_Fail, pathname) == 0)) {
        Test_Cert_Write_Fail = Test_Cert_Sync_Fail;
        return false;
    }

    if (test_cert_exists(pathname) && strstr(pathname, ".apply")) {
        Test_Cert_Apply_Stored = Test_Cert_Mem[TEST_CERT_MEM_APPLY].len;
    }

    return test_cert_exists(pathname);
}

static bool test_cert_delete(const char *pathname)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);

    if (!file) {
        return false;
    }
    if ((file == &Test_Cert_Mem[TEST_CERT_MEM_APPLY]) &&
        (Test_Cert_Apply_Stored > 0)) {
        Test_Cert_Apply_Unsafe = true;
    }
    file->exists = false;
    file->len = 0;

    return true;
}

#if defined(BACDL_BSC) && (BACNET_NETWORK_PORTS_MAX > 1)
static bool test_cert_rename(const char *old_name, const char *new_name)
{
    /* only one file at a time has a new name */
    static char name[128];
    struct test_cert_mem *file = test_cert_mem_find(old_name);

    if (!file || !file->exists || test_cert_exists(new_name) ||
        (strlen(new_name) >= sizeof(name))) {
        return false;
    }
    strcpy(name, new_name);
    file->name = name;

    return true;
}
#endif

/* a storage that holds the same certificate for each pathname */
static const char Test_Cert_Other[] = "CA-OTHER";

static size_t test_cert_other_size(const char *pathname)
{
    (void)pathname;

    return sizeof(Test_Cert_Other) - 1;
}

static size_t test_cert_other_read(
    const char *pathname, int32_t pos, uint8_t *buffer, size_t len)
{
    size_t size = sizeof(Test_Cert_Other) - 1;

    (void)pathname;
    if ((pos != 0) || (len < size)) {
        return 0;
    }
    memcpy(buffer, Test_Cert_Other, size);

    return size;
}

static size_t test_cert_size(const char *pathname)
{
    size_t file_size = 0;

    (void)test_cert_size_get(pathname, &file_size);

    return file_size;
}

static size_t
test_cert_read(const char *pathname, int32_t pos, uint8_t *buffer, size_t len)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);
    size_t avail = 0;

    if (!file || !file->exists || file->unreadable || (pos < 0) ||
        ((size_t)pos > file->len) || !buffer) {
        return 0;
    }
    avail = file->len - (size_t)pos;
    if (len < avail) {
        avail = len;
    }
    /* A test may report a length past the stored bytes. Refuse that read. */
    if (((size_t)pos >= sizeof(file->data)) ||
        (avail > (sizeof(file->data) - (size_t)pos))) {
        return 0;
    }
    memcpy(buffer, &file->data[pos], avail);

    return avail;
}

static size_t test_cert_write(
    const char *pathname, int32_t pos, const uint8_t *buffer, size_t len)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);
    size_t used = 0;
    unsigned i = 0;

    if (!file || (pos != 0) || !buffer || (len > sizeof(file->data)) ||
        (Test_Cert_Write_Fail &&
         (strcmp(Test_Cert_Write_Fail, pathname) == 0))) {
        return 0;
    }
    if (Test_Cert_Write_Cut && (strcmp(Test_Cert_Write_Cut, pathname) == 0)) {
        file->len = 1;
        return 0;
    }
    if ((Test_Cert_Space > 0) &&
        (file != &Test_Cert_Mem[TEST_CERT_MEM_APPLY])) {
        /* a full disk stores only the octets that fit */
        for (i = 0; i < TEST_CERT_MEM_MAX; i++) {
            if ((&Test_Cert_Mem[i] != file) && (i != TEST_CERT_MEM_APPLY)) {
                used += Test_Cert_Mem[i].len;
            }
        }
        if (used >= Test_Cert_Space) {
            len = 0;
        } else if (len > (Test_Cert_Space - used)) {
            len = Test_Cert_Space - used;
        }
    }
    memcpy(file->data, buffer, len);
    file->len = len;
    file->exists = true;

    return len;
}

static bool test_cert_local_size_set(const char *pathname, size_t file_size)
{
    struct test_cert_mem *file = test_cert_mem_find(pathname);

    if (!file ||
        (Test_Cert_Write_Fail &&
         (strcmp(Test_Cert_Write_Fail, pathname) == 0))) {
        return false;
    }
    if ((file_size != 0) && (!file->exists || (file_size != file->len))) {
        return false;
    }
    file->len = file_size;
    file->exists = true;

    return true;
}

static bool test_cert_remote_size_set(const char *pathname, size_t file_size)
{
    if (filename_path_denied(pathname)) {
        return false;
    }

    return test_cert_local_size_set(pathname, file_size);
}

/**
 * @brief Certificate File objects are the dirty temp files.
 *  Apply copies dirty onto the active PEM. Discard copies it back.
 */
static void test_network_port_sc_certificate_dirty_file(void)
{
#ifdef BACDL_BSC
    uint32_t instance = 1234;
    const char *active = "certs/oper.pem";
    const char *dirty = "certs/oper.pem.dirty";
    const char *apply = "certs/oper.pem.dirty.apply";
    const char *ca_active = "certs/ca.pem";
    const char *ca_dirty = "certs/ca.pem.dirty";
    const char *ca2_active = "certs/ca2.pem";
    const char *ca2_dirty = "certs/ca2.pem.dirty";
    const uint8_t nul_data[4] = { 0 };
    const uint8_t ca_old[] = "CA-OLD";
    const uint8_t ca_new[] = "CA-NEW";
    const uint8_t key[] = "PRIVATE-KEY";
    const uint8_t ca_long[] = "CA-LONGER-THAN-THE-FREE-SPACE";
    uint32_t ca_instance = 0;
    const uint8_t old_cert[] = "OLD-CERT";
    const uint8_t new_cert[] = "NEW-CERT-DATA";
    const char *const key_labels[] = { "PRIVATE KEY", "RSA PRIVATE KEY",
                                       "EC PRIVATE KEY",
                                       "ENCRYPTED PRIVATE KEY" };
    char combined[96] = { 0 };
    size_t i = 0;
    BSC_NODE_CONF conf;
    uint8_t read_buf[32] = { 0 };
    uint32_t n = 0;
    uint32_t file_instance = 0;

    memset(Test_Cert_Mem, 0, sizeof(Test_Cert_Mem));
    Test_Cert_Mem[0].name = active;
    Test_Cert_Mem[1].name = dirty;
    Test_Cert_Mem[2].name = ca_active;
    Test_Cert_Mem[3].name = ca_dirty;
    Test_Cert_Mem[4].name = ca2_active;
    Test_Cert_Mem[5].name = ca2_dirty;
    Test_Cert_Write_Fail = NULL;
    Test_Cert_Space = 0;
    Test_Cert_Alias = NULL;
    filename_denied_path_clear();
    Network_Port_Init();
    zassert_true(Network_Port_Object_Instance_Number_Set(0, instance), NULL);
    zassert_true(Network_Port_Type_Set(instance, PORT_TYPE_BSC), NULL);
    bacfile_init();
    bacfile_file_size_callback_set(test_cert_size);
    bacfile_read_stream_data_callback_set(test_cert_read);
    bacfile_write_stream_data_callback_set(test_cert_write);
    bacfile_file_size_set_callback_set(test_cert_remote_size_set);
    bacfile_local_file_size_callback_set(test_cert_size_get);
    bacfile_local_file_exists_callback_set(test_cert_exists);
    bacfile_local_file_delete_callback_set(test_cert_delete);
    bacfile_local_file_sync_callback_set(test_cert_sync);
    bacfile_local_file_size_set_callback_set(test_cert_local_size_set);
    bacfile_local_read_stream_data_callback_set(test_cert_read);
    bacfile_local_write_stream_data_callback_set(test_cert_write);

    file_instance = bacfile_create(BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE);
    zassert_equal(
        file_instance, BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE, NULL);
    zassert_true(
        bacfile_pathname_set(BSC_OPERATIONAL_CERTIFICATE_FILE_INSTANCE, dirty),
        NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(instance, file_instance),
        NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Path_Set(instance, active),
        NULL);
    zassert_true(filename_path_denied(active), NULL);

    /* The first discard sets the pending SC parameters from the active
       values, also when the certificate copy fails. A later activation
       does not apply values that nobody set. */
    n = bacfile_pathname_write(active, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    n = bacfile_pathname_write(dirty, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted_Set(instance, 1500), NULL);
    Test_Cert_Write_Fail = dirty;
    Network_Port_Changes_Pending_Discard(instance);
    Test_Cert_Write_Fail = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Network_Port_Max_BVLC_Length_Accepted(instance), 1500, NULL);

    /* a later failed discard keeps the staged SC parameters together with
       the staged certificate */
    n = bacfile_pathname_write(active, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted_Dirty_Set(instance, 1700), NULL);
    Test_Cert_Write_Fail = dirty;
    Network_Port_Changes_Pending_Discard(instance);
    Test_Cert_Write_Fail = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Network_Port_Max_BVLC_Length_Accepted(instance), 1500, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Network_Port_Max_BVLC_Length_Accepted(instance), 1700, NULL);

    n = bacfile_pathname_write(active, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_equal(
        bacfile_read(file_instance, read_buf, sizeof(read_buf)),
        sizeof(old_cert) - 1, NULL);
    zassert_equal(memcmp(read_buf, old_cert, sizeof(old_cert) - 1), 0, NULL);

    n = bacfile_write(file_instance, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        bacfile_pathname_read(active, read_buf, sizeof(read_buf)),
        sizeof(old_cert) - 1, NULL);
    zassert_equal(memcmp(read_buf, old_cert, sizeof(old_cert) - 1), 0, NULL);

    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(
        bacfile_pathname_read(active, read_buf, sizeof(read_buf)),
        sizeof(new_cert) - 1, NULL);
    zassert_equal(memcmp(read_buf, new_cert, sizeof(new_cert) - 1), 0, NULL);

    n = bacfile_write(file_instance, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_equal(
        bacfile_read(file_instance, read_buf, sizeof(read_buf)),
        sizeof(new_cert) - 1, NULL);

    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);

    /* add an issuer certificate and stage both files */
    ca_instance = bacfile_create(BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE);
    zassert_equal(ca_instance, BSC_ISSUER_CERTIFICATE_FILE_1_INSTANCE, NULL);
    zassert_true(bacfile_pathname_set(ca_instance, ca_dirty), NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(instance, 0, ca_instance),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 0, ca_active),
        NULL);
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_equal(Test_Cert_Mem[3].len, sizeof(ca_old) - 1, NULL);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);

    /* a failed issuer copy restores the operational certificate,
       leaves other pending SC parameters unapplied, and keeps
       Changes_Pending set */
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted_Set(instance, 1600), NULL);
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted_Dirty_Set(instance, 2000), NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    n = bacfile_write(file_instance, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Test_Cert_Write_Fail = ca_active;
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    Test_Cert_Write_Fail = NULL;
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Network_Port_Max_BVLC_Length_Accepted(instance), 1600, NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);

    /* the live files have their data, so the activation is not incomplete */
    zassert_false(bacfile_pathname_file_exists(apply), NULL);

    /* a missing dirty file never truncates the active file */
    Test_Cert_Mem[3].exists = false;
    Test_Cert_Mem[3].len = 0;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);

    /* an active PEM that cannot be read cannot be backed up, so nothing
       is written before the activation fails */
    Test_Cert_Mem[2].exists = false;
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    Test_Cert_Mem[2].exists = true;
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);

    /* a failed discard keeps the changes pending (both single and bulk) */
    Test_Cert_Write_Fail = ca_dirty;
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    Network_Port_Changes_Discard();
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
    Test_Cert_Write_Fail = NULL;
    Network_Port_Changes_Discard();
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[3].len, sizeof(ca_old) - 1, NULL);

    /* A discard and its rollback can both fail, and leave an incomplete
       dirty file. It does not become a live file. */
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Test_Cert_Write_Cut = ca_dirty;
    Network_Port_Changes_Pending_Discard(instance);
    Test_Cert_Write_Cut = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[3].len, 1, NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    /* after a complete discard, an activation is possible again */
    Network_Port_Changes_Pending_Discard(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[3].len, sizeof(ca_old) - 1, NULL);

    /* both staged files and pending SC parameters apply together and
       clear Changes_Pending */
    zassert_true(
        Network_Port_Max_BVLC_Length_Accepted_Dirty_Set(instance, 2000), NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Network_Port_Max_BVLC_Length_Accepted(instance), 2000, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_new) - 1, NULL);

    /* clearing an issuer certificate to File_Size = 0 removes it on
       activation and reloads the datalink (135-2024 12.56.101, AB.7.4.1.3).
       A second issuer certificate stays, because the datalink needs one. */
    zassert_equal(
        bacfile_create(BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE),
        BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE, NULL);
    zassert_true(
        bacfile_pathname_set(BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE, ca2_dirty),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(
            instance, 1, BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, ca2_active),
        NULL);
    n = bacfile_pathname_write(ca2_active, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    n = bacfile_pathname_write(ca2_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    zassert_true(bacfile_file_size_set(ca_instance, 0), NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(Test_Cert_Mem[2].exists, NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);

    /* an existing 0-byte issuer slot does not block activating an
       operational certificate update */
    n = bacfile_write(file_instance, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(old_cert) - 1, NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);

    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(
            instance, 1, BACNET_MAX_INSTANCE),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, NULL), NULL);
    zassert_true(bacfile_pathname_file_delete(ca2_active), NULL);
    zassert_true(bacfile_pathname_file_delete(ca2_dirty), NULL);

    /* File instance 0 is a valid operational certificate.
       135-2024 Clause 12. An unset issuer slot stays 4194303. */
    zassert_equal(
        Network_Port_Issuer_Certificate_File(instance, 1), BACNET_MAX_INSTANCE,
        NULL);
    file_instance = bacfile_create(0);
    zassert_equal(file_instance, 0, NULL);
    zassert_true(bacfile_pathname_set(0, dirty), NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(instance, 0), NULL);
    n = bacfile_write(0, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);

    /* A write past the designed limit fails and leaves the file. */
    zassert_equal(bacfile_capacity(0), 65536U, NULL);
    {
        BACNET_ATOMIC_WRITE_FILE_DATA awf_data = { 0 };
        uint8_t one = 0x61;

        awf_data.object_instance = 0;
        awf_data.type.stream.fileStartPosition = 65536;
        octetstring_init(&awf_data.fileData[0], &one, 1);
        zassert_false(bacfile_write_stream_data(&awf_data), NULL);
        zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);
    }
    /* An already oversized dirty file cannot be activated.
       Discard replaces it with the active PEM. */
    memset(Test_Cert_Mem[1].data, 0x5A, TEST_CERT_OVERSIZE);
    Test_Cert_Mem[1].len = TEST_CERT_OVERSIZE;
    Test_Cert_Mem[1].exists = true;
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    /* A failed discard restores the oversized dirty bytes. */
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Test_Cert_Write_Fail = ca_dirty;
    Network_Port_Changes_Pending_Discard(instance);
    Test_Cert_Write_Fail = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, TEST_CERT_OVERSIZE, NULL);
    zassert_equal(Test_Cert_Mem[1].data[0], 0x5A, NULL);
    zassert_equal(Test_Cert_Mem[1].data[TEST_CERT_OVERSIZE - 1], 0x5A, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, new_cert, sizeof(new_cert) - 1), 0, NULL);

    /* A write-only dirty file is not a missing file. Discard fails
       before it overwrites the staged bytes. */
    n = bacfile_write(0, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Test_Cert_Mem[1].unreadable = true;
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, old_cert, sizeof(old_cert) - 1), 0, NULL);
    Test_Cert_Mem[1].unreadable = false;

    /* A failed discard removes the dirty file that it created. An empty
       dirty file would clear the active PEM on the next activation. */
    Test_Cert_Mem[1].exists = false;
    Test_Cert_Mem[1].len = 0;
    n = bacfile_write(ca_instance, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    Test_Cert_Write_Fail = ca_dirty;
    Network_Port_Changes_Pending_Discard(instance);
    Test_Cert_Write_Fail = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Test_Cert_Mem[1].exists, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);

    /* Discard still creates a missing dirty file from the active PEM. */
    Network_Port_Changes_Pending_Discard(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(Test_Cert_Mem[1].exists, NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, new_cert, sizeof(new_cert) - 1), 0, NULL);

    /* An empty staged operational certificate does not replace the live
       one, and the staged issuer certificate is not applied alone. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    n = bacfile_write(ca_instance, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    zassert_true(bacfile_file_size_set(0, 0), NULL);
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    /* without a live operational certificate there is nothing to protect */
    Test_Cert_Mem[0].len = 0;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_new) - 1, NULL);
    n = bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);

    /* The disk becomes full while a longer issuer certificate replaces
       the active one. The shorter operational certificate was already
       written, and the issuer file uses the space that it released.
       The rollback restores both active files. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    n = bacfile_write(0, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    n = bacfile_write(ca_instance, ca_long, sizeof(ca_long) - 1);
    zassert_equal(n, sizeof(ca_long) - 1, NULL);
    Test_Cert_Space = Test_Cert_Mem[0].len + Test_Cert_Mem[1].len +
        Test_Cert_Mem[2].len + Test_Cert_Mem[3].len;
    zassert_true(Network_Port_Changes_Pending_Set(instance, true), NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    Test_Cert_Space = 0;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);

    /* A private key can have the same pathname as the dirty file. Discard
       does not overwrite the key, and activation does not copy it. */
    n = bacfile_pathname_write(dirty, key, sizeof(key) - 1);
    zassert_equal(n, sizeof(key) - 1, NULL);
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, dirty), NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(key) - 1, NULL);
    zassert_equal(memcmp(Test_Cert_Mem[1].data, key, sizeof(key) - 1), 0, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, new_cert, sizeof(new_cert) - 1), 0, NULL);

    /* One PEM file can hold the certificate and the private key. Discard
       does not copy the key into the readable dirty file, and activation
       does not overwrite the key. */
    filename_denied_path_clear();
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, active), NULL);
    n = bacfile_pathname_write(active, key, sizeof(key) - 1);
    zassert_equal(n, sizeof(key) - 1, NULL);
    n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, old_cert, sizeof(old_cert) - 1), 0, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(key) - 1, NULL);
    zassert_equal(memcmp(Test_Cert_Mem[0].data, key, sizeof(key) - 1), 0, NULL);

    /* A different pathname, such as a hard link, can name the same file.
       The key is protected when it is an alias of the active file. */
    Test_Cert_Alias = "certs/key-link.pem";
    Test_Cert_Alias_Index = 0;
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, Test_Cert_Alias),
        NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, old_cert, sizeof(old_cert) - 1), 0, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(key) - 1, NULL);
    zassert_equal(memcmp(Test_Cert_Mem[0].data, key, sizeof(key) - 1), 0, NULL);
    /* The alias cannot be found when the key pathname is not readable. The
       copy is refused, and the key does not reach the dirty file. */
    Test_Cert_Alias = NULL;
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[1].data, old_cert, sizeof(old_cert) - 1), 0, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(key) - 1, NULL);
    zassert_equal(memcmp(Test_Cert_Mem[0].data, key, sizeof(key) - 1), 0, NULL);
    Test_Cert_Alias = "certs/key-link.pem";
    /* the key is protected when it is an alias of the dirty file */
    Test_Cert_Alias_Index = 1;
    n = bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    n = bacfile_pathname_write(Test_Cert_Alias, key, sizeof(key) - 1);
    zassert_equal(n, sizeof(key) - 1, NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(key) - 1, NULL);
    zassert_equal(memcmp(Test_Cert_Mem[1].data, key, sizeof(key) - 1), 0, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    Test_Cert_Alias = NULL;
    /* the discard succeeds when the key is not one of these files */
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, NULL), NULL);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);

    /* A combined PEM can hold the key that is also in a separate key file.
       The files are different, so discard looks for the key in the data. */
    for (i = 0; i < ARRAY_SIZE(key_labels); i++) {
        snprintf(
            combined, sizeof(combined),
            "CERT\n-----BEGIN %s-----\nAA\n-----END %s-----\n", key_labels[i],
            key_labels[i]);
        n = bacfile_pathname_write(
            active, (const uint8_t *)combined, (uint32_t)strlen(combined));
        zassert_equal(n, strlen(combined), NULL);
        n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
        zassert_equal(n, sizeof(old_cert) - 1, NULL);
        Network_Port_Changes_Pending_Discard(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
        zassert_equal(
            memcmp(Test_Cert_Mem[1].data, old_cert, sizeof(old_cert) - 1), 0,
            NULL);
        /* An activation does not replace a live file with a key. The backup
           of that file could be readable for other users. */
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[0].len, strlen(combined), NULL);
        /* A staged PEM with a key does not become the live file, because
           the next startup would refuse it. A discard removes it. */
        n = bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);
        zassert_equal(n, sizeof(new_cert) - 1, NULL);
        n = bacfile_pathname_write(
            dirty, (const uint8_t *)combined, (uint32_t)strlen(combined));
        zassert_equal(n, strlen(combined), NULL);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
        Network_Port_Changes_Pending_Set(instance, false);
        zassert_false(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);
    }

    /* The datalink needs one issuer certificate. Activation does not clear
       the last one, also when the file holds only NUL characters. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    Network_Port_Changes_Pending_Set(instance, false);
    for (i = 0; i < 2; i++) {
        zassert_true(bacfile_pathname_file_size_set(ca_dirty, 0), NULL);
        if (i == 1) {
            n = bacfile_pathname_write(ca_dirty, nul_data, sizeof(nul_data));
            zassert_equal(n, sizeof(nul_data), NULL);
        }
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    }
    /* one of two issuer certificates can be cleared, but not both */
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(
            instance, 1, BSC_ISSUER_CERTIFICATE_FILE_2_INSTANCE),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, ca2_active),
        NULL);
    n = bacfile_pathname_write(ca2_active, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_Changes_Pending_Set(instance, false);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(bacfile_pathname_file_size_set(ca_dirty, 0), NULL);
    zassert_true(bacfile_pathname_file_size_set(ca2_dirty, 0), NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(Test_Cert_Mem[4].len, sizeof(ca_new) - 1, NULL);
    n = bacfile_pathname_write(ca2_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);
    zassert_equal(Test_Cert_Mem[4].len, sizeof(ca_new) - 1, NULL);
    /* An issuer File object without an active pathname is used directly.
       It is not staged, and the other issuer can be cleared. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, NULL), NULL);
    /* only NUL characters in the direct file are not a certificate */
    zassert_true(bacfile_pathname_file_size_set(ca2_dirty, 0), NULL);
    n = bacfile_pathname_write(ca2_dirty, nul_data, sizeof(nul_data));
    zassert_equal(n, sizeof(nul_data), NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    n = bacfile_pathname_write(ca2_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);

    /* The File object callbacks can use a different storage than the local
       file callbacks. The file that is used directly is read with the File
       object callbacks, as the datalink does. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    zassert_true(bacfile_pathname_file_delete(ca2_dirty), NULL);
    bacfile_file_size_callback_set(test_cert_other_size);
    bacfile_read_stream_data_callback_set(test_cert_other_read);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    bacfile_file_size_callback_set(test_cert_size);
    bacfile_read_stream_data_callback_set(test_cert_read);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);

    /* The datalink cannot start when it cannot read a configured issuer
       certificate. The activation fails before a write, also when another
       issuer certificate has data. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    n = bacfile_pathname_write(ca_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    bacfile_file_size_callback_set(test_cert_other_size);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    bacfile_file_size_callback_set(test_cert_size);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    /* an empty file is not a read failure */
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_new, sizeof(ca_new) - 1), 0, NULL);
    zassert_true(bacfile_pathname_file_size_set(ca_dirty, 0), NULL);

    /* The file that is used directly can be a link to the live file of the
       staged slot. Clearing that slot would clear both. */
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    Test_Cert_Alias = ca2_dirty;
    Test_Cert_Alias_Index = 2;
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    /* Two live issuer files can be links to one file. The second write
       would clear the certificate that the first write stored. */
    Test_Cert_Alias = ca2_active;
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, ca2_active),
        NULL);
    n = bacfile_pathname_write(ca_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    zassert_true(bacfile_pathname_file_size_set(ca2_dirty, 0), NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    /* the same certificate in both slots is not a conflict */
    n = bacfile_pathname_write(ca2_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_new) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_new, sizeof(ca_new) - 1), 0, NULL);
    Test_Cert_Alias = NULL;
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, NULL), NULL);

    /* only NUL characters do not replace the operational certificate, also
       when the live file is empty */
    for (i = 0; i < 2; i++) {
        n = bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);
        zassert_equal(n, sizeof(new_cert) - 1, NULL);
        if (i == 1) {
            zassert_true(bacfile_pathname_file_size_set(active, 0), NULL);
        }
        n = bacfile_pathname_write(dirty, nul_data, sizeof(nul_data));
        zassert_equal(n, sizeof(nul_data), NULL);
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_SC_Certificate_File_Reload_Set(instance, false);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
        zassert_equal(
            Test_Cert_Mem[0].len, (i == 0) ? sizeof(new_cert) - 1 : 0, NULL);
    }
    n = bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);

    /* The operational certificate can also be a file that is used directly.
       It can be a link to the live file of an issuer, so clearing that
       issuer would clear both. */
    zassert_true(
        Network_Port_Operational_Certificate_File_Path_Set(instance, NULL),
        NULL);
    n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    n = bacfile_pathname_write(ca2_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    zassert_true(bacfile_pathname_file_size_set(ca_dirty, 0), NULL);
    Test_Cert_Alias = dirty;
    Test_Cert_Alias_Index = 2;
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    /* the rollback can also fail, and then the startup restores the file */
    Test_Cert_Write_Cut = ca_active;
    Network_Port_Changes_Pending_Activate(instance);
    Test_Cert_Write_Cut = NULL;
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, 1, NULL);
    (void)Network_Port_SC_Certificate_Dirty_Files_Reset(instance);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    Test_Cert_Alias = NULL;
    /* the datalink cannot start when the certificate is empty */
    zassert_true(bacfile_pathname_file_size_set(dirty, 0), NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    /* an independent file with data is not changed */
    n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, 0, NULL);
    /* The operational certificate can use the File object of a staged issuer.
       The datalink then loads the live file of that issuer, so the issuer
       cannot be cleared. The File object callbacks can use a different
       storage, and do not show the live file. */
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(
            instance, Network_Port_Issuer_Certificate_File(instance, 0)),
        NULL);
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    bacfile_file_size_callback_set(test_cert_other_size);
    bacfile_read_stream_data_callback_set(test_cert_other_read);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    /* a new certificate replaces the live file for both */
    n = bacfile_pathname_write(ca_dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_new, sizeof(ca_new) - 1), 0, NULL);
    bacfile_file_size_callback_set(test_cert_size);
    bacfile_read_stream_data_callback_set(test_cert_read);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(instance, file_instance),
        NULL);

    /* without a staged file, no certificate is copied, so an empty file does
       not stop the activation of the other properties */
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 0, NULL), NULL);
    zassert_true(bacfile_pathname_file_size_set(dirty, 0), NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 0, ca_active),
        NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Path_Set(instance, active),
        NULL);

    /* The datalink loads the live certificate and not the staged one, for
       each protocol revision. */
    Test_Cert_Alias = "certs/key.pem";
    Test_Cert_Alias_Index = 3;
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, Test_Cert_Alias),
        NULL);
    n = bacfile_pathname_write(Test_Cert_Alias, key, sizeof(key) - 1);
    zassert_equal(n, sizeof(key) - 1, NULL);
    n = bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(n, sizeof(ca_old) - 1, NULL);
    n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    memset(&conf, 0, sizeof(conf));
    zassert_true(bsc_node_conf_fill_from_netport(&conf, NULL), NULL);
    zassert_true(conf.cert_chain_size >= sizeof(new_cert) - 1, NULL);
    zassert_equal(
        memcmp(conf.cert_chain, new_cert, sizeof(new_cert) - 1), 0, NULL);
    bsc_node_conf_cleanup(&conf);
    Test_Cert_Alias = NULL;

    /* An activation and its rollback can both fail. The next discard or
       activation restores the live files first. It fails, and does not
       change the dirty files, when that is not possible. */
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, NULL), NULL);
    for (i = 0; i < 2; i++) {
        n = bacfile_pathname_write(active, old_cert, sizeof(old_cert) - 1);
        zassert_equal(n, sizeof(old_cert) - 1, NULL);
        n = bacfile_pathname_write(dirty, new_cert, sizeof(new_cert) - 1);
        zassert_equal(n, sizeof(new_cert) - 1, NULL);
        n = bacfile_pathname_write(ca_dirty, ca_new, sizeof(ca_new) - 1);
        zassert_equal(n, sizeof(ca_new) - 1, NULL);
        Test_Cert_Write_Cut = active;
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[0].len, 1, NULL);
        zassert_true(bacfile_pathname_file_exists(apply), NULL);
        Network_Port_Changes_Pending_Discard(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[1].len, sizeof(new_cert) - 1, NULL);
        zassert_true(bacfile_pathname_file_exists(apply), NULL);
        Test_Cert_Write_Cut = NULL;
        if (i == 0) {
            Network_Port_Changes_Pending_Discard(instance);
            zassert_equal(Test_Cert_Mem[0].len, sizeof(old_cert) - 1, NULL);
            zassert_equal(Test_Cert_Mem[1].len, sizeof(old_cert) - 1, NULL);
        } else {
            /* the certificate of this activation, and not of the last one */
            n = bacfile_pathname_write(dirty, ca_new, sizeof(ca_new) - 1);
            zassert_equal(n, sizeof(ca_new) - 1, NULL);
            Network_Port_Changes_Pending_Activate(instance);
            zassert_equal(Test_Cert_Mem[0].len, sizeof(ca_new) - 1, NULL);
        }
        zassert_false(Network_Port_Changes_Pending(instance), NULL);
        zassert_false(bacfile_pathname_file_exists(apply), NULL);
    }

    /* An activation can write a live file, and then fail to sync and to
       restore it. The datalink did not load the new file yet, so the next
       activation requests a reload. */
    n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    zassert_equal(n, sizeof(old_cert) - 1, NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Test_Cert_Sync_Fail = active;
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(old_cert) - 1, NULL);
    zassert_true(bacfile_pathname_file_exists(apply), NULL);
    /* the retry also syncs the file */
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(bacfile_pathname_file_exists(apply), NULL);
    Test_Cert_Sync_Fail = NULL;
    Test_Cert_Write_Fail = NULL;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_false(bacfile_pathname_file_exists(apply), NULL);
    zassert_false(Test_Cert_Apply_Unsafe, NULL);
    /* The backup can be removed before the retry. The live file then already
       has the new data, but the datalink did not load it. The retry syncs the
       file, and requests a reload. */
    n = bacfile_pathname_write(dirty, ca_new, sizeof(ca_new) - 1);
    zassert_equal(n, sizeof(ca_new) - 1, NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Test_Cert_Sync_Fail = active;
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(ca_new) - 1, NULL);
    /* this removal is complete in the storage */
    Test_Cert_Apply_Stored = 0;
    zassert_true(bacfile_pathname_file_delete(apply), NULL);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_false(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    Test_Cert_Sync_Fail = NULL;
    Test_Cert_Write_Fail = NULL;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(ca_new) - 1, NULL);
    /* When the backup is empty but not stored, a rollback is not safe. The
       new live files stay, and the next activation stores the empty file. */
    n = bacfile_pathname_write(dirty, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    Network_Port_SC_Certificate_File_Reload_Set(instance, false);
    Test_Cert_Clear_Fail = active;
    for (i = 0; i < 2; i++) {
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_true(Network_Port_SC_Certificate_File_Reload(instance), NULL);
        zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    }
    Test_Cert_Clear_Fail = NULL;
    Test_Cert_Write_Cut = NULL;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    zassert_false(bacfile_pathname_file_exists(apply), NULL);
    zassert_false(Test_Cert_Apply_Unsafe, NULL);
    /* The process can stop before the file of the activation is complete. No
       live file is changed then, so a discard is possible. */
    n = bacfile_pathname_write(apply, (const uint8_t *)"BACnet/SC", 9);
    zassert_equal(n, 9, NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Discard(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    n = bacfile_pathname_write(dirty, new_cert, sizeof(new_cert) - 1);
    zassert_equal(n, sizeof(new_cert) - 1, NULL);
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);

    /* The process can stop after a shorter operational certificate released
       the space that a longer issuer certificate now uses. On a full disk,
       the recovery restores the issuer certificate first. */
    Test_Cert_Apply_Stored = 0;
    bacfile_pathname_write(active, ca_long, sizeof(ca_long) - 1);
    bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
    bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    zassert_equal(
        bacfile_write(ca_instance, new_cert, sizeof(new_cert) - 1),
        sizeof(new_cert) - 1, NULL);
    Test_Cert_Space = Test_Cert_Mem[0].len + Test_Cert_Mem[1].len +
        Test_Cert_Mem[2].len + Test_Cert_Mem[3].len + Test_Cert_Mem[4].len +
        Test_Cert_Mem[5].len;
    Test_Cert_Sync_Fail = ca_active;
    Network_Port_Changes_Pending_Set(instance, true);
    Network_Port_Changes_Pending_Activate(instance);
    zassert_true(Network_Port_Changes_Pending(instance), NULL);
    zassert_true(bacfile_pathname_file_exists(apply), NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(new_cert) - 1, NULL);
    Test_Cert_Sync_Fail = NULL;
    Test_Cert_Write_Fail = NULL;
    bacfile_pathname_write(active, old_cert, sizeof(old_cert) - 1);
    (void)Network_Port_SC_Certificate_Dirty_Files_Reset(instance);
    zassert_false(bacfile_pathname_file_exists(apply), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(ca_long) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[0].data, ca_long, sizeof(ca_long) - 1), 0, NULL);
    zassert_equal(Test_Cert_Mem[2].len, sizeof(ca_old) - 1, NULL);
    zassert_equal(
        memcmp(Test_Cert_Mem[2].data, ca_old, sizeof(ca_old) - 1), 0, NULL);
    Test_Cert_Space = 0;
    bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 1);

    /* On a full disk, a write can store only the first octets of the new
       certificate. These can be the same as the old certificate, but are
       possibly not in the storage. The backup stays until they are synced. */
    Test_Cert_Apply_Stored = 0;
    bacfile_pathname_write(dirty, new_cert, sizeof(new_cert) - 1);
    bacfile_pathname_write(active, new_cert, sizeof(new_cert) - 2);
    bacfile_pathname_write(ca_active, ca_old, sizeof(ca_old) - 1);
    bacfile_write(ca_instance, ca_old, sizeof(ca_old) - 1);
    for (i = 0; i < 2; i++) {
        Test_Cert_Space = Test_Cert_Mem[0].len + Test_Cert_Mem[1].len +
            Test_Cert_Mem[2].len + Test_Cert_Mem[3].len + Test_Cert_Mem[4].len +
            Test_Cert_Mem[5].len;
        Test_Cert_Sync_Fail = (i == 0) ? active : NULL;
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 2, NULL);
        zassert_equal(bacfile_pathname_file_exists(apply), (i == 0), NULL);
        Test_Cert_Write_Fail = NULL;
    }
    Test_Cert_Space = 0;
    Network_Port_Changes_Pending_Activate(instance);
    zassert_false(Network_Port_Changes_Pending(instance), NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);

    /* The activation does not remove another file that has the pathname of
       its mark, such as the private key. */
    for (i = 0; i < 2; i++) {
        if (i == 1) {
            zassert_true(
                Network_Port_Certificate_Key_File_Path_Set(instance, apply),
                NULL);
        }
        n = bacfile_pathname_write(apply, key, (i == 0) ? sizeof(key) - 1 : 1);
        zassert_equal(n, (i == 0) ? sizeof(key) - 1 : 1, NULL);
        n = bacfile_pathname_write(dirty, old_cert, sizeof(old_cert) - 1);
        zassert_equal(n, sizeof(old_cert) - 1, NULL);
        Network_Port_Changes_Pending_Set(instance, true);
        Network_Port_Changes_Pending_Activate(instance);
        zassert_true(Network_Port_Changes_Pending(instance), NULL);
        zassert_true(bacfile_pathname_file_exists(apply), NULL);
        zassert_false(
            Network_Port_SC_Certificate_Dirty_Files_Reset(instance), NULL);
        zassert_true(bacfile_pathname_file_exists(apply), NULL);
        zassert_equal(Test_Cert_Mem[TEST_CERT_MEM_APPLY].data[0], key[0], NULL);
        zassert_equal(Test_Cert_Mem[0].len, sizeof(new_cert) - 1, NULL);
    }
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, NULL), NULL);

    bacfile_port_init();
    bacfile_cleanup();
    filename_denied_path_clear();
#endif /* BACDL_BSC */
    Network_Port_Cleanup();
}

/**
 * @brief A certificate pathname can be longer than a hub URI.
 */
static void test_network_port_sc_certificate_path_length(void)
{
#ifdef BACDL_BSC
    const uint32_t instance = 1234;
    char path[257] = { 0 };

    filename_denied_path_clear();
    Network_Port_Init();
    zassert_true(Network_Port_Object_Instance_Number_Set(0, instance), NULL);
    zassert_true(Network_Port_Type_Set(instance, PORT_TYPE_BSC), NULL);
    memset(path, 'a', 255);
    zassert_true(
        Network_Port_Operational_Certificate_File_Path_Set(instance, path),
        NULL);
    zassert_equal(
        strcmp(Network_Port_Operational_Certificate_File_Path(instance), path),
        0, NULL);
    path[0] = 'b';
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(instance, 1, path), NULL);
    zassert_equal(
        strcmp(Network_Port_Issuer_Certificate_File_Path(instance, 1), path), 0,
        NULL);
    path[0] = 'c';
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(instance, path), NULL);
    zassert_true(filename_path_denied(path), NULL);
    /* too long */
    path[255] = 'd';
    zassert_false(
        Network_Port_Operational_Certificate_File_Path_Set(instance, path),
        NULL);
    filename_denied_path_clear();
    Network_Port_Cleanup();
#endif
}

/**
 * @brief Two ports can use the same File object. Each port loads the
 *  certificates from its own slots.
 */
static void test_network_port_sc_certificate_port_scope(void)
{
#if defined(BACDL_BSC) && (BACNET_NETWORK_PORTS_MAX > 1)
    const uint32_t port = 1234;
    const uint32_t other_port = 4321;
    const uint32_t cert_file = 54;
    const uint32_t ca_file = 55;
    const uint32_t other_file = 56;
    unsigned i = 0;
    const uint8_t cert[] = "FILE-CERT";
    const uint8_t ca[] = "FILE-CA";
    const uint8_t other_cert[] = "OTHER-PORT-CERT";
    const uint8_t other_ca[] = "OTHER-PORT-CA";
    const uint8_t key[] = "PRIVATE-KEY";
    BSC_NODE_CONF conf;

    memset(Test_Cert_Mem, 0, sizeof(Test_Cert_Mem));
    Test_Cert_Mem[0].name = "certs/file_cert.pem";
    Test_Cert_Mem[1].name = "certs/file_ca.pem";
    Test_Cert_Mem[2].name = "certs/other_cert.pem";
    Test_Cert_Mem[3].name = "certs/other_ca.pem";
    Test_Cert_Mem[4].name = "certs/port_key.pem";
    Test_Cert_Write_Fail = NULL;
    Test_Cert_Space = 0;
    Test_Cert_Alias = NULL;
    filename_denied_path_clear();
    Network_Port_Init();
    bacfile_init();
    bacfile_file_size_callback_set(test_cert_size);
    bacfile_read_stream_data_callback_set(test_cert_read);
    bacfile_local_file_size_callback_set(test_cert_size_get);
    bacfile_local_file_exists_callback_set(test_cert_exists);
    bacfile_local_read_stream_data_callback_set(test_cert_read);
    bacfile_local_write_stream_data_callback_set(test_cert_write);
    zassert_equal(
        bacfile_pathname_write(Test_Cert_Mem[0].name, cert, sizeof(cert) - 1),
        sizeof(cert) - 1, NULL);
    zassert_equal(
        bacfile_pathname_write(Test_Cert_Mem[1].name, ca, sizeof(ca) - 1),
        sizeof(ca) - 1, NULL);
    zassert_equal(
        bacfile_pathname_write(
            Test_Cert_Mem[2].name, other_cert, sizeof(other_cert) - 1),
        sizeof(other_cert) - 1, NULL);
    zassert_equal(
        bacfile_pathname_write(
            Test_Cert_Mem[3].name, other_ca, sizeof(other_ca) - 1),
        sizeof(other_ca) - 1, NULL);
    zassert_equal(
        bacfile_pathname_write(Test_Cert_Mem[4].name, key, sizeof(key) - 1),
        sizeof(key) - 1, NULL);
    zassert_equal(bacfile_create(cert_file), cert_file, NULL);
    zassert_equal(bacfile_create(ca_file), ca_file, NULL);
    zassert_true(bacfile_pathname_set(cert_file, Test_Cert_Mem[0].name), NULL);
    zassert_true(bacfile_pathname_set(ca_file, Test_Cert_Mem[1].name), NULL);

    zassert_true(Network_Port_Object_Instance_Number_Set(0, port), NULL);
    zassert_true(Network_Port_Object_Instance_Number_Set(1, other_port), NULL);
    zassert_true(Network_Port_Type_Set(port, PORT_TYPE_BSC), NULL);
    zassert_true(Network_Port_Type_Set(other_port, PORT_TYPE_BSC), NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(port, cert_file), NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(port, 0, ca_file), NULL);
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(port, Test_Cert_Mem[4].name),
        NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(other_port, cert_file),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(other_port, 0, ca_file), NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Path_Set(
            other_port, Test_Cert_Mem[2].name),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(
            other_port, 0, Test_Cert_Mem[3].name),
        NULL);

    /* this port has no live pathname, so it uses the File objects */
    memset(&conf, 0, sizeof(conf));
    zassert_true(bsc_node_conf_fill_from_netport(&conf, NULL), NULL);
    zassert_true(conf.cert_chain_size >= sizeof(cert) - 1, NULL);
    zassert_equal(memcmp(conf.cert_chain, cert, sizeof(cert) - 1), 0, NULL);
    zassert_true(conf.ca_cert_chain_size >= sizeof(ca) - 1, NULL);
    zassert_equal(memcmp(conf.ca_cert_chain, ca, sizeof(ca) - 1), 0, NULL);
    bsc_node_conf_cleanup(&conf);
    /* The other port cannot use these files as dirty files. A reset would
       remove, and a discard would replace, the live files of this port. The
       File object can be the same, or only its pathname. */
    bacfile_local_file_delete_callback_set(test_cert_delete);
    bacfile_local_file_rename_callback_set(test_cert_rename);
    bacfile_local_file_sync_callback_set(test_cert_sync);
    zassert_equal(bacfile_create(other_file), other_file, NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(
            other_port, 0, BACNET_MAX_INSTANCE),
        NULL);
    for (i = 0; i < 2; i++) {
        if (i == 1) {
            zassert_true(
                bacfile_pathname_set(other_file, Test_Cert_Mem[0].name), NULL);
            zassert_true(
                Network_Port_Operational_Certificate_File_Set(
                    other_port, other_file),
                NULL);
        }
        zassert_false(
            Network_Port_SC_Certificate_Dirty_Files_Reset(other_port), NULL);
        zassert_true(Test_Cert_Mem[0].exists, NULL);
        zassert_true(Network_Port_Changes_Pending_Set(other_port, true), NULL);
        Network_Port_Changes_Pending_Discard(other_port);
        zassert_true(Network_Port_Changes_Pending(other_port), NULL);
        zassert_equal(Test_Cert_Mem[0].len, sizeof(cert) - 1, NULL);
        zassert_equal(
            memcmp(Test_Cert_Mem[0].data, cert, sizeof(cert) - 1), 0, NULL);
    }
    /* the other port can have its own dirty file */
    Test_Cert_Mem[5].name = "certs/other_cert.dirty";
    zassert_true(bacfile_pathname_set(other_file, Test_Cert_Mem[5].name), NULL);
    zassert_true(
        Network_Port_SC_Certificate_Dirty_Files_Reset(other_port), NULL);
    Network_Port_Changes_Pending_Discard(other_port);
    zassert_false(Network_Port_Changes_Pending(other_port), NULL);
    zassert_equal(Test_Cert_Mem[5].len, sizeof(other_cert) - 1, NULL);
    zassert_equal(Test_Cert_Mem[0].len, sizeof(cert) - 1, NULL);
    zassert_true(
        Network_Port_Operational_Certificate_File_Set(other_port, cert_file),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(other_port, 0, ca_file), NULL);
    /* A process that no BACnet client can write to has no dirty file. It
       starts with the live files. */
    zassert_true(
        Network_Port_Certificate_Key_File_Path_Set(
            other_port, Test_Cert_Mem[4].name),
        NULL);
    zassert_true(bacfile_pathname_set(cert_file, ""), NULL);
    zassert_true(bacfile_pathname_set(ca_file, ""), NULL);
    zassert_true(
        Network_Port_SC_Certificate_Dirty_Files_Reset(other_port), NULL);
    Network_Port_Changes_Pending_Set(other_port, false);
    zassert_true(bsc_cert_files_check(other_port), NULL);
    zassert_equal(bacfile_write(cert_file, key, sizeof(key) - 1), 0, NULL);
    zassert_true(bacfile_pathname_set(cert_file, Test_Cert_Mem[0].name), NULL);
    zassert_true(bacfile_pathname_set(ca_file, Test_Cert_Mem[1].name), NULL);
    /* the startup check does not use the files of the other port */
    Test_Cert_Mem[2].len = 0;
    Test_Cert_Mem[3].unreadable = true;
    zassert_true(bsc_cert_files_check(port), NULL);

    /* A second slot of the same port can use the same File object. That
       object holds staged data, so the slot uses the live PEM. */
    Test_Cert_Mem[3].unreadable = false;
    zassert_true(
        Network_Port_Issuer_Certificate_File_Path_Set(
            port, 1, Test_Cert_Mem[3].name),
        NULL);
    zassert_true(
        Network_Port_Issuer_Certificate_File_Set(port, 1, ca_file), NULL);
    memset(&conf, 0, sizeof(conf));
    zassert_true(bsc_node_conf_fill_from_netport(&conf, NULL), NULL);
    zassert_true(conf.ca_cert_chain_size >= sizeof(other_ca) - 1, NULL);
    zassert_equal(
        memcmp(conf.ca_cert_chain, other_ca, sizeof(other_ca) - 1), 0, NULL);
    bsc_node_conf_cleanup(&conf);

    bacfile_port_init();
    bacfile_cleanup();
    filename_denied_path_clear();
    Network_Port_Cleanup();
#endif
}

static void test_network_port_sc_status_encode_decode(void)
{
#ifdef BACDL_BSC
    unsigned count = 0;
    uint32_t instance = 0;
    bool status = false;
    BACNET_DATE_TIME ts = { { 2202, 5, 7, 3 }, { 12, 34, 22, 10 } };
    BACNET_HOST_N_PORT_DATA peer_address = { 1, "\xef\x00\x00\x10", 50001 };
    uint8_t peer_VMAC[BACNET_PEER_VMAC_LENGTH] = { 1, 2, 3, 4, 5, 6 };
    uint8_t peer_UUID[16] = { 0 };
    BACNET_HOST_N_PORT_DATA peer_address2 = { 1, "\xef\x00\x00\x10", 50002 };

    BACNET_READ_PROPERTY_DATA rpdata;
    BACNET_OBJECT_PROPERTY_VALUE object_value;
    BACNET_APPLICATION_DATA_VALUE value; /* for decode value data */
    uint8_t apdu[MAX_APDU];
    int len;
    int len2;
    char str[512];

    const char REQ_STR[] =
        "{1946/05/07-12:34:22.10, 239.0.0.16:50001, 1.2.3.4.5.6, "
        "00000000-0000-0000-0000-000000000000, 38, \"error details\"}";

    const char HUB_STATUS_STR[] = "{1946/05/07-12:34:22.10, "
                                  "239.0.0.16:50001, 1.2.3.4.5.6, "
                                  "00000000-0000-0000-0000-000000000000, 38, "
                                  "\"error details\"}";

    const char DIRECT_STATUS_STR[] =
        "{connect url, 3, 1946/05/07-12:34:22.10, 1946/05/07-12:34:22.10, "
        "239.0.0.16:50001, 1.2.3.4.5.6, 00000000-0000-0000-0000-000000000000, "
        "38, \"error message of direct status\"}";

    const char PRIMARY_HUB_STATUS[] =
        "{2, 1946/05/07-12:34:22.10, "
        "1946/05/07-12:34:22.10, 38, \"error message\"}";

    const char FAILOVER_HUB_STATUS[] =
        "{3, 1946/05/07-12:34:22.10, "
        "1946/05/07-12:34:22.10, 14, \"again error message\"}";

    Network_Port_Init();
    instance = 1234;
    status = Network_Port_Object_Instance_Number_Set(0, instance);
    zassert_true(status, NULL);
    count = Network_Port_Count();
    zassert_true(count > 0, NULL);

    rpdata.application_data = &apdu[0];
    rpdata.application_data_len = sizeof(apdu);
    rpdata.object_type = OBJECT_NETWORK_PORT;
    rpdata.object_instance = instance;

    object_value.object_type = rpdata.object_type;
    object_value.object_instance = rpdata.object_instance;
    object_value.value = &value;

    /* SC_Failed_Connection_Requests */
    count = Network_Port_SC_Failed_Connection_Requests_Count(instance);
    zassert_equal(count, 0, NULL);
    status = Network_Port_SC_Failed_Connection_Requests_Add(
        instance, &ts, &peer_address, peer_VMAC, peer_UUID,
        ERROR_CODE_VT_SESSION_ALREADY_CLOSED, "error details");
    zassert_true(status, NULL);
    count = Network_Port_SC_Failed_Connection_Requests_Count(instance);
    zassert_equal(count, 1, NULL);

    object_value.object_property = rpdata.object_property =
        PROP_SC_FAILED_CONNECTION_REQUESTS;

    if (property_list_bacnet_array_member(
            rpdata.object_type, rpdata.object_property)) {
        object_value.array_index = rpdata.array_index = 0;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);
        object_value.array_index = rpdata.array_index = 1;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);
    }
    object_value.array_index = rpdata.array_index = BACNET_ARRAY_ALL;
    len = Network_Port_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    len2 = bacapp_decode_known_property(
        apdu, len, &value, rpdata.object_type, rpdata.object_property);
    zassert_equal(len2, len, NULL);

    len = bacapp_snprintf_value(NULL, 0, &object_value);
    zassert_true((len > 0) && (len < sizeof(str) - 1), NULL);
    len2 = bacapp_snprintf_value(str, len + 1, &object_value);
    zassert_equal(len2, len, NULL);

    zassert_true(strncmp(str, REQ_STR, strlen(REQ_STR)) == 0, NULL);

#if BSC_CONF_HUB_FUNCTIONS_NUM != 0

    /* SC_Hub_Function_Connection_Status */
    count = Network_Port_SC_Hub_Function_Connection_Status_Count(instance);
    zassert_equal(count, 0, NULL);

    status = Network_Port_SC_Hub_Function_Connection_Status_Add(
        instance, BACNET_SC_CONNECTION_STATE_CONNECTED, &ts, &ts, &peer_address,
        peer_VMAC, peer_UUID, ERROR_CODE_VT_SESSION_ALREADY_CLOSED,
        "hided error message");
    zassert_true(status, NULL);

    status = Network_Port_SC_Hub_Function_Connection_Status_Add(
        instance, BACNET_SC_CONNECTION_STATE_FAILED_TO_CONNECT, &ts, &ts,
        &peer_address2, peer_VMAC, peer_UUID,
        ERROR_CODE_VT_SESSION_ALREADY_CLOSED, "error message of hub status");
    zassert_true(status, NULL);

    count = Network_Port_SC_Hub_Function_Connection_Status_Count(instance);
    zassert_equal(count, 2, NULL);

    object_value.object_property = rpdata.object_property =
        PROP_SC_HUB_FUNCTION_CONNECTION_STATUS;

    if (property_list_bacnet_array_member(
            rpdata.object_type, rpdata.object_property)) {
        object_value.array_index = rpdata.array_index = 0;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);

        // context (error: property is not BacArray)
        object_value.array_index = rpdata.array_index = 1;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);
    }

    len = bacapp_snprintf_value(NULL, 0, &object_value);
    zassert_true((len > 0) && (len < sizeof(str) - 1), NULL);
    len2 = bacapp_snprintf_value(str, len + 1, &object_value);
    zassert_equal(len2, len, NULL);

    zassert_true(
        strncmp(str, HUB_STATUS_STR, strlen(HUB_STATUS_STR)) == 0, NULL);

    /* SC_Primary_Hub_Connection_Status */
    status = Network_Port_SC_Primary_Hub_Connection_Status_Set(
        instance, BACNET_SC_CONNECTION_STATE_DISCONNECTED_WITH_ERRORS, &ts, &ts,
        ERROR_CODE_VT_SESSION_ALREADY_CLOSED, "error message");
    zassert_true(status, NULL);

    rpdata.array_index = BACNET_ARRAY_ALL;
    object_value.object_property = rpdata.object_property =
        PROP_SC_PRIMARY_HUB_CONNECTION_STATUS;

    // context
    len = Network_Port_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    len2 = bacapp_decode_known_property(
        apdu, len, &value, rpdata.object_type, rpdata.object_property);
    zassert_equal(len2, len, NULL);

    len = bacapp_snprintf_value(NULL, 0, &object_value);
    zassert_true((len > 0) && (len < sizeof(str) - 1), NULL);
    len2 = bacapp_snprintf_value(str, len + 1, &object_value);
    zassert_equal(len2, len, NULL);
    zassert_true(
        strncmp(str, PRIMARY_HUB_STATUS, strlen(PRIMARY_HUB_STATUS)) == 0,
        NULL);

    /* SC_Failover_Hub_Connection_Status */
    status = Network_Port_SC_Failover_Hub_Connection_Status_Set(
        instance, BACNET_SC_CONNECTION_STATE_FAILED_TO_CONNECT, &ts, &ts,
        ERROR_CODE_INVALID_TIME_STAMP, "again error message");
    zassert_true(status, NULL);

    object_value.object_property = rpdata.object_property =
        PROP_SC_FAILOVER_HUB_CONNECTION_STATUS;

    // context
    len = Network_Port_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    len2 = bacapp_decode_known_property(
        apdu, len, &value, rpdata.object_type, rpdata.object_property);
    zassert_equal(len2, len, NULL);

    len = bacapp_snprintf_value(NULL, 0, &object_value);
    zassert_true((len > 0) && (len < sizeof(str) - 1), NULL);
    len2 = bacapp_snprintf_value(str, len + 1, &object_value);
    zassert_equal(len2, len, NULL);
    zassert_true(
        strncmp(str, FAILOVER_HUB_STATUS, strlen(FAILOVER_HUB_STATUS)) == 0,
        NULL);

#endif /* BSC_CONF_HUB_FUNCTIONS_NUM!=0 */

#if BSC_CONF_HUB_CONNECTORS_NUM != 0

    /* SC_Hub_Function_Connection_Status */
    count = Network_Port_SC_Direct_Connect_Connection_Status_Count(instance);
    zassert_equal(count, 0, NULL);

    status = Network_Port_SC_Direct_Connect_Connection_Status_Add(
        instance, "connect url", BACNET_SC_CONNECTION_STATE_FAILED_TO_CONNECT,
        &ts, &ts, &peer_address, peer_VMAC, peer_UUID,
        ERROR_CODE_VT_SESSION_ALREADY_CLOSED, "error message of direct status");
    zassert_true(status, NULL);

    count = Network_Port_SC_Direct_Connect_Connection_Status_Count(instance);
    zassert_equal(count, 1, NULL);

    object_value.object_property = rpdata.object_property =
        PROP_SC_DIRECT_CONNECT_CONNECTION_STATUS;

    if (property_list_bacnet_array_member(
            rpdata.object_type, rpdata.object_property)) {
        object_value.array_index = rpdata.array_index = 0;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);
        object_value.array_index = rpdata.array_index = 1;
        len = Network_Port_Read_Property(&rpdata);
        zassert_not_equal(len, -1, NULL);
    }
    object_value.array_index = rpdata.array_index = BACNET_ARRAY_ALL;
    len = Network_Port_Read_Property(&rpdata);
    zassert_true(len > 0, NULL);

    len2 = bacapp_decode_known_property(
        apdu, len, &value, rpdata.object_type, rpdata.object_property);
    zassert_equal(len2, len, NULL);

    len = bacapp_snprintf_value(NULL, 0, &object_value);
    zassert_true((len > 0) && (len < sizeof(str) - 1), NULL);
    len2 = bacapp_snprintf_value(str, len + 1, &object_value);
    zassert_equal(len2, len, NULL);

    zassert_true(
        strncmp(str, DIRECT_STATUS_STR, strlen(DIRECT_STATUS_STR)) == 0, NULL);

#endif /* BSC_CONF_HUB_CONNECTORS_NUM!=0 */

#endif /* BACDL_BSC */

    Network_Port_Cleanup();
    return;
}

/**
 * @brief Test WriteProperty of the BBMD BDT, and the read-only BBMD FDT
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_bbmd_tables_write)
#else
static void test_network_port_bbmd_tables_write(void)
#endif
{
    const uint32_t object_instance = 1235;
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt[3] = { 0 };
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt_entry = { 0 };
    BACNET_IP_FOREIGN_DEVICE_TABLE_ENTRY fdt[3] = { 0 };
    BACNET_IP_ADDRESS fdt_address = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    int len = 0;
    uint8_t i;

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BIP);
    zassert_true(status, NULL);
    bvlc_broadcast_distribution_table_link_array(bdt, ARRAY_SIZE(bdt));
    status = Network_Port_BBMD_BD_Table_Set(object_instance, bdt);
    zassert_true(status, NULL);
    bvlc_foreign_device_table_link_array(fdt, ARRAY_SIZE(fdt));
    status = Network_Port_BBMD_FD_Table_Set(object_instance, fdt);
    zassert_true(status, NULL);

    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    /* BDT: filling every slot must work, including the first and last */
    wp_data.object_property = PROP_BBMD_BROADCAST_DISTRIBUTION_TABLE;
    wp_data.application_data_len = 0;
    for (i = 1; i <= ARRAY_SIZE(bdt); i++) {
        bvlc_address_set(&bdt_entry.dest_address, 192, 168, 1, i);
        bvlc_broadcast_distribution_mask_set(
            &bdt_entry.broadcast_mask, 255, 255, 255, 255);
        len = bvlc_broadcast_distribution_table_entry_encode(
            &wp_data.application_data[wp_data.application_data_len],
            &bdt_entry);
        wp_data.application_data_len += len;
    }
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_equal(
        bvlc_broadcast_distribution_table_valid_count(bdt), ARRAY_SIZE(bdt),
        NULL);
    zassert_equal(bdt[0].dest_address.address[3], 1, NULL);
    zassert_equal(bdt[2].dest_address.address[3], 3, NULL);

    /* BDT: a shorter list replaces the whole list */
    bvlc_address_set(&bdt_entry.dest_address, 10, 0, 0, 9);
    wp_data.application_data_len =
        bvlc_broadcast_distribution_table_entry_encode(
            wp_data.application_data, &bdt_entry);
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_equal(bvlc_broadcast_distribution_table_valid_count(bdt), 1, NULL);
    zassert_equal(bdt[0].dest_address.address[0], 10, NULL);

    /* BDT: an empty list clears the table */
    wp_data.application_data_len = 0;
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_equal(bvlc_broadcast_distribution_table_valid_count(bdt), 0, NULL);

    /* BDT: more entries than the capacity is rejected */
    for (i = 1; i <= ARRAY_SIZE(bdt) + 1; i++) {
        bvlc_address_set(&bdt_entry.dest_address, 192, 168, 1, i);
        len = bvlc_broadcast_distribution_table_entry_encode(
            &wp_data.application_data[wp_data.application_data_len],
            &bdt_entry);
        wp_data.application_data_len += len;
    }
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_RESOURCES, NULL);

    /* BDT: a truncated element is malformed */
    wp_data.error_class = ERROR_CLASS_DEVICE;
    wp_data.application_data_len = 3;
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_class, ERROR_CLASS_PROPERTY, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_INVALID_DATA_ENCODING, NULL);

    /* BDT: a BACnetLIST cannot be written by array index */
    wp_data.array_index = 1;
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_PROPERTY_IS_NOT_AN_ARRAY, NULL);
    wp_data.array_index = BACNET_ARRAY_ALL;

    /* FDT: read-only property, written by the BBMD on registration */
    bvlc_address_set(&fdt_address, 192, 168, 2, 1);
    status = bvlc_foreign_device_table_entry_add(fdt, &fdt_address, 60);
    zassert_true(status, NULL);
    wp_data.object_property = PROP_BBMD_FOREIGN_DEVICE_TABLE;
    wp_data.application_data_len = 0;
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_WRITE_ACCESS_DENIED, NULL);
    zassert_equal(bvlc_foreign_device_table_valid_count(fdt), 1, NULL);
    rp_data.object_type = OBJECT_NETWORK_PORT;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_BBMD_FOREIGN_DEVICE_TABLE;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = Network_Port_Read_Property(&rp_data);
    zassert_equal(len, bvlc_foreign_device_table_list_encode(NULL, fdt), NULL);
    zassert_true(len > 0, NULL);

    Network_Port_Cleanup();
}

/**
 * @brief Test that an empty BDT write clears the table of an IPv6 port
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_bip6_bdt_clear)
#else
static void test_network_port_bip6_bdt_clear(void)
#endif
{
    const uint32_t object_instance = 1236;
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt[2] = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    bool status = false;

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BIP6);
    zassert_true(status, NULL);
    bdt[0].valid = true;
    bdt[0].next = &bdt[1];
    bdt[1].valid = true;
    status = Network_Port_BBMD_IP6_BD_Table_Set(object_instance, bdt);
    zassert_true(status, NULL);

    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_BBMD_BROADCAST_DISTRIBUTION_TABLE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;
    wp_data.application_data_len = 0;
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_false(bdt[0].valid, NULL);
    zassert_false(bdt[1].valid, NULL);

    Network_Port_Cleanup();
}

/**
 * @brief Test that the IPv6 FDT property reads every valid linked entry
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_bip6_fdt_read)
#else
static void test_network_port_bip6_fdt_read(void)
#endif
{
    const uint32_t object_instance = 1238;
    BACNET_IP6_FOREIGN_DEVICE_TABLE_ENTRY fdt[3] = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    int len = 0;

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BIP6);
    zassert_true(status, NULL);
    bvlc6_foreign_device_table_link_array(&fdt[0], 3);
    fdt[0].valid = true;
    fdt[0].bip6_address.address[15] = 1;
    fdt[2].valid = true;
    fdt[2].bip6_address.address[15] = 2;
    status = Network_Port_BBMD_IP6_FD_Table_Set(object_instance, fdt);
    zassert_true(status, NULL);

    rp_data.object_type = OBJECT_NETWORK_PORT;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_BBMD_FOREIGN_DEVICE_TABLE;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    len = Network_Port_Read_Property(&rp_data);
    zassert_true(len > 0, NULL);
    zassert_equal(
        len,
        bvlc6_foreign_device_table_entry_encode(NULL, &fdt[0]) +
            bvlc6_foreign_device_table_entry_encode(NULL, &fdt[2]),
        NULL);

    Network_Port_Cleanup();
}

/**
 * @brief Test that a nonempty IPv6 BDT read from the property can be written
 *  back to the property
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(netport_tests, test_network_port_bip6_bdt_round_trip)
#else
static void test_network_port_bip6_bdt_round_trip(void)
#endif
{
    const uint32_t object_instance = 1237;
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt[3] = { 0 };
    BACNET_IP6_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt_entry = { 0 };
    BACNET_IP_BROADCAST_DISTRIBUTION_TABLE_ENTRY bdt4_entry = { 0 };
    BACNET_WRITE_PROPERTY_DATA wp_data = { 0 };
    BACNET_READ_PROPERTY_DATA rp_data = { 0 };
    uint8_t apdu[MAX_APDU] = { 0 };
    bool status = false;
    int apdu_len = 0;
    int len = 0;
    uint8_t i;

    Network_Port_Init();
    status = Network_Port_Object_Instance_Number_Set(0, object_instance);
    zassert_true(status, NULL);
    status = Network_Port_Type_Set(object_instance, PORT_TYPE_BIP6);
    zassert_true(status, NULL);
    bvlc6_broadcast_distribution_table_link_array(&bdt[0], 3);
    zassert_equal(bvlc6_broadcast_distribution_table_count(&bdt[0]), 3, NULL);
    status = Network_Port_BBMD_IP6_BD_Table_Set(object_instance, bdt);
    zassert_true(status, NULL);

    wp_data.object_type = OBJECT_NETWORK_PORT;
    wp_data.object_instance = object_instance;
    wp_data.object_property = PROP_BBMD_BROADCAST_DISTRIBUTION_TABLE;
    wp_data.array_index = BACNET_ARRAY_ALL;
    wp_data.priority = BACNET_NO_PRIORITY;

    /* write two entries, with the 16-octet address and no broadcast mask */
    for (i = 1; i <= 2; i++) {
        memset(&bdt_entry, 0, sizeof(bdt_entry));
        bdt_entry.bip6_address.address[0] = 0xFF;
        bdt_entry.bip6_address.address[15] = i;
        bdt_entry.bip6_address.port = 47808 + i;
        len = bvlc6_broadcast_distribution_table_entry_encode(
            &wp_data.application_data[wp_data.application_data_len],
            &bdt_entry);
        wp_data.application_data_len += len;
    }
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_true(bdt[0].valid, NULL);
    zassert_true(bdt[1].valid, NULL);
    zassert_false(bdt[2].valid, NULL);
    zassert_equal(bdt[0].bip6_address.address[15], 1, NULL);
    zassert_equal(bdt[1].bip6_address.address[15], 2, NULL);
    zassert_equal(bdt[1].bip6_address.port, 47810, NULL);

    /* read the property, clear the table, and write the same value back */
    rp_data.object_type = OBJECT_NETWORK_PORT;
    rp_data.object_instance = object_instance;
    rp_data.object_property = PROP_BBMD_BROADCAST_DISTRIBUTION_TABLE;
    rp_data.array_index = BACNET_ARRAY_ALL;
    rp_data.application_data = apdu;
    rp_data.application_data_len = sizeof(apdu);
    apdu_len = Network_Port_Read_Property(&rp_data);
    zassert_equal(apdu_len, wp_data.application_data_len, NULL);
    wp_data.application_data_len = 0;
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_false(bdt[0].valid, NULL);
    memcpy(wp_data.application_data, apdu, apdu_len);
    wp_data.application_data_len = apdu_len;
    status = Network_Port_Write_Property(&wp_data);
    zassert_true(status, "error_code=%d", wp_data.error_code);
    zassert_true(bdt[0].valid, NULL);
    zassert_true(bdt[1].valid, NULL);
    zassert_false(bdt[2].valid, NULL);
    zassert_equal(bdt[0].bip6_address.address[0], 0xFF, NULL);
    zassert_equal(bdt[1].bip6_address.address[15], 2, NULL);
    zassert_equal(bdt[1].bip6_address.port, 47810, NULL);
    rp_data.application_data_len = sizeof(apdu);
    len = Network_Port_Read_Property(&rp_data);
    zassert_equal(len, apdu_len, NULL);

    /* more entries than the capacity is rejected */
    wp_data.application_data_len = 0;
    for (i = 1; i <= ARRAY_SIZE(bdt) + 1; i++) {
        bdt_entry.bip6_address.address[15] = i;
        len = bvlc6_broadcast_distribution_table_entry_encode(
            &wp_data.application_data[wp_data.application_data_len],
            &bdt_entry);
        wp_data.application_data_len += len;
    }
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(
        wp_data.error_code, ERROR_CODE_NO_SPACE_TO_WRITE_PROPERTY, NULL);

    /* a B/IP entry with a 4-octet address and mask is not a B/IPv6 entry */
    bvlc_address_set(&bdt4_entry.dest_address, 192, 168, 1, 1);
    bvlc_broadcast_distribution_mask_set(
        &bdt4_entry.broadcast_mask, 255, 255, 255, 255);
    wp_data.application_data_len =
        bvlc_broadcast_distribution_table_entry_encode(
            wp_data.application_data, &bdt4_entry);
    status = Network_Port_Write_Property(&wp_data);
    zassert_false(status, NULL);
    zassert_equal(wp_data.error_code, ERROR_CODE_VALUE_OUT_OF_RANGE, NULL);

    Network_Port_Cleanup();
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(netport_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
    ztest_test_suite(
        netport_tests, ztest_unit_test(test_network_port),
        ztest_unit_test(test_network_port_pending_param),
        ztest_unit_test(test_network_port_sc_direct_connect_accept_uri),
        ztest_unit_test(test_network_port_sc_certificates),
        ztest_unit_test(test_network_port_sc_certificate_dirty_file),
        ztest_unit_test(test_network_port_sc_certificate_path_length),
        ztest_unit_test(test_network_port_sc_certificate_port_scope),
        ztest_unit_test(test_network_port_sc_status_encode_decode),
        ztest_unit_test(test_network_port_name_description_write),
        ztest_unit_test(test_network_port_mstp_write_range),
        ztest_unit_test(test_network_port_fd_bbmd_address_write_none),
        ztest_unit_test(test_network_port_fd_bbmd_address_write_port_range),
        ztest_unit_test(test_network_port_bbmd_tables_write),
        ztest_unit_test(test_network_port_bip6_bdt_clear),
        ztest_unit_test(test_network_port_bip6_fdt_read),
        ztest_unit_test(test_network_port_bip6_bdt_round_trip));

    ztest_run_test_suite(netport_tests);
}
#endif
