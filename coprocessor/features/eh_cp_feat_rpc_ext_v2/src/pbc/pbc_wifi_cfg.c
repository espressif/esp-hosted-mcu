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

#define EH_CP_DECODE_WIFI_RESERVED_FIELD 1

esp_err_t req_wifi_init(Rpc *req, Rpc *resp, void *priv_data)
{
	wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
	wifi_init_config_t host = cfg;
	WifiInitConfig *c;

	RPC_TEMPLATE(RpcRespWifiInit, resp_wifi_init,
			RpcReqWifiInit, req_wifi_init,
			rpc__resp__wifi_init__init);

	RPC_RET_FAIL_IF(!req_payload->cfg);
	c = req_payload->cfg;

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

	RPC_RET_FAIL_IF(esp_wifi_init(eh_cp_wifi_init_cfg_merge(&cfg, &host, c->ext_present_bitmask)));
	return ESP_OK;
}

esp_err_t req_wifi_deinit(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespWifiDeinit, resp_wifi_deinit,
			RpcReqWifiDeinit, req_wifi_deinit,
			rpc__resp__wifi_deinit__init);

#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	eh_cp_feat_wifi_ext_ent_clear_ca_cert();
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();
#endif
	RPC_RET_FAIL_IF(esp_wifi_deinit());

	return ESP_OK;
}

