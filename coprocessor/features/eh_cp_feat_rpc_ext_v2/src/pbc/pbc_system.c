/*
 * SPDX-FileCopyrightText: 2021-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_check.h"
#include "esp_app_desc.h"
#include "esp_image_format.h"
#include "eh_common_fw_version.h"
#include "eh_cp_linker_tags.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_rpc.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#if EH_CP_FEAT_SYSTEM_READY
#include "eh_cp_feat_system.h"
#endif
#include "eh_cp.h"
#include "esp_mac.h"
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
static const char* TAG = "mcu_sys_rpc";

_Static_assert(EH_CP_FEATURE_BLUETOOTH == RPC_FEATURE__Feature_Bluetooth &&
	EH_CP_FEATURE_OPENTHREAD_RCP == RPC_FEATURE__Feature_Openthread_Rcp &&
	EH_CP_FEATURE_RF_CERT == RPC_FEATURE__Feature_Rf_Cert &&
	EH_CP_FEATURE_CMD_BT_INIT == RPC_FEATURE_COMMAND__Feature_Command_BT_Init &&
	EH_CP_FEATURE_CMD_QUERY == RPC_FEATURE_COMMAND__Feature_Command_Query &&
	EH_CP_FEATURE_OPT_BT_DEINIT_RELEASE_MEM == RPC_FEATURE_OPTION__Feature_Option_BT_Deinit_Release_Memory &&
	EH_CP_FEATURE_OPT_QUERY_READY == RPC_FEATURE_OPTION__Feature_Option_Query_Ready,
	"feature enums must match rpc_v2.proto");

#define IFACE_MAC_SIZE              8 // 6 for MAC-48, 8 for EIU-64, 2 for EFUSE_EXT

/* OTA state lives in the shared ops (eh_cp_feat_rpc_ext_v2_sys.h). */
esp_err_t req_ota_begin_handler(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespOTABegin, resp_ota_begin,
			RpcReqOTABegin, req_ota_begin,
			rpc__resp__otabegin__init);
	resp_payload->resp = eh_cp_ota_begin();
	return ESP_OK;
}

esp_err_t req_ota_write_handler(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespOTAWrite, resp_ota_write,
			RpcReqOTAWrite, req_ota_write,
			rpc__resp__otawrite__init);
	resp_payload->resp = eh_cp_ota_write(req_payload->ota_data.data, req_payload->ota_data.len);
	return ESP_OK;
}

esp_err_t req_ota_end_handler(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespOTAEnd, resp_ota_end,
			RpcReqOTAEnd, req_ota_end,
			rpc__resp__otaend__init);
	resp_payload->resp = eh_cp_ota_end();
	return ESP_OK;
}

esp_err_t req_ota_activate_handler(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespOTAActivate, resp_ota_activate,
			RpcReqOTAActivate, req_ota_activate,
			rpc__resp__otaactivate__init);
	resp_payload->resp = eh_cp_ota_activate();
	return ESP_OK;
}

/* Function to config heartbeat */
esp_err_t req_config_heartbeat(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespConfigHeartbeat,
			resp_config_heartbeat,
			RpcReqConfigHeartbeat,
			req_config_heartbeat,
			rpc__resp__config_heartbeat__init);

	RPC_RET_FAIL_IF(eh_cp_heartbeat_configure(req_payload->enable, req_payload->duration));

	return ESP_OK;
}

esp_err_t req_get_coprocessor_fw_version(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespGetCoprocessorFwVersion, resp_get_coprocessor_fwversion,
			RpcReqGetCoprocessorFwVersion, req_get_coprocessor_fwversion,
			rpc__resp__get_coprocessor_fw_version__init);

	resp_payload->major1 = PROJECT_VERSION_MAJOR_1;
	resp_payload->minor1 = PROJECT_VERSION_MINOR_1;
	resp_payload->patch1 = PROJECT_VERSION_PATCH_1;
	resp_payload->build = -1;
#ifdef CONFIG_IDF_FIRMWARE_CHIP_ID
	resp_payload->chip_id = CONFIG_IDF_FIRMWARE_CHIP_ID;
#endif
#ifdef CONFIG_IDF_TARGET
	RPC_RESP_COPY_STR(resp_payload->idf_target, CONFIG_IDF_TARGET, strlen(CONFIG_IDF_TARGET));
#endif
	resp_payload->resp = ESP_OK;

	return ESP_OK;
}

