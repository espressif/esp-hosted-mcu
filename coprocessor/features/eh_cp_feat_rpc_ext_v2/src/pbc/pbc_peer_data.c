/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_PEER_DATA_READY
#include "eh_cp_feat_peer_data.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_PEER_DATA_READY
esp_err_t req_custom_rpc(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqCustomRpc *req_payload = req->req_custom_rpc;
	RpcRespCustomRpc *resp_payload = resp->resp_custom_rpc;

	(void)priv_data;
	eh_cp_feat_peer_data_dispatch(req_payload->custom_msg_id, req_payload->data.data,
				      req_payload->data.len);
	resp_payload->custom_msg_id = req_payload->custom_msg_id;
	return ESP_OK;
}

#endif
#endif