esp_err_t req_wifi_set_config(Rpc *req, Rpc *resp, void *priv_data)
{
	wifi_config_t cfg = {0};

	RPC_TEMPLATE(RpcRespWifiSetConfig, resp_wifi_set_config,
			RpcReqWifiSetConfig, req_wifi_set_config,
			rpc__resp__wifi_set_config__init);

	RPC_RET_FAIL_IF((req_payload->iface != WIFI_IF_STA) &&
			(req_payload->iface != WIFI_IF_AP));

	RPC_RET_FAIL_IF(!req_payload->cfg);

	if (req_payload->iface == WIFI_IF_STA) {

		wifi_sta_config_t * p_a_sta = &(cfg.sta);
		WifiStaConfig * p_c_sta = req_payload->cfg->sta;
		RPC_RET_FAIL_IF(!req_payload->cfg->sta);
		RPC_REQ_COPY_STR(p_a_sta->ssid, p_c_sta->ssid, SSID_LENGTH);
		/* password[64] follows ssid[32], which is unterminated when full. */
		size_t sta_slen = strnlen((char *)p_a_sta->ssid, sizeof(p_a_sta->ssid));
		if (sta_slen)
			ESP_LOGI(TAG, "STA set config: SSID:%.*s", (int)sta_slen, p_a_sta->ssid);
		RPC_REQ_COPY_STR(p_a_sta->password, p_c_sta->password, PASSWORD_LENGTH);
		if (strnlen((char *)p_a_sta->password, sizeof(p_a_sta->password)))
			ESP_LOGD(TAG, "STA: password:xxxxxxxx");
		p_a_sta->scan_method = p_c_sta->scan_method;
		p_a_sta->bssid_set = p_c_sta->bssid_set;

		if (p_a_sta->bssid_set)
			RPC_REQ_COPY_BYTES(p_a_sta->bssid, p_c_sta->bssid, BSSID_BYTES_SIZE);

		EH_ASSIGN_NARROW(p_a_sta->channel, p_c_sta->channel);
		EH_ASSIGN_NARROW(p_a_sta->listen_interval, p_c_sta->listen_interval);
		p_a_sta->sort_method = p_c_sta->sort_method;
		if (p_c_sta->threshold) {
			EH_ASSIGN_NARROW(p_a_sta->threshold.rssi, p_c_sta->threshold->rssi);
			p_a_sta->threshold.authmode = p_c_sta->threshold->authmode;
#if EH_CP_WIFI_GOT_RSSI_5G_ADJ
			EH_ASSIGN_NARROW(p_a_sta->threshold.rssi_5g_adjustment, p_c_sta->threshold->rssi_5g_adjustment);
#endif
		}
		//p_a_sta->ssid_hidden = p_c_sta->ssid_hidden;
		//p_a_sta->max_connections = p_c_sta->max_connections;
		if (p_c_sta->pmf_cfg) {
			p_a_sta->pmf_cfg.capable = p_c_sta->pmf_cfg->capable;
			p_a_sta->pmf_cfg.required = p_c_sta->pmf_cfg->required;
		}
		eh_cp_wifi_sta_cfg_apply_bitmask(p_a_sta, p_c_sta->bitmask);

		p_a_sta->sae_pwe_h2e = p_c_sta->sae_pwe_h2e;
		p_a_sta->sae_pk_mode = p_c_sta->sae_pk_mode;
		EH_ASSIGN_NARROW(p_a_sta->failure_retry_cnt, p_c_sta->failure_retry_cnt);

		eh_cp_wifi_sta_cfg_apply_he_bitmask(p_a_sta, p_c_sta->he_bitmask);

		RPC_REQ_COPY_STR(p_a_sta->sae_h2e_identifier, p_c_sta->sae_h2e_identifier, SAE_H2E_IDENTIFIER_LEN);
		RPC_RET_FAIL_IF(eh_cp_feat_wifi_set_sta_config(req_payload->iface, &cfg));
	} else if (req_payload->iface == WIFI_IF_AP) {
		wifi_ap_config_t * p_a_ap = &(cfg.ap);
		WifiApConfig * p_c_ap = req_payload->cfg->ap;
		RPC_RET_FAIL_IF(!req_payload->cfg->ap);
		/* esp_wifi_types.h says SSID should be NULL terminated if ssid_len is 0 */
		RPC_REQ_COPY_STR(p_a_ap->ssid, p_c_ap->ssid, SSID_LENGTH);
		EH_ASSIGN_NARROW(p_a_ap->ssid_len, p_c_ap->ssid_len);
		RPC_REQ_COPY_STR(p_a_ap->password, p_c_ap->password, PASSWORD_LENGTH);
		EH_ASSIGN_NARROW(p_a_ap->channel, p_c_ap->channel);
		p_a_ap->authmode = p_c_ap->authmode;
		EH_ASSIGN_NARROW(p_a_ap->ssid_hidden, p_c_ap->ssid_hidden);
		EH_ASSIGN_NARROW(p_a_ap->max_connection, p_c_ap->max_connection);
		EH_ASSIGN_NARROW(p_a_ap->beacon_interval, p_c_ap->beacon_interval);
		EH_ASSIGN_NARROW(p_a_ap->csa_count, p_c_ap->csa_count);
		EH_ASSIGN_NARROW(p_a_ap->dtim_period, p_c_ap->dtim_period);
		p_a_ap->pairwise_cipher = p_c_ap->pairwise_cipher;
		p_a_ap->ftm_responder = p_c_ap->ftm_responder;
		if (p_c_ap->pmf_cfg) {
			p_a_ap->pmf_cfg.capable = p_c_ap->pmf_cfg->capable;
			p_a_ap->pmf_cfg.required = p_c_ap->pmf_cfg->required;
		}
		p_a_ap->sae_pwe_h2e = p_c_ap->sae_pwe_h2e;
#if EH_CP_WIFI_GOT_AP_TRANSITION_DISABLE
		p_a_ap->transition_disable = p_c_ap->transition_disable;
#endif
#if EH_CP_WIFI_GOT_AP_SAE_EXT
		p_a_ap->sae_ext = (p_c_ap->sae_ext);
#if EH_CP_WIFI_GOT_AP_WPA3_COMPATIBLE_MODE
		p_a_ap->wpa3_compatible_mode = (p_c_ap->wpa3_compatible_mode) & 1u;
#endif
		if (p_c_ap->bss_max_idle_cfg) {
			EH_ASSIGN_NARROW(p_a_ap->bss_max_idle_cfg.period, p_c_ap->bss_max_idle_cfg->period);
			p_a_ap->bss_max_idle_cfg.protected_keep_alive = p_c_ap->bss_max_idle_cfg->protected_keep_alive;
		}
		EH_ASSIGN_NARROW(p_a_ap->gtk_rekey_interval, p_c_ap->gtk_rekey_interval);
#endif

		RPC_RET_FAIL_IF(esp_wifi_set_config(req_payload->iface, &cfg));
	}

	return ESP_OK;
}

