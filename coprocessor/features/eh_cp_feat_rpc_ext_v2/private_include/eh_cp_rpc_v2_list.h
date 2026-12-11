/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Every CP RPC V2 request and event, one line each:
 *   EH_RPC_REQ(group, id, payload_member, handler, need_payload)
 *   EH_RPC_EVT(group, id, payload_member, handler)
 * need_payload is 1 when the request message has fields: the request is
 * rejected without its payload. It is 0 for requests without fields: 2.x
 * hosts send most of them with no payload.
 * A codec defines both macros, then includes this file (no include guard). */

EH_RPC_REQ(ALWAYS,            SetContext,                         set_context, set_context, 1)

EH_RPC_REQ(WIFI,              GetMACAddress,                      get_mac_address, wifi_get_mac, 1)
EH_RPC_REQ(WIFI,              SetMacAddress,                      set_mac_address, wifi_set_mac, 1)
EH_RPC_REQ(WIFI,              GetWifiMode,                        get_wifi_mode, wifi_get_mode, 0)
EH_RPC_REQ(WIFI,              SetWifiMode,                        set_wifi_mode, wifi_set_mode, 1)
EH_RPC_REQ(WIFI,              WifiScanParams,                     wifi_scan_params, wifi_scan_params, 1)
EH_RPC_REQ(WIFI,              WifiSetPs,                          wifi_set_ps, wifi_set_ps, 1)
EH_RPC_REQ(WIFI,              WifiGetPs,                          wifi_get_ps, wifi_get_ps, 0)
EH_RPC_REQ(WIFI,              WifiSetMaxTxPower,                  set_wifi_max_tx_power, wifi_set_max_tx_power, 1)
EH_RPC_REQ(WIFI,              WifiGetMaxTxPower,                  get_wifi_max_tx_power, wifi_get_max_tx_power, 0)
EH_RPC_REQ(WIFI,              WifiInit,                           wifi_init, wifi_init, 1)
EH_RPC_REQ(WIFI,              WifiDeinit,                         wifi_deinit, wifi_deinit, 0)
EH_RPC_REQ(WIFI,              WifiStart,                          wifi_start, wifi_start, 0)
EH_RPC_REQ(WIFI,              WifiStop,                           wifi_stop, wifi_stop, 0)
EH_RPC_REQ(WIFI,              WifiConnect,                        wifi_connect, wifi_connect, 0)
EH_RPC_REQ(WIFI,              WifiDisconnect,                     wifi_disconnect, wifi_disconnect, 0)
EH_RPC_REQ(WIFI,              WifiSetConfig,                      wifi_set_config, wifi_set_config, 1)
EH_RPC_REQ(WIFI,              WifiGetConfig,                      wifi_get_config, wifi_get_config, 1)
EH_RPC_REQ(WIFI,              WifiScanStart,                      wifi_scan_start, wifi_scan_start, 1)
EH_RPC_REQ(WIFI,              WifiScanStop,                       wifi_scan_stop, wifi_scan_stop, 0)
EH_RPC_REQ(WIFI,              WifiScanGetApNum,                   wifi_scan_get_ap_num, wifi_scan_get_ap_num, 0)
EH_RPC_REQ(WIFI,              WifiScanGetApRecords,               wifi_scan_get_ap_records, wifi_scan_get_ap_records, 1)
EH_RPC_REQ(WIFI,              WifiClearApList,                    wifi_clear_ap_list, wifi_clear_ap_list, 0)
EH_RPC_REQ(WIFI,              WifiRestore,                        wifi_restore, wifi_restore, 0)
EH_RPC_REQ(WIFI,              WifiClearFastConnect,               wifi_clear_fast_connect, wifi_clear_fast_connect, 0)
EH_RPC_REQ(WIFI,              WifiDeauthSta,                      wifi_deauth_sta, wifi_deauth_sta, 1)
EH_RPC_REQ(WIFI,              WifiStaGetApInfo,                   wifi_sta_get_ap_info, wifi_sta_get_ap_info, 0)
EH_RPC_REQ(WIFI,              WifiSetProtocol,                    wifi_set_protocol, wifi_set_protocol, 1)
EH_RPC_REQ(WIFI,              WifiGetProtocol,                    wifi_get_protocol, wifi_get_protocol, 1)
EH_RPC_REQ(WIFI,              WifiSetBandwidth,                   wifi_set_bandwidth, wifi_set_bandwidth, 1)
EH_RPC_REQ(WIFI,              WifiGetBandwidth,                   wifi_get_bandwidth, wifi_get_bandwidth, 1)
EH_RPC_REQ(WIFI,              WifiSetChannel,                     wifi_set_channel, wifi_set_channel, 1)
EH_RPC_REQ(WIFI,              WifiGetChannel,                     wifi_get_channel, wifi_get_channel, 0)
EH_RPC_REQ(WIFI,              WifiSetCountry,                     wifi_set_country, wifi_set_country, 1)
EH_RPC_REQ(WIFI,              WifiGetCountry,                     wifi_get_country, wifi_get_country, 0)
EH_RPC_REQ(WIFI,              WifiApGetStaList,                   wifi_ap_get_sta_list, wifi_ap_get_sta_list, 0)
EH_RPC_REQ(WIFI,              WifiApGetStaAid,                    wifi_ap_get_sta_aid, wifi_ap_get_sta_aid, 1)
EH_RPC_REQ(WIFI,              WifiSetStorage,                     wifi_set_storage, wifi_set_storage, 1)
EH_RPC_REQ(WIFI,              WifiSetInactiveTime,                wifi_set_inactive_time, wifi_set_inactive_time, 1)
EH_RPC_REQ(WIFI,              WifiGetInactiveTime,                wifi_get_inactive_time, wifi_get_inactive_time, 1)
EH_RPC_REQ(WIFI,              WifiSetCountryCode,                 wifi_set_country_code, wifi_set_country_code, 1)
EH_RPC_REQ(WIFI,              WifiGetCountryCode,                 wifi_get_country_code, wifi_get_country_code, 0)
EH_RPC_REQ(WIFI,              WifiDisablePmfConfig,               wifi_disable_pmf_config, wifi_disable_pmf_config, 1)
EH_RPC_REQ(WIFI,              WifiStaGetAid,                      wifi_sta_get_aid, wifi_sta_get_aid, 0)
EH_RPC_REQ(WIFI,              WifiStaGetNegotiatedPhymode,        wifi_sta_get_negotiated_phymode, wifi_sta_get_negotiated_phymode, 0)
EH_RPC_REQ(WIFI,              WifiStaGetRssi,                     wifi_sta_get_rssi, wifi_sta_get_rssi, 0)
EH_RPC_REQ(WIFI,              WifiScanGetApRecord,                wifi_scan_get_ap_record, wifi_scan_get_ap_record, 0)

