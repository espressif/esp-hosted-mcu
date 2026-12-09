/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_scan.h"

#define SSID_MAX_LEN      32
#define RESP_ERR_NO_MEM   -2  /* RPC_ERR_MEMORY_FAILURE on the protobuf-c path */

static const char *TAG = "ehcp_npb_scan";

static void fill_ap_record(npb_wifi_ap_record *r, const wifi_ap_record_t *ap)
{
	size_t n = strnlen((const char *)ap->ssid, SSID_MAX_LEN);

	eh_cp_wifi_ap_rec_log(ap);

	/* Same bytes as the protobuf-c path: the NUL is sent unless the SSID
	 * is 32 bytes long. */
	r->ssid.size = (pb_size_t)(n < SSID_MAX_LEN ? n + 1 : SSID_MAX_LEN);
	memcpy(r->ssid.bytes, ap->ssid, r->ssid.size);
	r->bssid.size = sizeof(ap->bssid);
	memcpy(r->bssid.bytes, ap->bssid, sizeof(ap->bssid));
	r->primary         = ap->primary;
	r->second          = ap->second;
	r->rssi            = ap->rssi;
	r->authmode        = ap->authmode;
	r->pairwise_cipher = ap->pairwise_cipher;
	r->group_cipher    = ap->group_cipher;
	r->ant             = ap->ant;
	r->bitmask         = eh_cp_wifi_ap_rec_bitmask(ap);

	r->has_country = true;
	r->country.cc.size = sizeof(ap->country.cc);
	memcpy(r->country.cc.bytes, ap->country.cc, sizeof(ap->country.cc));
	r->country.schan        = ap->country.schan;
	r->country.nchan        = ap->country.nchan;
	r->country.max_tx_power = ap->country.max_tx_power;
#if EH_CP_WIFI_GOT_5G_CHANNEL_MASK
	r->country.wifi_5g_channel_mask = ap->country.wifi_5g_channel_mask;
#endif
	r->country.policy       = ap->country.policy;

	r->has_he_ap = true;
	r->he_ap.bitmask     = eh_cp_wifi_he_ap_bitmask(&ap->he_ap);
	r->he_ap.bssid_index = ap->he_ap.bssid_index;

	r->bandwidth    = ap->bandwidth;
	r->vht_ch_freq1 = ap->vht_ch_freq1;
	r->vht_ch_freq2 = ap->vht_ch_freq2;
}

esp_err_t eh_cp_npb_req_wifi_scan_start(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiScanStart *in = &req->req_wifi_scan_start;
	npb_Rpc_Resp_WifiScanStart *out = &resp->resp_wifi_scan_start;
	wifi_scan_config_t conf = {0};
	wifi_scan_config_t *p_conf = NULL;
	/* IDF reads ssid as a C string; the wire bytes may lack the NUL. */
	uint8_t ssid[sizeof(in->config.ssid.bytes) + 1] = {0};

	if (in->has_config && in->config_set) {
		const npb_wifi_scan_config *c = &in->config;

		if (!c->has_scan_time || !c->scan_time.has_active) {
			ESP_LOGE(TAG, "scan start: scan_time.active missing");
			out->resp = 1; /* same as the protobuf-c handler */
			return ESP_OK;
		}
		if (c->ssid.size) {
			memcpy(ssid, c->ssid.bytes, c->ssid.size);
			conf.ssid = ssid;
		}
		if (c->bssid.size == sizeof(c->bssid.bytes)) {
			conf.bssid = (uint8_t *)(uintptr_t)c->bssid.bytes;
		}
		EH_ASSIGN_NARROW(conf.channel, c->channel);
		conf.show_hidden = c->show_hidden;
#if EH_CP_WIFI_GOT_COEX_BG_SCAN
		conf.coex_background_scan = c->coex_background_scan;
#endif
		conf.scan_type = c->scan_type;
		conf.scan_time.passive = c->scan_time.passive;
		conf.scan_time.active.min = c->scan_time.active.min;
		conf.scan_time.active.max = c->scan_time.active.max;
		EH_ASSIGN_NARROW(conf.home_chan_dwell_time, c->home_chan_dwell_time);
		if (c->has_channel_bitmap) {
			EH_ASSIGN_NARROW(conf.channel_bitmap.ghz_2_channels, c->channel_bitmap.ghz_2_channels);
			conf.channel_bitmap.ghz_5_channels = c->channel_bitmap.ghz_5_channels;
		}
		p_conf = &conf;
	}

	out->resp = esp_wifi_scan_start(p_conf, in->block);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_scan_get_ap_num(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiScanGetApNum *out = &resp->resp_wifi_scan_get_ap_num;
	uint16_t number = 0;

	out->resp = esp_wifi_scan_get_ap_num(&number);
	if (!out->resp) {
		out->number = number;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_scan_get_ap_record(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiScanGetApRecord *out = &resp->resp_wifi_scan_get_ap_record;
	wifi_ap_record_t ap = {0};

	out->resp = esp_wifi_scan_get_ap_record(&ap);
	if (out->resp) {
		ESP_LOGE(TAG, "failed to get ap record");
		return ESP_OK;
	}
	out->has_ap_record = true;
	fill_ap_record(&out->ap_record, &ap);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_scan_get_ap_records(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiScanGetApRecords *out = &resp->resp_wifi_scan_get_ap_records;
	wifi_ap_record_t *list = NULL;
	uint16_t number = 0;

	EH_ASSIGN_NARROW(number, req->req_wifi_scan_get_ap_records.number);
	out->resp = eh_cp_wifi_scan_ap_list_get(&number, &list);
	if (out->resp || !number) {
		return ESP_OK;
	}

	out->number = number;
	/* FT_POINTER field: pb_release() frees it with the response. */
	out->ap_records = calloc(number, sizeof(*out->ap_records));
	if (!out->ap_records) {
		ESP_LOGE(TAG, "no memory for %u records", number);
		out->resp = RESP_ERR_NO_MEM;
		free(list);
		return ESP_OK;
	}
	for (uint16_t i = 0; i < number; i++) {
		fill_ap_record(&out->ap_records[i], &list[i]);
	}
	out->ap_records_count = number;
	free(list);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_get_ap_info(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiStaGetApInfo *out = &resp->resp_wifi_sta_get_ap_info;
	wifi_ap_record_t ap = {0};

	out->resp = esp_wifi_sta_get_ap_info(&ap);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_ap_record = true;
	fill_ap_record(&out->ap_record, &ap);
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_sta_scan_done(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_StaScanDone *out = &ntfy->event_sta_scan_done;
	wifi_event_sta_scan_done_t ev;

	if (!data || len < sizeof(ev)) {
		return ESP_ERR_INVALID_ARG;
	}
	memcpy(&ev, data, sizeof(ev));
	out->has_scan_done = true;
	out->scan_done.status  = ev.status;
	out->scan_done.number  = ev.number;
	out->scan_done.scan_id = ev.scan_id;
	return ESP_OK;
}
