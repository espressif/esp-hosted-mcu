/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_WIFI_READY
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "eh_transport.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_scan.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#include "eh_common.h"
#include "eh_cp_linker_tags.h"
#include "eh_cp_feat_wifi_event.h"
#include "eh_cp_feat_wifi.h"
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_cp_feat_nw_split.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#include "esp_wifi_he.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
  #include "esp_dpp.h"
  #include "eh_cp_feat_wifi_ext_dpp_event.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#include "esp_eap_client.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#endif
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_WIFI_READY
static const char* TAG = "ehcp_wifi_rpc";

#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#if EH_CP_WIFI_HE_GT_IDF_5_3
esp_err_t req_wifi_sta_twt_config(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiStaTwtConfig *req_payload = req->req_wifi_sta_twt_config;
	RpcRespWifiStaTwtConfig *resp_payload = resp->resp_wifi_sta_twt_config;

	/* config is an optional nested message; reject NULL rather than deref. */
	RPC_RET_FAIL_IF(!req_payload->config);
	wifi_twt_config_t wifi_twt_config = {0};
	wifi_twt_config.post_wakeup_event = req_payload->config->post_wakeup_event;
#if EH_CP_WIFI_GOT_TWT_KEEP_ALIVE
	wifi_twt_config.twt_enable_keep_alive = req_payload->config->twt_enable_keep_alive;
#endif

	RPC_RET_FAIL_IF(esp_wifi_sta_twt_config(&wifi_twt_config));

	return ESP_OK;
}

#endif
esp_err_t req_wifi_sta_itwt_setup(Rpc *req, Rpc *resp, void *priv_data)
{
  #if EH_CP_WIFI_HE_GT_IDF_5_3
	wifi_itwt_setup_config_t cfg = {0};
  #else
	wifi_twt_setup_config_t cfg = {0};
  #endif

	RpcReqWifiStaItwtSetup *req_payload = req->req_wifi_sta_itwt_setup;
	RpcRespWifiStaItwtSetup *resp_payload = resp->resp_wifi_sta_itwt_setup;

  #if EH_CP_WIFI_HE_GT_IDF_5_3
	wifi_itwt_setup_config_t * p_a_cfg = &cfg;
  #else
	wifi_twt_setup_config_t * p_a_cfg = &cfg;
  #endif
	WifiItwtSetupConfig *p_c_cfg = req_payload->setup_config;

	/* setup_config is an optional nested message; reject NULL rather than deref. */
	RPC_RET_FAIL_IF(!p_c_cfg);
	p_a_cfg->setup_cmd = p_c_cfg->setup_cmd;
	eh_cp_wifi_itwt_cfg_apply_bitmask_1(p_a_cfg, p_c_cfg->bitmask_1);
	EH_ASSIGN_NARROW(p_a_cfg->min_wake_dura, p_c_cfg->min_wake_dura);
	EH_ASSIGN_NARROW(p_a_cfg->wake_invl_mant, p_c_cfg->wake_invl_mant);
	EH_ASSIGN_NARROW(p_a_cfg->twt_id, p_c_cfg->twt_id);
	EH_ASSIGN_NARROW(p_a_cfg->timeout_time_ms, p_c_cfg->timeout_time_ms);

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_setup(&cfg));

	return ESP_OK;
}

esp_err_t req_wifi_sta_itwt_teardown(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiStaItwtTeardown *req_payload = req->req_wifi_sta_itwt_teardown;
	RpcRespWifiStaItwtTeardown *resp_payload = resp->resp_wifi_sta_itwt_teardown;

	int flow_id = req_payload->flow_id;

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_teardown(flow_id));

	return ESP_OK;
}

esp_err_t req_wifi_sta_itwt_suspend(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiStaItwtSuspend *req_payload = req->req_wifi_sta_itwt_suspend;
	RpcRespWifiStaItwtSuspend *resp_payload = resp->resp_wifi_sta_itwt_suspend;

	int flow_id = req_payload->flow_id;
	int suspend_time_ms = req_payload->suspend_time_ms;

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_suspend(flow_id, suspend_time_ms));

	return ESP_OK;
}

esp_err_t req_wifi_sta_itwt_get_flow_id_status(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStaItwtGetFlowIdStatus *resp_payload = resp->resp_wifi_sta_itwt_get_flow_id_status;

	int flow_id_bitmap = 0;

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_get_flow_id_status(&flow_id_bitmap));

	resp_payload->flow_id_bitmap = flow_id_bitmap;

	return ESP_OK;
}

esp_err_t req_wifi_sta_itwt_send_probe_req(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiStaItwtSendProbeReq *req_payload = req->req_wifi_sta_itwt_send_probe_req;
	RpcRespWifiStaItwtSendProbeReq *resp_payload = resp->resp_wifi_sta_itwt_send_probe_req;

	int timeout_ms = req_payload->timeout_ms;

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_send_probe_req(timeout_ms));

	return ESP_OK;
}

esp_err_t req_wifi_sta_itwt_set_target_wake_time_offset(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiStaItwtSetTargetWakeTimeOffset *req_payload = req->req_wifi_sta_itwt_set_target_wake_time_offset;
	RpcRespWifiStaItwtSetTargetWakeTimeOffset *resp_payload = resp->resp_wifi_sta_itwt_set_target_wake_time_offset;

	int offset_us = req_payload->offset_us;

	RPC_RET_FAIL_IF(esp_wifi_sta_itwt_set_target_wake_time_offset(offset_us));

	return ESP_OK;
}

#endif
#endif
#endif
