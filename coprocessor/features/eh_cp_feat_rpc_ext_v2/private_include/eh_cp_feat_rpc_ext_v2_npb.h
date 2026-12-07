/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* nanopb route for RPC V2: every request and event is decoded, handled and
 * prepared here, unknown or disabled ids included. The RPC core encodes the
 * prepared message into its frame (eh_cp_rpc_out.h). */

#ifndef EH_CP_FEAT_RPC_EXT_V2_NPB_H
#define EH_CP_FEAT_RPC_EXT_V2_NPB_H

#include <stdint.h>
#include "esp_err.h"
#include "eh_cp_rpc_out.h"

esp_err_t eh_cp_rpc_npb_req_prep(void *ctx, uint32_t msg_id, const uint8_t *in,
                                 uint16_t in_len, eh_cp_rpc_out_t *out);
esp_err_t eh_cp_rpc_npb_evt_prep(void *ctx, uint32_t event_id, const void *data,
                                 uint16_t len, eh_cp_rpc_out_t *out);

#endif