#if 0
esp_err_t req_wifi_get_config(Rpc *req, Rpc *resp, void *priv_data)
{
	wifi_interface_t iface;
	wifi_config_t cfg = {0};

	RPC_TEMPLATE(RpcRespWifiGetConfig, resp_wifi_get_config,
			RpcReqWifiGetConfig, req_wifi_get_config,
			rpc__resp__wifi_get_config__init);

	iface = req_payload->iface;
	resp_payload->iface = iface;
	RPC_RET_FAIL_IF(iface > WIFI_IF_AP);
	RPC_RET_FAIL_IF(esp_wifi_get_config(iface, &cfg));

	RPC_ALLOC_ELEMENT(WifiConfig, resp_payload->cfg, wifi_config__init);
	switch (iface) {

	case WIFI_IF_STA: {
		wifi_sta_config_t * p_a_sta = &(cfg.sta);
		resp_payload->cfg->u_case = WIFI_CONFIG__U_STA;

		RPC_ALLOC_ELEMENT(WifiStaConfig, resp_payload->cfg->sta, wifi_sta_config__init);

		WifiStaConfig * p_c_sta = resp_payload->cfg->sta;
		RPC_RESP_COPY_STR(p_c_sta->ssid, p_a_sta->ssid, SSID_LENGTH);
		RPC_RESP_COPY_STR(p_c_sta->password, p_a_sta->password, PASSWORD_LENGTH);
		p_c_sta->scan_method = p_a_sta->scan_method;
		p_c_sta->bssid_set = p_a_sta->bssid_set;
		RPC_RESP_COPY_BYTES(p_c_sta->bssid, p_a_sta->bssid, BSSID_BYTES_SIZE);
		p_c_sta->channel = p_a_sta->channel;
		p_c_sta->listen_interval = p_a_sta->listen_interval;
		p_c_sta->sort_method = p_a_sta->sort_method;
		RPC_ALLOC_ELEMENT(WifiScanThreshold, p_c_sta->threshold, wifi_scan_threshold__init);
		p_c_sta->threshold->rssi = p_a_sta->threshold.rssi;
		p_c_sta->threshold->authmode = p_a_sta->threshold.authmode;
#if EH_CP_WIFI_GOT_RSSI_5G_ADJ
		p_c_sta->threshold->rssi_5g_adjustment = p_a_sta->threshold.rssi_5g_adjustment;
#endif
		RPC_ALLOC_ELEMENT(WifiPmfConfig, p_c_sta->pmf_cfg, wifi_pmf_config__init);
		p_c_sta->pmf_cfg->capable = p_a_sta->pmf_cfg.capable;
		p_c_sta->pmf_cfg->required = p_a_sta->pmf_cfg.required;

		if (p_a_sta->rm_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_rm_enabled, p_c_sta->bitmask);

		if (p_a_sta->btm_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_btm_enabled, p_c_sta->bitmask);

		if (p_a_sta->mbo_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_mbo_enabled, p_c_sta->bitmask);

		if (p_a_sta->ft_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_ft_enabled, p_c_sta->bitmask);

		if (p_a_sta->owe_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_owe_enabled, p_c_sta->bitmask);

		if (p_a_sta->transition_disable)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_transition_disable, p_c_sta->bitmask);
#if EH_CP_WIFI_GOT_WPA3_COMPATIBLE_MODE
		if (p_a_sta->disable_wpa3_compatible_mode)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_1_disable_wpa3_compat, p_c_sta->bitmask);
#endif

#if EH_CP_DECODE_WIFI_RESERVED_FIELD
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
		WIFI_STA_CONFIG_1_SET_RESERVED_VAL(p_a_sta->reserved1, p_c_sta->bitmask);
#else
		WIFI_STA_CONFIG_1_SET_RESERVED_VAL(p_a_sta->reserved, p_c_sta->bitmask);
#endif
#endif

		p_c_sta->sae_pwe_h2e = p_a_sta->sae_pwe_h2e;
		p_c_sta->sae_pk_mode = p_a_sta->sae_pk_mode;
		p_c_sta->failure_retry_cnt = p_a_sta->failure_retry_cnt;

		/* HE field handling */
		if (p_a_sta->he_dcm_set)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_dcm_set_BIT, p_c_sta->he_bitmask);

		/* WIFI_STA_CONFIG_2_he_dcm_max_constellation_tx is two bits wide */
		if (p_a_sta->he_dcm_max_constellation_tx & 0x03) {
			p_c_sta->he_bitmask |= (p_a_sta->he_dcm_max_constellation_tx & 0x03) << WIFI_STA_CONFIG_2_he_dcm_max_constellation_tx_BITS;
		}
		/* WIFI_STA_CONFIG_2_he_dcm_max_constellation_rx is two bits wide */
		if (p_a_sta->he_dcm_max_constellation_rx & 0x03) {
			p_c_sta->he_bitmask |= (p_a_sta->he_dcm_max_constellation_rx & 0x03) << WIFI_STA_CONFIG_2_he_dcm_max_constellation_rx_BITS;
		}

		if (p_a_sta->he_mcs9_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_mcs9_enabled_BIT, p_c_sta->he_bitmask);

		if (p_a_sta->he_su_beamformee_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_su_beamformee_disabled_BIT, p_c_sta->he_bitmask);

		if (p_a_sta->he_trig_su_bmforming_feedback_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_su_bmforming_feedback_disabled_BIT, p_c_sta->he_bitmask);

		if (p_a_sta->he_trig_mu_bmforming_partial_feedback_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_mu_bmforming_partial_feedback_disabled_BIT, p_c_sta->he_bitmask);

		if (p_a_sta->he_trig_cqi_feedback_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_cqi_feedback_disabled_BIT, p_c_sta->he_bitmask);

