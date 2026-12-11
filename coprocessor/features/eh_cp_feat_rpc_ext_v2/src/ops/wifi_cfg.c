/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_err.h"
#include "esp_log.h"
#include "eh_cp_master_config.h"
#include "eh_cp_feat_rpc_ext_v2_bitmasks.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#include <inttypes.h>
#include "esp_private/wifi.h"
#include "eh_common.h"

static const char *TAG = "ehcp_wifi_init";

#define PRINT_HEADER() ESP_LOGI(TAG, "     Wifi Init Param | Default |    Host |  Actual");

#define PRINT_FOOTER() ESP_LOGI(TAG, " End Wifi Init Param |");

#define PRINT_USE_HOST_VALUE(param_str, default, host, final)        \
	ESP_LOGD(TAG, "%20s | %7"PRIu16" | %7"PRIi32" | %7"PRIi16, param_str, default, (int32_t)(host), final);

#define PRINT_USE_DEFAULT_VALUE(param_str, default, host, final)     \
	ESP_LOGW(TAG, "%20s | %7"PRIu16" | %7"PRIi32" | %7"PRIi16, param_str, default, host, final);

#define PRINT_USE_HOST_VALUE_BOOL(param_str, default, host, final)		\
	ESP_LOGD(TAG, "%20s | %7"PRIu16" | %7"PRIi16" | %7"PRIi16, param_str, default, host, final);

#define PRINT_USE_DEFAULT_VALUE_BOOL(param_str, default, host, final)	\
	ESP_LOGI(TAG, "%20s | %7"PRIu16" | %7"PRIi16" | %7"PRIi16, param_str, default, host, final);

#define PRINT_HEX64_USE_HOST_VALUE(param_str, default, host, final)		\
	ESP_LOGD(TAG, "%20s | 0x%5"PRIx16" | 0x%08lx%08lx | 0x%08lx%08lx", param_str, default, \
			EH_HI32(host), EH_LO32(host), EH_HI32(final), EH_LO32(final));

#define PRINT_HEX64_USE_DEFAULT_VALUE(param_str, default, host, final) \
	ESP_LOGW(TAG, "%20s | %7"PRIx16" | %08lx%08lx | %08lx%08lx", param_str, default, \
			EH_HI32(host), EH_LO32(host), EH_HI32(final), EH_LO32(final));

#define USE_HOST_VALUE(PARAM_STR, DEFAULT, PARAM) \
  do {                                            \
    dst_config->PARAM = src_config->PARAM;        \
    PRINT_USE_HOST_VALUE(PARAM_STR,               \
        DEFAULT,                                  \
        src_config->PARAM,                        \
        dst_config->PARAM);                       \
  } while(0);

#define USE_HOST_VALUE_BOOL(PARAM_STR, DEFAULT, PARAM) \
  do {                                                 \
    dst_config->PARAM = src_config->PARAM;             \
    PRINT_USE_HOST_VALUE_BOOL(PARAM_STR,               \
        DEFAULT,                                       \
        src_config->PARAM,                             \
        dst_config->PARAM);                            \
  } while(0);

#define USE_DEFAULT_VALUE(PARAM_STR, DEFAULT, PARAM) \
  do {                                               \
    dst_config->PARAM = DEFAULT;                     \
    PRINT_USE_DEFAULT_VALUE(PARAM_STR,               \
        DEFAULT,                                     \
        src_config->PARAM,                           \
        dst_config->PARAM);                          \
  } while(0);

#define USE_DEFAULT_VALUE_BOOL(PARAM_STR, DEFAULT, PARAM) \
  do {                                                    \
    dst_config->PARAM = DEFAULT;                          \
    PRINT_USE_DEFAULT_VALUE_BOOL(PARAM_STR,               \
        DEFAULT,                                          \
        src_config->PARAM,                                \
        dst_config->PARAM);                               \
  } while(0);

