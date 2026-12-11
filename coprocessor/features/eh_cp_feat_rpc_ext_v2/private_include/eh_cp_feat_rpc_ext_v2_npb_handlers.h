/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* nanopb handlers. The router has set the Rpc header and which_payload
 * of resp / ntfy; a handler fills only its payload member.
 * Return ESP_OK to send the message, any other value drops it.
 * Event bytes fields that stay callbacks point at an eh_cp_npb_buf_t slot
 * from 'bufs' (EH_CP_NPB_EVT_BUFS of them, valid until the encode). */

#ifndef EH_CP_FEAT_RPC_EXT_V2_NPB_HANDLERS_H
#define EH_CP_FEAT_RPC_EXT_V2_NPB_HANDLERS_H

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "eh_cp_master_config.h"
#include "msg_codec.h"
#include "esp_wifi_types.h"
#include "gen_v2_npb.h"

#define EH_CP_NPB_EVT_BUFS 1

/* resp of a request the handler refuses: the value the protobuf-c handlers send
 * through RPC_RET_FAIL_IF(cond). */
#define RESP_FAIL 1
/* FAILURE of the protobuf-c handlers and event builders. */
#define RESP_FAILURE (-1)

typedef struct {
	const void *ptr;
	size_t len;
} eh_cp_npb_buf_t;

typedef esp_err_t (*eh_cp_npb_req_fn_t)(npb_Rpc *req, npb_Rpc *resp);
typedef esp_err_t (*eh_cp_npb_evt_fn_t)(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                        eh_cp_npb_buf_t *bufs);

/* Encode callback: writes the eh_cp_npb_buf_t in *arg; nothing when empty. */
bool eh_cp_npb_encode_buf(pb_ostream_t *stream, const pb_field_t *field, void * const *arg);

/* Points cb at buf, filled with ptr/len. */
void eh_cp_npb_set_buf(pb_callback_t *cb, eh_cp_npb_buf_t *buf, const void *ptr, size_t len);

esp_err_t eh_cp_npb_req_wifi_scan_start(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_scan_get_ap_num(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_scan_get_ap_record(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_scan_get_ap_records(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_sta_get_ap_info(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_mac(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_mode(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_mode(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_mac(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_ps(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_ps(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_max_tx_power(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_max_tx_power(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_start(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_stop(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_connect(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_disconnect(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_scan_stop(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_clear_ap_list(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_restore(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_clear_fast_connect(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_deauth_sta(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_storage(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_protocol(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_protocol(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_bandwidth(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_bandwidth(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_channel(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_channel(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_country_code(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_country_code(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_country(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_country(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_ap_get_sta_aid(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_sta_get_rssi(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_sta_get_aid(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_sta_get_negotiated_phymode(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_inactive_time(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_inactive_time(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_disable_pmf_config(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_init(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_config(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_config(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_scan_params(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_ap_get_sta_list(npb_Rpc *req, npb_Rpc *resp);

esp_err_t eh_cp_npb_req_wifi_deinit(npb_Rpc *req, npb_Rpc *resp);
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_wifi_sta_enterprise_enable(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_wifi_sta_enterprise_disable(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_identity(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_identity(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_username(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_username(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_password(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_password(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_new_password(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_new_password(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_ca_cert(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_ca_cert(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_certificate_and_key(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_clear_certificate_and_key(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_disable_time_check(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_get_disable_time_check(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_ttls_phase2_method(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_suiteb_certification(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_pac_file(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_set_fast_params(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t eh_cp_npb_req_eap_use_default_cert_bundle(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_EAP_OKC
esp_err_t eh_cp_npb_req_wifi_set_okc_support(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME
esp_err_t eh_cp_npb_req_eap_set_domain_name(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_SET_EAP_METHODS
esp_err_t eh_cp_npb_req_eap_set_eap_methods(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#if EH_CP_WIFI_HE_GT_IDF_5_3
esp_err_t eh_cp_npb_req_wifi_sta_twt_config(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_setup(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_teardown(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_suspend(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_get_flow_id_status(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_send_probe_req(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
esp_err_t eh_cp_npb_req_wifi_sta_itwt_set_target_wake_time_offset(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_init(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_deinit(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_bootstrap_gen(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_start_listen(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
esp_err_t eh_cp_npb_req_supp_dpp_stop_listen(npb_Rpc *req, npb_Rpc *resp);
#endif

esp_err_t eh_cp_npb_req_ota_begin(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_ota_write(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_ota_end(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_ota_activate(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_config_heartbeat(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_get_coprocessor_fw_version(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_iface_mac_addr_len_get(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_iface_mac_addr_set_get(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_feature_control(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_app_get_desc(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_set_context(npb_Rpc *req, npb_Rpc *resp);
#if EH_CP_FEAT_PEER_DATA_READY
esp_err_t eh_cp_npb_req_custom_rpc(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_CP_EXT_COEX_READY
esp_err_t eh_cp_npb_req_ext_coex(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
esp_err_t eh_cp_npb_req_mem_monitor(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
esp_err_t eh_cp_npb_req_get_dhcp_dns_status(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
esp_err_t eh_cp_npb_req_set_dhcp_dns_status(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_config(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_reset_pin(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_set_level(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_get_level(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_set_direction(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_input_enable(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
esp_err_t eh_cp_npb_req_gpio_set_pull_mode(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_set_gpio(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_get_gpio(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_set(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_get(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
esp_err_t eh_cp_npb_req_bt_set_tx_power(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
esp_err_t eh_cp_npb_req_bt_get_tx_power(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_RF_CERT_READY
esp_err_t eh_cp_npb_req_phy_get_rx_result(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_RF_CERT_READY
esp_err_t eh_cp_npb_req_phy_cmd_stop(npb_Rpc *req, npb_Rpc *resp);
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_wifi_tx(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_wifi_rx(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_wifi_tx_tone(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_tx_contin_en(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_cbw40m_en(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
#if EH_CP_FEAT_RF_CERT_HE
esp_err_t eh_cp_npb_req_phy_wifi_11ax_tx_set(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t eh_cp_npb_req_phy_ble_tx(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t eh_cp_npb_req_phy_ble_rx(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t eh_cp_npb_req_phy_bt_tx_tone(npb_Rpc *req, npb_Rpc *resp);
#endif
#endif

/* wifi_sta_config fill shared by get_config and the DPP event. */
void eh_cp_npb_fill_sta_cfg(npb_wifi_sta_config *c, const wifi_sta_config_t *a, bool with_reserved);
#if EH_CP_WIFI_DUALBAND
esp_err_t eh_cp_npb_req_wifi_set_protocols(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_protocols(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_bandwidths(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_bandwidths(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_band(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_band(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_set_band_mode(npb_Rpc *req, npb_Rpc *resp);
esp_err_t eh_cp_npb_req_wifi_get_band_mode(npb_Rpc *req, npb_Rpc *resp);
#endif
esp_err_t eh_cp_npb_evt_sta_scan_done(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_esp_init(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_heartbeat(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_ap_sta_connected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_ap_sta_disconnected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_sta_connected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_sta_disconnected(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_itwt_setup(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_itwt_teardown(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_itwt_suspend(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_itwt_probe(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_wifi_no_args(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_dhcp_dns_status(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_context(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_dpp_uri_ready(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_dpp_cfg_recvd(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_dpp_fail(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_custom_rpc(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);
esp_err_t eh_cp_npb_evt_mem_monitor(npb_Rpc *ntfy, const uint8_t *data, size_t len,
          eh_cp_npb_buf_t *bufs);

#endif
