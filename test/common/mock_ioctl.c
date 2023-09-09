/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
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
#define _GNU_SOURCE
#include <stdio.h>
#include <dlfcn.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <linux/ethtool.h>
#include <linux/sockios.h>
#include "mock_ioctl.h"

unsigned long request_to_fail = DO_NOT_FAIL;

static uint8_t duplexmode = DUPLEX_FULL;
static int32_t speed = SPEED_1000;



int ioctl(int d, unsigned long request, struct ifreq* ifr);


void ioctl_should_fail_on(unsigned long request) {
    request_to_fail = request;
}

int ioctl(int d, unsigned long request, struct ifreq* ifr) {
    (void) d;
    struct ethtool_cmd* ecmd;

    if(request == SIOCGIFHWADDR) {
        if(request_to_fail == NO_ARPHRD_ETHER) {
            (*ifr).ifr_hwaddr.sa_family = 0;
        } else {
            (*ifr).ifr_hwaddr.sa_family = ARPHRD_ETHER;
        }

    }

    if(request == request_to_fail) {
        goto exit;
    }

    if(request == SIOCETHTOOL) {
        ecmd = (struct ethtool_cmd*) ifr->ifr_data;
        if(NULL == ecmd) {
            goto exit;
        }

#ifdef ETHTOOL_GLINKSETTINGS
        if((ETHTOOL_GSET == ecmd->cmd) || (ETHTOOL_GLINKSETTINGS == ecmd->cmd)) {
#else
        if(ETHTOOL_GSET == ecmd->cmd) {
#endif
            ecmd->supported = SUPPORTED_TP | SUPPORTED_Autoneg | SUPPORTED_10baseT_Half |
                SUPPORTED_10baseT_Full | SUPPORTED_100baseT_Half | SUPPORTED_100baseT_Full |
                SUPPORTED_1000baseT_Half | SUPPORTED_1000baseT_Full;
            ecmd->advertising = 255;
            ecmd->duplex = duplexmode;
            ecmd->port = PORT_TP;
            ecmd->phy_address = 2;
            ecmd->transceiver = XCVR_INTERNAL;
            ecmd->autoneg = AUTONEG_ENABLE;
            ecmd->mdio_support = 0;
            ecmd->maxtxpkt = 0;
            ecmd->maxrxpkt = 0;
            ecmd->eth_tp_mdix = ETH_TP_MDI_AUTO;
            ecmd->eth_tp_mdix_ctrl = ETH_TP_MDI_AUTO;
            ecmd->lp_advertising = 0;
            ethtool_cmd_speed_set(ecmd, speed);
        }
#ifdef ETHTOOL_SLINKSETTINGS
        if((ETHTOOL_SSET == ecmd->cmd) || (ETHTOOL_SLINKSETTINGS == ecmd->cmd)) {
#else
        if(ETHTOOL_SSET == ecmd->cmd) {
#endif
            duplexmode = ecmd->duplex;
            speed = ethtool_cmd_speed(ecmd);
        }
    }

    return 0;

exit:
    return -1;
}
