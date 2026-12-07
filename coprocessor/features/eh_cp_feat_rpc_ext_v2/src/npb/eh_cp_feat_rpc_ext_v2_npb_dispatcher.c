/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <inttypes.h>
#include "esp_log.h"
#include "eh_cp_master_config.h"
#include "eh_cp_rpc_codec.h"
#include "eh_cp_feat_rpc_ext_v2_npb.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"

static const char *TAG = "ehcp_rpc_npb";

typedef struct {
	uint32_t id;
	bool need_payload; /* request is rejected without its payload member */
	eh_cp_npb_req_fn_t fn;
} npb_req_route_t;

typedef struct {
	uint32_t id;
	eh_cp_npb_evt_fn_t fn;
} npb_evt_route_t;

/* Ids listed here bypass protobuf-c. Each table ends with { 0, NULL }. */
static const npb_req_route_t s_req_routes[] = {
#if EH_CP_FEAT_WIFI_READY
	{ npb_RpcId_Req_WifiScanStart,        true,  eh_cp_npb_req_wifi_scan_start },
	{ npb_RpcId_Req_WifiScanGetApNum,     false, eh_cp_npb_req_wifi_scan_get_ap_num },
	{ npb_RpcId_Req_WifiScanGetApRecord,  false, eh_cp_npb_req_wifi_scan_get_ap_record },
	{ npb_RpcId_Req_WifiScanGetApRecords, false, eh_cp_npb_req_wifi_scan_get_ap_records },
	{ npb_RpcId_Req_WifiStaGetApInfo,     false, eh_cp_npb_req_wifi_sta_get_ap_info },
	{ npb_RpcId_Req_GetMACAddress, false, eh_cp_npb_req_wifi_get_mac },
	{ npb_RpcId_Req_GetWifiMode, false, eh_cp_npb_req_wifi_get_mode },
	{ npb_RpcId_Req_SetWifiMode, true , eh_cp_npb_req_wifi_set_mode },
	{ npb_RpcId_Req_SetMacAddress, true , eh_cp_npb_req_wifi_set_mac },
	{ npb_RpcId_Req_WifiSetPs, true , eh_cp_npb_req_wifi_set_ps },
	{ npb_RpcId_Req_WifiGetPs, false, eh_cp_npb_req_wifi_get_ps },
	{ npb_RpcId_Req_WifiSetMaxTxPower, true , eh_cp_npb_req_wifi_set_max_tx_power },
	{ npb_RpcId_Req_WifiGetMaxTxPower, false, eh_cp_npb_req_wifi_get_max_tx_power },
	{ npb_RpcId_Req_WifiStart, false, eh_cp_npb_req_wifi_start },
	{ npb_RpcId_Req_WifiStop, false, eh_cp_npb_req_wifi_stop },
	{ npb_RpcId_Req_WifiConnect, false, eh_cp_npb_req_wifi_connect },
	{ npb_RpcId_Req_WifiDisconnect, false, eh_cp_npb_req_wifi_disconnect },
	{ npb_RpcId_Req_WifiScanStop, false, eh_cp_npb_req_wifi_scan_stop },
	{ npb_RpcId_Req_WifiClearApList, false, eh_cp_npb_req_wifi_clear_ap_list },
	{ npb_RpcId_Req_WifiRestore, false, eh_cp_npb_req_wifi_restore },
	{ npb_RpcId_Req_WifiClearFastConnect, false, eh_cp_npb_req_wifi_clear_fast_connect },
	{ npb_RpcId_Req_WifiDeauthSta, true , eh_cp_npb_req_wifi_deauth_sta },
	{ npb_RpcId_Req_WifiSetStorage, true , eh_cp_npb_req_wifi_set_storage },
	{ npb_RpcId_Req_WifiSetProtocol, true , eh_cp_npb_req_wifi_set_protocol },
	{ npb_RpcId_Req_WifiGetProtocol, true , eh_cp_npb_req_wifi_get_protocol },
	{ npb_RpcId_Req_WifiSetBandwidth, true , eh_cp_npb_req_wifi_set_bandwidth },
	{ npb_RpcId_Req_WifiGetBandwidth, true , eh_cp_npb_req_wifi_get_bandwidth },
	{ npb_RpcId_Req_WifiSetChannel, true , eh_cp_npb_req_wifi_set_channel },
	{ npb_RpcId_Req_WifiGetChannel, false, eh_cp_npb_req_wifi_get_channel },
	{ npb_RpcId_Req_WifiSetCountryCode, true , eh_cp_npb_req_wifi_set_country_code },
	{ npb_RpcId_Req_WifiGetCountryCode, false, eh_cp_npb_req_wifi_get_country_code },
	{ npb_RpcId_Req_WifiSetCountry, true , eh_cp_npb_req_wifi_set_country },
	{ npb_RpcId_Req_WifiGetCountry, false, eh_cp_npb_req_wifi_get_country },
	{ npb_RpcId_Req_WifiApGetStaAid, true , eh_cp_npb_req_wifi_ap_get_sta_aid },
	{ npb_RpcId_Req_WifiStaGetRssi, false, eh_cp_npb_req_wifi_sta_get_rssi },
	{ npb_RpcId_Req_WifiStaGetAid, false, eh_cp_npb_req_wifi_sta_get_aid },
	{ npb_RpcId_Req_WifiStaGetNegotiatedPhymode, false, eh_cp_npb_req_wifi_sta_get_negotiated_phymode },
	{ npb_RpcId_Req_WifiSetInactiveTime, true , eh_cp_npb_req_wifi_set_inactive_time },
	{ npb_RpcId_Req_WifiGetInactiveTime, true , eh_cp_npb_req_wifi_get_inactive_time },
	{ npb_RpcId_Req_WifiDisablePmfConfig, true , eh_cp_npb_req_wifi_disable_pmf_config },
	{ npb_RpcId_Req_WifiInit,             true,  eh_cp_npb_req_wifi_init },
	{ npb_RpcId_Req_WifiSetConfig,        true,  eh_cp_npb_req_wifi_set_config },
	{ npb_RpcId_Req_WifiGetConfig,        true,  eh_cp_npb_req_wifi_get_config },
	{ npb_RpcId_Req_WifiScanParams,       true,  eh_cp_npb_req_wifi_scan_params },
	{ npb_RpcId_Req_WifiApGetStaList,     false, eh_cp_npb_req_wifi_ap_get_sta_list },
	{ npb_RpcId_Req_WifiDeinit, false, eh_cp_npb_req_wifi_deinit },
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_WifiStaEnterpriseEnable, false, eh_cp_npb_req_wifi_sta_enterprise_enable },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_WifiStaEnterpriseDisable, false, eh_cp_npb_req_wifi_sta_enterprise_disable },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetIdentity, true , eh_cp_npb_req_eap_set_identity },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearIdentity, false, eh_cp_npb_req_eap_clear_identity },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetUsername, true , eh_cp_npb_req_eap_set_username },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearUsername, false, eh_cp_npb_req_eap_clear_username },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetPassword, true , eh_cp_npb_req_eap_set_password },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearPassword, false, eh_cp_npb_req_eap_clear_password },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetNewPassword, true , eh_cp_npb_req_eap_set_new_password },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearNewPassword, false, eh_cp_npb_req_eap_clear_new_password },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetCaCert, true , eh_cp_npb_req_eap_set_ca_cert },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearCaCert, false, eh_cp_npb_req_eap_clear_ca_cert },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetCertificateAndKey, true , eh_cp_npb_req_eap_set_certificate_and_key },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapClearCertificateAndKey, false, eh_cp_npb_req_eap_clear_certificate_and_key },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetDisableTimeCheck, true , eh_cp_npb_req_eap_set_disable_time_check },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapGetDisableTimeCheck, false, eh_cp_npb_req_eap_get_disable_time_check },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetTtlsPhase2Method, true , eh_cp_npb_req_eap_set_ttls_phase2_method },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetSuitebCertification, true , eh_cp_npb_req_eap_set_suiteb_certification },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetPacFile, true , eh_cp_npb_req_eap_set_pac_file },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapSetFastParams, true , eh_cp_npb_req_eap_set_fast_params },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
	{ npb_RpcId_Req_EapUseDefaultCertBundle, true , eh_cp_npb_req_eap_use_default_cert_bundle },
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_EAP_OKC
	{ npb_RpcId_Req_WifiSetOkcSupport, true , eh_cp_npb_req_wifi_set_okc_support },
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME
	{ npb_RpcId_Req_EapSetDomainName, true , eh_cp_npb_req_eap_set_domain_name },
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#if EH_CP_WIFI_GOT_SET_EAP_METHODS
	{ npb_RpcId_Req_EapSetEapMethods, true , eh_cp_npb_req_eap_set_eap_methods },
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#if EH_CP_WIFI_HE_GT_IDF_5_3
	{ npb_RpcId_Req_WifiStaTwtConfig, true , eh_cp_npb_req_wifi_sta_twt_config },