int eh_cp_wifi_set_mode_check(wifi_mode_t mode)
{
#if EH_CP_TRANSPORT_USB_RNDIS
	/* One standard RNDIS function is a single Ethernet pipe. */
	if (mode == WIFI_MODE_APSTA) {
		ESP_LOGE("ehcp_wifi_cfg", "RNDIS carries one interface; APSTA is not supported");
		return ESP_ERR_INVALID_ARG;
	}
#endif
	return 0;
}

uint32_t eh_cp_wifi_sta_cfg_bitmask(const wifi_sta_config_t *sta, bool with_reserved)
{
	uint32_t m = 0;

	if (sta->rm_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_rm_enabled, m);
	if (sta->btm_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_btm_enabled, m);
	if (sta->mbo_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_mbo_enabled, m);
	if (sta->ft_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_ft_enabled, m);
	if (sta->owe_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_owe_enabled, m);
	if (sta->transition_disable)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_transition_disable, m);
#if EH_CP_WIFI_GOT_WPA3_COMPATIBLE_MODE
	if (sta->disable_wpa3_compatible_mode)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_1_disable_wpa3_compat, m);
#endif
	if (with_reserved) {
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
		WIFI_STA_CONFIG_1_SET_RESERVED_VAL(sta->reserved1, m);
#else
		WIFI_STA_CONFIG_1_SET_RESERVED_VAL(sta->reserved, m);
#endif
	}
	return m;
}

uint32_t eh_cp_wifi_sta_cfg_he_bitmask(const wifi_sta_config_t *sta, bool with_reserved)
{
	uint32_t m = 0;

	if (sta->he_dcm_set)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_dcm_set_BIT, m);
	/* the two DCM constellation fields are two bits wide */
	m |= (sta->he_dcm_max_constellation_tx & 0x03u) << WIFI_STA_CONFIG_2_he_dcm_max_constellation_tx_BITS;
	m |= (sta->he_dcm_max_constellation_rx & 0x03u) << WIFI_STA_CONFIG_2_he_dcm_max_constellation_rx_BITS;
	if (sta->he_mcs9_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_mcs9_enabled_BIT, m);
	if (sta->he_su_beamformee_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_su_beamformee_disabled_BIT, m);
	if (sta->he_trig_su_bmforming_feedback_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_su_bmforming_feedback_disabled_BIT, m);
	if (sta->he_trig_mu_bmforming_partial_feedback_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_mu_bmforming_partial_feedback_disabled_BIT, m);
	if (sta->he_trig_cqi_feedback_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_he_trig_cqi_feedback_disabled_BIT, m);
#if EH_CP_WIFI_GOT_STA_VHT_CFG
	if (sta->vht_su_beamformee_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_su_beamformee_disabled, m);
	if (sta->vht_mu_beamformee_disabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_mu_beamformee_disabled, m);
	if (sta->vht_mcs8_enabled)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_vht_mcs8_enabled, m);
#endif
#if EH_CP_WIFI_GOT_STA_MAX_BW_NEG
	if (sta->max_bandwidth_negotiation_enabled_2g)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_2g_BIT, m);
	if (sta->max_bandwidth_negotiation_enabled_5g)
		EH_CP_SET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_5g_BIT, m);
#endif
	if (with_reserved) {
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
		WIFI_STA_CONFIG_2_SET_RESERVED_VAL(sta->reserved2, m);
#else
		WIFI_STA_CONFIG_2_SET_RESERVED_VAL(sta->he_reserved, m);
#endif
	}
	return m;
}

