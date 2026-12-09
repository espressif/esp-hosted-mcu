/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_wifi.h"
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

#define RESP_FAIL         1   /* resp of the protobuf-c RPC_RET_FAIL_IF(cond) */

#define RESP_ERR_NO_MEM   -2  /* RPC_ERR_MEMORY_FAILURE on the protobuf-c path */

static const char *TAG = "ehcp_npb_wifi_cfg";

/* Same length rule as the protobuf-c path: NUL included when it fits. */
static pb_size_t str_size(const uint8_t *s, size_t max)
{
	size_t n = strnlen((const char *)s, max);

	return (pb_size_t)(n < max ? n + 1 : max);
}

/* Copies at most dst_size bytes of a request bytes field. */
static void req_copy(void *dst, size_t dst_size, const pb_byte_t *src, pb_size_t size)
{
	memcpy(dst, src, size < dst_size ? size : dst_size);
}

void eh_cp_npb_fill_sta_cfg(npb_wifi_sta_config *c, const wifi_sta_config_t *a, bool with_reserved)
{
	c->ssid.size = str_size(a->ssid, sizeof(a->ssid));
	memcpy(c->ssid.bytes, a->ssid, c->ssid.size);
	c->password.size = str_size(a->password, sizeof(a->password));
	memcpy(c->password.bytes, a->password, c->password.size);
	c->bssid.size = sizeof(a->bssid);
	memcpy(c->bssid.bytes, a->bssid, sizeof(a->bssid));
	c->scan_method = a->scan_method;
	c->bssid_set = a->bssid_set;
	c->channel = a->channel;
	c->listen_interval = a->listen_interval;
	c->sort_method = a->sort_method;
	c->has_threshold = true;
	c->threshold.rssi = a->threshold.rssi;
	c->threshold.authmode = a->threshold.authmode;
#if EH_CP_WIFI_GOT_RSSI_5G_ADJ
	c->threshold.rssi_5g_adjustment = a->threshold.rssi_5g_adjustment;
#endif
	c->has_pmf_cfg = true;
	c->pmf_cfg.capable = a->pmf_cfg.capable;
	c->pmf_cfg.required = a->pmf_cfg.required;
	c->bitmask = eh_cp_wifi_sta_cfg_bitmask(a, with_reserved);
	c->sae_pwe_h2e = a->sae_pwe_h2e;
	c->sae_pk_mode = a->sae_pk_mode;
	c->failure_retry_cnt = a->failure_retry_cnt;
	c->he_bitmask = eh_cp_wifi_sta_cfg_he_bitmask(a, with_reserved);
}

esp_err_t eh_cp_npb_req_wifi_init(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiInit *in = &req->req_wifi_init;
	const npb_wifi_init_config *c = &in->cfg;
	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
	wifi_init_config_t host = cfg;

	if (!in->has_cfg) {
		resp->resp_wifi_init.resp = RESP_FAIL;
		eh_cp_feat_wifi_reports_flush();
		return ESP_OK;
	}
	host.static_rx_buf_num       = c->static_rx_buf_num;
	host.dynamic_rx_buf_num      = c->dynamic_rx_buf_num;
	host.tx_buf_type             = c->tx_buf_type;
	host.static_tx_buf_num       = c->static_tx_buf_num;
	host.dynamic_tx_buf_num      = c->dynamic_tx_buf_num;
	host.rx_mgmt_buf_type        = c->rx_mgmt_buf_type;
	host.rx_mgmt_buf_num         = c->rx_mgmt_buf_num;
	host.cache_tx_buf_num        = c->cache_tx_buf_num;
	host.csi_enable              = c->csi_enable;
	host.ampdu_rx_enable         = c->ampdu_rx_enable;
	host.ampdu_tx_enable         = c->ampdu_tx_enable;
	host.amsdu_tx_enable         = c->amsdu_tx_enable;
	host.nvs_enable              = c->nvs_enable;
	host.nano_enable             = c->nano_enable;
	host.rx_ba_win               = c->rx_ba_win;
	host.wifi_task_core_id       = c->wifi_task_core_id;
	host.beacon_max_len          = c->beacon_max_len;
	host.mgmt_sbuf_num           = c->mgmt_sbuf_num;
	host.feature_caps            = c->feature_caps;
	host.sta_disconnected_pm     = c->sta_disconnected_pm;
	host.espnow_max_encrypt_num  = c->espnow_max_encrypt_num;
	host.tx_hetb_queue_num       = c->tx_hetb_queue_num;
	host.dump_hesigb_enable      = c->dump_hesigb_enable;
#ifdef WIFI_PRIVACY_ENHANCEMENTS_ENABLED
	host.privacy_enhancements    = c->privacy_enhancements;
#endif
#ifdef WIFI_RMAC_AUTO_RESET_INTERVAL
	host.rmac_auto_reset_int     = c->rmac_auto_reset_int;
#endif
#ifdef WIFI_TASK_STACK_SIZE
	host.wifi_task_stack_size    = c->wifi_task_stack_size;
#endif
	host.magic                   = c->magic;

	resp->resp_wifi_init.resp = esp_wifi_init(eh_cp_wifi_init_cfg_merge(&cfg, &host, c->ext_present_bitmask));
	/* A re-init stops the CP's own station: that stop reaches the host first. */
	eh_cp_feat_wifi_reports_flush();
	return ESP_OK;
}