#endif
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtSetup, true , eh_cp_npb_req_wifi_sta_itwt_setup },
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtTeardown, true , eh_cp_npb_req_wifi_sta_itwt_teardown },
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtSuspend, true , eh_cp_npb_req_wifi_sta_itwt_suspend },
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtGetFlowIdStatus, false, eh_cp_npb_req_wifi_sta_itwt_get_flow_id_status },
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtSendProbeReq, true , eh_cp_npb_req_wifi_sta_itwt_send_probe_req },
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
	{ npb_RpcId_Req_WifiStaItwtSetTargetWakeTimeOffset, true , eh_cp_npb_req_wifi_sta_itwt_set_target_wake_time_offset },
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Req_SuppDppInit, true , eh_cp_npb_req_supp_dpp_init },
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Req_SuppDppDeinit, false, eh_cp_npb_req_supp_dpp_deinit },
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Req_SuppDppBootstrapGen, true , eh_cp_npb_req_supp_dpp_bootstrap_gen },
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Req_SuppDppStartListen, false, eh_cp_npb_req_supp_dpp_start_listen },
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Req_SuppDppStopListen, false, eh_cp_npb_req_supp_dpp_stop_listen },
#endif
#if EH_CP_WIFI_DUALBAND
	{ npb_RpcId_Req_WifiSetProtocols, true , eh_cp_npb_req_wifi_set_protocols },
	{ npb_RpcId_Req_WifiGetProtocols, true , eh_cp_npb_req_wifi_get_protocols },
	{ npb_RpcId_Req_WifiSetBandwidths, true , eh_cp_npb_req_wifi_set_bandwidths },
	{ npb_RpcId_Req_WifiGetBandwidths, true , eh_cp_npb_req_wifi_get_bandwidths },
	{ npb_RpcId_Req_WifiSetBand, true , eh_cp_npb_req_wifi_set_band },
	{ npb_RpcId_Req_WifiGetBand, false, eh_cp_npb_req_wifi_get_band },
	{ npb_RpcId_Req_WifiSetBandMode, true , eh_cp_npb_req_wifi_set_band_mode },
	{ npb_RpcId_Req_WifiGetBandMode, false, eh_cp_npb_req_wifi_get_band_mode },
