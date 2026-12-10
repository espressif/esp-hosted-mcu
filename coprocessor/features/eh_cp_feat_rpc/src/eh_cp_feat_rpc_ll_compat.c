/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Adapts the protocomm path (eh_cp_feat_rpc_ll.c) to the owned-buffer ll.h calls. */

#include <stdlib.h>
#include <stdint.h>
#include "esp_log.h"
#include "eh_log.h"
#include "eh_cp_master_config.h"
#include "eh_cp_feat_rpc_ll.h"

#if EH_CP_FEAT_RPC_READY

static const char TAG[] = "ehcp_rpc_serial";

esp_err_t eh_cp_rpc_ll_rx(void *buf, uint16_t len, void *eb)
{
	(void)eb;
	if (!buf || len == 0) {
		ESP_LOGW(TAG, "serial_rx: empty buffer, drop");
		return ESP_OK;
	}
	ESP_LOGD(TAG, "serial_rx: len=%u", len);
	ESP_HEXLOGV("serial_rx", buf, len, 32);
	return eh_cp_protocomm_process_rpc_req(buf, len);
}

bool eh_cp_rpc_ll_is_ready(void)
{
	return eh_cp_protocomm_get_instance() != NULL;
}

esp_err_t eh_cp_rpc_ll_send_evt_owned(uint8_t *buf, int len)
{
	esp_err_t r = eh_cp_protocomm_process_rpc_evt(eh_cp_rpc_get_evt_ep(),
	                                              0, buf, len);
	free(buf);
	return r;
}

esp_err_t eh_cp_rpc_ll_send_evt_out(eh_cp_rpc_out_t *out)
{
	uint8_t *buf = NULL;
	size_t len = 0;
	esp_err_t r = eh_cp_rpc_out_alloc_write(out, 0, UINT16_MAX, &buf, &len);

	return r == ESP_OK ? eh_cp_rpc_ll_send_evt_owned(buf, (int)len) : r;
}

#endif /* EH_CP_FEAT_RPC_READY */
