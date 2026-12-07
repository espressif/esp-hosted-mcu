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

#define RESP_FAIL       1   /* resp of the protobuf-c RPC_RET_FAIL_IF(cond) */
#define RESP_FAILURE    -1  /* FAILURE on the protobuf-c path */
#define IFACE_MAC_SIZE  8   /* 6 for MAC-48, 8 for EUI-64 */

static const char *TAG = "ehcp_npb_sys";

_Static_assert(EH_CP_FEATURE_BLUETOOTH == npb_RpcFeature_Feature_Bluetooth &&
	EH_CP_FEATURE_OPENTHREAD_RCP == npb_RpcFeature_Feature_Openthread_Rcp &&
	EH_CP_FEATURE_RF_CERT == npb_RpcFeature_Feature_Rf_Cert &&
	EH_CP_FEATURE_CMD_BT_INIT == npb_RpcFeatureCommand_Feature_Command_BT_Init &&
	EH_CP_FEATURE_CMD_QUERY == npb_RpcFeatureCommand_Feature_Command_Query &&
	EH_CP_FEATURE_OPT_BT_DEINIT_RELEASE_MEM == npb_RpcFeatureOption_Feature_Option_BT_Deinit_Release_Memory &&
	EH_CP_FEATURE_OPT_QUERY_READY == npb_RpcFeatureOption_Feature_Option_Query_Ready &&
	EH_RPC_V2_EVT_MEM_MONITOR == npb_RpcId_Event_MemMonitor,
	"shared ids must match rpc_v2.proto");

/* Same length rule as the protobuf-c path: NUL included when it fits. */
static pb_size_t str_size(const char *s, size_t max)
{
	size_t n = strnlen(s, max);

	return (pb_size_t)(n < max ? n + 1 : max);
}

