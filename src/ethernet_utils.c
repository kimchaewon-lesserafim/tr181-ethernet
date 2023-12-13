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

#if defined ETHTOOL_GLINKSETTINGS && defined ETHTOOL_SLINKSETTINGS
#include "ethernet_ethtool_utils.h"
#endif

#include "ethernet_utils.h"
#include "ethernet_mac.h"

#define ME "utils"

/**
 * @brief callback function for when the NetDev status changes
 */
static void _netdev_link_state_cb(UNUSED const char* const sig_name,
                                  const amxc_var_t* const data,
                                  void* const priv) {
    SAH_TRACEZ_IN(ME);
    ethernet_info_t* ethernet = NULL;
    const char* new_state = NULL;
    const char* old_state = NULL;

    when_null_trace(priv, exit, ERROR, "private data should contain data");
    ethernet = (ethernet_info_t*) priv;

    old_state = GETP_CHAR(data, "parameters.State.from");
    new_state = GETP_CHAR(data, "parameters.State.to");

    SAH_TRACEZ_INFO(ME, "%s State changed from %s to %s", ethernet->object->name, old_state, new_state);
    dm_ethernet_update_status(ethernet, new_state);

exit:
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief callback function for when the NetDev LLAddress changes
 */
static void _mac_address_update_cb(UNUSED const char* const sig_name,
                                   const amxc_var_t* const data,
                                   void* const priv) {
    SAH_TRACEZ_IN(ME);
    ethernet_info_t* ethernet = NULL;
    const char* new_mac = NULL;
    amxd_trans_t trans;
    amxd_trans_init(&trans);

    when_null_trace(priv, exit, ERROR, "private data should contain data");
    ethernet = (ethernet_info_t*) priv;

    new_mac = GETP_CHAR(data, "parameters.LLAddress.to");
    when_str_empty(new_mac, exit);

    SAH_TRACEZ_INFO(ME, "LLAddress for %s changed to %s", ethernet->object->name, new_mac);

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(cstring_t, &trans, "MACAddress", new_mac);
    when_failed_trace(amxd_trans_apply(&trans, ethernet_get_dm()), exit,
                      ERROR, "failed to update MACAddress to %s", new_mac);

exit:
    amxd_trans_clean(&trans);
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief Sets the Status parameter for the ethernet->object to the current State value in NetDev
 * @param ethernet pointer to ethernet info structure
 * @param ctx pointer to the bus context that provides NetDev.Link.
 */
static void netdev_link_get_initial_state(ethernet_info_t* ethernet, amxb_bus_ctx_t* ctx) {
    SAH_TRACEZ_IN(ME);
    int rv = AMXB_ERROR_UNKNOWN;
    amxc_var_t data;
    const char* new_state = NULL;
    amxc_string_t rel_path;

    amxc_string_init(&rel_path, 0);
    amxc_var_init(&data);

    when_null(ethernet, exit);

    if(ctx != NULL) {
        amxc_string_setf(&rel_path, "NetDev.Link.[Name==\"%s\"].State", ethernet->netdev_intf);
        rv = amxb_get(ctx, amxc_string_get(&rel_path, 0), 0, &data, 1);
        if(rv != AMXB_STATUS_OK) {
            SAH_TRACEZ_ERROR(ME, "NetDev link[%s] not found", ethernet->netdev_intf);
        } else {
            new_state = GETP_CHAR(&data, "0.0.State");
        }
    }
    if(new_state == NULL) {
        SAH_TRACEZ_ERROR(ME, "netdev status for %s could not be found", ethernet->netdev_intf);
        new_state = STATUS_ERROR;
    }

    dm_ethernet_update_status(ethernet, new_state);

exit:
    amxc_string_clean(&rel_path);
    amxc_var_clean(&data);
    SAH_TRACEZ_OUT(ME);
}

static void netdev_link_get_initial_mac(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    int rv = AMXB_ERROR_UNKNOWN;
    amxb_bus_ctx_t* ctx = ethernet_get_netdev_ctx();
    amxc_string_t rel_path;
    amxc_var_t data;
    amxd_trans_t trans;
    const char* mac_addr = NULL;

    amxc_string_init(&rel_path, 0);
    amxc_var_init(&data);
    amxd_trans_init(&trans);

    when_null_trace(ctx, exit, ERROR, "failed to find a bus context providing NetDev")

    amxc_string_setf(&rel_path, "NetDev.Link.[Name==\"%s\"].LLAddress", ethernet->netdev_intf);
    rv = amxb_get(ctx, amxc_string_get(&rel_path, 0), 0, &data, 1);
    when_failed_trace(rv, exit, ERROR, "NetDev link[%s] not found", ethernet->netdev_intf)

    mac_addr = GETP_CHAR(&data, "0.0.LLAddress");
    when_str_empty(mac_addr, exit);

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(cstring_t, &trans, "MACAddress", mac_addr);
    when_failed_trace(amxd_trans_apply(&trans, ethernet_get_dm()), exit,
                      ERROR, "failed to update MACAddress to %s", mac_addr);

exit:
    amxc_string_clean(&rel_path);
    amxc_var_clean(&data);
    amxd_trans_clean(&trans);
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief callback function for when a new Link is added to NetDev or
 * the name of an existing link changes
 */
static void _netdev_new_link_added_cb(UNUSED const char* const sig_name,
                                      UNUSED const amxc_var_t* const data,
                                      void* const priv) {
    SAH_TRACEZ_IN(ME);
    ethernet_info_t* ethernet = NULL;

    when_null_trace(priv, exit, ERROR, "private data should data");
    ethernet = (ethernet_info_t*) priv;

    SAH_TRACEZ_INFO(ME, "%s interface was added to NetDev", ethernet->netdev_intf);
    netdev_link_get_initial_state(ethernet, ethernet_get_netdev_ctx());

    if(ethernet->type == ETHERNET_INTERFACE) {
        netdev_link_get_initial_mac(ethernet);
    } else if(ethernet->type == ETHERNET_LINK) {
        handle_mac_address(ethernet);
    }

exit:
    SAH_TRACEZ_OUT(ME);
    return;
}

static amxd_status_t reset_ethtool(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_unknown_error;
    amxd_dm_t* dm = ethernet_get_dm();
    amxd_trans_t trans;
    amxd_trans_init(&trans);

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change state");
    when_null_trace(ethernet->object, exit, ERROR, "object should not be NULL, can not change state");

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(int32_t, &trans, "CurrentBitRate", 0);
    amxd_trans_set_value(cstring_t, &trans, "CurrentDuplexMode", "Unknown");
    rv = amxd_trans_apply(&trans, dm);

exit:
    amxd_trans_clean(&trans);
    SAH_TRACEZ_OUT(ME);
    return rv;
}

/**
 * @brief Changes the objects status in the datamodel
 * @param object the object pointer
 * @param status char* value containing the NetDev state
 * @return amxd_status_ok when the all actions are applied, otherwise an other error code and no changes in the data model are done.
 */
amxd_status_t dm_ethernet_update_status(ethernet_info_t* ethernet, const char* status) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_invalid_function_argument;
    amxd_dm_t* dm = ethernet_get_dm();
    amxd_trans_t trans;
    const char* new_status = NULL;
    amxd_trans_init(&trans);

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change state");
    when_null_trace(ethernet->object, exit, ERROR, "object should not be NULL, can not change state");
    when_str_empty(status, exit);

    if(strcmp(status, "notpresent") == 0) {
        new_status = "NotPresent";
    } else if(strcmp(status, "down") == 0) {
        new_status = "Down";
    } else if(strcmp(status, "lowerlayerdown") == 0) {
        new_status = "LowerLayerDown";
    } else if(strcmp(status, "dormant") == 0) {
        new_status = "Dormant";
    } else if(strcmp(status, "up") == 0) {
        new_status = "Up";
    } else if(strcmp(status, "Error") == 0) {
        new_status = "Error";
    } else {
        new_status = "Unknown";
    }

    if(strcmp(status, "up") == 0) {
        dm_ethernet_ethtool_update(ethernet);
        handle_mac_address(ethernet);
    } else {
        reset_ethtool(ethernet);
    }

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(cstring_t, &trans, "Status", new_status);
    rv = amxd_trans_apply(&trans, dm);
    ethernet->last_change = get_system_uptime();

exit:
    amxd_trans_clean(&trans);
    SAH_TRACEZ_OUT(ME);
    return rv;
}

amxd_status_t dm_ethernet_ethtool_ioctl(uint32_t cmd, const char* name, struct ethtool_cmd* ecmd) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_unknown_error;
    struct ifreq ifr;
    int fd = -1;

    when_null(ecmd, exit);
    when_null(name, exit);
    when_str_empty(name, exit);

    memset(&ifr, 0, sizeof(ifr));
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    when_true_trace(fd == -1, exit, ERROR, "socket creation failed - %s", strerror(errno));

    ecmd->cmd = cmd;
    ifr.ifr_data = (caddr_t) ecmd;
    strncpy(ifr.ifr_name, name, IF_NAMESIZE);
    ifr.ifr_name[IF_NAMESIZE - 1] = '\0';
    when_failed_trace(ioctl(fd, SIOCETHTOOL, &ifr), close_fd, INFO, "ioctl call failed - %s", strerror(errno));
    rv = amxd_status_ok;

close_fd:
    close(fd);
exit:
    SAH_TRACEZ_OUT(ME);
    return rv;
}

amxd_status_t ethtool_set(const char* name, int32_t speed, const char* duplex) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_invalid_value;
    struct ethtool_cmd ecmd;

    when_str_empty(name, exit);

    memset(&ecmd, 0, sizeof(ecmd));
    rv = dm_ethernet_ethtool_ioctl(ETHTOOL_GSET, name, &ecmd);
    when_failed_trace(rv, exit, ERROR, "Failed to perform GSET");
    when_false_trace((ecmd.duplex <= 2), exit, ERROR, "ioctl returned a malformed value %d", ecmd.duplex);

    rv = amxd_status_invalid_value;
    ecmd.duplex = DUPLEX_UNKNOWN;
    if(0 == strcmp("Full", duplex)) {
        ecmd.duplex = DUPLEX_FULL;
    } else if(0 == strcmp("Half", duplex)) {
        ecmd.duplex = DUPLEX_HALF;
    }

    switch(speed) {
    case SPEED_UNKNOWN:     // -1
        speed = ethernet_ethtool_get_biterate(&ecmd);
        ethtool_cmd_speed_set(&ecmd, speed);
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
        ethtool_cmd_speed_set(&ecmd, speed);
        break;
    default:
        SAH_TRACEZ_ERROR(ME, "Can not change the configuration, MaxBitRate out of specification");
        goto exit;
    }

    rv = dm_ethernet_ethtool_ioctl(ETHTOOL_SSET, name, &ecmd);

exit:
    SAH_TRACEZ_OUT(ME);
    return rv;
}

