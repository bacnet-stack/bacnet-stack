/**
 * @file
 * @brief Tests for the BACnet/IP interface address selection on Linux
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <zephyr/ztest.h>
#include <bacnet/datalink/bip.h>
#include "bacport.h"

/* getifaddrs() and freeifaddrs() are replaced by the fake list below:
   the definitions in this executable take precedence over the ones
   in the C library. */
#define FAKE_ENTRIES_MAX 8
struct fake_entry {
    struct ifaddrs ifa;
    char name[IF_NAMESIZE];
    struct sockaddr_storage addr;
    struct sockaddr_in netmask;
};
static struct fake_entry Fake_Entries[FAKE_ENTRIES_MAX];
static unsigned Fake_Count;
static bool Fake_Fail;
static int Fake_Lists_Open;

int getifaddrs(struct ifaddrs **ifap)
{
    unsigned i;

    if (Fake_Fail) {
        return -1;
    }
    for (i = 0; i < Fake_Count; i++) {
        Fake_Entries[i].ifa.ifa_next =
            (i + 1 < Fake_Count) ? &Fake_Entries[i + 1].ifa : NULL;
    }
    *ifap = Fake_Count ? &Fake_Entries[0].ifa : NULL;
    Fake_Lists_Open++;

    return 0;
}

void freeifaddrs(struct ifaddrs *ifa)
{
    (void)ifa;
    Fake_Lists_Open--;
}

static void fake_reset(void)
{
    memset(Fake_Entries, 0, sizeof(Fake_Entries));
    Fake_Count = 0;
    Fake_Fail = false;
    Fake_Lists_Open = 0;
    bip_cleanup();
    setenv("BACNET_IFACE", "eth0", 1);
}

static struct fake_entry *fake_add(const char *ifname)
{
    struct fake_entry *entry;

    zassert_true(Fake_Count < FAKE_ENTRIES_MAX, NULL);
    entry = &Fake_Entries[Fake_Count++];
    if (ifname) {
        snprintf(entry->name, sizeof(entry->name), "%s", ifname);
        entry->ifa.ifa_name = entry->name;
    }

    return entry;
}

static void
fake_add_ipv4(const char *ifname, const char *address, uint8_t prefix)
{
    struct fake_entry *entry = fake_add(ifname);
    struct sockaddr_in *sin = (struct sockaddr_in *)&entry->addr;
    uint32_t mask = (prefix == 0) ? 0 : (UINT32_MAX << (32 - prefix));

    sin->sin_family = AF_INET;
    sin->sin_addr.s_addr = inet_addr(address);
    entry->netmask.sin_family = AF_INET;
    entry->netmask.sin_addr.s_addr = htonl(mask);
    entry->ifa.ifa_addr = (struct sockaddr *)&entry->addr;
    entry->ifa.ifa_netmask = (struct sockaddr *)&entry->netmask;
}

static void fake_add_ipv6(const char *ifname)
{
    struct fake_entry *entry = fake_add(ifname);

    entry->addr.ss_family = AF_INET6;
    entry->ifa.ifa_addr = (struct sockaddr *)&entry->addr;
    entry->ifa.ifa_netmask = NULL;
}

/**
 * @brief Check what bip_set_interface() selected, and that the address,
 *  the broadcast address, the subnet prefix and bip_get_local_netmask()
 *  agree.
 * @param address expected address, or NULL when none is expected
 * @param broadcast expected broadcast address
 * @param prefix expected subnet prefix, 0 when none is expected
 */
