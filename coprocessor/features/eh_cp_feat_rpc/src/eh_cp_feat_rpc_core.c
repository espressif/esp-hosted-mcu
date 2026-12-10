/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* RPC low-level path: TLV framing + msg_id dispatch on one task.
 *
 *   request: rx cb --copy--> q --> rpc task (or slow worker): parse TLV, dispatch,
 *            encode into a new frame --> serial_write
 *   event:   caller: encode into a new frame --> q --> rpc task --> serial_write
 *
 * The core allocates every frame and the encoder writes into it. Handlers
 * registered through the public API return their own buffer instead; that
 * buffer is copied into a frame (fallback). Every queued buffer has one owner:
 * the queue item until the task takes it, then the task; serial_write frees
 * the frame it is given. */

#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "eh_log.h"
#include "eh_tlv_tags.h"          /* ESP_HOSTED_RPC_VERSION_V3 */
#include "eh_cp_core.h"           /* eh_proto_extract_msg_id, rpc_ver_negotiated */
#include "eh_cp_master_config.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ll.h"

#if EH_CP_FEAT_RPC_READY

static const char TAG[] = "ehcp_rpc_core";

#define EPNAME_MAX            16
#define TLV_T_EPNAME          1
#define TLV_T_DATA            2
#define TLV_HDR_LEN           3          /* type(1) + len(2, LE) */
#define TLV_FRAME_MAX         (10 * 1024)
#define MAX_SERIAL_DATA_SIZE  (16 * 1024)
#define EVT_Q_WAIT_MS         200
#define EXIT_WAIT_MS          2000
#define SLOW_Q_MAX            2u

/* RPC V3 msg_id range: requests, responses and events. */
#define RPC_V3_ID_MIN         0x400u
#define RPC_V3_ID_MAX         0x9FFu

typedef enum { ITEM_EXIT, ITEM_REQ, ITEM_EVT, ITEM_FRAME } item_kind_t;

typedef struct {
	item_kind_t kind;
	uint8_t    *buf;    /* REQ: raw TLV request; EVT: encoded event; FRAME: framed event */
	uint16_t    len;
} rpc_item_t;

static char s_req_ep[EPNAME_MAX] = RPC_EP_NAME_REQ;
static char s_evt_ep[EPNAME_MAX] = RPC_EP_NAME_EVT;

static protocomm_write_ll_cb_t s_write;
static QueueHandle_t     s_q;
static SemaphoreHandle_t s_exited;
static volatile bool     s_ready;
static volatile bool     s_exit;

static QueueHandle_t     s_slow_q;

/* ---- TLV ---------------------------------------------------------------- */

static void put_tlv_hdr(uint8_t *p, uint8_t type, uint16_t len)
{
	p[0] = type;
	p[1] = len & 0xFFu;
	p[2] = len >> 8;
}

/* Returns a new frame [EPNAME ep][DATA data]; caller still owns data. */
static uint8_t *tlv_frame(const char *ep, const uint8_t *data, size_t len, size_t *out_len)
{
	size_t ep_len = strlen(ep);
	size_t total = TLV_HDR_LEN + ep_len + TLV_HDR_LEN + len;

	if (total > TLV_FRAME_MAX) {
		ESP_LOGE(TAG, "TLV frame too large: %u", (unsigned)total);
		return NULL;
	}
	uint8_t *f = malloc(total);
	if (!f) {
		ESP_LOGE(TAG, "TLV frame alloc failed: %u", (unsigned)total);
		return NULL;
	}
	put_tlv_hdr(f, TLV_T_EPNAME, ep_len);
	memcpy(f + TLV_HDR_LEN, ep, ep_len);
	put_tlv_hdr(f + TLV_HDR_LEN + ep_len, TLV_T_DATA, len);
	memcpy(f + 2 * TLV_HDR_LEN + ep_len, data, len);
	*out_len = total;
	return f;
}

