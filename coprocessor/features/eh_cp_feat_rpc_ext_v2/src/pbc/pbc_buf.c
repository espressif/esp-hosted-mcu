/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdlib.h>
#include "eh_cp_feat_rpc_ext_v2_pbc_msg.h"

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