EH_RPC_REQ(WIFI_DUALBAND,     WifiSetProtocols,                   wifi_set_protocols, wifi_set_protocols, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiGetProtocols,                   wifi_get_protocols, wifi_get_protocols, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiSetBandwidths,                  wifi_set_bandwidths, wifi_set_bandwidths, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiGetBandwidths,                  wifi_get_bandwidths, wifi_get_bandwidths, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiSetBand,                        wifi_set_band, wifi_set_band, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiGetBand,                        wifi_get_band, wifi_get_band, 0)
EH_RPC_REQ(WIFI_DUALBAND,     WifiSetBandMode,                    wifi_set_bandmode, wifi_set_band_mode, 1)
EH_RPC_REQ(WIFI_DUALBAND,     WifiGetBandMode,                    wifi_get_bandmode, wifi_get_band_mode, 0)

EH_RPC_REQ(WIFI_ENT,          WifiStaEnterpriseEnable,            wifi_sta_enterprise_enable, wifi_sta_enterprise_enable, 0)
EH_RPC_REQ(WIFI_ENT,          WifiStaEnterpriseDisable,           wifi_sta_enterprise_disable, wifi_sta_enterprise_disable, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetIdentity,                     eap_set_identity, eap_set_identity, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearIdentity,                   eap_clear_identity, eap_clear_identity, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetUsername,                     eap_set_username, eap_set_username, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearUsername,                   eap_clear_username, eap_clear_username, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetPassword,                     eap_set_password, eap_set_password, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearPassword,                   eap_clear_password, eap_clear_password, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetNewPassword,                  eap_set_new_password, eap_set_new_password, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearNewPassword,                eap_clear_new_password, eap_clear_new_password, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetCaCert,                       eap_set_ca_cert, eap_set_ca_cert, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearCaCert,                     eap_clear_ca_cert, eap_clear_ca_cert, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetCertificateAndKey,            eap_set_certificate_and_key, eap_set_certificate_and_key, 1)
EH_RPC_REQ(WIFI_ENT,          EapClearCertificateAndKey,          eap_clear_certificate_and_key, eap_clear_certificate_and_key, 0)
EH_RPC_REQ(WIFI_ENT,          EapGetDisableTimeCheck,             eap_get_disable_time_check, eap_get_disable_time_check, 0)
EH_RPC_REQ(WIFI_ENT,          EapSetTtlsPhase2Method,             eap_set_ttls_phase2_method, eap_set_ttls_phase2_method, 1)
EH_RPC_REQ(WIFI_ENT,          EapSetSuitebCertification,          eap_set_suiteb_certification, eap_set_suiteb_certification, 1)
EH_RPC_REQ(WIFI_ENT,          EapSetPacFile,                      eap_set_pac_file, eap_set_pac_file, 1)
EH_RPC_REQ(WIFI_ENT,          EapSetFastParams,                   eap_set_fast_params, eap_set_fast_params, 1)
EH_RPC_REQ(WIFI_ENT,          EapUseDefaultCertBundle,            eap_use_default_cert_bundle, eap_use_default_cert_bundle, 1)
EH_RPC_REQ(WIFI_ENT,          EapSetDisableTimeCheck,             eap_set_disable_time_check, eap_set_disable_time_check, 1)

