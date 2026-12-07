/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY

#if EH_CP_FEAT_RF_CERT_READY

#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rf_cert.h"
#include "esp_phy_cert_test.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "rpc_rf_cert";

/* esp_phy_wifi_tx/rx and esp_phy_ble_tx/rx do not return while a test runs, and
 * a packet count of 0 means never.  On the RPC dispatcher that would deadlock
 * it and the stop command could never arrive, so each gets its own task —
 * names and stack sizes as in ESP-IDF's cert_test.
 *
 * A task blocked in the PHY holds its stack until the test ends, so starting
 * one test after another without a stop would pile them up.  The rule is the
 * protocol itself: start, stop, start.  A second start without a stop is
 * refused; once a stop is issued the next start is allowed, whether or not
 * the PHY call has returned yet. */
esp_err_t req_phy_get_rx_result(Rpc *req, Rpc *resp, void *priv_data)
{
	eh_cp_rf_rx_result_t r = {0};

	RPC_TEMPLATE_SIMPLE(RpcRespPhyGetRxResult, resp_phy_get_rx_result,
			RpcReqPhyGetRxResult, req_phy_get_rx_result,
			rpc__resp__phy_get_rx_result__init);
	resp_payload->resp = eh_cp_rf_get_rx_result(&r);
	if (!resp_payload->resp) {
		resp_payload->rx_correct_count = r.correct;
		resp_payload->rx_rssi          = r.rssi;
		resp_payload->rx_total_count   = r.total;
		resp_payload->rx_result_flag   = r.flag;
	}
	return ESP_OK;
}

esp_err_t req_phy_cmd_stop(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyCmdStop, resp_phy_cmd_stop,
			RpcReqPhyCmdStop, req_phy_cmd_stop,
			rpc__resp__phy_cmd_stop__init);
	resp_payload->resp = eh_cp_rf_cmd_stop(req_payload->value);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_WIFI
esp_err_t req_phy_wifi_tx(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyWifiTx, resp_phy_wifi_tx,
			RpcReqPhyWifiTx, req_phy_wifi_tx,
			rpc__resp__phy_wifi_tx__init);
	resp_payload->resp = eh_cp_rf_wifi_tx(req_payload->chan, req_payload->rate,
			req_payload->backoff, req_payload->length_byte,
			req_payload->packet_delay, req_payload->packet_num);
	return ESP_OK;
}

esp_err_t req_phy_wifi_rx(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyWifiRx, resp_phy_wifi_rx,
			RpcReqPhyWifiRx, req_phy_wifi_rx,
			rpc__resp__phy_wifi_rx__init);
	resp_payload->resp = eh_cp_rf_wifi_rx(req_payload->chan, req_payload->rate);
	return ESP_OK;
}

esp_err_t req_phy_wifi_tx_tone(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyWifiTxTone, resp_phy_wifi_tx_tone,
			RpcReqPhyWifiTxTone, req_phy_wifi_tx_tone,
			rpc__resp__phy_wifi_tx_tone__init);
	resp_payload->resp = eh_cp_rf_wifi_tx_tone(req_payload->start, req_payload->chan,
			req_payload->backoff);
	return ESP_OK;
}

esp_err_t req_phy_tx_contin_en(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyTxContinEn, resp_phy_tx_contin_en,
			RpcReqPhyTxContinEn, req_phy_tx_contin_en,
			rpc__resp__phy_tx_contin_en__init);
	resp_payload->resp = eh_cp_rf_tx_contin_en(req_payload->contin_en);
	return ESP_OK;
}

esp_err_t req_phy_cbw40m_en(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyCbw40mEn, resp_phy_cbw40m_en,
			RpcReqPhyCbw40mEn, req_phy_cbw40m_en,
			rpc__resp__phy_cbw40m_en__init);
	resp_payload->resp = eh_cp_rf_cbw40m_en(req_payload->en);
	return ESP_OK;
}

#if EH_CP_FEAT_RF_CERT_HE
esp_err_t req_phy_wifi_11ax_tx_set(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyWifi11axTxSet, resp_phy_wifi_11ax_tx_set,
			RpcReqPhyWifi11axTxSet, req_phy_wifi_11ax_tx_set,
			rpc__resp__phy_wifi11ax_tx_set__init);
	resp_payload->resp = eh_cp_rf_wifi_11ax_tx_set(req_payload->he_format, req_payload->pe,
			req_payload->giltf_num, req_payload->ru_index);
	return ESP_OK;
}
#endif
#endif /* EH_CP_FEAT_RF_CERT_WIFI */

#if EH_CP_FEAT_RF_CERT_BLE
esp_err_t req_phy_ble_tx(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyBleTx, resp_phy_ble_tx,
			RpcReqPhyBleTx, req_phy_ble_tx,
			rpc__resp__phy_ble_tx__init);
	resp_payload->resp = eh_cp_rf_ble_tx(req_payload->txpwr, req_payload->chan,
			req_payload->len, req_payload->data_type, req_payload->syncw,
			req_payload->rate, req_payload->tx_num);
	return ESP_OK;
}

esp_err_t req_phy_ble_rx(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyBleRx, resp_phy_ble_rx,
			RpcReqPhyBleRx, req_phy_ble_rx,
			rpc__resp__phy_ble_rx__init);
	resp_payload->resp = eh_cp_rf_ble_rx(req_payload->chan, req_payload->syncw,
			req_payload->rate);
	return ESP_OK;
}

esp_err_t req_phy_bt_tx_tone(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespPhyBtTxTone, resp_phy_bt_tx_tone,
			RpcReqPhyBtTxTone, req_phy_bt_tx_tone,
			rpc__resp__phy_bt_tx_tone__init);
	resp_payload->resp = eh_cp_rf_bt_tx_tone(req_payload->start, req_payload->chan,
			req_payload->power);
	return ESP_OK;
}
#endif /* EH_CP_FEAT_RF_CERT_BLE */
#endif /* EH_CP_FEAT_RF_CERT_READY */
#endif /* EH_CP_FEAT_RPC_EXT_V2_READY */