/* Encodes a prepared message into a new frame on ep; done runs on every path. */
static esp_err_t frame_out(const char *ep, eh_cp_rpc_out_t *out, uint8_t **frame, size_t *flen)
{
	size_t ep_len = strlen(ep);
	size_t head = 2 * TLV_HDR_LEN + ep_len;
	esp_err_t r = eh_cp_rpc_out_alloc_write(out, head, TLV_FRAME_MAX, frame, flen);

	if (r != ESP_OK) {
		return r;
	}
	put_tlv_hdr(*frame, TLV_T_EPNAME, ep_len);
	memcpy(*frame + TLV_HDR_LEN, ep, ep_len);
	put_tlv_hdr(*frame + TLV_HDR_LEN + ep_len, TLV_T_DATA, *flen - head);
	return ESP_OK;
}

/* Frames data on ep and transmits. Caller still owns data. */
static esp_err_t send_framed(const char *ep, const uint8_t *data, size_t len)
{
	size_t flen = 0;
	uint8_t *f = tlv_frame(ep, data, len, &flen);

	if (!f) {
		return ESP_FAIL;
	}
	ESP_HEXLOGV("serial_tx", f, flen, 32);
	return s_write(f, (ssize_t)flen);   /* frees f on every path */
}

/* Finds EPNAME and DATA in a request; data points into buf. */
static esp_err_t parse_req(uint8_t *buf, size_t len, char ep[EPNAME_MAX],
		uint8_t **data, size_t *data_len)
{
	*data = NULL;
	ep[0] = '\0';

	while (len >= TLV_HDR_LEN) {
		uint8_t type = buf[0];
		size_t vlen = buf[1] | (buf[2] << 8);

		if (vlen > len - TLV_HDR_LEN) {
			ESP_LOGE(TAG, "TLV truncated: type=%u len=%u left=%u",
			         type, (unsigned)vlen, (unsigned)(len - TLV_HDR_LEN));
			break;
		}
		if (type == TLV_T_EPNAME) {
			if (vlen >= EPNAME_MAX - 1) {
				ESP_LOGE(TAG, "EP name bigger than supported");
				return ESP_FAIL;
			}
			memcpy(ep, buf + TLV_HDR_LEN, vlen);
			ep[vlen] = '\0';
		} else if (type == TLV_T_DATA) {
			*data = buf + TLV_HDR_LEN;
			*data_len = vlen;
		} else {
			ESP_LOGE(TAG, "Invalid TLV type %u", type);
			return ESP_FAIL;
		}
		buf += TLV_HDR_LEN + vlen;
		len -= TLV_HDR_LEN + vlen;
	}
	if (!*data || *data_len == 0 || !ep[0]) {
		ESP_LOGE(TAG, "TLV components not complete for parsing");
		return ESP_FAIL;
	}
	return ESP_OK;
}

/* ---- requests ----------------------------------------------------------- */

static bool msg_id_matches_version(uint32_t msg_id)
{
	bool is_v3 = (msg_id >= RPC_V3_ID_MIN && msg_id <= RPC_V3_ID_MAX);
	bool want_v3 = (rpc_ver_negotiated == ESP_HOSTED_RPC_VERSION_V3);

	if (is_v3 != want_v3) {
		ESP_LOGW(TAG, "msg_id 0x%04"PRIx32" does not match negotiated RPC version, reject",
		         msg_id);
		return false;
	}
	return true;
}

static esp_err_t slow_req_offload(uint8_t *buf, uint16_t len);

/* may_offload: a slow request moves to the worker, which then owns buf.
 * Returns true if buf was handed over. */