#endif
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_OTABegin, false, eh_cp_npb_req_ota_begin },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_OTAWrite, true , eh_cp_npb_req_ota_write },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_OTAEnd, false, eh_cp_npb_req_ota_end },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_OTAActivate, false, eh_cp_npb_req_ota_activate },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_ConfigHeartbeat, true , eh_cp_npb_req_config_heartbeat },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_GetCoprocessorFwVersion, false, eh_cp_npb_req_get_coprocessor_fw_version },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_IfaceMacAddrLenGet, true , eh_cp_npb_req_iface_mac_addr_len_get },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_IfaceMacAddrSetGet, true , eh_cp_npb_req_iface_mac_addr_set_get },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_FeatureControl, true , eh_cp_npb_req_feature_control },
#endif
#if EH_CP_FEAT_SYSTEM_READY
	{ npb_RpcId_Req_AppGetDesc, false, eh_cp_npb_req_app_get_desc },
#endif
	{ npb_RpcId_Req_SetContext, true , eh_cp_npb_req_set_context },
#if EH_CP_FEAT_PEER_DATA_READY
	{ npb_RpcId_Req_CustomRpc, true , eh_cp_npb_req_custom_rpc },
#endif
#if EH_CP_FEAT_CP_EXT_COEX_READY
	{ npb_RpcId_Req_ExtCoex, true , eh_cp_npb_req_ext_coex },
