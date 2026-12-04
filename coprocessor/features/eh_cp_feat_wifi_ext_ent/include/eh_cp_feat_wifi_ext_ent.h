/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EH_CP_FEAT_WIFI_EXT_ENT_H
#define EH_CP_FEAT_WIFI_EXT_ENT_H

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t eh_cp_feat_wifi_ext_ent_init(void);
esp_err_t eh_cp_feat_wifi_ext_ent_deinit(void);

/* Cert state ownership — called by RPC handlers and on deinit */
void eh_cp_feat_wifi_ext_ent_free_all_certs(void);
void eh_cp_feat_wifi_ext_ent_free_ca_cert(void);

/* The supplicant keeps the pointers it is given, so the cert state owns the
 * buffers. Set: copy the new buffers, hand them to the supplicant, then wipe
 * and free the old ones; on any failure the old state stays in place.
 * Returns ESP_ERR_NO_MEM if a copy fails, else ESP_OK with the supplicant
 * result in *sup_ret. Lengths must be >= 0; data may be NULL only for 0. */
esp_err_t eh_cp_feat_wifi_ext_ent_set_ca_cert(const uint8_t *data, int len, int *sup_ret);
esp_err_t eh_cp_feat_wifi_ext_ent_set_cert_and_key(const uint8_t *cert, int cert_len,
                                                   const uint8_t *key, int key_len,
                                                   const uint8_t *pw, int pw_len,
                                                   int *sup_ret);

/* Clear: drop the supplicant's reference, then wipe and free. */
void eh_cp_feat_wifi_ext_ent_clear_ca_cert(void);
void eh_cp_feat_wifi_ext_ent_clear_cert_and_key(void);

#ifdef __cplusplus
}
#endif

#endif /* EH_CP_FEAT_WIFI_EXT_ENT_H */