static bool handle_req(uint8_t *buf, uint16_t len, bool may_offload)
{
	char ep[EPNAME_MAX];
	uint8_t *data = NULL;
	size_t data_len = 0;
	uint32_t msg_id = 0;

	if (parse_req(buf, len, ep, &data, &data_len) != ESP_OK) {
		return false;
	}
	if (strcmp(ep, s_req_ep) != 0) {
		ESP_LOGW(TAG, "Dropping request for unconfigured endpoint '%s' (allowed: '%s')",
		         ep, s_req_ep);
		return false;
	}
	if (eh_proto_extract_msg_id(data, (uint16_t)data_len, &msg_id) != EH_PROTO_FIELD_MSG_ID) {
		ESP_LOGE(TAG, "Failed to extract msg_id");
		return false;
	}
	/* Blocking handlers must not hold the RPC task. On failure, run inline. */
	if (may_offload && eh_cp_rpc_req_is_slow(msg_id) && slow_req_offload(buf, len) == ESP_OK) {
		return true;
	}
	if (!msg_id_matches_version(msg_id)) {
		return false;
	}

	eh_cp_rpc_out_t out = {0};
	uint8_t *resp = NULL;
	uint16_t resp_len = 0;
	esp_err_t r = eh_cp_rpc_dispatch_req_out(msg_id, data, (uint16_t)data_len,
	                                         &out, &resp, &resp_len);

	if (r == ESP_OK && out.write) {
		uint8_t *f = NULL;
		size_t flen = 0;

		r = frame_out(ep, &out, &f, &flen);
		if (r == ESP_OK) {
			r = s_write(f, (ssize_t)flen);   /* frees f on every path */
		}
	} else if (r == ESP_OK && resp && resp_len) {
		r = send_framed(ep, resp, resp_len);
	} else if (r == ESP_OK) {
		r = ESP_ERR_INVALID_SIZE;
	}
	if (r != ESP_OK) {
		ESP_LOGW(TAG, "dispatch failed for 0x%04"PRIx32": %s", msg_id, esp_err_to_name(r));
	}
	free(resp);
	return false;
}

/* ---- slow-request worker ------------------------------------------------ */

typedef struct {
	uint8_t *buf;
	uint16_t len;
} slow_item_t;

static void slow_worker(void *arg)
{
	slow_item_t it;

	(void)arg;
	while (xQueueReceive(s_slow_q, &it, portMAX_DELAY) == pdTRUE) {
		handle_req(it.buf, it.len, false);
		free(it.buf);
	}
}

/* ESP_OK: the worker owns buf. Never blocks the RPC task. */
static esp_err_t slow_req_offload(uint8_t *buf, uint16_t len)
{
	slow_item_t it = { .buf = buf, .len = len };

	if (!s_slow_q || xQueueSend(s_slow_q, &it, 0) != pdTRUE) {
		ESP_LOGW(TAG, "slow-req queue unavailable, running inline");
		return ESP_FAIL;
	}
	return ESP_OK;
}

/* The worker and its queue outlive deinit: no join point mid-request. */
static void slow_worker_start(void)
{
	if (s_slow_q) {
		return;
	}
	s_slow_q = xQueueCreate(SLOW_Q_MAX, sizeof(slow_item_t));
	if (s_slow_q && xTaskCreate(slow_worker, "eh_rpc_slow",
	        EH_CP_TASK_STACK_SIZE, NULL,
	        EH_CP_TASK_PRIO_DEFAULT, NULL) != pdPASS) {
		vQueueDelete(s_slow_q);
		s_slow_q = NULL;
	}
	if (!s_slow_q) {
		ESP_LOGW(TAG, "slow-req worker unavailable; blocking requests run inline");
	}
}

/* ---- RPC task ----------------------------------------------------------- */

static void rpc_task(void *arg)
{
	rpc_item_t it;

	(void)arg;
	while (xQueueReceive(s_q, &it, portMAX_DELAY) == pdTRUE) {
		if (s_exit) {
			free(it.buf);
			break;
		}
		if (it.kind == ITEM_FRAME) {
			if (s_write(it.buf, (ssize_t)it.len) != ESP_OK) {   /* frees it.buf */
				ESP_LOGW(TAG, "event send failed");
			}
			continue;
		}
		if (it.kind == ITEM_EVT) {
			ESP_HEXLOGV("pserial_evt_rx", it.buf, it.len, 32);
			if (send_framed(s_evt_ep, it.buf, it.len) != ESP_OK) {
				ESP_LOGW(TAG, "event send failed");
			}
		} else if (handle_req(it.buf, it.len, true)) {
			continue;   /* worker owns it.buf */
		}
		free(it.buf);
	}
	xSemaphoreGive(s_exited);
	vTaskDelete(NULL);
}

