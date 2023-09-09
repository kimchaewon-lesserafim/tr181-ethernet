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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <linux/ethtool.h>
#include <sys/ioctl.h>
#include <sys/sysinfo.h>
#include <net/if.h>
#include <errno.h>
#include <linux/sockios.h>

#include "ethernet.h"
#include "ethernet_utils.h"

#if defined ETHTOOL_GLINKSETTINGS && defined ETHTOOL_SLINKSETTINGS

#include "ethernet_ethtool_utils.h"

#define ME "eth-utils"

amxd_status_t dm_ethernet_ethtool_linksettings_update(ethernet_info_t* ethernet) {
    amxd_status_t rv = amxd_status_unknown_error;
    amxd_dm_t* dm = ethernet_get_dm();
    amxd_trans_t trans;
    struct ethtool_cmd ecmd;
    struct ethtool_link_usettings elscmd;
    bool ethtool_failed = false;
    const char* duplex_mode[] = {"Half", "Full", "Unknown"};
    const char* name = ethernet->netdev_intf;

    amxd_trans_init(&trans);

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change state");
    when_null_trace(ethernet->object, exit, ERROR, "object should not be NULL, can not change state");
    when_str_empty(name, exit);

    memset(&ecmd, 0, sizeof(ecmd));
    memset(&elscmd, 0, sizeof(elscmd));
    rv = dm_ethernet_ethtool_link_usettings_ioctl(ETHTOOL_GLINKSETTINGS, name, &elscmd);
    if(rv != amxd_status_ok) {
        ethtool_failed = true;
        SAH_TRACEZ_ERROR(ME, "ETHTOOL_GLINKSETTINGS not supported, falling back to ETHTOOL_GSET");
        rv = dm_ethernet_ethtool_ioctl(ETHTOOL_GSET, name, &ecmd);
    } else {
        SAH_TRACEZ_INFO(ME, "ETHTOOL_GLINKSETTINGS supported");
    }
    when_false_trace(ethtool_failed ? (ecmd.duplex <= 2) : (elscmd.base.duplex <= 2), exit, ERROR, "ioctl returned a malformed value");

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(int32_t, &trans, "CurrentBitRate", ethtool_failed ? ecmd.speed : elscmd.base.speed);
    amxd_trans_set_value(cstring_t, &trans, "CurrentDuplexMode", ethtool_failed ? duplex_mode[ecmd.duplex] : duplex_mode[elscmd.base.duplex]);
    rv = amxd_trans_apply(&trans, dm);

exit:
    amxd_trans_clean(&trans);
    return rv;
}

int32_t ethernet_ethtool_link_settings_get_biterate(struct ethtool_link_usettings* elscmd) {
    struct _capabilities {
        uint32_t caps;
        int32_t speed;
    } capabilities[] = {
        {ETHTOOL_LINK_MODE_10baseT_Half_BIT, 10},
        {ETHTOOL_LINK_MODE_10baseT_Full_BIT, 100},
        {ETHTOOL_LINK_MODE_100baseT_Half_BIT, 100},
        {ETHTOOL_LINK_MODE_100baseT_Full_BIT, 100},
        {ETHTOOL_LINK_MODE_1000baseT_Half_BIT, 1000},
        {ETHTOOL_LINK_MODE_1000baseT_Full_BIT, 1000},
        {ETHTOOL_LINK_MODE_10000baseT_Full_BIT, 1000},
        {ETHTOOL_LINK_MODE_2500baseX_Full_BIT, 2500},
        {ETHTOOL_LINK_MODE_1000baseKX_Full_BIT, 1000},
        {ETHTOOL_LINK_MODE_10000baseKX4_Full_BIT, 10000},
        {ETHTOOL_LINK_MODE_10000baseKR_Full_BIT, 10000},
        {ETHTOOL_LINK_MODE_10000baseR_FEC_BIT, 10000},
        {ETHTOOL_LINK_MODE_20000baseMLD2_Full_BIT, 20000},
        {ETHTOOL_LINK_MODE_20000baseKR2_Full_BIT, 20000},
        {ETHTOOL_LINK_MODE_40000baseKR4_Full_BIT, 40000},
        {ETHTOOL_LINK_MODE_40000baseCR4_Full_BIT, 40000},
        {ETHTOOL_LINK_MODE_40000baseSR4_Full_BIT, 40000},
        {ETHTOOL_LINK_MODE_40000baseLR4_Full_BIT, 40000},
        {ETHTOOL_LINK_MODE_56000baseKR4_Full_BIT, 56000},
        {ETHTOOL_LINK_MODE_56000baseCR4_Full_BIT, 56000},
        {ETHTOOL_LINK_MODE_56000baseSR4_Full_BIT, 56000},
        {ETHTOOL_LINK_MODE_56000baseLR4_Full_BIT, 56000},
    };
    size_t nr_capabilities = sizeof(capabilities) / sizeof(capabilities[0]);
    size_t i = 0;
    int32_t speed = 10;

    for(i = nr_capabilities - 1; i > 0; i--) {
        if(elscmd->link_modes.supported[0] & (0b1 << capabilities[i].caps)) {
            return capabilities[i].speed;
        }
    }
    return speed;
}

