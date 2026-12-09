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
