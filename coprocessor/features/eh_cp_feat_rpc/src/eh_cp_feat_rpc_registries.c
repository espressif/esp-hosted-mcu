/*
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO LTD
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

/* Flat arrays grown via realloc — req is sorted ascending by id_min, evt is append-only. */
#define EH_CP_RPC_TABLE_GROW_STEP  4u

typedef struct {
    uint16_t             id_min;
    uint16_t             id_max;
    eh_rpc_req_handler_t handler;   /* public API: returns its own buffer */
    eh_cp_rpc_req_prep_t prep;      /* in-tree: the core encodes into its frame */
    void                *ctx;
} rpc_req_entry_t;

typedef struct {
    uint16_t               id_min;
    uint16_t               id_max;
    eh_rpc_evt_serialise_t serialise;
    eh_cp_rpc_evt_prep_t   prep;
    void                  *ctx;
} rpc_evt_entry_t;

static rpc_req_entry_t *s_req_table = NULL;
static size_t           s_req_count = 0;
static size_t           s_req_cap   = 0;

static rpc_evt_entry_t *s_evt_table = NULL;
static size_t           s_evt_count = 0;
static size_t           s_evt_cap   = 0;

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

static bool ranges_overlap(uint16_t a_min, uint16_t a_max,
                            uint16_t b_min, uint16_t b_max)
{
    return (a_min <= b_max) && (b_min <= a_max);
}

static esp_err_t table_grow(void **table_ptr, size_t *cap,
                             size_t count, size_t element_size)
{
    if (count < *cap) return ESP_OK;

    size_t new_cap = *cap + EH_CP_RPC_TABLE_GROW_STEP;
    void *p = realloc(*table_ptr, new_cap * element_size);
    if (!p) {
        ESP_LOGE(TAG, "table_grow: realloc(%u slots × %u B) failed",
                 (unsigned int)new_cap, (unsigned int)element_size);
        return ESP_ERR_NO_MEM;
    }
    *table_ptr = p;
    *cap       = new_cap;
    return ESP_OK;
}

static esp_err_t req_register(uint16_t id_min, uint16_t id_max,
        eh_rpc_req_handler_t handler, eh_cp_rpc_req_prep_t prep, void *ctx)
{
    if (!handler && !prep) {
        ESP_LOGE(TAG, "rpc_req_register: NULL handler");
        return ESP_ERR_INVALID_ARG;
    }
    if (id_min > id_max) {
        ESP_LOGE(TAG, "rpc_req_register: id_min 0x%04x > id_max 0x%04x", id_min, id_max);
        return ESP_ERR_INVALID_ARG;
    }

    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < s_req_count; i++) {
        if (ranges_overlap(id_min, id_max, s_req_table[i].id_min, s_req_table[i].id_max)) {
            ESP_LOGE(TAG, "rpc_req_register: [0x%04x,0x%04x] overlaps [0x%04x,0x%04x]",
                     id_min, id_max, s_req_table[i].id_min, s_req_table[i].id_max);
            eh_cp_rpc_registry_unlock();
            return ESP_ERR_INVALID_STATE;
        }
    }

    esp_err_t gr = table_grow((void **)&s_req_table, &s_req_cap,
                               s_req_count, sizeof(rpc_req_entry_t));
    if (gr != ESP_OK) { eh_cp_rpc_registry_unlock(); return gr; }

    size_t ins = s_req_count;
    while (ins > 0 && s_req_table[ins - 1].id_min > id_min) {
        s_req_table[ins] = s_req_table[ins - 1];
        ins--;
    }
    s_req_table[ins] = (rpc_req_entry_t){ id_min, id_max, handler, prep, ctx };
    s_req_count++;

    ESP_LOGI(TAG, "++ RPC Req [%u]: [0x%04x->0x%04x] => %p%s (Total %u)",
             (unsigned int)ins, id_min, id_max, handler ? (void *)handler : (void *)prep,
             prep ? " framed" : "", (unsigned int)s_req_count);

    eh_cp_rpc_registry_unlock();
    return ESP_OK;
}

