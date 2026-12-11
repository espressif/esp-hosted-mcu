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

/* Function returns mac address of station/softap */
esp_err_t req_wifi_get_mac(Rpc *req,
		Rpc *resp, void *priv_data)
{
	uint8_t mac[BSSID_BYTES_SIZE] = {0};

	RpcReqGetMacAddress *req_payload = req->req_get_mac_address;
	RpcRespGetMacAddress *resp_payload = resp->resp_get_mac_address;

	RPC_RET_FAIL_IF(esp_wifi_get_mac(req_payload->mode, mac));

	ESP_LOGI(TAG,"mac [" MACSTR "]", MAC2STR(mac));

	RPC_RESP_COPY_BYTES_SRC_UNCHECKED(resp_payload->mac, mac, BSSID_BYTES_SIZE);

	ESP_LOGD(TAG, "resp mac [" MACSTR "]", MAC2STR(resp_payload->mac.data));

	return ESP_OK;
}

/* Function returns wifi mode */
esp_err_t req_wifi_get_mode(Rpc *req,
		Rpc *resp, void *priv_data)
{
	wifi_mode_t mode = 0;

	RpcRespGetMode *resp_payload = resp->resp_get_wifi_mode;

	RPC_RET_FAIL_IF(esp_wifi_get_mode(&mode));

	resp_payload->mode = mode;

	return ESP_OK;
}

/* Function sets wifi mode */
esp_err_t req_wifi_set_mode(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RpcReqSetMode *req_payload = req->req_set_wifi_mode;
	RpcRespSetMode *resp_payload = resp->resp_set_wifi_mode;

	resp_payload->resp = eh_cp_wifi_set_mode_check(req_payload->mode);
	if (resp_payload->resp) {
		return ESP_OK;
	}

	RPC_RET_FAIL_IF(esp_wifi_set_mode(req_payload->mode));

	return ESP_OK;
}

/* Function sets MAC address for station/softap */
esp_err_t req_wifi_set_mac(Rpc *req,
		Rpc *resp, void *priv_data)

{
	RpcReqSetMacAddress *req_payload = req->req_set_mac_address;
	RpcRespSetMacAddress *resp_payload = resp->resp_set_mac_address;

	if (!req_payload->mac.data || (req_payload->mac.len != BSSID_BYTES_SIZE)) {
		ESP_LOGE(TAG, "Invalid MAC address data or len: %d", req_payload->mac.len);
		resp_payload->resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}

	RPC_RET_FAIL_IF(esp_wifi_set_mac(req_payload->mode, req_payload->mac.data));

	return ESP_OK;
}

/* Function sets power save mode */
esp_err_t req_wifi_set_ps(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RpcReqSetPs *req_payload = req->req_wifi_set_ps;
	RpcRespSetPs *resp_payload = resp->resp_wifi_set_ps;

	RPC_RET_FAIL_IF(esp_wifi_set_ps(req_payload->type));

	return ESP_OK;
}

/* Function returns current power save mode */
esp_err_t req_wifi_get_ps(Rpc *req,
		Rpc *resp, void *priv_data)
{
	wifi_ps_type_t ps_type = 0;

	RpcRespGetPs *resp_payload = resp->resp_wifi_get_ps;
	RPC_RET_FAIL_IF(esp_wifi_get_ps(&ps_type));
	resp_payload->type = ps_type;
	return ESP_OK;
}

esp_err_t req_wifi_start(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStart *resp_payload = resp->resp_wifi_start;

	RPC_RET_FAIL_IF(eh_cp_feat_wifi_request_start());
	return ESP_OK;
}

esp_err_t req_wifi_stop(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStop *resp_payload = resp->resp_wifi_stop;

	RPC_RET_FAIL_IF(esp_wifi_stop());
	return ESP_OK;
}

esp_err_t req_wifi_connect(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiConnect *resp_payload = resp->resp_wifi_connect;

	resp_payload->resp = eh_cp_feat_wifi_request_connect();
	return ESP_OK;
}

esp_err_t req_wifi_disconnect(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiDisconnect *resp_payload = resp->resp_wifi_disconnect;

	RPC_RET_FAIL_IF(eh_cp_feat_wifi_request_disconnect());

	return ESP_OK;
}

