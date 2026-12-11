/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* CP RPC V2 common header: plain C and ESP-IDF types only. Both codec impls
 * (src/pbc, src/npb) implement these; CMake links one of them. */

#ifndef EH_CP_RPC_V2_H
#define EH_CP_RPC_V2_H

#include <stdint.h>
#include "esp_err.h"
#include "eh_cp_master_config.h"
#include "eh_cp_rpc_out.h"

esp_err_t eh_cp_rpc_v2_req_prep(void *ctx, uint32_t msg_id, const uint8_t *in,
                                uint16_t in_len, eh_cp_rpc_out_t *out);
esp_err_t eh_cp_rpc_v2_evt_prep(void *ctx, uint32_t event_id, const void *data,
                                uint16_t len, eh_cp_rpc_out_t *out);

/* rpc_v2.proto id ranges (exclusive); each codec checks its generated ids. */
#define EH_RPC_V2_REQ_BASE      256
#define EH_RPC_V2_REQ_MAX       411
#define EH_RPC_V2_EVT_BASE      768
#define EH_RPC_V2_EVT_MAX       791

/* Groups named in eh_cp_rpc_v2_list.h: 1 when the group is built in. */
#define EH_RPC_ON_ALWAYS 1
#if EH_CP_FEAT_WIFI_READY
#  define EH_RPC_ON_WIFI 1
#else
#  define EH_RPC_ON_WIFI 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_WIFI_DUALBAND
#  define EH_RPC_ON_WIFI_DUALBAND 1
#else
#  define EH_RPC_ON_WIFI_DUALBAND 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_SOC_WIFI_HE
#  define EH_RPC_ON_WIFI_HE 1
#else
#  define EH_RPC_ON_WIFI_HE 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ENT_READY
#  define EH_RPC_ON_WIFI_ENT 1
#else
#  define EH_RPC_ON_WIFI_ENT 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ENT_READY && EH_CP_WIFI_GOT_EAP_OKC
#  define EH_RPC_ON_WIFI_ENT_OKC 1
#else
#  define EH_RPC_ON_WIFI_ENT_OKC 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ENT_READY && EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME
#  define EH_RPC_ON_WIFI_ENT_DOMAIN 1
#else
#  define EH_RPC_ON_WIFI_ENT_DOMAIN 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ENT_READY && EH_CP_WIFI_GOT_SET_EAP_METHODS
#  define EH_RPC_ON_WIFI_ENT_METHODS 1
#else
#  define EH_RPC_ON_WIFI_ENT_METHODS 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_DPP_READY
#  define EH_RPC_ON_WIFI_DPP 1
#else
#  define EH_RPC_ON_WIFI_DPP 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ITWT_READY
#  define EH_RPC_ON_WIFI_ITWT 1
#else
#  define EH_RPC_ON_WIFI_ITWT 0
#endif
#if EH_CP_FEAT_WIFI_READY && EH_CP_FEAT_WIFI_EXT_ITWT_READY && EH_CP_WIFI_HE_GT_IDF_5_3
#  define EH_RPC_ON_WIFI_ITWT_TWT_CFG 1
#else
#  define EH_RPC_ON_WIFI_ITWT_TWT_CFG 0
#endif
#if EH_CP_FEAT_SYSTEM_READY
#  define EH_RPC_ON_SYSTEM 1
#else
#  define EH_RPC_ON_SYSTEM 0
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
#  define EH_RPC_ON_GPIO_EXP 1
#else
#  define EH_RPC_ON_GPIO_EXP 0
#endif
#if EH_CP_FEAT_PHY_ANT_READY
#  define EH_RPC_ON_PHY_ANT 1
#else
#  define EH_RPC_ON_PHY_ANT 0
#endif
#if EH_CP_FEAT_RF_CERT_READY
#  define EH_RPC_ON_RF_CERT 1
#else
#  define EH_RPC_ON_RF_CERT 0
#endif
#if EH_CP_FEAT_RF_CERT_READY && EH_CP_FEAT_RF_CERT_WIFI
#  define EH_RPC_ON_RF_CERT_WIFI 1
#else
#  define EH_RPC_ON_RF_CERT_WIFI 0
#endif
#if EH_CP_FEAT_RF_CERT_READY && EH_CP_FEAT_RF_CERT_WIFI && EH_CP_FEAT_RF_CERT_HE
#  define EH_RPC_ON_RF_CERT_WIFI_HE 1
#else
#  define EH_RPC_ON_RF_CERT_WIFI_HE 0
#endif
#if EH_CP_FEAT_RF_CERT_READY && EH_CP_FEAT_RF_CERT_BLE
#  define EH_RPC_ON_RF_CERT_BLE 1
#else
#  define EH_RPC_ON_RF_CERT_BLE 0
#endif
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
#  define EH_RPC_ON_MEM_MONITOR 1
#else
#  define EH_RPC_ON_MEM_MONITOR 0
#endif
#if EH_CP_FEAT_CP_EXT_COEX_READY
#  define EH_RPC_ON_COEX 1
#else
#  define EH_RPC_ON_COEX 0
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
#  define EH_RPC_ON_NW_SPLIT 1
#else
#  define EH_RPC_ON_NW_SPLIT 0
#endif
#if EH_CP_FEAT_PEER_DATA_READY
#  define EH_RPC_ON_PEER_DATA 1
#else
#  define EH_RPC_ON_PEER_DATA 0
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
#  define EH_RPC_ON_BT_TX_POWER 1
#else
#  define EH_RPC_ON_BT_TX_POWER 0
#endif