amxd_status_t dm_ethernet_ethtool_update(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_unknown_error;
#ifdef __ETHERNET_MANAGER_ETHTOOL_UTILS_H__
    rv = dm_ethernet_ethtool_linksettings_update(ethernet);
#else
    amxd_dm_t* dm = ethernet_get_dm();
    amxd_trans_t trans;
    struct ethtool_cmd ecmd;
    const char* duplex_mode[] = {"Half", "Full", "Unknown"};
    const char* name = ethernet->netdev_intf;

    amxd_trans_init(&trans);

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change state");
    when_null_trace(ethernet->object, exit, ERROR, "object should not be NULL, can not change state");
    when_str_empty(name, exit);

    memset(&ecmd, 0, sizeof(ecmd));

    rv = dm_ethernet_ethtool_ioctl(ETHTOOL_GSET, name, &ecmd);

    when_false_trace((ecmd.duplex <= 2), exit, ERROR, "ioctl returned a malformed value");

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ethernet->object);
    amxd_trans_set_value(int32_t, &trans, "CurrentBitRate", ecmd.speed);
    amxd_trans_set_value(cstring_t, &trans, "CurrentDuplexMode", duplex_mode[ecmd.duplex]);
    rv = amxd_trans_apply(&trans, dm);

exit:
    amxd_trans_clean(&trans);