#if EH_CP_SOC_WIFI_HE
uint32_t eh_cp_wifi_itwt_cfg_bitmask_1(const wifi_twt_setup_config_t *cfg)
{
	uint32_t m = 0;

	if (cfg->trigger)
		EH_CP_SET_BIT(WIFI_ITWT_CONFIG_1_trigger_BIT, m);
	if (cfg->flow_type)
		EH_CP_SET_BIT(WIFI_ITWT_CONFIG_1_flow_type_BIT, m);
	/* flow_id is three bits, wake_invl_expn five */
	m |= (cfg->flow_id & 0x07u) << WIFI_ITWT_CONFIG_1_flow_id_BIT;
	m |= (cfg->wake_invl_expn & 0x1Fu) << WIFI_ITWT_CONFIG_1_wake_invl_expn_BIT;
	if (cfg->wake_duration_unit)
		EH_CP_SET_BIT(WIFI_ITWT_CONFIG_1_wake_duration_unit_BIT, m);
	return m;
}

void eh_cp_wifi_itwt_cfg_apply_bitmask_1(wifi_twt_setup_config_t *cfg, uint32_t m)
{
	cfg->trigger = EH_CP_GET_BIT(WIFI_ITWT_CONFIG_1_trigger_BIT, m);
	cfg->flow_type = EH_CP_GET_BIT(WIFI_ITWT_CONFIG_1_flow_type_BIT, m);
	cfg->flow_id = (m >> WIFI_ITWT_CONFIG_1_flow_id_BIT) & 0x07;
	cfg->wake_invl_expn = (m >> WIFI_ITWT_CONFIG_1_wake_invl_expn_BIT) & 0x1F;
	cfg->wake_duration_unit = EH_CP_GET_BIT(WIFI_ITWT_CONFIG_1_wake_duration_unit_BIT, m);
	cfg->reserved = WIFI_ITWT_CONFIG_1_GET_RESERVED_VAL(m);
}

#endif
void eh_cp_wifi_sta_cfg_apply_bitmask(wifi_sta_config_t *sta, uint32_t m)
{
	sta->rm_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_rm_enabled, m);
	sta->btm_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_btm_enabled, m);
	sta->mbo_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_mbo_enabled, m);
	sta->ft_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_ft_enabled, m);
	sta->owe_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_owe_enabled, m);
	sta->transition_disable = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_transition_disable, m);
#if EH_CP_WIFI_GOT_WPA3_COMPATIBLE_MODE
	sta->disable_wpa3_compatible_mode = EH_CP_GET_BIT(WIFI_STA_CONFIG_1_disable_wpa3_compat, m);
#endif
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
	sta->reserved1 = WIFI_STA_CONFIG_1_GET_RESERVED_VAL(m);
#else
	sta->reserved = WIFI_STA_CONFIG_1_GET_RESERVED_VAL(m);
#endif
}

void eh_cp_wifi_sta_cfg_apply_he_bitmask(wifi_sta_config_t *sta, uint32_t m)
{
	sta->he_dcm_set = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_dcm_set_BIT, m);
	sta->he_dcm_max_constellation_tx = (m >> WIFI_STA_CONFIG_2_he_dcm_max_constellation_tx_BITS) & 0x03;
	sta->he_dcm_max_constellation_rx = (m >> WIFI_STA_CONFIG_2_he_dcm_max_constellation_rx_BITS) & 0x03;
	sta->he_mcs9_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_mcs9_enabled_BIT, m);
	sta->he_su_beamformee_disabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_su_beamformee_disabled_BIT, m);
	sta->he_trig_su_bmforming_feedback_disabled =
		EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_trig_su_bmforming_feedback_disabled_BIT, m);
	sta->he_trig_mu_bmforming_partial_feedback_disabled =
		EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_trig_mu_bmforming_partial_feedback_disabled_BIT, m);
	sta->he_trig_cqi_feedback_disabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_he_trig_cqi_feedback_disabled_BIT, m);
#if EH_CP_WIFI_GOT_STA_VHT_CFG
	sta->vht_su_beamformee_disabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_vht_su_beamformee_disabled, m);
	sta->vht_mu_beamformee_disabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_vht_mu_beamformee_disabled, m);
	sta->vht_mcs8_enabled = EH_CP_GET_BIT(WIFI_STA_CONFIG_2_vht_mcs8_enabled, m);
