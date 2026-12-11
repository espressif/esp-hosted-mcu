/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Ownership of outgoing protobuf-c messages: a borrowed field is encoded but
 * never freed (static and stack buffers here: freeing one aborts the test),
 * and everything the message allocated is freed.
 * Payload setup by msg id: for every row of the V2 list the dispatcher gets
 * the payload field and type of that message. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "eh_cp_feat_rpc_ext_v2_pbc_msg.h"

static int s_fail;

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); s_fail++; } \
} while (0)

static uint8_t s_big[8100];

/* pbc_buf.c is built with calloc=test_calloc. */
void *test_calloc(size_t n, size_t size);
static int s_calloc_fail;

void *test_calloc(size_t n, size_t size)
{
    return s_calloc_fail ? NULL : calloc(n, size);
}

/* Packs msg, unpacks it again and returns the copy (caller frees). */
static Rpc *round_trip(Rpc *msg)
{
    size_t n = rpc__get_packed_size(msg);
    uint8_t *buf = malloc(n);
    Rpc *out;

    CHECK(buf != NULL);
    CHECK(rpc__pack(msg, buf) == n);
    out = rpc__unpack(NULL, n, buf);
    free(buf);
    CHECK(out != NULL);
    return out;
}

static Rpc *event_msg(uint32_t id, Rpc__PayloadCase pc)
{
    Rpc *msg = eh_cp_pbc_msg_new();

    CHECK(msg != NULL);
    CHECK(msg->base.descriptor == &rpc__descriptor);
    msg->msg_type = RPC_TYPE__Event;
    msg->msg_id = id;
    msg->payload_case = pc;
    return msg;
}

static void test_custom_rpc_event(void)
{
    Rpc *msg = event_msg(RPC_ID__Event_CustomRpc, RPC__PAYLOAD_EVENT_CUSTOM_RPC);
    RpcEventCustomRpc *e = calloc(1, sizeof(*e));

    for (size_t i = 0; i < sizeof(s_big); i++) {
        s_big[i] = (uint8_t)(i + 5);
    }
    rpc__event__custom_rpc__init(e);
    msg->event_custom_rpc = e;
    e->custom_event_id = 6;
    CHECK(eh_cp_pbc_set_buf(msg, &e->data, s_big, sizeof(s_big)) == ESP_OK);
    CHECK(e->data.data == s_big);

    Rpc *out = round_trip(msg);
    if (out) {
        CHECK(out->payload_case == RPC__PAYLOAD_EVENT_CUSTOM_RPC);
        CHECK(out->event_custom_rpc->custom_event_id == 6);
        CHECK(out->event_custom_rpc->data.len == sizeof(s_big));
        CHECK(memcmp(out->event_custom_rpc->data.data, s_big, sizeof(s_big)) == 0);
        rpc__free_unpacked(out, NULL);
    }
    eh_cp_pbc_msg_free(msg);
    CHECK(s_big[0] == 5 && s_big[sizeof(s_big) - 1] == (uint8_t)(sizeof(s_big) - 1 + 5));
}

static void test_context_event(void)
{
    const uint8_t owner[1] = { 2 };
    Rpc *msg = event_msg(RPC_ID__Event_Context, RPC__PAYLOAD_EVENT_CONTEXT);
    RpcEventContext *e = calloc(1, sizeof(*e));

    rpc__event__context__init(e);
    msg->event_context = e;
    e->type = 1;
    CHECK(eh_cp_pbc_set_buf(msg, &e->data, owner, sizeof(owner)) == ESP_OK);

    Rpc *out = round_trip(msg);
    if (out) {
        CHECK(out->event_context->type == 1);
        CHECK(out->event_context->data.len == 1 && out->event_context->data.data[0] == 2);
        rpc__free_unpacked(out, NULL);
    }
    eh_cp_pbc_msg_free(msg);
}

