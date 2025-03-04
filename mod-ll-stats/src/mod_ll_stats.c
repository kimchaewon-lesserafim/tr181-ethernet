/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2024 SoftAtHome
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
#include <errno.h>
#include <linux/ethtool.h>
#include <linux/sockios.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <unistd.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "mod_ll_stats.h"

#define ME "mod-ll-stats"

static int get_ethtool_stats_nb(int sockfd,
                                struct ifreq ifr) {
    SAH_TRACEZ_IN(ME);

    int num_stats = 0;

    // ETHTOOL_GSSET_INFO data return has a size of one __u32
    // so we take account of that in the ethtool_sset_info allocation
    struct ethtool_sset_info* sset_info = malloc(sizeof(struct ethtool_sset_info) + sizeof(__u32));
    when_null_trace(sset_info, exit, ERROR, "Memory allocation failed");

    memset(sset_info, 0, sizeof(struct ethtool_sset_info) + sizeof(__u32));

    sset_info->cmd = ETHTOOL_GSSET_INFO;
    sset_info->reserved = 0;
    sset_info->sset_mask = 1ULL << ETH_SS_STATS;
    ifr.ifr_data = (caddr_t) sset_info;

    when_true_trace((ioctl(sockfd, SIOCETHTOOL, &ifr) == -1), exit, ERROR,
                    "ioctl (ETHTOOL_GSSET_INFO): %d (%s)", errno, strerror(errno));

    num_stats = sset_info->sset_mask ? sset_info->data[0] : 0;

exit:
    free(sset_info);

    SAH_TRACEZ_OUT(ME);
    return num_stats;
}

static int get_ethtool_stats_names(int sockfd,
                                   struct ifreq ifr,
                                   uint32_t num_stats,
                                   struct ethtool_gstrings** out_strings) {
    SAH_TRACEZ_IN(ME);

    amxd_status_t rv = amxd_status_unknown_error;
    struct ethtool_gstrings* strings = NULL;

    // Allocate memory for statistics names
    strings = (struct ethtool_gstrings*) malloc(sizeof(struct ethtool_gstrings) + num_stats * ETH_GSTRING_LEN);
    when_null_trace(strings, exit, ERROR, "Memory allocation failed");

    memset(strings, 0, sizeof(struct ethtool_gstrings) + num_stats * ETH_GSTRING_LEN);

    strings->cmd = ETHTOOL_GSTRINGS;
    strings->string_set = ETH_SS_STATS;
    ifr.ifr_data = (caddr_t) strings;

    // Get statistic names
    when_true_trace((ioctl(sockfd, SIOCETHTOOL, &ifr) == -1), exit, ERROR,
                    "ioctl (ETHTOOL_GSTRINGS): %d (%s)", errno, strerror(errno));

    *out_strings = strings;

    rv = amxd_status_ok;

exit:
    if(rv != amxd_status_ok) {
        free(strings);
    }
    SAH_TRACEZ_OUT(ME);
    return rv;
}

static int get_ethtool_stats_values(int sockfd,
                                    struct ifreq ifr,
                                    uint32_t num_stats,
                                    struct ethtool_stats** out_stats) {
    SAH_TRACEZ_IN(ME);

    amxd_status_t rv = amxd_status_unknown_error;
    struct ethtool_stats* stats = NULL;

    // Allocate memory for statistics values
    stats = (struct ethtool_stats*) malloc(sizeof(struct ethtool_stats) + num_stats * sizeof(uint64_t));
    when_null_trace(stats, exit, ERROR, "Memory allocation failed");

    memset(stats, 0, sizeof(struct ethtool_stats) + num_stats * sizeof(uint64_t));

    stats->cmd = ETHTOOL_GSTATS;
    stats->n_stats = num_stats;
    ifr.ifr_data = (caddr_t) stats;

    // Get statistic values
    when_true_trace((ioctl(sockfd, SIOCETHTOOL, &ifr) == -1), exit, ERROR,
                    "ioctl (ETHTOOL_GSTATS): %d (%s)", errno, strerror(errno));

    *out_stats = stats;

    rv = amxd_status_ok;

exit:
    if(rv != amxd_status_ok) {
        free(stats);
    }
    SAH_TRACEZ_OUT(ME);
    return rv;
}

