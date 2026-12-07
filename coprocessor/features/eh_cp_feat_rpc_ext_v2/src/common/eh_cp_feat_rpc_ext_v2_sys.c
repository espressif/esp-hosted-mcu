/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_image_format.h"
#include "eh_cp_master_config.h"
#include "eh_cp_linker_tags.h"
#include "eh_cp_feat_rpc_ext_v2_sys.h"
#if EH_CP_FEAT_SYSTEM_READY
#include "eh_cp_feat_system.h"
#endif
#if EH_CP_FEAT_BT_READY
#include "eh_cp_feat_bt_core.h"
#endif
#if EH_CP_FEAT_OPENTHREAD_READY
#include "eh_cp_feat_openthread.h"
#endif
#if EH_CP_FEAT_RF_CERT_READY
#include "eh_cp_feat_rf_cert.h"
#endif

static const char *TAG = "ehcp_sys";

#define MIN_HEARTBEAT_INTERVAL      (1)
#define MAX_HEARTBEAT_INTERVAL      (7*24*60*60)
/* Long enough for the activate response to reach the host before the reboot,
 * which is one RPC round trip.  It is also the floor under every host's
 * post-activate wait: the host must outlast this plus the coprocessor's boot,
 * or it resets the coprocessor inside the pending-verify window and
 * BOOTLOADER_APP_ROLLBACK reverts the update. */
#define OTA_ACTIVATE_RESTART_TIMEOUT 500

EH_CP_BSS_STORE static esp_ota_handle_t s_handle = 0;
EH_CP_BSS_STORE static const esp_partition_t *s_update_partition = NULL;

typedef enum {
	OTA_NOT_STARTED = 0,
	OTA_IN_PROGRESS,
	OTA_COMPLETED,
	OTA_FAILED,
	OTA_ACTIVATED
} ota_status_t;

static ota_status_t s_ota_status = OTA_NOT_STARTED;
static bool s_first_ota_write = false;

#if EH_CP_OTA_CHECK_IMAGE_VALIDITY
#define OTA_IMAGE_HEADER_SIZE (sizeof(esp_image_header_t) + \
    sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t))
#endif

static void ota_timer_cb(TimerHandle_t xTimer)
{
	xTimerDelete(xTimer, 0);
#if EH_CP_FEAT_WIFI_READY
	esp_unregister_shutdown_handler((shutdown_handler_t)esp_wifi_stop);
#endif
	esp_restart();
}

int eh_cp_ota_begin(void)
{
	esp_err_t ret;

	ESP_LOGI(TAG, "OTA update started");
	s_update_partition = esp_ota_get_next_update_partition(NULL);
	if (s_update_partition == NULL) {
		ESP_LOGE(TAG, "Failed to get next update partition");
		return -1;
	}
	ESP_LOGI(TAG, "Prepare partition for OTA");
	ret = esp_ota_begin(s_update_partition, OTA_WITH_SEQUENTIAL_WRITES, &s_handle);
	if (ret) {
		ESP_LOGE(TAG, "OTA begin failed[%d]", ret);
		s_ota_status = OTA_FAILED;
		return ret;
	}
	s_ota_status = OTA_IN_PROGRESS;
	s_first_ota_write = true;
	return 0;
}

int eh_cp_ota_write(const uint8_t *data, size_t len)
{
	esp_err_t ret;

	if (s_first_ota_write) {
		ESP_LOGI(TAG, "Flashing image");
		s_first_ota_write = false;
#if EH_CP_OTA_CHECK_IMAGE_VALIDITY
		if (len < OTA_IMAGE_HEADER_SIZE) {
			ESP_LOGE(TAG, "First OTA write is too small to contain app header");
			return ESP_ERR_INVALID_SIZE;
		}
		const esp_image_header_t *img_hdr = (const esp_image_header_t *)data;
		const esp_app_desc_t *app_desc = (const esp_app_desc_t *)(data +
				sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t));
		ret = esp_ota_check_image_validity(s_update_partition->type, img_hdr, app_desc);
		if (ret != ESP_OK) {
			ESP_LOGE(TAG, "OTA image validity check failed: %s", esp_err_to_name(ret));
			return ret;
		}
#else
		ESP_LOGW(TAG, "esp_ota_check_image_validity not available; skipping validation");
#endif
	}
	ret = esp_ota_write(s_handle, data, len);
	if (ret != ESP_OK) {
		ESP_LOGE(TAG, "OTA write failed with return code 0x%x", ret);
	}
	return ret;
}

