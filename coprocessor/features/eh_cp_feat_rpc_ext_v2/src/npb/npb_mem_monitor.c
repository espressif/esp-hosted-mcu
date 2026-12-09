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

#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
esp_err_t eh_cp_npb_req_mem_monitor(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_MemMonitor *in = &req->req_mem_monitor;
	npb_Rpc_Resp_MemMonitor *out = &resp->resp_mem_monitor;
	eh_cp_mem_monitor_stats_t st = {0};
	const eh_cp_mem_monitor_req_t r = {
		.config = in->config,
		.report_always = in->report_always,
		.interval_sec = in->interval_sec,
		.have_thresholds = in->has_internal && in->has_external,
		.int_dma = in->internal.threshold_mem_dma,
		.int_8bit = in->internal.threshold_mem_8bit,
		.ext_dma = in->external.threshold_mem_dma,
		.ext_8bit = in->external.threshold_mem_8bit,
	};

	_Static_assert(EH_CP_MEM_MONITOR_ENABLE == npb_Rpc_MemMonitorConfig_MEMMONITOR_ENABLE &&
		EH_CP_MEM_MONITOR_DISABLE == npb_Rpc_MemMonitorConfig_MEMMONITOR_DISABLE,
		"mem monitor config must match rpc_v2.proto");
	out->resp = eh_cp_mem_monitor(&r, &st);
	if (out->resp) {
		return ESP_OK;
	}
	out->config = in->config;
	out->report_always = st.report_always;
	out->interval_sec = st.interval_sec;
	out->curr_total_heap_size = st.total_free;
	out->has_curr_internal = true;
	out->curr_internal.has_mem_dma = true;
	out->curr_internal.mem_dma.free_size = st.int_dma_free;
	out->curr_internal.mem_dma.largest_free_block = st.int_dma_largest;
	out->curr_internal.has_mem_8bit = true;
	out->curr_internal.mem_8bit.free_size = st.int_8bit_free;
	out->curr_internal.mem_8bit.largest_free_block = st.int_8bit_largest;
	out->has_curr_external = true;
	out->curr_external.has_mem_dma = true;
	out->curr_external.mem_dma.free_size = st.ext_dma_free;
	out->curr_external.mem_dma.largest_free_block = st.ext_dma_largest;
	out->curr_external.has_mem_8bit = true;
	out->curr_external.mem_8bit.free_size = st.ext_8bit_free;
	out->curr_external.mem_8bit.largest_free_block = st.ext_8bit_largest;
	return ESP_OK;
}

#endif