#endif
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
	{ npb_RpcId_Req_MemMonitor, true , eh_cp_npb_req_mem_monitor },
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
	{ npb_RpcId_Req_GetDhcpDnsStatus, true , eh_cp_npb_req_get_dhcp_dns_status },
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
	{ npb_RpcId_Req_SetDhcpDnsStatus, true , eh_cp_npb_req_set_dhcp_dns_status },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioConfig, true , eh_cp_npb_req_gpio_config },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioResetPin, true , eh_cp_npb_req_gpio_reset_pin },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioSetLevel, true , eh_cp_npb_req_gpio_set_level },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioGetLevel, true , eh_cp_npb_req_gpio_get_level },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioSetDirection, true , eh_cp_npb_req_gpio_set_direction },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioInputEnable, true , eh_cp_npb_req_gpio_input_enable },
#endif
#if EH_CP_FEAT_GPIO_EXP_READY
	{ npb_RpcId_Req_GpioSetPullMode, true , eh_cp_npb_req_gpio_set_pull_mode },
#endif
#if EH_CP_FEAT_PHY_ANT_READY
	{ npb_RpcId_Req_WifiSetAntGpio, true , eh_cp_npb_req_phy_ant_set_gpio },
#endif
#if EH_CP_FEAT_PHY_ANT_READY
	{ npb_RpcId_Req_WifiGetAntGpio, false, eh_cp_npb_req_phy_ant_get_gpio },
#endif
#if EH_CP_FEAT_PHY_ANT_READY
	{ npb_RpcId_Req_WifiSetAnt, true , eh_cp_npb_req_phy_ant_set },
#endif
#if EH_CP_FEAT_PHY_ANT_READY
	{ npb_RpcId_Req_WifiGetAnt, false, eh_cp_npb_req_phy_ant_get },
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
	{ npb_RpcId_Req_BtSetTxPower, true , eh_cp_npb_req_bt_set_tx_power },
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
	{ npb_RpcId_Req_BtGetTxPower, true , eh_cp_npb_req_bt_get_tx_power },
#endif
#if EH_CP_FEAT_RF_CERT_READY
	{ npb_RpcId_Req_PhyGetRxResult, false, eh_cp_npb_req_phy_get_rx_result },
#endif
#if EH_CP_FEAT_RF_CERT_READY
	{ npb_RpcId_Req_PhyCmdStop, true , eh_cp_npb_req_phy_cmd_stop },
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
	{ npb_RpcId_Req_PhyWifiTx, true , eh_cp_npb_req_phy_wifi_tx },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
	{ npb_RpcId_Req_PhyWifiRx, true , eh_cp_npb_req_phy_wifi_rx },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
	{ npb_RpcId_Req_PhyWifiTxTone, true , eh_cp_npb_req_phy_wifi_tx_tone },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
	{ npb_RpcId_Req_PhyTxContinEn, true , eh_cp_npb_req_phy_tx_contin_en },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
	{ npb_RpcId_Req_PhyCbw40mEn, true , eh_cp_npb_req_phy_cbw40m_en },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_WIFI
#if EH_CP_FEAT_RF_CERT_HE
	{ npb_RpcId_Req_PhyWifi11axTxSet, true , eh_cp_npb_req_phy_wifi_11ax_tx_set },
#endif
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
	{ npb_RpcId_Req_PhyBleTx, true , eh_cp_npb_req_phy_ble_tx },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
	{ npb_RpcId_Req_PhyBleRx, true , eh_cp_npb_req_phy_ble_rx },
#endif
#endif
#if EH_CP_FEAT_RF_CERT_READY
#if EH_CP_FEAT_RF_CERT_BLE
	{ npb_RpcId_Req_PhyBtTxTone, true , eh_cp_npb_req_phy_bt_tx_tone },
