/*
 * SPDX-FileCopyrightText: 2021-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* MCU RPC extension — registers a single req/evt range and forwards via hooks.c. */

#include <assert.h>
#include "esp_log.h"
#include "esp_err.h"

#include "eh_cp_core.h"           /* EH_CP_FEAT_REGISTER */
#include "eh_cp_master_config.h"  /* EH_CP_XXX aliases */
#if EH_CP_FEAT_RPC_EXT_V2_READY
#include "eh_caps.h"             /* capability bit definitions          */
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_rpc_ids.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h" /* mcu_rpc_req_prep, mcu_rpc_evt_prep */
#if EH_CP_RPC_CODEC_NANOPB
#include "eh_cp_feat_rpc_ext_v2_npb.h"
#endif
#if EH_CP_FEAT_PEER_DATA_READY
#include "eh_cp_feat_peer_data.h" /* register_send_fn */
#endif
#include "eh_check.h"

/* Priority 60 — after host_ps (50) but BEFORE the CLI (80). The CLI's init
 * blocks ~half a second; if the RPC dispatch handlers register after it, an
 * early host RPC (e.g. wifi init right after the transport comes up) hits the
 * dispatcher with no handlers registered (count=0) → the CP errors the request
 * and the host aborts. Registering here guarantees the handlers exist before the
 * CP ever dispatches a host request. */
#if EH_CP_FEAT_RPC_EXT_V2_AUTO_INIT
EH_CP_FEAT_REGISTER(eh_cp_feat_rpc_ext_v2_init,
                   eh_cp_feat_rpc_ext_v2_deinit,
                   "rpc_mcu", tskNO_AFFINITY, 60);
#endif

static const char *TAG = "ehcp_mcu_core";

/* eh_rpc.proto: Req 0x100/0x184, Evt 0x300/0x315 — exclude sentinels. */
#define MCU_REQ_MSG_ID_MIN    (EH_RPC_ID(Req_Base)   + 1)
#define MCU_REQ_MSG_ID_MAX    (EH_RPC_ID(Req_Max)    - 1)
#define MCU_EVT_MSG_ID_MIN    (EH_RPC_ID(Event_Base) + 1)
#define MCU_EVT_MSG_ID_MAX    (EH_RPC_ID(Event_Max)  - 1)

static bool g_mcu_rpc_registered = false;

#if EH_CP_RPC_CODEC_NANOPB
#define MCU_REQ_PREP  eh_cp_rpc_npb_req_prep
#define MCU_EVT_PREP  eh_cp_rpc_npb_evt_prep
#else
#define MCU_REQ_PREP  mcu_rpc_req_prep
#define MCU_EVT_PREP  mcu_rpc_evt_prep
#endif

#if EH_CP_FEAT_PEER_DATA_READY
/* peer_data → RPC: emit the CustomRpc event. eh_cp_rpc_send_event() encodes
 * synchronously, so data only has to live until it returns. */
static esp_err_t peer_data_rpc_send(uint32_t msg_id,
        const uint8_t *data, size_t len)
{
    const eh_cp_custom_evt_t e = { .msg_id = msg_id, .data = data, .len = len };

    return eh_cp_rpc_send_event(EH_RPC_ID(Event_CustomRpc), &e, sizeof(e));
}
#endif /* EH_CP_FEAT_PEER_DATA_READY */


esp_err_t eh_cp_feat_rpc_ext_v2_init(void)
{
    ESP_LOGI(TAG, "rpc_mcu init: enter (READY=%d AUTO_INIT=%d)",
             (int)EH_CP_FEAT_RPC_EXT_V2_READY,
             (int)EH_CP_FEAT_RPC_EXT_V2_AUTO_INIT);

    assert(eh_cp_feat_rpc_is_ready());

    if (g_mcu_rpc_registered) {
        ESP_LOGD(TAG, "MCU RPC already registered");
        return ESP_OK;
    }

    esp_err_t ret;

    ret = eh_cp_rpc_req_register_out(MCU_REQ_MSG_ID_MIN, MCU_REQ_MSG_ID_MAX,
                                     MCU_REQ_PREP, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register MCU req range: %s", esp_err_to_name(ret));
        return ret;
    }

    EH_CHECK_OK_WARN(eh_cp_rpc_req_register_slow(EH_RPC_ID(Req_WifiScanStart)));

    ret = eh_cp_rpc_evt_register_out(MCU_EVT_MSG_ID_MIN, MCU_EVT_MSG_ID_MAX,
                                     MCU_EVT_PREP, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register MCU evt range: %s", esp_err_to_name(ret));
        return ret;
    }

    g_mcu_rpc_registered = true;
    ESP_LOGI(TAG, "MCU RPC registered: req [0x%04x,0x%04x], evt [0x%04x,0x%04x]",
             MCU_REQ_MSG_ID_MIN, MCU_REQ_MSG_ID_MAX,
             MCU_EVT_MSG_ID_MIN, MCU_EVT_MSG_ID_MAX);

#if EH_CP_FEAT_WIFI_READY
    EH_CHECK_OK_WARN(eh_cp_feat_rpc_ext_v2_register_wifi_evt_handlers());
#endif
#if EH_CP_FEAT_SYSTEM_READY
    EH_CHECK_OK_WARN(eh_cp_feat_rpc_ext_v2_register_system_evt_handlers());
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
    EH_CHECK_OK_WARN(eh_cp_feat_register_nw_split_evt_handlers());
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
    EH_CHECK_OK_WARN(eh_cp_feat_register_dpp_evt_handlers());
#endif

#if EH_CP_FEAT_PEER_DATA_READY
    eh_cp_feat_peer_data_register_send_fn(peer_data_rpc_send);
#endif

    return ESP_OK;
}

esp_err_t eh_cp_feat_rpc_ext_v2_deinit(void)
{
    if (!g_mcu_rpc_registered) {
        return ESP_OK;
    }

#if EH_CP_FEAT_PEER_DATA_READY
    eh_cp_feat_peer_data_register_send_fn(NULL);
#endif

#if EH_CP_FEAT_WIFI_EXT_DPP_READY
    EH_CHECK_OK_WARN(eh_cp_feat_unregister_dpp_evt_handlers());
#endif
#if EH_CP_FEAT_WIFI_READY
    EH_CHECK_OK_WARN(eh_cp_feat_rpc_ext_v2_unregister_wifi_evt_handlers());
#endif
#if EH_CP_FEAT_SYSTEM_READY
    EH_CHECK_OK_WARN(eh_cp_feat_rpc_ext_v2_unregister_system_evt_handlers());
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
    EH_CHECK_OK_WARN(eh_cp_feat_unregister_nw_split_evt_handlers());
#endif

    /* Remove table entries so a future re-init can re-register cleanly. */
    EH_CHECK_OK_WARN(eh_cp_rpc_req_unregister(MCU_REQ_MSG_ID_MIN,
                                                                     MCU_REQ_MSG_ID_MAX));
    EH_CHECK_OK_WARN(eh_cp_rpc_evt_unregister(MCU_EVT_MSG_ID_MIN,
                                                                     MCU_EVT_MSG_ID_MAX));

    g_mcu_rpc_registered = false;
    ESP_LOGI(TAG, "MCU RPC deinit complete");
    return ESP_OK;
}
#endif /* EH_CP_FEAT_RPC_EXT_V2_READY */