esp_err_t req_wifi_set_protocol(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetProtocol *req_payload = req->req_wifi_set_protocol;
	RpcRespWifiSetProtocol *resp_payload = resp->resp_wifi_set_protocol;

	RPC_RET_FAIL_IF(esp_wifi_set_protocol(req_payload->ifx,
			req_payload->protocol_bitmap));

	return ESP_OK;
}

esp_err_t req_wifi_get_protocol(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiGetProtocol *req_payload = req->req_wifi_get_protocol;
	RpcRespWifiGetProtocol *resp_payload = resp->resp_wifi_get_protocol;

	uint8_t protocol_bitmap = 0;
	RPC_RET_FAIL_IF(esp_wifi_get_protocol(req_payload->ifx, &protocol_bitmap));

	resp_payload->protocol_bitmap = protocol_bitmap;
	return ESP_OK;
}

esp_err_t req_wifi_scan_stop(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiScanStop *resp_payload = resp->resp_wifi_scan_stop;

	RPC_RET_FAIL_IF(esp_wifi_scan_stop());
	return ESP_OK;
}

esp_err_t req_wifi_clear_ap_list(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiClearApList *resp_payload = resp->resp_wifi_clear_ap_list;

	RPC_RET_FAIL_IF(esp_wifi_clear_ap_list());
	return ESP_OK;
}

esp_err_t req_wifi_restore(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiRestore *resp_payload = resp->resp_wifi_restore;

	RPC_RET_FAIL_IF(esp_wifi_restore());
	return ESP_OK;
}

esp_err_t req_wifi_clear_fast_connect(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiClearFastConnect *resp_payload = resp->resp_wifi_clear_fast_connect;

	RPC_RET_FAIL_IF(esp_wifi_clear_fast_connect());
	return ESP_OK;
}

esp_err_t req_wifi_deauth_sta(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiDeauthSta *req_payload = req->req_wifi_deauth_sta;
	RpcRespWifiDeauthSta *resp_payload = resp->resp_wifi_deauth_sta;

	RPC_RET_FAIL_IF(esp_wifi_deauth_sta(req_payload->aid));
	return ESP_OK;
}

esp_err_t req_wifi_set_storage(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetStorage *req_payload = req->req_wifi_set_storage;
	RpcRespWifiSetStorage *resp_payload = resp->resp_wifi_set_storage;

	ESP_LOGI(TAG, "Setting wifi storage: %lu", req_payload->storage);

	RPC_RET_FAIL_IF(esp_wifi_set_storage(req_payload->storage));

	return ESP_OK;
}

esp_err_t req_wifi_set_bandwidth(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetBandwidth *req_payload = req->req_wifi_set_bandwidth;
	RpcRespWifiSetBandwidth *resp_payload = resp->resp_wifi_set_bandwidth;

	RPC_RET_FAIL_IF(esp_wifi_set_bandwidth(req_payload->ifx, req_payload->bw));

	return ESP_OK;
}

esp_err_t req_wifi_get_bandwidth(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiGetBandwidth *req_payload = req->req_wifi_get_bandwidth;
	RpcRespWifiGetBandwidth *resp_payload = resp->resp_wifi_get_bandwidth;

	wifi_bandwidth_t bw = 0;
	RPC_RET_FAIL_IF(esp_wifi_get_bandwidth(req_payload->ifx, &bw));

	resp_payload->bw = bw;
	return ESP_OK;
}

esp_err_t req_wifi_set_channel(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetChannel *req_payload = req->req_wifi_set_channel;
	RpcRespWifiSetChannel *resp_payload = resp->resp_wifi_set_channel;

	RPC_RET_FAIL_IF(esp_wifi_set_channel(req_payload->primary, req_payload->second));

	return ESP_OK;
}

esp_err_t req_wifi_get_channel(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiGetChannel *resp_payload = resp->resp_wifi_get_channel;

	uint8_t primary = 0;
	wifi_second_chan_t second = 0;
	RPC_RET_FAIL_IF(esp_wifi_get_channel(&primary, &second));

	resp_payload->primary = primary;
	resp_payload->second = second;
	return ESP_OK;
}

