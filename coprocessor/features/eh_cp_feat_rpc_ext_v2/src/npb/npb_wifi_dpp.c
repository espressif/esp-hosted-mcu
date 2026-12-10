/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#include "esp_eap_client.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#include "esp_wifi_he.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
#include "esp_dpp.h"
#endif

static const char *TAG = "ehcp_npb_wifi_ext";

#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_init(npb_Rpc *req, npb_Rpc *resp)
{
	if (req->req_supp_dpp_init.cb) {
		ESP_LOGE(TAG, "dpp init with callback NOT supported");
		resp->resp_supp_dpp_init.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	ESP_LOGI(TAG, "dpp init WITHOUT callback");
#if EH_CP_WIFI_SUPP_DPP
	resp->resp_supp_dpp_init.resp = esp_supp_dpp_init(NULL);
#else
	resp->resp_supp_dpp_init.resp = esp_supp_dpp_init();
#endif
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_supp_dpp_deinit(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_supp_dpp_deinit.resp = esp_supp_dpp_deinit();
	return ESP_OK;
}

/* NUL-terminated copy, or NULL for an absent or empty field (IDF fails on an
 * empty key) or when copying fails, which *nomem reports. */
static char *dup_cstr(const pb_bytes_array_t *a, bool *nomem)
{
	char *s;

	if (!a || !a->size || a->bytes[0] == '\0') {
		return NULL;
	}
	s = calloc(1, a->size + 1);
	if (!s) {
		*nomem = true;
		return NULL;
	}
	memcpy(s, a->bytes, a->size);
	return s;
}

esp_err_t eh_cp_npb_req_supp_dpp_bootstrap_gen(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_SuppDppBootstrapGen *in = &req->req_supp_dpp_bootstrap_gen;
	bool nomem = false;
	char *chan = dup_cstr(in->chan_list, &nomem);
	char *key = dup_cstr(in->key, &nomem);
	char *info = dup_cstr(in->info, &nomem);
	esp_err_t ret = ESP_OK;

	if (nomem) {
		ret = ESP_ERR_NO_MEM;
	} else {
		resp->resp_supp_dpp_bootstrap_gen.resp =
			esp_supp_dpp_bootstrap_gen(chan ? chan : "", in->type, key, info);
	}
	free(chan);
	free(key);
	free(info);
	return ret;
}

esp_err_t eh_cp_npb_req_supp_dpp_start_listen(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_supp_dpp_start_listen.resp = esp_supp_dpp_start_listen();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_supp_dpp_stop_listen(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_supp_dpp_stop_listen.resp = esp_supp_dpp_stop_listen();
	return ESP_OK;
}

#endif