static esp_err_t enqueue(rpc_item_t *it, TickType_t wait)
{
	if (xQueueSend(s_q, it, wait) != pdTRUE) {
		ESP_LOGW(TAG, "rpc queue full - dropping %s", it->kind == ITEM_REQ ? "req" : "evt");
		free(it->buf);
		return ESP_FAIL;
	}
	return ESP_OK;
}

/* ---- ll.h API ----------------------------------------------------------- */

esp_err_t eh_cp_protocomm_init(protocomm_write_ll_cb_t write_cb, protocomm_read_ll_cb_t read_cb)
{
	if (s_ready) {
		ESP_LOGW(TAG, "RPC already initialized");
		return ESP_OK;
	}
	if (!write_cb || !read_cb) {
		ESP_LOGE(TAG, "Invalid transport callbacks: NULL");
		return ESP_ERR_INVALID_ARG;
	}
	s_write = write_cb;
	s_exit = false;
	s_q = xQueueCreate(EH_CP_RPC_Q_MAX, sizeof(rpc_item_t));
	s_exited = xSemaphoreCreateBinary();
	if (!s_q || !s_exited ||
	    xTaskCreate(rpc_task, "eh_rpc", EH_CP_TASK_STACK_SIZE,
	                NULL, EH_CP_TASK_PRIO_DEFAULT, NULL) != pdPASS) {
		if (s_q) vQueueDelete(s_q);
		if (s_exited) vSemaphoreDelete(s_exited);
		s_q = NULL;
		s_exited = NULL;
		return ESP_ERR_NO_MEM;
	}
	slow_worker_start();
	s_ready = true;
	ESP_LOGI(TAG, "RPC initialized (req=%s evt=%s)", s_req_ep, s_evt_ep);
	return ESP_OK;
}

esp_err_t eh_cp_protocomm_deinit(void)
{
	rpc_item_t it = { .kind = ITEM_EXIT };

	if (!s_ready) {
		return ESP_OK;
	}
	s_ready = false;
	s_exit = true;
	(void)xQueueSendToFront(s_q, &it, 0);   /* a full queue wakes the task anyway */
	if (xSemaphoreTake(s_exited, pdMS_TO_TICKS(EXIT_WAIT_MS)) != pdTRUE) {
		ESP_LOGE(TAG, "rpc task did not exit; releasing nothing");
		return ESP_ERR_TIMEOUT;
	}
	while (xQueueReceive(s_q, &it, 0) == pdTRUE) {
		free(it.buf);
	}
	if (s_slow_q) {
		slow_item_t s;
		while (xQueueReceive(s_slow_q, &s, 0) == pdTRUE) {
			free(s.buf);
		}
	}
	vQueueDelete(s_q);
	vSemaphoreDelete(s_exited);
	s_q = NULL;
	s_exited = NULL;
	ESP_LOGI(TAG, "RPC deinitialized");
	return ESP_OK;
}

bool eh_cp_rpc_ll_is_ready(void)
{
	return s_ready;
}

esp_err_t eh_cp_rpc_set_endpoints(const char *req_ep, int req_ep_size,
		const char *evt_ep, int evt_ep_size)
{
	if (!req_ep || !evt_ep || req_ep_size <= 0 || evt_ep_size <= 0 ||
	    req_ep_size > EPNAME_MAX || evt_ep_size > EPNAME_MAX) {
		ESP_LOGE(TAG, "Invalid endpoint names: req=%d evt=%d", req_ep_size, evt_ep_size);
		return ESP_ERR_INVALID_ARG;
	}
	memcpy(s_req_ep, req_ep, req_ep_size);
	memcpy(s_evt_ep, evt_ep, evt_ep_size);
	s_req_ep[req_ep_size - 1] = '\0';
	s_evt_ep[evt_ep_size - 1] = '\0';
	ESP_LOGI(TAG, "Set RPC endpoints: req=%s evt=%s", s_req_ep, s_evt_ep);
	return ESP_OK;
}

