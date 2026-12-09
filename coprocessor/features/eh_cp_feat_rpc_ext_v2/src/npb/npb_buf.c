/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"

bool eh_cp_npb_encode_buf(pb_ostream_t *stream, const pb_field_t *field, void * const *arg)
{
	const eh_cp_npb_buf_t *b = *arg;

	if (!b->len) {
		return true;
	}
	return pb_encode_tag_for_field(stream, field) &&
	       pb_encode_string(stream, b->ptr, b->len);
}

void eh_cp_npb_set_buf(pb_callback_t *cb, eh_cp_npb_buf_t *buf, const void *ptr, size_t len)
{
	buf->ptr = ptr;
	buf->len = len;
	cb->funcs.encode = eh_cp_npb_encode_buf;
	cb->arg = buf;
}
