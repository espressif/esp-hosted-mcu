/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include "eh_cp_master_config.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "eh_cp_feat_rpc_ext_v2_bitmasks.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_scan.h"

static const char *TAG = "ehcp_wifi_scan";

uint32_t eh_cp_wifi_ap_rec_bitmask(const wifi_ap_record_t *ap)
{
	uint32_t m = 0;

	if (ap->phy_11b)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11b_BIT, m);
	if (ap->phy_11g)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11g_BIT, m);
	if (ap->phy_11n)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11n_BIT, m);
	if (ap->phy_lr)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_lr_BIT, m);
	if (ap->phy_11a)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11a_BIT, m);
	if (ap->phy_11ac)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11ac_BIT, m);
	if (ap->phy_11ax)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_phy_11ax_BIT, m);
	if (ap->wps)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_wps_BIT, m);
	if (ap->ftm_responder)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_ftm_responder_BIT, m);
	if (ap->ftm_initiator)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_ftm_initiator_BIT, m);
#if EH_CP_WIFI_GOT_AP_REC_AKM_DPP
	if (ap->akm_dpp)
		EH_CP_SET_BIT(WIFI_SCAN_AP_REC_akm_dpp_BIT, m);
#endif
	WIFI_SCAN_AP_SET_RESERVED_VAL(ap->reserved, m);
	return m;
}

uint32_t eh_cp_wifi_he_ap_bitmask(const wifi_he_ap_info_t *he)
{
	uint32_t m = he->bss_color & WIFI_HE_AP_INFO_BSS_COLOR_BITS;

	if (he->partial_bss_color)
		EH_CP_SET_BIT(WIFI_HE_AP_INFO_partial_bss_color_BIT, m);
	if (he->bss_color_disabled)
		EH_CP_SET_BIT(WIFI_HE_AP_INFO_bss_color_disabled_BIT, m);
	return m;
}

void eh_cp_wifi_ap_rec_log(const wifi_ap_record_t *ap)
{
	ESP_LOGD(TAG, "Ssid: %s, Bssid: " MACSTR, ap->ssid, MAC2STR(ap->bssid));
	ESP_LOGD(TAG, "Primary: %u Second: %u Rssi: %d Authmode: %u",
		ap->primary, ap->second, ap->rssi, ap->authmode);
	ESP_LOGD(TAG, "PairwiseCipher: %u Groupcipher: %u Ant: %u",
		ap->pairwise_cipher, ap->group_cipher, ap->ant);
	ESP_LOGD(TAG, "Bitmask: 11b:%u g:%u n:%u a:%u ac:%u ax:%u lr:%u wps:%u ftm_resp:%u ftm_ini:%u res: %u",
		ap->phy_11b, ap->phy_11g, ap->phy_11n,
		ap->phy_11a, ap->phy_11ac, ap->phy_11ax,
		ap->phy_lr, ap->wps, ap->ftm_responder,
		ap->ftm_initiator, ap->reserved);
	ESP_LOGD(TAG, "Country cc:%c%c schan: %u nchan: %u max_tx_pow: %d policy: %u",
		ap->country.cc[0], ap->country.cc[1], ap->country.schan, ap->country.nchan,
		ap->country.max_tx_power, ap->country.policy);
	ESP_LOGD(TAG, "HE_AP: bss_color %d, partial_bss_color %d, bss_color_disabled %d",
		ap->he_ap.bss_color, ap->he_ap.partial_bss_color, ap->he_ap.bss_color_disabled);
}

int eh_cp_wifi_scan_ap_list_get(uint16_t *number, wifi_ap_record_t **list)
{
	uint16_t ap_count = 0;
	int ret;

	*list = NULL;
	ESP_LOGD(TAG, "n_elem_scan_list predicted: %u", *number);

	ret = esp_wifi_scan_get_ap_num(&ap_count);
	if (ret || !ap_count) {
		ESP_LOGE(TAG, "esp_wifi_scan_get_ap_num: ret: %d num_ap_scanned:%u", ret, *number);
		*number = 0;
		return ret;
	}
	if (*number > ap_count) {
		ESP_LOGD(TAG, "n_elem_scan_list asked %u, only %u scanned", *number, ap_count);
		*number = ap_count;
	}
	if (!*number) {
		return 0;
	}

	*list = calloc(*number, sizeof(wifi_ap_record_t));
	if (!*list) {
		*number = 0;
		return 1; /* resp value hosts already get for this failure */
	}

	ret = esp_wifi_scan_get_ap_records(number, *list);
	if (ret) {
		ESP_LOGE(TAG, "Failed to scan ap records");
		free(*list);
		*list = NULL;
		*number = 0;
	}
	return ret;
}
