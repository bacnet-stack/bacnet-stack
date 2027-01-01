/**
 * @file
 * @brief Initializes BACnet/IP interface (Linux).
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2005
 * @copyright SPDX-License-Identifier: GPL-2.0-or-later WITH GCC-exception-2.0
 */
#include <asm/types.h>
#include <netinet/ether.h>
#include <netinet/in.h>
#include <net/if.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <sys/types.h>
#include <unistd.h>
/* standard C */
#include <stdint.h> /* for standard integer types uint8_t etc. */
#include <stdbool.h> /* for the standard bool type. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <ifaddrs.h>
/* BACnet specific */
#include "bacnet/bacdcode.h"
#include "bacnet/bacint.h"
#include "bacnet/datalink/bip.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/basic/bbmd/h_bbmd.h"
#include "bacport.h"

/* unix sockets */
static int BIP_Socket = -1;
static int BIP_Broadcast_Socket = -1;

/* NOTE: we store address and port in network byte order
   since BACnet/IP uses network byte order for all address byte arrays
*/
/* port to use - stored here in network byte order */
/* Initialize to 0 - this will force initialization in demo apps */
static uint16_t BIP_Port;
/* broadcast destination port to use */
static uint16_t BIP_Broadcast_Port;
/* IP address - stored here in network byte order */
static struct in_addr BIP_Address;
/* IP broadcast address - stored here in network byte order */
static struct in_addr BIP_Broadcast_Addr;
/* IP netmask - stored here in network byte order */
static struct in_addr BIP_Netmask;
/* IP gateway - stored here in network byte order */
static struct in_addr BIP_Gateway_Addr;
/* broadcast binding mechanism */
static bool BIP_Broadcast_Binding_Address_Override;
static struct in_addr BIP_Broadcast_Binding_Address;
/* enable debugging */
static bool BIP_Debug = false;
/* interface name */
static char BIP_Interface_Name[IF_NAMESIZE] = { 0 };

/**
 * @brief Print the IPv4 address with debug info
 * @param str - debug info string
 * @param addr - IPv4 address
 */
static void debug_print_ipv4(
    const char *str,
    const struct in_addr *addr,
    const unsigned int port,
    const unsigned int count)
{
    if (BIP_Debug) {
        debug_fprintf(
            stderr, "BIP: %s %s:%hu (%u bytes)\n", str, inet_ntoa(*addr),
            ntohs(port), count);
        fflush(stderr);
    }
}

/**
 * @brief Return the active BIP socket.
 * @return The active BIP socket, or -1 if uninitialized.
 * @see bip_get_broadcast_socket
 */
int bip_get_socket(void)
{
    return BIP_Socket;
}

/**
 * @brief Return the active BIP Broadcast socket.
 * @return The active BIP Broadcast socket, or -1 if uninitialized.
 * @see bip_get_socket
 */
int bip_get_broadcast_socket(void)
{
    return BIP_Broadcast_Socket;
}

/**
 * @brief Enabled debug printing of BACnet/IPv4
 */
void bip_debug_enable(void)
{
    BIP_Debug = true;
}

/**
 * @brief Disalbe debug printing of BACnet/IPv4
 */
void bip_debug_disable(void)
{
    BIP_Debug = false;
}

/**
 * @brief Set the BACnet IPv4 UDP port number
 * @param port - IPv4 UDP port number - in host byte order
 */
void bip_set_port(uint16_t port)
{
    BIP_Port = htons(port);
}

/**
 * @brief Set the BACnet IPv4 UDP broadcast destination port number
 * @param port - IPv4 UDP port number - in host byte order
 */
void bip_set_broadcast_port(uint16_t port)
{
    BIP_Broadcast_Port = htons(port);
}

/**
 * @brief Get the BACnet IPv4 UDP port number
 * @return IPv4 UDP port number - in host byte order
 */
uint16_t bip_get_port(void)
{
    return ntohs(BIP_Port);
}

/**
 * @brief Get the BACnet IPv4 UDP broadcast destination port number
 * @return IPv4 UDP port number - in host byte order
 */
uint16_t bip_get_broadcast_port(void)
{
    if (BIP_Broadcast_Port) {
        return ntohs(BIP_Broadcast_Port);
    }

    return ntohs(BIP_Port);
}

/**
 * @brief Get the IPv4 address for my interface. Used for sending src address.
 * @param addr - BACnet datalink address
 */
void bip_get_my_address(BACNET_ADDRESS *addr)
{
    unsigned int i = 0;

    if (addr) {
        addr->mac_len = 6;
        memcpy(&addr->mac[0], &BIP_Address.s_addr, 4);
        memcpy(&addr->mac[4], &BIP_Port, 2);
        /* local only, no routing */
        addr->net = 0;
        /* no SLEN */
        addr->len = 0;
        for (i = 0; i < MAX_MAC_LEN; i++) {
            /* no SADR */
            addr->adr[i] = 0;
        }
    }
}

