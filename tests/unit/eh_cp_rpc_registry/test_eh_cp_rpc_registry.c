/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* CP RPC registry, off target: range lookup, and public-API handlers that
 * return their own buffer (RPC V1 uses them) sent through the one output form.
 * ASan reports any leak or double free of those buffers. */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ll.h"

#define HEAD 6    /* stands for the TLV header in front of the payload */
#define CAP  64   /* stands for the frame size limit */

/* ---- the core's event send: frame as frame_out() does, keep the payload ---- */

static uint8_t s_sent[CAP];
static size_t  s_sent_len;
static int     s_sent_n;

esp_err_t eh_cp_rpc_ll_send_evt_out(eh_cp_rpc_out_t *out)
{
	uint8_t *f = NULL;
	size_t n = 0;
	esp_err_t r = eh_cp_rpc_out_alloc_write(out, HEAD, CAP, &f, &n);

	if (r == ESP_OK) {
		memcpy(s_sent, f + HEAD, n - HEAD);
		s_sent_len = n - HEAD;
		s_sent_n++;
		free(f);
	}
	return r;
}

const char *eh_cp_feat_rpc_get_evt_ep(void)
{
	return RPC_EP_NAME_EVT;
}

/* ---- a public-API handler and serialiser: they return their own buffer ---- */

typedef struct {
	esp_err_t ret;
	bool      give;   /* allocate an output buffer */
	uint16_t  len;
	uint8_t   fill;
	uint8_t  *given;  /* the buffer handed out */
	int       calls;
} fake_t;

static void give(fake_t *f, uint8_t **buf, uint16_t *len)
{
	f->calls++;
	f->given = NULL;
	if (f->give) {
		f->given = malloc(f->len ? f->len : 1);
		assert(f->given);
		memset(f->given, f->fill, f->len);
		*buf = f->given;
		*len = f->len;
	}
}

static esp_err_t req_handler(void *ctx, const eh_rpc_req_params_t *p)
{
	give(ctx, p->out_buf, p->out_len);
	return ((fake_t *)ctx)->ret;
}

static esp_err_t evt_serialise(void *ctx, const eh_rpc_evt_params_t *p)
{
	give(ctx, p->out_buf, p->out_len);
	return ((fake_t *)ctx)->ret;
}

/* A prepare-style handler (RPC V2 uses them): fills out itself. */
static uint8_t s_prep_msg[4] = { 1, 2, 3, 4 };

static esp_err_t req_prep(void *ctx, uint32_t msg_id, const uint8_t *req, uint16_t len,
                          eh_cp_rpc_out_t *out)
{
	(void)ctx; (void)msg_id; (void)req; (void)len;
	eh_cp_rpc_out_set_buf(out, s_prep_msg, sizeof(s_prep_msg), false);
	return ESP_OK;
}

static bool all(const uint8_t *b, size_t n, uint8_t v)
{
	for (size_t i = 0; i < n; i++) {
		if (b[i] != v) {
			return false;
		}
	}
	return true;
}

/* Dispatches id; on ESP_OK frames the out and checks the payload. */
static esp_err_t req(uint32_t id, size_t want_len, uint8_t want_fill)
{
	eh_cp_rpc_out_t out = {0};
	uint8_t *f = NULL;
	size_t n = 0;
	esp_err_t r = eh_cp_rpc_dispatch_req_out(id, "q", 1, &out);

	if (r != ESP_OK) {
		return r;
	}
	r = eh_cp_rpc_out_alloc_write(&out, HEAD, CAP, &f, &n);
	if (r == ESP_OK) {
		assert(n - HEAD == want_len);
		assert(all(f + HEAD, want_len, want_fill));
		free(f);
	}
	return r;
}