static int set_sta_config(int32_t iface, const npb_wifi_config *in)
{
	const npb_wifi_sta_config *c = &in->u.sta;
	wifi_config_t cfg = {0};
	wifi_sta_config_t *a = &cfg.sta;
	size_t n;

	if (in->which_u != npb_wifi_config_sta_tag) {
		return RESP_FAIL;
	}
	req_copy(a->ssid, sizeof(a->ssid), c->ssid.bytes, c->ssid.size);
	n = strnlen((char *)a->ssid, sizeof(a->ssid));
	if (n) {
		ESP_LOGI(TAG, "STA set config: SSID:%.*s", (int)n, a->ssid);
	}
	req_copy(a->password, sizeof(a->password), c->password.bytes, c->password.size);
	a->scan_method = c->scan_method;
	a->bssid_set = c->bssid_set;
	if (a->bssid_set) {
		req_copy(a->bssid, sizeof(a->bssid), c->bssid.bytes, c->bssid.size);
	}
	EH_ASSIGN_NARROW(a->channel, c->channel);
	EH_ASSIGN_NARROW(a->listen_interval, c->listen_interval);
	a->sort_method = c->sort_method;
	if (c->has_threshold) {
		EH_ASSIGN_NARROW(a->threshold.rssi, c->threshold.rssi);
		a->threshold.authmode = c->threshold.authmode;
#if EH_CP_WIFI_GOT_RSSI_5G_ADJ
		EH_ASSIGN_NARROW(a->threshold.rssi_5g_adjustment, c->threshold.rssi_5g_adjustment);
#endif
	}
	if (c->has_pmf_cfg) {
		a->pmf_cfg.capable = c->pmf_cfg.capable;
		a->pmf_cfg.required = c->pmf_cfg.required;
	}
	eh_cp_wifi_sta_cfg_apply_bitmask(a, c->bitmask);
	a->sae_pwe_h2e = c->sae_pwe_h2e;
	a->sae_pk_mode = c->sae_pk_mode;
	EH_ASSIGN_NARROW(a->failure_retry_cnt, c->failure_retry_cnt);
	eh_cp_wifi_sta_cfg_apply_he_bitmask(a, c->he_bitmask);
	req_copy(a->sae_h2e_identifier, sizeof(a->sae_h2e_identifier),
	         c->sae_h2e_identifier.bytes, c->sae_h2e_identifier.size);
	return eh_cp_feat_wifi_set_sta_config(iface, &cfg);
}

static int set_ap_config(int32_t iface, const npb_wifi_config *in)
{
	const npb_wifi_ap_config *c = &in->u.ap;
	wifi_config_t cfg = {0};
	wifi_ap_config_t *a = &cfg.ap;

	if (in->which_u != npb_wifi_config_ap_tag) {
		return RESP_FAIL;
	}
	req_copy(a->ssid, sizeof(a->ssid), c->ssid.bytes, c->ssid.size);
	EH_ASSIGN_NARROW(a->ssid_len, c->ssid_len);
	req_copy(a->password, sizeof(a->password), c->password.bytes, c->password.size);
	EH_ASSIGN_NARROW(a->channel, c->channel);
	a->authmode = c->authmode;
	EH_ASSIGN_NARROW(a->ssid_hidden, c->ssid_hidden);
	EH_ASSIGN_NARROW(a->max_connection, c->max_connection);
	EH_ASSIGN_NARROW(a->beacon_interval, c->beacon_interval);
	EH_ASSIGN_NARROW(a->csa_count, c->csa_count);
	EH_ASSIGN_NARROW(a->dtim_period, c->dtim_period);
	a->pairwise_cipher = c->pairwise_cipher;
	a->ftm_responder = c->ftm_responder;
	if (c->has_pmf_cfg) {
		a->pmf_cfg.capable = c->pmf_cfg.capable;
		a->pmf_cfg.required = c->pmf_cfg.required;
	}
	a->sae_pwe_h2e = c->sae_pwe_h2e;
#if EH_CP_WIFI_GOT_AP_TRANSITION_DISABLE
	a->transition_disable = c->transition_disable;
#endif
#if EH_CP_WIFI_GOT_AP_SAE_EXT
	a->sae_ext = c->sae_ext;
#if EH_CP_WIFI_GOT_AP_WPA3_COMPATIBLE_MODE
	a->wpa3_compatible_mode = c->wpa3_compatible_mode & 1u;
#endif
	if (c->has_bss_max_idle_cfg) {
		EH_ASSIGN_NARROW(a->bss_max_idle_cfg.period, c->bss_max_idle_cfg.period);
		a->bss_max_idle_cfg.protected_keep_alive = c->bss_max_idle_cfg.protected_keep_alive;
	}
	EH_ASSIGN_NARROW(a->gtk_rekey_interval, c->gtk_rekey_interval);
#endif
	return esp_wifi_set_config(iface, &cfg);
}

