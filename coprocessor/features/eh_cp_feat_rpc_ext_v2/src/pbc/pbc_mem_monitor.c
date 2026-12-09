/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rpc.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
static const char *TAG = "rpc_mem_mon";

_Static_assert(EH_RPC_V2_EVT_MEM_MONITOR == RPC_ID__Event_MemMonitor &&
	EH_CP_MEM_MONITOR_ENABLE == RPC__MEM_MONITOR_CONFIG__MEMMONITOR_ENABLE &&
	EH_CP_MEM_MONITOR_DISABLE == RPC__MEM_MONITOR_CONFIG__MEMMONITOR_DISABLE,
	"mem monitor ids must match rpc_v2.proto");

esp_err_t req_mem_monitor(Rpc *req, Rpc *resp, void *priv_data)
{
    eh_cp_mem_monitor_req_t r = {0};
    eh_cp_mem_monitor_stats_t st = {0};

    RPC_TEMPLATE(RpcRespMemMonitor, resp_mem_monitor,
            RpcReqMemMonitor, req_mem_monitor,
            rpc__resp__mem_monitor__init);

    r.config = req_payload->config;
    r.report_always = req_payload->report_always;
    r.interval_sec = req_payload->interval_sec;
    r.have_thresholds = req_payload->internal && req_payload->external;
    if (r.have_thresholds) {
        r.int_dma = req_payload->internal->threshold_mem_dma;
        r.int_8bit = req_payload->internal->threshold_mem_8bit;
        r.ext_dma = req_payload->external->threshold_mem_dma;
        r.ext_8bit = req_payload->external->threshold_mem_8bit;
    }
    resp_payload->resp = eh_cp_mem_monitor(&r, &st);
    if (resp_payload->resp) {
        return ESP_OK;
    }
    resp_payload->config = req_payload->config;
    resp_payload->report_always = st.report_always;
    resp_payload->interval_sec = st.interval_sec;

    RPC_ALLOC_ELEMENT(HeapInfo, resp_payload->curr_internal, heap_info__init);
    RPC_ALLOC_ELEMENT(MemInfo, resp_payload->curr_internal->mem_dma, mem_info__init);
    RPC_ALLOC_ELEMENT(MemInfo, resp_payload->curr_internal->mem_8bit, mem_info__init);
    RPC_ALLOC_ELEMENT(HeapInfo, resp_payload->curr_external, heap_info__init);
    RPC_ALLOC_ELEMENT(MemInfo, resp_payload->curr_external->mem_dma, mem_info__init);
    RPC_ALLOC_ELEMENT(MemInfo, resp_payload->curr_external->mem_8bit, mem_info__init);

    resp_payload->curr_total_heap_size = st.total_free;
    resp_payload->curr_internal->mem_dma->free_size = st.int_dma_free;
    resp_payload->curr_internal->mem_dma->largest_free_block = st.int_dma_largest;
    resp_payload->curr_internal->mem_8bit->free_size = st.int_8bit_free;
    resp_payload->curr_internal->mem_8bit->largest_free_block = st.int_8bit_largest;
    resp_payload->curr_external->mem_dma->free_size = st.ext_dma_free;
    resp_payload->curr_external->mem_dma->largest_free_block = st.ext_dma_largest;
    resp_payload->curr_external->mem_8bit->free_size = st.ext_8bit_free;
    resp_payload->curr_external->mem_8bit->largest_free_block = st.ext_8bit_largest;
err:
    return ESP_OK;
}

#endif
#endif