#endif
    SAH_TRACEZ_OUT(ME);
    return rv;
}

int32_t ethernet_ethtool_get_biterate(const struct ethtool_cmd* ecmd) {
    SAH_TRACEZ_IN(ME);
    struct _capabilities {
        uint32_t caps;
        int32_t speed;
    } capabilities[] = {
        {SUPPORTED_10baseT_Half, 10},
        {SUPPORTED_10baseT_Full, 100},
        {SUPPORTED_100baseT_Half, 100},
        {SUPPORTED_100baseT_Full, 100},
        {SUPPORTED_1000baseT_Half, 1000},
        {SUPPORTED_1000baseT_Full, 1000},
        {SUPPORTED_10000baseT_Full, 1000},
        {SUPPORTED_2500baseX_Full, 2500},
        {SUPPORTED_1000baseKX_Full, 1000},
        {SUPPORTED_10000baseKX4_Full, 10000},
        {SUPPORTED_10000baseKR_Full, 10000},
        {SUPPORTED_10000baseR_FEC, 10000},
        {SUPPORTED_20000baseMLD2_Full, 20000},
        {SUPPORTED_20000baseKR2_Full, 20000},
#ifdef SUPPORTED_40000baseKR4_Full
        {SUPPORTED_40000baseKR4_Full, 40000},
        {SUPPORTED_40000baseCR4_Full, 40000},
        {SUPPORTED_40000baseSR4_Full, 40000},
        {SUPPORTED_40000baseLR4_Full, 40000},
#endif
#ifdef SUPPORTED_56000baseKR4_Full
        {SUPPORTED_56000baseKR4_Full, 56000},
        {SUPPORTED_56000baseCR4_Full, 56000},
        {SUPPORTED_56000baseSR4_Full, 56000},
        {SUPPORTED_56000baseLR4_Full, 56000},
#endif
    };
    size_t nr_capabilities = sizeof(capabilities) / sizeof(capabilities[0]);
    size_t i = 0;
    int32_t speed = 10;

    for(i = nr_capabilities - 1; i > 0; i--) {
        if(ecmd->supported & capabilities[i].caps) {
            return capabilities[i].speed;
        }
    }
    SAH_TRACEZ_OUT(ME);
    return speed;
}

