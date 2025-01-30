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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>
#include <regex.h>
#include <linux/sockios.h>
#include <linux/ethtool.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>

#include <yajl/yajl_gen.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxj/amxj_variant.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxut/amxut_util.h>

#include <amxo/amxo.h>
#include <amxm/amxm.h>

#include "../../include_priv/mod_ll_stats.h"
#include "test_module.h"

#define MOD_NAME "target_module"

#define NB_STAT 16
#define RX_DROP_EVENTS_VALUE 1000
#define TX_DROP_EVENTS_VALUE 1000
#define GOOD_BYTES_VALUE 1001
#define BAD_BYTES_VALUE 1001
#define GOOD_PACKETS_VALUE 1002
#define BROADCAST_PACKETS_VALUE 1003
#define MULTICAST_PACKETS_VALUE 1004
#define CRC_ERRORED_PACKETS_VALUE 1005
#define UNDERSIZE_PACKETS_VALUE 1006
#define OVERSIZE_PACKETS_VALUE 1007
#define PACKETS64_BYTES_VALUE 1008
#define PACKETS65TO127_BYTES_VALUE 1009
#define PACKETS128TO255_BYTES_VALUE 1010
#define PACKETS256TO511_BYTES_VALUE 1011
#define PACKETS512TO1023_BYTES_VALUE 1012
#define PACKETS1024TO1518_BYTES_VALUE 1013

int test_setup(UNUSED void** state) {

    return 0;
}

int test_teardown(UNUSED void** state) {

    return 0;
}

void test_can_load_module(UNUSED void** state) {
    amxm_shared_object_t* so = NULL;
    assert_int_equal(amxm_so_open(&so, MOD_NAME, "../modules_under_test/target_module.so"), 0);
}

void test_has_correct_functions(UNUSED void** state) {
    assert_true(amxm_has_function(MOD_NAME, MOD_RMONSTATS_CTRL, "get-stats-rmonstats"));
}

void test_can_fetch_ethtool_data(UNUSED void** state) {
    amxc_var_t var;
    amxc_var_t* on_read = NULL;

    amxc_var_init(&var);
    amxc_var_set_type(&var, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &var, "network_intf", "eth0");

    on_read = amxut_util_read_json_from_file("test_data/on_read_rmonstats_data.json");

    assert_int_equal(amxm_execute_function(MOD_NAME, MOD_RMONSTATS_CTRL, "get-stats-rmonstats", &var, on_read), 0);

    assert_int_equal(GET_UINT32(on_read, "DropEvents"), RX_DROP_EVENTS_VALUE + TX_DROP_EVENTS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Bytes"), GOOD_BYTES_VALUE + BAD_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets"), GOOD_PACKETS_VALUE + CRC_ERRORED_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "BroadcastPackets"), BROADCAST_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "MulticastPackets"), MULTICAST_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "CRCErroredPackets"), CRC_ERRORED_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "UndersizePackets"), UNDERSIZE_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "OversizePackets"), OVERSIZE_PACKETS_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets64Bytes"), PACKETS64_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets65to127Bytes"), PACKETS65TO127_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets128to255Bytes"), PACKETS128TO255_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets256to511Bytes"), PACKETS256TO511_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets512to1023Bytes"), PACKETS512TO1023_BYTES_VALUE);
    assert_int_equal(GET_UINT32(on_read, "Packets1024to1518Bytes"), PACKETS1024TO1518_BYTES_VALUE);

    amxc_var_clean(&var);
    amxc_var_delete(&on_read);
}

void test_can_close_module(UNUSED void** state) {
    assert_int_equal(amxm_close_all(), 0);
}

int __wrap_ioctl(int d, unsigned long op, struct ifreq* ifr) {
    int i;

    typedef struct {
        const char* ethtool_name;
        uint32_t int_value;
    } StatsMapping;

    StatsMapping mappings[] = {
        {"RxDroppedPkts", RX_DROP_EVENTS_VALUE},
        {"TxDroppedPkts", TX_DROP_EVENTS_VALUE},
        {"RxGoodBytes", GOOD_BYTES_VALUE},
        {"RxBadBytes", BAD_BYTES_VALUE},
        {"RxGoodPkts", GOOD_PACKETS_VALUE},
        {"RxFCSErrorPkts", CRC_ERRORED_PACKETS_VALUE},
        {"RxBroadcastPkts", BROADCAST_PACKETS_VALUE},
        {"RxMulticastPkts", MULTICAST_PACKETS_VALUE},
        {"RxUnderSizeErrorPkts", UNDERSIZE_PACKETS_VALUE},
        {"RxOversizeErrorPkts", OVERSIZE_PACKETS_VALUE},
        {"Rx64BytePkts", PACKETS64_BYTES_VALUE},
        {"Rx127BytePkts", PACKETS65TO127_BYTES_VALUE},
        {"Rx255BytePkts", PACKETS128TO255_BYTES_VALUE},
        {"Rx511BytePkts", PACKETS256TO511_BYTES_VALUE},
        {"Rx1023BytePkts", PACKETS512TO1023_BYTES_VALUE},
        {"RxMaxBytePkts", PACKETS1024TO1518_BYTES_VALUE},
        {NULL, 0}
    };

    struct ethtool_cmd {
        u_int32_t cmd;
    };

    struct ethtool_cmd* cmd;
    struct ethtool_sset_info* sset_info;
    struct ethtool_gstrings* strings;
    struct ethtool_stats* stats;

    cmd = (struct ethtool_cmd*) ifr->ifr_data;

    assert_string_equal(ifr->ifr_name, "eth0");
    assert_int_not_equal(d, 0);
    assert_int_equal(op, SIOCETHTOOL);

    switch(cmd->cmd) {
    case ETHTOOL_GSSET_INFO:
        sset_info = (struct ethtool_sset_info*) ifr->ifr_data;
        sset_info->sset_mask = 1;
        sset_info->data[0] = NB_STAT;
        break;
    case ETHTOOL_GSTRINGS:
        strings = (struct ethtool_gstrings*) ifr->ifr_data;

        for(i = 0; i < NB_STAT; i++) {
            char* stat_name = (char*) (strings->data + i * ETH_GSTRING_LEN);
            strcpy(stat_name, mappings[i].ethtool_name);
        }
        break;
    case ETHTOOL_GSTATS:
        stats = (struct ethtool_stats*) ifr->ifr_data;

        for(i = 0; i < NB_STAT; i++) {
            stats->data[i] = mappings[i].int_value;
        }
        break;
    }

    return 0;
}
