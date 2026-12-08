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

esp_err_t mcu_rpc_req_handler(uint32_t session_id, const uint8_t *inbuf, ssize_t inlen,
                              uint8_t **outbuf, ssize_t *outlen, void *priv_data)
{
    Rpc *req = NULL;
    esp_err_t ret = ESP_OK;

    Rpc *resp = eh_cp_pbc_msg_new();
    if (!resp) {
        ESP_LOGE(TAG, "%s calloc failed", __func__);
        return ESP_FAIL;
    }

    if (!inbuf || !outbuf || !outlen) {
        ESP_LOGE(TAG, "Buffers are NULL");
        eh_cp_pbc_msg_free(resp);
        return ESP_FAIL;
    }

    ESP_LOGD(TAG, "mcu_rpc_req_handler: unpacking %d bytes, session_id=0x%"PRIx32,
             (int)inlen, (uint32_t)session_id);

    req = rpc__unpack(NULL, inlen, inbuf);
    if (!req) {
        ESP_LOGE(TAG, "mcu_rpc_req_handler: rpc__unpack failed (inlen=%d)", (int)inlen);
        eh_cp_pbc_msg_free(resp);
        return ESP_FAIL;
    }

    resp->msg_type = RPC_TYPE__Resp;
    resp->msg_id = req->msg_id - RPC_ID__Req_Base + RPC_ID__Resp_Base;
    resp->uid = req->uid;
    resp->payload_case = resp->msg_id;
    ESP_LOGD(TAG, "mcu_rpc_req_handler: req msg_id=0x%x resp msg_id=0x%x uid=%ld",
             req->msg_id, resp->msg_id, resp->uid);

    ret = eh_cp_feat_rpc_ext_v2_rpc_req_dispatcher(req, resp, NULL);
    if (ret) {
        ESP_LOGE(TAG, "mcu_rpc_req_handler: dispatcher returned error %d for msg_id=0x%x",
                 ret, req->msg_id);
        goto err;
    }
    ESP_LOGD(TAG, "mcu_rpc_req_handler: dispatcher ok for msg_id=0x%x", req->msg_id);

    rpc__free_unpacked(req, NULL);
    req = NULL;  /* err: block must not double-free */

    *outlen = rpc__get_packed_size(resp);
    if (*outlen <= 0) {
        ESP_LOGE(TAG, "Invalid encoding for response");
        goto err;
    }

    *outbuf = (uint8_t *)calloc(1, *outlen);
    if (!*outbuf) {
        ESP_LOGE(TAG, "No memory allocated for outbuf");
        eh_cp_pbc_msg_free(resp);
        return ESP_ERR_NO_MEM;
    }

    rpc__pack(resp, *outbuf);

    eh_cp_pbc_msg_free(resp);
    return ESP_OK;

err:
    if (req) {
        rpc__free_unpacked(req, NULL);
    }
    eh_cp_pbc_msg_free(resp);
    return ESP_FAIL;
}

esp_err_t mcu_rpc_event_handler(uint32_t session_id, const uint8_t *inbuf, ssize_t inlen,
                                uint8_t **outbuf, ssize_t *outlen, void *priv_data)
{
    Rpc *ntfy = eh_cp_pbc_msg_new();
    esp_err_t ret = ESP_OK;

    if (!ntfy) {
        ESP_LOGE(TAG, "%s calloc failed", __func__);
        return ESP_FAIL;
    }

    if (!outbuf || !outlen) {
        ESP_LOGE(TAG, "Invalid arguments to event handler");
        eh_cp_pbc_msg_free(ntfy);
        return ESP_ERR_INVALID_ARG;
    }

    ntfy->msg_id = session_id; /* event_id arrives via session_id slot */
    ntfy->msg_type = RPC_TYPE__Event;
    ntfy->payload_case = ntfy->msg_id;

    ESP_LOGD(TAG, "mcu_rpc_event_handler: event_id=0x%"PRIx32" inbuf=%p inlen=%d",
             (uint32_t)session_id, inbuf, (int)inlen);

    ret = eh_cp_feat_rpc_ext_v2_rpc_evt_dispatcher(ntfy, NULL, inbuf, inlen);
    if (ret) {
        ESP_LOGE(TAG, "mcu_rpc_event_handler: dispatcher returned error %d"
                 " for event_id=0x%"PRIx32, ret, (uint32_t)session_id);
        goto err;
    }
    ESP_LOGD(TAG, "mcu_rpc_event_handler: dispatcher ok for event_id=0x%"PRIx32,
             (uint32_t)session_id);

    *outlen = rpc__get_packed_size(ntfy);
    if (*outlen <= 0) {
        ESP_LOGE(TAG, "Invalid packed size for event notify");
        goto err;
    }

    *outbuf = (uint8_t *)calloc(1, *outlen);
    if (!*outbuf) {
        ESP_LOGE(TAG, "No memory for event outbuf");
        eh_cp_pbc_msg_free(ntfy);
        return ESP_ERR_NO_MEM;
    }

    rpc__pack(ntfy, *outbuf);
    eh_cp_pbc_msg_free(ntfy);
    return ESP_OK;

err:
    if (*outbuf) {
        free(*outbuf);
        *outbuf = NULL;
    }
    eh_cp_pbc_msg_free(ntfy);
    return ESP_FAIL;
}
#endif /* EH_CP_FEAT_RPC_EXT_V2_READY */