esp_err_t eh_cp_npb_req_wifi_set_config(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetConfig *in = &req->req_wifi_set_config;
	int32_t *out = &resp->resp_wifi_set_config.resp;

	if ((in->iface != WIFI_IF_STA && in->iface != WIFI_IF_AP) || !in->has_cfg) {
		*out = RESP_FAIL;
	} else if (in->iface == WIFI_IF_STA) {
		*out = set_sta_config(in->iface, &in->cfg);
	} else {
		*out = set_ap_config(in->iface, &in->cfg);
	}
	return ESP_OK;
}

static void fill_ap_cfg(npb_wifi_ap_config *c, const wifi_ap_config_t *a)
{
	c->password.size = str_size(a->password, sizeof(a->password));
	memcpy(c->password.bytes, a->password, c->password.size);
	c->ssid_len = a->ssid_len;
	if (c->ssid_len) {
		c->ssid.size = str_size(a->ssid, sizeof(a->ssid));
		memcpy(c->ssid.bytes, a->ssid, c->ssid.size);
	}
	c->channel = a->channel;
	c->authmode = a->authmode;
	c->ssid_hidden = a->ssid_hidden;
	c->max_connection = a->max_connection;
	c->beacon_interval = a->beacon_interval;
	c->csa_count = a->csa_count;
	c->dtim_period = a->dtim_period;
	c->pairwise_cipher = a->pairwise_cipher;
	c->ftm_responder = a->ftm_responder;
	c->has_pmf_cfg = true;
	c->pmf_cfg.capable = a->pmf_cfg.capable;
	c->pmf_cfg.required = a->pmf_cfg.required;
	c->sae_pwe_h2e = a->sae_pwe_h2e;
#if EH_CP_WIFI_GOT_AP_TRANSITION_DISABLE
	c->transition_disable = a->transition_disable;
#endif
#if EH_CP_WIFI_GOT_AP_SAE_EXT
	c->sae_ext = a->sae_ext;
#if EH_CP_WIFI_GOT_AP_WPA3_COMPATIBLE_MODE
	c->wpa3_compatible_mode = a->wpa3_compatible_mode;
#endif
	c->has_bss_max_idle_cfg = true;
	c->bss_max_idle_cfg.period = a->bss_max_idle_cfg.period;
	c->bss_max_idle_cfg.protected_keep_alive = a->bss_max_idle_cfg.protected_keep_alive;
	c->gtk_rekey_interval = a->gtk_rekey_interval;
#endif
}