/**
 * Get the IPv4 broadcast address for my interface.
 *
 * @param addr - BACnet datalink address
 */
void bip_get_broadcast_address(BACNET_ADDRESS *dest)
{
    int i = 0; /* counter */
    uint16_t port = htons(bip_get_broadcast_port());

    if (dest) {
        dest->mac_len = 6;
        memcpy(&dest->mac[0], &BIP_Broadcast_Addr.s_addr, 4);
        memcpy(&dest->mac[4], &port, 2);
        dest->net = BACNET_BROADCAST_NETWORK;
        dest->len = 0; /* no SLEN */
        for (i = 0; i < MAX_MAC_LEN; i++) {
            /* no SADR */
            dest->adr[i] = 0;
        }
    }

    return;
}

/**
 * Set the BACnet/IP address
 *
 * @param addr - network IPv4 address
 */
bool bip_set_addr(const BACNET_IP_ADDRESS *addr)
{
    /* not something we do within this driver */
    (void)addr;
    return false;
}

/**
 * @brief Get the BACnet/IP address
 * @param addr - network IPv4 address
 * @return true if the address was retrieved
 */
bool bip_get_addr(BACNET_IP_ADDRESS *addr)
{
    if (addr) {
        memcpy(&addr->address[0], &BIP_Address.s_addr, 4);
        addr->port = ntohs(BIP_Port);
    }

    return true;
}

/**
 * @brief Set the BACnet/IP address
 * @param addr - network IPv4 address
 * @return true if the address was set
 */
bool bip_set_broadcast_addr(const BACNET_IP_ADDRESS *addr)
{
    /* not something we do within this driver */
    (void)addr;
    return false;
}

/**
 * Get the BACnet/IP address
 *
 * @return BACnet/IP address
 */
bool bip_get_broadcast_addr(BACNET_IP_ADDRESS *addr)
{
    if (addr) {
        memcpy(&addr->address[0], &BIP_Broadcast_Addr.s_addr, 4);
        addr->port = bip_get_broadcast_port();
    }

    return true;
}

/**
 * @brief Get the BACnet/IP default gateway address
 * @param addr - network IPv4 address of the gateway
 * @return true if a gateway address was found
 *
 * @note The gateway address is captured during ifname_default(),
 * which is called from bip_init(). If bip_init() has not been
 * called yet, the address will be zero.
 */
bool bip_get_gateway_addr(BACNET_IP_ADDRESS *addr)
{
    if (addr) {
        memcpy(&addr->address[0], &BIP_Gateway_Addr.s_addr, 4);
        addr->port = 0;
    }

    return (BIP_Gateway_Addr.s_addr != 0);
}

/**
 * @brief Set the BACnet/IP subnet mask CIDR prefix
 * @return true if the subnet mask CIDR prefix is set
 */
bool bip_set_subnet_prefix(uint8_t prefix)
{
    uint32_t mask = 0;

    if ((prefix == 0) || (prefix > 32)) {
        return false;
    }

    mask = (prefix == 32) ? UINT32_MAX : (UINT32_MAX << (32 - prefix));
    BIP_Netmask.s_addr = htonl(mask);

#if !defined(BACNET_IP_BROADCAST_USE_CLASSADDR)
    if ((BIP_Address.s_addr != 0) && !BIP_Broadcast_Binding_Address_Override) {
        uint32_t address = ntohl(BIP_Address.s_addr);
        uint32_t broadcast = (address & mask) | (~mask);
        BIP_Broadcast_Addr.s_addr = htonl(broadcast);
    }
#endif

    return true;
}

/**
 * @brief Get the BACnet/IP subnet mask CIDR prefix
 * @return subnet mask CIDR prefix 1..32
 */
uint8_t bip_get_subnet_prefix(void)
{
    uint32_t mask = 0;
    uint8_t prefix = 0;

    mask = ntohl(BIP_Netmask.s_addr);
    if (mask == 0) {
        return 0;
    }

    while ((mask & 0x80000000) != 0) {
        prefix++;
        mask = mask << 1;
    }

    if (mask != 0) {
        /* non-contiguous netmask */
        return 0;
    }

    return prefix;
}

