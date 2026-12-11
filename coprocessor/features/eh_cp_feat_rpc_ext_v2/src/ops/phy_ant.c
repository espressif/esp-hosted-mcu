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

#if EH_CP_FEAT_PHY_ANT_READY
_Static_assert(EH_CP_PHY_ANT_GPIO_SLOTS ==
	sizeof(((esp_phy_ant_gpio_config_t *)0)->gpio_cfg) / sizeof(esp_phy_ant_gpio_t),
	"EH_CP_PHY_ANT_GPIO_SLOTS must match esp_phy_ant_gpio_config_t");

static esp_err_t check_reserved(const esp_phy_ant_gpio_config_t *old,
                                const esp_phy_ant_gpio_config_t *cfg)
{
	uint64_t own = 0;

	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (old->gpio_cfg[i].gpio_select) {
			own |= BIT64(old->gpio_cfg[i].gpio_num);
		}
	}
	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (!cfg->gpio_cfg[i].gpio_select) {
			continue;
		}
		uint64_t pin = BIT64(cfg->gpio_cfg[i].gpio_num);
		if (!(own & pin) && esp_gpio_is_reserved(pin)) {
			ESP_LOGE(TAG, "slot %u: GPIO %u reserved", (unsigned)i,
				(unsigned)cfg->gpio_cfg[i].gpio_num);
			return ESP_ERR_INVALID_ARG;
		}
	}
	return ESP_OK;
}

#if EH_CP_FEAT_PHY_ANT_IDF_GPIO_RSV_WORKAROUND
static esp_err_t set_ant_gpio(esp_phy_ant_gpio_config_t *cfg)
{
	uint64_t wrong = 0;
	uint64_t held = 0;
	esp_err_t err;

	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (cfg->gpio_cfg[i].gpio_select) {
			wrong |= (uint64_t)cfg->gpio_cfg[i].gpio_num;
		}
	}
	for (int b = 0; b < 64; b++) {
		if ((wrong & BIT64(b)) && esp_gpio_is_reserved(BIT64(b))) {
			held |= BIT64(b);
		}
	}
	esp_gpio_revoke(held);
	err = esp_phy_set_ant_gpio(cfg);
	esp_gpio_reserve(held);
	return err;
}

#endif
#if !(EH_CP_FEAT_PHY_ANT_IDF_GPIO_RSV_WORKAROUND)
static esp_err_t set_ant_gpio(esp_phy_ant_gpio_config_t *cfg)
{
	return esp_phy_set_ant_gpio(cfg);
}

#endif
int eh_cp_phy_ant_set_gpio(const eh_cp_ant_gpio_req_t *r)
{
	esp_phy_ant_gpio_config_t cfg = {0};
	esp_phy_ant_gpio_config_t old = {0};
	esp_err_t ret;

	if (r->n > EH_CP_PHY_ANT_GPIO_SLOTS) {
		return ESP_ERR_INVALID_ARG;
	}
	for (size_t i = 0; i < r->n; i++) {
		int num = (int)r->slot[i].num;

		if (!r->slot[i].select) {
			continue;
		}
		if (!GPIO_IS_VALID_OUTPUT_GPIO(num)) {
			ESP_LOGE(TAG, "slot %u: GPIO %d is not an output pad", (unsigned)i, num);
			return ESP_ERR_INVALID_ARG;
		}
		if (!eh_cp_transport_gpio_pin_guard_is_eligible((gpio_num_t)num)) {
			ESP_LOGE(TAG, "slot %u: GPIO %d reserved by transport", (unsigned)i, num);
			return ESP_ERR_INVALID_ARG;
		}
		cfg.gpio_cfg[i].gpio_select = 1;
		cfg.gpio_cfg[i].gpio_num = num;
	}
	ret = esp_phy_get_ant_gpio(&old);
	if (!ret) {
		ret = check_reserved(&old, &cfg);
	}
	if (!ret) {
		ret = set_ant_gpio(&cfg);
	}
	return ret;
}

#endif