int eh_cp_ota_end(void)
{
	esp_err_t ret = esp_ota_end(s_handle);

	if (ret != ESP_OK) {
		if (ret == ESP_ERR_OTA_VALIDATE_FAILED) {
			ESP_LOGE(TAG, "Image validation failed, image is corrupted");
		} else {
			ESP_LOGE(TAG, "OTA update failed in end (%s)!", esp_err_to_name(ret));
		}
		s_ota_status = OTA_FAILED;
		return ret;
	}
	ESP_LOGI(TAG, "**** OTA updated successful, ready for activation ****");
	s_ota_status = OTA_COMPLETED;
	return 0;
}

int eh_cp_ota_activate(void)
{
	TimerHandle_t timer;
	esp_err_t ret;

	if (s_ota_status != OTA_COMPLETED) {
		ESP_LOGW(TAG, "OTA not completed (state %d)", (int)s_ota_status);
		return ESP_FAIL;
	}
	ret = esp_ota_set_boot_partition(s_update_partition);
	if (ret != ESP_OK) {
		ESP_LOGE(TAG, "esp_ota_set_boot_partition failed (%s)!", esp_err_to_name(ret));
		return ret;
	}
	s_ota_status = OTA_ACTIVATED;
	timer = xTimerCreate("OTAActivateTimer", OTA_ACTIVATE_RESTART_TIMEOUT, pdFALSE, 0, ota_timer_cb);
	if (timer == NULL) {
		ESP_LOGE(TAG, "Failed to create timer to restart system");
		return -1;
	}
	if (xTimerStart(timer, 0) != pdPASS) {
		ESP_LOGE(TAG, "Failed to start timer to restart system");
		return -2;
	}
	ESP_LOGW(TAG, "OTA activated; rebooting in %d ms", (int)OTA_ACTIVATE_RESTART_TIMEOUT);
	return 0;
}

int eh_cp_heartbeat_configure(bool enable, int32_t duration)
{
#if !EH_CP_FEAT_SYSTEM_READY
	ESP_LOGW(TAG, "System extension disabled; heartbeat not available");
	return ESP_ERR_INVALID_STATE;
#else
	if (!enable) {
		ESP_LOGI(TAG, "Stop Heartbeat");
		eh_cp_feat_system_heartbeat_stop();
		return 0;
	}
	if (duration < MIN_HEARTBEAT_INTERVAL || duration > MAX_HEARTBEAT_INTERVAL) {
		return ESP_ERR_INVALID_ARG;
	}
	eh_cp_feat_system_heartbeat_stop();
	return eh_cp_feat_system_heartbeat_start(duration);
#endif
}

#if EH_CP_FEAT_BT_READY
static int feature_bt(uint32_t command, uint32_t option)
{
	switch (command) {
	case EH_CP_FEATURE_CMD_BT_INIT:
		return eh_cp_bt_init();
	case EH_CP_FEATURE_CMD_BT_DEINIT:
		return eh_cp_bt_deinit(option == EH_CP_FEATURE_OPT_BT_DEINIT_RELEASE_MEM);
	case EH_CP_FEATURE_CMD_BT_ENABLE:
		return eh_cp_bt_enable();
	case EH_CP_FEATURE_CMD_BT_DISABLE:
		return eh_cp_bt_disable();
	default:
		ESP_LOGE(TAG, "error: invalid Bluetooth Feature Control");
		return ESP_ERR_INVALID_ARG;
	}
}
#endif