/**
 * The send function for BACnet/IP driver layer
 *
 * @param dest - Points to a BACNET_IP_ADDRESS structure containing the
 *  destination address.
 * @param mtu - the bytes of data to send
 * @param mtu_len - the number of bytes of data to send
 *
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
int bip_send_mpdu(
    const BACNET_IP_ADDRESS *dest, const uint8_t *mtu, uint16_t mtu_len)
{
    struct sockaddr_in bip_dest = { 0 };

    /* assumes that the driver has already been initialized */
    if (BIP_Socket < 0) {
        if (BIP_Debug) {
            debug_fprintf(stderr, "BIP: driver not initialized!\n");
            fflush(stderr);
        }
        return BIP_Socket;
    }
    /* load destination IP address */
    bip_dest.sin_family = AF_INET;
    memcpy(&bip_dest.sin_addr.s_addr, &dest->address[0], 4);
    bip_dest.sin_port = htons(dest->port);
    /* Send the packet */
    debug_print_ipv4(
        "Sending MPDU->", &bip_dest.sin_addr, bip_dest.sin_port, mtu_len);
    return sendto(
        BIP_Socket, (const char *)mtu, mtu_len, 0, (struct sockaddr *)&bip_dest,
        sizeof(struct sockaddr));
}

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
uint16_t bip_receive(
    BACNET_ADDRESS *src, uint8_t *npdu, uint16_t max_npdu, unsigned timeout)
{
    uint16_t npdu_len = 0; /* return value */
    struct pollfd fds[2];
    int max = 0;
    struct sockaddr_in sin = { 0 };
    BACNET_IP_ADDRESS addr = { 0 };
    socklen_t sin_len = sizeof(sin);
    int received_bytes = 0;
    int offset = 0;
    uint16_t i = 0;
    int socket;

    /* Make sure the socket is open */
    if (BIP_Socket < 0) {
        return 0;
    }
    /* we could just use a non-blocking socket, but that consumes all
       the CPU time.  We can use a timeout with poll(), which unlike
       select() has no FD_SETSIZE limit on the descriptor number. */
    if (timeout > (unsigned)INT_MAX) {
        timeout = (unsigned)INT_MAX;
    }
    fds[0].fd = BIP_Socket;
    fds[0].events = POLLIN;
    fds[0].revents = 0;
    fds[1].fd = BIP_Broadcast_Socket;
    fds[1].events = POLLIN;
    fds[1].revents = 0;

    /* see if there is a packet for us */
    if (poll(fds, 2, (int)timeout) > 0) {
        socket = (fds[0].revents & (POLLIN | POLLERR | POLLHUP | POLLNVAL))
            ? BIP_Socket
            : BIP_Broadcast_Socket;
        received_bytes = recvfrom(
            socket, (char *)&npdu[0], max_npdu, 0, (struct sockaddr *)&sin,
            &sin_len);
    } else {
        return 0;
    }
    /* See if there is a problem */
    if (received_bytes < 0) {
        return 0;
    }
    /* no problem, just no bytes */
    if (received_bytes == 0) {
        return 0;
    }
    /* the signature of a BACnet/IPv packet */
    if (npdu[0] != BVLL_TYPE_BACNET_IP) {
        return 0;
    }
    /* Erase up to 16 bytes after the received bytes as safety margin to
     * ensure that the decoding functions will run into a 'safe field'
     * of zero, if for any reason they would overrun, when parsing the
     * message. */
    max = (int)max_npdu - received_bytes;
    if (max > 0) {
        if (max > 16) {
            max = 16;
        }
        memset(&npdu[received_bytes], 0, max);
    }
    /* Data link layer addressing between B/IPv4 nodes consists of a 32-bit
       IPv4 address followed by a two-octet UDP port number (both of which
       shall be transmitted with the most significant octet first). This
       address shall be referred to as a B/IPv4 address.
    */
    memcpy(&addr.address[0], &sin.sin_addr.s_addr, 4);
    addr.port = ntohs(sin.sin_port);
    debug_print_ipv4(
        "Received MPDU->", &sin.sin_addr, sin.sin_port, received_bytes);
    /* pass the packet into the BBMD handler */
    if (socket == BIP_Socket) {
        offset = bvlc_handler(&addr, src, npdu, received_bytes);
    } else {
        offset = bvlc_broadcast_handler(&addr, src, npdu, received_bytes);
    }
    if (offset > 0) {
        npdu_len = received_bytes - offset;
        debug_print_ipv4(
            "Received NPDU->", &sin.sin_addr, sin.sin_port, npdu_len);
        if (npdu_len <= max_npdu) {
            /* shift the buffer to return a valid NPDU */
            for (i = 0; i < npdu_len; i++) {
                npdu[i] = npdu[offset + i];
            }
        } else {
            if (BIP_Debug) {
                debug_fprintf(stderr, "BIP: NPDU dropped!\n");
                fflush(stderr);
            }
            npdu_len = 0;
        }
    }

    return npdu_len;
}

/**
 * The common send function for BACnet/IP application layer
 *
 * @param dest - Points to a #BACNET_ADDRESS structure containing the
 *  destination address.
 * @param npdu_data - Points to a BACNET_NPDU_DATA structure containing the
 *  destination network layer control flags and data.
 * @param mtu - the bytes of data to send
 * @param mtu_len - the number of bytes of data to send
 * @return Upon successful completion, returns the number of bytes sent.
 *  Otherwise, -1 shall be returned to indicate the error.
 */