esp_err_t eh_cp_npb_req_ota_begin(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_ota_begin.resp = eh_cp_ota_begin();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_ota_write(npb_Rpc *req, npb_Rpc *resp)
{
	const pb_bytes_array_t *d = req->req_ota_write.ota_data;

	/* d is the decoded chunk; written as is, no further copy */
	resp->resp_ota_write.resp = eh_cp_ota_write(d ? d->bytes : NULL, d ? d->size : 0);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_ota_end(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_ota_end.resp = eh_cp_ota_end();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_ota_activate(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_ota_activate.resp = eh_cp_ota_activate();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_config_heartbeat(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_config_heartbeat.resp = eh_cp_heartbeat_configure(
		req->req_config_heartbeat.enable, req->req_config_heartbeat.duration);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_get_coprocessor_fw_version(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_GetCoprocessorFwVersion *out = &resp->resp_get_coprocessor_fwversion;

	out->major1 = PROJECT_VERSION_MAJOR_1;
	out->minor1 = PROJECT_VERSION_MINOR_1;
	out->patch1 = PROJECT_VERSION_PATCH_1;
	out->build = -1;
#ifdef CONFIG_IDF_FIRMWARE_CHIP_ID
	out->chip_id = CONFIG_IDF_FIRMWARE_CHIP_ID;
#endif
#ifdef CONFIG_IDF_TARGET
	/* protobuf-c sent strlen bytes, no NUL */
	_Static_assert(sizeof(CONFIG_IDF_TARGET) - 1 <= sizeof(out->idf_target.bytes), "idf_target");
	out->idf_target.size = (pb_size_t)strlen(CONFIG_IDF_TARGET);
	memcpy(out->idf_target.bytes, CONFIG_IDF_TARGET, out->idf_target.size);
#endif
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_iface_mac_addr_len_get(npb_Rpc *req, npb_Rpc *resp)
{
	uint32_t type = req->req_iface_mac_addr_len_get.type;

	resp->resp_iface_mac_addr_len_get.type = type;
	resp->resp_iface_mac_addr_len_get.len = esp_mac_addr_len_get(type);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_iface_mac_addr_set_get(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_IfaceMacAddrSetGet *in = &req->req_iface_mac_addr_set_get;
	npb_Rpc_Resp_IfaceMacAddrSetGet *out = &resp->resp_iface_mac_addr_set_get;
	size_t len = esp_mac_addr_len_get(in->type);
	uint8_t mac[IFACE_MAC_SIZE] = {0};

	out->set = in->set;
	out->type = in->type;
	if (len > sizeof(mac)) {
		out->resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	if (in->set) {
		if (!in->mac || !in->mac->size) {
			ESP_LOGE(TAG, "error: set iface mac address without mac data");
			out->resp = ESP_ERR_INVALID_ARG;
			return ESP_OK;
		}
		if (in->mac->size != len) {
			ESP_LOGE(TAG, "expected mac length %u, but got %u",
				(unsigned)len, (unsigned)in->mac->size);
			out->resp = ESP_ERR_INVALID_ARG;
			return ESP_OK;
		}
		memcpy(mac, in->mac->bytes, len);
		out->resp = esp_iface_mac_addr_set(mac, in->type);
	} else {
		out->resp = esp_read_mac(mac, in->type);
	}
	if (!out->resp) {
		out->mac.size = (pb_size_t)len;
		memcpy(out->mac.bytes, mac, len);
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_feature_control(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_FeatureControl *in = &req->req_feature_control;
	npb_Rpc_Resp_FeatureControl *out = &resp->resp_feature_control;

	out->feature = in->feature;
	out->command = in->command;
	out->option = in->option;
	out->resp = eh_cp_feature_control(in->feature, in->command, in->option);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_app_get_desc(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_AppGetDesc *out = &resp->resp_app_get_desc;
	npb_esp_app_desc *c = &out->app_desc;
	const esp_app_desc_t *a = esp_app_get_description();

	out->has_app_desc = true;
	if (!a) {
		out->resp = ESP_FAIL;
		return ESP_OK;
	}
	c->magic_word = a->magic_word;
	c->project_name.size = str_size(a->project_name, sizeof(a->project_name));
	memcpy(c->project_name.bytes, a->project_name, c->project_name.size);
	c->version.size = str_size(a->version, sizeof(a->version));
	memcpy(c->version.bytes, a->version, c->version.size);
	c->idf_ver.size = str_size(a->idf_ver, sizeof(a->idf_ver));
	memcpy(c->idf_ver.bytes, a->idf_ver, c->idf_ver.size);
	/* Lets the host identify the CP image. */
	c->app_elf_sha256.size = sizeof(a->app_elf_sha256);
	memcpy(c->app_elf_sha256.bytes, a->app_elf_sha256, sizeof(a->app_elf_sha256));
#if EH_CP_ALLOW_FULL_APP_DESC
	c->secure_version = a->secure_version;
	c->time.size = str_size(a->time, sizeof(a->time));
	memcpy(c->time.bytes, a->time, c->time.size);
	c->date.size = str_size(a->date, sizeof(a->date));
	memcpy(c->date.bytes, a->date, c->date.size);
#if EH_CP_GOT_EFUSE_BLK_REV_APP_DESC
	c->min_efuse_blk_rev_full = a->min_efuse_blk_rev_full;
	c->max_efuse_blk_rev_full = a->max_efuse_blk_rev_full;
#endif
#if EH_CP_GOT_MMU_PAGE_SIZE_APP_DESC
	c->mmu_page_size = a->mmu_page_size;
#endif
#endif
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_set_context(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_SetContext *in = &req->req_set_context;
	npb_Rpc_Resp_SetContext *out = &resp->resp_set_context;

	out->type = in->type;
	switch (in->type) {
#if EH_CP_FEAT_NW_SPLIT_READY
	case EH_CTX_NW_SPLIT_IP_OWNER: {
		size_t n = 0;

		out->resp = eh_cp_ctx_nw_split_ip_owner(in->data ? in->data->bytes : NULL,
				in->data ? in->data->size : 0,
				out->data.bytes, sizeof(out->data.bytes), &n);
		out->data.size = (pb_size_t)n;
		break;
	}
#endif
	default:
		ESP_LOGW(TAG, "context type %" PRIu32 " not supported", in->type);
		out->resp = ESP_ERR_NOT_SUPPORTED;
		break;
	}
	return ESP_OK;
}

#if EH_CP_FEAT_PEER_DATA_READY
esp_err_t eh_cp_npb_req_custom_rpc(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_CustomRpc *in = &req->req_custom_rpc;
	const pb_bytes_array_t *d = in->data;

	/* the decoded data is handed over in place */
	eh_cp_feat_peer_data_dispatch(in->custom_msg_id, d ? d->bytes : NULL, d ? d->size : 0);
	resp->resp_custom_rpc.custom_msg_id = in->custom_msg_id;
	return ESP_OK;
}
#endif

#if EH_CP_FEAT_CP_EXT_COEX_READY
esp_err_t eh_cp_npb_req_ext_coex(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_ExtCoex *in = &req->req_ext_coex;
	const eh_cp_ext_coex_req_t r = {
		.cmd = in->cmd,
		.wire_type = in->set_gpio_wire_type,
		.request_pin = in->set_gpio_request_pin,
		.priority_pin = in->set_gpio_priority_pin,
		.grant_pin = in->set_gpio_grant_pin,
		.tx_line_pin = in->set_gpio_tx_line_pin,
		.work_mode = in->set_work_mode,
		.grant_delay_us = in->set_grant_delay_us,
		.validate_high = in->set_validate_high,
	};

	_Static_assert(EH_CP_EXT_COEX_SET_GPIO_PIN == npb_Rpc_ExtCoexCmd_SetGpioPin &&
		EH_CP_EXT_COEX_SET_VALIDATE_HIGH == npb_Rpc_ExtCoexCmd_SetValidateHigh,
		"ext coex commands must match rpc_v2.proto");
	resp->resp_ext_coex.resp = eh_cp_ext_coex(&r);
	return ESP_OK;
}
#endif

#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
esp_err_t eh_cp_npb_req_mem_monitor(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_MemMonitor *in = &req->req_mem_monitor;
	npb_Rpc_Resp_MemMonitor *out = &resp->resp_mem_monitor;
	eh_cp_mem_monitor_stats_t st = {0};
	const eh_cp_mem_monitor_req_t r = {
		.config = in->config,
		.report_always = in->report_always,
		.interval_sec = in->interval_sec,
		.have_thresholds = in->has_internal && in->has_external,
		.int_dma = in->internal.threshold_mem_dma,
		.int_8bit = in->internal.threshold_mem_8bit,
		.ext_dma = in->external.threshold_mem_dma,
		.ext_8bit = in->external.threshold_mem_8bit,
	};

	_Static_assert(EH_CP_MEM_MONITOR_ENABLE == npb_Rpc_MemMonitorConfig_MEMMONITOR_ENABLE &&
		EH_CP_MEM_MONITOR_DISABLE == npb_Rpc_MemMonitorConfig_MEMMONITOR_DISABLE,
		"mem monitor config must match rpc_v2.proto");
	out->resp = eh_cp_mem_monitor(&r, &st);
	if (out->resp) {
		return ESP_OK;
	}
	out->config = in->config;
	out->report_always = st.report_always;
	out->interval_sec = st.interval_sec;
	out->curr_total_heap_size = st.total_free;
	out->has_curr_internal = true;
	out->curr_internal.has_mem_dma = true;
	out->curr_internal.mem_dma.free_size = st.int_dma_free;
	out->curr_internal.mem_dma.largest_free_block = st.int_dma_largest;
	out->curr_internal.has_mem_8bit = true;
	out->curr_internal.mem_8bit.free_size = st.int_8bit_free;
	out->curr_internal.mem_8bit.largest_free_block = st.int_8bit_largest;
	out->has_curr_external = true;
	out->curr_external.has_mem_dma = true;
	out->curr_external.mem_dma.free_size = st.ext_dma_free;
	out->curr_external.mem_dma.largest_free_block = st.ext_dma_largest;
	out->curr_external.has_mem_8bit = true;
	out->curr_external.mem_8bit.free_size = st.ext_8bit_free;
	out->curr_external.mem_8bit.largest_free_block = st.ext_8bit_largest;
	return ESP_OK;
}
#endif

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

#if EH_CP_FEAT_GPIO_EXP_READY
static bool pin_ok(int32_t pin)
{
	return eh_cp_transport_gpio_pin_guard_is_eligible((gpio_num_t)pin);
}

esp_err_t eh_cp_npb_req_gpio_config(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_GpioConfig *in = &req->req_gpio_config;
	gpio_config_t c = {0};

	if (!in->has_config) {
		resp->resp_gpio_config.resp = RESP_FAIL;
		return ESP_OK;
	}
	c.mode = in->config.mode;
	c.pull_up_en = in->config.pull_up_en;
	c.pull_down_en = in->config.pull_down_en;
	c.intr_type = in->config.intr_type;
	c.pin_bit_mask = in->config.pin_bit_mask;
	if (c.intr_type != GPIO_INTR_DISABLE) {
		ESP_LOGE(TAG, "ISR is not supported from slave yet. please contact through github issues, if needed.");
		resp->resp_gpio_config.resp = ESP_ERR_NOT_SUPPORTED;
		return ESP_OK;
	}
	for (int pin = 0; pin < GPIO_NUM_MAX; ++pin) {
		if ((c.pin_bit_mask & (1ULL << pin)) && !pin_ok(pin)) {
			ESP_LOGE(TAG, "GPIO %d reserved by transport", pin);
			resp->resp_gpio_config.resp = ESP_ERR_INVALID_ARG;
			return ESP_OK;
		}
	}
	resp->resp_gpio_config.resp = gpio_config(&c);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_reset_pin(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_reset_pin.gpio_num;

	resp->resp_gpio_reset.resp = pin_ok(pin) ? gpio_reset_pin(pin) : ESP_ERR_INVALID_ARG;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_set_level(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_set_level.gpio_num;

	resp->resp_gpio_set_level.resp = pin_ok(pin) ?
		gpio_set_level(pin, req->req_gpio_set_level.level) : ESP_ERR_INVALID_ARG;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_get_level(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_get_level.gpio_num;

	if (!pin_ok(pin)) {
		resp->resp_gpio_get_level.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	resp->resp_gpio_get_level.level = gpio_get_level(pin);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_set_direction(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_set_direction.gpio_num;

	resp->resp_gpio_set_direction.resp = pin_ok(pin) ?
		gpio_set_direction(pin, (gpio_mode_t)req->req_gpio_set_direction.mode) : ESP_ERR_INVALID_ARG;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_input_enable(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_input_enable.gpio_num;

	resp->resp_gpio_input_enable.resp = pin_ok(pin) ? gpio_input_enable(pin) : ESP_ERR_INVALID_ARG;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_gpio_set_pull_mode(npb_Rpc *req, npb_Rpc *resp)
{
	int32_t pin = req->req_gpio_set_pull_mode.gpio_num;

	resp->resp_gpio_set_pull_mode.resp = pin_ok(pin) ?
		gpio_set_pull_mode(pin, (gpio_pull_mode_t)req->req_gpio_set_pull_mode.pull) : ESP_ERR_INVALID_ARG;
	return ESP_OK;
}
#endif

#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_set_gpio(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetAntGpio *in = &req->req_wifi_set_ant_gpio;
	eh_cp_ant_gpio_req_t r = {0};

	_Static_assert(sizeof(in->config.gpio_cfgs) / sizeof(in->config.gpio_cfgs[0]) ==
		EH_CP_PHY_ANT_GPIO_SLOTS + 1, "max_count in rpc_v2.options");
	if (!in->has_config) {
		resp->resp_wifi_set_ant_gpio.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	r.n = in->config.gpio_cfgs_count;
	for (size_t i = 0; i < r.n; i++) {
		r.slot[i].select = in->config.gpio_cfgs[i].gpio_select;
		r.slot[i].num = in->config.gpio_cfgs[i].gpio_num;
	}
	resp->resp_wifi_set_ant_gpio.resp = eh_cp_phy_ant_set_gpio(&r);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_get_gpio(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetAntGpio *out = &resp->resp_wifi_get_ant_gpio;
	esp_phy_ant_gpio_config_t cfg = {0};

	out->resp = esp_phy_get_ant_gpio(&cfg);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_config = true;
	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		out->config.gpio_cfgs[i].gpio_select = cfg.gpio_cfg[i].gpio_select;
		out->config.gpio_cfgs[i].gpio_num = cfg.gpio_cfg[i].gpio_num;
	}
	out->config.gpio_cfgs_count = EH_CP_PHY_ANT_GPIO_SLOTS;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_set(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetAnt *in = &req->req_wifi_set_ant;

	/* The 4-bit fields would truncate silently. */
	if (!in->has_config || in->config.enabled_ant0 > 0xF || in->config.enabled_ant1 > 0xF) {
		resp->resp_wifi_set_ant.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	esp_phy_ant_config_t cfg = {
		.rx_ant_mode    = (esp_phy_ant_mode_t)in->config.rx_ant_mode,
		.rx_ant_default = (esp_phy_ant_t)in->config.rx_ant_default,
		.tx_ant_mode    = (esp_phy_ant_mode_t)in->config.tx_ant_mode,
		.enabled_ant0   = in->config.enabled_ant0,
		.enabled_ant1   = in->config.enabled_ant1,
	};
	resp->resp_wifi_set_ant.resp = esp_phy_set_ant(&cfg);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_get(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetAnt *out = &resp->resp_wifi_get_ant;
	esp_phy_ant_config_t cfg = {0};

	out->resp = esp_phy_get_ant(&cfg);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_config = true;
	out->config.rx_ant_mode = cfg.rx_ant_mode;
	out->config.rx_ant_default = cfg.rx_ant_default;
	out->config.tx_ant_mode = cfg.tx_ant_mode;
	out->config.enabled_ant0 = cfg.enabled_ant0;
	out->config.enabled_ant1 = cfg.enabled_ant1;
	return ESP_OK;
}
#endif

#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
esp_err_t eh_cp_npb_req_bt_set_tx_power(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_BtSetTxPower *in = &req->req_bt_set_tx_power;

	resp->resp_bt_set_tx_power.resp = eh_cp_bt_set_tx_power(in->enhanced, in->type,
			in->handle, in->level);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_bt_get_tx_power(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_BtGetTxPower *in = &req->req_bt_get_tx_power;
	uint32_t level;

	resp->resp_bt_get_tx_power.resp = eh_cp_bt_get_tx_power(in->enhanced, in->type,
			in->handle, &level);
	resp->resp_bt_get_tx_power.level = level;
	return ESP_OK;
}
#endif

#if EH_CP_FEAT_RF_CERT_READY
esp_err_t eh_cp_npb_req_phy_get_rx_result(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_PhyGetRxResult *out = &resp->resp_phy_get_rx_result;
	eh_cp_rf_rx_result_t r = {0};

	out->resp = eh_cp_rf_get_rx_result(&r);
	if (!out->resp) {
		out->rx_correct_count = r.correct;
		out->rx_rssi = r.rssi;
		out->rx_total_count = r.total;
		out->rx_result_flag = r.flag;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_cmd_stop(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_cmd_stop.resp = eh_cp_rf_cmd_stop(req->req_phy_cmd_stop.value);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_wifi_tx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifiTx *in = &req->req_phy_wifi_tx;

	resp->resp_phy_wifi_tx.resp = eh_cp_rf_wifi_tx(in->chan, in->rate, in->backoff,
			in->length_byte, in->packet_delay, in->packet_num);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_wifi_rx(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_wifi_rx.resp = eh_cp_rf_wifi_rx(req->req_phy_wifi_rx.chan,
			req->req_phy_wifi_rx.rate);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_wifi_tx_tone(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifiTxTone *in = &req->req_phy_wifi_tx_tone;

	resp->resp_phy_wifi_tx_tone.resp = eh_cp_rf_wifi_tx_tone(in->start, in->chan, in->backoff);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_tx_contin_en(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_tx_contin_en.resp = eh_cp_rf_tx_contin_en(req->req_phy_tx_contin_en.contin_en);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_cbw40m_en(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_cbw40m_en.resp = eh_cp_rf_cbw40m_en(req->req_phy_cbw40m_en.en);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_HE
esp_err_t eh_cp_npb_req_phy_wifi_11ax_tx_set(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifi11axTxSet *in = &req->req_phy_wifi_11ax_tx_set;

	resp->resp_phy_wifi_11ax_tx_set.resp = eh_cp_rf_wifi_11ax_tx_set(in->he_format, in->pe,
			in->giltf_num, in->ru_index);
	return ESP_OK;
}
#endif
#endif

#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t eh_cp_npb_req_phy_ble_tx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBleTx *in = &req->req_phy_ble_tx;

	resp->resp_phy_ble_tx.resp = eh_cp_rf_ble_tx(in->txpwr, in->chan, in->len,
			in->data_type, in->syncw, in->rate, in->tx_num);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ble_rx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBleRx *in = &req->req_phy_ble_rx;

	resp->resp_phy_ble_rx.resp = eh_cp_rf_ble_rx(in->chan, in->syncw, in->rate);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_bt_tx_tone(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBtTxTone *in = &req->req_phy_bt_tx_tone;

	resp->resp_phy_bt_tx_tone.resp = eh_cp_rf_bt_tx_tone(in->start, in->chan, in->power);
	return ESP_OK;
}
#endif
#endif /* EH_CP_FEAT_RF_CERT_READY */
