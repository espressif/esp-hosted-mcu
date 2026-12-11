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

#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
static esp_err_t tx_power_args_check(bool enhanced, uint32_t type, uint32_t handle)
{
	if (!enhanced) {
		return type < ESP_BLE_PWR_TYPE_NUM ? ESP_OK : ESP_ERR_INVALID_ARG;
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	if (type >= ESP_BLE_ENHANCED_PWR_TYPE_MAX) {
		return ESP_ERR_NOT_SUPPORTED;
	}
	return handle <= UINT16_MAX ? ESP_OK : ESP_ERR_INVALID_ARG;
#else
	(void)handle;
	return ESP_ERR_NOT_SUPPORTED;
#endif
}

int eh_cp_bt_set_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t level)
{
	esp_err_t ret = tx_power_args_check(enhanced, type, handle);

	if (ret == ESP_OK && level > UINT8_MAX) {
		ret = ESP_ERR_INVALID_ARG;
	}
	if (ret == ESP_OK && !enhanced) {
		ret = eh_cp_bt_tx_power_set((esp_ble_power_type_t)type, (eh_power_level_t)level);
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	else if (ret == ESP_OK) {
		ret = eh_cp_bt_tx_power_set_enhanced((esp_ble_enhanced_power_type_t)type,
				(uint16_t)handle, (eh_power_level_t)level);
	}
#endif
	return ret;
}

int eh_cp_bt_get_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t *level)
{
	esp_err_t ret = tx_power_args_check(enhanced, type, handle);

	*level = EH_PWR_LVL_INVALID;
	if (ret == ESP_OK && !enhanced) {
		*level = eh_cp_bt_tx_power_get((esp_ble_power_type_t)type);
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	else if (ret == ESP_OK) {
		*level = eh_cp_bt_tx_power_get_enhanced((esp_ble_enhanced_power_type_t)type,
				(uint16_t)handle);
	}
#endif
	return ret;
}

#endif