int bip_send_pdu(
    BACNET_ADDRESS *dest,
    BACNET_NPDU_DATA *npdu_data,
    uint8_t *pdu,
    unsigned pdu_len)
{
    return bvlc_send_pdu(dest, npdu_data, pdu, pdu_len);
}

/**
 * @brief gets an IP address by hostname (or string of numbers)
 *
 * gets an IP address by name, where name can be a string that is an
 * IP address in dotted form, or a name that is a domain name
 *
 * @param host_name - the host name
 * @return true if the address was retrieved
 */
bool bip_get_addr_by_name(const char *host_name, BACNET_IP_ADDRESS *addr)
{
    struct hostent *host_ent;

    if ((host_ent = gethostbyname(host_name)) == NULL) {
        return false;
    }

    if (addr) {
        /* Host addresses in a struct hostent structure are always
           given in network byte order */
        /* h_addr: This is a synonym for h_addr_list[0];
           in other words, it is the first host address.*/
        memcpy(&addr->address[0], host_ent->h_addr, 4);
    }

    return true;
}

/**
 * @brief Issue a specific request for an interface via an ioctl() call.
 * @param ifname - the interface name
 * @param ifr - interface request
 * @param request - the ioctl() request
 * @return 0 on success, else the error from the ioctl() call.
 */
static int
get_local_ifr_ioctl(const char *ifname, struct ifreq *ifr, int request)
{
    int fd;
    int rv; /* return value */

    snprintf(ifr->ifr_name, sizeof(ifr->ifr_name), "%s", ifname);
    ifr->ifr_name[sizeof(ifr->ifr_name) - 1] = 0;

    fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (fd < 0) {
        rv = fd;
    } else {
        rv = ioctl(fd, request, ifr);
        close(fd);
    }

    return rv;
}

/**
 * @brief Issue a specific request foor an interface via an ioctl() call.
 * @param ifname - the interface name
 * @param addr [out] the address in host order.
 * @param request - the ioctl() request
 * @return 0 on success, else the error from the ioctl() call.
 */
int bip_get_local_address_ioctl(
    const char *ifname, struct in_addr *addr, uint32_t request)
{
    struct ifreq ifr = { 0 };
    struct sockaddr_in *tcpip_address;
    int rv; /* return value */

    rv = get_local_ifr_ioctl(ifname, &ifr, request);
    if (rv >= 0) {
        tcpip_address = (struct sockaddr_in *)&ifr.ifr_addr;
        memcpy(addr, &tcpip_address->sin_addr, sizeof(struct in_addr));
    }

    return rv;
}

/* structure to hold IPv4 route info when dynamically finding interface */
struct route_info {
    uint32_t dstAddr;
    uint32_t srcAddr;
    uint32_t gateWay;
    char ifName[IF_NAMESIZE];
};

/**
 * @brief Read the Network Layer socket info
 * @param sockFd - socket file descriptor
 * @param bufPtr - buffer to hold response from kernel
 * @param buf_size - size of the buffer
 * @param seqNum - sequence number that tracks our specific request response
 * @param pId - process identifier of our specific request response
 * @return number of bytes placed into the buffer
 */
static int
readNlSock(int sockFd, char *bufPtr, size_t buf_size, int seqNum, int pId)
{
    struct nlmsghdr *nlHdr;
    int readLen = 0, msgLen = 0;

    do {
        /* Receive response from the kernel */
        if ((readLen = recv(sockFd, bufPtr, buf_size - msgLen, 0)) < 0) {
            perror("SOCK READ: ");
            return -1;
        }
        if (readLen == 0) {
            /* no data in the response */
            break;
        }
        nlHdr = (struct nlmsghdr *)bufPtr;
        /* Check if the header is valid */
        if ((0 == NLMSG_OK(nlHdr, readLen)) ||
            (NLMSG_ERROR == nlHdr->nlmsg_type)) {
            perror("Error in received packet");
            return -1;
        }
        /* Check if it is the last message */
        if (NLMSG_DONE == nlHdr->nlmsg_type) {
            break;
        }
        /* Else move the pointer to buffer appropriately */
        bufPtr += readLen;
        msgLen += readLen;
        /* Check if its a multi part message; return if it is not. */
        if (0 == (nlHdr->nlmsg_flags & NLM_F_MULTI)) {
            break;
        }
    } while ((nlHdr->nlmsg_seq != seqNum) || (nlHdr->nlmsg_pid != pId));

    return msgLen;
}

/**
 * @brief Convert an IPv4 address into ASCII dotted decimal
 * @param addr - Route info
 * @return character string of ASCII dotted decimal
 */
static char *ntoa(uint32_t addr)
{
    static char buffer[18];

    snprintf(
        buffer, sizeof(buffer), "%d.%d.%d.%d", (addr & 0x000000FF),
        (addr & 0x0000FF00) >> 8, (addr & 0x00FF0000) >> 16,
        (addr & 0xFF000000) >> 24);

    return buffer;
}

