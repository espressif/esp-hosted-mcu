/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Outgoing protobuf-c Rpc message ownership: the message frees what it
 * allocated; a field set with eh_cp_pbc_set_buf() is borrowed and never freed. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_PBC_MSG_H
#define EH_CP_FEAT_RPC_EXT_V2_PBC_MSG_H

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

/* Clears the borrowed fields, then frees everything the message owns.
 * Caller must keep n_xxx / xxx_case / xxx.len consistent for clean unpack-free. */
void eh_cp_pbc_msg_free(Rpc *msg);

#ifdef __cplusplus
}
#endif

#endif
