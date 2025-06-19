/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2025 sercomm
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include <stdio.h>
#include <string.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include "mod_eth_wol.h"

#include <errno.h>
#include <amxc/amxc_macros.h>
#include <amxc/amxc.h>
#include <amxp/amxp_signal.h>
#include <amxp/amxp_slot.h>
#include <amxd/amxd_types.h>
#include <amxb/amxb.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <net/if.h>

#define MAC_ADDR_LEN 6
#define PACKET_SIZE 108
#define BUF_LEN 512

#define ME "ethernet"

int sendMagicPacket(const char* ipAddress, int port, const unsigned char* magicPacket) {
    struct sockaddr_in addr;
    struct ifreq ifr;
    const char* send_interface = NULL;
    amxc_var_t params;
    amxc_var_init(&params);
    int sockfd;
    int broadcastEnable = 1;
    int rv = -1;
    
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    when_true_trace(sockfd < 0, exit, ERROR, "socket: (%d) - (%s)", errno, strerror(errno));

    amxb_get(amxb_be_who_has("IP."), "IP.Interface.[Alias=='lan'].Name", 0, &params, 5);
    send_interface = amxc_var_constcast(cstring_t, amxc_var_get_path(amxc_var_get_first(amxc_var_get_index(&params, 0, AMXC_VAR_FLAG_DEFAULT)), "Name", AMXC_VAR_FLAG_DEFAULT));

    memset(&ifr, 0x00, sizeof(ifr));
    strncpy(ifr.ifr_ifrn.ifrn_name, send_interface, IFNAMSIZ);
    rv = setsockopt(sockfd, SOL_SOCKET, SO_BINDTODEVICE, (char*) &ifr, sizeof(ifr));
    when_true_trace(rv < 0, exit, ERROR, "setsockopt(SO_BINDTODEVICE): (%d) - (%s)", errno, strerror(errno));

    rv = setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &broadcastEnable, sizeof(broadcastEnable));
    when_true_trace(rv < 0, exit, ERROR, "setsockopt(SO_BROADCAST): (%d) - (%s)", errno, strerror(errno));
   
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    rv = inet_pton(AF_INET, ipAddress, &(addr.sin_addr));
    when_true_trace(rv <= 0, exit, ERROR, "inet_pton: invalid IP addres '%s' - (%d) (%s)", ipAddress, errno, strerror(errno)); 
    
    rv = sendto(sockfd, magicPacket, PACKET_SIZE, 0, (struct sockaddr*) &addr, sizeof(addr)); 
    when_true_trace(rv < 0, exit, ERROR, "sendto: (%d) - (%s)", errno, strerror(errno)); 
    
    close(sockfd);
    amxc_var_clean(&params); 
    return 0;

exit:
    if (sockfd >= 0) {
        close(sockfd);
    }
    amxc_var_clean(&params);
    return rv;
}

int constructMagicPacket(const char* macAddress, const char* password, unsigned char* magicPacket) {
    unsigned char macAddr[MAC_ADDR_LEN];
    int rv = -1;
    int i = 0;
    int passwordLen = 0;

    memset(magicPacket, 0xFF, 6);
    rv = sscanf(macAddress, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &macAddr[0], &macAddr[1], &macAddr[2], &macAddr[3], &macAddr[4], &macAddr[5]);
    when_true_trace(rv != 6, exit, ERROR, "Invalid MAC Address format: '%s'", macAddress);

    for(i = 1; i <= 16; i++) {
        memcpy(&magicPacket[i * MAC_ADDR_LEN], macAddr, MAC_ADDR_LEN);
    }
    passwordLen = strlen(password);
    memcpy(&magicPacket[6 + MAC_ADDR_LEN * 16], password, passwordLen);
    rv = 0;
exit:
    return rv;
}

void wakeOnLan(const char* macAddress, const char* password) {
    const char* ipAddress = "255.255.255.255";
    int port = 9;
    int rv = -1;
    unsigned char magicPacket[PACKET_SIZE] = {0};

    rv = constructMagicPacket(macAddress, password, magicPacket);
    if (rv == 0) {
        sendMagicPacket(ipAddress, port, magicPacket);
    }    
}

