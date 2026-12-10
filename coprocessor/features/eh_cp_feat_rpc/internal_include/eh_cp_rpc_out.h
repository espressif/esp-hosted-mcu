/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EH_CP_RPC_OUT_H
#define EH_CP_RPC_OUT_H

/* In-tree RPC extensions only; not public API.
 *
 * The RPC core owns every wire buffer. An extension prepares its message; the
 * core sizes it, allocates the frame, has the extension write into it, then
 * calls done. The extension never allocates or frees wire output. */

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A message that is already a buffer: a public-API handler's output, or a borrowed one. */
typedef struct {
	uint8_t  *buf;
	uint16_t  len;
} eh_cp_rpc_buf_t;

typedef struct {
	size_t (*size)(void *msg);
	/* Encodes into buf (cap bytes); returns the length written, 0 on failure. */
	size_t (*write)(void *msg, uint8_t *buf, size_t cap);
	/* Frees msg. The core calls it once after every successful prepare. */
	void   (*done)(void *msg);
	void    *msg;
	/* Set by eh_cp_rpc_out_set_buf(); msg then points here, so such an out is
	 * never copied. */
	eh_cp_rpc_buf_t own;
} eh_cp_rpc_out_t;

/* Fills out with the prepared response. On error, nothing is left to free. */
typedef esp_err_t (*eh_cp_rpc_req_prep_t)(void *ctx, uint32_t msg_id,
		const uint8_t *req, uint16_t req_len, eh_cp_rpc_out_t *out);
typedef esp_err_t (*eh_cp_rpc_evt_prep_t)(void *ctx, uint32_t event_id,
		const void *data, uint16_t len, eh_cp_rpc_out_t *out);

/* Same id ranges and unregister calls as eh_cp_rpc_req_register() / _evt_register(). */
esp_err_t eh_cp_rpc_req_register_out(uint16_t id_min, uint16_t id_max,
		eh_cp_rpc_req_prep_t prep, void *ctx);
esp_err_t eh_cp_rpc_evt_register_out(uint16_t id_min, uint16_t id_max,
		eh_cp_rpc_evt_prep_t prep, void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* EH_CP_RPC_OUT_H */
