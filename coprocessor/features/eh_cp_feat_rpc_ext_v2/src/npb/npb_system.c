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
