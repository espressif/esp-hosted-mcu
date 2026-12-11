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

#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
static TimerHandle_t s_mm_timer = NULL;

static mem_monitor_evt_params_t s_mm_thresholds = {0};

static bool s_mm_report_always = false;

static uint32_t s_mm_interval_sec = 0;

static void mem_monitor_timer_cb(TimerHandle_t t)
{
	bool exceeded = false;
	mem_monitor_evt_params_t cur = {0};

	cur.internal_mem_dma = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	cur.internal_mem_8bit = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	cur.external_mem_dma = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	cur.external_mem_8bit = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	if (cur.internal_mem_dma < s_mm_thresholds.internal_mem_dma ||
	    cur.internal_mem_8bit < s_mm_thresholds.internal_mem_8bit) {
		exceeded = true;
	}
#if CONFIG_SPIRAM
	if (cur.external_mem_dma < s_mm_thresholds.external_mem_dma ||
	    cur.external_mem_8bit < s_mm_thresholds.external_mem_8bit) {
		exceeded = true;
	}
#endif
	if (exceeded || s_mm_report_always) {
		mem_monitor_evt_data_t evt = {0};

		evt.total_free_heap_size = esp_get_free_heap_size();
		evt.min_free_heap_size = esp_get_minimum_free_heap_size();
		evt.free_size = cur;
		evt.largest_free_block.internal_mem_dma =
			heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
		evt.largest_free_block.internal_mem_8bit =
			heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
		evt.largest_free_block.external_mem_dma =
			heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
		evt.largest_free_block.external_mem_8bit =
			heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
		eh_cp_rpc_send_event(EH_RPC_V2_EVT_MEM_MONITOR, (uint8_t *)&evt, sizeof(evt));
	}
}

int eh_cp_mem_monitor(const eh_cp_mem_monitor_req_t *r, eh_cp_mem_monitor_stats_t *st)
{
	if (!r->have_thresholds) {
		ESP_LOGW(TAG, "missing internal/external params");
		return ESP_ERR_INVALID_ARG;
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE) {
		if (!r->interval_sec) {
			return ESP_ERR_INVALID_ARG;
		}
		if (!r->report_always && !r->int_dma && !r->int_8bit && !r->ext_dma && !r->ext_8bit) {
			return ESP_ERR_INVALID_ARG;
		}
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE || r->config == EH_CP_MEM_MONITOR_DISABLE) {
		if (s_mm_timer) {
			if (xTimerIsTimerActive(s_mm_timer)) {
				xTimerStop(s_mm_timer, portMAX_DELAY);
			}
			xTimerDelete(s_mm_timer, portMAX_DELAY);
			s_mm_timer = NULL;
		}
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE) {
		s_mm_thresholds.internal_mem_dma = r->int_dma;
		s_mm_thresholds.internal_mem_8bit = r->int_8bit;
		s_mm_thresholds.external_mem_dma = r->ext_dma;
		s_mm_thresholds.external_mem_8bit = r->ext_8bit;
		s_mm_report_always = r->report_always;
		s_mm_interval_sec = r->interval_sec;
		s_mm_timer = xTimerCreate("MemMonTimer", pdMS_TO_TICKS(s_mm_interval_sec * 1000),
		                          pdTRUE, 0, mem_monitor_timer_cb);
		if (!s_mm_timer) {
			ESP_LOGE(TAG, "timer create failed");
			return ESP_FAIL;
		}
		if (!xTimerStart(s_mm_timer, portMAX_DELAY)) {
			ESP_LOGE(TAG, "timer start failed");
			xTimerDelete(s_mm_timer, portMAX_DELAY);
			s_mm_timer = NULL;
			return ESP_FAIL;
		}
	}
	st->report_always = s_mm_report_always;
	st->interval_sec = s_mm_interval_sec;
	st->total_free = esp_get_free_heap_size();
	st->int_dma_free = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	st->int_dma_largest = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	st->int_8bit_free = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	st->int_8bit_largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	st->ext_dma_free = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	st->ext_dma_largest = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	st->ext_8bit_free = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	st->ext_8bit_largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	return 0;
}

#endif
