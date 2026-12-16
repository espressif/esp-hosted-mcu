/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __ESP_HOSTED_CP_H__
#define __ESP_HOSTED_CP_H__

#include "esp_err.h"
#include "eh_cp_master_config.h"
#include "eh_common_interface.h"

#ifdef __cplusplus
extern "C" {
#endif


/**
 * @brief Initialize the ESP-Hosted network coprocessor
 *
 * This function initializes the ESP-Hosted Co-Processor (CP)
 * component transport layer. RPC handlers are registered separately
 * via constructor-based auto-registration when components are linked.
 *
 * Call it from app_main() after the app has set up what host requests
 * need, for example nvs_flash_init(): host requests can arrive before it
 * returns. It returns once feature init has finished, so the app can use
 * feature APIs right after it, or ESP_ERR_TIMEOUT after 10 s. A second
 * call returns ESP_OK once feature init has finished.
 *
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t eh_cp_init(void);

/**
 * @brief Deinitialize ESP-Hosted Co-Processor
 *
 * This function deinitializes the ESP-Hosted Co-Processor component, including
 * the RPC command registry.
 *
 * On ESP_ERR_TIMEOUT a datapath task did not stop and nothing was released.
 * eh_cp_init() then returns ESP_ERR_INVALID_STATE until a later
 * eh_cp_deinit() succeeds.
 *
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t eh_cp_deinit(void);

/* Traffic per interface. rx: from the host over the bus; tx: from the air (or the
 * CP) to the host. eb: the Wi-Fi RX buffer, NULL otherwise. NULL cb clears. */
typedef esp_err_t (*eh_cp_traffic_cb_t)(void *buf, uint16_t len, void *eb);

esp_err_t          eh_cp_set_traffic_rx_cb(eh_if_type_t if_type, eh_cp_traffic_cb_t cb);
eh_cp_traffic_cb_t eh_cp_get_traffic_rx_cb(eh_if_type_t if_type);
esp_err_t          eh_cp_set_traffic_tx_cb(eh_if_type_t if_type, eh_cp_traffic_cb_t cb);
eh_cp_traffic_cb_t eh_cp_get_traffic_tx_cb(eh_if_type_t if_type);

#ifdef __cplusplus
}
#endif

#endif /* __ESP_HOSTED_CP_H__ */