#if EH_CP_WIFI_GOT_STA_VHT_CFG
		if (p_a_sta->vht_su_beamformee_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_su_beamformee_disabled, p_c_sta->he_bitmask);

		if (p_a_sta->vht_mu_beamformee_disabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_mu_beamformee_disabled, p_c_sta->he_bitmask);

		if (p_a_sta->vht_mcs8_enabled)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_mcs8_enabled, p_c_sta->he_bitmask);
#endif
#if EH_CP_WIFI_GOT_STA_MAX_BW_NEG
		if (p_a_sta->max_bandwidth_negotiation_enabled_2g)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_2g_BIT, p_c_sta->he_bitmask);

		if (p_a_sta->max_bandwidth_negotiation_enabled_5g)
			EH_CP_SET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_5g_BIT, p_c_sta->he_bitmask);
#endif

#if EH_CP_DECODE_WIFI_RESERVED_FIELD
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
		WIFI_STA_CONFIG_2_SET_RESERVED_VAL(p_a_sta->reserved2, p_c_sta->he_bitmask);
#else
		WIFI_STA_CONFIG_2_SET_RESERVED_VAL(p_a_sta->he_reserved, p_c_sta->he_bitmask);
#endif
#endif

		break;
	}
	case WIFI_IF_AP: {
		wifi_ap_config_t * p_a_ap = &(cfg.ap);
		resp_payload->cfg->u_case = WIFI_CONFIG__U_AP;

		RPC_ALLOC_ELEMENT(WifiApConfig, resp_payload->cfg->ap, wifi_ap_config__init);
		WifiApConfig * p_c_ap = resp_payload->cfg->ap;
		RPC_RESP_COPY_STR(p_c_ap->password, p_a_ap->password, PASSWORD_LENGTH);
		p_c_ap->ssid_len = p_a_ap->ssid_len;
		if (p_c_ap->ssid_len)
			RPC_RESP_COPY_STR(p_c_ap->ssid, p_a_ap->ssid, SSID_LENGTH);
		p_c_ap->channel = p_a_ap->channel;
		p_c_ap->authmode = p_a_ap->authmode;
		p_c_ap->ssid_hidden = p_a_ap->ssid_hidden;
		p_c_ap->max_connection = p_a_ap->max_connection;
		p_c_ap->beacon_interval = p_a_ap->beacon_interval;
		p_c_ap->csa_count = p_a_ap->csa_count;
		p_c_ap->dtim_period = p_a_ap->dtim_period;
		p_c_ap->pairwise_cipher = p_a_ap->pairwise_cipher;
		p_c_ap->ftm_responder = p_a_ap->ftm_responder;
		RPC_ALLOC_ELEMENT(WifiPmfConfig, p_c_ap->pmf_cfg, wifi_pmf_config__init);
		p_c_ap->pmf_cfg->capable = p_a_ap->pmf_cfg.capable;
		p_c_ap->pmf_cfg->required = p_a_ap->pmf_cfg.required;
		p_c_ap->sae_pwe_h2e = p_a_ap->sae_pwe_h2e;
#if EH_CP_WIFI_GOT_AP_TRANSITION_DISABLE
		p_c_ap->transition_disable = p_a_ap->transition_disable;
#endif
#if EH_CP_WIFI_GOT_AP_SAE_EXT
		p_c_ap->sae_ext = p_a_ap->sae_ext;
#if EH_CP_WIFI_GOT_AP_WPA3_COMPATIBLE_MODE
		p_c_ap->wpa3_compatible_mode = p_a_ap->wpa3_compatible_mode;
#endif
		RPC_ALLOC_ELEMENT(WifiBssMaxIdleConfig, p_c_ap->bss_max_idle_cfg, wifi_bss_max_idle_config__init);
		p_c_ap->bss_max_idle_cfg->period = p_a_ap->bss_max_idle_cfg.period;
		p_c_ap->bss_max_idle_cfg->protected_keep_alive = p_a_ap->bss_max_idle_cfg.protected_keep_alive;
		p_c_ap->gtk_rekey_interval = p_a_ap->gtk_rekey_interval;
#endif
		break;
	}
	default:
		ESP_LOGE(TAG, "Unsupported WiFi interface[%u]\n", iface);
	} //switch

