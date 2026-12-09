/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "eh_cp_master_config.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#include "eh_cp_feat_rpc_ext_v2_evt_data.h"
#if EH_CP_FEAT_CP_EXT_COEX_READY || EH_CP_FEAT_PHY_ANT_READY
#include "eh_cp_transport_gpio_pin_guard.h"
#include "driver/gpio.h"
#endif
#if EH_CP_FEAT_CP_EXT_COEX_READY
#include "esp_coexist.h"
#endif
#if EH_CP_FEAT_RF_CERT_READY
#include "eh_cp_feat_rf_cert.h"
#include "esp_phy_cert_test.h"
#endif
#if EH_CP_FEAT_PHY_ANT_READY
#include "esp_phy.h"
#include "esp_private/esp_gpio_reserve.h"
#endif
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
#include "eh_cp_feat_bt_core.h"
#endif
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_common_ctx.h"
#include "eh_cp_feat_nw_split_apis.h"
#endif

static const char *TAG = "ehcp_hw";

#if EH_CP_FEAT_RF_CERT_READY
#define CERT_TASK_PRIO 2

static bool s_test_armed;

#if EH_CP_FEAT_RF_CERT_WIFI
static struct {
	uint32_t chan;
	esp_phy_wifi_rate_t rate;
	int8_t backoff;
	uint32_t length_byte, packet_delay, packet_num;
} s_wifi_tx;

static struct {
	uint32_t chan;
	esp_phy_wifi_rate_t rate;
} s_wifi_rx;

#endif
#if EH_CP_FEAT_RF_CERT_BLE
static struct {
	uint32_t txpwr, chan, len;
	esp_phy_ble_type_t data_type;
	uint32_t syncw;
	esp_phy_ble_rate_t rate;
	uint32_t tx_num_in;
} s_ble_tx;

static struct {
	uint32_t chan, syncw;
	esp_phy_ble_rate_t rate;
} s_ble_rx;

#endif
static esp_err_t cert_task_start(TaskFunction_t fn, const char *name, uint32_t stack)
{
	if (s_test_armed) {
		/* No command name here: the host decides what its console calls this. */
		ESP_LOGE(TAG, "a test is already running; stop it first");
		return ESP_ERR_NOT_FINISHED;
	}
	if (xTaskCreate(fn, name, stack, NULL, CERT_TASK_PRIO, NULL) != pdPASS) {
		return ESP_ERR_NO_MEM;
	}
	s_test_armed = true;
	return ESP_OK;
}

static void cert_task_done(void)
{
	s_test_armed = false;
	vTaskDelete(NULL);
}

static bool cert_inited(void)
{
	if (!eh_cp_feat_rf_cert_is_inited()) {
		ESP_LOGE(TAG, "RF cert mode not entered");
		return false;
	}
	return true;
}

int eh_cp_rf_get_rx_result(eh_cp_rf_rx_result_t *r)
{
	esp_phy_rx_result_t res = {0};

	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	esp_phy_get_rx_result(&res);
	r->correct = res.phy_rx_correct_count;
	r->rssi = res.phy_rx_rssi;
	r->total = res.phy_rx_total_count;
	r->flag = res.phy_rx_result_flag;
	ESP_LOGI(TAG, "rx_result: correct=%u total=%u rssi=%d flag=%u",
		(unsigned)r->correct, (unsigned)r->total, (int)r->rssi, (unsigned)r->flag);
	return 0;
}

int eh_cp_rf_cmd_stop(uint32_t value)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	ESP_LOGI(TAG, "cmd_stop: value=%u", (unsigned)value);
	esp_phy_test_start_stop((uint8_t)value);
	s_test_armed = false;
	return 0;
}

