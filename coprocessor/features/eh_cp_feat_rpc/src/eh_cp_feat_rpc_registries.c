/*
 * SPDX-FileCopyrightText: 2024-2026 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_READY
/* RPC request/event realloc-table dispatch. */

#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <inttypes.h>

#include "esp_log.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ll.h"
#include "eh_log.h"

static const char TAG[] = "ehcp_rpc_reg";

#define EH_CP_RPC_TABLE_GROW_STEP  4u

/* One registered id range. A request range uses .req, an event range .evt.
 * prep: in-tree, the core encodes into its frame. buf: public API, returns its own buffer. */
typedef struct {
    uint16_t id_min;
    uint16_t id_max;
    union {
        struct { eh_cp_rpc_req_prep_t prep; eh_rpc_req_handler_t buf; } req;
        struct { eh_cp_rpc_evt_prep_t prep; eh_rpc_evt_serialise_t buf; } evt;
    };
    void *ctx;
} rpc_range_t;

/* Sorted by id_min. Ranges never overlap, so a lookup is a binary search. */
typedef struct {
    rpc_range_t *v;
    size_t       n;
    size_t       cap;
    const char  *kind;   /* "req" / "evt" */
    const char  *name;   /* "Req" / "Evt" */
} rpc_table_t;

static rpc_table_t s_req = { .kind = "req", .name = "Req" };
static rpc_table_t s_evt = { .kind = "evt", .name = "Evt" };

static SemaphoreHandle_t g_rpc_registry_mutex = NULL;

/* Requests whose handler blocks: the transport runs these off its dispatcher.
 * Policy lives here so the transport holds no feature knowledge.
 * Marked at init and never removed, so the read path is lock-free. */
#define EH_CP_RPC_SLOW_IDS_MAX  4u

static uint16_t s_slow_ids[EH_CP_RPC_SLOW_IDS_MAX];
static size_t   s_slow_count;

esp_err_t eh_cp_rpc_req_register_slow(uint16_t msg_id)
{
    eh_cp_rpc_registry_lock();
    if (s_slow_count >= EH_CP_RPC_SLOW_IDS_MAX) {
        eh_cp_rpc_registry_unlock();
        ESP_LOGE(TAG, "slow-req table full, 0x%04x not registered", msg_id);
        return ESP_ERR_NO_MEM;
    }
    s_slow_ids[s_slow_count++] = msg_id;
    eh_cp_rpc_registry_unlock();

    ESP_LOGI(TAG, "++ RPC slow-req id [0x%04x] (off-dispatcher)", msg_id);
    return ESP_OK;
}

bool eh_cp_rpc_req_is_slow(uint32_t msg_id)
{
    for (size_t i = 0; i < s_slow_count; i++) {
        if (msg_id == s_slow_ids[i]) return true;
    }
    return false;
}

esp_err_t eh_cp_rpc_registries_init(void)
{
    if (!g_rpc_registry_mutex) {
        g_rpc_registry_mutex = xSemaphoreCreateMutex();
        if (!g_rpc_registry_mutex) {
            ESP_LOGE(TAG, "Failed to create RPC registry mutex");
            return ESP_ERR_NO_MEM;
        }
    }
    return ESP_OK;
}

void eh_cp_rpc_registry_lock(void)
{
    if (g_rpc_registry_mutex) {
        xSemaphoreTake(g_rpc_registry_mutex, portMAX_DELAY);
    }
}

void eh_cp_rpc_registry_unlock(void)
{
    if (g_rpc_registry_mutex) {
        xSemaphoreGive(g_rpc_registry_mutex);
    }
}