esp_err_t req_wifi_set_country_code(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetCountryCode *req_payload = req->req_wifi_set_country_code;
	RpcRespWifiSetCountryCode *resp_payload = resp->resp_wifi_set_country_code;

	char cc[3] = {0}; // country code
	RPC_RET_FAIL_IF(!req_payload->country.data);
	RPC_REQ_COPY_STR(&cc[0], req_payload->country, 2); // only copy the first two chars

	RPC_RET_FAIL_IF(esp_wifi_set_country_code(&cc[0],
			req_payload->ieee80211d_enabled));

	return ESP_OK;
}

esp_err_t req_wifi_get_country_code(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiGetCountryCode *resp_payload = resp->resp_wifi_get_country_code;

	char cc[3] = {0}; // country code
	RPC_RET_FAIL_IF(esp_wifi_get_country_code(&cc[0]));

	RPC_RESP_COPY_STR(resp_payload->country, &cc[0], sizeof(cc));

	return ESP_OK;
}

esp_err_t req_wifi_set_country(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetCountry *req_payload = req->req_wifi_set_country;
	RpcRespWifiSetCountry *resp_payload = resp->resp_wifi_set_country;

	RPC_RET_FAIL_IF(!req_payload->country);

	wifi_country_t country = {0};
	WifiCountry * p_c_country = req_payload->country;
	RPC_REQ_COPY_BYTES(&country.cc[0], p_c_country->cc, sizeof(country.cc));
	EH_ASSIGN_NARROW(country.schan, p_c_country->schan);
	EH_ASSIGN_NARROW(country.nchan, p_c_country->nchan);
	EH_ASSIGN_NARROW(country.max_tx_power, p_c_country->max_tx_power);
#if EH_CP_WIFI_GOT_5G_CHANNEL_MASK
	country.wifi_5g_channel_mask = p_c_country->wifi_5g_channel_mask;
#endif
	country.policy       = p_c_country->policy;

	RPC_RET_FAIL_IF(esp_wifi_set_country(&country));

	return ESP_OK;
}

esp_err_t req_wifi_get_country(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiGetCountry *resp_payload = resp->resp_wifi_get_country;

	wifi_country_t country = {0};
	WifiCountry * p_c_country;
	RPC_RET_FAIL_IF(esp_wifi_get_country(&country));

	RPC_ALLOC_ELEMENT(WifiCountry, resp_payload->country, wifi_country__init);
	p_c_country = resp_payload->country;
	RPC_RESP_COPY_BYTES(p_c_country->cc, &country.cc[0], sizeof(country.cc));
	p_c_country->schan        = country.schan;
	p_c_country->nchan        = country.nchan;
	p_c_country->max_tx_power = country.max_tx_power;
#if EH_CP_WIFI_GOT_5G_CHANNEL_MASK
	p_c_country->wifi_5g_channel_mask = country.wifi_5g_channel_mask;
#endif
	p_c_country->policy       = country.policy;

err:
	return ESP_OK;
}

esp_err_t req_wifi_ap_get_sta_aid(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiApGetStaAid *req_payload = req->req_wifi_ap_get_sta_aid;
	RpcRespWifiApGetStaAid *resp_payload = resp->resp_wifi_ap_get_sta_aid;

	uint8_t mac[6];
	uint16_t aid = 0;

	RPC_REQ_COPY_BYTES(mac, req_payload->mac, sizeof(mac));
	ESP_LOGI(TAG, "mac: " MACSTR, MAC2STR(mac));
	RPC_RET_FAIL_IF(esp_wifi_ap_get_sta_aid(mac, &aid));

	resp_payload->aid = aid;

	return ESP_OK;
}

esp_err_t req_wifi_sta_get_rssi(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStaGetRssi *resp_payload = resp->resp_wifi_sta_get_rssi;

	int rssi = 0;
	RPC_RET_FAIL_IF(esp_wifi_sta_get_rssi(&rssi));

	resp_payload->rssi = rssi;

	return ESP_OK;
}

esp_err_t req_wifi_sta_get_aid(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStaGetAid *resp_payload = resp->resp_wifi_sta_get_aid;

	uint16_t aid = 0;
	RPC_RET_FAIL_IF(esp_wifi_sta_get_aid(&aid));

	resp_payload->aid = aid;

	return ESP_OK;
}

