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

static const char *TAG = "ehcp_npb_sys";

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