/* fn and framed are for the log line only. */
static esp_err_t table_add(rpc_table_t *t, rpc_range_t e, const void *fn, bool framed)
{
    if (e.id_min > e.id_max) {
        ESP_LOGE(TAG, "rpc_%s_register: id_min 0x%04x > id_max 0x%04x", t->kind, e.id_min, e.id_max);
        return ESP_ERR_INVALID_ARG;
    }

    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < t->n; i++) {
        if (e.id_min <= t->v[i].id_max && t->v[i].id_min <= e.id_max) {
            ESP_LOGE(TAG, "rpc_%s_register: [0x%04x,0x%04x] overlaps [0x%04x,0x%04x]",
                     t->kind, e.id_min, e.id_max, t->v[i].id_min, t->v[i].id_max);
            eh_cp_rpc_registry_unlock();
            return ESP_ERR_INVALID_STATE;
        }
    }

    if (t->n == t->cap) {
        size_t new_cap = t->cap + EH_CP_RPC_TABLE_GROW_STEP;
        rpc_range_t *p = realloc(t->v, new_cap * sizeof(*p));

        if (!p) {
            ESP_LOGE(TAG, "table_grow: realloc(%u slots × %u B) failed",
                     (unsigned int)new_cap, (unsigned int)sizeof(*p));
            eh_cp_rpc_registry_unlock();
            return ESP_ERR_NO_MEM;
        }
        t->v = p;
        t->cap = new_cap;
    }

    size_t ins = t->n;
    while (ins > 0 && t->v[ins - 1].id_min > e.id_min) {
        t->v[ins] = t->v[ins - 1];
        ins--;
    }
    t->v[ins] = e;
    t->n++;

    ESP_LOGI(TAG, "++ RPC %s [%u]: [0x%04x->0x%04x] => %p%s (Total %u)",
             t->name, (unsigned int)ins, e.id_min, e.id_max, fn,
             framed ? " framed" : "", (unsigned int)t->n);

    eh_cp_rpc_registry_unlock();
    return ESP_OK;
}

static esp_err_t table_del(rpc_table_t *t, uint16_t id_min, uint16_t id_max)
{
    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < t->n; i++) {
        if (t->v[i].id_min == id_min && t->v[i].id_max == id_max) {
            memmove(&t->v[i], &t->v[i + 1], (t->n - i - 1) * sizeof(t->v[0]));
            t->n--;
            eh_cp_rpc_registry_unlock();
            ESP_LOGD(TAG, "-- RPC %s [%u]: [0x%04x,0x%04x]", t->name, (unsigned int)i, id_min, id_max);
            return ESP_OK;
        }
    }

    eh_cp_rpc_registry_unlock();
    ESP_LOGW(TAG, "rpc_%s_unregister: [0x%04x,0x%04x] not found", t->kind, id_min, id_max);
    return ESP_ERR_NOT_FOUND;
}

/* Copies the range of id into *e. Takes the registry lock. */
static bool table_find(rpc_table_t *t, uint32_t id, rpc_range_t *e)
{
    bool found = false;
    size_t lo = 0, hi;

    eh_cp_rpc_registry_lock();
    hi = t->n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;

        if ((uint32_t)t->v[mid].id_max < id) {
            lo = mid + 1;
        } else if ((uint32_t)t->v[mid].id_min > id) {
            hi = mid;
        } else {
            *e = t->v[mid];
            found = true;
            break;
        }
    }
    eh_cp_rpc_registry_unlock();
    return found;
}