static void test_dpp_uri_event(void)
{
    static const char uri[] = "DPP:K:MDkwEwYHKoZIzj0CAQ;;";
    Rpc *msg = event_msg(RPC_ID__Event_WifiDppUriReady, RPC__PAYLOAD_EVENT_WIFI_DPP_URI_READY);
    RpcEventWifiDppUriReady *e = calloc(1, sizeof(*e));

    rpc__event__wifi_dpp_uri_ready__init(e);
    msg->event_wifi_dpp_uri_ready = e;
    CHECK(eh_cp_pbc_set_buf(msg, &e->qrcode, uri, strlen(uri)) == ESP_OK);

    Rpc *out = round_trip(msg);
    if (out) {
        CHECK(out->event_wifi_dpp_uri_ready->qrcode.len == strlen(uri));
        CHECK(memcmp(out->event_wifi_dpp_uri_ready->qrcode.data, uri, strlen(uri)) == 0);
        rpc__free_unpacked(out, NULL);
    }
    eh_cp_pbc_msg_free(msg);
}

/* An owned field next to a borrowed one: the free walk still frees the owned one. */
static void test_owned_and_borrowed(void)
{
    static const uint8_t src[4] = { 1, 2, 3, 4 };
    Rpc *msg = event_msg(RPC_ID__Event_CustomRpc, RPC__PAYLOAD_EVENT_CUSTOM_RPC);
    RpcEventCustomRpc *e = calloc(1, sizeof(*e));
    ProtobufCBinaryData spare = { 0 };

    rpc__event__custom_rpc__init(e);
    msg->event_custom_rpc = e;
    e->data.data = malloc(16);
    e->data.len = 16;
    memset(e->data.data, 0xa5, 16);
    CHECK(eh_cp_pbc_set_buf(msg, &spare, src, sizeof(src)) == ESP_OK);
    eh_cp_pbc_msg_free(msg);
    CHECK(spare.data == NULL && spare.len == 0);
}

static void test_len0_and_limit(void)
{
    static const uint8_t src[2] = { 7, 8 };
    Rpc *msg = event_msg(RPC_ID__Event_CustomRpc, RPC__PAYLOAD_EVENT_CUSTOM_RPC);
    ProtobufCBinaryData f[4] = { 0 };

    CHECK(eh_cp_pbc_set_buf(msg, &f[0], src, 0) == ESP_OK);
    CHECK(f[0].data == NULL && f[0].len == 0);
    CHECK(eh_cp_pbc_set_buf(msg, &f[1], src, 1) == ESP_OK);
    CHECK(eh_cp_pbc_set_buf(msg, &f[2], src, 2) == ESP_OK);
    CHECK(eh_cp_pbc_set_buf(msg, &f[3], src, 2) == ESP_ERR_NO_MEM);
    CHECK(f[3].data == NULL);
    eh_cp_pbc_msg_free(msg);
    CHECK(f[1].data == NULL && f[2].data == NULL);
}

static void test_response_owns_all(void)
{
    Rpc *msg = eh_cp_pbc_msg_new();
    RpcEventContext *e = calloc(1, sizeof(*e));

    rpc__event__context__init(e);
    msg->payload_case = RPC__PAYLOAD_EVENT_CONTEXT;
    msg->event_context = e;
    e->data.data = malloc(32);
    e->data.len = 32;
    memset(e->data.data, 0, 32);
    eh_cp_pbc_msg_free(msg);
    eh_cp_pbc_msg_free(NULL);
}

/* The payload union holds one message pointer, whichever member is set. */
static ProtobufCMessage *payload(const Rpc *msg)
{
    ProtobufCMessage *m;

    memcpy(&m, (const uint8_t *)msg + offsetof(Rpc, req_get_mac_address), sizeof(m));
    return m;
}

/* The field numbered msg_id is a message at the payload union, of size sz
 * (0: not checked). */
