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

#if EH_CP_FEAT_RF_CERT_READY
esp_err_t eh_cp_npb_req_phy_get_rx_result(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Resp_PhyGetRxResult *out = &resp->resp_phy_get_rx_result;
	eh_cp_rf_rx_result_t r = {0};

	out->resp = eh_cp_rf_get_rx_result(&r);
	if (!out->resp) {
		out->rx_correct_count = r.correct;
		out->rx_rssi = r.rssi;
		out->rx_total_count = r.total;
		out->rx_result_flag = r.flag;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_cmd_stop(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_cmd_stop.resp = eh_cp_rf_cmd_stop(req->req_phy_cmd_stop.value);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t eh_cp_npb_req_phy_wifi_tx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifiTx *in = &req->req_phy_wifi_tx;

	resp->resp_phy_wifi_tx.resp = eh_cp_rf_wifi_tx(in->chan, in->rate, in->backoff,
			in->length_byte, in->packet_delay, in->packet_num);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_wifi_rx(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_wifi_rx.resp = eh_cp_rf_wifi_rx(req->req_phy_wifi_rx.chan,
			req->req_phy_wifi_rx.rate);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_wifi_tx_tone(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifiTxTone *in = &req->req_phy_wifi_tx_tone;

	resp->resp_phy_wifi_tx_tone.resp = eh_cp_rf_wifi_tx_tone(in->start, in->chan, in->backoff);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_tx_contin_en(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_tx_contin_en.resp = eh_cp_rf_tx_contin_en(req->req_phy_tx_contin_en.contin_en);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_cbw40m_en(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_phy_cbw40m_en.resp = eh_cp_rf_cbw40m_en(req->req_phy_cbw40m_en.en);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_HE
esp_err_t eh_cp_npb_req_phy_wifi_11ax_tx_set(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyWifi11axTxSet *in = &req->req_phy_wifi_11ax_tx_set;

	resp->resp_phy_wifi_11ax_tx_set.resp = eh_cp_rf_wifi_11ax_tx_set(in->he_format, in->pe,
			in->giltf_num, in->ru_index);
	return ESP_OK;
}

#endif
#endif
#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t eh_cp_npb_req_phy_ble_tx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBleTx *in = &req->req_phy_ble_tx;

	resp->resp_phy_ble_tx.resp = eh_cp_rf_ble_tx(in->txpwr, in->chan, in->len,
			in->data_type, in->syncw, in->rate, in->tx_num);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_ble_rx(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBleRx *in = &req->req_phy_ble_rx;

	resp->resp_phy_ble_rx.resp = eh_cp_rf_ble_rx(in->chan, in->syncw, in->rate);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_phy_bt_tx_tone(npb_Rpc *req, npb_Rpc *resp)
{
	const npb_Rpc_Req_PhyBtTxTone *in = &req->req_phy_bt_tx_tone;

	resp->resp_phy_bt_tx_tone.resp = eh_cp_rf_bt_tx_tone(in->start, in->chan, in->power);
	return ESP_OK;
}

#endif
#endif