err:
	return ESP_OK;
}

#endif
esp_err_t req_wifi_get_config(Rpc *req, Rpc *resp, void *priv_data)
{
	wifi_interface_t iface;
	wifi_config_t cfg = {0};

	RPC_TEMPLATE(RpcRespWifiGetConfig, resp_wifi_get_config,
			RpcReqWifiGetConfig, req_wifi_get_config,
			rpc__resp__wifi_get_config__init);

	iface = req_payload->iface;
	resp_payload->iface = iface;
	RPC_RET_FAIL_IF(iface > WIFI_IF_AP);
	RPC_RET_FAIL_IF(esp_wifi_get_config(iface, &cfg));

	RPC_ALLOC_ELEMENT(WifiConfig, resp_payload->cfg, wifi_config__init);
	switch (iface) {

	case WIFI_IF_STA: {
		resp_payload->cfg->u_case = WIFI_CONFIG__U_STA;
		esp_err_t res = copy_wifi_sta_cfg_to_rpc_struct(resp_payload,
				PAYLOAD_TYPE_RPC_RESP_WIFI_GET_CONFIG, &cfg.sta);
		if (res != ESP_OK) {
			ESP_LOGE(TAG, "RPC_RESP: copy_wifi_sta_cfg_to_rpc_struct() FAILED");
			return res;
		}
		break;
	}
	case WIFI_IF_AP: {
		wifi_ap_config_t * p_a_ap = &(cfg.ap);
		resp_payload->cfg->u_case = WIFI_CONFIG__U_AP;

		RPC_ALLOC_ELEMENT(WifiApConfig, resp_payload->cfg->ap, wifi_ap_config__init);
		WifiApConfig * p_c_ap = resp_payload->cfg->ap;
		RPC_RESP_COPY_STR(p_c_ap->password, p_a_ap->password, PASSWORD_LENGTH);
		p_c_ap->ssid_len = p_a_ap->ssid_len;
		if (p_c_ap->ssid_len)
			RPC_RESP_COPY_STR(p_c_ap->ssid, p_a_ap->ssid, SSID_LENGTH);
		p_c_ap->channel = p_a_ap->channel;
		p_c_ap->authmode = p_a_ap->authmode;
		p_c_ap->ssid_hidden = p_a_ap->ssid_hidden;
		p_c_ap->max_connection = p_a_ap->max_connection;
		p_c_ap->beacon_interval = p_a_ap->beacon_interval;
		p_c_ap->csa_count = p_a_ap->csa_count;
		p_c_ap->dtim_period = p_a_ap->dtim_period;
		p_c_ap->pairwise_cipher = p_a_ap->pairwise_cipher;
		p_c_ap->ftm_responder = p_a_ap->ftm_responder;
		RPC_ALLOC_ELEMENT(WifiPmfConfig, p_c_ap->pmf_cfg, wifi_pmf_config__init);
		p_c_ap->pmf_cfg->capable = p_a_ap->pmf_cfg.capable;
		p_c_ap->pmf_cfg->required = p_a_ap->pmf_cfg.required;
		p_c_ap->sae_pwe_h2e = p_a_ap->sae_pwe_h2e;
#if EH_CP_WIFI_GOT_AP_TRANSITION_DISABLE
		p_c_ap->transition_disable = p_a_ap->transition_disable;
#endif
#if EH_CP_WIFI_GOT_AP_SAE_EXT
		p_c_ap->sae_ext = p_a_ap->sae_ext;
#if EH_CP_WIFI_GOT_AP_WPA3_COMPATIBLE_MODE
		p_c_ap->wpa3_compatible_mode = p_a_ap->wpa3_compatible_mode;
#endif
		RPC_ALLOC_ELEMENT(WifiBssMaxIdleConfig, p_c_ap->bss_max_idle_cfg, wifi_bss_max_idle_config__init);
		p_c_ap->bss_max_idle_cfg->period = p_a_ap->bss_max_idle_cfg.period;
		p_c_ap->bss_max_idle_cfg->protected_keep_alive = p_a_ap->bss_max_idle_cfg.protected_keep_alive;
		p_c_ap->gtk_rekey_interval = p_a_ap->gtk_rekey_interval;
#endif
		break;
	}
	default:
		ESP_LOGE(TAG, "Unsupported WiFi interface[%u]\n", iface);
	} //switch

err:
	return ESP_OK;
}

