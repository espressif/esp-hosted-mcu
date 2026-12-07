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

/* ---- external coex ---------------------------------------------------- */
#if EH_CP_FEAT_CP_EXT_COEX_READY
static bool s_extern_coex_on = false;

int eh_cp_ext_coex(const eh_cp_ext_coex_req_t *r)
{
#if defined(CONFIG_EXTERNAL_COEX_ENABLE) || defined(CONFIG_ESP_COEX_EXTERNAL_COEXIST_ENABLE)
	esp_err_t ret;

	switch (r->cmd) {
	case EH_CP_EXT_COEX_SET_GPIO_PIN: {
		esp_external_coex_gpio_set_t pins = {
			.request = (gpio_num_t)r->request_pin,
			.priority = (gpio_num_t)r->priority_pin,
			.grant = (gpio_num_t)r->grant_pin,
			.tx_line = (gpio_num_t)r->tx_line_pin,
		};
		gpio_num_t list[] = { pins.request, pins.priority, pins.grant, pins.tx_line };

		if (r->wire_type > EXTERNAL_COEXIST_WIRE_4) {
			return ESP_ERR_INVALID_ARG;
		}
		for (int i = 0; i < 4; i++) {
			if (list[i] < 0 || list[i] == GPIO_NUM_NC) {
				continue;
			}
			if (!eh_cp_transport_gpio_pin_guard_is_eligible(list[i])) {
				ESP_LOGE(TAG, "GPIO %d reserved by transport", (int)list[i]);
				return ESP_ERR_INVALID_ARG;
			}
		}
		ret = esp_enable_extern_coex_gpio_pin((external_coex_wire_t)r->wire_type, pins);
		if (!ret) {
			s_extern_coex_on = true;
		}
		return ret;
	}
	case EH_CP_EXT_COEX_DISABLE:
		if (!s_extern_coex_on) {
			return ESP_ERR_INVALID_STATE;
		}
		ret = esp_disable_extern_coex_gpio_pin();
		if (!ret) {
			s_extern_coex_on = false;
		}
		return ret;
	case EH_CP_EXT_COEX_SET_WORK_MODE:
		return esp_external_coex_set_work_mode((esp_extern_coex_work_mode_t)r->work_mode);
#if defined(SOC_EXTERNAL_COEX_ADVANCE) && SOC_EXTERNAL_COEX_ADVANCE
	case EH_CP_EXT_COEX_SET_GRANT_DELAY:
		return esp_external_coex_set_grant_delay((uint8_t)r->grant_delay_us);
	case EH_CP_EXT_COEX_SET_VALIDATE_HIGH:
		return esp_external_coex_set_validate_high(r->validate_high);
#else
	case EH_CP_EXT_COEX_SET_GRANT_DELAY:
	case EH_CP_EXT_COEX_SET_VALIDATE_HIGH:
		return ESP_ERR_NOT_SUPPORTED;
#endif
	default:
		return ESP_ERR_INVALID_ARG;
	}
#else
	return ESP_ERR_NOT_SUPPORTED;
#endif
}
#endif

/* ---- memory monitor ---------------------------------------------------- */
#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
static TimerHandle_t s_mm_timer = NULL;
static mem_monitor_evt_params_t s_mm_thresholds = {0};
static bool s_mm_report_always = false;
static uint32_t s_mm_interval_sec = 0;

static void mem_monitor_timer_cb(TimerHandle_t t)
{
	bool exceeded = false;
	mem_monitor_evt_params_t cur = {0};

	cur.internal_mem_dma = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	cur.internal_mem_8bit = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	cur.external_mem_dma = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	cur.external_mem_8bit = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	if (cur.internal_mem_dma < s_mm_thresholds.internal_mem_dma ||
	    cur.internal_mem_8bit < s_mm_thresholds.internal_mem_8bit) {
		exceeded = true;
	}
#if CONFIG_SPIRAM
	if (cur.external_mem_dma < s_mm_thresholds.external_mem_dma ||
	    cur.external_mem_8bit < s_mm_thresholds.external_mem_8bit) {
		exceeded = true;
	}
#endif
	if (exceeded || s_mm_report_always) {
		mem_monitor_evt_data_t evt = {0};

		evt.total_free_heap_size = esp_get_free_heap_size();
		evt.min_free_heap_size = esp_get_minimum_free_heap_size();
		evt.free_size = cur;
		evt.largest_free_block.internal_mem_dma =
			heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
		evt.largest_free_block.internal_mem_8bit =
			heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
		evt.largest_free_block.external_mem_dma =
			heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
		evt.largest_free_block.external_mem_8bit =
			heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
		eh_cp_rpc_send_event(EH_RPC_V2_EVT_MEM_MONITOR, (uint8_t *)&evt, sizeof(evt));
	}
}