/**
 * @brief Printing one route
 * @param rtInfo - Route info
 */
static void printRoute(struct route_info *rtInfo)
{
    if (BIP_Debug) {
        /* Print Destination address */
        debug_fprintf(
            stderr, "%s\t",
            rtInfo->dstAddr ? ntoa(rtInfo->dstAddr) : "0.0.0.0  ");

        /* Print Gateway address */
        debug_fprintf(
            stderr, "%s\t",
            rtInfo->gateWay ? ntoa(rtInfo->gateWay) : "*.*.*.*");

        /* Print Interface Name */
        debug_fprintf(stderr, "%s\t", rtInfo->ifName);

        /* Print Source address */
        debug_fprintf(
            stderr, "%s\n",
            rtInfo->srcAddr ? ntoa(rtInfo->srcAddr) : "*.*.*.*");
    }
}

/**
 * @brief Parse the route info returned from kernel
 * @param nlHdr - Network Layer message header from the kernel
 * @param rtInfo - Route info
 */
static void parseRoutes(struct nlmsghdr *nlHdr, struct route_info *rtInfo)
{
    struct rtmsg *rtMsg;
    struct rtattr *rtAttr;
    int rtLen;

    rtMsg = (struct rtmsg *)NLMSG_DATA(nlHdr);

    /* If the route is not for AF_INET or does not belong to main routing table
    then return. */
    if ((rtMsg->rtm_family != AF_INET) || (rtMsg->rtm_table != RT_TABLE_MAIN)) {
        return;
    }

    /* get the rtattr field */
    rtAttr = (struct rtattr *)RTM_RTA(rtMsg);
    rtLen = RTM_PAYLOAD(nlHdr);
    for (; RTA_OK(rtAttr, rtLen); rtAttr = RTA_NEXT(rtAttr, rtLen)) {
        switch (rtAttr->rta_type) {
            case RTA_OIF:
                if_indextoname(*(int *)RTA_DATA(rtAttr), rtInfo->ifName);
                break;
            case RTA_GATEWAY:
                rtInfo->gateWay = *(u_int *)RTA_DATA(rtAttr);
                break;
            case RTA_PREFSRC:
                rtInfo->srcAddr = *(u_int *)RTA_DATA(rtAttr);
                break;
            case RTA_DST:
                rtInfo->dstAddr = *(u_int *)RTA_DATA(rtAttr);
                break;
            default:
                break;
        }
    }
}

/**
 * @brief Get the default interface name using routing info
 * @return interface name, or NULL if not found or none
 */
static char *ifname_default(void)
{
    struct nlmsghdr *nlMsg = NULL;
    struct route_info *rtInfo = NULL;
    char msgBuf[8192] = { 0 };
    int sock, len, msgSeq = 0;

    if (BIP_Interface_Name[0] != 0) {
        return BIP_Interface_Name;
    }
    /* Create Socket */
    if ((sock = socket(PF_NETLINK, SOCK_DGRAM, NETLINK_ROUTE)) < 0) {
        perror("Socket Creation: ");
    }
    /* point the header and the msg structure pointers into the buffer */
    nlMsg = (struct nlmsghdr *)msgBuf;
    /* Fill in the nlmsg header*/
    nlMsg->nlmsg_len = NLMSG_LENGTH(sizeof(struct rtmsg));
    /* Get the routes from kernel routing table */
    nlMsg->nlmsg_type = RTM_GETROUTE;
    /* The message is a request for dump */
    nlMsg->nlmsg_flags = NLM_F_DUMP | NLM_F_REQUEST;
    /* Sequence of the message packet */
    nlMsg->nlmsg_seq = msgSeq++;
    /* PID of process sending the request */
    nlMsg->nlmsg_pid = getpid();

    /* Send the request */
    if (send(sock, nlMsg, nlMsg->nlmsg_len, 0) < 0) {
        debug_fprintf(stderr, "BIP: Write To Socket Failed...\n");
        return BIP_Interface_Name;
    }
    /* Read the response */
    if ((len = readNlSock(sock, msgBuf, sizeof(msgBuf), msgSeq, getpid())) <
        0) {
        debug_fprintf(stderr, "BIP: Read From Socket Failed...\n");
        return BIP_Interface_Name;
    }
    /* Parse and print the response */
    rtInfo = (struct route_info *)malloc(sizeof(struct route_info));
    if (BIP_Debug) {
        debug_fprintf(stderr, "Destination\tGateway\tInterface\tSource\n");
    }
    for (; NLMSG_OK(nlMsg, len); nlMsg = NLMSG_NEXT(nlMsg, len)) {
        memset(rtInfo, 0, sizeof(struct route_info));
        parseRoutes(nlMsg, rtInfo);
        printRoute(rtInfo);
        if ((rtInfo->dstAddr == 0) && (rtInfo->ifName[0] != 0)) {
            /* default route */
            if (BIP_Interface_Name[0] == 0) {
                memcpy(
                    BIP_Interface_Name, rtInfo->ifName,
                    sizeof(BIP_Interface_Name));
            }
        }
    }
    free(rtInfo);
    close(sock);

    return BIP_Interface_Name;
}

