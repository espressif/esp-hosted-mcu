/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Wi-Fi config bitmasks shared by the protobuf-c and nanopb handlers. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_WIFI_CFG_H
#define EH_CP_FEAT_RPC_EXT_V2_WIFI_CFG_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_wifi.h"
#include "eh_cp_master_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 0, or ESP_ERR_INVALID_ARG for a mode the transport cannot carry. */
int eh_cp_wifi_set_mode_check(wifi_mode_t mode);

/* wifi_sta_config.bitmask: rm/btm/mbo/ft/owe/... flags and reserved bits. */
uint32_t eh_cp_wifi_sta_cfg_bitmask(const wifi_sta_config_t *sta, bool with_reserved);

/* wifi_sta_config.he_bitmask: HE/VHT flags, DCM fields and reserved bits. */
uint32_t eh_cp_wifi_sta_cfg_he_bitmask(const wifi_sta_config_t *sta, bool with_reserved);

/* The two above leave the reserved bits out, as the event path always did.
 * The two below set the flag fields from the host bitmasks, reserved bits
 * included, as set_config always did. */
void eh_cp_wifi_sta_cfg_apply_bitmask(wifi_sta_config_t *sta, uint32_t bitmask);
void eh_cp_wifi_sta_cfg_apply_he_bitmask(wifi_sta_config_t *sta, uint32_t he_bitmask);

/* wifi_sta_info.bitmask: phy flags, mesh child and reserved bits. */
uint32_t eh_cp_wifi_sta_info_bitmask(const wifi_sta_info_t *sta);

/* Fills dst from the host's init config: host values, except that
 * cache_tx_buf_num/feature_caps follow the local cache-TX setting and the
 * ext fields apply only when their bit is set in ext_present. */
wifi_init_config_t *eh_cp_wifi_init_cfg_merge(wifi_init_config_t *dst,
                                             const wifi_init_config_t *host,
                                             uint32_t ext_present);

#if EH_CP_SOC_WIFI_HE
/* wifi_itwt_setup_config.bitmask_1 */
uint32_t eh_cp_wifi_itwt_cfg_bitmask_1(const wifi_twt_setup_config_t *cfg);
void eh_cp_wifi_itwt_cfg_apply_bitmask_1(wifi_twt_setup_config_t *cfg, uint32_t bitmask_1);
#endif

#ifdef __cplusplus
}
#endif

#endif