#if EH_CP_FEAT_RF_CERT_WIFI
static void cert_wifi_tx(void *arg)
{
	eh_cp_feat_rf_cert_test_begin();
	esp_phy_wifi_tx(s_wifi_tx.chan, s_wifi_tx.rate, s_wifi_tx.backoff,
			s_wifi_tx.length_byte, s_wifi_tx.packet_delay, s_wifi_tx.packet_num);
	cert_task_done();
}

static void cert_wifi_rx(void *arg)
{
	eh_cp_feat_rf_cert_test_begin();
	esp_phy_wifi_rx(s_wifi_rx.chan, s_wifi_rx.rate);
	cert_task_done();
}

int eh_cp_rf_wifi_tx(uint32_t chan, uint32_t rate, int32_t backoff, uint32_t length_byte,
                     uint32_t packet_delay, uint32_t packet_num)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	if (rate >= PHY_WIFI_RATE_MAX) {
		ESP_LOGE(TAG, "rate 0x%x out of range", (unsigned)rate);
		return ESP_ERR_INVALID_ARG;
	}
	/* Channel is unchecked, as in cert_test.  ESP-IDF documents 1~14; what a
	 * dual-band part accepts beyond that is the PHY library's business, and
	 * a check here would only invent a limit ESP-IDF does not impose. */
	ESP_LOGI(TAG, "wifi_tx: chan=%u rate=0x%x backoff=%d len=%u delay=%u num=%u",
		(unsigned)chan, (unsigned)rate, (int)backoff, (unsigned)length_byte,
		(unsigned)packet_delay, (unsigned)packet_num);
	s_wifi_tx.chan = chan;
	s_wifi_tx.rate = (esp_phy_wifi_rate_t)rate;
	s_wifi_tx.backoff = (int8_t)backoff;
	s_wifi_tx.length_byte = length_byte;
	s_wifi_tx.packet_delay = packet_delay;
	s_wifi_tx.packet_num = packet_num;
	return cert_task_start(cert_wifi_tx, "cert_wifi_tx", 1024 * 10);
}

int eh_cp_rf_wifi_rx(uint32_t chan, uint32_t rate)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	if (rate >= PHY_WIFI_RATE_MAX) {
		ESP_LOGE(TAG, "rate 0x%x out of range", (unsigned)rate);
		return ESP_ERR_INVALID_ARG;
	}
	ESP_LOGI(TAG, "wifi_rx: chan=%u rate=0x%x", (unsigned)chan, (unsigned)rate);
	s_wifi_rx.chan = chan;
	s_wifi_rx.rate = (esp_phy_wifi_rate_t)rate;
	return cert_task_start(cert_wifi_rx, "cert_wifi_rx", 1024 * 20);
}

int eh_cp_rf_wifi_tx_tone(uint32_t start, uint32_t chan, uint32_t backoff)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	ESP_LOGI(TAG, "wifi_tx_tone: start=%u chan=%u backoff=%u",
		(unsigned)start, (unsigned)chan, (unsigned)backoff);
	esp_phy_wifi_tx_tone(start, chan, backoff);
	return 0;
}

int eh_cp_rf_tx_contin_en(bool en)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	ESP_LOGI(TAG, "tx_contin_en: %d", (int)en);
	esp_phy_tx_contin_en(en);
	return 0;
}

int eh_cp_rf_cbw40m_en(bool en)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	ESP_LOGI(TAG, "cbw40m_en: %d", (int)en);
	esp_phy_cbw40m_en(en);
	return 0;
}

#if EH_CP_FEAT_RF_CERT_HE
int eh_cp_rf_wifi_11ax_tx_set(uint32_t he_format, uint32_t pe, uint32_t giltf_num, uint32_t ru_index)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	ESP_LOGI(TAG, "11ax_tx_set: he_format=%u pe=%u giltf=%u ru=%u",
		(unsigned)he_format, (unsigned)pe, (unsigned)giltf_num, (unsigned)ru_index);
	esp_phy_11ax_tx_set(he_format, pe, giltf_num, ru_index);
	return 0;
}