int sendMagicPacketIPv6(const char* ipAddress, int port, const unsigned char* magicPacket) {
    struct sockaddr_in6 addr;
    struct ifreq ifr;
    const char* send_interface = NULL;
    amxc_var_t params;
    amxc_var_init(&params);
    int rv = -1;
    int sockfd;

    sockfd = socket(AF_INET6, SOCK_DGRAM, 0);
    when_true_trace(sockfd < 0, exit, ERROR, "socket: (%d) - (%s)", errno, strerror(errno));

    amxb_get(amxb_be_who_has("IP."), "IP.Interface.[Alias=='lan'].Name", 0, &params, 5);
    send_interface = amxc_var_constcast(cstring_t, amxc_var_get_path(amxc_var_get_first(amxc_var_get_index(&params, 0, AMXC_VAR_FLAG_DEFAULT)), "Name", AMXC_VAR_FLAG_DEFAULT));

    memset(&ifr, 0x00, sizeof(ifr));
    strncpy(ifr.ifr_ifrn.ifrn_name, send_interface, IFNAMSIZ);
    rv = setsockopt(sockfd, SOL_SOCKET, SO_BINDTODEVICE, (char*) &ifr, sizeof(ifr));
    when_true_trace(rv < 0, exit, ERROR, "setsockopt(SO_BINDTODEVICE): (%d) - (%s)", errno, strerror(errno));

    int hops = 1;
    rv = setsockopt(sockfd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &hops, sizeof(hops));
    when_true_trace(rv < 0, exit, ERROR, "setsockopt(IPV6_MULTICAST_HOPS): failed (%d) - (%s)", errno, strerror(errno));

    memset(&addr, 0, sizeof(addr));
    addr.sin6_family = AF_INET6;
    addr.sin6_port = htons(port);
    rv = inet_pton(AF_INET6, ipAddress, &(addr.sin6_addr));
    when_true_trace(rv <= 0, exit, ERROR, "inet_pton: invalid IPv6 addres '%s' - (%d) (%s)", ipAddress, errno, strerror(errno));

    rv = sendto(sockfd, magicPacket, PACKET_SIZE, 0, (struct sockaddr*) &addr, sizeof(addr));
    when_true_trace(rv < 0, exit, ERROR, "sendto: (%d) - (%s)", errno, strerror(errno));

    close(sockfd);
    amxc_var_clean(&params);
    return 0;

exit:
    if (sockfd >= 0) {
        close(sockfd);
    }
    amxc_var_clean(&params);
    return rv;
}

void wakeOnLanIPv6(const char* macAddress, const char* password) {
    const char* ipAddress = "ff02::1";
    int port = 9;
    int rv = -1;
    unsigned char magicPacket[PACKET_SIZE] = {0};

    rv = constructMagicPacket(macAddress, password, magicPacket);
    if (rv == 0) {
        sendMagicPacketIPv6(ipAddress, port, magicPacket);
    }
}

int send_magic_packet(UNUSED const char* function_name, amxc_var_t* params, UNUSED amxc_var_t* ret) {
    SAH_TRACEZ_IN(ME);
    const char* password = GET_CHAR(params, "password");
    const char* mac = GET_CHAR(params, "mac");

    wakeOnLan(mac, password);
    wakeOnLanIPv6(mac, password);
    SAH_TRACEZ_OUT(ME);
    return 0;
}

static AMXM_CONSTRUCTOR module_start(void) {
    amxm_shared_object_t* so = amxm_so_get_current();
    amxm_module_t* mod = NULL;

    amxm_module_register(&mod, so, MOD_ETH_WOL_CTRL);
    amxm_module_add_function(mod, "send-magic-packet", send_magic_packet);

    return 0;
}

static AMXM_DESTRUCTOR module_stop(void) {
    return 0;
}
