/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#include "esp_eap_client.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#include "esp_wifi_he.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
#include "esp_dpp.h"
#endif

#define RESP_FAIL 1 /* resp of the protobuf-c RPC_RET_FAIL_IF(cond) */

#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#if EH_CP_WIFI_HE_GT_IDF_5_3
esp_err_t eh_cp_npb_req_wifi_sta_twt_config(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_WifiStaTwtConfig *in = &req->req_wifi_sta_twt_config;
	wifi_twt_config_t cfg = {0};

	if (!in->has_config) {
		resp->resp_wifi_sta_twt_config.resp = RESP_FAIL;
		return ESP_OK;
	}
	cfg.post_wakeup_event = in->config.post_wakeup_event;
#if EH_CP_WIFI_GOT_TWT_KEEP_ALIVE
	cfg.twt_enable_keep_alive = in->config.twt_enable_keep_alive;
#endif
	resp->resp_wifi_sta_twt_config.resp = esp_wifi_sta_twt_config(&cfg);
	return ESP_OK;
}

#endif
esp_err_t eh_cp_npb_req_wifi_sta_itwt_setup(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_WifiStaItwtSetup *in = &req->req_wifi_sta_itwt_setup;
	const npb_wifi_itwt_setup_config *c = &in->setup_config;
	wifi_twt_setup_config_t cfg = {0};

	if (!in->has_setup_config) {
		resp->resp_wifi_sta_itwt_setup.resp = RESP_FAIL;
		return ESP_OK;
	}
	cfg.setup_cmd = c->setup_cmd;
	eh_cp_wifi_itwt_cfg_apply_bitmask_1(&cfg, c->bitmask_1);
	EH_ASSIGN_NARROW(cfg.min_wake_dura, c->min_wake_dura);
	EH_ASSIGN_NARROW(cfg.wake_invl_mant, c->wake_invl_mant);
	EH_ASSIGN_NARROW(cfg.twt_id, c->twt_id);
	EH_ASSIGN_NARROW(cfg.timeout_time_ms, c->timeout_time_ms);
	resp->resp_wifi_sta_itwt_setup.resp = esp_wifi_sta_itwt_setup(&cfg);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_itwt_teardown(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_sta_itwt_teardown.resp =
		esp_wifi_sta_itwt_teardown(req->req_wifi_sta_itwt_teardown.flow_id);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_itwt_suspend(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiStaItwtSuspend *in = &req->req_wifi_sta_itwt_suspend;

	resp->resp_wifi_sta_itwt_suspend.resp = esp_wifi_sta_itwt_suspend(in->flow_id, in->suspend_time_ms);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_itwt_get_flow_id_status(npb_Rpc *req, npb_Rpc *resp)
{
	int bitmap = 0;

	resp->resp_wifi_sta_itwt_get_flow_id_status.resp = esp_wifi_sta_itwt_get_flow_id_status(&bitmap);
	if (!resp->resp_wifi_sta_itwt_get_flow_id_status.resp) {
		resp->resp_wifi_sta_itwt_get_flow_id_status.flow_id_bitmap = bitmap;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_itwt_send_probe_req(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_sta_itwt_send_probe_req.resp =
		esp_wifi_sta_itwt_send_probe_req(req->req_wifi_sta_itwt_send_probe_req.timeout_ms);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_itwt_set_target_wake_time_offset(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_sta_itwt_set_target_wake_time_offset.resp =
		esp_wifi_sta_itwt_set_target_wake_time_offset(
			req->req_wifi_sta_itwt_set_target_wake_time_offset.offset_us);
	return ESP_OK;
}

#endif
