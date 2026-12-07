/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_wifi.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"

static const char *TAG = "ehcp_npb_wifi";

esp_err_t eh_cp_npb_req_wifi_get_mac(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_GetMacAddress *out = &resp->resp_get_mac_address;
	uint8_t mac[6] = {0};

	out->resp = esp_wifi_get_mac(req->req_get_mac_address.mode, mac);
	if (!out->resp) {
		ESP_LOGI(TAG, "mac [" MACSTR "]", MAC2STR(mac));
		out->mac.size = sizeof(mac);
		memcpy(out->mac.bytes, mac, sizeof(mac));
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_mode(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_mode_t mode = 0;

	resp->resp_get_wifi_mode.resp = esp_wifi_get_mode(&mode);
	if (!resp->resp_get_wifi_mode.resp) {
		resp->resp_get_wifi_mode.mode = mode;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_mode(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_mode_t mode = req->req_set_wifi_mode.mode;

	resp->resp_set_wifi_mode.resp = eh_cp_wifi_set_mode_check(mode);
	if (!resp->resp_set_wifi_mode.resp) {
		resp->resp_set_wifi_mode.resp = esp_wifi_set_mode(mode);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_mac(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_SetMacAddress *in = &req->req_set_mac_address;

	if (in->mac.size != sizeof(in->mac.bytes)) {
		ESP_LOGE(TAG, "Invalid MAC address len: %u", (unsigned)in->mac.size);
		resp->resp_set_mac_address.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	resp->resp_set_mac_address.resp = esp_wifi_set_mac(in->mode, in->mac.bytes);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_ps(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_set_ps.resp = esp_wifi_set_ps(req->req_wifi_set_ps.type);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_ps(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_ps_type_t ps = 0;

	resp->resp_wifi_get_ps.resp = esp_wifi_get_ps(&ps);
	if (!resp->resp_wifi_get_ps.resp) {
		resp->resp_wifi_get_ps.type = ps;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_max_tx_power(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_set_wifi_max_tx_power.resp =
		esp_wifi_set_max_tx_power(req->req_set_wifi_max_tx_power.power);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_max_tx_power(npb_Rpc *req, npb_Rpc *resp)
{
	int8_t power = 0;

	resp->resp_get_wifi_max_tx_power.resp = esp_wifi_get_max_tx_power(&power);
	if (!resp->resp_get_wifi_max_tx_power.resp) {
		resp->resp_get_wifi_max_tx_power.power = power;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_start(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_start.resp = eh_cp_feat_wifi_request_start();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_stop(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_stop.resp = esp_wifi_stop();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_connect(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_connect.resp = eh_cp_feat_wifi_request_connect();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_disconnect(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_disconnect.resp = eh_cp_feat_wifi_request_disconnect();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_scan_stop(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_scan_stop.resp = esp_wifi_scan_stop();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_clear_ap_list(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_clear_ap_list.resp = esp_wifi_clear_ap_list();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_restore(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_restore.resp = esp_wifi_restore();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_clear_fast_connect(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_clear_fast_connect.resp = esp_wifi_clear_fast_connect();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_deauth_sta(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_deauth_sta.resp = esp_wifi_deauth_sta(req->req_wifi_deauth_sta.aid);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_storage(npb_Rpc *req, npb_Rpc *resp)
{
	ESP_LOGI(TAG, "Setting wifi storage: %" PRId32, req->req_wifi_set_storage.storage);
	resp->resp_wifi_set_storage.resp = esp_wifi_set_storage(req->req_wifi_set_storage.storage);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_protocol(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetProtocol *in = &req->req_wifi_set_protocol;

	resp->resp_wifi_set_protocol.resp = esp_wifi_set_protocol(in->ifx, in->protocol_bitmap);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_protocol(npb_Rpc *req, npb_Rpc *resp)
{
	uint8_t bitmap = 0;

	resp->resp_wifi_get_protocol.resp = esp_wifi_get_protocol(req->req_wifi_get_protocol.ifx, &bitmap);
	if (!resp->resp_wifi_get_protocol.resp) {
		resp->resp_wifi_get_protocol.protocol_bitmap = bitmap;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_bandwidth(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetBandwidth *in = &req->req_wifi_set_bandwidth;

	resp->resp_wifi_set_bandwidth.resp = esp_wifi_set_bandwidth(in->ifx, in->bw);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_bandwidth(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_bandwidth_t bw = 0;

	resp->resp_wifi_get_bandwidth.resp = esp_wifi_get_bandwidth(req->req_wifi_get_bandwidth.ifx, &bw);
	if (!resp->resp_wifi_get_bandwidth.resp) {
		resp->resp_wifi_get_bandwidth.bw = bw;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_channel(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetChannel *in = &req->req_wifi_set_channel;

	resp->resp_wifi_set_channel.resp = esp_wifi_set_channel(in->primary, in->second);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_channel(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetChannel *out = &resp->resp_wifi_get_channel;
	uint8_t primary = 0;
	wifi_second_chan_t second = 0;

	out->resp = esp_wifi_get_channel(&primary, &second);
	if (!out->resp) {
		out->primary = primary;
		out->second = second;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_country_code(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetCountryCode *in = &req->req_wifi_set_country_code;
	char cc[3] = {0};

	if (!in->country.size) {
		resp->resp_wifi_set_country_code.resp = 1; /* same as the protobuf-c handler */
		return ESP_OK;
	}
	memcpy(cc, in->country.bytes, in->country.size < 2 ? in->country.size : 2);
	resp->resp_wifi_set_country_code.resp = esp_wifi_set_country_code(cc, in->ieee80211d_enabled);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_country_code(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetCountryCode *out = &resp->resp_wifi_get_country_code;
	char cc[3] = {0};
	size_t n;

	out->resp = esp_wifi_get_country_code(cc);
	if (!out->resp) {
		/* same bytes as the protobuf-c path: NUL included */
		n = strnlen(cc, sizeof(cc));
		out->country.size = (pb_size_t)(n < sizeof(cc) ? n + 1 : sizeof(cc));
		memcpy(out->country.bytes, cc, out->country.size);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_country(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetCountry *in = &req->req_wifi_set_country;
	wifi_country_t country = {0};

	if (!in->has_country) {
		resp->resp_wifi_set_country.resp = 1; /* same as the protobuf-c handler */
		return ESP_OK;
	}
	memcpy(country.cc, in->country.cc.bytes, in->country.cc.size);
	EH_ASSIGN_NARROW(country.schan, in->country.schan);
	EH_ASSIGN_NARROW(country.nchan, in->country.nchan);
	EH_ASSIGN_NARROW(country.max_tx_power, in->country.max_tx_power);
#if EH_CP_WIFI_GOT_5G_CHANNEL_MASK
	country.wifi_5g_channel_mask = in->country.wifi_5g_channel_mask;
#endif
	country.policy = in->country.policy;
	resp->resp_wifi_set_country.resp = esp_wifi_set_country(&country);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_country(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetCountry *out = &resp->resp_wifi_get_country;
	wifi_country_t country = {0};

	out->resp = esp_wifi_get_country(&country);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_country = true;
	out->country.cc.size = sizeof(country.cc);
	memcpy(out->country.cc.bytes, country.cc, sizeof(country.cc));
	out->country.schan = country.schan;
	out->country.nchan = country.nchan;
	out->country.max_tx_power = country.max_tx_power;
#if EH_CP_WIFI_GOT_5G_CHANNEL_MASK
	out->country.wifi_5g_channel_mask = country.wifi_5g_channel_mask;
#endif
	out->country.policy = country.policy;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_ap_get_sta_aid(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiApGetStaAid *in = &req->req_wifi_ap_get_sta_aid;
	uint8_t mac[6] = {0};
	uint16_t aid = 0;

	memcpy(mac, in->mac.bytes, in->mac.size);
	ESP_LOGI(TAG, "mac: " MACSTR, MAC2STR(mac));
	resp->resp_wifi_ap_get_sta_aid.resp = esp_wifi_ap_get_sta_aid(mac, &aid);
	if (!resp->resp_wifi_ap_get_sta_aid.resp) {
		resp->resp_wifi_ap_get_sta_aid.aid = aid;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_get_rssi(npb_Rpc *req, npb_Rpc *resp)
{
	int rssi = 0;

	resp->resp_wifi_sta_get_rssi.resp = esp_wifi_sta_get_rssi(&rssi);
	if (!resp->resp_wifi_sta_get_rssi.resp) {
		resp->resp_wifi_sta_get_rssi.rssi = rssi;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_get_aid(npb_Rpc *req, npb_Rpc *resp)
{
	uint16_t aid = 0;

	resp->resp_wifi_sta_get_aid.resp = esp_wifi_sta_get_aid(&aid);
	if (!resp->resp_wifi_sta_get_aid.resp) {
		resp->resp_wifi_sta_get_aid.aid = aid;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_get_negotiated_phymode(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiStaGetNegotiatedPhymode *out = &resp->resp_wifi_sta_get_negotiated_phymode;
	wifi_phy_mode_t phymode = 0;

	out->resp = esp_wifi_sta_get_negotiated_phymode(&phymode);
	if (!out->resp) {
		out->phymode = phymode;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_inactive_time(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetInactiveTime *in = &req->req_wifi_set_inactive_time;

	resp->resp_wifi_set_inactive_time.resp =
		esp_wifi_set_inactive_time(in->ifx, (uint16_t)in->sec);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_inactive_time(npb_Rpc *req, npb_Rpc *resp)
{
	uint16_t sec = 0;

	resp->resp_wifi_get_inactive_time.resp =
		esp_wifi_get_inactive_time(req->req_wifi_get_inactive_time.ifx, &sec);
	if (!resp->resp_wifi_get_inactive_time.resp) {
		resp->resp_wifi_get_inactive_time.sec = sec;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_disable_pmf_config(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_interface_t ifx = req->req_wifi_disable_pmf_config.ifx;

	resp->resp_wifi_disable_pmf_config.resp = esp_wifi_disable_pmf_config(ifx);
	if (!resp->resp_wifi_disable_pmf_config.resp) {
		resp->resp_wifi_disable_pmf_config.ifx = ifx;
	}
	return ESP_OK;
}

#if EH_CP_WIFI_DUALBAND
esp_err_t eh_cp_npb_req_wifi_set_protocols(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetProtocols *in = &req->req_wifi_set_protocols;
	npb_Rpc_Resp_WifiSetProtocols *out = &resp->resp_wifi_set_protocols;
	wifi_protocols_t protocols = {0};

	if (!in->has_protocols) {
		out->resp = 1; /* same as the protobuf-c handler */
		return ESP_OK;
	}
	out->ifx = in->ifx;
	EH_ASSIGN_NARROW(protocols.ghz_2g, in->protocols.ghz_2g);
	EH_ASSIGN_NARROW(protocols.ghz_5g, in->protocols.ghz_5g);
	ESP_LOGI(TAG, "set protocols: ghz_2g %d, ghz_5g %d", protocols.ghz_2g, protocols.ghz_5g);
	out->resp = esp_wifi_set_protocols(in->ifx, &protocols);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_protocols(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetProtocols *out = &resp->resp_wifi_get_protocols;
	wifi_protocols_t protocols = {0};

	out->ifx = req->req_wifi_get_protocols.ifx;
	out->resp = esp_wifi_get_protocols(out->ifx, &protocols);
	if (!out->resp) {
		out->has_protocols = true;
		out->protocols.ghz_2g = protocols.ghz_2g;
		out->protocols.ghz_5g = protocols.ghz_5g;
		ESP_LOGI(TAG, "get protocols: ghz_2g %d, ghz_5g %d", protocols.ghz_2g, protocols.ghz_5g);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_bandwidths(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetBandwidths *in = &req->req_wifi_set_bandwidths;
	npb_Rpc_Resp_WifiSetBandwidths *out = &resp->resp_wifi_set_bandwidths;
	wifi_bandwidths_t bw = {0};

	if (!in->has_bandwidths) {
		out->resp = 1; /* same as the protobuf-c handler */
		return ESP_OK;
	}
	out->ifx = in->ifx;
	bw.ghz_2g = in->bandwidths.ghz_2g;
	bw.ghz_5g = in->bandwidths.ghz_5g;
	ESP_LOGI(TAG, "set bandwidths: ghz_2g %d, ghz_5g %d", bw.ghz_2g, bw.ghz_5g);
	out->resp = esp_wifi_set_bandwidths(in->ifx, &bw);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_bandwidths(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetBandwidths *out = &resp->resp_wifi_get_bandwidths;
	wifi_bandwidths_t bw = {0};

	out->ifx = req->req_wifi_get_bandwidths.ifx;
	out->resp = esp_wifi_get_bandwidths(out->ifx, &bw);
	if (!out->resp) {
		out->has_bandwidths = true;
		out->bandwidths.ghz_2g = bw.ghz_2g;
		out->bandwidths.ghz_5g = bw.ghz_5g;
		ESP_LOGI(TAG, "get bandwidths: ghz_2g %d, ghz_5g %d", bw.ghz_2g, bw.ghz_5g);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_band(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_set_band.resp = esp_wifi_set_band(req->req_wifi_set_band.band);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_band(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_band_t band = 0;

	resp->resp_wifi_get_band.resp = esp_wifi_get_band(&band);
	if (!resp->resp_wifi_get_band.resp) {
		resp->resp_wifi_get_band.band = band;
		ESP_LOGW(TAG, "get band: %d", band);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_set_band_mode(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_band_mode_t mode = req->req_wifi_set_bandmode.bandmode;

	ESP_LOGW(TAG, "set band mode: %d", mode);
	resp->resp_wifi_set_bandmode.resp = esp_wifi_set_band_mode(mode);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_get_band_mode(npb_Rpc *req, npb_Rpc *resp)
{
	wifi_band_mode_t mode = 0;

	resp->resp_wifi_get_bandmode.resp = esp_wifi_get_band_mode(&mode);
	if (!resp->resp_wifi_get_bandmode.resp) {
		resp->resp_wifi_get_bandmode.bandmode = mode;
		ESP_LOGW(TAG, "get band_mode: %d", mode);
	}
	return ESP_OK;
}
#endif /* EH_CP_WIFI_DUALBAND */
