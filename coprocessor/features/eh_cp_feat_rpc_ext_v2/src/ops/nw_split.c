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

#if EH_CP_FEAT_NW_SPLIT_READY
int eh_cp_ctx_nw_split_ip_owner(const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_size, size_t *out_len)
{
	eh_ctx_ip_owner_req_t rq;
	eh_ctx_ip_owner_t a = {0};
	bool pending = false;
	esp_err_t rc;

	*out_len = 0;
	if (!eh_ctx_unpack(&rq, sizeof(rq), sizeof(rq), in, in_len)) {
		return ESP_ERR_INVALID_ARG;
	}
	rc = eh_cp_feat_nw_split_set_ip_owner(rq.owner, &a.owner, &pending);
	a.pending = pending;
	if (out_size < sizeof(a)) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(out, &a, sizeof(a));
	*out_len = sizeof(a);
	return rc;
}

#endif
