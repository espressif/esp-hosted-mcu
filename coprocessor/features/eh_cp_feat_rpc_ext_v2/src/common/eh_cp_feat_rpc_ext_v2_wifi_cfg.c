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