int eh_cp_mem_monitor(const eh_cp_mem_monitor_req_t *r, eh_cp_mem_monitor_stats_t *st)
{
	if (!r->have_thresholds) {
		ESP_LOGW(TAG, "missing internal/external params");
		return ESP_ERR_INVALID_ARG;
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE) {
		if (!r->interval_sec) {
			return ESP_ERR_INVALID_ARG;
		}
		if (!r->report_always && !r->int_dma && !r->int_8bit && !r->ext_dma && !r->ext_8bit) {
			return ESP_ERR_INVALID_ARG;
		}
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE || r->config == EH_CP_MEM_MONITOR_DISABLE) {
		if (s_mm_timer) {
			if (xTimerIsTimerActive(s_mm_timer)) {
				xTimerStop(s_mm_timer, portMAX_DELAY);
			}
			xTimerDelete(s_mm_timer, portMAX_DELAY);
			s_mm_timer = NULL;
		}
	}
	if (r->config == EH_CP_MEM_MONITOR_ENABLE) {
		s_mm_thresholds.internal_mem_dma = r->int_dma;
		s_mm_thresholds.internal_mem_8bit = r->int_8bit;
		s_mm_thresholds.external_mem_dma = r->ext_dma;
		s_mm_thresholds.external_mem_8bit = r->ext_8bit;
		s_mm_report_always = r->report_always;
		s_mm_interval_sec = r->interval_sec;
		s_mm_timer = xTimerCreate("MemMonTimer", pdMS_TO_TICKS(s_mm_interval_sec * 1000),
		                          pdTRUE, 0, mem_monitor_timer_cb);
		if (!s_mm_timer) {
			ESP_LOGE(TAG, "timer create failed");
			return ESP_FAIL;
		}
		if (!xTimerStart(s_mm_timer, portMAX_DELAY)) {
			ESP_LOGE(TAG, "timer start failed");
			xTimerDelete(s_mm_timer, portMAX_DELAY);
			s_mm_timer = NULL;
			return ESP_FAIL;
		}
	}
	st->report_always = s_mm_report_always;
	st->interval_sec = s_mm_interval_sec;
	st->total_free = esp_get_free_heap_size();
	st->int_dma_free = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	st->int_dma_largest = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
	st->int_8bit_free = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	st->int_8bit_largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
	st->ext_dma_free = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	st->ext_dma_largest = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_SPIRAM);
	st->ext_8bit_free = heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	st->ext_8bit_largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
	return 0;
}
#endif

/* ---- RF certification tests -------------------------------------------- */
#if EH_CP_FEAT_RF_CERT_READY
#define CERT_TASK_PRIO 2
static bool s_test_armed;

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
#endif /* EH_CP_FEAT_RF_CERT_WIFI */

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
#endif /* EH_CP_FEAT_RF_CERT_BLE */
#endif /* EH_CP_FEAT_RF_CERT_READY */

/* ---- antenna GPIOs ----------------------------------------------------- */
#if EH_CP_FEAT_PHY_ANT_READY
_Static_assert(EH_CP_PHY_ANT_GPIO_SLOTS ==
	sizeof(((esp_phy_ant_gpio_config_t *)0)->gpio_cfg) / sizeof(esp_phy_ant_gpio_t),
	"EH_CP_PHY_ANT_GPIO_SLOTS must match esp_phy_ant_gpio_config_t");

static esp_err_t check_reserved(const esp_phy_ant_gpio_config_t *old,
                                const esp_phy_ant_gpio_config_t *cfg)
{
	uint64_t own = 0;

	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (old->gpio_cfg[i].gpio_select) {
			own |= BIT64(old->gpio_cfg[i].gpio_num);
		}
	}
	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (!cfg->gpio_cfg[i].gpio_select) {
			continue;
		}
		uint64_t pin = BIT64(cfg->gpio_cfg[i].gpio_num);
		if (!(own & pin) && esp_gpio_is_reserved(pin)) {
			ESP_LOGE(TAG, "slot %u: GPIO %u reserved", (unsigned)i,
				(unsigned)cfg->gpio_cfg[i].gpio_num);
			return ESP_ERR_INVALID_ARG;
		}
	}
	return ESP_OK;
}

#if EH_CP_FEAT_PHY_ANT_IDF_GPIO_RSV_WORKAROUND
static esp_err_t set_ant_gpio(esp_phy_ant_gpio_config_t *cfg)
{
	uint64_t wrong = 0;
	uint64_t held = 0;
	esp_err_t err;

	for (size_t i = 0; i < EH_CP_PHY_ANT_GPIO_SLOTS; i++) {
		if (cfg->gpio_cfg[i].gpio_select) {
			wrong |= (uint64_t)cfg->gpio_cfg[i].gpio_num;
		}
	}
	for (int b = 0; b < 64; b++) {
		if ((wrong & BIT64(b)) && esp_gpio_is_reserved(BIT64(b))) {
			held |= BIT64(b);
		}
	}
	esp_gpio_revoke(held);
	err = esp_phy_set_ant_gpio(cfg);
	esp_gpio_reserve(held);
	return err;
}
#else
static esp_err_t set_ant_gpio(esp_phy_ant_gpio_config_t *cfg)
{
	return esp_phy_set_ant_gpio(cfg);
}
#endif

