/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <inttypes.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_app_desc.h"
#include "eh_cp_master_config.h"
#include "eh_common_fw_version.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rpc_ext_v2_evt_data.h"
#if EH_CP_FEAT_GPIO_EXP_READY
#include "driver/gpio.h"
#include "eh_cp_transport_gpio_pin_guard.h"
#endif
#if EH_CP_FEAT_PHY_ANT_READY
#include "esp_phy.h"
#endif
#if EH_CP_FEAT_PEER_DATA_READY
#include "eh_cp_feat_peer_data.h"
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_common_ctx.h"
#include "eh_cp_feat_nw_split_apis.h"
#include "eh_cp_feat_nw_split_events.h"
#endif

#define RESP_FAILURE    -1  /* FAILURE on the protobuf-c path */

static const char *TAG = "ehcp_npb_sys";

/* Same length rule as the protobuf-c path: NUL included when it fits. */
static pb_size_t str_size(const char *s, size_t max)
{
	size_t n = strnlen(s, max);

	return (pb_size_t)(n < max ? n + 1 : max);
}

#if EH_CP_FEAT_NW_SPLIT_READY
esp_err_t eh_cp_npb_req_get_dhcp_dns_status(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_GetDhcpDnsStatus *out = &resp->resp_get_dhcp_dns;
	eh_cp_feat_nw_split_status_t st = {0};

	if (eh_cp_feat_nw_split_get_status(req->req_get_dhcp_dns.iface, &st) != ESP_OK) {
		ESP_LOGE(TAG, "Failed to get DHCP/DNS status from provider");
		out->resp = RESP_FAILURE;
		return ESP_OK;
	}
	out->net_link_up = st.net_link_up;
	out->dhcp_up = st.dhcp_up;
	out->dns_up = st.dns_up;
	out->dns_type = st.dns_type;
	out->dhcp_ip.size = str_size(st.dhcp_ip, sizeof(st.dhcp_ip));
	memcpy(out->dhcp_ip.bytes, st.dhcp_ip, out->dhcp_ip.size);
	out->dhcp_nm.size = str_size(st.dhcp_nm, sizeof(st.dhcp_nm));
	memcpy(out->dhcp_nm.bytes, st.dhcp_nm, out->dhcp_nm.size);
	out->dhcp_gw.size = str_size(st.dhcp_gw, sizeof(st.dhcp_gw));
	memcpy(out->dhcp_gw.bytes, st.dhcp_gw, out->dhcp_gw.size);
	out->dns_ip.size = str_size(st.dns_ip, sizeof(st.dns_ip));
	memcpy(out->dns_ip.bytes, st.dns_ip, out->dns_ip.size);
	ESP_LOGI(TAG, "Fetched IP: %s, NM: %s, GW: %s, DNS IP: %s, Type: %u",
		st.dhcp_ip, st.dhcp_nm, st.dhcp_gw, st.dns_ip, st.dns_type);
	return ESP_OK;
}

/* Copies at most dst_size - 1 bytes, so dst stays NUL-terminated. */
static void copy_ip(char *dst, size_t dst_size, const pb_bytes_array_t *a)
{
	if (a) {
		memcpy(dst, a->bytes, a->size < dst_size - 1 ? a->size : dst_size - 1);
	}
}

esp_err_t eh_cp_npb_req_set_dhcp_dns_status(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_SetDhcpDnsStatus *in = &req->req_set_dhcp_dns;
	char ip[64] = {0}, nm[64] = {0}, gw[64] = {0}, dns[64] = {0};
	uint8_t iface = (uint8_t)in->iface;
	uint8_t dns_type = (uint8_t)in->dns_type;

	ESP_LOGI(TAG, "iface: %u dns_type:%u", iface, dns_type);
	copy_ip(ip, sizeof(ip), in->dhcp_ip);
	copy_ip(nm, sizeof(nm), in->dhcp_nm);
	copy_ip(gw, sizeof(gw), in->dhcp_gw);
	copy_ip(dns, sizeof(dns), in->dns_ip);
	ESP_LOGI(TAG, "Setting network config: IP=%s NM=%s GW=%s DNS=%s", ip, nm, gw, dns);
	if (eh_cp_feat_nw_split_set_config(iface, ip, nm, gw, dns, dns_type) != ESP_OK) {
		ESP_LOGE(TAG, "Failed to set network config");
		resp->resp_set_dhcp_dns.resp = RESP_FAILURE;
	}
	return ESP_OK;
}

#endif