esp_err_t eh_cp_rpc_req_register(uint16_t id_min, uint16_t id_max,
                                          eh_rpc_req_handler_t handler, void *ctx)
{
    return handler ? req_register(id_min, id_max, handler, NULL, ctx) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_req_register_out(uint16_t id_min, uint16_t id_max,
        eh_cp_rpc_req_prep_t prep, void *ctx)
{
    return prep ? req_register(id_min, id_max, NULL, prep, ctx) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_req_unregister(uint16_t id_min, uint16_t id_max)
{
    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < s_req_count; i++) {
        if (s_req_table[i].id_min == id_min && s_req_table[i].id_max == id_max) {
            memmove(&s_req_table[i], &s_req_table[i + 1],
                    (s_req_count - i - 1) * sizeof(rpc_req_entry_t));
            s_req_count--;
            eh_cp_rpc_registry_unlock();
            ESP_LOGD(TAG, "-- RPC Req [%u]: [0x%04x,0x%04x]", (unsigned int)i, id_min, id_max);
            return ESP_OK;
        }
    }

    eh_cp_rpc_registry_unlock();
    ESP_LOGW(TAG, "rpc_req_unregister: [0x%04x,0x%04x] not found", id_min, id_max);
    return ESP_ERR_NOT_FOUND;
}

static esp_err_t evt_register(uint16_t id_min, uint16_t id_max,
        eh_rpc_evt_serialise_t serialise, eh_cp_rpc_evt_prep_t prep, void *ctx)
{
    if (!serialise && !prep) {
        ESP_LOGE(TAG, "rpc_evt_register: NULL serialise");
        return ESP_ERR_INVALID_ARG;
    }
    if (id_min > id_max) {
        ESP_LOGE(TAG, "rpc_evt_register: id_min 0x%04x > id_max 0x%04x", id_min, id_max);
        return ESP_ERR_INVALID_ARG;
    }

    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < s_evt_count; i++) {
        if (ranges_overlap(id_min, id_max, s_evt_table[i].id_min, s_evt_table[i].id_max)) {
            ESP_LOGE(TAG, "rpc_evt_register: [0x%04x,0x%04x] overlaps existing",
                     id_min, id_max);
            eh_cp_rpc_registry_unlock();
            return ESP_ERR_INVALID_STATE;
        }
    }

    esp_err_t gr = table_grow((void **)&s_evt_table, &s_evt_cap,
                               s_evt_count, sizeof(rpc_evt_entry_t));
    if (gr != ESP_OK) { eh_cp_rpc_registry_unlock(); return gr; }

    s_evt_table[s_evt_count++] = (rpc_evt_entry_t){ id_min, id_max, serialise, prep, ctx };

    ESP_LOGI(TAG, "++ RPC Evt [%u]: [0x%04x->0x%04x] => %p%s (Total %u)",
             (unsigned int)(s_evt_count - 1), id_min, id_max,
             serialise ? (void *)serialise : (void *)prep, prep ? " framed" : "",
             (unsigned int)s_evt_count);

    eh_cp_rpc_registry_unlock();
    return ESP_OK;
}

