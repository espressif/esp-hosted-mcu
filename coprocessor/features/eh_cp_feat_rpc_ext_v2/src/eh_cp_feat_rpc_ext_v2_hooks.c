/*
 * SPDX-FileCopyrightText: 2021-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#include "esp_log.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_pbuf.h"

static const char* TAG = "ehcp_mcu_rpc_protocomm";

static size_t rpc_out_size(void *msg)
{
    return rpc__get_packed_size(msg);
}

/* rpc__pack() takes no capacity: check it here. */
static size_t rpc_out_write(void *msg, uint8_t *buf, size_t cap)
{
    return rpc__get_packed_size(msg) <= cap ? rpc__pack(msg, buf) : 0;
}

static void rpc_out_done(void *msg)
{
    eh_cp_pbc_msg_free(msg);
}

static void rpc_out_set(Rpc *msg, eh_cp_rpc_out_t *out)
{
    *out = (eh_cp_rpc_out_t){ rpc_out_size, rpc_out_write, rpc_out_done, msg };
}

esp_err_t mcu_rpc_req_prep(void *ctx, uint32_t msg_id, const uint8_t *inbuf,
                           uint16_t inlen, eh_cp_rpc_out_t *out)
{
    Rpc *req;
    Rpc *resp = eh_cp_pbc_msg_new();

    (void)ctx;
    if (!resp) {
        ESP_LOGE(TAG, "%s calloc failed", __func__);
        return ESP_ERR_NO_MEM;
    }
    req = rpc__unpack(NULL, inlen, inbuf);
    if (!req) {
        ESP_LOGE(TAG, "rpc__unpack failed (msg_id=0x%"PRIx32" inlen=%u)", msg_id, inlen);
        eh_cp_pbc_msg_free(resp);
        return ESP_FAIL;
    }
    resp->msg_type = RPC_TYPE__Resp;
    resp->msg_id = req->msg_id - RPC_ID__Req_Base + RPC_ID__Resp_Base;
    resp->uid = req->uid;
    resp->payload_case = resp->msg_id;

    esp_err_t ret = eh_cp_feat_rpc_ext_v2_rpc_req_dispatcher(req, resp, NULL);

    if (ret) {
        ESP_LOGE(TAG, "req dispatcher error %d for msg_id=0x%x", ret, req->msg_id);
    }
    rpc__free_unpacked(req, NULL);
    if (ret) {
        eh_cp_pbc_msg_free(resp);
        return ESP_FAIL;
    }
    rpc_out_set(resp, out);
    return ESP_OK;
}

esp_err_t mcu_rpc_evt_prep(void *ctx, uint32_t event_id, const void *data,
                           uint16_t len, eh_cp_rpc_out_t *out)
{
    Rpc *ntfy = eh_cp_pbc_msg_new();

    (void)ctx;
    if (!ntfy) {
        ESP_LOGE(TAG, "%s calloc failed", __func__);
        return ESP_ERR_NO_MEM;
    }
    ntfy->msg_id = event_id;
    ntfy->msg_type = RPC_TYPE__Event;
    ntfy->payload_case = ntfy->msg_id;
    if (eh_cp_feat_rpc_ext_v2_rpc_evt_dispatcher(ntfy, NULL, data, len)) {
        ESP_LOGE(TAG, "evt dispatcher error for event_id=0x%"PRIx32, event_id);
        eh_cp_pbc_msg_free(ntfy);
        return ESP_FAIL;
    }
    rpc_out_set(ntfy, out);
    return ESP_OK;
}

#endif /* EH_CP_FEAT_RPC_EXT_V2_READY */