/* An undefined condition would leave its group off without a warning. */
#if !defined(EH_CP_FEAT_WIFI_READY) || \
    !defined(EH_CP_WIFI_DUALBAND) || \
    !defined(EH_CP_SOC_WIFI_HE) || \
    !defined(EH_CP_FEAT_WIFI_EXT_ENT_READY) || \
    !defined(EH_CP_WIFI_GOT_EAP_OKC) || \
    !defined(EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME) || \
    !defined(EH_CP_WIFI_GOT_SET_EAP_METHODS) || \
    !defined(EH_CP_FEAT_WIFI_EXT_DPP_READY) || \
    !defined(EH_CP_FEAT_WIFI_EXT_ITWT_READY) || \
    !defined(EH_CP_WIFI_HE_GT_IDF_5_3) || \
    !defined(EH_CP_FEAT_SYSTEM_READY) || \
    !defined(EH_CP_FEAT_GPIO_EXP_READY) || \
    !defined(EH_CP_FEAT_PHY_ANT_READY) || \
    !defined(EH_CP_FEAT_RF_CERT_READY) || \
    !defined(EH_CP_FEAT_RF_CERT_WIFI) || \
    !defined(EH_CP_FEAT_RF_CERT_HE) || \
    !defined(EH_CP_FEAT_RF_CERT_BLE) || \
    !defined(EH_CP_FEAT_DEBUG_MEM_MONITOR_READY) || \
    !defined(EH_CP_FEAT_CP_EXT_COEX_READY) || \
    !defined(EH_CP_FEAT_NW_SPLIT_READY) || \
    !defined(EH_CP_FEAT_PEER_DATA_READY) || \
    !defined(EH_CP_FEAT_BT_READY) || \
    !defined(EH_CP_FEAT_BT_TX_POWER_READY)
#  error "a condition of an RPC group is not defined"
#endif

/* EH_RPC_IF(group, x) is x when the group is on, else nothing. */
#define EH_RPC_IF(group, ...)          EH_RPC_IF_(EH_RPC_ON_##group, __VA_ARGS__)
#define EH_RPC_IF_(group_on, ...)      EH_RPC_IF__(group_on, __VA_ARGS__)
#define EH_RPC_IF__(group_on, ...)     EH_RPC_IF_##group_on(__VA_ARGS__)
#define EH_RPC_IF_1(...)        __VA_ARGS__
#define EH_RPC_IF_0(...)

#endif
