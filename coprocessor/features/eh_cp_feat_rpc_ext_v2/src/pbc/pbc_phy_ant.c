/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_PHY_ANT_READY
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_transport_gpio_pin_guard.h"
#include "esp_phy.h"
#include "esp_log.h"
#include "esp_private/esp_gpio_reserve.h"
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_PHY_ANT_READY
static const char *TAG = "rpc_phy_ant";

/* One ineligible slot rejects the whole request: a partial apply would leave
 * the switch half-wired. */
esp_err_t req_phy_ant_set_gpio(Rpc *req, Rpc *resp, void *priv_data)
{
    eh_cp_ant_gpio_req_t r = {0};
    const WifiAntGpioConfig *in;

    RPC_TEMPLATE(RpcRespWifiSetAntGpio, resp_wifi_set_ant_gpio,
            RpcReqWifiSetAntGpio, req_wifi_set_ant_gpio,
            rpc__resp__wifi_set_ant_gpio__init);
    in = req_payload->config;
    if (!in || in->n_gpio_cfgs > EH_CP_PHY_ANT_GPIO_SLOTS) {
        resp_payload->resp = ESP_ERR_INVALID_ARG;
        return ESP_OK;
    }
    r.n = in->n_gpio_cfgs;
    for (size_t i = 0; i < r.n; i++) {
        if (in->gpio_cfgs[i]) {
            r.slot[i].select = in->gpio_cfgs[i]->gpio_select;
            r.slot[i].num = in->gpio_cfgs[i]->gpio_num;
        }
    }
    resp_payload->resp = eh_cp_phy_ant_set_gpio(&r);
    return ESP_OK;
}

esp_err_t req_phy_ant_get_gpio(Rpc *req, Rpc *resp, void *priv_data)
{
    RPC_TEMPLATE_SIMPLE(RpcRespWifiGetAntGpio, resp_wifi_get_ant_gpio,
            RpcReqWifiGetAntGpio, req_wifi_get_ant_gpio,
            rpc__resp__wifi_get_ant_gpio__init);

    esp_phy_ant_gpio_config_t cfg = {0};
    RPC_RET_FAIL_IF(esp_phy_get_ant_gpio(&cfg));

    /* Freed by rpc__free_unpacked() on the response. */
    WifiAntGpioConfig *out = calloc(1, sizeof(*out));
    WifiAntGpio **slots = calloc(EH_CP_PHY_ANT_GPIO_SLOTS, sizeof(*slots));
    if (!out || !slots) {
        free(out);
        free(slots);
        resp_payload->resp = ESP_ERR_NO_MEM;
        return ESP_OK;
    }
    wifi_ant_gpio_config__init(out);
    out->gpio_cfgs = slots;
    resp_payload->config = out;
    for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
        WifiAntGpio *g = calloc(1, sizeof(*g));
        if (!g) {
            resp_payload->resp = ESP_ERR_NO_MEM;
            return ESP_OK;
        }
        wifi_ant_gpio__init(g);
        g->gpio_select = cfg.gpio_cfg[i].gpio_select;
        g->gpio_num = cfg.gpio_cfg[i].gpio_num;
        slots[i] = g;
        out->n_gpio_cfgs = i + 1;
    }
    return ESP_OK;
}

esp_err_t req_phy_ant_set(Rpc *req, Rpc *resp, void *priv_data)
{
    RPC_TEMPLATE(RpcRespWifiSetAnt, resp_wifi_set_ant,
            RpcReqWifiSetAnt, req_wifi_set_ant,
            rpc__resp__wifi_set_ant__init);

    const WifiAntConfig *in = req_payload->config;
    /* The 4-bit fields would truncate silently. */
    if (!in || in->enabled_ant0 > 0xF || in->enabled_ant1 > 0xF) {
        resp_payload->resp = ESP_ERR_INVALID_ARG;
        return ESP_OK;
    }
    esp_phy_ant_config_t cfg = {
        .rx_ant_mode    = (esp_phy_ant_mode_t)in->rx_ant_mode,
        .rx_ant_default = (esp_phy_ant_t)in->rx_ant_default,
        .tx_ant_mode    = (esp_phy_ant_mode_t)in->tx_ant_mode,
        .enabled_ant0   = in->enabled_ant0,
        .enabled_ant1   = in->enabled_ant1,
    };
    RPC_RET_FAIL_IF(esp_phy_set_ant(&cfg));
    return ESP_OK;
}

esp_err_t req_phy_ant_get(Rpc *req, Rpc *resp, void *priv_data)
{
    RPC_TEMPLATE_SIMPLE(RpcRespWifiGetAnt, resp_wifi_get_ant,
            RpcReqWifiGetAnt, req_wifi_get_ant,
            rpc__resp__wifi_get_ant__init);

    esp_phy_ant_config_t cfg = {0};
    RPC_RET_FAIL_IF(esp_phy_get_ant(&cfg));

    WifiAntConfig *out = calloc(1, sizeof(*out));
    if (!out) {
        resp_payload->resp = ESP_ERR_NO_MEM;
        return ESP_OK;
    }
    wifi_ant_config__init(out);
    out->rx_ant_mode    = cfg.rx_ant_mode;
    out->rx_ant_default = cfg.rx_ant_default;
    out->tx_ant_mode    = cfg.tx_ant_mode;
    out->enabled_ant0   = cfg.enabled_ant0;
    out->enabled_ant1   = cfg.enabled_ant1;
    resp_payload->config = out;
    return ESP_OK;
}

#endif
#endif
