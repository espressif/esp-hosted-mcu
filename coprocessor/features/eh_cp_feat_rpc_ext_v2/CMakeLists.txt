# SPDX-License-Identifier: Apache-2.0

if(NOT CONFIG_ESP_HOSTED_CP_FEAT_RPC_EXT_V2_READY)
    return()
endif()

# Layout: src/ops/<feature>.c is codec-free; src/npb/npb_<feature>.c or
# src/pbc/pbc_<feature>.c maps that feature to the codec. A feature that is
# off compiles none of its files.
if(CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB)
    set(c npb)
else()
    set(c pbc)  # protobuf-c (deprecated)
endif()

set(srcs
    src/eh_cp_feat_rpc_ext_v2.c
    src/ops/events.c
    src/ops/system.c
    src/${c}/${c}_codec.c
    src/${c}/${c}_buf.c
    src/${c}/${c}_evt.c
    src/${c}/${c}_context.c
)

if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_READY)
    list(APPEND srcs
        src/ops/wifi_cfg.c
        src/ops/wifi_scan.c
        src/${c}/${c}_wifi.c
        src/${c}/${c}_wifi_cfg.c
        src/${c}/${c}_wifi_scan.c)
    if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_ENT_READY)
        list(APPEND srcs src/${c}/${c}_wifi_ent.c)
    endif()
    if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_DPP_READY)
        list(APPEND srcs src/${c}/${c}_wifi_dpp.c)
    endif()
    if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_ITWT_READY)
        list(APPEND srcs src/${c}/${c}_wifi_itwt.c)
    endif()
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_SYSTEM_READY)
    list(APPEND srcs src/${c}/${c}_system.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_GPIO_EXP_READY)
    list(APPEND srcs src/${c}/${c}_gpio.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_PHY_ANT_READY)
    list(APPEND srcs src/ops/phy_ant.c src/${c}/${c}_phy_ant.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_RF_CERT_READY)
    list(APPEND srcs src/ops/rf_cert.c src/${c}/${c}_rf_cert.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_DEBUG_MEM_MONITOR_READY)
    list(APPEND srcs src/ops/mem_monitor.c src/${c}/${c}_mem_monitor.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_CP_EXT_COEX_READY)
    list(APPEND srcs src/ops/coex.c src/${c}/${c}_coex.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_NW_SPLIT_READY)
    list(APPEND srcs src/ops/nw_split.c src/${c}/${c}_nw_split.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_PEER_DATA_READY)
    list(APPEND srcs src/${c}/${c}_peer_data.c)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_BT_TX_POWER_READY)
    list(APPEND srcs src/ops/bt.c src/${c}/${c}_bt.c)
endif()

add_library(eh_cp_feat_rpc_ext_v2 STATIC ${srcs})

target_include_directories(eh_cp_feat_rpc_ext_v2
	PUBLIC
		"include"
	PRIVATE
		"private_include"
)

set(required_components
    idf::esp_event
    idf::app_update
)

if(CONFIG_ESP_HOSTED_CP_FEAT_NW_SPLIT_READY)
    list(APPEND required_components eh_cp_feat_nw_split)
endif()

if(CONFIG_ESP_HOSTED_CP_FEAT_SYSTEM_READY)
    list(APPEND required_components eh_cp_feat_system)
endif()

if(CONFIG_ESP_HOSTED_CP_FEAT_CP_EXT_COEX_READY)
    list(APPEND required_components idf::esp_coex)
endif()

if(CONFIG_ESP_HOSTED_CP_FEAT_PEER_DATA_READY)
    list(APPEND required_components eh_cp_feat_peer_data)
endif()

if(CONFIG_ESP_WIFI_REMOTE_EAP_ENABLED OR CONFIG_ESP_WIFI_ENTERPRISE_SUPPORT)
    list(APPEND required_components idf::wpa_supplicant)
endif()

target_link_libraries(eh_cp_feat_rpc_ext_v2
	PUBLIC
		eh_cp_core
		eh_cp_feat_rpc
		eh_common
		eh_proto_v2
		${required_components}
)

if(CONFIG_ESP_HOSTED_CP_FEAT_RPC_EXT_V2_AUTO_INIT)
    target_link_options(eh_cp_feat_rpc_ext_v2 INTERFACE
        "-Wl,--undefined=eh_cp_feat_rpc_ext_v2_init")
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_wifi)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_ENT_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_wifi_ext_ent)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_ITWT_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_wifi_ext_itwt)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_DPP_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_wifi_ext_dpp)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_BT_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_bt)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_GPIO_EXP_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_gpio_exp)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_PHY_ANT_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_phy_ant)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_OPENTHREAD_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_openthread)
endif()
if(CONFIG_ESP_HOSTED_CP_FEAT_RF_CERT_READY)
    target_link_libraries(eh_cp_feat_rpc_ext_v2 PUBLIC eh_cp_feat_rf_cert)
endif()

if(TARGET eh_cp)
    target_link_libraries(eh_cp INTERFACE eh_cp_feat_rpc_ext_v2)
endif()
