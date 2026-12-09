/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* CP RPC V2 common header: plain C and ESP-IDF types only. Both codec impls
 * (src/pbc, src/npb) implement these; CMake links one of them. */

#ifndef EH_CP_RPC_V2_H
#define EH_CP_RPC_V2_H

#include <stdint.h>
#include "esp_err.h"
#include "eh_cp_rpc_out.h"

esp_err_t eh_cp_rpc_v2_req_prep(void *ctx, uint32_t msg_id, const uint8_t *in,
                                uint16_t in_len, eh_cp_rpc_out_t *out);
esp_err_t eh_cp_rpc_v2_evt_prep(void *ctx, uint32_t event_id, const void *data,
                                uint16_t len, eh_cp_rpc_out_t *out);

#endif
