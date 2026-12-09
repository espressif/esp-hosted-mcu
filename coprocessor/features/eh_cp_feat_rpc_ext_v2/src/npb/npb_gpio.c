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

static const char *TAG = "ehcp_npb_sys";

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