int eh_cp_phy_ant_set_gpio(const eh_cp_ant_gpio_req_t *r)
{
	esp_phy_ant_gpio_config_t cfg = {0};
	esp_phy_ant_gpio_config_t old = {0};
	esp_err_t ret;

	if (r->n > EH_CP_PHY_ANT_GPIO_SLOTS) {
		return ESP_ERR_INVALID_ARG;
	}
	for (size_t i = 0; i < r->n; i++) {
		int num = (int)r->slot[i].num;

		if (!r->slot[i].select) {
			continue;
		}
		if (!GPIO_IS_VALID_OUTPUT_GPIO(num)) {
			ESP_LOGE(TAG, "slot %u: GPIO %d is not an output pad", (unsigned)i, num);
			return ESP_ERR_INVALID_ARG;
		}
		if (!eh_cp_transport_gpio_pin_guard_is_eligible((gpio_num_t)num)) {
			ESP_LOGE(TAG, "slot %u: GPIO %d reserved by transport", (unsigned)i, num);
			return ESP_ERR_INVALID_ARG;
		}
		cfg.gpio_cfg[i].gpio_select = 1;
		cfg.gpio_cfg[i].gpio_num = num;
	}
	ret = esp_phy_get_ant_gpio(&old);
	if (!ret) {
		ret = check_reserved(&old, &cfg);
	}
	if (!ret) {
		ret = set_ant_gpio(&cfg);
	}
	return ret;
}
#endif

/* ---- BT TX power -------------------------------------------------------- */
#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
static esp_err_t tx_power_args_check(bool enhanced, uint32_t type, uint32_t handle)
{
	if (!enhanced) {
		return type < ESP_BLE_PWR_TYPE_NUM ? ESP_OK : ESP_ERR_INVALID_ARG;
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	if (type >= ESP_BLE_ENHANCED_PWR_TYPE_MAX) {
		return ESP_ERR_NOT_SUPPORTED;
	}
	return handle <= UINT16_MAX ? ESP_OK : ESP_ERR_INVALID_ARG;
#else
	(void)handle;
	return ESP_ERR_NOT_SUPPORTED;
#endif
}

int eh_cp_bt_set_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t level)
{
	esp_err_t ret = tx_power_args_check(enhanced, type, handle);

	if (ret == ESP_OK && level > UINT8_MAX) {
		ret = ESP_ERR_INVALID_ARG;
	}
	if (ret == ESP_OK && !enhanced) {
		ret = eh_cp_bt_tx_power_set((esp_ble_power_type_t)type, (eh_power_level_t)level);
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	else if (ret == ESP_OK) {
		ret = eh_cp_bt_tx_power_set_enhanced((esp_ble_enhanced_power_type_t)type,
				(uint16_t)handle, (eh_power_level_t)level);
	}
#endif
	return ret;
}

int eh_cp_bt_get_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t *level)
{
	esp_err_t ret = tx_power_args_check(enhanced, type, handle);

	*level = EH_PWR_LVL_INVALID;
	if (ret == ESP_OK && !enhanced) {
		*level = eh_cp_bt_tx_power_get((esp_ble_power_type_t)type);
	}
#if EH_CP_BT_PWR_HAS_ENHANCED
	else if (ret == ESP_OK) {
		*level = eh_cp_bt_tx_power_get_enhanced((esp_ble_enhanced_power_type_t)type,
				(uint16_t)handle);
	}
#endif
	return ret;
}
#endif

/* ---- network split context ---------------------------------------------- */
#if EH_CP_FEAT_NW_SPLIT_READY
int eh_cp_ctx_nw_split_ip_owner(const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_size, size_t *out_len)
{
	eh_ctx_ip_owner_req_t rq;
	eh_ctx_ip_owner_t a = {0};
	bool pending = false;
	esp_err_t rc;

	*out_len = 0;
	if (!eh_ctx_unpack(&rq, sizeof(rq), sizeof(rq), in, in_len)) {
		return ESP_ERR_INVALID_ARG;
	}
	rc = eh_cp_feat_nw_split_set_ip_owner(rq.owner, &a.owner, &pending);
	a.pending = pending;
	if (out_size < sizeof(a)) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(out, &a, sizeof(a));
	*out_len = sizeof(a);
	return rc;
}
#endif