EH_RPC_REQ(WIFI_ENT_OKC,      WifiSetOkcSupport,                  wifi_set_okc_support, wifi_set_okc_support, 1)

EH_RPC_REQ(WIFI_ENT_DOMAIN,   EapSetDomainName,                   eap_set_domain_name, eap_set_domain_name, 1)

EH_RPC_REQ(WIFI_ENT_METHODS,  EapSetEapMethods,                   eap_set_eap_methods, eap_set_eap_methods, 1)

EH_RPC_REQ(WIFI_DPP,          SuppDppInit,                        supp_dpp_init, supp_dpp_init, 1)
EH_RPC_REQ(WIFI_DPP,          SuppDppDeinit,                      supp_dpp_deinit, supp_dpp_deinit, 0)
EH_RPC_REQ(WIFI_DPP,          SuppDppBootstrapGen,                supp_dpp_bootstrap_gen, supp_dpp_bootstrap_gen, 1)
EH_RPC_REQ(WIFI_DPP,          SuppDppStartListen,                 supp_dpp_start_listen, supp_dpp_start_listen, 0)
EH_RPC_REQ(WIFI_DPP,          SuppDppStopListen,                  supp_dpp_stop_listen, supp_dpp_stop_listen, 0)

EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtSetup,                   wifi_sta_itwt_setup, wifi_sta_itwt_setup, 1)
EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtTeardown,                wifi_sta_itwt_teardown, wifi_sta_itwt_teardown, 1)
EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtSuspend,                 wifi_sta_itwt_suspend, wifi_sta_itwt_suspend, 1)
EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtGetFlowIdStatus,         wifi_sta_itwt_get_flow_id_status, wifi_sta_itwt_get_flow_id_status, 0)
EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtSendProbeReq,            wifi_sta_itwt_send_probe_req, wifi_sta_itwt_send_probe_req, 1)
EH_RPC_REQ(WIFI_ITWT,         WifiStaItwtSetTargetWakeTimeOffset, wifi_sta_itwt_set_target_wake_time_offset, wifi_sta_itwt_set_target_wake_time_offset, 1)

