/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <inttypes.h>
#include "esp_log.h"
#include "eh_cp_master_config.h"
#include "eh_cp_rpc_codec.h"
#include "eh_cp_rpc_v2.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"

static const char *TAG = "ehcp_rpc_npb";

/* A list row's id is the oneof tag of its payload member. */
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
	_Static_assert(npb_RpcId_Req_##id == npb_Rpc_req_##payload_member##_tag, #id);
#define EH_RPC_EVT(group, id, payload_member, handler) \
	_Static_assert(npb_RpcId_Event_##id == npb_Rpc_event_##payload_member##_tag, #id);
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT

_Static_assert(npb_RpcId_Req_Base == EH_RPC_V2_REQ_BASE && npb_RpcId_Req_Max == EH_RPC_V2_REQ_MAX &&
               npb_RpcId_Event_Base == EH_RPC_V2_EVT_BASE && npb_RpcId_Event_Max == EH_RPC_V2_EVT_MAX,
               "rpc_v2.proto id ranges");

/* Handler of each request id; NULL when the id is not built in. */
static const eh_cp_npb_req_fn_t s_req_fn[EH_RPC_V2_REQ_MAX - EH_RPC_V2_REQ_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
	EH_RPC_IF(group, [npb_RpcId_Req_##id - EH_RPC_V2_REQ_BASE] = eh_cp_npb_req_##handler,)
#define EH_RPC_EVT(group, id, payload_member, handler)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

/* true: the request is rejected without its payload member. */
static const bool s_req_need_payload[EH_RPC_V2_REQ_MAX - EH_RPC_V2_REQ_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
	EH_RPC_IF(group, [npb_RpcId_Req_##id - EH_RPC_V2_REQ_BASE] = need_payload,)
#define EH_RPC_EVT(group, id, payload_member, handler)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

/* Handler of each event id; NULL when the id is not built in. */
static const eh_cp_npb_evt_fn_t s_evt_routes[EH_RPC_V2_EVT_MAX - EH_RPC_V2_EVT_BASE] = {
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload)
#define EH_RPC_EVT(group, id, payload_member, handler) \
	EH_RPC_IF(group, [npb_RpcId_Event_##id - EH_RPC_V2_EVT_BASE] = eh_cp_npb_evt_##handler,)
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
};

/* A request and its response share one allocation. */
typedef struct {
	npb_Rpc req;
	npb_Rpc resp;
} npb_pair_t;

/* Event bytes callbacks point at bufs, so they live with the message. */
typedef struct {
	npb_Rpc ntfy;
	eh_cp_npb_buf_t bufs[EH_CP_NPB_EVT_BUFS];
} npb_evt_t;

static size_t pair_size(void *m)
{
	return eh_cp_rpc_encoded_size(&((npb_pair_t *)m)->resp);
}

static size_t pair_write(void *m, uint8_t *buf, size_t cap)
{
	return eh_cp_rpc_encode(&((npb_pair_t *)m)->resp, buf, cap);
}

static void pair_done(void *m)
{
	npb_pair_t *p = m;

	eh_cp_rpc_release(&p->req);
	eh_cp_rpc_release(&p->resp);
	free(p);
}

static size_t evt_size(void *m)
{
	return eh_cp_rpc_encoded_size(&((npb_evt_t *)m)->ntfy);
}

static size_t evt_write(void *m, uint8_t *buf, size_t cap)
{
	return eh_cp_rpc_encode(&((npb_evt_t *)m)->ntfy, buf, cap);
}

static void evt_done(void *m)
{
	eh_cp_rpc_release(&((npb_evt_t *)m)->ntfy);
	free(m);
}

esp_err_t eh_cp_rpc_v2_req_prep(void *ctx, uint32_t msg_id, const uint8_t *in,
                                 uint16_t in_len, eh_cp_rpc_out_t *out)
{
	const bool known = msg_id > EH_RPC_V2_REQ_BASE && msg_id < EH_RPC_V2_REQ_MAX;
	const eh_cp_npb_req_fn_t fn = known ? s_req_fn[msg_id - EH_RPC_V2_REQ_BASE] : NULL;
	const bool need_payload = known && s_req_need_payload[msg_id - EH_RPC_V2_REQ_BASE];
	npb_pair_t *p = calloc(1, sizeof(*p));
	npb_Rpc *req, *resp;
	bool bad;

	(void)ctx;
	if (!p) {
		ESP_LOGE(TAG, "req 0x%" PRIx32 ": no memory", msg_id);
		return ESP_ERR_NO_MEM;
	}
	req = &p->req;
	resp = &p->resp;
	bad = !eh_cp_rpc_decode(req, in, in_len);
	if (bad) {
		ESP_LOGE(TAG, "req 0x%" PRIx32 ": decode failed", msg_id);
		/* Fields before the bad one stay decoded. Without the uid no host
		 * call can match a reply. */
		if (!req->uid) {
			goto fail;
		}
	} else if (!fn) {
		ESP_LOGE(TAG, "Unsupported command request [0x%" PRIx32 "]", msg_id);
	}
	if (bad || !fn) {
		/* Undecodable request, disabled feature or unknown id: Resp_Base with
		 * no payload, which the host reports as not supported. The protobuf-c
		 * path does the same for unknown ids. */
		resp->msg_type = npb_RpcType_Resp;
		resp->msg_id = npb_RpcId_Resp_Base;
		resp->uid = req->uid;
	} else {
		/* Handlers read the union member of msg_id; no other may be set. */
		if (req->msg_id != msg_id || (req->which_payload && req->which_payload != msg_id) ||
		    (need_payload && req->which_payload != msg_id)) {
			ESP_LOGE(TAG, "req 0x%" PRIx32 ": msg_id 0x%x payload 0x%x mismatch",
			         msg_id, (unsigned)req->msg_id, (unsigned)req->which_payload);
			goto fail;
		}
		resp->msg_type = npb_RpcType_Resp;
		resp->msg_id = (npb_RpcId)(msg_id - npb_RpcId_Req_Base + npb_RpcId_Resp_Base);
		resp->uid = req->uid;
		resp->which_payload = resp->msg_id;
		if (fn(req, resp) != ESP_OK) {
			goto fail;
		}
	}
	*out = (eh_cp_rpc_out_t){ .size = pair_size, .write = pair_write, .done = pair_done, .msg = p };
	return ESP_OK;
fail:
	pair_done(p);
	return ESP_FAIL;
}

esp_err_t eh_cp_rpc_v2_evt_prep(void *ctx, uint32_t event_id, const void *data,
                                 uint16_t len, eh_cp_rpc_out_t *out)
{
	eh_cp_npb_evt_fn_t fn = (event_id > EH_RPC_V2_EVT_BASE && event_id < EH_RPC_V2_EVT_MAX) ?
	                        s_evt_routes[event_id - EH_RPC_V2_EVT_BASE] : NULL;
	npb_evt_t *m;

	(void)ctx;
	if (!fn) {
		ESP_LOGE(TAG, "Incorrect/unsupported Ctrl Notification[%" PRIu32 "]", event_id);
		return ESP_FAIL;
	}
	m = calloc(1, sizeof(*m));
	if (!m) {
		return ESP_ERR_NO_MEM;
	}
	m->ntfy.msg_type = npb_RpcType_Event;
	m->ntfy.msg_id = (npb_RpcId)event_id;
	m->ntfy.which_payload = event_id;
	if (fn(&m->ntfy, data, len, m->bufs) != ESP_OK) {
		evt_done(m);
		return ESP_FAIL;
	}
	*out = (eh_cp_rpc_out_t){ .size = evt_size, .write = evt_write, .done = evt_done, .msg = m };
	return ESP_OK;
}