esp_err_t eh_cp_rpc_evt_register(uint16_t id_min, uint16_t id_max,
                                          eh_rpc_evt_serialise_t serialise, void *ctx)
{
    return serialise ? evt_register(id_min, id_max, serialise, NULL, ctx) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_evt_register_out(uint16_t id_min, uint16_t id_max,
        eh_cp_rpc_evt_prep_t prep, void *ctx)
{
    return prep ? evt_register(id_min, id_max, NULL, prep, ctx) : ESP_ERR_INVALID_ARG;
}

esp_err_t eh_cp_rpc_evt_unregister(uint16_t id_min, uint16_t id_max)
{
    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < s_evt_count; i++) {
        if (s_evt_table[i].id_min == id_min && s_evt_table[i].id_max == id_max) {
            memmove(&s_evt_table[i], &s_evt_table[i + 1],
                    (s_evt_count - i - 1) * sizeof(rpc_evt_entry_t));
            s_evt_count--;
            eh_cp_rpc_registry_unlock();
            ESP_LOGD(TAG, "-- RPC Evt [%u]: [0x%04x,0x%04x]", (unsigned int)i, id_min, id_max);
            return ESP_OK;
        }
    }

    eh_cp_rpc_registry_unlock();
    ESP_LOGW(TAG, "rpc_evt_unregister: [0x%04x,0x%04x] not found", id_min, id_max);
    return ESP_ERR_NOT_FOUND;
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

esp_err_t eh_cp_rpc_dispatch_req(uint32_t msg_id,
                                         const void *req_buf, uint16_t req_len,
                                         uint8_t **out_buf, uint16_t *out_len)
{
    eh_cp_rpc_out_t out = {0};
    esp_err_t r = eh_cp_rpc_dispatch_req_out(msg_id, req_buf, req_len, &out, out_buf, out_len);

    if (r == ESP_OK && out.write) {
        size_t n = 0;

        r = eh_cp_rpc_out_alloc_write(&out, 0, UINT16_MAX, out_buf, &n);
        *out_len = (uint16_t)n;
    }
    return r;
}

esp_err_t eh_cp_rpc_dispatch_req_out(uint32_t msg_id, const void *req_buf, uint16_t req_len,
        eh_cp_rpc_out_t *out, uint8_t **out_buf, uint16_t *out_len)
{
    ESP_LOGD(TAG, "dispatch_req: enter msg_id=0x%04"PRIx32""
             " req_len=%u req_table_count=%u",
             msg_id, req_len, (unsigned int)s_req_count);

    eh_cp_rpc_registry_lock();

    size_t lo = 0, hi = s_req_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if ((uint32_t)s_req_table[mid].id_max < msg_id) {
            lo = mid + 1;
        } else if ((uint32_t)s_req_table[mid].id_min > msg_id) {
            hi = mid;
        } else {
            eh_rpc_req_handler_t handler = s_req_table[mid].handler;
            eh_cp_rpc_req_prep_t prep = s_req_table[mid].prep;
            void *ctx = s_req_table[mid].ctx;
            eh_cp_rpc_registry_unlock();
            if (prep) {
                return prep(ctx, msg_id, req_buf, req_len, out);
            }
            const eh_rpc_req_params_t params = {
                .msg_id  = msg_id,
                .req_buf = (const uint8_t *)req_buf,
                .req_len = req_len,
                .out_buf = out_buf,
                .out_len = out_len,
            };
            return handler(ctx, &params);
        }
    }

    eh_cp_rpc_registry_unlock();
    ESP_LOGW(TAG, "dispatch_req: no handler for msg_id 0x%04"PRIx32, msg_id);

    /* Dump table on miss for diagnostics. */
    eh_cp_rpc_registry_lock();
    ESP_LOGW(TAG, "dispatch_req: registered req ranges (count=%u):", (unsigned int)s_req_count);
    for (size_t i = 0; i < s_req_count; i++) {
        ESP_LOGW(TAG, "  [%u] [0x%04x .. 0x%04x] handler=%p",
                 (unsigned int)i, s_req_table[i].id_min, s_req_table[i].id_max,
                 (void *)(uintptr_t)s_req_table[i].handler);
    }
    eh_cp_rpc_registry_unlock();
    return ESP_ERR_NOT_FOUND;
}

esp_err_t eh_cp_rpc_send_event(uint32_t event_id,
                                       const void *data, uint16_t len)
{
    ESP_LOGD(TAG, "send_event: enter event_id=0x%04"PRIx32""
             " data=%p len=%u evt_table_count=%u",
             event_id, data, len, (unsigned int)s_evt_count);

    eh_cp_rpc_registry_lock();

    for (size_t i = 0; i < s_evt_count; i++) {
        if (event_id < (uint32_t)s_evt_table[i].id_min) continue;
        if (event_id > (uint32_t)s_evt_table[i].id_max) continue;

        eh_rpc_evt_serialise_t serialise = s_evt_table[i].serialise;
        eh_cp_rpc_evt_prep_t prep = s_evt_table[i].prep;
        void *ctx = s_evt_table[i].ctx;
        eh_cp_rpc_registry_unlock();

        if (prep) {
            eh_cp_rpc_out_t o = {0};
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
            r = eh_cp_rpc_ll_send_evt_owned(out, (int)out_len);
            out = NULL;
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

    eh_cp_rpc_registry_unlock();
    ESP_LOGW(TAG, "send_event: no serialiser for event_id 0x%04"PRIx32, event_id);
    return ESP_ERR_NOT_FOUND;
}
#endif /* EH_CP_FEAT_RPC_READY */