amxd_status_t dm_ethernet_ethtool_set(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_invalid_value;
    amxc_var_t params;
    const char* name = NULL;

    amxc_var_init(&params);

    when_null_trace(ethernet, exit, ERROR, "Ethernet info can not be NULL, can not change configuration");
    name = ethernet->netdev_intf;
    when_str_empty_trace(name, exit, ERROR, "Interface name can not be empty");

    amxd_object_get_params(ethernet->object, &params, amxd_dm_access_protected);

#ifdef __ETHERNET_MANAGER_ETHTOOL_UTILS_H__
    rv = dm_ethernet_ethtool_set_linksettings(name, GET_INT32(&params, "MaxBitRate"), GET_CHAR(&params, "DuplexMode"));
#else
    rv = ethtool_set(name, GET_INT32(&params, "MaxBitRate"), GET_CHAR(&params, "DuplexMode"));
#endif

exit:
    amxc_var_clean(&params);
    SAH_TRACEZ_OUT(ME);
    return rv;
}

/**
 * @brief Create a new subscription on NetDev to listen to add events for this ethernet instance
 * @param ethernet pointer to the ethernet info structure where to store the subscription
 */
void netdev_link_added_subscription_new(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxb_bus_ctx_t* ctx = NULL;
    amxc_string_t expr;

    amxc_string_init(&expr, 0);

    when_null(ethernet, exit);
    when_null_trace(ethernet->netdev_intf, exit, ERROR, "not a valid netdev interface");

    ctx = ethernet_get_netdev_ctx();
    when_null_trace(ctx, exit, WARNING, "ctx not known, no subscription created");

    amxc_string_setf(&expr, "notification == 'dm:instance-added' && path == 'NetDev.Link.' " \
                     "&& parameters.Alias == '%s'", ethernet->netdev_intf);

    amxb_subscription_new(&(ethernet->netdev_new_link_subscription), ctx, "NetDev.Link.",
                          amxc_string_get(&expr, 0), _netdev_new_link_added_cb, ethernet);
    when_null_trace(ethernet->netdev_new_link_subscription, exit, WARNING, "failed to create subscription");

exit:
    amxc_string_clean(&expr);
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief Create a new subscription on NetDev that listens for changes to State
 * @param ethernet pointer to the ethernet info structure where to store the subscription
 */
void netdev_link_state_subscription_new(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxb_bus_ctx_t* ctx = NULL;
    amxc_string_t expr;

    amxc_string_init(&expr, 0);

    when_null(ethernet, exit);
    when_str_empty_trace(ethernet->netdev_intf, exit, ERROR, "not a valid netdev interface");

    ctx = ethernet_get_netdev_ctx();
    when_null_trace(ctx, exit, WARNING, "ctx not known, no subscription created");

    amxc_string_setf(&expr, "eobject == 'NetDev.Link.[%s].' && "
                     "contains('parameters.State')", ethernet->netdev_intf);
    if(ethernet->netdev_status_subscription != NULL) {
        amxb_subscription_delete(&(ethernet->netdev_status_subscription));
    }

    amxb_subscription_new(&(ethernet->netdev_status_subscription), ctx, "NetDev.Link.",
                          amxc_string_get(&expr, 0), _netdev_link_state_cb, ethernet);
    when_null_trace(ethernet->netdev_status_subscription, exit, WARNING, "failed to create subscription");
    netdev_link_get_initial_state(ethernet, ctx);

exit:
    amxc_string_clean(&expr);
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief Create a new subscription on NetDev that listens for changes to LLAddress
 * @param ethernet pointer to the ethernet info structure where to store the subscription
 */
void netdev_link_mac_address_subscription_new(ethernet_info_t* ethernet) {
    SAH_TRACEZ_IN(ME);
    amxb_bus_ctx_t* ctx = NULL;
    amxc_string_t expr;

    amxc_string_init(&expr, 0);

    when_null(ethernet, exit);
    when_str_empty_trace(ethernet->netdev_intf, exit, ERROR, "not a valid netdev interface");

    ctx = ethernet_get_netdev_ctx();
    when_null_trace(ctx, exit, WARNING, "ctx not known, no subscription created");

    amxc_string_setf(&expr, "eobject == 'NetDev.Link.[%s].' && "
                     "contains('parameters.LLAddress')", ethernet->netdev_intf);
    if(ethernet->netdev_mac_subscription != NULL) {
        amxb_subscription_delete(&(ethernet->netdev_mac_subscription));
    }

    amxb_subscription_new(&(ethernet->netdev_mac_subscription), ctx, "NetDev.Link.",
                          amxc_string_get(&expr, 0), _mac_address_update_cb, ethernet);
    when_null_trace(ethernet->netdev_mac_subscription, exit, WARNING, "failed to create subscription");
    netdev_link_get_initial_mac(ethernet);

exit:
    amxc_string_clean(&expr);
    SAH_TRACEZ_OUT(ME);
    return;
}

/**
 * @brief Initialize a new ethernet info structure
 * @param ethernet pointer to ethernet info structure
 */
amxd_status_t ethernet_info_new(ethernet_info_t** ethernet, const char* netdev_intf) {
    SAH_TRACEZ_IN(ME);
    amxd_status_t rv = amxd_status_invalid_function_argument;

    when_null_trace(ethernet, exit, ERROR, "interface can not be null, invalid argument");
    when_str_empty(netdev_intf, exit);

    *ethernet = (ethernet_info_t*) calloc(1, sizeof(ethernet_info_t));
    when_null_status(*ethernet, exit, rv = amxd_status_out_of_mem);

    (*ethernet)->last_change = get_system_uptime();
    (*ethernet)->netdev_intf = strndup(netdev_intf, 64);
    when_null_status((*ethernet)->netdev_intf, clean, rv = amxd_status_unknown_error);

    rv = amxd_status_ok;

clean:
    if(rv != amxd_status_ok) {
        free(*ethernet);
        *ethernet = NULL;
    }
exit:
    SAH_TRACEZ_OUT(ME);
    return rv;
}

/**
 * @brief Cleanup a ethernet info structure
 * @param ethernet pointer to the ethernet info structure
 */
amxd_status_t ethernet_info_clean(ethernet_info_t** ethernet) {
    SAH_TRACEZ_IN(ME);
    if(!ethernet || !(*ethernet)) {
        goto exit;
    }

    free((*ethernet)->netdev_intf);
    amxb_subscription_delete(&(*ethernet)->netdev_status_subscription);
    amxb_subscription_delete(&(*ethernet)->netdev_new_link_subscription);
    amxb_subscription_delete(&(*ethernet)->netdev_mac_subscription);
    free((*ethernet)->link_name);
    free(*ethernet);
    *ethernet = NULL;

exit:
    SAH_TRACEZ_OUT(ME);
    return amxd_status_ok;
}

/**
 * @brief Enable or disable an interface or link.
 *  Links can only be toggled if the LowerLayers parameter is empty.
 * @param ethernet pointer to the ethernet info structure
 * @param enable Boolean to indicate whether the interface should be
 *               enabled or disabled
 * @return 0 in case of success, non 0 otherwise
 */
int ethernet_info_set_enabled(ethernet_info_t* ethernet, bool enable) {
    SAH_TRACEZ_IN(ME);
    int ret = -1;

    when_null_trace(ethernet, exit, ERROR, "interface can not be null, invalid argument");
    if(ethernet->type != ETHERNET_INTERFACE) {
        char* llayers = amxd_object_get_value(cstring_t, ethernet->object, "LowerLayers", NULL);
        if((llayers != NULL) && (*llayers != 0)) {
            SAH_TRACEZ_INFO(ME, "Link Enable only works for Links with no LowerLayers set");
            ret = 0;
            free(llayers);
            goto exit;
        }
        free(llayers);
    }

    ret = set_ethernet_enabled(ethernet->netdev_intf, enable);

exit:
    SAH_TRACEZ_OUT(ME);
    return ret;
}

uint32_t get_system_uptime(void) {
    SAH_TRACEZ_IN(ME);
    uint32_t uptime = 0;
    struct sysinfo info;
    when_failed_trace(sysinfo(&info), exit, ERROR, "Could not read total uptime of the system");
    uptime = info.uptime;
exit:
    SAH_TRACEZ_OUT(ME);
    return uptime;
}
