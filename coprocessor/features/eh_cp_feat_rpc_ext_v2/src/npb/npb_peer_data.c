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
