/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "eh_cp_feat_rpc_ext_v2_pbc_msg.h"

static const char *TAG = "ehcp_pbc_msg";

#define PBC_BORROW_MAX 2

typedef struct {
    Rpc msg;    /* first: rpc__free_unpacked(&msg) frees the whole block */
    ProtobufCBinaryData *borrowed[PBC_BORROW_MAX];
    uint8_t n_borrowed;
} pbc_msg_t;

_Static_assert(offsetof(pbc_msg_t, msg) == 0, "msg must be first");

Rpc *eh_cp_pbc_msg_new(void)
{
    pbc_msg_t *m = calloc(1, sizeof(*m));

    if (!m) {
        return NULL;
    }
    rpc__init(&m->msg);
    return &m->msg;
}

/* The payload field number of a message is its msg id. The new payload is
 * stored as protobuf-c's unpack stores one: a ProtobufCMessage pointer. */
esp_err_t eh_cp_pbc_payloads(const Rpc *req, Rpc *resp, bool need_payload)
{
    const ProtobufCFieldDescriptor *f =
        protobuf_c_message_descriptor_get_field(&rpc__descriptor, resp->msg_id);
    const ProtobufCMessageDescriptor *d;
    ProtobufCMessage *m;

    if (need_payload && req->payload_case == RPC__PAYLOAD__NOT_SET) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_FAIL;
    }
    if (!f || f->type != PROTOBUF_C_TYPE_MESSAGE) {
        ESP_LOGE(TAG, "No payload field for resp 0x%x", (unsigned)resp->msg_id);
        return ESP_ERR_NOT_FOUND;
    }
    d = f->descriptor;
    m = calloc(1, d->sizeof_message);
    if (!m) {
        ESP_LOGE(TAG, "Failed to alloc mem for resp 0x%x", (unsigned)resp->msg_id);
        return ESP_ERR_NO_MEM;
    }
    protobuf_c_message_init(d, m);
    memcpy((uint8_t *)resp + f->offset, &m, sizeof(m));
    return ESP_OK;
}

esp_err_t eh_cp_pbc_set_buf(Rpc *msg, ProtobufCBinaryData *field, const void *ptr, size_t len)
{
    pbc_msg_t *m = (pbc_msg_t *)msg;

    if (!len) {
        field->data = NULL;
        field->len = 0;
        return ESP_OK;
    }
    if (m->n_borrowed == PBC_BORROW_MAX) {
        return ESP_ERR_NO_MEM;
    }
    m->borrowed[m->n_borrowed++] = field;
    field->data = (uint8_t *)(uintptr_t)ptr;
    field->len = len;
    return ESP_OK;
}

void eh_cp_pbc_msg_free(Rpc *msg)
{
    pbc_msg_t *m = (pbc_msg_t *)msg;

    if (!m) {
        return;
    }
    for (uint8_t i = 0; i < m->n_borrowed; i++) {
        m->borrowed[i]->data = NULL;
        m->borrowed[i]->len = 0;
    }
    rpc__free_unpacked(msg, NULL);
}