static int bip_get_interface_address(
    const char *ifname, struct in_addr *addr, struct in_addr *netmask);

/**
 * @brief Get the netmask of the BACnet/IP's interface: the netmask of
 *  the address that bip_set_interface() selects for that interface.
 * @param netmask [out] The netmask
 * @return 0 on success, or -1 when the interface has no IPv4 address
 */
int bip_get_local_netmask(struct in_addr *netmask)
{
    struct in_addr addr;
    char *ifname = getenv("BACNET_IFACE");

    if (ifname == NULL) {
        ifname = ifname_default();
    }

    return bip_get_interface_address(ifname, &addr, netmask);
}

/**
 * @brief Set the broadcast socket binding address
 * @param baddr The broadcast socket binding address, in host order.
 * @return 0 on success
 */
int bip_set_broadcast_binding(const char *ip4_broadcast)
{
    BIP_Broadcast_Binding_Address.s_addr = inet_addr(ip4_broadcast);
    BIP_Broadcast_Binding_Address_Override = true;

    return 0;
}

/**
 * @brief Find and set the default gateway for the interface via netlink
 * @param ifname [in] The named interface
 */
static void bip_set_gateway(const char *ifname)
{
    struct nlmsghdr *nlMsg = NULL;
    struct route_info *rtInfo = NULL;
    char msgBuf[8192] = { 0 };
    int sock, len, msgSeq = 0;

    if (BIP_Gateway_Addr.s_addr != 0) {
        return;
    }
    if ((sock = socket(PF_NETLINK, SOCK_DGRAM, NETLINK_ROUTE)) < 0) {
        perror("Socket Creation: ");
        return;
    }
    nlMsg = (struct nlmsghdr *)msgBuf;
    nlMsg->nlmsg_len = NLMSG_LENGTH(sizeof(struct rtmsg));
    nlMsg->nlmsg_type = RTM_GETROUTE;
    nlMsg->nlmsg_flags = NLM_F_DUMP | NLM_F_REQUEST;
    nlMsg->nlmsg_seq = msgSeq++;
    nlMsg->nlmsg_pid = getpid();

    if (send(sock, nlMsg, nlMsg->nlmsg_len, 0) < 0) {
        debug_fprintf(stderr, "BIP: Write To Socket Failed...\n");
        close(sock);
        return;
    }
    if ((len = readNlSock(sock, msgBuf, sizeof(msgBuf), msgSeq, getpid())) <
        0) {
        debug_fprintf(stderr, "BIP: Read From Socket Failed...\n");
        close(sock);
        return;
    }

    rtInfo = (struct route_info *)malloc(sizeof(struct route_info));
    for (; NLMSG_OK(nlMsg, len); nlMsg = NLMSG_NEXT(nlMsg, len)) {
        memset(rtInfo, 0, sizeof(struct route_info));
        parseRoutes(nlMsg, rtInfo);
        if ((rtInfo->dstAddr == 0) && (rtInfo->gateWay != 0)) {
            if (ifname == NULL || strcmp(ifname, rtInfo->ifName) == 0) {
                BIP_Gateway_Addr.s_addr = rtInfo->gateWay;
                break;
            }
        }
    }
    free(rtInfo);
    close(sock);
}

/**
 * @brief Check if an address belongs to an interface: its name is the
 *  interface name, or the interface name with a label, e.g. eth0:1,
 *  as getifaddrs() reports an address that has a label by its label.
 * @param name [in] The name of the address, from getifaddrs()
 * @param ifname [in] The named interface, e.g. eth0
 * @return true if the address belongs to the interface
 */
static bool bip_interface_name_match(const char *name, const char *ifname)
{
    size_t len = strlen(ifname);

    return (strncmp(name, ifname, len) == 0) &&
        ((name[len] == 0) || (name[len] == ':'));
}

/**
 * @brief Get the IPv4 address and netmask of an interface, preferring
 *  an address that is not link-local (169.254.0.0/16). SIOCGIFADDR
 *  returns only the interface's first IPv4 address, which may be a
 *  link-local one assigned before the DHCP or static address.
 *  A link-local address is used only when the interface has no other.
 *  Addresses with a label of the interface, e.g. eth0:1, are included.
 * @param ifname [in] The named interface, e.g. eth0
 * @param addr [out] The address
 * @param netmask [out] The netmask of that address
 * @return 0 on success, or -1 when the interface has no IPv4 address
 */