esp_err_t eh_cp_npb_req_wifi_get_config(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetConfig *out = &resp->resp_wifi_get_config;
	wifi_config_t cfg = {0};

	out->iface = req->req_wifi_get_config.iface;
	if (out->iface < 0 || out->iface > WIFI_IF_AP) {
		out->resp = RESP_FAIL;
		return ESP_OK;
	}
	out->resp = esp_wifi_get_config(out->iface, &cfg);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_cfg = true;
	if (out->iface == WIFI_IF_STA) {
		out->cfg.which_u = npb_wifi_config_sta_tag;
		eh_cp_npb_fill_sta_cfg(&out->cfg.u.sta, &cfg.sta, true);
	} else {
		out->cfg.which_u = npb_wifi_config_ap_tag;
		fill_ap_cfg(&out->cfg.u.ap, &cfg.ap);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_scan_params(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiScanParams *in = &req->req_wifi_scan_params;
	npb_Rpc_Resp_WifiScanParams *out = &resp->resp_wifi_scan_params;
	wifi_scan_default_params_t config = {0};
	const wifi_scan_default_params_t *p_config = NULL;

	if (in->cmd == npb_RpcCmd_Set) {
		if (!in->is_config_null && in->has_config) {
			const npb_wifi_scan_default_params *c = &in->config;

			if (!c->has_scan_time || !c->scan_time.has_active) {
				out->resp = RESP_FAIL;
				return ESP_OK;
			}
			config.scan_time.passive = c->scan_time.passive;
			config.scan_time.active.min = c->scan_time.active.min;
			config.scan_time.active.max = c->scan_time.active.max;
			EH_ASSIGN_NARROW(config.home_chan_dwell_time, c->home_chan_dwell_time);
#if EH_CP_WIFI_GOT_SCAN_MAX_OFFCHAN
			EH_ASSIGN_NARROW(config.max_offchan_duration_ms, c->max_offchan_duration_ms);
#endif
			ESP_LOGI(TAG, "scan_params set: passive [%" PRIu32 "], active_min [%" PRIu32 "], active_max [%" PRIu32 "], home_chan_dwell_time [%" PRIu8 "]",
				config.scan_time.passive, config.scan_time.active.min, config.scan_time.active.max,
				config.home_chan_dwell_time);
			p_config = &config;
		} else {
			ESP_LOGE(TAG, "scan_params set: config is null");
		}
		out->resp = esp_wifi_set_scan_parameters(p_config);
	} else if (in->cmd == npb_RpcCmd_Get) {
		out->resp = esp_wifi_get_scan_parameters(&config);
		if (out->resp) {
			return ESP_OK;
		}
		out->has_config = true;
		out->config.has_scan_time = true;
		out->config.scan_time.passive = config.scan_time.passive;
		out->config.scan_time.has_active = true;
		out->config.scan_time.active.min = config.scan_time.active.min;
		out->config.scan_time.active.max = config.scan_time.active.max;
		out->config.home_chan_dwell_time = config.home_chan_dwell_time;
#if EH_CP_WIFI_GOT_SCAN_MAX_OFFCHAN
		out->config.max_offchan_duration_ms = config.max_offchan_duration_ms;
#endif
		ESP_LOGI(TAG, "scan_params get: passive [%" PRIu32 "], active_min [%" PRIu32 "], active_max [%" PRIu32 "], home_chan_dwell_time [%" PRIu8 "]",
			config.scan_time.passive, config.scan_time.active.min, config.scan_time.active.max,
			config.home_chan_dwell_time);
	} else {
		out->resp = ESP_ERR_INVALID_ARG;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_ap_get_sta_list(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiApGetStaList *out = &resp->resp_wifi_ap_get_sta_list;
	npb_wifi_sta_list *l = &out->sta_list;
	wifi_sta_list_t sta;

	out->resp = esp_wifi_ap_get_sta_list(&sta);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_sta_list = true;
	/* entries past num are invalid; outside 0..max is a broken list */
	if (sta.num < 0 || sta.num > ESP_WIFI_MAX_CONN_NUM) {
		ESP_LOGE(TAG, "esp_wifi_ap_get_sta_list returned num=%d, outside 0..%d",
			sta.num, ESP_WIFI_MAX_CONN_NUM);
		out->resp = ESP_ERR_INVALID_SIZE;
		return ESP_OK;
	}
	if (sta.num) {
		/* FT_POINTER field: pb_release() frees it with the response. */
		l->sta = calloc(sta.num, sizeof(*l->sta));
		if (!l->sta) {
			out->resp = RESP_ERR_NO_MEM;
			return ESP_OK;
		}
		l->sta_count = (pb_size_t)sta.num;
	}
	for (int i = 0; i < sta.num; i++) {
		l->sta[i].mac.size = sizeof(sta.sta[i].mac);
		memcpy(l->sta[i].mac.bytes, sta.sta[i].mac, sizeof(sta.sta[i].mac));
		l->sta[i].rssi = sta.sta[i].rssi;
		l->sta[i].bitmask = eh_cp_wifi_sta_info_bitmask(&sta.sta[i]);
	}
	l->num = sta.num;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_deinit(npb_Rpc *req, npb_Rpc *resp)
{
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	eh_cp_feat_wifi_ext_ent_clear_ca_cert();
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();
#endif
	resp->resp_wifi_deinit.resp = esp_wifi_deinit();
	return ESP_OK;
}