static void check_field(uint32_t msg_id, size_t sz)
{
    const ProtobufCFieldDescriptor *f =
        protobuf_c_message_descriptor_get_field(&rpc__descriptor, msg_id);

    CHECK(f != NULL);
    if (!f) {
        printf("  msg_id 0x%x\n", (unsigned)msg_id);
        return;
    }
    CHECK(f->id == msg_id);
    CHECK(f->type == PROTOBUF_C_TYPE_MESSAGE);
    CHECK(f->offset == offsetof(Rpc, req_get_mac_address));
    CHECK(!sz || ((const ProtobufCMessageDescriptor *)f->descriptor)->sizeof_message == sz);
}

/* Sets up the response of one request id as the dispatcher does, then packs it. */
static void check_resp_payload(uint32_t req_id)
{
    Rpc req = RPC__INIT;
    Rpc *resp = eh_cp_pbc_msg_new();
    Rpc *copy;

    req.msg_id = req_id;
    resp->msg_type = RPC_TYPE__Resp;
    resp->msg_id = req_id - RPC_ID__Req_Base + RPC_ID__Resp_Base;
    resp->payload_case = (Rpc__PayloadCase)resp->msg_id;
    CHECK(eh_cp_pbc_payloads(&req, resp, false) == ESP_OK);
    CHECK(payload(resp) != NULL);
    copy = round_trip(resp);
    CHECK(copy && copy->payload_case == resp->payload_case && payload(copy) != NULL);
    rpc__free_unpacked(copy, NULL);
    eh_cp_pbc_msg_free(resp);
}

static void test_payloads_every_row(void)
{
#define EH_RPC_REQ(group, id, payload_member, handler, need_payload) \
    CHECK(RPC_ID__Req_##id - RPC_ID__Req_Base + RPC_ID__Resp_Base == RPC_ID__Resp_##id); \
    check_field(RPC_ID__Req_##id, sizeof(*((Rpc *)0)->req_##payload_member)); \
    check_field(RPC_ID__Resp_##id, 0); \
    check_resp_payload(RPC_ID__Req_##id);
#define EH_RPC_EVT(group, id, payload_member, handler) \
    check_field(RPC_ID__Event_##id, sizeof(*((Rpc *)0)->event_##payload_member));
#include "eh_cp_rpc_v2_list.h"
#undef EH_RPC_REQ
#undef EH_RPC_EVT
}

/* Missing payload, no memory, unknown id: an error and no response payload. */
static void test_payloads_errors(void)
{
    Rpc req = RPC__INIT;
    Rpc *resp = eh_cp_pbc_msg_new();

    req.msg_id = RPC_ID__Req_WifiSetPs;
    resp->msg_id = RPC_ID__Resp_WifiSetPs;
    resp->payload_case = (Rpc__PayloadCase)resp->msg_id;
    CHECK(eh_cp_pbc_payloads(&req, resp, true) == ESP_FAIL);
    CHECK(payload(resp) == NULL);

    s_calloc_fail = 1;
    CHECK(eh_cp_pbc_payloads(&req, resp, false) == ESP_ERR_NO_MEM);
    s_calloc_fail = 0;
    CHECK(payload(resp) == NULL);

    req.payload_case = RPC__PAYLOAD_REQ_WIFI_SET_PS;
    CHECK(eh_cp_pbc_payloads(&req, resp, true) == ESP_OK);
    CHECK(resp->resp_wifi_set_ps != NULL && resp->resp_wifi_set_ps->resp == 0);
    eh_cp_pbc_msg_free(resp);

    resp = eh_cp_pbc_msg_new();
    resp->msg_id = RPC_ID__Resp_Base;
    CHECK(eh_cp_pbc_payloads(&req, resp, false) == ESP_ERR_NOT_FOUND);
    CHECK(payload(resp) == NULL);
    eh_cp_pbc_msg_free(resp);
}

int main(void)
{
    test_custom_rpc_event();
    test_context_event();
    test_dpp_uri_event();
    test_owned_and_borrowed();
    test_len0_and_limit();
    test_response_owns_all();
    test_payloads_every_row();
    test_payloads_errors();
    if (s_fail) {
        printf("%d check(s) failed\n", s_fail);
        return 1;
    }
    printf("all passed\n");
    return 0;
}
