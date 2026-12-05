/*
 * SPDX-FileCopyrightText: 2021-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#if !CONFIG_SPIRAM && (CONFIG_IDF_TARGET_ESP32C5 || CONFIG_IDF_TARGET_ESP32C61 || CONFIG_IDF_TARGET_ESP32S3)
#include "esp_efuse.h"
#include "esp_efuse_table.h"
#define PSRAM_EFUSE_CHECK 1
#else
#define PSRAM_EFUSE_CHECK 0
#endif

/* ESP-Hosted coprocessor support */
#include "eh_cp.h"

/* In network split the CP or host (both) can configure the STA */
#include "esp_hosted_examples_common.h"

#include "host_ps_integration.h"
#include "eh_cp_feat_host_ps.h"

static const char *TAG = "nwspl_h_deep_sl_cp_light_sl";

#if PSRAM_EFUSE_CHECK
/* In light sleep, the CS pin of unused in-package PSRAM floats and leaks current */
static void check_psram_config(void)
{
	uint8_t psram_cap = 0;
	esp_efuse_read_field_blob(ESP_EFUSE_PSRAM_CAP, &psram_cap,
							  esp_efuse_get_field_size(ESP_EFUSE_PSRAM_CAP));
	if (psram_cap) {
		ESP_LOGW(TAG, "Chip has PSRAM. Set EH_EXAMPLE_CP_HAS_PSRAM, else light sleep current is higher");
	}
}
#endif

void app_main(void)
{
	/* Boot sequence: CP Boot → Wake Host → NVS / Transport Init → Host Communication
     * Wake the host first to avoid a boot deadlock if the CP restarts OR silent crashes */
    eh_cp_feat_host_ps_cp__boot_wake_host_early();

    ESP_LOGI(TAG, "ESP-Hosted network_split host-deep-sleep - CP-light-sleep starting...");

#if PSRAM_EFUSE_CHECK
    check_psram_config();
#endif

    /* Initialize NVS */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(eh_cp_init());

    /* Brings up the STA (init+start); connects only if the core nw_split auto-connect-on-STA_START is enabled — else the host owns the connect. */
    ESP_ERROR_CHECK(eh_example_sta_start(CONFIG_EH_EXAMPLE_WIFI_SSID, CONFIG_EH_EXAMPLE_WIFI_PASSWORD));

    /* Wire host-deep-sleep ↔ CP-light-sleep integration */
    ESP_ERROR_CHECK(host_ps_integration_init());
}
