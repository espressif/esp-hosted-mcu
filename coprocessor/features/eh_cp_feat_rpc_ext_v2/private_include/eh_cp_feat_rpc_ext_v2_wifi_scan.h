/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Wi-Fi scan helpers shared by the protobuf-c and nanopb handlers.
 * No codec types here: IDF structs in, plain values out. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_WIFI_SCAN_H
#define EH_CP_FEAT_RPC_EXT_V2_WIFI_SCAN_H

#include <stdint.h>
#include "esp_wifi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* wifi_ap_record.bitmask: phy/wps/ftm flags and the reserved bits. */
uint32_t eh_cp_wifi_ap_rec_bitmask(const wifi_ap_record_t *ap);

/* wifi_he_ap_info.bitmask: bss_color and its two flags. */
uint32_t eh_cp_wifi_he_ap_bitmask(const wifi_he_ap_info_t *he);

void eh_cp_wifi_ap_rec_log(const wifi_ap_record_t *ap);

/* Fetch up to *number records, clamped to what the radio holds, so a wrong
 * host count cannot become a large allocation. On return *number is the
 * count fetched and *list (caller frees) is NULL when it is 0.
 * Returns the value for the response 'resp' field: 0, an esp_err_t, or 1
 * when the list allocation fails. */
int eh_cp_wifi_scan_ap_list_get(uint16_t *number, wifi_ap_record_t **list);

#ifdef __cplusplus
}
#endif

#endif