#endif
#endif
#if EH_CP_FEAT_RF_CERT_BLE
static void cert_ble_tx(void *arg)
{
	eh_cp_feat_rf_cert_test_begin();
	esp_phy_ble_tx(s_ble_tx.txpwr, s_ble_tx.chan, s_ble_tx.len, s_ble_tx.data_type,
			s_ble_tx.syncw, s_ble_tx.rate, s_ble_tx.tx_num_in);
	cert_task_done();
}

static void cert_ble_rx(void *arg)
{
	eh_cp_feat_rf_cert_test_begin();
	esp_phy_ble_rx(s_ble_rx.chan, s_ble_rx.syncw, s_ble_rx.rate);
	cert_task_done();
}

static bool ble_chan_ok(uint32_t chan)
{
	if (chan > 39) {
		ESP_LOGE(TAG, "BLE channel %u out of range 0..39", (unsigned)chan);
		return false;
	}
	return true;
}

int eh_cp_rf_ble_tx(uint32_t txpwr, uint32_t chan, uint32_t len, uint32_t data_type,
                    uint32_t syncw, uint32_t rate, uint32_t tx_num)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	if (!ble_chan_ok(chan)) {
		return ESP_ERR_INVALID_ARG;
	}
	if (len > 255) {
		ESP_LOGE(TAG, "BLE payload len %u out of range 0..255", (unsigned)len);
		return ESP_ERR_INVALID_ARG;
	}
	if (rate >= PHY_BLE_RATE_MAX || data_type >= PHY_BLE_TYPE_MAX) {
		ESP_LOGE(TAG, "BLE rate/type out of range");
		return ESP_ERR_INVALID_ARG;
	}
	ESP_LOGI(TAG, "ble_tx: pwr=%u chan=%u len=%u type=%u syncw=0x%08x rate=%u num=%u",
		(unsigned)txpwr, (unsigned)chan, (unsigned)len, (unsigned)data_type,
		(unsigned)syncw, (unsigned)rate, (unsigned)tx_num);
	s_ble_tx.txpwr = txpwr;
	s_ble_tx.chan = chan;
	s_ble_tx.len = len;
	s_ble_tx.data_type = (esp_phy_ble_type_t)data_type;
	s_ble_tx.syncw = syncw;
	s_ble_tx.rate = (esp_phy_ble_rate_t)rate;
	s_ble_tx.tx_num_in = tx_num;
	return cert_task_start(cert_ble_tx, "cert_ble_tx", 4096);
}

int eh_cp_rf_ble_rx(uint32_t chan, uint32_t syncw, uint32_t rate)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	if (!ble_chan_ok(chan)) {
		return ESP_ERR_INVALID_ARG;
	}
	if (rate >= PHY_BLE_RATE_MAX) {
		ESP_LOGE(TAG, "BLE rate %u out of range", (unsigned)rate);
		return ESP_ERR_INVALID_ARG;
	}
	ESP_LOGI(TAG, "ble_rx: chan=%u syncw=0x%08x rate=%u",
		(unsigned)chan, (unsigned)syncw, (unsigned)rate);
	s_ble_rx.chan = chan;
	s_ble_rx.syncw = syncw;
	s_ble_rx.rate = (esp_phy_ble_rate_t)rate;
	return cert_task_start(cert_ble_rx, "cert_ble_rx", 4096);
}

int eh_cp_rf_bt_tx_tone(uint32_t start, uint32_t chan, uint32_t power)
{
	if (!cert_inited()) {
		return ESP_ERR_INVALID_STATE;
	}
	if (!ble_chan_ok(chan)) {
		return ESP_ERR_INVALID_ARG;
	}
	ESP_LOGI(TAG, "bt_tx_tone: start=%u chan=%u power=%u",
		(unsigned)start, (unsigned)chan, (unsigned)power);
	esp_phy_bt_tx_tone(start, chan, power);
	return 0;
}

#endif
#endif
