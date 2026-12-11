/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Event payloads produced inside ext_v2, shared by sender and both codecs. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_EVT_DATA_H
#define EH_CP_FEAT_RPC_EXT_V2_EVT_DATA_H

#include <stdint.h>

extern uint32_t hb_num;

/* RPC_ID__Event_MemMonitor in rpc_v2.proto; both codecs assert it. */
#define EH_RPC_V2_EVT_MEM_MONITOR 0x315u

typedef struct {
	uint32_t internal_mem_dma;
	uint32_t internal_mem_8bit;
	uint32_t external_mem_dma;
	uint32_t external_mem_8bit;
} mem_monitor_evt_params_t;

typedef struct {
	uint32_t total_free_heap_size;
	uint32_t min_free_heap_size;
	mem_monitor_evt_params_t free_size;
	mem_monitor_evt_params_t largest_free_block;
} mem_monitor_evt_data_t;

#endif