esp_err_t eh_cp_rpc_req_register(uint16_t id_min, uint16_t id_max,
                                          eh_rpc_req_handler_t handler, void *ctx)
{
    rpc_range_t e = { .id_min = id_min, .id_max = id_max, .req.buf = handler, .ctx = ctx };

    return handler ? table_add(&s_req, e, (const void *)handler, false) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_req_register_out(uint16_t id_min, uint16_t id_max,
        eh_cp_rpc_req_prep_t prep, void *ctx)
{
    rpc_range_t e = { .id_min = id_min, .id_max = id_max, .req.prep = prep, .ctx = ctx };

    return prep ? table_add(&s_req, e, (const void *)prep, true) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_req_unregister(uint16_t id_min, uint16_t id_max)
{
    return table_del(&s_req, id_min, id_max);
}

esp_err_t eh_cp_rpc_evt_register(uint16_t id_min, uint16_t id_max,
                                          eh_rpc_evt_serialise_t serialise, void *ctx)
{
    rpc_range_t e = { .id_min = id_min, .id_max = id_max, .evt.buf = serialise, .ctx = ctx };

    return serialise ? table_add(&s_evt, e, (const void *)serialise, false) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_evt_register_out(uint16_t id_min, uint16_t id_max,
        eh_cp_rpc_evt_prep_t prep, void *ctx)
{
    rpc_range_t e = { .id_min = id_min, .id_max = id_max, .evt.prep = prep, .ctx = ctx };

    return prep ? table_add(&s_evt, e, (const void *)prep, true) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_evt_unregister(uint16_t id_min, uint16_t id_max)
{
    return table_del(&s_evt, id_min, id_max);
}

esp_err_t eh_cp_rpc_out_alloc_write(eh_cp_rpc_out_t *out, size_t head, size_t max,
        uint8_t **buf, size_t *total)
{
    size_t n = out->size(out->msg);
    uint8_t *b = NULL;
    esp_err_t r = ESP_OK;

    if (n == 0 || n > max - head) {
        ESP_LOGE(TAG, "rpc out: %u + %u bytes over cap %u",
                 (unsigned)head, (unsigned)n, (unsigned)max);
        r = ESP_ERR_INVALID_SIZE;
    } else if (!(b = malloc(head + n))) {
        ESP_LOGE(TAG, "rpc out: alloc of %u failed", (unsigned)(head + n));
        r = ESP_ERR_NO_MEM;
    } else if (out->write(out->msg, b + head, n) != n) {
        ESP_LOGE(TAG, "rpc out: encoded length differs from size %u", (unsigned)n);
        free(b);
        b = NULL;
        r = ESP_FAIL;
    }
    out->done(out->msg);
    *buf = b;
    *total = head + n;
    return r;
}

static size_t buf_size(void *m)
{
    return ((eh_cp_rpc_buf_t *)m)->len;
}

static size_t buf_write(void *m, uint8_t *dst, size_t cap)
{
    const eh_cp_rpc_buf_t *b = m;

    if (b->len > cap) {
        return 0;
    }
    memcpy(dst, b->buf, b->len);
    return b->len;
}

static void buf_free(void *m)
{
    free(((eh_cp_rpc_buf_t *)m)->buf);
}

static void buf_keep(void *m)
{
    (void)m;
}

void eh_cp_rpc_out_set_buf(eh_cp_rpc_out_t *out, uint8_t *buf, uint16_t len, bool owned)
{
    out->own.buf = buf;
    out->own.len = len;
    out->size = buf_size;
    out->write = buf_write;
    out->done = owned ? buf_free : buf_keep;
    out->msg = &out->own;
}

bool eh_cp_rpc_out_take_buf(eh_cp_rpc_out_t *out, uint8_t **buf, uint16_t *len)
{
    if (out->done != buf_free) {
        return false;
    }
    *buf = out->own.buf;
    *len = out->own.len;
    return true;
}

esp_err_t eh_cp_rpc_dispatch_req(uint32_t msg_id,
                                         const void *req_buf, uint16_t req_len,
                                         uint8_t **out_buf, uint16_t *out_len)
{
    eh_cp_rpc_out_t out = {0};
    esp_err_t r = eh_cp_rpc_dispatch_req_out(msg_id, req_buf, req_len, &out);
    size_t n = 0;

    if (r != ESP_OK || !out.write || eh_cp_rpc_out_take_buf(&out, out_buf, out_len)) {
        return r;
    }
    r = eh_cp_rpc_out_alloc_write(&out, 0, UINT16_MAX, out_buf, &n);
    *out_len = (uint16_t)n;
    return r;
}

esp_err_t eh_cp_rpc_dispatch_req_out(uint32_t msg_id, const void *req_buf, uint16_t req_len,
        eh_cp_rpc_out_t *out)
{
    ESP_LOGD(TAG, "dispatch_req: enter msg_id=0x%04"PRIx32""
             " req_len=%u req_table_count=%u",
             msg_id, req_len, (unsigned int)s_req.n);

    rpc_range_t e;

    if (table_find(&s_req, msg_id, &e)) {
        if (e.req.prep) {
            return e.req.prep(e.ctx, msg_id, req_buf, req_len, out);
        }
        uint8_t *buf = NULL;
        uint16_t len = 0;
        const eh_rpc_req_params_t params = {
            .msg_id  = msg_id,
            .req_buf = (const uint8_t *)req_buf,
            .req_len = req_len,
            .out_buf = &buf,
            .out_len = &len,
        };
        esp_err_t r = e.req.buf(e.ctx, &params);

        if (r != ESP_OK || !buf || !len) {
            free(buf);
            return r != ESP_OK ? r : ESP_ERR_INVALID_SIZE;
        }
        eh_cp_rpc_out_set_buf(out, buf, len, true);
        return ESP_OK;
    }

    ESP_LOGW(TAG, "dispatch_req: no handler for msg_id 0x%04"PRIx32, msg_id);

    /* Dump table on miss for diagnostics. */
    eh_cp_rpc_registry_lock();
    ESP_LOGW(TAG, "dispatch_req: registered req ranges (count=%u):", (unsigned int)s_req.n);
    for (size_t i = 0; i < s_req.n; i++) {
        ESP_LOGW(TAG, "  [%u] [0x%04x .. 0x%04x] handler=%p",
                 (unsigned int)i, s_req.v[i].id_min, s_req.v[i].id_max,
                 (void *)(uintptr_t)s_req.v[i].req.buf);
    }
    eh_cp_rpc_registry_unlock();
    return ESP_ERR_NOT_FOUND;
}

esp_err_t eh_cp_rpc_send_event(uint32_t event_id,
                                       const void *data, uint16_t len)
{
    ESP_LOGD(TAG, "send_event: enter event_id=0x%04"PRIx32""
             " data=%p len=%u evt_table_count=%u",
             event_id, data, len, (unsigned int)s_evt.n);

    rpc_range_t e;

    if (table_find(&s_evt, event_id, &e)) {
        eh_rpc_evt_serialise_t serialise = e.evt.buf;
        eh_cp_rpc_evt_prep_t prep = e.evt.prep;
        void *ctx = e.ctx;

        eh_cp_rpc_out_t o = {0};

        if (prep) {
            esp_err_t r = prep(ctx, event_id, data, len, &o);

            if (r != ESP_OK) {
                ESP_LOGE(TAG, "send_event: prepare failed for 0x%04"PRIx32": %s",
                         event_id, esp_err_to_name(r));
                return r;
            }
            return eh_cp_rpc_ll_send_evt_out(&o);
        }

        ESP_LOGD(TAG, "send_event: found serialiser=%p for 0x%04"PRIx32""
                 " data=%p len=%u",
                 serialise, event_id, data, len);

        uint8_t *out = NULL;
        uint16_t out_len = 0;
        const eh_rpc_evt_params_t params = {
            .event_id = event_id,
            .data     = data,
            .data_len = len,
            .out_buf  = &out,
            .out_len  = &out_len,
        };
        esp_err_t r = serialise(ctx, &params);

        ESP_LOGD(TAG, "send_event: serialise returned r=%d out=%p out_len=%u"
                 " for 0x%04"PRIx32, r, out, out_len, event_id);

        if (r == ESP_OK && out && out_len > 0) {
            ESP_LOGD(TAG, "send_event: forwarding %u bytes to protocomm ep=%s"
                     " event_id=0x%04"PRIx32,
                     out_len, eh_cp_feat_rpc_get_evt_ep(), event_id);
            eh_cp_rpc_out_set_buf(&o, out, out_len, true);
            out = NULL;
            r = eh_cp_rpc_ll_send_evt_out(&o);
            ESP_LOGD(TAG, "send_event: protocomm returned r=%d for 0x%04"PRIx32,
                     r, event_id);
        } else {
            if (r == ESP_OK) r = ESP_ERR_INVALID_SIZE;
            ESP_LOGE(TAG, "send_event: serialise failed event_id=0x%04"PRIx32": %s"
                     " (out=%p out_len=%u)",
                     event_id, esp_err_to_name(r), out, out_len);
        }
        if (out) free(out);
        return r;
    }

    ESP_LOGW(TAG, "send_event: no serialiser for event_id 0x%04"PRIx32, event_id);
    return ESP_ERR_NOT_FOUND;
}
#endif /* EH_CP_FEAT_RPC_READY */
