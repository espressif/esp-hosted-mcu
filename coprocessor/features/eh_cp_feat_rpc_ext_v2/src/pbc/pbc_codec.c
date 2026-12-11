/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#include "esp_log.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_pbuf.h"
#endif
#include "eh_cp_rpc_v2.h"
#include "eh_log.h"
#if EH_CP_FEAT_WIFI_READY
#include "eh_cp_feat_wifi.h"
#endif
#include <stdbool.h>
#include <string.h>

#if EH_CP_FEAT_RPC_EXT_V2_READY
static const char* TAG = "ehcp_mcu_rpc_protocomm";

static const char* TAG_REQ = "ehcp_mcu_rpc_req_dispatcher";

#if EH_CP_FEAT_PEER_DATA_READY
esp_err_t req_custom_rpc(Rpc *req, Rpc *resp, void *priv_data);

#endif
static const char* TAG_EVT = "ehcp_mcu_rpc_evt_dispatcher";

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
    *out = (eh_cp_rpc_out_t){ .size = rpc_out_size, .write = rpc_out_write,
                              .done = rpc_out_done, .msg = msg };
}

/* A list row names the payload member of its id. */
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
    _Static_assert(sizeof(((Rpc *)0)->req_##payload_member) == sizeof(void *), #id);
#define EH_RPC_EVT(group, id, payload_member, handler) \
    _Static_assert(sizeof(((Rpc *)0)->event_##payload_member) == sizeof(void *), #id);
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT

_Static_assert(RPC_ID__Req_Base == EH_RPC_V2_REQ_BASE && RPC_ID__Req_Max == EH_RPC_V2_REQ_MAX &&
               RPC_ID__Event_Base == EH_RPC_V2_EVT_BASE && RPC_ID__Event_Max == EH_RPC_V2_EVT_MAX,
               "rpc_v2.proto id ranges");

typedef esp_err_t (*pbc_req_fn_t)(Rpc *req, Rpc *resp, void *priv_data);
typedef int (*pbc_evt_fn_t)(Rpc *ntfy, const uint8_t *inbuf, ssize_t inlen_s);

/* Request handler of each id; NULL when the id is not built in. */
static const pbc_req_fn_t s_req[EH_RPC_V2_REQ_MAX - EH_RPC_V2_REQ_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
    EH_RPC_IF(group, [RPC_ID__Req_##id - EH_RPC_V2_REQ_BASE] = req_##handler,)
#define EH_RPC_EVT(group, id, payload_member, handler)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

/* 1 when the request has fields and its payload must be present. */
static const bool s_req_need_payload[EH_RPC_V2_REQ_MAX - EH_RPC_V2_REQ_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
    EH_RPC_IF(group, [RPC_ID__Req_##id - EH_RPC_V2_REQ_BASE] = need_payload,)
#define EH_RPC_EVT(group, id, payload_member, handler)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

/* The event handlers take different arguments: one call per list handler. */
#define PBC_EVT_ap_sta_connected(ntfy, inbuf, inlen_s) rpc_evt_ap_staconn_conn_disconn(ntfy, inbuf, inlen_s, WIFI_EVENT_AP_STACONNECTED)
#define PBC_EVT_ap_sta_disconnected(ntfy, inbuf, inlen_s) rpc_evt_ap_staconn_conn_disconn(ntfy, inbuf, inlen_s, WIFI_EVENT_AP_STADISCONNECTED)
#define PBC_EVT_context(ntfy, inbuf, inlen_s) rpc_evt_context(ntfy, inbuf, (size_t)inlen_s)
#define PBC_EVT_custom_rpc(ntfy, inbuf, inlen_s) rpc_evt_custom_rpc(ntfy, inbuf, (size_t)inlen_s)
#define PBC_EVT_dhcp_dns_status(ntfy, inbuf, inlen_s) rpc_evt_Event_DhcpDnsStatus(ntfy, inbuf, inlen_s)
#define PBC_EVT_dpp_cfg_recvd(ntfy, inbuf, inlen_s) rpc_evt_wifi_dpp_cfg_recvd(ntfy, inbuf, inlen_s)
#define PBC_EVT_dpp_fail(ntfy, inbuf, inlen_s) rpc_evt_wifi_dpp_fail(ntfy, inbuf, inlen_s)
#define PBC_EVT_dpp_uri_ready(ntfy, inbuf, inlen_s) rpc_evt_wifi_dpp_uri_ready(ntfy, inbuf, inlen_s)
#define PBC_EVT_esp_init(ntfy, inbuf, inlen_s) rpc_evt_ESPInit(ntfy)
#define PBC_EVT_heartbeat(ntfy, inbuf, inlen_s) rpc_evt_heartbeat(ntfy)
#define PBC_EVT_itwt_probe(ntfy, inbuf, inlen_s) rpc_evt_itwt_probe(ntfy, inbuf, inlen_s, WIFI_EVENT_ITWT_PROBE)
#define PBC_EVT_itwt_setup(ntfy, inbuf, inlen_s) rpc_evt_itwt_setup(ntfy, inbuf, inlen_s, WIFI_EVENT_ITWT_SETUP)
#define PBC_EVT_itwt_suspend(ntfy, inbuf, inlen_s) rpc_evt_itwt_suspend(ntfy, inbuf, inlen_s, WIFI_EVENT_ITWT_SUSPEND)
#define PBC_EVT_itwt_teardown(ntfy, inbuf, inlen_s) rpc_evt_itwt_teardown(ntfy, inbuf, inlen_s, WIFI_EVENT_ITWT_TEARDOWN)
#define PBC_EVT_mem_monitor(ntfy, inbuf, inlen_s) rpc_evt_mem_monitor(ntfy, inbuf, inlen_s)
#define PBC_EVT_sta_connected(ntfy, inbuf, inlen_s) rpc_evt_sta_connected(ntfy, inbuf, inlen_s, WIFI_EVENT_STA_CONNECTED)
#define PBC_EVT_sta_disconnected(ntfy, inbuf, inlen_s) rpc_evt_sta_disconnected(ntfy, inbuf, inlen_s, WIFI_EVENT_STA_DISCONNECTED)
#define PBC_EVT_sta_scan_done(ntfy, inbuf, inlen_s) rpc_evt_sta_scan_done(ntfy, inbuf, inlen_s, WIFI_EVENT_SCAN_DONE)
#define PBC_EVT_wifi_no_args(ntfy, inbuf, inlen_s) rpc_evt_Event_WifiEventNoArgs(ntfy, inbuf, inlen_s)

#define EH_RPC_REQ(group, id, payload_member, handler, need_payload)
#define EH_RPC_EVT(group, id, payload_member, handler) \
    EH_RPC_IF(group, static int pbc_evt_##handler(Rpc *ntfy, const uint8_t *inbuf, ssize_t inlen_s) \
                   { return PBC_EVT_##handler(ntfy, inbuf, inlen_s); })
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT

/* Event handler of each id; NULL when the id is not built in. */
static const pbc_evt_fn_t s_evt[EH_RPC_V2_EVT_MAX - EH_RPC_V2_EVT_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload)
#define EH_RPC_EVT(group, id, payload_member, handler) \
    EH_RPC_IF(group, [RPC_ID__Event_##id - EH_RPC_V2_EVT_BASE] = pbc_evt_##handler,)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

esp_err_t eh_cp_rpc_v2_req_prep(void *ctx, uint32_t msg_id, const uint8_t *inbuf,
                           uint16_t inlen, eh_cp_rpc_out_t *out)
{
    Rpc *req;
    Rpc *resp = eh_cp_pbc_msg_new();
    pbc_req_fn_t fn;
    esp_err_t ret = ESP_OK;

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

    ESP_LOGD(TAG_REQ, "Received Req [0x%x]", req->msg_id);
    if ((req->msg_id <= RPC_ID__Req_Base) ||
        (req->msg_id >= RPC_ID__Req_Max)) {
        ESP_LOGE(TAG_REQ, "Invalid command request lookup");
        resp->msg_id = RPC_ID__Resp_Base;
    } else if (!(fn = s_req[req->msg_id - EH_RPC_V2_REQ_BASE])) {
        ESP_LOGE(TAG_REQ, "Unsupported command request [0x%x]", req->msg_id);
        resp->msg_id = RPC_ID__Resp_Base;
    } else {
        ret = eh_cp_pbc_payloads(req, resp, s_req_need_payload[req->msg_id - EH_RPC_V2_REQ_BASE]);
        if (ret == ESP_OK) {
            ret = fn(req, resp, NULL);
        }
        if (ret != ESP_OK) {
            ESP_LOGE(TAG_REQ, "Error executing command handler for [0x%x]", req->msg_id);
        }
#if EH_CP_FEAT_WIFI_READY
        /* A re-init stops the CP's own station: that stop reaches the host first. */
        if (req->msg_id == RPC_ID__Req_WifiInit) {
            eh_cp_feat_wifi_reports_flush();
        }
#endif
    }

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

esp_err_t eh_cp_rpc_v2_evt_prep(void *ctx, uint32_t event_id, const void *data,
                           uint16_t len, eh_cp_rpc_out_t *out)
{
    Rpc *ntfy = eh_cp_pbc_msg_new();
    const pbc_evt_fn_t fn = (event_id > EH_RPC_V2_EVT_BASE && event_id < EH_RPC_V2_EVT_MAX) ?
                            s_evt[event_id - EH_RPC_V2_EVT_BASE] : NULL;
    int ret;

    (void)ctx;
    if (!ntfy) {
        ESP_LOGE(TAG, "%s calloc failed", __func__);
        return ESP_ERR_NO_MEM;
    }
    ntfy->msg_id = event_id;
    ntfy->msg_type = RPC_TYPE__Event;
    ntfy->payload_case = ntfy->msg_id;
    if (fn) {
        ret = fn(ntfy, data, (ssize_t)len);
    } else {
        ESP_LOGE(TAG_EVT, "Incorrect/unsupported Ctrl Notification[%u]\n", ntfy->msg_id);
        ret = FAILURE;
    }
    if (ret) {
        ESP_LOGI(TAG_EVT, "notification[%u] not sent\n", ntfy->msg_id);
        ESP_LOGE(TAG, "evt dispatcher error for event_id=0x%"PRIx32, event_id);
        eh_cp_pbc_msg_free(ntfy);
        return ESP_FAIL;
    }
    rpc_out_set(ntfy, out);
    return ESP_OK;
}

#endif