#endif
#endif
	{ 0, false, NULL },
};

static const npb_evt_route_t s_evt_routes[] = {
	{ npb_RpcId_Event_ESPInit,            eh_cp_npb_evt_esp_init },
	{ npb_RpcId_Event_Heartbeat,          eh_cp_npb_evt_heartbeat },
#if EH_CP_FEAT_WIFI_READY
	{ npb_RpcId_Event_AP_StaConnected,    eh_cp_npb_evt_ap_sta_connected },
	{ npb_RpcId_Event_AP_StaDisconnected, eh_cp_npb_evt_ap_sta_disconnected },
	{ npb_RpcId_Event_StaScanDone,        eh_cp_npb_evt_sta_scan_done },
	{ npb_RpcId_Event_StaConnected,       eh_cp_npb_evt_sta_connected },
	{ npb_RpcId_Event_StaDisconnected,    eh_cp_npb_evt_sta_disconnected },
#if EH_CP_SOC_WIFI_HE
	{ npb_RpcId_Event_StaItwtSetup,       eh_cp_npb_evt_itwt_setup },
	{ npb_RpcId_Event_StaItwtTeardown,    eh_cp_npb_evt_itwt_teardown },
	{ npb_RpcId_Event_StaItwtSuspend,     eh_cp_npb_evt_itwt_suspend },
	{ npb_RpcId_Event_StaItwtProbe,       eh_cp_npb_evt_itwt_probe },
#endif
	{ npb_RpcId_Event_WifiEventNoArgs,    eh_cp_npb_evt_wifi_no_args },
	{ npb_RpcId_Event_DhcpDnsStatus,      eh_cp_npb_evt_dhcp_dns_status },
	{ npb_RpcId_Event_Context,            eh_cp_npb_evt_context },
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
	{ npb_RpcId_Event_WifiDppUriReady,    eh_cp_npb_evt_dpp_uri_ready },
	{ npb_RpcId_Event_WifiDppCfgRecvd,    eh_cp_npb_evt_dpp_cfg_recvd },
	{ npb_RpcId_Event_WifiDppFail,        eh_cp_npb_evt_dpp_fail },
#endif
#endif
	{ npb_RpcId_Event_CustomRpc,          eh_cp_npb_evt_custom_rpc },
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
	{ npb_RpcId_Event_MemMonitor,         eh_cp_npb_evt_mem_monitor },
#endif
	{ 0, NULL },
};

bool eh_cp_npb_encode_buf(pb_ostream_t *stream, const pb_field_t *field, void * const *arg)
{
	const eh_cp_npb_buf_t *b = *arg;

	if (!b->len) {
		return true;
	}
	return pb_encode_tag_for_field(stream, field) &&
	       pb_encode_string(stream, b->ptr, b->len);
}

void eh_cp_npb_set_buf(pb_callback_t *cb, eh_cp_npb_buf_t *buf, const void *ptr, size_t len)
{
	buf->ptr = ptr;
	buf->len = len;
	cb->funcs.encode = eh_cp_npb_encode_buf;
	cb->arg = buf;
}

/* A request and its response share one allocation. */
typedef struct {
	npb_Rpc req;
	npb_Rpc resp;
} npb_pair_t;

/* Event bytes callbacks point at bufs, so they live with the message. */
typedef struct {
	npb_Rpc ntfy;
	eh_cp_npb_buf_t bufs[EH_CP_NPB_EVT_BUFS];
} npb_evt_t;

static size_t pair_size(void *m)
{
	return eh_cp_rpc_encoded_size(&((npb_pair_t *)m)->resp);
}

static size_t pair_write(void *m, uint8_t *buf, size_t cap)
{
	return eh_cp_rpc_encode(&((npb_pair_t *)m)->resp, buf, cap);
}

static void pair_done(void *m)
{
	npb_pair_t *p = m;

	eh_cp_rpc_release(&p->req);
	eh_cp_rpc_release(&p->resp);
	free(p);
}