esp_err_t req_wifi_sta_get_negotiated_phymode(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiStaGetNegotiatedPhymode *resp_payload = resp->resp_wifi_sta_get_negotiated_phymode;

	wifi_phy_mode_t phymode = 0;
	RPC_RET_FAIL_IF(esp_wifi_sta_get_negotiated_phymode(&phymode));

	resp_payload->phymode = phymode;

	return ESP_OK;
}

#if EH_CP_WIFI_DUALBAND
esp_err_t req_wifi_set_protocols(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetProtocols *req_payload = req->req_wifi_set_protocols;
	RpcRespWifiSetProtocols *resp_payload = resp->resp_wifi_set_protocols;

	RPC_RET_FAIL_IF(!req_payload->protocols);

	wifi_interface_t ifx;
	ifx = req_payload->ifx;
	resp_payload->ifx = ifx;

	wifi_protocols_t protocols;
	EH_ASSIGN_NARROW(protocols.ghz_2g, req_payload->protocols->ghz_2g);
	EH_ASSIGN_NARROW(protocols.ghz_5g, req_payload->protocols->ghz_5g);

	ESP_LOGI(TAG, "set protocols: ghz_2g %d, ghz_5g %d", protocols.ghz_2g, protocols.ghz_5g);

	RPC_RET_FAIL_IF(esp_wifi_set_protocols(ifx, &protocols));

	return ESP_OK;
}

esp_err_t req_wifi_get_protocols(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiGetProtocols *req_payload = req->req_wifi_get_protocols;
	RpcRespWifiGetProtocols *resp_payload = resp->resp_wifi_get_protocols;

	wifi_interface_t ifx;
	ifx = req_payload->ifx;
	resp_payload->ifx = ifx;

	wifi_protocols_t protocols = { 0 };   /* a 2.4 GHz-only chip leaves ghz_5g as is */

	RPC_RET_FAIL_IF(esp_wifi_get_protocols(ifx, &protocols));

	RPC_ALLOC_ELEMENT(WifiProtocols, resp_payload->protocols, wifi_protocols__init);
	resp_payload->protocols->ghz_2g = protocols.ghz_2g;
	resp_payload->protocols->ghz_5g = protocols.ghz_5g;

	ESP_LOGI(TAG, "get protocols: ghz_2g %d, ghz_5g %d", protocols.ghz_2g, protocols.ghz_5g);
err:
	return ESP_OK;
}

esp_err_t req_wifi_set_bandwidths(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetBandwidths *req_payload = req->req_wifi_set_bandwidths;
	RpcRespWifiSetBandwidths *resp_payload = resp->resp_wifi_set_bandwidths;

	RPC_RET_FAIL_IF(!req_payload->bandwidths);

	wifi_interface_t ifx;
	ifx = req_payload->ifx;
	resp_payload->ifx = ifx;

	wifi_bandwidths_t bw;

	bw.ghz_2g = req_payload->bandwidths->ghz_2g;
	bw.ghz_5g = req_payload->bandwidths->ghz_5g;

	ESP_LOGI(TAG, "set bandwidths: ghz_2g %d, ghz_5g %d", bw.ghz_2g, bw.ghz_5g);

	RPC_RET_FAIL_IF(esp_wifi_set_bandwidths(ifx, &bw));

	return ESP_OK;
}

esp_err_t req_wifi_get_bandwidths(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiGetBandwidths *req_payload = req->req_wifi_get_bandwidths;
	RpcRespWifiGetBandwidths *resp_payload = resp->resp_wifi_get_bandwidths;

	wifi_interface_t ifx;
	ifx = req_payload->ifx;
	resp_payload->ifx = ifx;

	wifi_bandwidths_t bw = { 0 };   /* a 2.4 GHz-only chip leaves ghz_5g as is */

	RPC_RET_FAIL_IF(esp_wifi_get_bandwidths(ifx, &bw));

	RPC_ALLOC_ELEMENT(WifiBandwidths, resp_payload->bandwidths, wifi_bandwidths__init);

	resp_payload->bandwidths->ghz_2g = bw.ghz_2g;
	resp_payload->bandwidths->ghz_5g = bw.ghz_5g;

	ESP_LOGI(TAG, "get bandwidths: ghz_2g %d, ghz_5g %d", bw.ghz_2g, bw.ghz_5g);
err:
	return ESP_OK;
}