esp_err_t req_wifi_ap_get_sta_list(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespWifiApGetStaList, resp_wifi_ap_get_sta_list,
			RpcReqWifiApGetStaList, req_wifi_ap_get_sta_list,
			rpc__resp__wifi_ap_get_sta_list__init);

	wifi_sta_list_t sta;
	WifiStaList * p_c_sta_list;
	RPC_RET_FAIL_IF(esp_wifi_ap_get_sta_list(&sta));

	RPC_ALLOC_ELEMENT(WifiStaList, resp_payload->sta_list, wifi_sta_list__init);
	p_c_sta_list = resp_payload->sta_list;

	/* wifi_sta_list_t holds at most ESP_WIFI_MAX_CONN_NUM and entries past
	 * num are invalid. Anything else is a broken list, not a short one. */
	if (sta.num < 0 || sta.num > ESP_WIFI_MAX_CONN_NUM) {
		ESP_LOGE(TAG,"esp_wifi_ap_get_sta_list returned num=%d, outside 0..%d",
			sta.num, ESP_WIFI_MAX_CONN_NUM);
		resp_payload->resp = ESP_ERR_INVALID_SIZE;
		goto err;
	}

	if (sta.num) {
		resp_payload->sta_list->sta = (WifiStaInfo**)calloc(sta.num, sizeof(WifiStaInfo *));
		if (!resp_payload->sta_list->sta) {
			ESP_LOGE(TAG,"resp: malloc failed for resp_payload->sta_list->sta");
			resp_payload->resp = RPC_ERR_MEMORY_FAILURE;
			goto err;
		}
		/* Set before filling: the free path walks n_sta, and calloc leaves
		 * unfilled entries NULL, which free_unpacked skips. */
		p_c_sta_list->n_sta = sta.num;
	}

	for (int i = 0; i < sta.num; i++) {
		RPC_ALLOC_ELEMENT(WifiStaInfo, p_c_sta_list->sta[i], wifi_sta_info__init);
		WifiStaInfo * p_c_sta_info = p_c_sta_list->sta[i];

		RPC_RESP_COPY_BYTES(p_c_sta_info->mac, &sta.sta[i].mac[0], sizeof(sta.sta[i].mac));
		p_c_sta_info->rssi = sta.sta[i].rssi;

		p_c_sta_info->bitmask = eh_cp_wifi_sta_info_bitmask(&sta.sta[i]);
	}
	p_c_sta_list->num = sta.num;

