/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <inttypes.h>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_app_desc.h"
#include "eh_cp_master_config.h"
#include "eh_common_fw_version.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rpc_ext_v2_evt_data.h"
#if EH_CP_FEAT_GPIO_EXP_READY
#include "driver/gpio.h"
#include "eh_cp_transport_gpio_pin_guard.h"
#endif
#if EH_CP_FEAT_PHY_ANT_READY
#include "esp_phy.h"
#endif
#if EH_CP_FEAT_PEER_DATA_READY
#include "eh_cp_feat_peer_data.h"
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_common_ctx.h"
#include "eh_cp_feat_nw_split_apis.h"
#include "eh_cp_feat_nw_split_events.h"
#endif

#if EH_CP_FEAT_PHY_ANT_READY
esp_err_t eh_cp_npb_req_phy_ant_set_gpio(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetAntGpio *in = &req->req_wifi_set_ant_gpio;
	eh_cp_ant_gpio_req_t r = {0};

	_Static_assert(sizeof(in->config.gpio_cfgs) / sizeof(in->config.gpio_cfgs[0]) ==
		EH_CP_PHY_ANT_GPIO_SLOTS + 1, "max_count in rpc_v2.options");
	if (!in->has_config) {
		resp->resp_wifi_set_ant_gpio.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	r.n = in->config.gpio_cfgs_count;
	for (size_t i = 0; i < r.n; i++) {
		r.slot[i].select = in->config.gpio_cfgs[i].gpio_select;
		r.slot[i].num = in->config.gpio_cfgs[i].gpio_num;
	}
	resp->resp_wifi_set_ant_gpio.resp = eh_cp_phy_ant_set_gpio(&r);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_get_gpio(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetAntGpio *out = &resp->resp_wifi_get_ant_gpio;
	esp_phy_ant_gpio_config_t cfg = {0};

	out->resp = esp_phy_get_ant_gpio(&cfg);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_config = true;
	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		out->config.gpio_cfgs[i].gpio_select = cfg.gpio_cfg[i].gpio_select;
		out->config.gpio_cfgs[i].gpio_num = cfg.gpio_cfg[i].gpio_num;
	}
	out->config.gpio_cfgs_count = EH_CP_PHY_ANT_GPIO_SLOTS;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_set(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_WifiSetAnt *in = &req->req_wifi_set_ant;

	/* The 4-bit fields would truncate silently. */
	if (!in->has_config || in->config.enabled_ant0 > 0xF || in->config.enabled_ant1 > 0xF) {
		resp->resp_wifi_set_ant.resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}
	esp_phy_ant_config_t cfg = {
		.rx_ant_mode    = (esp_phy_ant_mode_t)in->config.rx_ant_mode,
		.rx_ant_default = (esp_phy_ant_t)in->config.rx_ant_default,
		.tx_ant_mode    = (esp_phy_ant_mode_t)in->config.tx_ant_mode,
		.enabled_ant0   = in->config.enabled_ant0,
		.enabled_ant1   = in->config.enabled_ant1,
	};
	resp->resp_wifi_set_ant.resp = esp_phy_set_ant(&cfg);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ant_get(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_WifiGetAnt *out = &resp->resp_wifi_get_ant;
	esp_phy_ant_config_t cfg = {0};

	out->resp = esp_phy_get_ant(&cfg);
	if (out->resp) {
		return ESP_OK;
	}
	out->has_config = true;
	out->config.rx_ant_mode = cfg.rx_ant_mode;
	out->config.rx_ant_default = cfg.rx_ant_default;
	out->config.tx_ant_mode = cfg.tx_ant_mode;
	out->config.enabled_ant0 = cfg.enabled_ant0;
	out->config.enabled_ant1 = cfg.enabled_ant1;
	return ESP_OK;
}

#endif
