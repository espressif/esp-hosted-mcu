/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_BT_READY

#include "esp_log.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_bt_core.h"

static const char *TAG = "ehcp_rpc_bt";

#if EH_CP_FEAT_BT_TX_POWER_READY
/* Wire values are unchecked integers: range-check before the IDF enum casts.
 * A legacy type >= NUM is invalid on every chip; an enhanced type >= this chip's
 * MAX may exist on another chip (ISO types on H4/S31), so it is not supported. */
esp_err_t req_bt_set_tx_power(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespBtSetTxPower, resp_bt_set_tx_power,
			RpcReqBtSetTxPower, req_bt_set_tx_power,
			rpc__resp__bt_set_tx_power__init);
	resp_payload->resp = eh_cp_bt_set_tx_power(req_payload->enhanced, req_payload->type,
			req_payload->handle, req_payload->level);
	return ESP_OK;
}

esp_err_t req_bt_get_tx_power(Rpc *req, Rpc *resp, void *priv_data)
{
	uint32_t level;

	RPC_TEMPLATE(RpcRespBtGetTxPower, resp_bt_get_tx_power,
			RpcReqBtGetTxPower, req_bt_get_tx_power,
			rpc__resp__bt_get_tx_power__init);
	resp_payload->resp = eh_cp_bt_get_tx_power(req_payload->enhanced, req_payload->type,
			req_payload->handle, &level);
	resp_payload->level = level;
	return ESP_OK;
}
#endif /* EH_CP_FEAT_BT_TX_POWER_READY */

#endif /* EH_CP_FEAT_BT_READY */
#endif /* EH_CP_FEAT_RPC_EXT_V2_READY */
