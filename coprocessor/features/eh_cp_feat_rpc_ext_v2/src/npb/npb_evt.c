/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>
#include <string.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_evt_data.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_cp_feat_nw_split_events.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
#include "esp_dpp.h"
#endif
#include <stdint.h>
#include <stdlib.h>
#include "eh_cp_feat_rpc_ext_v2_wifi_scan.h"

#define RESP_FAILURE      -1

#define RESP_ERR_NO_MEM   -2

static const char *TAG_EVT = "ehcp_npb_evt";

/* Copies the fixed-size IDF event struct; the event buffer may be unaligned. */
static bool evt_copy(void *dst, size_t size, const uint8_t *data, size_t len)
{
	if (!data || len < size) {
		ESP_LOGE(TAG_EVT, "event data %u bytes, need %u", (unsigned)len, (unsigned)size);
		return false;
	}
	memcpy(dst, data, size);
	return true;
}

esp_err_t eh_cp_npb_evt_esp_init(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                 eh_cp_npb_buf_t *bufs)
{
	ESP_LOGI(TAG_EVT, "event ESPInit");
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_heartbeat(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                  eh_cp_npb_buf_t *bufs)
{
	EH_ASSIGN_NARROW(ntfy->event_heartbeat.hb_num, hb_num);
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_custom_rpc(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                   eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_CustomRpc *out = &ntfy->event_custom_rpc;
	eh_cp_custom_evt_t e;

	/* data: the eh_cp_custom_evt_t from peer_data_rpc_send; payload encoded in place */
	if (!evt_copy(&e, sizeof(e), data, len) || len != sizeof(e)) {
		return ESP_FAIL;
	}
	out->custom_event_id = e.msg_id;
	eh_cp_npb_set_buf(&out->data, &bufs[0], e.data, e.len);
	return ESP_OK;
}

#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
esp_err_t eh_cp_npb_evt_mem_monitor(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                    eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_MemMonitor *out = &ntfy->event_mem_monitor;
	mem_monitor_evt_data_t m;

	if (!evt_copy(&m, sizeof(m), data, len)) {
		return ESP_FAIL;
	}
	out->curr_total_free_heap_size = m.total_free_heap_size;
	out->curr_min_free_heap_size = m.min_free_heap_size;

	out->has_curr_internal = true;
	out->curr_internal.has_mem_dma = true;
	out->curr_internal.mem_dma.free_size = m.free_size.internal_mem_dma;
	out->curr_internal.mem_dma.largest_free_block = m.largest_free_block.internal_mem_dma;
	out->curr_internal.has_mem_8bit = true;
	out->curr_internal.mem_8bit.free_size = m.free_size.internal_mem_8bit;
	out->curr_internal.mem_8bit.largest_free_block = m.largest_free_block.internal_mem_8bit;

	out->has_curr_external = true;
	out->curr_external.has_mem_dma = true;
	out->curr_external.mem_dma.free_size = m.free_size.external_mem_dma;
	out->curr_external.mem_dma.largest_free_block = m.largest_free_block.external_mem_dma;
	out->curr_external.has_mem_8bit = true;
	out->curr_external.mem_8bit.free_size = m.free_size.external_mem_8bit;
	out->curr_external.mem_8bit.largest_free_block = m.largest_free_block.external_mem_8bit;
	return ESP_OK;
}

#endif
#if EH_CP_FEAT_WIFI_READY
esp_err_t eh_cp_npb_evt_ap_sta_connected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                         eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_AP_StaConnected *out = &ntfy->event_ap_sta_connected;
	wifi_event_ap_staconnected_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	out->mac.size = sizeof(e.mac);
	memcpy(out->mac.bytes, e.mac, sizeof(e.mac));
	out->aid = e.aid;
	out->is_mesh_child = e.is_mesh_child;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_ap_sta_disconnected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                            eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_AP_StaDisconnected *out = &ntfy->event_ap_sta_disconnected;
	wifi_event_ap_stadisconnected_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	out->mac.size = sizeof(e.mac);
	memcpy(out->mac.bytes, e.mac, sizeof(e.mac));
	out->aid = e.aid;
	out->is_mesh_child = e.is_mesh_child;
	out->reason = e.reason;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_sta_connected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs)
{
	npb_wifi_event_sta_connected *out = &ntfy->event_sta_connected.sta_connected;
	wifi_event_sta_connected_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	ntfy->event_sta_connected.has_sta_connected = true;
	out->ssid.size = sizeof(e.ssid);
	memcpy(out->ssid.bytes, e.ssid, sizeof(e.ssid));
	out->ssid_len = e.ssid_len;
	out->bssid.size = sizeof(e.bssid);
	memcpy(out->bssid.bytes, e.bssid, sizeof(e.bssid));
	out->channel = e.channel;
	out->authmode = e.authmode;
	out->aid = e.aid;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_sta_disconnected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                         eh_cp_npb_buf_t *bufs)
{
	npb_wifi_event_sta_disconnected *out = &ntfy->event_sta_disconnected.sta_disconnected;
	wifi_event_sta_disconnected_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	ntfy->event_sta_disconnected.has_sta_disconnected = true;
	out->ssid.size = sizeof(e.ssid);
	memcpy(out->ssid.bytes, e.ssid, sizeof(e.ssid));
	out->ssid_len = e.ssid_len;
	out->bssid.size = sizeof(e.bssid);
	memcpy(out->bssid.bytes, e.bssid, sizeof(e.bssid));
	out->reason = e.reason;
	out->rssi = e.rssi;
	return ESP_OK;
}

#if EH_CP_SOC_WIFI_HE
esp_err_t eh_cp_npb_evt_itwt_setup(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                   eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_StaItwtSetup *out = &ntfy->event_sta_itwt_setup;
	wifi_event_sta_itwt_setup_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	out->has_config = true;
	out->config.setup_cmd = e.config.setup_cmd;
	out->config.bitmask_1 = eh_cp_wifi_itwt_cfg_bitmask_1(&e.config);
	out->config.min_wake_dura = e.config.min_wake_dura;
	out->config.wake_invl_mant = e.config.wake_invl_mant;
	out->config.twt_id = e.config.twt_id;
	out->config.timeout_time_ms = e.config.timeout_time_ms;
	out->status = e.status;
	out->reason = e.reason;
	out->target_wake_time = e.target_wake_time;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_itwt_teardown(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs)
{
	wifi_event_sta_itwt_teardown_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	ntfy->event_sta_itwt_teardown.flow_id = e.flow_id;
	ntfy->event_sta_itwt_teardown.status = e.status;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_itwt_suspend(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                     eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_StaItwtSuspend *out = &ntfy->event_sta_itwt_suspend;
	wifi_event_sta_itwt_suspend_t e;
	const size_t n = sizeof(e.actual_suspend_time_ms) / sizeof(e.actual_suspend_time_ms[0]);

	_Static_assert(sizeof(e.actual_suspend_time_ms) == sizeof(out->actual_suspend_time_ms),
	               "max_count in rpc_v2.options must match IDF");
	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	out->status = e.status;
	out->flow_id_bitmap = e.flow_id_bitmap;
	memcpy(out->actual_suspend_time_ms, e.actual_suspend_time_ms, sizeof(e.actual_suspend_time_ms));
	out->actual_suspend_time_ms_count = (pb_size_t)n;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_itwt_probe(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                   eh_cp_npb_buf_t *bufs)
{
	wifi_event_sta_itwt_probe_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	ntfy->event_sta_itwt_probe.status = e.status;
	ntfy->event_sta_itwt_probe.reason = e.reason;
	return ESP_OK;
}

#endif
esp_err_t eh_cp_npb_evt_wifi_no_args(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                     eh_cp_npb_buf_t *bufs)
{
	int32_t id;

	if (!evt_copy(&id, sizeof(id), data, len)) {
		return ESP_FAIL;
	}
	ESP_LOGI(TAG_EVT, "Sending Wi-Fi event [%" PRId32 "]", id);
	ntfy->event_wifi_event_no_args.event_id = id;
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_dhcp_dns_status(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                        eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_DhcpDnsStatus *out = &ntfy->event_dhcp_dns;
#if EH_CP_FEAT_NW_SPLIT_READY
	eh_cp_feat_nw_split_status_t st;

	_Static_assert(sizeof(st.dhcp_ip) == sizeof(out->dhcp_ip.bytes),
	               "max_size in rpc_v2.options must match nw_split");
	if (!evt_copy(&st, sizeof(st), data, len)) {
		out->resp = RESP_FAILURE;
		return ESP_OK;
	}
	out->iface = st.iface;
	out->net_link_up = st.net_link_up;
	out->dhcp_up = st.dhcp_up;
	out->dns_up = st.dns_up;
	out->dns_type = st.dns_type;
	out->dhcp_ip.size = sizeof(st.dhcp_ip);
	memcpy(out->dhcp_ip.bytes, st.dhcp_ip, sizeof(st.dhcp_ip));
	out->dhcp_nm.size = sizeof(st.dhcp_nm);
	memcpy(out->dhcp_nm.bytes, st.dhcp_nm, sizeof(st.dhcp_nm));
	out->dhcp_gw.size = sizeof(st.dhcp_gw);
	memcpy(out->dhcp_gw.bytes, st.dhcp_gw, sizeof(st.dhcp_gw));
	out->dns_ip.size = sizeof(st.dns_ip);
	memcpy(out->dns_ip.bytes, st.dns_ip, sizeof(st.dns_ip));
#else
	ESP_LOGW(TAG_EVT, "NW_SPLIT disabled; ignoring DHCP/DNS event");
	out->resp = RESP_FAILURE;
#endif
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_context(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_Context *out = &ntfy->event_context;

	/* data: [type (4 bytes)][that type's struct], encoded in place */
	if (!evt_copy(&out->type, sizeof(uint32_t), data, len)) {
		return ESP_FAIL;
	}
	eh_cp_npb_set_buf(&out->data, &bufs[0], data + sizeof(uint32_t), len - sizeof(uint32_t));
	return ESP_OK;
}

#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_evt_dpp_uri_ready(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs)
{
	wifi_event_dpp_uri_ready_t e;

	if (!evt_copy(&e, sizeof(e), data, len) || e.uri_data_len > len - sizeof(e)) {
		return ESP_FAIL;
	}
	eh_cp_npb_set_buf(&ntfy->event_wifi_dpp_uri_ready.qrcode, &bufs[0],
	                  data + offsetof(wifi_event_dpp_uri_ready_t, uri), e.uri_data_len);
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_dpp_cfg_recvd(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs)
{
	npb_Rpc_Event_WifiDppCfgRecvd *out = &ntfy->event_wifi_dpp_cfg_recvd;
	wifi_event_dpp_config_received_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}

	out->has_cfg = true;
	out->cfg.which_u = npb_wifi_config_sta_tag;
	eh_cp_npb_fill_sta_cfg(&out->cfg.u.sta, &e.wifi_cfg.sta, false);
	return ESP_OK;
}

esp_err_t eh_cp_npb_evt_dpp_fail(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                 eh_cp_npb_buf_t *bufs)
{
	wifi_event_dpp_failed_t e;

	if (!evt_copy(&e, sizeof(e), data, len)) {
		return ESP_FAIL;
	}
	ntfy->event_wifi_dpp_fail.reason = e.failure_reason;
	return ESP_OK;
}

#endif
#endif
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
