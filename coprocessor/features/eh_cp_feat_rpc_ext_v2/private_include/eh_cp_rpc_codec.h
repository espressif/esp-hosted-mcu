/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* RPC V2 nanopb entry points. Message fields are not wrapped: handlers use
 * the generated nanopb types. */

#ifndef EH_CP_RPC_CODEC_H
#define EH_CP_RPC_CODEC_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include "eh_cp_master_config.h"

#if EH_CP_RPC_CODEC_NANOPB

#include "pb_decode.h"
#include "pb_encode.h"
#include "gen_v2_npb.h"

typedef npb_Rpc eh_cp_rpc_msg_t;

/* Decodes into a zeroed msg; on failure nothing is left to release. */
static inline bool eh_cp_rpc_decode(eh_cp_rpc_msg_t *msg, const uint8_t *buf, size_t len)
{
	pb_istream_t s = pb_istream_from_buffer(buf, len);

	return pb_decode(&s, npb_Rpc_fields, msg);
}

/* Frees what nanopb allocated inside msg, not msg itself. */
static inline void eh_cp_rpc_release(eh_cp_rpc_msg_t *msg)
{
	pb_release(npb_Rpc_fields, msg);
}

static inline size_t eh_cp_rpc_encoded_size(const eh_cp_rpc_msg_t *msg)
{
	size_t n = 0;
	return pb_get_encoded_size(&n, npb_Rpc_fields, msg) ? n : 0;
}

/* Returns the bytes written, 0 on failure. */
static inline size_t eh_cp_rpc_encode(const eh_cp_rpc_msg_t *msg, uint8_t *buf, size_t cap)
{
	pb_ostream_t s = pb_ostream_from_buffer(buf, cap);

	return pb_encode(&s, npb_Rpc_fields, msg) ? s.bytes_written : 0;
}

#endif

#endif
