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

#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t req_supp_dpp_init(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqSuppDppInit *req_payload = req->req_supp_dpp_init;
	RpcRespSuppDppInit *resp_payload = resp->resp_supp_dpp_init;

	if (req_payload->cb) {
		ESP_LOGE(TAG, "dpp init with callback NOT supported");
		resp_payload->resp = ESP_ERR_INVALID_ARG;
	} else {
		// init without callback
		ESP_LOGI(TAG, "dpp init WITHOUT callback");
		/*
		 * esp_supp_dpp_init() parameters different
		 * between ESP-IDF v5.5 and v6.0 and above
		 */
#if EH_CP_WIFI_SUPP_DPP
		RPC_RET_FAIL_IF(esp_supp_dpp_init(NULL));
#else
		RPC_RET_FAIL_IF(esp_supp_dpp_init());
#endif
	}
	return ESP_OK;
}

esp_err_t req_supp_dpp_deinit(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespSuppDppDeinit *resp_payload = resp->resp_supp_dpp_deinit;

	RPC_RET_FAIL_IF(esp_supp_dpp_deinit());

	return ESP_OK;
}

/* Each string arrives as bytes, with or without its NUL depending on the host
 * version. IDF reads them as C strings: copy and terminate. An empty string
 * counts as absent: IDF fails on an empty key. */
static char *dpp_cstr(const ProtobufCBinaryData *b, bool *nomem)
{
	char *s;

	if (!b->len || b->data[0] == '\0') {
		return NULL;
	}
	s = calloc(1, b->len + 1);
	if (!s) {
		*nomem = true;
		return NULL;
	}
	memcpy(s, b->data, b->len);
	return s;
}

esp_err_t req_supp_dpp_bootstrap_gen(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqSuppDppBootstrapGen *req_payload = req->req_supp_dpp_bootstrap_gen;
	RpcRespSuppDppBootstrapGen *resp_payload = resp->resp_supp_dpp_bootstrap_gen;

	bool nomem = false;
	char *chan_list = dpp_cstr(&req_payload->chan_list, &nomem);
	char *key = dpp_cstr(&req_payload->key, &nomem);
	char *info = dpp_cstr(&req_payload->info, &nomem);
	int ret;

	if (nomem) {
		free(chan_list);
		free(key);
		free(info);
		return ESP_ERR_NO_MEM;
	}
	ret = esp_supp_dpp_bootstrap_gen(chan_list ? chan_list : "", req_payload->type, key, info);
	if (ret) {
		resp_payload->resp = ret;
		ESP_LOGE(TAG, "%s:%u failed [%d]", __func__,__LINE__, ret);
	}
	free(chan_list);
	free(key);
	free(info);
	return ESP_OK;
}

esp_err_t req_supp_dpp_start_listen(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespSuppDppStartListen *resp_payload = resp->resp_supp_dpp_start_listen;

	RPC_RET_FAIL_IF(esp_supp_dpp_start_listen());

	return ESP_OK;
}

esp_err_t req_supp_dpp_stop_listen(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcRespSuppDppStopListen *resp_payload = resp->resp_supp_dpp_stop_listen;

	RPC_RET_FAIL_IF(esp_supp_dpp_stop_listen());

	return ESP_OK;
}

#endif
#endif
#endif