esp_err_t req_wifi_set_band(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetBand *req_payload = req->req_wifi_set_band;
	RpcRespWifiSetBand *resp_payload = resp->resp_wifi_set_band;

	wifi_band_t band;
	band = req_payload->band;

	RPC_RET_FAIL_IF(esp_wifi_set_band(band));

	return ESP_OK;
}

esp_err_t req_wifi_get_band(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiGetBand *resp_payload = resp->resp_wifi_get_band;

	wifi_band_t band = 0;
	RPC_RET_FAIL_IF(esp_wifi_get_band(&band));

	resp_payload->band = band;

	ESP_LOGW(TAG, "get band: %d", band);

	return ESP_OK;
}

esp_err_t req_wifi_set_band_mode(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetBandMode *req_payload = req->req_wifi_set_bandmode;
	RpcRespWifiSetBandMode *resp_payload = resp->resp_wifi_set_bandmode;

	wifi_band_mode_t band_mode;
	band_mode = req_payload->bandmode;

	ESP_LOGW(TAG, "set band mode: %d", band_mode);

	RPC_RET_FAIL_IF(esp_wifi_set_band_mode(band_mode));

	return ESP_OK;
}

esp_err_t req_wifi_get_band_mode(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespWifiGetBandMode *resp_payload = resp->resp_wifi_get_bandmode;

	wifi_band_mode_t band_mode = 0;
	RPC_RET_FAIL_IF(esp_wifi_get_band_mode(&band_mode));

	resp_payload->bandmode = band_mode;

	ESP_LOGW(TAG, "get band_mode: %d", band_mode);

	return ESP_OK;
}

#endif
/* Function set wifi maximum TX power */
esp_err_t req_wifi_set_max_tx_power(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RpcReqWifiSetMaxTxPower *req_payload = req->req_set_wifi_max_tx_power;
	RpcRespWifiSetMaxTxPower *resp_payload = resp->resp_set_wifi_max_tx_power;
	RPC_RET_FAIL_IF(esp_wifi_set_max_tx_power(req_payload->power));
	return ESP_OK;
}

/* Function get wifi TX current power */
esp_err_t req_wifi_get_max_tx_power(Rpc *req,
		Rpc *resp, void *priv_data)
{
	int8_t power = 0;

	RpcRespWifiGetMaxTxPower *resp_payload = resp->resp_get_wifi_max_tx_power;
	RPC_RET_FAIL_IF(esp_wifi_get_max_tx_power(&power));
	resp_payload->power = power;
	return ESP_OK;
}

esp_err_t req_wifi_set_inactive_time(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetInactiveTime *req_payload = req->req_wifi_set_inactive_time;
	RpcRespWifiSetInactiveTime *resp_payload = resp->resp_wifi_set_inactive_time;

	wifi_interface_t ifx = req_payload->ifx;
	uint16_t sec = req_payload->sec;

	RPC_RET_FAIL_IF(esp_wifi_set_inactive_time(ifx, sec));

	return ESP_OK;
}

esp_err_t req_wifi_get_inactive_time(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiGetInactiveTime *req_payload = req->req_wifi_get_inactive_time;
	RpcRespWifiGetInactiveTime *resp_payload = resp->resp_wifi_get_inactive_time;

	wifi_interface_t ifx = req_payload->ifx;
	uint16_t sec = 0;

	RPC_RET_FAIL_IF(esp_wifi_get_inactive_time(ifx, &sec));

	resp_payload->sec = sec;

	return ESP_OK;
}

esp_err_t req_wifi_disable_pmf_config(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiDisablePmfConfig *req_payload = req->req_wifi_disable_pmf_config;
	RpcRespWifiDisablePmfConfig *resp_payload = resp->resp_wifi_disable_pmf_config;

	wifi_interface_t ifx = req_payload->ifx;

	RPC_RET_FAIL_IF(esp_wifi_disable_pmf_config(ifx));

	resp_payload->ifx = ifx;

	return ESP_OK;
}

#endif
#endif