amxd_status_t dm_ethernet_ethtool_set_linksettings(ethernet_info_t* ethernet, const char* key, const amxc_var_t* value) {
    amxd_status_t rv = amxd_status_invalid_value;
    struct ethtool_cmd ecmd;
    struct ethtool_link_usettings elscmd;
    bool ethtool_failed = false;
    const char* name = ethernet->netdev_intf;

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change configuration");
    when_str_empty(name, exit);

    memset(&ecmd, 0, sizeof(ecmd));
    memset(&elscmd, 0, sizeof(elscmd));
    rv = dm_ethernet_ethtool_link_usettings_ioctl(ETHTOOL_GLINKSETTINGS, name, &elscmd);
    if(rv != amxd_status_ok) {
        ethtool_failed = true;
        SAH_TRACEZ_ERROR(ME, "ETHTOOL_GLINKSETTINGS not supported, falling back to ETHTOOL_GSET");
        rv = dm_ethernet_ethtool_ioctl(ETHTOOL_GSET, name, &ecmd);
    } else {
        SAH_TRACEZ_INFO(ME, "ETHTOOL_GLINKSETTINGS supported");
    }

    when_true(rv != amxd_status_ok, exit);
    when_false_trace(ethtool_failed ? (ecmd.duplex <= 2) : (elscmd.base.duplex <= 2), exit, ERROR,
                     "ioctl returned a malformed value %d", ethtool_failed ? (ecmd.duplex) : (elscmd.base.duplex));

    rv = amxd_status_invalid_value;
    if(!strcmp("DuplexMode", key)) {
        const char* duplex = amxc_var_constcast(cstring_t, value);
        if(ethtool_failed) {
            ecmd.duplex = DUPLEX_UNKNOWN;
        } else {
            elscmd.base.duplex = DUPLEX_UNKNOWN;
        }
        if(0 == strcmp("Full", duplex)) {
            if(ethtool_failed) {
                ecmd.duplex = DUPLEX_FULL;
            } else {
                elscmd.base.duplex = DUPLEX_FULL;
            }
        }
        if(0 == strcmp("Half", duplex)) {
            if(ethtool_failed) {
                ecmd.duplex = DUPLEX_HALF;
            } else {
                elscmd.base.duplex = DUPLEX_HALF;
            }
        }
    }
    if(!strcmp("MaxBitRate", key)) {
        int32_t speed = amxc_var_dyncast(int32_t, value);
        switch(speed) {
        case SPEED_UNKNOWN:     // -1
            speed = ethtool_failed ? ethernet_ethtool_get_biterate(&ecmd) : ethernet_ethtool_link_settings_get_biterate(&elscmd);
            if(ethtool_failed) {
                ethtool_cmd_speed_set(&ecmd, speed);
            } else {
                elscmd.base.speed = speed;
            }
            break;
        case 10:
        case 100:
        case 1000:
        case 2500:
        case 5000:
        case 10000:
        case 14000:
        case 20000:
        case 25000:
        case 40000:
        case 50000:
        case 56000:
        case 100000:
            if(ethtool_failed) {
                ethtool_cmd_speed_set(&ecmd, speed);
            } else {
                elscmd.base.speed = speed;
            }
            break;
        default:
            SAH_TRACEZ_ERROR(ME, "Can not change the configuration, MaxBitRate out of specification");
            goto exit;
        }
    }
    if(ethtool_failed) {
        rv = dm_ethernet_ethtool_ioctl(ETHTOOL_SSET, name, &ecmd);
    } else {
        rv = dm_ethernet_ethtool_link_usettings_ioctl(ETHTOOL_SLINKSETTINGS, name, &elscmd);
    }

exit:
    return rv;
}

