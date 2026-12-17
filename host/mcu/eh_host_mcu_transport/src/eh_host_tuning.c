/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Host run-time tuning (eh_host_tuning.h). Values live in RAM and the bus reads
 * them per frame without a lock. A set writes BLOCK first and the new action
 * last, so frames block while it runs; one frame that read the old action just
 * before can use old and new limits together. */

#include "eh_host_tuning.h"
#include "eh_host_tuning_priv.h"
#include "eh_host_port_master_config.h"
#include "eh_host_port_sync.h"

/* Boot default: STA_TX_BLOCKING(), or the menuconfig value (ESP_HOSTED_HOST_STA_TX_Q_TUNING). */
#define STA_TX_Q_DEFAULT_ON_FULL \
    (EH_HOST_PORT_STA_TX_Q_FAIL_TIMEOUT ? FAIL_TIMEOUT_ON_Q_FULL : BLOCK_ON_Q_FULL)

static volatile eh_host_sta_tx_q_full_t s_sta_tx_q_on_full = STA_TX_Q_DEFAULT_ON_FULL;
static volatile uint16_t s_sta_tx_q_timeout_ms = EH_HOST_PORT_STA_TX_Q_ENQUEUE_TIMEOUT_MS;
static volatile uint16_t s_sta_tx_q_block_len = EH_HOST_PORT_STA_TX_Q_BLOCK_SMALL_PKT_LEN;
static volatile int16_t s_sta_tx_q_small_timeout_ms = EH_HOST_PORT_STA_TX_Q_SMALL_PKT_TIMEOUT_MS;

static void sta_tx_q_apply(const eh_host_sta_tx_q_tuning_t *v)
{
    s_sta_tx_q_on_full = BLOCK_ON_Q_FULL;
    s_sta_tx_q_timeout_ms = v->enqueue_timeout_ms;
    s_sta_tx_q_block_len = v->block_small_pkt_len;
    s_sta_tx_q_small_timeout_ms = v->small_pkt_timeout_ms;
    s_sta_tx_q_on_full = v->on_q_full;
}

esp_err_t eh_host_set_tuning(eh_host_tuning_id_t id, const eh_host_tuning_t *t)
{
    if (!t)
        return ESP_ERR_INVALID_ARG;

    switch (id) {
    case STA_TX_Q:
        if (t->sta_tx_q.on_q_full != BLOCK_ON_Q_FULL &&
            t->sta_tx_q.on_q_full != FAIL_TIMEOUT_ON_Q_FULL)
            return ESP_ERR_INVALID_ARG;
        if (t->sta_tx_q.small_pkt_timeout_ms < -1)
            return ESP_ERR_INVALID_ARG;
#if EH_HOST_PORT_TRANSPORT_IN_USE != EH_HOST_PORT_TRANSPORT_SDIO
        return ESP_ERR_NOT_SUPPORTED;
#else
        sta_tx_q_apply(&t->sta_tx_q);
        return ESP_OK;
#endif
    default:
        return ESP_ERR_INVALID_ARG;
    }
}

esp_err_t eh_host_get_tuning(eh_host_tuning_id_t id, eh_host_tuning_t *t)
{
    if (!t)
        return ESP_ERR_INVALID_ARG;

    switch (id) {
    case STA_TX_Q:
        t->sta_tx_q.on_q_full = s_sta_tx_q_on_full;
        t->sta_tx_q.enqueue_timeout_ms = s_sta_tx_q_timeout_ms;
        t->sta_tx_q.block_small_pkt_len = s_sta_tx_q_block_len;
        t->sta_tx_q.small_pkt_timeout_ms = s_sta_tx_q_small_timeout_ms;
        return ESP_OK;
    default:
        return ESP_ERR_INVALID_ARG;
    }
}

esp_err_t eh_host_clear_tuning(eh_host_tuning_id_t id)
{
    static const eh_host_sta_tx_q_tuning_t sta_tx_q_default = {
        .on_q_full = STA_TX_Q_DEFAULT_ON_FULL,
        .enqueue_timeout_ms = EH_HOST_PORT_STA_TX_Q_ENQUEUE_TIMEOUT_MS,
        .block_small_pkt_len = EH_HOST_PORT_STA_TX_Q_BLOCK_SMALL_PKT_LEN,
        .small_pkt_timeout_ms = EH_HOST_PORT_STA_TX_Q_SMALL_PKT_TIMEOUT_MS,
    };

    switch (id) {
    case STA_TX_Q:
        sta_tx_q_apply(&sta_tx_q_default);
        return ESP_OK;
    default:
        return ESP_ERR_INVALID_ARG;
    }
}

uint32_t eh_host_tuning_sta_tx_q_wait_ms(uint16_t len)
{
    if (s_sta_tx_q_on_full != FAIL_TIMEOUT_ON_Q_FULL)
        return EH_HOST_PORT_WAIT_FOREVER;
    if (len <= s_sta_tx_q_block_len)
        return s_sta_tx_q_small_timeout_ms < 0 ? EH_HOST_PORT_WAIT_FOREVER
                                               : (uint32_t)s_sta_tx_q_small_timeout_ms;
    return s_sta_tx_q_timeout_ms;
}