esp_err_t req_iface_mac_addr_len_get(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespIfaceMacAddrLenGet, resp_iface_mac_addr_len_get,
			RpcReqIfaceMacAddrLenGet, req_iface_mac_addr_len_get,
			rpc__resp__iface_mac_addr_len_get__init);

	size_t len = esp_mac_addr_len_get(req_payload->type);

	resp_payload->type = req_payload->type;
	resp_payload->len = len;

	return ESP_OK;
}

esp_err_t req_iface_mac_addr_set_get(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespIfaceMacAddrSetGet, resp_iface_mac_addr_set_get,
			RpcReqIfaceMacAddrSetGet, req_iface_mac_addr_set_get,
			rpc__resp__iface_mac_addr_set_get__init);

	// copy the incoming request to the outgoing response
	resp_payload->set = req_payload->set;
	resp_payload->type = req_payload->type;

	// get the expected len based on the type
	size_t len = esp_mac_addr_len_get(req_payload->type);

	if (req_payload->set) {
		// set the interface mac address
		if (req_payload->mac.len) {
			if (req_payload->mac.len == len) {
				RPC_RET_FAIL_IF(esp_iface_mac_addr_set(req_payload->mac.data, req_payload->type));
				// copy the mac address that was set in the response
				RPC_RESP_COPY_BYTES_SRC_UNCHECKED(resp_payload->mac, req_payload->mac.data, len);
			} else {
				ESP_LOGE(TAG, "expected mac length %" PRIu16 ", but got %" PRIu16, len, req_payload->mac.len);
				resp_payload->resp = ESP_ERR_INVALID_ARG;
			}
		} else {
			// no mac data provided
			ESP_LOGE(TAG, "error: set iface mac address without mac data");
			resp_payload->resp = ESP_ERR_INVALID_ARG;
		}
	} else {
		// get the interface mac address
		uint8_t iface_mac[IFACE_MAC_SIZE] = {0};
		RPC_RET_FAIL_IF(esp_read_mac(iface_mac, req_payload->type));

		RPC_RESP_COPY_BYTES_SRC_UNCHECKED(resp_payload->mac, iface_mac, len);
	}

	return ESP_OK;
}

esp_err_t req_feature_control(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespFeatureControl, resp_feature_control,
			RpcReqFeatureControl, req_feature_control,
			rpc__resp__feature_control__init);

	// copy the incoming request to the outgoing response
	resp_payload->feature = req_payload->feature;
	resp_payload->command = req_payload->command;
	resp_payload->option  = req_payload->option;

	resp_payload->resp = eh_cp_feature_control(req_payload->feature,
			req_payload->command, req_payload->option);
	return ESP_OK;
}

esp_err_t req_app_get_desc(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE_SIMPLE(RpcRespAppGetDesc, resp_app_get_desc,
			RpcReqAppGetDesc, req_app_get_desc,
			rpc__resp__app_get_desc__init);

	EspAppDesc *p_c;
	const esp_app_desc_t *app_desc;

	RPC_ALLOC_ELEMENT(EspAppDesc, resp_payload->app_desc, esp_app_desc__init);
	p_c = resp_payload->app_desc;

	app_desc = esp_app_get_description();
	if (app_desc) {
		p_c->magic_word = app_desc->magic_word;
		RPC_RESP_COPY_STR(p_c->project_name, app_desc->project_name, sizeof(app_desc->project_name));
		RPC_RESP_COPY_STR(p_c->version, app_desc->version, sizeof(app_desc->version));
		RPC_RESP_COPY_STR(p_c->idf_ver, app_desc->idf_ver, sizeof(app_desc->idf_ver));
		/* Lets the host identify the CP image. */
		RPC_RESP_COPY_BYTES(p_c->app_elf_sha256, app_desc->app_elf_sha256, sizeof(app_desc->app_elf_sha256));
#if EH_CP_ALLOW_FULL_APP_DESC
		p_c->secure_version = app_desc->secure_version;

		RPC_RESP_COPY_STR(p_c->time, app_desc->time, sizeof(app_desc->time));
		RPC_RESP_COPY_STR(p_c->date, app_desc->date, sizeof(app_desc->date));

#if EH_CP_GOT_EFUSE_BLK_REV_APP_DESC
		p_c->min_efuse_blk_rev_full = app_desc->min_efuse_blk_rev_full;
		p_c->max_efuse_blk_rev_full = app_desc->max_efuse_blk_rev_full;
#endif
#if EH_CP_GOT_MMU_PAGE_SIZE_APP_DESC
		p_c->mmu_page_size          = app_desc->mmu_page_size;
#endif
#endif
	} else {
		resp_payload->resp = ESP_FAIL;
	}
err:
	return ESP_OK;
}

#endif