static int bip_get_interface_address(
    const char *ifname, struct in_addr *addr, struct in_addr *netmask)
{
    struct ifaddrs *list = NULL;
    struct ifaddrs *a;
    int found = 0; /* 1: a link-local address, 2: a routable one */

    if (getifaddrs(&list) != 0) {
        return -1;
    }
    for (a = list; a && found < 2; a = a->ifa_next) {
        const struct sockaddr_in *sin;
        int routable;
        if (!a->ifa_name || !bip_interface_name_match(a->ifa_name, ifname) ||
            !a->ifa_addr || a->ifa_addr->sa_family != AF_INET ||
            !a->ifa_netmask) {
            continue;
        }
        sin = (const struct sockaddr_in *)a->ifa_addr;
        routable = (ntohl(sin->sin_addr.s_addr) & 0xFFFF0000UL) != 0xA9FE0000UL;
        if (found == 0 || routable) {
            *addr = sin->sin_addr;
            *netmask = ((const struct sockaddr_in *)a->ifa_netmask)->sin_addr;
            found = routable ? 2 : 1;
        }
    }
    freeifaddrs(list);
    return found ? 0 : -1;
}

/** Gets the local IP address and local broadcast address from the system,
 *  and saves it into the BACnet/IP data structures.
 *
 * @param ifname [in] The named interface to use for the network layer.
 *        Eg, for Linux, ifname is eth0, ath0, arc0, and others.
 */
void bip_set_interface(const char *ifname)
{
    struct in_addr local_address;
    struct in_addr netmask;
    int rv = 0;

    /* setup local address, preferring one that is not link-local */
    rv = bip_get_interface_address(ifname, &local_address, &netmask);
    if (rv < 0) {
        local_address.s_addr = 0;
    }
    BIP_Address.s_addr = local_address.s_addr;
    if (BIP_Debug) {
        debug_fprintf(stderr, "BIP: Interface: %s\n", ifname);
        debug_fprintf(stderr, "BIP: Address: %s\n", inet_ntoa(local_address));
        fflush(stderr);
    }
    /* cache interface netmask: the one of that address */
    if (rv < 0) {
        BIP_Netmask.s_addr = 0;
    } else {
        BIP_Netmask.s_addr = netmask.s_addr;
    }
    /* setup local broadcast address */
#ifdef BACNET_IP_BROADCAST_USE_CLASSADDR
    long broadcast_address;
    long net_address;

    broadcast_address = 0;
    net_address = local_address.s_addr;
    if (IN_CLASSA(ntohl(net_address))) {
        broadcast_address =
            (ntohl(net_address) & ~IN_CLASSA_HOST) | IN_CLASSA_HOST;
    } else if (IN_CLASSB(ntohl(net_address))) {
        broadcast_address =
            (ntohl(net_address) & ~IN_CLASSB_HOST) | IN_CLASSB_HOST;
    } else if (IN_CLASSC(ntohl(net_address))) {
        broadcast_address =
            (ntohl(net_address) & ~IN_CLASSC_HOST) | IN_CLASSC_HOST;
    } else if (IN_CLASSD(ntohl(net_address))) {
        broadcast_address =
            (ntohl(net_address) & ~IN_CLASSD_HOST) | IN_CLASSD_HOST;
    } else {
        broadcast_address = INADDR_BROADCAST;
    }
    BIP_Broadcast_Addr.s_addr = htonl(broadcast_address);
#else
    if (rv < 0) {
        BIP_Broadcast_Addr.s_addr = ~0;
    } else {
        BIP_Broadcast_Addr = local_address;
        BIP_Broadcast_Addr.s_addr |= (~netmask.s_addr);
    }
#endif
    if (BIP_Debug) {
        debug_fprintf(
            stderr, "BIP: Broadcast Address: %s\n",
            inet_ntoa(BIP_Broadcast_Addr));
        debug_fprintf(
            stderr, "BIP: UDP Port: 0x%04X [%hu]\n", ntohs(BIP_Port),
            ntohs(BIP_Port));
        fflush(stderr);
    }
    bip_set_gateway(ifname);
}

const char *bip_get_interface(void)
{
    return BIP_Interface_Name;
}

static int createSocket(const struct sockaddr_in *sin)
{
    int status = 0; /* return from socket lib calls */
    int sockopt = 0;
    int sock_fd = -1;

    /* assumes that the driver has already been initialized */
    sock_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock_fd < 0) {
        return sock_fd;
    }
    /* Allow us to use the same socket for sending and receiving */
    /* This makes sure that the src port is correct when sending */
    sockopt = 1;
    status = setsockopt(
        sock_fd, SOL_SOCKET, SO_REUSEADDR, &sockopt, sizeof(sockopt));
    if (status < 0) {
        close(sock_fd);
        return status;
    }
    /* allow us to send a broadcast */
    status = setsockopt(
        sock_fd, SOL_SOCKET, SO_BROADCAST, &sockopt, sizeof(sockopt));
    if (status < 0) {
        close(sock_fd);
        return status;
    }
    /* Bind to the proper interface to send without default gateway */
    status = setsockopt(
        sock_fd, SOL_SOCKET, SO_BINDTODEVICE, BIP_Interface_Name,
        strlen(BIP_Interface_Name));
    if (status < 0) {
        if (BIP_Debug) {
            perror("SO_BINDTODEVICE: ");
        }
    }
    /* bind the socket to the local port number and IP address */
    status =
        bind(sock_fd, (const struct sockaddr *)sin, sizeof(struct sockaddr));
    if (status < 0) {
        close(sock_fd);
        return status;
    }

    return sock_fd;
}

