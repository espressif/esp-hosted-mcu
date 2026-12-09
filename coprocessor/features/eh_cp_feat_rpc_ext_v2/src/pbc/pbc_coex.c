/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_CP_EXT_COEX_READY
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_transport_gpio_pin_guard.h"
#include "esp_coexist.h"
#include "driver/gpio.h"
#include "esp_log.h"
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_CP_EXT_COEX_READY
static const char *TAG = "rpc_ext_coex";

_Static_assert(EH_CP_EXT_COEX_SET_GPIO_PIN == RPC__EXT_COEX_CMD__SetGpioPin &&
	EH_CP_EXT_COEX_DISABLE == RPC__EXT_COEX_CMD__Disable &&
	EH_CP_EXT_COEX_SET_WORK_MODE == RPC__EXT_COEX_CMD__SetWorkMode &&
	EH_CP_EXT_COEX_SET_GRANT_DELAY == RPC__EXT_COEX_CMD__SetGrantDelay &&
	EH_CP_EXT_COEX_SET_VALIDATE_HIGH == RPC__EXT_COEX_CMD__SetValidateHigh,
	"ext coex commands must match rpc_v2.proto");

esp_err_t req_ext_coex(Rpc *req, Rpc *resp, void *priv_data)
{
    RPC_TEMPLATE(RpcRespExtCoex, resp_ext_coex,
            RpcReqExtCoex, req_ext_coex,
            rpc__resp__ext_coex__init);

    const eh_cp_ext_coex_req_t r = {
        .cmd = req_payload->cmd,
        .wire_type = req_payload->set_gpio_wire_type,
        .request_pin = req_payload->set_gpio_request_pin,
        .priority_pin = req_payload->set_gpio_priority_pin,
        .grant_pin = req_payload->set_gpio_grant_pin,
        .tx_line_pin = req_payload->set_gpio_tx_line_pin,
        .work_mode = req_payload->set_work_mode,
        .grant_delay_us = req_payload->set_grant_delay_us,
        .validate_high = req_payload->set_validate_high,
    };
    resp_payload->resp = eh_cp_ext_coex(&r);
    return ESP_OK;
}

#endif
#endif
