## Port of BACnet/IP to LwIP 2.x

This LwIP BACnet/IP port uses a Makefile designed to be used from
the continuous integration pipeline. The container is configured with
Ubuntu Linux and uses APT to install liblwip-dev library and header files.
This build method ensures that the code is valid for the particular LwIP
library that is released with Ubuntu.

## Integration Hints

Set the IP address, the subnet prefix, and the UDP port before `bip_init()`.
The UDP port in `BACNET_IP_ADDRESS` is host byte order.
`bip_init()` reads the prefix from `netif_default` when the prefix is still zero.

```c
static uint8_t prefix_from_netmask(uint32_t mask)
{
    uint8_t prefix = 0;

    mask = lwip_ntohl(mask);
    while ((mask & 0x80000000UL) != 0) {
        prefix++;
        mask <<= 1;
    }
    if (mask != 0) {
        return 0;
    }

    return prefix;
}

static void bacnet_ip_from_netif(struct netif *nif)
{
    BACNET_IP_ADDRESS addr = { 0 };
    const ip4_addr_t *ip = netif_ip4_addr(nif);
    const ip4_addr_t *mask = netif_ip4_netmask(nif);
    uint32_t ip_host = lwip_ntohl(ip4_addr_get_u32(ip));
    uint32_t mask_host = lwip_ntohl(ip4_addr_get_u32(mask));
    uint32_t broadcast = (ip_host & mask_host) | ~mask_host;

    addr.address[0] = (uint8_t)(ip_host >> 24);
    addr.address[1] = (uint8_t)(ip_host >> 16);
    addr.address[2] = (uint8_t)(ip_host >> 8);
    addr.address[3] = (uint8_t)ip_host;
    addr.port = 0xBAC0;
    bip_set_addr(&addr);
    bip_set_port(0xBAC0);
    addr.address[0] = (uint8_t)(broadcast >> 24);
    addr.address[1] = (uint8_t)(broadcast >> 16);
    addr.address[2] = (uint8_t)(broadcast >> 8);
    addr.address[3] = (uint8_t)broadcast;
    bip_set_broadcast_addr(&addr);
    bip_set_subnet_prefix(prefix_from_netmask(ip4_addr_get_u32(mask)));
}
```
