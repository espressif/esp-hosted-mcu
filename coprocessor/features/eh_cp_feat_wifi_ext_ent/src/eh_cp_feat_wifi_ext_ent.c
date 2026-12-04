/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#include "eh_cp_core.h"
#include "eh_common_caps.h"
#include "esp_log.h"
#include "esp_eap_client.h"

#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

static const char *TAG = "ehcp_wifi_ent";

#if EH_CP_FEAT_WIFI_EXT_ENT_READY

/* Certificate state — owned by this extension, accessed by RPC handlers */
unsigned char *g_ca_cert = NULL;
int g_ca_cert_len = 0;
unsigned char *g_client_cert = NULL;
int g_client_cert_len = 0;
unsigned char *g_private_key = NULL;
int g_private_key_len = 0;
unsigned char *g_private_key_password = NULL;
int g_private_key_passwd_len = 0;

#define CLEAR_CERT(ptr, len) \
    do { \
        if (ptr) { \
            memset(ptr, 0, len); \
            free(ptr); \
            ptr = NULL; \
        } \
        len = 0; \
    } while (0)

void eh_cp_feat_wifi_ext_ent_free_ca_cert(void)
{
    CLEAR_CERT(g_ca_cert, g_ca_cert_len);
}

static void free_client_certs(void);

void eh_cp_feat_wifi_ext_ent_free_all_certs(void)
{
    CLEAR_CERT(g_ca_cert, g_ca_cert_len);
    free_client_certs();
}

static void free_client_certs(void)
{
    CLEAR_CERT(g_client_cert, g_client_cert_len);
    CLEAR_CERT(g_private_key, g_private_key_len);
    CLEAR_CERT(g_private_key_password, g_private_key_passwd_len);
}

/* NULL for len 0, else a copy of data; *ok is false if the copy failed. */
static unsigned char *dup_buf(const uint8_t *data, int len, bool *ok)
{
    unsigned char *p = NULL;

    if (len > 0) {
        p = malloc(len);
        if (!p) {
            *ok = false;
            return NULL;
        }
        memcpy(p, data, len);
    }
    return p;
}

esp_err_t eh_cp_feat_wifi_ext_ent_set_ca_cert(const uint8_t *data, int len, int *sup_ret)
{
    bool ok = true;
    unsigned char *p = dup_buf(data, len, &ok);
    int p_len = len;

    if (!ok) {
        return ESP_ERR_NO_MEM;
    }
    *sup_ret = esp_eap_client_set_ca_cert(p, len);
    if (*sup_ret) {
        CLEAR_CERT(p, p_len);
        return ESP_OK;
    }
    CLEAR_CERT(g_ca_cert, g_ca_cert_len);
    g_ca_cert = p;
    g_ca_cert_len = len;
    return ESP_OK;
}

esp_err_t eh_cp_feat_wifi_ext_ent_set_cert_and_key(const uint8_t *cert, int cert_len,
                                                   const uint8_t *key, int key_len,
                                                   const uint8_t *pw, int pw_len,
                                                   int *sup_ret)
{
    bool ok = true;
    unsigned char *c = dup_buf(cert, cert_len, &ok);
    unsigned char *k = dup_buf(key, key_len, &ok);
    unsigned char *w = dup_buf(pw, pw_len, &ok);
    int c_len = cert_len, k_len = key_len, w_len = pw_len;

    if (ok) {
        *sup_ret = esp_eap_client_set_certificate_and_key(c, cert_len, k, key_len, w, pw_len);
    }
    if (!ok || *sup_ret) {
        CLEAR_CERT(c, c_len);
        CLEAR_CERT(k, k_len);
        CLEAR_CERT(w, w_len);
        return ok ? ESP_OK : ESP_ERR_NO_MEM;
    }
    free_client_certs();
    g_client_cert = c;
    g_client_cert_len = cert_len;
    g_private_key = k;
    g_private_key_len = key_len;
    g_private_key_password = w;
    g_private_key_passwd_len = pw_len;
    return ESP_OK;
}

void eh_cp_feat_wifi_ext_ent_clear_ca_cert(void)
{
    esp_eap_client_clear_ca_cert();
    CLEAR_CERT(g_ca_cert, g_ca_cert_len);
}

void eh_cp_feat_wifi_ext_ent_clear_cert_and_key(void)
{
    esp_eap_client_clear_certificate_and_key();
    free_client_certs();
}

#endif /* EH_CP_FEAT_WIFI_EXT_ENT_READY */

esp_err_t eh_cp_feat_wifi_ext_ent_init(void)
{
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
    eh_cp_add_feat_cap_bits_idx(EH_FEAT_IDX_WIFI, 0x2u /* WIFI_ENTERPRISE */);
    ESP_LOGI(TAG, "WiFi Enterprise extension init ok");
    return ESP_OK;
#else
    ESP_LOGW(TAG, "WiFi Enterprise init skipped (not enabled)");
    return ESP_OK;
#endif
}

esp_err_t eh_cp_feat_wifi_ext_ent_deinit(void)
{
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
    eh_cp_feat_wifi_ext_ent_free_all_certs();
    eh_cp_clear_feat_cap_bits_idx(EH_FEAT_IDX_WIFI, 0x2u /* WIFI_ENTERPRISE */);
    ESP_LOGI(TAG, "WiFi Enterprise extension deinit ok");
    return ESP_OK;
#else
    ESP_LOGW(TAG, "WiFi Enterprise deinit skipped (not enabled)");
    return ESP_OK;
#endif
}

/* No EH_CP_FEAT_REGISTER — lifecycle managed by parent WiFi feature */
