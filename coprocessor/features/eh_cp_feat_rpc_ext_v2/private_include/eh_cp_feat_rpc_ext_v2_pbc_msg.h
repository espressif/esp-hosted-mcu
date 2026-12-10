/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Outgoing protobuf-c Rpc message ownership: the message frees what it
 * allocated; a field set with eh_cp_pbc_set_buf() is borrowed and never freed. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_PBC_MSG_H
#define EH_CP_FEAT_RPC_EXT_V2_PBC_MSG_H

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "gen_v2.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns an initialised message; free it with eh_cp_pbc_msg_free() only. */
Rpc *eh_cp_pbc_msg_new(void);

/* Points field at ptr without a copy. ptr must stay valid until the message
 * is freed; event data does, because the event is encoded before
 * eh_cp_rpc_send_event() returns. len 0 sets the field empty.
 * ESP_ERR_NO_MEM: more borrowed fields than one message holds. */
esp_err_t eh_cp_pbc_set_buf(Rpc *msg, ProtobufCBinaryData *field, const void *ptr, size_t len);

/* Done for every request handler, before it runs: req must carry a payload
 * when need_payload; resp gets the payload of its msg_id, allocated and
 * initialised, which resp frees.
 * ESP_FAIL: payload missing. ESP_ERR_NO_MEM. ESP_ERR_NOT_FOUND: no payload
 * field numbered resp->msg_id. */
esp_err_t eh_cp_pbc_payloads(const Rpc *req, Rpc *resp, bool need_payload);

/* Clears the borrowed fields, then frees everything the message owns.
 * Caller must keep n_xxx / xxx_case / xxx.len consistent for clean unpack-free. */
void eh_cp_pbc_msg_free(Rpc *msg);

#ifdef __cplusplus
}
#endif

#endif