#endif
#if EH_CP_WIFI_GOT_STA_MAX_BW_NEG
	sta->max_bandwidth_negotiation_enabled_2g =
		EH_CP_GET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_2g_BIT, m);
	sta->max_bandwidth_negotiation_enabled_5g =
		EH_CP_GET_BIT(WIFI_STA_CONFIG_2_max_bandwidth_negotiation_enabled_5g_BIT, m);
#endif
#if EH_CP_WIFI_NEW_RESERVED_FIELDS
	sta->reserved2 = WIFI_STA_CONFIG_2_GET_RESERVED_VAL(m);
#else
	sta->he_reserved = WIFI_STA_CONFIG_2_GET_RESERVED_VAL(m);
#endif
}

uint32_t eh_cp_wifi_sta_info_bitmask(const wifi_sta_info_t *sta)
{
	uint32_t m = 0;

	if (sta->phy_11b)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11b_BIT, m);
	if (sta->phy_11g)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11g_BIT, m);
	if (sta->phy_11n)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11n_BIT, m);
	if (sta->phy_lr)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_lr_BIT, m);
	if (sta->phy_11ax)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11ax_BIT, m);
	if (sta->phy_11a)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11a_BIT, m);
	if (sta->phy_11ac)
		EH_CP_SET_BIT(WIFI_STA_INFO_phy_11ac_BIT, m);
	if (sta->is_mesh_child)
		EH_CP_SET_BIT(WIFI_STA_INFO_is_mesh_child_BIT, m);
	WIFI_STA_INFO_SET_RESERVED_VAL(sta->reserved, m);
	return m;
}