static int get_ethtool_stats(const char* interface_name,
                             struct ethtool_gstrings** out_strings,
                             struct ethtool_stats** out_stats,
                             uint32_t* out_num_stats) {
    SAH_TRACEZ_IN(ME);

    int sockfd;
    struct ifreq ifr;
    int num_stats;
    amxd_status_t rv = amxd_status_unknown_error;
    struct ethtool_gstrings* strings = NULL;
    struct ethtool_stats* stats = NULL;

    // Open a socket to interact with the network driver
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    when_true_trace(sockfd < 0, exit, ERROR, "Socket creation failed");

    // Set the interface name
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, interface_name, IFNAMSIZ - 1);

    // Query the number of statistics available
    num_stats = get_ethtool_stats_nb(sockfd, ifr);
    when_true_trace(num_stats == 0, exit, ERROR, "No statistics available");

    // Get statistic names
    rv = get_ethtool_stats_names(sockfd, ifr, num_stats, &strings);
    when_failed_trace(rv, exit, ERROR, "Failed to retreive stats names");

    // Get statistic values
    rv = get_ethtool_stats_values(sockfd, ifr, num_stats, &stats);
    when_failed_trace(rv, exit, ERROR, "Failed to retreive stats values");

    *out_strings = strings;
    *out_stats = stats;
    *out_num_stats = num_stats;

    rv = amxd_status_ok;

exit:
    close(sockfd);

    if(rv != amxd_status_ok) {
        free(stats);
        free(strings);
    }

    SAH_TRACEZ_OUT(ME);
    return rv;
}

static int set_rmonstats(const char* rmon_name,
                         uint64_t stat_value,
                         uint32_t int_type,
                         amxc_var_t* ret) {
    SAH_TRACEZ_IN(ME);

    amxd_status_t rv = amxd_status_unknown_error;
    amxc_var_t* help_var = NULL;

    help_var = amxc_var_get_key(ret, rmon_name, AMXC_VAR_FLAG_DEFAULT);
    when_null_trace(help_var, exit, ERROR, "Stats not found");

    switch(int_type) {
    case 32:
        rv = amxc_var_set(uint32_t, help_var, (uint32_t) stat_value + amxc_var_get_uint32_t(help_var));
        break;
    case 64:
        rv = amxc_var_set(uint64_t, help_var, stat_value + amxc_var_get_uint64_t(help_var));
        break;
    default:
        SAH_TRACEZ_INFO(ME, "Unknown option: %d", int_type);
    }

exit:
    SAH_TRACEZ_OUT(ME);
    return rv;
}

