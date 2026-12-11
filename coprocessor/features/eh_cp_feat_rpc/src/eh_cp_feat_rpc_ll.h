/*
 * SPDX-FileCopyrightText: 2024-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EH_CP_FEAT_RPC_LL_H
#define EH_CP_FEAT_RPC_LL_H

/* Private low-level RPC interface — eh_cp_feat_rpc internal only.
 * Implemented by eh_cp_feat_rpc_core.c (default) or, with
 * ESP_HOSTED_CP_RPC_LL_PROTOCOMM, eh_cp_feat_rpc_ll.c + _ll_compat.c.
 * The eh_cp_protocomm_* names predate the core path; no protocomm is used there. */

#include "esp_err.h"
#include "protocomm.h"
#include "eh_cp_rpc_out.h"
#include <stdbool.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* pserial queue item type */
#define PROTO_REQ_ENDPOINT                  (0)
#define PROTO_EVT_ENDPOINT                  (1)
#define PROTO_INVALID_RPC_MSG_ID            (-1)

/* Transport callback types */
typedef esp_err_t (*protocomm_write_ll_cb_t)(uint8_t *data, ssize_t len);
typedef ssize_t   (*protocomm_read_ll_cb_t)(uint8_t *data, ssize_t len);

esp_err_t eh_cp_protocomm_init(protocomm_write_ll_cb_t write_cb,
                                        protocomm_read_ll_cb_t  read_cb);
esp_err_t eh_cp_protocomm_deinit(void);

esp_err_t eh_cp_rpc_set_endpoints(const char *req_ep, int req_ep_size,
                                           const char *evt_ep, int evt_ep_size);

const char *eh_cp_rpc_get_req_ep(void);
const char *eh_cp_rpc_get_evt_ep(void);

/* Serial RX callback of the transport: copies the request and queues it. */
esp_err_t eh_cp_rpc_ll_rx(void *buf, uint16_t len, void *eb);
esp_err_t eh_cp_protocomm_process_rpc_req(uint8_t *data, int len);
esp_err_t eh_cp_protocomm_process_rpc_evt(const char *epname,
                                                   int event_id,
                                                   void *data, int size);

/* Serial transport helpers — implemented in ext_rpc_serial.c. */
esp_err_t eh_cp_feat_rpc_serial_tx_lock_init(void);
esp_err_t eh_cp_feat_rpc_serial_write(uint8_t *data, ssize_t len);
ssize_t   eh_cp_feat_rpc_serial_read(uint8_t *data, ssize_t len);

/* Protocomm path only. */
protocomm_t *eh_cp_protocomm_get_instance(void);

bool eh_cp_rpc_ll_is_ready(void);
/* Sends a prepared event; the frame is allocated here and owned by the RPC path. Calls done. */
esp_err_t eh_cp_rpc_ll_send_evt_out(eh_cp_rpc_out_t *out);

/* Makes out send buf as it is. owned: done frees buf. */
void eh_cp_rpc_out_set_buf(eh_cp_rpc_out_t *out, uint8_t *buf, uint16_t len, bool owned);
/* An owned buffer set by eh_cp_rpc_out_set_buf() moves to the caller, no copy:
 * the caller frees it and does not call done. False for any other out. */
bool eh_cp_rpc_out_take_buf(eh_cp_rpc_out_t *out, uint8_t **buf, uint16_t *len);

/* size, cap check, alloc(head + size), write, length check; done on every path.
 * On ESP_OK *buf is the allocation start and *total = head + size. */
esp_err_t eh_cp_rpc_out_alloc_write(eh_cp_rpc_out_t *out, size_t head, size_t max,
		uint8_t **buf, size_t *total);

/* Fills out with the response of msg_id; a public-API handler's buffer is wrapped. */
esp_err_t eh_cp_rpc_dispatch_req_out(uint32_t msg_id, const void *req_buf, uint16_t req_len,
		eh_cp_rpc_out_t *out);

esp_err_t eh_cp_rpc_dispatch_req(uint32_t msg_id,
                                         const void *req_buf, uint16_t req_len,
                                         uint8_t **out_buf, uint16_t *out_len);


typedef struct eh_cp_rpc_config_s {
    const char *endpoint_name;
    esp_err_t (*handler)(uint32_t session_id,
                         const uint8_t *inbuf, ssize_t inlen,
                         uint8_t **outbuf, ssize_t *outlen,
                         void *priv_data);
    void *priv_data;
} eh_cp_rpc_config_t;

#if EH_CP_LEGACY_ADD_ENDPOINT_API
esp_err_t eh_cp_protocomm_add_endpoint(const eh_cp_rpc_config_t *config);
esp_err_t eh_cp_protocomm_remove_endpoint(const char *endpoint_name);
#endif

#ifdef __cplusplus
}
#endif

#endif /* EH_CP_FEAT_RPC_LL_H */