static size_t evt_size(void *m)
{
	return eh_cp_rpc_encoded_size(&((npb_evt_t *)m)->ntfy);
}

static size_t evt_write(void *m, uint8_t *buf, size_t cap)
{
	return eh_cp_rpc_encode(&((npb_evt_t *)m)->ntfy, buf, cap);
}

static void evt_done(void *m)
{
	eh_cp_rpc_release(&((npb_evt_t *)m)->ntfy);
	free(m);
}

esp_err_t eh_cp_rpc_npb_req_prep(void *ctx, uint32_t msg_id, const uint8_t *in,
                                 uint16_t in_len, eh_cp_rpc_out_t *out)
{
	const npb_req_route_t *r = s_req_routes;
	npb_pair_t *p = calloc(1, sizeof(*p));
	npb_Rpc *req, *resp;
	bool bad;

	(void)ctx;
	while (r->fn && r->id != msg_id) {
		r++;
	}
	if (!p) {
		ESP_LOGE(TAG, "req 0x%" PRIx32 ": no memory", msg_id);
		return ESP_ERR_NO_MEM;
	}
	req = &p->req;
	resp = &p->resp;
	bad = !eh_cp_rpc_decode(req, in, in_len);
	if (bad) {
		ESP_LOGE(TAG, "req 0x%" PRIx32 ": decode failed", msg_id);
		/* Fields before the bad one stay decoded. Without the uid no host
		 * call can match a reply. */
		if (!req->uid) {
			goto fail;
		}
	} else if (!r->fn) {
		ESP_LOGE(TAG, "Unsupported command request [0x%" PRIx32 "]", msg_id);
	}
	if (bad || !r->fn) {
		/* Undecodable request, disabled feature or unknown id: Resp_Base with
		 * no payload, which the host reports as not supported. The protobuf-c
		 * path does the same for unknown ids. */
		resp->msg_type = npb_RpcType_Resp;
		resp->msg_id = npb_RpcId_Resp_Base;
		resp->uid = req->uid;
	} else {
		/* Handlers read the union member of msg_id; no other may be set. */
		if (req->msg_id != msg_id || (req->which_payload && req->which_payload != msg_id) ||
		    (r->need_payload && req->which_payload != msg_id)) {
			ESP_LOGE(TAG, "req 0x%" PRIx32 ": msg_id 0x%x payload 0x%x mismatch",
			         msg_id, (unsigned)req->msg_id, (unsigned)req->which_payload);
			goto fail;
		}
		resp->msg_type = npb_RpcType_Resp;
		resp->msg_id = (npb_RpcId)(msg_id - npb_RpcId_Req_Base + npb_RpcId_Resp_Base);
		resp->uid = req->uid;
		resp->which_payload = resp->msg_id;
		if (r->fn(req, resp) != ESP_OK) {
			goto fail;
		}
	}
	*out = (eh_cp_rpc_out_t){ pair_size, pair_write, pair_done, p };
	return ESP_OK;
fail:
	pair_done(p);
	return ESP_FAIL;
}

esp_err_t eh_cp_rpc_npb_evt_prep(void *ctx, uint32_t event_id, const void *data,
                                 uint16_t len, eh_cp_rpc_out_t *out)
{
	const npb_evt_route_t *r = s_evt_routes;
	npb_evt_t *m;

	(void)ctx;
	while (r->fn && r->id != event_id) {
		r++;
	}
	if (!r->fn) {
		ESP_LOGE(TAG, "Incorrect/unsupported Ctrl Notification[%" PRIu32 "]", event_id);
		return ESP_FAIL;
	}
	m = calloc(1, sizeof(*m));
	if (!m) {
		return ESP_ERR_NO_MEM;
	}
	m->ntfy.msg_type = npb_RpcType_Event;
	m->ntfy.msg_id = (npb_RpcId)event_id;
	m->ntfy.which_payload = event_id;
	if (r->fn(&m->ntfy, data, len, m->bufs) != ESP_OK) {
		evt_done(m);
		return ESP_FAIL;
	}
	*out = (eh_cp_rpc_out_t){ evt_size, evt_write, evt_done, m };
	return ESP_OK;
}
