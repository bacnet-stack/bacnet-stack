/**
 * @file
 * @brief LwIP BACnet/IP port checks for host-order UDP ports and subnet prefix
 * @copyright SPDX-License-Identifier: MIT
 */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "bacnet/bacdef.h"
#include "bacnet/datalink/bip.h"
#include "bacnet/datalink/bvlc.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/udp.h"

static struct udp_pcb Test_Pcb;
static u16_t Test_Bind_Port;
struct netif *netif_default;
const ip_addr_t ip_addr_any = { 0 };

u16_t lwip_htons(u16_t x)
{
    return (u16_t)(((x & 0x00ffU) << 8) | ((x & 0xff00U) >> 8));
}

u32_t lwip_htonl(u32_t x)
{
    return ((x & 0x000000ffUL) << 24) | ((x & 0x0000ff00UL) << 8) |
        ((x & 0x00ff0000UL) >> 8) | ((x & 0xff000000UL) >> 24);
}

struct udp_pcb *udp_new(void)
{
    return &Test_Pcb;
}

err_t udp_bind(struct udp_pcb *pcb, const ip_addr_t *ipaddr, u16_t port)
{
    (void)pcb;
    (void)ipaddr;
    Test_Bind_Port = port;

    return ERR_OK;
}

void udp_recv(struct udp_pcb *pcb, udp_recv_fn recv, void *recv_arg)
{
    (void)pcb;
    (void)recv;
    (void)recv_arg;
}

err_t udp_sendto(
    struct udp_pcb *pcb,
    struct pbuf *p,
    const ip_addr_t *dst_ip,
    u16_t dst_port)
{
    (void)pcb;
    (void)p;
    (void)dst_ip;
    (void)dst_port;

    return ERR_OK;
}

struct pbuf *pbuf_alloc(pbuf_layer layer, u16_t length, pbuf_type type)
{
    (void)layer;
    (void)length;
    (void)type;

    return NULL;
}

u8_t pbuf_free(struct pbuf *p)
{
    (void)p;

    return 0;
}

err_t pbuf_take(struct pbuf *buf, const void *dataptr, u16_t len)
{
    (void)buf;
    (void)dataptr;
    (void)len;

    return ERR_OK;
}

bool bvlc_address_copy(BACNET_IP_ADDRESS *dst, const BACNET_IP_ADDRESS *src)
{
    if (!dst || !src) {
        return false;
    }
    memcpy(dst, src, sizeof(*dst));

    return true;
}

int bvlc_handler(
    BACNET_IP_ADDRESS *addr,
    BACNET_ADDRESS *src,
    uint8_t *npdu,
    uint16_t npdu_len)
{
    (void)addr;
    (void)src;
    (void)npdu;
    (void)npdu_len;

    return 0;
}

int bvlc_send_pdu(
    const BACNET_ADDRESS *dest,
    const BACNET_NPDU_DATA *npdu_data,
    const uint8_t *pdu,
    unsigned pdu_len)
{
    (void)dest;
    (void)npdu_data;
    (void)pdu;
    (void)pdu_len;

    return 0;
}

void npdu_handler(BACNET_ADDRESS *src, uint8_t *pdu, uint16_t pdu_len)
{
    (void)src;
    (void)pdu;
    (void)pdu_len;
}

static void test_port_is_host_order(void)
{
    BACNET_IP_ADDRESS addr = { 0 };
    BACNET_IP_ADDRESS read_back = { 0 };

    addr.address[0] = 192;
    addr.address[1] = 168;
    addr.address[2] = 1;
    addr.address[3] = 200;
    addr.port = 0xBAC0;
    assert(bip_set_addr(&addr));
    assert(bip_get_port() == 0xBAC0);
    assert(bip_get_addr(&read_back));
    assert(read_back.port == 0xBAC0);
    assert(read_back.address[3] == 200);

    bip_set_port(0xBAC1);
    assert(bip_get_port() == 0xBAC1);
    assert(bip_get_addr(&read_back));
    assert(read_back.port == 0xBAC1);
}

static void test_bind_uses_host_order_port(void)
{
    bip_set_port(0xBAC0);
    Test_Bind_Port = 0;
    assert(bip_init(NULL));
    assert(Test_Bind_Port == 0xBAC0);
}

static void test_prefix_comes_from_default_netif(void)
{
    static struct netif test_netif;

    memset(&test_netif, 0, sizeof(test_netif));
    ip_addr_set_ip4_u32(&test_netif.netmask, lwip_htonl(0xFFFFFF00UL));
    netif_default = &test_netif;
    assert(bip_get_subnet_prefix() == 0);
    assert(bip_init(NULL));
    assert(bip_get_subnet_prefix() == 24);

    assert(bip_set_subnet_prefix(16));
    ip_addr_set_ip4_u32(&test_netif.netmask, lwip_htonl(0xFF000000UL));
    assert(bip_init(NULL));
    assert(bip_get_subnet_prefix() == 16);
    netif_default = NULL;
}

int main(void)
{
    test_port_is_host_order();
    test_prefix_comes_from_default_netif();
    test_bind_uses_host_order_port();

    return 0;
}