static int translate_ethtool_to_rmonstats(struct ethtool_gstrings* strings,
                                          struct ethtool_stats* stats,
                                          uint32_t num_stats,
                                          amxc_var_t* ret) {
    SAH_TRACEZ_IN(ME);

    typedef struct {
        const char* ethtool_name;
        const char* rmon_name;
        uint32_t int_type;
    } StatsMapping;

    StatsMapping mappings[] = {
        // Intel
        {"RxDroppedPkts", "DropEvents", 32},
        {"TxDroppedPkts", "DropEvents", 32},
        {"RxGoodBytes", "Bytes", 64},
        {"RxBadBytes", "Bytes", 64},
        {"RxGoodPkts", "Packets", 64},
        {"RxFCSErrorPkts", "Packets", 64},
        {"RxBroadcastPkts", "BroadcastPackets", 64},
        {"RxMulticastPkts", "MulticastPackets", 64},
        {"RxFCSErrorPkts", "CRCErroredPackets", 32},
        {"RxUnderSizeErrorPkts", "UndersizePackets", 32},
        {"RxOversizeErrorPkts", "OversizePackets", 32},
        {"Rx64BytePkts", "Packets64Bytes", 64},
        {"Rx127BytePkts", "Packets65to127Bytes", 64},
        {"Rx255BytePkts", "Packets128to255Bytes", 64},
        {"Rx511BytePkts", "Packets256to511Bytes", 64},
        {"Rx1023BytePkts", "Packets512to1023Bytes", 64},
        {"RxMaxBytePkts", "Packets1024to1518Bytes", 64},

        // Qualcomm
        {"rx_drop_frame_ctr", "DropEvents", 32},
        {"rx_bytes", "Bytes", 64},
        {"rx_frame", "Packets", 64},
        {"rx_broadcast", "BroadcastPackets", 64},
        {"rx_multicast", "MulticastPackets", 64},
        {"rx_crc_err", "CRCErroredPackets", 32},
        {"rx_undersize", "UndersizePackets", 32},
        {"rx_oversize", "OversizePackets", 32},
        {"rx_pkt64", "Packets64Bytes", 64},
        {"rx_pkt65to127", "Packets65to127Bytes", 64},
        {"rx_pkt128to255", "Packets128to255Bytes", 64},
        {"rx_pkt256to511", "Packets256to511Bytes", 64},
        {"rx_pkt512to1023", "Packets512to1023Bytes", 64},
        {"rx_pkt1024tomax", "Packets1024to1518Bytes", 64},

        {NULL, NULL, 0}
    };

    amxd_status_t rv = amxd_status_unknown_error;
    uint32_t i, j;

    when_null_trace(strings, exit, ERROR, "stats names is null");
    when_null_trace(stats, exit, ERROR, "stats values is null");
    when_null_trace(ret, exit, ERROR, "Ret variant is null");

    // Reset to 0 all RMONStats stats
    amxc_var_for_each(value, ret) {
        for(j = 0; mappings[j].rmon_name != NULL; j++) {
            if(strcmp(amxc_var_key(value), mappings[j].rmon_name) == 0) {
                amxc_var_set(uint32_t, value, (uint32_t) 0);
                break;
            }
        }
    }

    for(i = 0; i < num_stats; i++) {
        const char* stat_name = (const char*) (strings->data + i * ETH_GSTRING_LEN);
        uint64_t stat_value = (uint64_t) stats->data[i];
        for(j = 0; mappings[j].ethtool_name != NULL; j++) {
            if(strcmp(stat_name, mappings[j].ethtool_name) == 0) {
                set_rmonstats(mappings[j].rmon_name, stat_value, mappings[j].int_type, ret);
            }
        }
    }

    rv = amxd_status_ok;
exit:
    SAH_TRACEZ_OUT(ME);
    return rv;
}

static int get_stats_rmonstats(UNUSED const char* function_name,
                               amxc_var_t* args,
                               amxc_var_t* ret) {
    SAH_TRACEZ_IN(ME);

    amxd_status_t rv = amxd_status_unknown_error;
    struct ethtool_gstrings* strings = NULL;
    struct ethtool_stats* stats = NULL;
    uint32_t num_stats = 0;
    const char* intf_name = GET_CHAR(args, "network_intf");

    rv = get_ethtool_stats(intf_name, &strings, &stats, &num_stats);
    when_failed_trace(rv, exit, ERROR, "Failed to retreive ethtool stats");

    rv = translate_ethtool_to_rmonstats(strings, stats, num_stats, ret);
    when_failed_trace(rv, exit, ERROR, "Failed to translate ethtool to rmon stats");

exit:
    free(strings);
    free(stats);

    SAH_TRACEZ_OUT(ME);
    return rv;
}

static AMXM_CONSTRUCTOR module_start(void) {
    SAH_TRACEZ_IN(ME);
    amxm_shared_object_t* so = amxm_so_get_current();
    amxm_module_t* mod = NULL;

    amxm_module_register(&mod, so, MOD_RMONSTATS_CTRL);
    amxm_module_add_function(mod, "get-stats-rmonstats", get_stats_rmonstats);

    SAH_TRACEZ_OUT(ME);
    return 0;
}

static AMXM_DESTRUCTOR module_stop(void) {

    return 0;
}