amxd_status_t dm_ethernet_ethtool_link_usettings_ioctl(uint32_t cmd, const char* name, struct ethtool_link_usettings* elscmd) {
    amxd_status_t rv = amxd_status_unknown_error;
    struct ifreq ifr = {0};
    int fd = -1;
    struct {
        struct ethtool_link_settings req;
        __u32 link_mode_data[3 * ETHTOOL_LINK_MODE_MASK_MAX_KERNEL_NU32];
    } ecmd;
    uint32_t offset;

    when_null_trace(elscmd, exit, ERROR, "User settings structure is NULL");
    when_true_trace(str_empty(name), exit, ERROR, "Name of the interface is NULL");
    when_true_trace((cmd != ETHTOOL_GLINKSETTINGS) && (cmd != ETHTOOL_SLINKSETTINGS), exit, ERROR, "Wrong cmd parameter, should be ETHTOOL_GLINKSETTINGS or ETHTOOL_SLINKSETTINGS");

    memset(&ecmd, 0, sizeof(ecmd));

    fd = socket(AF_INET, SOCK_DGRAM, 0);
    when_true_trace(fd == -1, exit, ERROR, "socket creation failed - %s", strerror(errno));

    strncpy(ifr.ifr_name, name, IF_NAMESIZE);
    ifr.ifr_name[IF_NAMESIZE - 1] = '\0';
    if(cmd == ETHTOOL_GLINKSETTINGS) {
        ecmd.req.cmd = cmd;
        ifr.ifr_data = (void*) &ecmd;
        when_true_trace((ioctl(fd, SIOCETHTOOL, &ifr) == -1), close_fd, ERROR, "ioctl call failed, first call- %s - for device name %s - with %d", strerror(errno), ifr.ifr_name, ecmd.req.cmd);
        when_true_trace((ecmd.req.link_mode_masks_nwords >= 0) || (ecmd.req.cmd != ETHTOOL_GLINKSETTINGS), close_fd, ERROR, "ioctl call failed with mask words not negative- %s", strerror(errno));
        ecmd.req.cmd = cmd;
        ecmd.req.link_mode_masks_nwords = -ecmd.req.link_mode_masks_nwords;
        ifr.ifr_data = (void*) &ecmd;
        when_true_trace((ioctl(fd, SIOCETHTOOL, &ifr) == -1), close_fd, ERROR, "ioctl call failed, second call- %s", strerror(errno));
        when_true_trace((ecmd.req.link_mode_masks_nwords <= 0) || (ecmd.req.cmd != ETHTOOL_GLINKSETTINGS), close_fd, ERROR, "ioctl call failed with mask words not negative- %s", strerror(errno));

        memcpy(&(elscmd->base), &ecmd.req, sizeof(struct ethtool_link_settings));
        offset = 0;
        memcpy(elscmd->link_modes.supported, &ecmd.link_mode_data[offset], 4 * ecmd.req.link_mode_masks_nwords);
        offset += ecmd.req.link_mode_masks_nwords;
        memcpy(elscmd->link_modes.advertising, &ecmd.link_mode_data[offset], 4 * ecmd.req.link_mode_masks_nwords);
        offset += ecmd.req.link_mode_masks_nwords;
        memcpy(elscmd->link_modes.lp_advertising, &ecmd.link_mode_data[offset], 4 * ecmd.req.link_mode_masks_nwords);

    } else {
        when_true_trace((elscmd->base.link_mode_masks_nwords <= 0) || (elscmd->base.cmd != ETHTOOL_GLINKSETTINGS), close_fd, ERROR, "Wrong input command and/or link_mode_masks_nwords negative or equal 0");
        ecmd.req = elscmd->base;
        ecmd.req.cmd = cmd;

        offset = 0;
        memcpy(&ecmd.link_mode_data[offset], elscmd->link_modes.supported, 4 * ecmd.req.link_mode_masks_nwords);
        offset += ecmd.req.link_mode_masks_nwords;
        memcpy(&ecmd.link_mode_data[offset], elscmd->link_modes.advertising, 4 * ecmd.req.link_mode_masks_nwords);
        offset += ecmd.req.link_mode_masks_nwords;
        memcpy(&ecmd.link_mode_data[offset], elscmd->link_modes.lp_advertising, 4 * ecmd.req.link_mode_masks_nwords);

        ifr.ifr_data = (void*) &ecmd;
        when_true_trace((ioctl(fd, SIOCETHTOOL, &ifr) == -1), close_fd, ERROR,
                        "ioctl call failed to set parameters to %s - %s - duplex %d - speed %u",
                        ifr.ifr_name, strerror(errno), ecmd.req.duplex, ecmd.req.speed);
    }
    rv = amxd_status_ok;

close_fd:
    close(fd);
exit:
    return rv;
}

#endif