EH_RPC_REQ(WIFI_ITWT_TWT_CFG, WifiStaTwtConfig,                   wifi_sta_twt_config, wifi_sta_twt_config, 1)

EH_RPC_REQ(SYSTEM,            OTAActivate,                        ota_activate, ota_activate, 0)
EH_RPC_REQ(SYSTEM,            AppGetDesc,                         app_get_desc, app_get_desc, 0)
EH_RPC_REQ(SYSTEM,            OTABegin,                           ota_begin, ota_begin, 0)
EH_RPC_REQ(SYSTEM,            OTAWrite,                           ota_write, ota_write, 1)
EH_RPC_REQ(SYSTEM,            OTAEnd,                             ota_end, ota_end, 0)
EH_RPC_REQ(SYSTEM,            ConfigHeartbeat,                    config_heartbeat, config_heartbeat, 1)
EH_RPC_REQ(SYSTEM,            GetCoprocessorFwVersion,            get_coprocessor_fwversion, get_coprocessor_fw_version, 0)
EH_RPC_REQ(SYSTEM,            IfaceMacAddrSetGet,                 iface_mac_addr_set_get, iface_mac_addr_set_get, 1)
EH_RPC_REQ(SYSTEM,            IfaceMacAddrLenGet,                 iface_mac_addr_len_get, iface_mac_addr_len_get, 1)
EH_RPC_REQ(SYSTEM,            FeatureControl,                     feature_control, feature_control, 1)

EH_RPC_REQ(GPIO_EXP,          GpioConfig,                         gpio_config, gpio_config, 1)
EH_RPC_REQ(GPIO_EXP,          GpioResetPin,                       gpio_reset_pin, gpio_reset_pin, 1)
EH_RPC_REQ(GPIO_EXP,          GpioSetLevel,                       gpio_set_level, gpio_set_level, 1)
EH_RPC_REQ(GPIO_EXP,          GpioGetLevel,                       gpio_get_level, gpio_get_level, 1)
EH_RPC_REQ(GPIO_EXP,          GpioSetDirection,                   gpio_set_direction, gpio_set_direction, 1)
EH_RPC_REQ(GPIO_EXP,          GpioInputEnable,                    gpio_input_enable, gpio_input_enable, 1)
EH_RPC_REQ(GPIO_EXP,          GpioSetPullMode,                    gpio_set_pull_mode, gpio_set_pull_mode, 1)

EH_RPC_REQ(PHY_ANT,           WifiSetAntGpio,                     wifi_set_ant_gpio, phy_ant_set_gpio, 1)
EH_RPC_REQ(PHY_ANT,           WifiGetAntGpio,                     wifi_get_ant_gpio, phy_ant_get_gpio, 0)
EH_RPC_REQ(PHY_ANT,           WifiSetAnt,                         wifi_set_ant, phy_ant_set, 1)
EH_RPC_REQ(PHY_ANT,           WifiGetAnt,                         wifi_get_ant, phy_ant_get, 0)

EH_RPC_REQ(RF_CERT,           PhyGetRxResult,                     phy_get_rx_result, phy_get_rx_result, 0)
EH_RPC_REQ(RF_CERT,           PhyCmdStop,                         phy_cmd_stop, phy_cmd_stop, 1)

EH_RPC_REQ(RF_CERT_WIFI,      PhyWifiTx,                          phy_wifi_tx, phy_wifi_tx, 1)
EH_RPC_REQ(RF_CERT_WIFI,      PhyWifiRx,                          phy_wifi_rx, phy_wifi_rx, 1)
EH_RPC_REQ(RF_CERT_WIFI,      PhyWifiTxTone,                      phy_wifi_tx_tone, phy_wifi_tx_tone, 1)
EH_RPC_REQ(RF_CERT_WIFI,      PhyTxContinEn,                      phy_tx_contin_en, phy_tx_contin_en, 1)
EH_RPC_REQ(RF_CERT_WIFI,      PhyCbw40mEn,                        phy_cbw40m_en, phy_cbw40m_en, 1)

