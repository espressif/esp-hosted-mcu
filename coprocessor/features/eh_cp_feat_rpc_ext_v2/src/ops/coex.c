/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "eh_cp_master_config.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rpc_ext_v2_evt_data.h"
#if EH_CP_FEAT_CP_EXT_COEX_READY || EH_CP_FEAT_PHY_ANT_READY
#include "eh_cp_transport_gpio_pin_guard.h"
#include "driver/gpio.h"
#endif
#if EH_CP_FEAT_CP_EXT_COEX_READY
#include "esp_coexist.h"
#endif
#if EH_CP_FEAT_RF_CERT_READY
#include "eh_cp_feat_rf_cert.h"
#include "esp_phy_cert_test.h"
#endif
#if EH_CP_FEAT_PHY_ANT_READY
#include "esp_phy.h"
#include "esp_private/esp_gpio_reserve.h"
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
#include "eh_cp_feat_bt_core.h"
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_common_ctx.h"
#include "eh_cp_feat_nw_split_apis.h"
#endif

static const char *TAG = "ehcp_hw";

#if EH_CP_FEAT_CP_EXT_COEX_READY
static bool s_extern_coex_on = false;

int eh_cp_ext_coex(const eh_cp_ext_coex_req_t *r)
{
#if defined(CONFIG_EXTERNAL_COEX_ENABLE) || defined(CONFIG_ESP_COEX_EXTERNAL_COEXIST_ENABLE)
	esp_err_t ret;

	switch (r->cmd) {
	case EH_CP_EXT_COEX_SET_GPIO_PIN: {
		esp_external_coex_gpio_set_t pins = {
			.request = (gpio_num_t)r->request_pin,
			.priority = (gpio_num_t)r->priority_pin,
			.grant = (gpio_num_t)r->grant_pin,
			.tx_line = (gpio_num_t)r->tx_line_pin,
		};
		gpio_num_t list[] = { pins.request, pins.priority, pins.grant, pins.tx_line };

		if (r->wire_type > EXTERNAL_COEXIST_WIRE_4) {
			return ESP_ERR_INVALID_ARG;
		}
		for (int i = 0; i < 4; i++) {
			if (list[i] < 0 || list[i] == GPIO_NUM_NC) {
				continue;
			}
			if (!eh_cp_transport_gpio_pin_guard_is_eligible(list[i])) {
				ESP_LOGE(TAG, "GPIO %d reserved by transport", (int)list[i]);
				return ESP_ERR_INVALID_ARG;
			}
		}
		ret = esp_enable_extern_coex_gpio_pin((external_coex_wire_t)r->wire_type, pins);
		if (!ret) {
			s_extern_coex_on = true;
		}
		return ret;
	}
	case EH_CP_EXT_COEX_DISABLE:
		if (!s_extern_coex_on) {
			return ESP_ERR_INVALID_STATE;
		}
		ret = esp_disable_extern_coex_gpio_pin();
		if (!ret) {
			s_extern_coex_on = false;
		}
		return ret;
	case EH_CP_EXT_COEX_SET_WORK_MODE:
		return esp_external_coex_set_work_mode((esp_extern_coex_work_mode_t)r->work_mode);
#if defined(SOC_EXTERNAL_COEX_ADVANCE) && SOC_EXTERNAL_COEX_ADVANCE
	case EH_CP_EXT_COEX_SET_GRANT_DELAY:
		return esp_external_coex_set_grant_delay((uint8_t)r->grant_delay_us);
	case EH_CP_EXT_COEX_SET_VALIDATE_HIGH:
		return esp_external_coex_set_validate_high(r->validate_high);
#else
	case EH_CP_EXT_COEX_SET_GRANT_DELAY:
	case EH_CP_EXT_COEX_SET_VALIDATE_HIGH:
		return ESP_ERR_NOT_SUPPORTED;
#endif
	default:
		return ESP_ERR_INVALID_ARG;
	}
#else
	return ESP_ERR_NOT_SUPPORTED;
#endif
}

#endif