const char *eh_cp_rpc_get_req_ep(void) { return s_req_ep; }
const char *eh_cp_rpc_get_evt_ep(void) { return s_evt_ep; }

/* Runs in the transport rx task: copy (the transport reuses buf) and never block. */
esp_err_t eh_cp_rpc_ll_rx(void *buf, uint16_t len, void *eb)
{
	(void)eb;
	if (!buf || len == 0) {
		ESP_LOGW(TAG, "serial_rx: empty buffer, drop");
		return ESP_OK;
	}
	ESP_LOGD(TAG, "serial_rx: len=%u", len);
	ESP_HEXLOGV("serial_rx", buf, len, 32);
	if (!s_ready) {
		return ESP_ERR_INVALID_STATE;
	}
	if (len > MAX_SERIAL_DATA_SIZE) {
		ESP_LOGE(TAG, "Invalid request: data=%p len=%d", buf, len);
		return ESP_ERR_INVALID_ARG;
	}
	rpc_item_t it = { .kind = ITEM_REQ, .buf = malloc(len), .len = len };

	if (!it.buf) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(it.buf, buf, len);
	return enqueue(&it, 0);
}

esp_err_t eh_cp_protocomm_process_rpc_req(uint8_t *data, int len)
{
	if (!s_ready) {
		return ESP_ERR_INVALID_STATE;
	}
	if (len <= 0 || !data || len > MAX_SERIAL_DATA_SIZE) {
		ESP_LOGE(TAG, "Invalid request: data=%p len=%d", data, len);
		return ESP_ERR_INVALID_ARG;
	}
	return eh_cp_rpc_ll_rx(data, (uint16_t)len, NULL);
}

esp_err_t eh_cp_rpc_ll_send_evt_owned(uint8_t *buf, int len)
{
	if (!s_ready || !buf || len <= 0 || len > MAX_SERIAL_DATA_SIZE) {
		ESP_LOGE(TAG, "Invalid event: ready=%d buf=%p len=%d", s_ready, buf, len);
		free(buf);
		return s_ready ? ESP_ERR_INVALID_ARG : ESP_ERR_INVALID_STATE;
	}
	rpc_item_t it = { .kind = ITEM_EVT, .buf = buf, .len = (uint16_t)len };

	return enqueue(&it, pdMS_TO_TICKS(EVT_Q_WAIT_MS));
}

esp_err_t eh_cp_rpc_ll_send_evt_out(eh_cp_rpc_out_t *out)
{
	rpc_item_t it = { .kind = ITEM_FRAME };
	size_t flen = 0;
	esp_err_t r;

	if (!s_ready) {
		out->done(out->msg);
		return ESP_ERR_INVALID_STATE;
	}
	r = frame_out(s_evt_ep, out, &it.buf, &flen);
	if (r != ESP_OK) {
		return r;
	}
	it.len = (uint16_t)flen;
	return enqueue(&it, pdMS_TO_TICKS(EVT_Q_WAIT_MS));
}

/* Borrowed buffer: copied before return. */
esp_err_t eh_cp_protocomm_process_rpc_evt(const char *epname, int event_id, void *data, int size)
{
	(void)event_id;
	if (!s_ready) {
		return ESP_ERR_INVALID_STATE;
	}
	if (!epname || strcmp(epname, s_evt_ep) != 0) {
		ESP_LOGW(TAG, "Dropping event for unconfigured endpoint '%s' (allowed: '%s')",
		         epname ? epname : "", s_evt_ep);
		return ESP_FAIL;
	}
	if (size <= 0 || !data || size > MAX_SERIAL_DATA_SIZE) {
		return ESP_ERR_INVALID_ARG;
	}
	uint8_t *copy = malloc(size);

	if (!copy) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(copy, data, size);
	return eh_cp_rpc_ll_send_evt_owned(copy, size);
}

#endif /* EH_CP_FEAT_RPC_READY */