static void
expect_interface(const char *address, const char *broadcast, uint8_t prefix)
{
    BACNET_IP_ADDRESS addr = { 0 };
    struct in_addr expected = { 0 };
    struct in_addr netmask = { 0 };
    int rv;

    bip_set_interface("eth0");
    zassert_equal(Fake_Lists_Open, 0, "getifaddrs() list not freed");

    bip_get_addr(&addr);
    if (address) {
        expected.s_addr = inet_addr(address);
    }
    zassert_mem_equal(addr.address, &expected.s_addr, 4, NULL);

    bip_get_broadcast_addr(&addr);
    expected.s_addr = inet_addr(broadcast);
    zassert_mem_equal(addr.address, &expected.s_addr, 4, NULL);

    zassert_equal(bip_get_subnet_prefix(), prefix, NULL);

    rv = bip_get_local_netmask(&netmask);
    zassert_equal(Fake_Lists_Open, 0, "getifaddrs() list not freed");
    if (address) {
        zassert_equal(rv, 0, NULL);
        expected.s_addr =
            htonl((prefix == 0) ? 0 : (UINT32_MAX << (32 - prefix)));
        zassert_equal(netmask.s_addr, expected.s_addr, NULL);
    } else {
        zassert_equal(rv, -1, NULL);
    }
}

static void test_routable_address_first(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "192.168.1.10", 24);
    fake_add_ipv4("eth0", "169.254.7.8", 16);
    expect_interface("192.168.1.10", "192.168.1.255", 24);
}

static void test_link_local_address_first(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "169.254.7.8", 16);
    fake_add_ipv4("eth0", "10.1.2.3", 22);
    expect_interface("10.1.2.3", "10.1.3.255", 22);
}

static void test_link_local_address_only(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "169.254.7.8", 16);
    expect_interface("169.254.7.8", "169.254.255.255", 16);
}

static void test_first_of_two_routable_addresses(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "172.16.0.5", 12);
    fake_add_ipv4("eth0", "192.168.2.2", 24);
    expect_interface("172.16.0.5", "172.31.255.255", 12);
}

static void test_no_ipv4_address(void)
{
    fake_reset();
    fake_add_ipv6("eth0");
    fake_add_ipv4("wlan0", "192.168.5.5", 24);
    expect_interface(NULL, "255.255.255.255", 0);
}

static void test_incomplete_entries_skipped(void)
{
    fake_reset();
    /* no address */
    fake_add("eth0");
    /* no netmask */
    fake_add_ipv4("eth0", "192.168.9.9", 24);
    Fake_Entries[Fake_Count - 1].ifa.ifa_netmask = NULL;
    /* no interface name */
    fake_add_ipv4(NULL, "192.168.8.8", 24);
    fake_add_ipv4("eth0", "192.168.1.10", 24);
    expect_interface("192.168.1.10", "192.168.1.255", 24);
}

static void test_labeled_routable_address(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "169.254.7.8", 16);
    fake_add_ipv4("eth0:1", "10.1.2.3", 22);
    expect_interface("10.1.2.3", "10.1.3.255", 22);
}

static void test_labeled_link_local_address_only(void)
{
    fake_reset();
    fake_add_ipv4("eth0:avahi", "169.254.7.8", 16);
    expect_interface("169.254.7.8", "169.254.255.255", 16);
}

static void test_other_interfaces_skipped(void)
{
    fake_reset();
    fake_add_ipv4("eth01", "192.168.3.3", 24);
    fake_add_ipv4("eth0.5", "192.168.4.4", 24);
    fake_add_ipv4("eth", "192.168.6.6", 24);
    fake_add_ipv4("eth0", "169.254.7.8", 16);
    expect_interface("169.254.7.8", "169.254.255.255", 16);
}

static void test_getifaddrs_fails(void)
{
    fake_reset();
    fake_add_ipv4("eth0", "192.168.1.10", 24);
    Fake_Fail = true;
    expect_interface(NULL, "255.255.255.255", 0);
}

void test_main(void)
{
    ztest_test_suite(
        bip_interface_test, ztest_unit_test(test_routable_address_first),
        ztest_unit_test(test_link_local_address_first),
        ztest_unit_test(test_link_local_address_only),
        ztest_unit_test(test_first_of_two_routable_addresses),
        ztest_unit_test(test_no_ipv4_address),
        ztest_unit_test(test_incomplete_entries_skipped),
        ztest_unit_test(test_labeled_routable_address),
        ztest_unit_test(test_labeled_link_local_address_only),
        ztest_unit_test(test_other_interfaces_skipped),
        ztest_unit_test(test_getifaddrs_fails));
    ztest_run_test_suite(bip_interface_test);
}