err:
	return ESP_OK;
}

/* Function gets/sets scan parameters */
esp_err_t req_wifi_scan_params(Rpc *req, Rpc *resp, void *priv_data)
{
	wifi_scan_default_params_t config = {0};
	const wifi_scan_default_params_t *p_config = NULL;

	RPC_TEMPLATE(RpcRespWifiScanParams, resp_wifi_scan_params,
			RpcReqWifiScanParams, req_wifi_scan_params,
			rpc__resp__wifi_scan_params__init);

	if (req_payload->cmd == RPC_CMD__Set) {
		if (!req_payload->is_config_null && req_payload->config) {
			/* scan_time and its nested active are optional nested messages. */
			RPC_RET_FAIL_IF(!req_payload->config->scan_time ||
					!req_payload->config->scan_time->active);
			config.scan_time.passive = req_payload->config->scan_time->passive;
			config.scan_time.active.min = req_payload->config->scan_time->active->min;
			config.scan_time.active.max = req_payload->config->scan_time->active->max;
			EH_ASSIGN_NARROW(config.home_chan_dwell_time, req_payload->config->home_chan_dwell_time);
#if EH_CP_WIFI_GOT_SCAN_MAX_OFFCHAN
			EH_ASSIGN_NARROW(config.max_offchan_duration_ms, req_payload->config->max_offchan_duration_ms);
#endif
			ESP_LOGI(TAG, "rpc_wifi_scan_params_set: passive [%" PRIu32 "], active_min [%" PRIu32 "], active_max [%" PRIu32 "], home_chan_dwell_time [%" PRIu8 "]",
				config.scan_time.passive, config.scan_time.active.min, config.scan_time.active.max, config.home_chan_dwell_time);
			p_config = &config;
		} else {
			ESP_LOGE(TAG, "rpc_wifi_scan_params_set: config is null");
		}
		RPC_RET_FAIL_IF(esp_wifi_set_scan_parameters(p_config));
	} else if (req_payload->cmd == RPC_CMD__Get) {

		RPC_RET_FAIL_IF(esp_wifi_get_scan_parameters(&config));

		RPC_ALLOC_ELEMENT(WifiScanDefaultParams, resp_payload->config, wifi_scan_default_params__init);
		RPC_ALLOC_ELEMENT(WifiScanTime, resp_payload->config->scan_time, wifi_scan_time__init);
		RPC_ALLOC_ELEMENT(WifiActiveScanTime, resp_payload->config->scan_time->active, wifi_active_scan_time__init);

		resp_payload->config->scan_time->passive = config.scan_time.passive;
		resp_payload->config->scan_time->active->min = config.scan_time.active.min;
		resp_payload->config->scan_time->active->max = config.scan_time.active.max;
		resp_payload->config->home_chan_dwell_time = config.home_chan_dwell_time;
#if EH_CP_WIFI_GOT_SCAN_MAX_OFFCHAN
		resp_payload->config->max_offchan_duration_ms = config.max_offchan_duration_ms;
#endif

		ESP_LOGI(TAG, "rpc_wifi_scan_params_get: passive [%" PRIu32 "], active_min [%" PRIu32 "], active_max [%" PRIu32 "], home_chan_dwell_time [%" PRIu8 "]",
			config.scan_time.passive, config.scan_time.active.min, config.scan_time.active.max, config.home_chan_dwell_time);
	} else {
		RPC_RET_FAIL_IF(ESP_ERR_INVALID_ARG);
	}

err:
	return ESP_OK;
}

#endif
#endif