EH_RPC_REQ(RF_CERT_WIFI_HE,   PhyWifi11axTxSet,                   phy_wifi_11ax_tx_set, phy_wifi_11ax_tx_set, 1)

EH_RPC_REQ(RF_CERT_BLE,       PhyBleTx,                           phy_ble_tx, phy_ble_tx, 1)
EH_RPC_REQ(RF_CERT_BLE,       PhyBleRx,                           phy_ble_rx, phy_ble_rx, 1)
EH_RPC_REQ(RF_CERT_BLE,       PhyBtTxTone,                        phy_bt_tx_tone, phy_bt_tx_tone, 1)

EH_RPC_REQ(MEM_MONITOR,       MemMonitor,                         mem_monitor, mem_monitor, 1)

EH_RPC_REQ(COEX,              ExtCoex,                            ext_coex, ext_coex, 1)

EH_RPC_REQ(NW_SPLIT,          SetDhcpDnsStatus,                   set_dhcp_dns, set_dhcp_dns_status, 1)
EH_RPC_REQ(NW_SPLIT,          GetDhcpDnsStatus,                   get_dhcp_dns, get_dhcp_dns_status, 1)

EH_RPC_REQ(PEER_DATA,         CustomRpc,                          custom_rpc, custom_rpc, 1)

EH_RPC_REQ(BT_TX_POWER,       BtSetTxPower,                       bt_set_tx_power, bt_set_tx_power, 1)
EH_RPC_REQ(BT_TX_POWER,       BtGetTxPower,                       bt_get_tx_power, bt_get_tx_power, 1)

EH_RPC_EVT(ALWAYS,            ESPInit,                            esp_init, esp_init)
EH_RPC_EVT(ALWAYS,            Heartbeat,                          heartbeat, heartbeat)
EH_RPC_EVT(ALWAYS,            CustomRpc,                          custom_rpc, custom_rpc)

EH_RPC_EVT(WIFI,              AP_StaConnected,                    ap_sta_connected, ap_sta_connected)
EH_RPC_EVT(WIFI,              AP_StaDisconnected,                 ap_sta_disconnected, ap_sta_disconnected)
EH_RPC_EVT(WIFI,              WifiEventNoArgs,                    wifi_event_no_args, wifi_no_args)
EH_RPC_EVT(WIFI,              StaScanDone,                        sta_scan_done, sta_scan_done)
EH_RPC_EVT(WIFI,              StaConnected,                       sta_connected, sta_connected)
EH_RPC_EVT(WIFI,              StaDisconnected,                    sta_disconnected, sta_disconnected)
EH_RPC_EVT(WIFI,              DhcpDnsStatus,                      dhcp_dns, dhcp_dns_status)
EH_RPC_EVT(WIFI,              Context,                            context, context)

EH_RPC_EVT(WIFI_HE,           StaItwtSetup,                       sta_itwt_setup, itwt_setup)
EH_RPC_EVT(WIFI_HE,           StaItwtTeardown,                    sta_itwt_teardown, itwt_teardown)
EH_RPC_EVT(WIFI_HE,           StaItwtSuspend,                     sta_itwt_suspend, itwt_suspend)
EH_RPC_EVT(WIFI_HE,           StaItwtProbe,                       sta_itwt_probe, itwt_probe)

EH_RPC_EVT(WIFI_DPP,          WifiDppUriReady,                    wifi_dpp_uri_ready, dpp_uri_ready)
EH_RPC_EVT(WIFI_DPP,          WifiDppCfgRecvd,                    wifi_dpp_cfg_recvd, dpp_cfg_recvd)
EH_RPC_EVT(WIFI_DPP,          WifiDppFail,                        wifi_dpp_fail, dpp_fail)

EH_RPC_EVT(MEM_MONITOR,       MemMonitor,                         mem_monitor, mem_monitor)
