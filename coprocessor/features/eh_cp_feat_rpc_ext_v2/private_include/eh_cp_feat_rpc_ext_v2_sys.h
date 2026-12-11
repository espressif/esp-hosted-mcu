/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* System, OTA, feature, coex, memory-monitor, RF-cert, antenna and BT TX
 * power operations shared by the protobuf-c and nanopb handlers. Inputs are
 * plain values; each returns the value for the response 'resp' field.
 * Enum values below are the rpc_v2.proto values; each codec asserts them. */

#ifndef EH_CP_FEAT_RPC_EXT_V2_SYS_H
#define EH_CP_FEAT_RPC_EXT_V2_SYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "eh_cp_master_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* OTA: state is kept here across begin/write/end/activate. */
int eh_cp_ota_begin(void);
int eh_cp_ota_write(const uint8_t *data, size_t len);
int eh_cp_ota_end(void);
int eh_cp_ota_activate(void);

int eh_cp_heartbeat_configure(bool enable, int32_t duration_sec);

#define EH_CP_FEATURE_BLUETOOTH                  1
#define EH_CP_FEATURE_OPENTHREAD_RCP             2
#define EH_CP_FEATURE_RF_CERT                    3
#define EH_CP_FEATURE_CMD_BT_INIT                1
#define EH_CP_FEATURE_CMD_BT_DEINIT              2
#define EH_CP_FEATURE_CMD_BT_ENABLE              3
#define EH_CP_FEATURE_CMD_BT_DISABLE             4
#define EH_CP_FEATURE_CMD_INIT                   5
#define EH_CP_FEATURE_CMD_DEINIT                 6
#define EH_CP_FEATURE_CMD_ENABLE                 7
#define EH_CP_FEATURE_CMD_DISABLE                8
#define EH_CP_FEATURE_CMD_QUERY                  9
#define EH_CP_FEATURE_OPT_BT_DEINIT_RELEASE_MEM  1
#define EH_CP_FEATURE_OPT_QUERY_CONFIGURED       2
#define EH_CP_FEATURE_OPT_QUERY_INITED           3
#define EH_CP_FEATURE_OPT_QUERY_ENABLED          4
#define EH_CP_FEATURE_OPT_QUERY_READY            5
int eh_cp_feature_control(uint32_t feature, uint32_t command, uint32_t option);

#if EH_CP_FEAT_CP_EXT_COEX_READY
#define EH_CP_EXT_COEX_SET_GPIO_PIN              0
#define EH_CP_EXT_COEX_DISABLE                   1
#define EH_CP_EXT_COEX_SET_WORK_MODE             2
#define EH_CP_EXT_COEX_SET_GRANT_DELAY           3
#define EH_CP_EXT_COEX_SET_VALIDATE_HIGH         4
typedef struct {
	uint32_t cmd;
	uint32_t wire_type;
	int32_t request_pin, priority_pin, grant_pin, tx_line_pin;
	uint32_t work_mode;
	uint32_t grant_delay_us;
	bool validate_high;
} eh_cp_ext_coex_req_t;
int eh_cp_ext_coex(const eh_cp_ext_coex_req_t *r);
#endif

#if EH_CP_FEAT_DEBUG_MEM_MONITOR_READY
#define EH_CP_MEM_MONITOR_NO_CHANGE              0
#define EH_CP_MEM_MONITOR_DISABLE                1
#define EH_CP_MEM_MONITOR_ENABLE                 2
typedef struct {
	uint32_t config;
	bool report_always;
	uint32_t interval_sec;
	bool have_thresholds; /* internal and external both sent */
	uint32_t int_dma, int_8bit, ext_dma, ext_8bit;
} eh_cp_mem_monitor_req_t;
typedef struct {
	bool report_always;
	uint32_t interval_sec;
	uint32_t total_free;
	uint32_t int_dma_free, int_dma_largest, int_8bit_free, int_8bit_largest;
	uint32_t ext_dma_free, ext_dma_largest, ext_8bit_free, ext_8bit_largest;
} eh_cp_mem_monitor_stats_t;
/* 0 and *st filled on success, else the error for 'resp'. */
int eh_cp_mem_monitor(const eh_cp_mem_monitor_req_t *r, eh_cp_mem_monitor_stats_t *st);
#endif

#if EH_CP_FEAT_RF_CERT_READY
typedef struct {
	uint32_t correct, total, flag;
	int32_t rssi;
} eh_cp_rf_rx_result_t;
int eh_cp_rf_get_rx_result(eh_cp_rf_rx_result_t *r);
int eh_cp_rf_cmd_stop(uint32_t value);
#if EH_CP_FEAT_RF_CERT_WIFI
int eh_cp_rf_wifi_tx(uint32_t chan, uint32_t rate, int32_t backoff, uint32_t length_byte,
                     uint32_t packet_delay, uint32_t packet_num);
int eh_cp_rf_wifi_rx(uint32_t chan, uint32_t rate);
int eh_cp_rf_wifi_tx_tone(uint32_t start, uint32_t chan, uint32_t backoff);
int eh_cp_rf_tx_contin_en(bool en);
int eh_cp_rf_cbw40m_en(bool en);
#if EH_CP_FEAT_RF_CERT_HE
int eh_cp_rf_wifi_11ax_tx_set(uint32_t he_format, uint32_t pe, uint32_t giltf_num, uint32_t ru_index);
#endif
#endif
#if EH_CP_FEAT_RF_CERT_BLE
int eh_cp_rf_ble_tx(uint32_t txpwr, uint32_t chan, uint32_t len, uint32_t data_type,
                    uint32_t syncw, uint32_t rate, uint32_t tx_num);
int eh_cp_rf_ble_rx(uint32_t chan, uint32_t syncw, uint32_t rate);
int eh_cp_rf_bt_tx_tone(uint32_t start, uint32_t chan, uint32_t power);
#endif
#endif

#if EH_CP_FEAT_PHY_ANT_READY
#define EH_CP_PHY_ANT_GPIO_SLOTS 4
typedef struct {
	size_t n;
	struct { uint32_t select, num; } slot[EH_CP_PHY_ANT_GPIO_SLOTS + 1];
} eh_cp_ant_gpio_req_t;
/* n may exceed EH_CP_PHY_ANT_GPIO_SLOTS by one so that an oversize list is
 * rejected, as before. */
int eh_cp_phy_ant_set_gpio(const eh_cp_ant_gpio_req_t *r);
#endif

#if EH_CP_FEAT_BT_READY && EH_CP_FEAT_BT_TX_POWER_READY
int eh_cp_bt_set_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t level);
/* Returns resp; *level is EH_PWR_LVL_INVALID unless the read succeeded. */
int eh_cp_bt_get_tx_power(bool enhanced, uint32_t type, uint32_t handle, uint32_t *level);
#endif

#if EH_CP_FEAT_NW_SPLIT_READY
/* Context EH_CTX_NW_SPLIT_IP_OWNER: in is the request struct, out receives
 * the reply struct (out_size bytes available). */
int eh_cp_ctx_nw_split_ip_owner(const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_size, size_t *out_len);
#endif

#ifdef __cplusplus
}
#endif

#endif