/* Merge host-supplied wifi_init_config with CP defaults; logs changed fields. */
wifi_init_config_t *eh_cp_wifi_init_cfg_merge(wifi_init_config_t *dst_config,
                                             const wifi_init_config_t *src_config,
                                             uint32_t ext_present)
{
	/* always use value from host, except for
	 * - cache_tx_buf_num
	 * - feature_caps
	 */
	PRINT_HEADER();
	USE_HOST_VALUE("static_rx_buf", CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM, static_rx_buf_num);
	USE_HOST_VALUE("dynamic_rx_buf", CONFIG_ESP_WIFI_DYNAMIC_RX_BUFFER_NUM, dynamic_rx_buf_num);
	USE_HOST_VALUE("tx_buf_type", CONFIG_ESP_WIFI_TX_BUFFER_TYPE, tx_buf_type);
	USE_HOST_VALUE("static_tx_buf", WIFI_STATIC_TX_BUFFER_NUM, static_tx_buf_num);
	USE_HOST_VALUE("dynamic_tx_buf", WIFI_DYNAMIC_TX_BUFFER_NUM, dynamic_tx_buf_num);
	USE_HOST_VALUE("rx_mgmt_buf_type", CONFIG_ESP_WIFI_DYNAMIC_RX_MGMT_BUF, rx_mgmt_buf_type);
	USE_HOST_VALUE("rx_mgmt_buf", WIFI_RX_MGMT_BUF_NUM_DEF, rx_mgmt_buf_num);

	if (WIFI_ENABLE_CACHE_TX_BUFFER) {
		// use setting from host
		USE_HOST_VALUE("cache_tx_buf", WIFI_CACHE_TX_BUFFER_NUM, cache_tx_buf_num);
		dst_config->feature_caps = src_config->feature_caps;
		PRINT_HEX64_USE_HOST_VALUE("feature_caps", WIFI_FEATURE_CAPS,
				src_config->feature_caps,
				dst_config->feature_caps);
	} else {
		if (WIFI_FEATURE_CAPS != src_config->feature_caps) {
			// don't use host setting, which may have enabled CACHE_TX_BUFFER
			USE_DEFAULT_VALUE("cache_tx_buf", WIFI_CACHE_TX_BUFFER_NUM, cache_tx_buf_num);
			dst_config->feature_caps = WIFI_FEATURE_CAPS;
			PRINT_HEX64_USE_DEFAULT_VALUE("feature_caps", WIFI_FEATURE_CAPS,
					src_config->feature_caps,
					dst_config->feature_caps);
		} else {
			USE_HOST_VALUE("cache_tx_buf", WIFI_CACHE_TX_BUFFER_NUM, cache_tx_buf_num);
			dst_config->feature_caps = src_config->feature_caps;
			PRINT_HEX64_USE_HOST_VALUE("feature_caps", WIFI_FEATURE_CAPS,
					src_config->feature_caps,
					dst_config->feature_caps);
		}
	}

	USE_HOST_VALUE("csi_enable", WIFI_CSI_ENABLED, csi_enable);
	USE_HOST_VALUE("ampdu_rx_enable", WIFI_AMPDU_RX_ENABLED, ampdu_rx_enable);
	USE_HOST_VALUE("ampdu_tx_enable", WIFI_AMPDU_TX_ENABLED, ampdu_tx_enable);
	USE_HOST_VALUE("amsdu_tx_enable", WIFI_AMSDU_TX_ENABLED, amsdu_tx_enable);
	USE_HOST_VALUE("nvs_enable", WIFI_NVS_ENABLED, nvs_enable);
	USE_HOST_VALUE("nano_enable", WIFI_NANO_FORMAT_ENABLED, nano_enable);
	USE_HOST_VALUE("rx_ba_win", WIFI_DEFAULT_RX_BA_WIN, rx_ba_win);
	USE_HOST_VALUE("wifi_task_core", WIFI_TASK_CORE_ID, wifi_task_core_id);
	USE_HOST_VALUE("beacon_max_len", WIFI_SOFTAP_BEACON_MAX_LEN, beacon_max_len);
	USE_HOST_VALUE("mgmt_sbuf_num", WIFI_MGMT_SBUF_NUM, mgmt_sbuf_num);
	USE_HOST_VALUE_BOOL("sta_disconnected_pm", WIFI_STA_DISCONNECTED_PM_ENABLED, sta_disconnected_pm);
	USE_HOST_VALUE("espnow_max_encrypt",CONFIG_ESP_WIFI_ESPNOW_MAX_ENCRYPT_NUM, espnow_max_encrypt_num);
	USE_HOST_VALUE("tx_hetb_queue", WIFI_TX_HETB_QUEUE_NUM, tx_hetb_queue_num);
	USE_HOST_VALUE("dump_hesigb_enable", WIFI_DUMP_HESIGB_ENABLED, dump_hesigb_enable);
	/* Each companion macro is defined exactly when its field exists. A host
	 * without the field leaves its bit clear, and the CP default stays. */
#ifdef WIFI_PRIVACY_ENHANCEMENTS_ENABLED
	if (EH_CP_GET_BIT(WIFI_INIT_CONFIG_EXT_privacy_enhancements_BIT, ext_present))
		USE_HOST_VALUE_BOOL("privacy_enhance", WIFI_PRIVACY_ENHANCEMENTS_ENABLED, privacy_enhancements);
#endif
#ifdef WIFI_RMAC_AUTO_RESET_INTERVAL
	if (EH_CP_GET_BIT(WIFI_INIT_CONFIG_EXT_rmac_auto_reset_int_BIT, ext_present))
		USE_HOST_VALUE("rmac_auto_reset_int", WIFI_RMAC_AUTO_RESET_INTERVAL, rmac_auto_reset_int);
#endif
#ifdef WIFI_TASK_STACK_SIZE
	if (EH_CP_GET_BIT(WIFI_INIT_CONFIG_EXT_wifi_task_stack_size_BIT, ext_present))
		USE_HOST_VALUE("wifi_task_stack", WIFI_TASK_STACK_SIZE, wifi_task_stack_size);
#endif
	PRINT_FOOTER();

	dst_config->magic = src_config->magic;

	return dst_config;
}
