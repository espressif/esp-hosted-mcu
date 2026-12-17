/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Host run-time tuning: one set/get/clear for every host tunable.
 *
 *   eh_host_set_tuning(id, &t);    set one tunable from the union member of id
 *   eh_host_get_tuning(id, &t);    read the value in use into the union member of id
 *   eh_host_clear_tuning(id);      remove it: the host behaves as if it was never set
 *
 *   id         union member   default                                       transports
 *   STA_TX_Q   .sta_tx_q      STA_TX_REALTIME(), or the menuconfig value    SDIO
 *                             (ESP_HOSTED_HOST_STA_TX_Q_TUNING)
 *
 * A value is kept in RAM until the host reboots; a co-processor reset does not
 * change it. It can be set before or after init.
 */

#ifndef EH_HOST_TUNING_H_
#define EH_HOST_TUNING_H_

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    STA_TX_Q = 0,       /* station TX queue: Wi-Fi station data that the application sends.
                           Member: .sta_tx_q */
    TUNING_ID_MAX,      /* number of ids; not a tunable */
} eh_host_tuning_id_t;

/* ---- STA_TX_Q: what a send does when the station TX queue is full ----
 *
 * The queue is full when the link sends slower than the application
 * (weak signal, congested channel, slow Wi-Fi rate).
 */

typedef enum {
    /* The send waits until the queue has space. No frame is lost; the
     * application is slowed down to the link speed. While it waits, received
     * traffic is slowed down too. */
    BLOCK_ON_Q_FULL = 0,
    /* The send fails after enqueue_timeout_ms. The frame is not sent.
     *   UDP: sendto() returns -1, errno ENOMEM (as ESP-IDF Wi-Fi). The application can lower its rate;
     *        it should wait (for example one tick) before it sends again.
     *   TCP: no error to the application; TCP sends the segment again later.
     * Received traffic keeps more of the link while TX is full. */
    FAIL_TIMEOUT_ON_Q_FULL = 1,
} eh_host_sta_tx_q_full_t;

typedef struct {
    eh_host_sta_tx_q_full_t on_q_full;  /* what to do when the TX queue is full */
    uint16_t enqueue_timeout_ms;        /* FAIL_TIMEOUT only: how long a frame waits for queue
                                           space before the send fails (0: fail at once).
                                           Rounded down to FreeRTOS ticks */
    uint16_t block_small_pkt_len;       /* FAIL_TIMEOUT only: packets of this length (bytes,
                                           Ethernet frame) or shorter block as with BLOCK.
                                           Keeps TCP ACK, ping reply and RTCP. 0: none */
    int16_t  small_pkt_timeout_ms;      /* FAIL_TIMEOUT only: how long such a small packet waits
                                           before the send fails. -1: no limit (blocks as with
                                           BLOCK); 0: fails at once. A small packet waits on the
                                           lwIP thread, so a limit caps that stall.
                                           Rounded down to FreeRTOS ticks */
} eh_host_sta_tx_q_tuning_t;

/* Presets. A zero-filled eh_host_sta_tx_q_tuning_t is the same as STA_TX_BLOCKING(). */

/* Bulk transfer, TCP: no frame lost, highest TX throughput. */
#define STA_TX_BLOCKING()   { .on_q_full = BLOCK_ON_Q_FULL, .enqueue_timeout_ms = 0, .block_small_pkt_len = 0, .small_pkt_timeout_ms = -1 }
/* Live audio/video over UDP: the application sees a full link at once and
 * received traffic stays responsive. */
#define STA_TX_REALTIME()   { .on_q_full = FAIL_TIMEOUT_ON_Q_FULL, .enqueue_timeout_ms = 0, .block_small_pkt_len = 256, .small_pkt_timeout_ms = 10 }

/* Value of one tunable. The id passed with it selects the member. */
typedef union {
    eh_host_sta_tx_q_tuning_t sta_tx_q;     /* STA_TX_Q */
} eh_host_tuning_t;

/**
 * Set one host tunable from the member of t that belongs to id.
 *
 * @return ESP_OK
 *         ESP_ERR_INVALID_ARG    unknown id, t NULL, or a field out of range
 *         ESP_ERR_NOT_SUPPORTED  the transport in use does not have this tunable
 */
esp_err_t eh_host_set_tuning(eh_host_tuning_id_t id, const eh_host_tuning_t *t);

/**
 * Read the value in use for id into the member of t that belongs to id.
 * When the tunable is not set (or cleared), this is the default (see the table above).
 *
 * @return ESP_OK, ESP_ERR_INVALID_ARG (unknown id or t NULL)
 */
esp_err_t eh_host_get_tuning(eh_host_tuning_id_t id, eh_host_tuning_t *t);

/**
 * Remove one host tunable. The host then behaves as if it was never set:
 * the default in the table above.
 *
 * @return ESP_OK (also when it was not set), ESP_ERR_INVALID_ARG (unknown id)
 */
esp_err_t eh_host_clear_tuning(eh_host_tuning_id_t id);

/* Example:
 *
 *   eh_host_tuning_t t = { .sta_tx_q = STA_TX_REALTIME() };
 *   eh_host_set_tuning(STA_TX_Q, &t);
 *   eh_host_get_tuning(STA_TX_Q, &t);    // t.sta_tx_q = value in use
 *   ...
 *   eh_host_clear_tuning(STA_TX_Q);      // as if never set
 */

#ifdef __cplusplus
}
#endif

#endif /* EH_HOST_TUNING_H_ */