int main(void)
{
	fake_t a = { .ret = ESP_OK, .give = true, .len = 10, .fill = 0xA5 };
	fake_t b = { .ret = ESP_OK, .give = true, .len = 3, .fill = 0x5A };
	fake_t e = { .ret = ESP_OK, .give = true, .len = 7, .fill = 0x3C };

	/* Ranges registered out of order; lookups find each one. */
	assert(eh_cp_rpc_req_register(0x400, 0x4FF, req_handler, &a) == ESP_OK);
	assert(eh_cp_rpc_req_register_out(0x100, 0x1FF, req_prep, NULL) == ESP_OK);
	assert(eh_cp_rpc_req_register(0x200, 0x2FF, req_handler, &b) == ESP_OK);
	assert(eh_cp_rpc_req_register(0x1F0, 0x210, req_handler, &b) == ESP_ERR_INVALID_STATE);
	assert(eh_cp_rpc_req_register(0x600, 0x500, req_handler, &b) == ESP_ERR_INVALID_ARG);
	assert(eh_cp_rpc_req_register(0x600, 0x6FF, NULL, NULL) == ESP_ERR_INVALID_ARG);

	{
		eh_cp_rpc_out_t out = {0};
		uint8_t *f = NULL;
		size_t n = 0;

		assert(eh_cp_rpc_dispatch_req_out(0x150, "q", 1, &out) == ESP_OK);
		assert(eh_cp_rpc_out_alloc_write(&out, HEAD, CAP, &f, &n) == ESP_OK);
		assert(n - HEAD == sizeof(s_prep_msg) && !memcmp(f + HEAD, s_prep_msg, sizeof(s_prep_msg)));
		free(f);   /* s_prep_msg is borrowed: done must not free it (ASan) */
	}
	assert(req(0x450, 10, 0xA5) == ESP_OK);
	assert(req(0x2FF, 3, 0x5A) == ESP_OK);
	assert(req(0x300, 0, 0) == ESP_ERR_NOT_FOUND);
	assert(req(0x0FF, 0, 0) == ESP_ERR_NOT_FOUND);

	/* Handler errors: its buffer is freed, the error comes back. */
	a.ret = ESP_ERR_NO_MEM;
	assert(req(0x400, 0, 0) == ESP_ERR_NO_MEM);
	a.ret = ESP_OK;
	a.give = false;
	assert(req(0x400, 0, 0) == ESP_ERR_INVALID_SIZE);
	a.give = true;
	a.len = 0;
	assert(req(0x400, 0, 0) == ESP_ERR_INVALID_SIZE);

	/* Frame limit: exactly full fits; one byte more fails and still frees. */
	a.len = CAP - HEAD;
	assert(req(0x400, CAP - HEAD, 0xA5) == ESP_OK);
	a.len = CAP - HEAD + 1;
	assert(req(0x400, 0, 0) == ESP_ERR_INVALID_SIZE);

	/* Buffer API (protocomm path): the handler's buffer itself, no copy. */
	{
		uint8_t *buf = NULL;
		uint16_t len = 0;

		a.len = 5;
		assert(eh_cp_rpc_dispatch_req(0x401, "q", 1, &buf, &len) == ESP_OK);
		assert(buf == a.given && len == 5 && all(buf, 5, 0xA5));
		free(buf);
		/* A prepare-style handler is encoded into a new buffer. */
		assert(eh_cp_rpc_dispatch_req(0x101, "q", 1, &buf, &len) == ESP_OK);
		assert(buf != s_prep_msg && len == sizeof(s_prep_msg));
		free(buf);
	}

	/* Unregister. */
	assert(eh_cp_rpc_req_unregister(0x200, 0x2FF) == ESP_OK);
	assert(req(0x250, 0, 0) == ESP_ERR_NOT_FOUND);
	assert(eh_cp_rpc_req_unregister(0x200, 0x2FF) == ESP_ERR_NOT_FOUND);

	/* Events: a serialiser's buffer goes out unchanged and is freed. */
	assert(eh_cp_rpc_evt_register(0x700, 0x7FF, evt_serialise, &e) == ESP_OK);
	assert(eh_cp_rpc_evt_register(0x7F0, 0x800, evt_serialise, &e) == ESP_ERR_INVALID_STATE);
	assert(eh_cp_rpc_send_event(0x710, "d", 1) == ESP_OK);
	assert(s_sent_n == 1 && s_sent_len == 7 && all(s_sent, 7, 0x3C));
	e.len = CAP - HEAD + 1;
	assert(eh_cp_rpc_send_event(0x710, "d", 1) == ESP_ERR_INVALID_SIZE);
	assert(s_sent_n == 1);
	e.ret = ESP_FAIL;
	assert(eh_cp_rpc_send_event(0x710, "d", 1) == ESP_FAIL);
	assert(eh_cp_rpc_send_event(0x900, "d", 1) == ESP_ERR_NOT_FOUND);
	assert(eh_cp_rpc_evt_unregister(0x700, 0x7FF) == ESP_OK);

	/* A borrowed buffer is written, never freed (ASan: bad-free on a stack buffer). */
	{
		uint8_t stack[9];
		eh_cp_rpc_out_t out = {0};
		uint8_t *f = NULL;
		uint16_t l = 0;
		size_t n = 0;

		memset(stack, 0x77, sizeof(stack));
		eh_cp_rpc_out_set_buf(&out, stack, sizeof(stack), false);
		assert(!eh_cp_rpc_out_take_buf(&out, &f, &l));
		assert(eh_cp_rpc_out_alloc_write(&out, HEAD, CAP, &f, &n) == ESP_OK);
		assert(n - HEAD == sizeof(stack) && all(f + HEAD, sizeof(stack), 0x77));
		free(f);
	}

	printf("eh_cp_rpc_registry: all passed\n");
	return 0;
}