#if EH_CP_FEAT_OPENTHREAD_READY
static int feature_openthread(uint32_t command, uint32_t option)
{
	eh_cp_feat_openthread_state_t state;

	switch (command) {
	case EH_CP_FEATURE_CMD_INIT:
		return eh_cp_feat_openthread_rcp_init();
	case EH_CP_FEATURE_CMD_DEINIT:
		return eh_cp_feat_openthread_rcp_deinit();
	case EH_CP_FEATURE_CMD_ENABLE:
		return eh_cp_feat_openthread_rcp_start();
	case EH_CP_FEATURE_CMD_DISABLE:
		return eh_cp_feat_openthread_rcp_stop();
	case EH_CP_FEATURE_CMD_QUERY:
		state = eh_cp_feat_openthread_get_state();
		switch (option) {
		case EH_CP_FEATURE_OPT_QUERY_CONFIGURED:
			return ESP_OK;
		case EH_CP_FEATURE_OPT_QUERY_INITED:
			return eh_cp_feat_openthread_state_check(state, EH_CP_FEAT_OPENTHREAD_STATE_INITED);
		case EH_CP_FEATURE_OPT_QUERY_ENABLED:
			return eh_cp_feat_openthread_state_check(state, EH_CP_FEAT_OPENTHREAD_STATE_ENABLED);
		case EH_CP_FEATURE_OPT_QUERY_READY:
			return eh_cp_feat_openthread_state_check(state, EH_CP_FEAT_OPENTHREAD_STATE_READY);
		default:
			ESP_LOGE(TAG, "error: invalid Feature Query Option");
			return 0;
		}
	default:
		ESP_LOGE(TAG, "error: invalid OpenThread Feature Control");
		return ESP_ERR_INVALID_ARG;
	}
}
#endif

#if EH_CP_FEAT_RF_CERT_READY
static int feature_rf_cert(uint32_t command, uint32_t option)
{
	switch (command) {
	case EH_CP_FEATURE_CMD_INIT:
		return eh_cp_feat_rf_cert_init();
	case EH_CP_FEATURE_CMD_DEINIT:
		return eh_cp_feat_rf_cert_deinit();
	case EH_CP_FEATURE_CMD_QUERY:
		switch (option) {
		case EH_CP_FEATURE_OPT_QUERY_CONFIGURED:
			return ESP_OK;
		case EH_CP_FEATURE_OPT_QUERY_INITED:
		case EH_CP_FEATURE_OPT_QUERY_READY:
			return eh_cp_feat_rf_cert_is_inited() ? ESP_OK : ESP_ERR_INVALID_STATE;
		default:
			/* Enable/Disable have no meaning: cert mode cannot be left
			 * without a restart, so there is no enabled/disabled state. */
			ESP_LOGE(TAG, "error: invalid RF cert Query Option");
			return ESP_ERR_INVALID_ARG;
		}
	default:
		ESP_LOGE(TAG, "error: invalid RF cert Feature Control");
		return ESP_ERR_INVALID_ARG;
	}
}
#endif

int eh_cp_feature_control(uint32_t feature, uint32_t command, uint32_t option)
{
	switch (feature) {
	case EH_CP_FEATURE_BLUETOOTH:
#if EH_CP_FEAT_BT_READY
		return feature_bt(command, option);
#else
		ESP_LOGE(TAG, "Bluetooth is not enabled");
		return -1;
#endif
	case EH_CP_FEATURE_OPENTHREAD_RCP:
#if EH_CP_FEAT_OPENTHREAD_READY
		return feature_openthread(command, option);
#else
		ESP_LOGE(TAG, "Openthread is not enabled");
		return -1;
#endif
	case EH_CP_FEATURE_RF_CERT:
#if EH_CP_FEAT_RF_CERT_READY
		return feature_rf_cert(command, option);
#else
		ESP_LOGE(TAG, "RF cert test is not enabled");
		return -1;
#endif
	default:
		ESP_LOGE(TAG, "error: invalid Feature Control");
		return ESP_ERR_INVALID_ARG;
	}
}