/** Initialize the BACnet/IP services at the given interface.
 * @ingroup DLBIP
 * -# Gets the local IP address and local broadcast address from the system,
 *  and saves it into the BACnet/IP data structures.
 * -# Opens a UDP socket
 * -# Configures the socket for sending and receiving
 * -# Configures the socket so it can send broadcasts
 * -# Binds the socket to the local IP address at the specified port for
 *    BACnet/IP (by default, 0xBAC0 = 47808).
 *
 * @note For Linux, ifname is eth0, ath0, arc0, and others.
 *
 * @param ifname [in] The named interface to use for the network layer.
 *        If NULL, the default interface is assigned.
 * @return True if the socket is successfully opened for BACnet/IP,
 *         else False if the socket functions fail.
 */
bool bip_init(const char *ifname)
{
    struct sockaddr_in sin;
    int sock_fd = -1;
    struct sockaddr_in broadcast_sin_config;
    int broadcast_sock_fd;

    if (ifname) {
        snprintf(BIP_Interface_Name, sizeof(BIP_Interface_Name), "%s", ifname);
        bip_set_interface(ifname);
    } else {
        bip_set_interface(ifname_default());
    }
    if (BIP_Address.s_addr == 0) {
        debug_fprintf(
            stderr, "BIP: Failed to get an IP address from %s!\n",
            BIP_Interface_Name);
        fflush(stderr);
        return false;
    }

    sin.sin_family = AF_INET;
    sin.sin_port = BIP_Port;
    memset(&(sin.sin_zero), '\0', sizeof(sin.sin_zero));

    sin.sin_addr.s_addr = BIP_Address.s_addr;
    sock_fd = createSocket(&sin);
    BIP_Socket = sock_fd;
    if (sock_fd < 0) {
        return false;
    }

    broadcast_sin_config.sin_family = AF_INET;
    broadcast_sin_config.sin_port = BIP_Port;
    memset(
        &(broadcast_sin_config.sin_zero), '\0',
        sizeof(broadcast_sin_config.sin_zero));
    if (BIP_Broadcast_Binding_Address_Override) {
        broadcast_sin_config.sin_addr.s_addr =
            BIP_Broadcast_Binding_Address.s_addr;
    } else {
#if defined(BACNET_IP_BROADCAST_USE_INADDR_ANY)
        broadcast_sin_config.sin_addr.s_addr = htonl(INADDR_ANY);
#elif defined(BACNET_IP_BROADCAST_USE_INADDR_BROADCAST)
        broadcast_sin_config.sin_addr.s_addr = htonl(INADDR_BROADCAST);
#else
        broadcast_sin_config.sin_addr.s_addr = BIP_Broadcast_Addr.s_addr;
#endif
    }
    if (broadcast_sin_config.sin_addr.s_addr == BIP_Address.s_addr) {
        /* handle the case when a network interface on the system
           reports the interface's unicast IP address as being
           the same as its broadcast IP address */
        BIP_Broadcast_Socket = BIP_Socket;
    } else {
        broadcast_sock_fd = createSocket(&broadcast_sin_config);
        BIP_Broadcast_Socket = broadcast_sock_fd;
        if (broadcast_sock_fd < 0) {
            bip_cleanup();
            return false;
        }
    }

    bvlc_init();

    return true;
}

/**
 * @brief Determine if this BACnet/IP datalink is valid
 * @return true if the BACnet/IP datalink is valid
 */
bool bip_valid(void)
{
    return (BIP_Socket != -1);
}

/** Cleanup and close out the BACnet/IP services by closing the socket.
 * @ingroup DLBIP
 */
void bip_cleanup(void)
{
    if (BIP_Socket != -1) {
        close(BIP_Socket);
    }

    if ((BIP_Broadcast_Socket != -1) && (BIP_Broadcast_Socket != BIP_Socket)) {
        close(BIP_Broadcast_Socket);
    }
    BIP_Socket = -1;
    BIP_Broadcast_Socket = -1;
    /* these were set non-zero during interface configuration */
    BIP_Address.s_addr = 0;
    BIP_Broadcast_Addr.s_addr = 0;
    BIP_Netmask.s_addr = 0;
    BIP_Gateway_Addr.s_addr = 0;
    BIP_Broadcast_Port = 0;

    return;
}
