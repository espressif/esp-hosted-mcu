/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Generic eh_host_* console exerciser: one thin command per API, one uniform
 * result line. New coverage = a new table row + a pytest data file. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_console.h"
#include "esp_err.h"
#include "esp_system.h"
#include "esp_wifi_types.h"

#include "eh_api_cmd.h"
#include "eh_host_sys.h"
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI)
#include "eh_host_wifi.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_GPIO_EXP)
#include "eh_host_cp_gpio.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_CP_EXT_COEX)
#include "eh_host_cp_ext_coex.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_PHY_ANT)
#include "eh_host_phy_ant.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_MEM_MONITOR)
#include "eh_host_mem_monitor.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ITWT_READY)
#include "eh_host_feat_wifi_ext_itwt.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ENT_READY)
#include "eh_host_wifi_ent.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_DPP_READY)
#include "eh_host_wifi_dpp.h"
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_BT_TX_POWER_READY)
#include "eh_host_bt.h"
#if !defined(CONFIG_BT_CONTROLLER_ENABLED)
#include "esp_bt.h"   /* hosted compat: IDF API, CP chip's level values */
#define EH_API_BT_IDF_COMPAT 1
#endif
#endif

/* The contract: exactly one newline-terminated line per command. */
static void eh_out(const char *cmd, int rc, const char *fields)
{
    if (fields && fields[0]) {
        printf("EH rc=%d cmd=%s %s\n", rc, cmd, fields);
    } else {
        printf("EH rc=%d cmd=%s\n", rc, cmd);
    }
    fflush(stdout);
}

/* Setter shorthand: OK, or err=<name>. */
static void eh_out_rc(const char *cmd, esp_err_t e)
{
    if (e == ESP_OK) {
        eh_out(cmd, (int)e, "");
    } else {
        char f[40];
        snprintf(f, sizeof(f), "err=%s", esp_err_to_name(e));
        eh_out(cmd, (int)e, f);
    }
}

static int parse_iface(const char *s, wifi_interface_t *out)
{
    if (!strcmp(s, "sta") || !strcmp(s, "0")) { *out = WIFI_IF_STA; return 0; }
    if (!strcmp(s, "ap")  || !strcmp(s, "1")) { *out = WIFI_IF_AP;  return 0; }
    return -1;
}

static int parse_mac(const char *s, uint8_t mac[6])
{
    /* newlib-nano scanf has no hh: it stops at the second h and converts nothing. */
    unsigned int b[6] = {0};
    if (sscanf(s, "%2x:%2x:%2x:%2x:%2x:%2x",
               &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) return -1;
    for (int i = 0; i < 6; i++) mac[i] = (uint8_t)b[i];
    return 0;
}

/* ── system ─────────────────────────────────────────────────────────── */

static int cmd_sys_fw_version(int argc, char **argv)
{
    eh_host_coprocessor_fwver_t fw;
    memset(&fw, 0, sizeof(fw));
    esp_err_t e = eh_host_sys_get_cp_fw_version(&fw);
    if (e == ESP_OK) {
        char f[48];
        snprintf(f, sizeof(f), "ver=%u.%u.%u",
                 (unsigned int)fw.major1, (unsigned int)fw.minor1, (unsigned int)fw.patch1);
        eh_out("sys_fw_version", (int)e, f);
    } else {
        eh_out_rc("sys_fw_version", e);
    }
    return 0;
}

static int cmd_sys_get_mac(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("sys_get_mac", -1, "err=USAGE"); return 0; }
    uint8_t mac[6] = {0};
    esp_err_t e = eh_host_sys_get_mac(ifx, mac);
    if (e == ESP_OK) {
        char f[40];
        snprintf(f, sizeof(f), "mac=%02x:%02x:%02x:%02x:%02x:%02x",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        eh_out("sys_get_mac", (int)e, f);
    } else {
        eh_out_rc("sys_get_mac", e);
    }
    return 0;
}

static int cmd_sys_set_mac(int argc, char **argv)
{
    wifi_interface_t ifx;
    uint8_t mac[6];
    if (argc < 3 || parse_iface(argv[1], &ifx) || parse_mac(argv[2], mac)) {
        eh_out("sys_set_mac", -1, "err=USAGE");
        return 0;
    }
    eh_out_rc("sys_set_mac", eh_host_sys_set_mac(ifx, mac));
    return 0;
}

/* sys_iface_mac get <esp_mac_type> | sys_iface_mac set <esp_mac_type> <mac>
 * The CP keeps a set MAC in RAM (esp_iface_mac_addr_set); nothing goes to eFuse. */
static int cmd_sys_iface_mac(int argc, char **argv)
{
    uint8_t mac[6] = { 0 };
    bool set = argc > 1 && !strcmp(argv[1], "set");
    if (argc < 3 || (set && (argc < 4 || parse_mac(argv[3], mac)))) {
        eh_out("sys_iface_mac", -1, "err=USAGE");
        return 0;
    }
    esp_mac_type_t type = (esp_mac_type_t)atoi(argv[2]);
    esp_err_t e = set ? eh_host_iface_mac_addr_set(mac, sizeof(mac), type)
                      : eh_host_iface_mac_addr_get(mac, sizeof(mac), type);
    if (e != ESP_OK) { eh_out_rc("sys_iface_mac", e); return 0; }
    char f[32];
    snprintf(f, sizeof(f), "mac=%02x:%02x:%02x:%02x:%02x:%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    eh_out("sys_iface_mac", 0, f);
    return 0;
}

static int cmd_sys_app_desc(int argc, char **argv)
{
    esp_hosted_app_desc_t d;
    memset(&d, 0, sizeof(d));
    esp_err_t e = eh_host_sys_get_cp_app_desc(&d);
    if (e == ESP_OK) {
        char sha[2 * sizeof(d.app_elf_sha256) + 1];
        for (size_t i = 0; i < sizeof(d.app_elf_sha256); i++) {
            snprintf(&sha[2 * i], 3, "%02x", d.app_elf_sha256[i]);
        }
        /* The build date has spaces ("Nov 19 2026"); keep each field one token. */
        for (char *p = d.date; *p; p++) {
            if (*p == ' ') *p = '_';
        }
        char f[320];
        snprintf(f, sizeof(f),
                 "proj=%s ver=%s idf=%s sha=%s magic=%08lx sv=%lu"
                 " time=%s date=%s efuse=%u-%u mmu=%u",
                 d.project_name, d.version, d.idf_ver, sha,
                 (unsigned long)d.magic_word, (unsigned long)d.secure_version,
                 d.time, d.date, (unsigned int)d.min_efuse_blk_rev_full,
                 (unsigned int)d.max_efuse_blk_rev_full, (unsigned int)d.mmu_page_size);
        eh_out("sys_app_desc", (int)e, f);
    } else {
        eh_out_rc("sys_app_desc", e);
    }
    return 0;
}

/* ── wifi lifecycle ─────────────────────────────────────────────────── */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI)
static int cmd_wifi_init(int argc, char **argv)   { eh_out_rc("wifi_init",   eh_host_wifi_init(NULL)); return 0; }
static int cmd_wifi_deinit(int argc, char **argv) { eh_out_rc("wifi_deinit", eh_host_wifi_deinit());   return 0; }
static int cmd_wifi_start(int argc, char **argv)  { eh_out_rc("wifi_start",  eh_host_wifi_start());     return 0; }
static int cmd_wifi_stop(int argc, char **argv)   { eh_out_rc("wifi_stop",   eh_host_wifi_stop());      return 0; }

/* ── wifi scalar set/get ────────────────────────────────────────────── */

static int cmd_wifi_set_mode(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_mode", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_mode", eh_host_wifi_set_mode((wifi_mode_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_get_mode(int argc, char **argv)
{
    wifi_mode_t m = WIFI_MODE_NULL;
    esp_err_t e = eh_host_wifi_get_mode(&m);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "mode=%d", (int)m); eh_out("wifi_get_mode", (int)e, f); }
    else eh_out_rc("wifi_get_mode", e);
    return 0;
}

static int cmd_wifi_set_ps(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_ps", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_ps", eh_host_wifi_set_ps((wifi_ps_type_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_get_ps(int argc, char **argv)
{
    wifi_ps_type_t t = WIFI_PS_NONE;
    esp_err_t e = eh_host_wifi_get_ps(&t);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "ps=%d", (int)t); eh_out("wifi_get_ps", (int)e, f); }
    else eh_out_rc("wifi_get_ps", e);
    return 0;
}

static int cmd_wifi_set_max_tx_power(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_max_tx_power", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_max_tx_power", eh_host_wifi_set_max_tx_power((int8_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_get_max_tx_power(int argc, char **argv)
{
    int8_t p = 0;
    esp_err_t e = eh_host_wifi_get_max_tx_power(&p);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "power=%d", (int)p); eh_out("wifi_get_max_tx_power", (int)e, f); }
    else eh_out_rc("wifi_get_max_tx_power", e);
    return 0;
}

static int cmd_wifi_set_country(int argc, char **argv)
{
    if (argc < 3) { eh_out("wifi_set_country", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_country", eh_host_wifi_set_country_code(argv[1], atoi(argv[2]) != 0));
    return 0;
}

static int cmd_wifi_get_country(int argc, char **argv)
{
    char cc[8] = {0};
    esp_err_t e = eh_host_wifi_get_country_code(cc);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "cc=%s", cc); eh_out("wifi_get_country", (int)e, f); }
    else eh_out_rc("wifi_get_country", e);
    return 0;
}

static int cmd_wifi_set_channel(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_channel", -1, "err=USAGE"); return 0; }
    wifi_second_chan_t sec = (argc >= 3) ? (wifi_second_chan_t)atoi(argv[2]) : WIFI_SECOND_CHAN_NONE;
    eh_out_rc("wifi_set_channel", eh_host_wifi_set_channel((uint8_t)atoi(argv[1]), sec));
    return 0;
}

static int cmd_wifi_get_channel(int argc, char **argv)
{
    uint8_t pri = 0;
    wifi_second_chan_t sec = WIFI_SECOND_CHAN_NONE;
    esp_err_t e = eh_host_wifi_get_channel(&pri, &sec);
    if (e == ESP_OK) { char f[32]; snprintf(f, sizeof(f), "chan=%u sec=%d", (unsigned int)pri, (int)sec); eh_out("wifi_get_channel", (int)e, f); }
    else eh_out_rc("wifi_get_channel", e);
    return 0;
}

static int cmd_wifi_set_protocol(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 3 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_protocol", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_protocol", eh_host_wifi_set_protocol(ifx, (uint8_t)strtoul(argv[2], NULL, 0)));
    return 0;
}

static int cmd_wifi_get_protocol(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_protocol", -1, "err=USAGE"); return 0; }
    uint8_t b = 0;
    esp_err_t e = eh_host_wifi_get_protocol(ifx, &b);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "proto=0x%02x", b); eh_out("wifi_get_protocol", (int)e, f); }
    else eh_out_rc("wifi_get_protocol", e);
    return 0;
}

static int cmd_wifi_set_bandwidth(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 3 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_bandwidth", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_bandwidth", eh_host_wifi_set_bandwidth(ifx, (wifi_bandwidth_t)atoi(argv[2])));
    return 0;
}

static int cmd_wifi_get_bandwidth(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_bandwidth", -1, "err=USAGE"); return 0; }
    wifi_bandwidth_t bw = 0;
    esp_err_t e = eh_host_wifi_get_bandwidth(ifx, &bw);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "bw=%d", (int)bw); eh_out("wifi_get_bandwidth", (int)e, f); }
    else eh_out_rc("wifi_get_bandwidth", e);
    return 0;
}

static int cmd_wifi_set_inactive_time(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 3 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_inactive_time", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_inactive_time", eh_host_wifi_set_inactive_time(ifx, (uint16_t)atoi(argv[2])));
    return 0;
}

static int cmd_wifi_get_inactive_time(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_inactive_time", -1, "err=USAGE"); return 0; }
    uint16_t s = 0;
    esp_err_t e = eh_host_wifi_get_inactive_time(ifx, &s);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "sec=%u", (unsigned int)s); eh_out("wifi_get_inactive_time", (int)e, f); }
    else eh_out_rc("wifi_get_inactive_time", e);
    return 0;
}

static int cmd_wifi_disable_pmf_config(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_disable_pmf_config", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_disable_pmf_config", eh_host_wifi_disable_pmf_config(ifx));
    return 0;
}

static int cmd_wifi_set_band(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_band", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_band", eh_host_wifi_set_band((wifi_band_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_get_band(int argc, char **argv)
{
    wifi_band_t b = 0;
    esp_err_t e = eh_host_wifi_get_band(&b);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "band=%d", (int)b); eh_out("wifi_get_band", (int)e, f); }
    else eh_out_rc("wifi_get_band", e);
    return 0;
}

static int cmd_wifi_set_band_mode(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_band_mode", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_band_mode", eh_host_wifi_set_band_mode((wifi_band_mode_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_get_band_mode(int argc, char **argv)
{
    wifi_band_mode_t m = 0;
    esp_err_t e = eh_host_wifi_get_band_mode(&m);
    if (e == ESP_OK) { char f[28]; snprintf(f, sizeof(f), "band_mode=%d", (int)m); eh_out("wifi_get_band_mode", (int)e, f); }
    else eh_out_rc("wifi_get_band_mode", e);
    return 0;
}

/* ── wifi struct config (staged field-setters → set/get round-trip) ──── */
/* wifi_config_t is a union (sta OR ap), so stage ONE iface at a time:
 * wifi_cfg_reset → wifi_cfg_set <field> <val>… → wifi_set_config <iface>. */
static wifi_config_t s_cfg;

static int cmd_wifi_cfg_reset(int argc, char **argv)
{
    memset(&s_cfg, 0, sizeof(s_cfg));
    eh_out("wifi_cfg_reset", 0, "");
    return 0;
}

/* Full width: IDF reads these bounded, so no terminator is reserved. */
static uint8_t stage_str(uint8_t *dst, size_t cap, const char *v)
{
    size_t n = strnlen(v, cap);
    memset(dst, 0, cap);
    memcpy(dst, v, n);
    return (uint8_t)n;
}

static int cmd_wifi_cfg_set(int argc, char **argv)
{
    if (argc < 3) { eh_out("wifi_cfg_set", -1, "err=USAGE"); return 0; }
    const char *k = argv[1], *v = argv[2];
    if      (!strcmp(k, "sta_ssid"))     stage_str(s_cfg.sta.ssid, sizeof(s_cfg.sta.ssid), v);
    else if (!strcmp(k, "sta_password")) stage_str(s_cfg.sta.password, sizeof(s_cfg.sta.password), v);
    else if (!strcmp(k, "sta_channel"))  s_cfg.sta.channel = (uint8_t)atoi(v);
    else if (!strcmp(k, "sta_scan_all")) s_cfg.sta.scan_method = atoi(v) ? WIFI_ALL_CHANNEL_SCAN : WIFI_FAST_SCAN;
    else if (!strcmp(k, "ap_ssid")) {
        /* ssid_len too: a full-width SSID has no room for a terminator. */
        s_cfg.ap.ssid_len = stage_str(s_cfg.ap.ssid, sizeof(s_cfg.ap.ssid), v);
    }
    else if (!strcmp(k, "ap_password"))  stage_str(s_cfg.ap.password, sizeof(s_cfg.ap.password), v);
    else if (!strcmp(k, "ap_channel"))   s_cfg.ap.channel = (uint8_t)atoi(v);
    else if (!strcmp(k, "ap_authmode"))  s_cfg.ap.authmode = (wifi_auth_mode_t)atoi(v);
    else if (!strcmp(k, "ap_max_conn"))  s_cfg.ap.max_connection = (uint8_t)atoi(v);
    else if (!strcmp(k, "ap_hidden"))    s_cfg.ap.ssid_hidden = (uint8_t)atoi(v);
    else if (!strcmp(k, "ap_beacon"))    s_cfg.ap.beacon_interval = (uint16_t)atoi(v);
    else if (!strcmp(k, "sta_bssid")) {
        if (parse_mac(v, s_cfg.sta.bssid)) { eh_out("wifi_cfg_set", -1, "err=MAC"); return 0; }
        s_cfg.sta.bssid_set = true;
    }
    else { eh_out("wifi_cfg_set", -1, "err=FIELD"); return 0; }
    eh_out("wifi_cfg_set", 0, "");
    return 0;
}

static int cmd_wifi_set_config(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_config", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_config", eh_host_wifi_set_config(ifx, &s_cfg));
    return 0;
}

static int cmd_wifi_get_config(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_config", -1, "err=USAGE"); return 0; }
    wifi_config_t out;
    memset(&out, 0, sizeof(out));
    esp_err_t e = eh_host_wifi_get_config(ifx, &out);
    if (e != ESP_OK) { eh_out_rc("wifi_get_config", e); return 0; }
    char f[96];
    if (ifx == WIFI_IF_STA) {
        snprintf(f, sizeof(f), "ssid=%.*s channel=%u pwlen=%u",
                 (int)strnlen((char *)out.sta.ssid, sizeof(out.sta.ssid)),
                 (char *)out.sta.ssid, (unsigned int)out.sta.channel,
                 (unsigned int)strnlen((char *)out.sta.password,
                                   sizeof(out.sta.password)));
    } else {
        snprintf(f, sizeof(f), "ssid=%.*s channel=%u authmode=%d max_conn=%u hidden=%u",
                 (int)strnlen((char *)out.ap.ssid, sizeof(out.ap.ssid)),
                 (char *)out.ap.ssid, (unsigned int)out.ap.channel, (int)out.ap.authmode,
                 (unsigned int)out.ap.max_connection, (unsigned int)out.ap.ssid_hidden);
    }
    eh_out("wifi_get_config", 0, f);
    return 0;
}

static int cmd_wifi_set_config_null(int argc, char **argv)
{
    /* negative: the host-side NULL guard must return INVALID_ARG regardless of CP */
    eh_out_rc("wifi_set_config_null", eh_host_wifi_set_config(WIFI_IF_STA, NULL));
    return 0;
}

/* ── wifi scan ──────────────────────────────────────────────────────── */

/* An SSID argument scans with a real wifi_scan_config_t. */
static int cmd_wifi_scan_start(int argc, char **argv)
{
    bool block = (argc >= 2) ? (atoi(argv[1]) != 0) : true;
    if (argc < 3) {
        eh_out_rc("wifi_scan_start", eh_host_wifi_scan_start(NULL, block));
        return 0;
    }
    wifi_scan_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ssid        = strcmp(argv[2], "-") ? (uint8_t *)argv[2] : NULL;
    cfg.channel     = (argc >= 4) ? (uint8_t)atoi(argv[3]) : 0;
    cfg.show_hidden = (argc >= 5) ? (atoi(argv[4]) != 0) : false;
    if (argc >= 6 && !strcmp(argv[5], "passive")) {
        cfg.scan_type = WIFI_SCAN_TYPE_PASSIVE;
        cfg.scan_time.passive = 360;
    } else {
        cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
        cfg.scan_time.active.min = 100;
        cfg.scan_time.active.max = 300;
    }
    eh_out_rc("wifi_scan_start", eh_host_wifi_scan_start(&cfg, block));
    return 0;
}

static int cmd_wifi_clear_fast_connect(int argc, char **argv)
{
    eh_out_rc("wifi_clear_fast_connect", eh_host_wifi_clear_fast_connect());
    return 0;
}

#if EH_HOST_GOT_EAP_OKC_SUPPORT
static int cmd_wifi_set_okc_support(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_okc_support", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_okc_support",
              eh_host_wifi_set_okc_support(atoi(argv[1]) != 0));
    return 0;
}
#endif

static int cmd_wifi_scan_stop(int argc, char **argv)
{
    eh_out_rc("wifi_scan_stop", eh_host_wifi_scan_stop());
    return 0;
}

static int cmd_wifi_clear_ap_list(int argc, char **argv)
{
    eh_out_rc("wifi_clear_ap_list", eh_host_wifi_clear_ap_list());
    return 0;
}

static int cmd_wifi_scan_get_ap_num(int argc, char **argv)
{
    uint16_t n = 0;
    esp_err_t e = eh_host_wifi_scan_get_ap_num(&n);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "num=%u", (unsigned int)n); eh_out("wifi_scan_get_ap_num", (int)e, f); }
    else eh_out_rc("wifi_scan_get_ap_num", e);
    return 0;
}

static int cmd_wifi_scan_dump(int argc, char **argv)
{
    uint16_t n = 0;
    esp_err_t e = eh_host_wifi_scan_get_ap_num(&n);
    if (e != ESP_OK) { eh_out_rc("wifi_scan_dump", e); return 0; }
    if (n > 32) n = 32;
    wifi_ap_record_t *recs = calloc(n ? n : 1, sizeof(wifi_ap_record_t));
    if (!recs) { eh_out("wifi_scan_dump", -1, "err=NOMEM"); return 0; }
    uint16_t got = n;
    e = eh_host_wifi_scan_get_ap_records(&got, recs);
    for (uint16_t i = 0; i < got && e == ESP_OK; i++)
        printf("EH scan ap ssid=\"%s\" rssi=%d ch=%u phy=%u%u%u%u%u%u%u\n",
               (char *)recs[i].ssid, (int)recs[i].rssi, (unsigned int)recs[i].primary,
               recs[i].phy_11b, recs[i].phy_11g, recs[i].phy_11n,
               recs[i].phy_11a, recs[i].phy_11ac, recs[i].phy_11ax,
               recs[i].phy_lr);
    char f[24]; snprintf(f, sizeof(f), "n=%u", (unsigned int)got);
    eh_out("wifi_scan_dump", (int)e, f);
    free(recs);
    return 0;
}

/* ── wifi station runtime (connect + post-connect queries) ──────────── */
/* Sequence: stage sta config (cfg_set) → wifi_set_config sta → wifi_connect;
 * the sta_get_* queries only return OK once WIFI_EVENT_STA_CONNECTED has landed,
 * so a driver polls them until rc=0. */

static int cmd_wifi_connect(int argc, char **argv)    { eh_out_rc("wifi_connect",    eh_host_wifi_connect());    return 0; }
static int cmd_wifi_disconnect(int argc, char **argv) { eh_out_rc("wifi_disconnect", eh_host_wifi_disconnect()); return 0; }
static int cmd_wifi_restore(int argc, char **argv)    { eh_out_rc("wifi_restore",    eh_host_wifi_restore());    return 0; }

#ifdef ESP_PLATFORM
/* The host reboots; by default its bring-up resets the CP too. */
static int cmd_host_restart(int argc, char **argv)
{
    eh_out("host_restart", 0, "");
    fflush(stdout);
    esp_restart();
    return 0;
}
#endif

static int cmd_wifi_set_storage(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_set_storage", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_set_storage", eh_host_wifi_set_storage((wifi_storage_t)atoi(argv[1])));
    return 0;
}

static int cmd_wifi_sta_get_rssi(int argc, char **argv)
{
    int rssi = 0;
    esp_err_t e = eh_host_wifi_sta_get_rssi(&rssi);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "rssi=%d", rssi); eh_out("wifi_sta_get_rssi", (int)e, f); }
    else eh_out_rc("wifi_sta_get_rssi", e);
    return 0;
}

/* AP-side queries — meaningful once STAs associate to the CP's SoftAP; the RPC
 * path + marshaling are exercised even with zero clients (num=0 / not-found). */
static int cmd_wifi_ap_get_sta_list(int argc, char **argv)
{
    wifi_sta_list_t sta = {0};
    esp_err_t e = eh_host_wifi_ap_get_sta_list(&sta);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "num=%d", sta.num); eh_out("wifi_ap_get_sta_list", (int)e, f); }
    else eh_out_rc("wifi_ap_get_sta_list", e);
    return 0;
}

static int cmd_wifi_ap_get_sta_aid(int argc, char **argv)
{
    uint8_t mac[6] = {0};
    if (argc < 2 || parse_mac(argv[1], mac) != 0) {
        eh_out("wifi_ap_get_sta_aid", -1, "err=USAGE");
        return 0;
    }
    uint16_t aid = 0;
    esp_err_t e = eh_host_wifi_ap_get_sta_aid(mac, &aid);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "aid=%u", (unsigned int)aid); eh_out("wifi_ap_get_sta_aid", (int)e, f); }
    else eh_out_rc("wifi_ap_get_sta_aid", e);
    return 0;
}

static int cmd_wifi_deauth_sta(int argc, char **argv)
{
    uint16_t aid = argc > 1 ? (uint16_t)atoi(argv[1]) : 0;
    eh_out_rc("wifi_deauth_sta", eh_host_wifi_deauth_sta(aid));
    return 0;
}

static int cmd_wifi_sta_get_aid(int argc, char **argv)
{
    uint16_t aid = 0;
    esp_err_t e = eh_host_wifi_sta_get_aid(&aid);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "aid=%u", (unsigned int)aid); eh_out("wifi_sta_get_aid", (int)e, f); }
    else eh_out_rc("wifi_sta_get_aid", e);
    return 0;
}

static int cmd_wifi_sta_get_ap_info(int argc, char **argv)
{
    wifi_ap_record_t ap;
    memset(&ap, 0, sizeof(ap));
    esp_err_t e = eh_host_wifi_sta_get_ap_info(&ap);
    if (e == ESP_OK) {
        char f[80];
        snprintf(f, sizeof(f), "ssid=%s rssi=%d chan=%u", (char *)ap.ssid, (int)ap.rssi, (unsigned int)ap.primary);
        eh_out("wifi_sta_get_ap_info", (int)e, f);
    } else eh_out_rc("wifi_sta_get_ap_info", e);
    return 0;
}

static int cmd_wifi_sta_get_negotiated_phymode(int argc, char **argv)
{
    wifi_phy_mode_t pm = 0;
    esp_err_t e = eh_host_wifi_sta_get_negotiated_phymode(&pm);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "phymode=%d", (int)pm); eh_out("wifi_sta_get_negotiated_phymode", (int)e, f); }
    else eh_out_rc("wifi_sta_get_negotiated_phymode", e);
    return 0;
}

/* ── Wi-Fi structs read back by the ext sweep ───────────────────────── */
/* wifi_set_country_struct <cc> <schan> <nchan> <policy 0=auto|1=manual> */
static int cmd_wifi_set_country_struct(int argc, char **argv)
{
    if (argc < 5 || strlen(argv[1]) != 2) { eh_out("wifi_set_country_struct", -1, "err=USAGE"); return 0; }
    wifi_country_t c = { 0 };
    memcpy(c.cc, argv[1], 2);
    c.schan  = (uint8_t)atoi(argv[2]);
    c.nchan  = (uint8_t)atoi(argv[3]);
    c.policy = atoi(argv[4]) ? WIFI_COUNTRY_POLICY_MANUAL : WIFI_COUNTRY_POLICY_AUTO;
    eh_out_rc("wifi_set_country_struct", eh_host_wifi_set_country(&c));
    return 0;
}
static int cmd_wifi_get_country_struct(int argc, char **argv)
{
    wifi_country_t c = { 0 };
    esp_err_t e = eh_host_wifi_get_country(&c);
    if (e != ESP_OK) { eh_out_rc("wifi_get_country_struct", e); return 0; }
    char f[64];
    snprintf(f, sizeof(f), "cc=%c%c schan=%u nchan=%u policy=%d", c.cc[0], c.cc[1],
             (unsigned int)c.schan, (unsigned int)c.nchan, (int)c.policy);
    eh_out("wifi_get_country_struct", 0, f);
    return 0;
}
/* wifi_set_scan_params <active_min_ms> <active_max_ms> <passive_ms> <home_dwell_ms> */
static int cmd_wifi_set_scan_params(int argc, char **argv)
{
    if (argc < 5) { eh_out("wifi_set_scan_params", -1, "err=USAGE"); return 0; }
    wifi_scan_default_params_t p = { 0 };
    p.scan_time.active.min = (uint32_t)atoi(argv[1]);
    p.scan_time.active.max = (uint32_t)atoi(argv[2]);
    p.scan_time.passive    = (uint32_t)atoi(argv[3]);
    p.home_chan_dwell_time = (uint8_t)atoi(argv[4]);
    eh_out_rc("wifi_set_scan_params", eh_host_wifi_set_scan_parameters(&p));
    return 0;
}
static int cmd_wifi_get_scan_params(int argc, char **argv)
{
    wifi_scan_default_params_t p = { 0 };
    esp_err_t e = eh_host_wifi_get_scan_parameters(&p);
    if (e != ESP_OK) { eh_out_rc("wifi_get_scan_params", e); return 0; }
    char f[80];
    snprintf(f, sizeof(f), "active=%u-%u passive=%u home_dwell=%u",
             (unsigned int)p.scan_time.active.min, (unsigned int)p.scan_time.active.max,
             (unsigned int)p.scan_time.passive, (unsigned int)p.home_chan_dwell_time);
    eh_out("wifi_get_scan_params", 0, f);
    return 0;
}
static int cmd_wifi_scan_get_ap_record(int argc, char **argv)
{
    wifi_ap_record_t r = { 0 };
    esp_err_t e = eh_host_wifi_scan_get_ap_record(&r);
    if (e != ESP_OK) { eh_out_rc("wifi_scan_get_ap_record", e); return 0; }
    char f[64];
    snprintf(f, sizeof(f), "ssid=%.32s rssi=%d ch=%u", (const char *)r.ssid, (int)r.rssi,
             (unsigned int)r.primary);
    eh_out("wifi_scan_get_ap_record", 0, f);
    return 0;
}
#if EH_HOST_WIFI_DUALBAND_SUPPORT
/* wifi_set_protocols <sta|ap> <ghz_2g bitmap> <ghz_5g bitmap> */
static int cmd_wifi_set_protocols(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 4 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_protocols", -1, "err=USAGE"); return 0; }
    wifi_protocols_t p = { .ghz_2g = (uint16_t)strtoul(argv[2], NULL, 0),
                           .ghz_5g = (uint16_t)strtoul(argv[3], NULL, 0) };
    eh_out_rc("wifi_set_protocols", eh_host_wifi_set_protocols(ifx, &p));
    return 0;
}
static int cmd_wifi_get_protocols(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_protocols", -1, "err=USAGE"); return 0; }
    wifi_protocols_t p = { 0 };
    esp_err_t e = eh_host_wifi_get_protocols(ifx, &p);
    if (e != ESP_OK) { eh_out_rc("wifi_get_protocols", e); return 0; }
    char f[40];
    snprintf(f, sizeof(f), "ghz_2g=0x%x ghz_5g=0x%x", (unsigned int)p.ghz_2g, (unsigned int)p.ghz_5g);
    eh_out("wifi_get_protocols", 0, f);
    return 0;
}
/* wifi_set_bandwidths <sta|ap> <ghz_2g bw> <ghz_5g bw> */
static int cmd_wifi_set_bandwidths(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 4 || parse_iface(argv[1], &ifx)) { eh_out("wifi_set_bandwidths", -1, "err=USAGE"); return 0; }
    wifi_bandwidths_t b = { .ghz_2g = (wifi_bandwidth_t)atoi(argv[2]),
                            .ghz_5g = (wifi_bandwidth_t)atoi(argv[3]) };
    eh_out_rc("wifi_set_bandwidths", eh_host_wifi_set_bandwidths(ifx, &b));
    return 0;
}
static int cmd_wifi_get_bandwidths(int argc, char **argv)
{
    wifi_interface_t ifx;
    if (argc < 2 || parse_iface(argv[1], &ifx)) { eh_out("wifi_get_bandwidths", -1, "err=USAGE"); return 0; }
    wifi_bandwidths_t b = { 0 };
    esp_err_t e = eh_host_wifi_get_bandwidths(ifx, &b);
    if (e != ESP_OK) { eh_out_rc("wifi_get_bandwidths", e); return 0; }
    char f[32];
    snprintf(f, sizeof(f), "ghz_2g=%d ghz_5g=%d", (int)b.ghz_2g, (int)b.ghz_5g);
    eh_out("wifi_get_bandwidths", 0, f);
    return 0;
}
#endif
/* wifi_sta_twt_config <post_wakeup_event 0|1> <keep_alive 0|1> */
static int cmd_wifi_sta_twt_config(int argc, char **argv)
{
    if (argc < 3) { eh_out("wifi_sta_twt_config", -1, "err=USAGE"); return 0; }
    wifi_twt_config_t c = { .post_wakeup_event = atoi(argv[1]) != 0,
                            .twt_enable_keep_alive = atoi(argv[2]) != 0 };
    eh_out_rc("wifi_sta_twt_config", eh_host_wifi_sta_twt_config(&c));
    return 0;
}

/* ── gpio expander (CP GPIOs over RPC) ──────────────────────────────── */

#endif /* FEAT_WIFI */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ITWT_READY)
/* ── Wi-Fi iTWT (individual Target Wake Time) ───────────────────────── */
static int cmd_wifi_itwt_setup(int argc, char **argv)
{
    /* args (all optional): setup_cmd bitmask_1 min_wake_dura wake_invl_mant twt_id timeout_ms */
    uint32_t a[6] = { 1u, 0u, 255u, 512u, 0u, 5000u };
    for (int i = 1; i < argc && i <= 6; i++) a[i - 1] = (uint32_t)strtoul(argv[i], NULL, 0);
    eh_out_rc("wifi_itwt_setup",
              eh_host_wifi_sta_itwt_setup(a[0], a[1], a[2], a[3], a[4], a[5]));
    return 0;
}
static int cmd_wifi_itwt_teardown(int argc, char **argv)
{ eh_out_rc("wifi_itwt_teardown", eh_host_wifi_sta_itwt_teardown(argc > 1 ? atoi(argv[1]) : 0)); return 0; }
static int cmd_wifi_itwt_suspend(int argc, char **argv)
{ eh_out_rc("wifi_itwt_suspend", eh_host_wifi_sta_itwt_suspend(argc > 1 ? atoi(argv[1]) : 0, argc > 2 ? atoi(argv[2]) : 0)); return 0; }
static int cmd_wifi_itwt_probe(int argc, char **argv)
{ eh_out_rc("wifi_itwt_probe", eh_host_wifi_sta_itwt_send_probe_req(argc > 1 ? atoi(argv[1]) : 1000)); return 0; }
static int cmd_wifi_itwt_offset(int argc, char **argv)
{ eh_out_rc("wifi_itwt_offset", eh_host_wifi_sta_itwt_set_target_wake_time_offset(argc > 1 ? atoi(argv[1]) : 0)); return 0; }
static int cmd_wifi_itwt_flow_status(int argc, char **argv)
{
    int32_t bm = 0;
    esp_err_t e = eh_host_wifi_sta_itwt_get_flow_id_status(&bm);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "bitmap=0x%x", (unsigned int)bm); eh_out("wifi_itwt_flow_status", (int)e, f); }
    else eh_out_rc("wifi_itwt_flow_status", e);
    return 0;
}
#endif /* ITWT_READY */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ENT_READY)
/* ── Wi-Fi Enterprise (EAP credentials on the CP supplicant) ────────── */
/* An n-byte pattern stands in for a cert, key or PAC file: a console line
 * cannot carry one, and the CP stores it without parsing until connect. */
static unsigned char *eh_blob(size_t n)
{
    unsigned char *b = malloc(n ? n : 1);
    for (size_t i = 0; b && i < n; i++) b[i] = (unsigned char)('A' + i % 26);
    return b;
}
#define EH_ENT_STR(name, api) \
static int cmd_wifi_ent_##name(int argc, char **argv) \
{ \
    if (argc < 2) { eh_out("wifi_ent_" #name, -1, "err=USAGE"); return 0; } \
    eh_out_rc("wifi_ent_" #name, api((const unsigned char *)argv[1], (int)strlen(argv[1]))); \
    return 0; \
}
/* The clear APIs return nothing: rc=0 only says the request was sent. */
#define EH_ENT_CLEAR(name, api) \
static int cmd_wifi_ent_##name(int argc, char **argv) \
{ api(); eh_out("wifi_ent_" #name, 0, ""); return 0; }
#define EH_ENT_BOOL(name, api) \
static int cmd_wifi_ent_##name(int argc, char **argv) \
{ \
    if (argc < 2) { eh_out("wifi_ent_" #name, -1, "err=USAGE"); return 0; } \
    eh_out_rc("wifi_ent_" #name, api(atoi(argv[1]) != 0)); \
    return 0; \
}
EH_ENT_STR(set_identity, eh_host_wifi_ent_set_identity)
EH_ENT_STR(set_username, eh_host_wifi_ent_set_username)
EH_ENT_STR(set_password, eh_host_wifi_ent_set_password)
EH_ENT_STR(set_new_password, eh_host_wifi_ent_set_new_password)
EH_ENT_CLEAR(clear_identity, eh_host_wifi_ent_clear_identity)
EH_ENT_CLEAR(clear_username, eh_host_wifi_ent_clear_username)
EH_ENT_CLEAR(clear_password, eh_host_wifi_ent_clear_password)
EH_ENT_CLEAR(clear_new_password, eh_host_wifi_ent_clear_new_password)
EH_ENT_CLEAR(clear_ca_cert, eh_host_wifi_ent_clear_ca_cert)
EH_ENT_CLEAR(clear_cert_key, eh_host_wifi_ent_clear_certificate_and_key)
EH_ENT_BOOL(set_time_check, eh_host_wifi_ent_set_disable_time_check)
EH_ENT_BOOL(set_suiteb, eh_host_wifi_ent_set_suiteb_192bit_certification)
EH_ENT_BOOL(use_cert_bundle, eh_host_wifi_ent_use_default_cert_bundle)

static int cmd_wifi_ent_enable(int argc, char **argv)
{
    bool on = argc < 2 || atoi(argv[1]) != 0;
    eh_out_rc("wifi_ent_enable", on ? eh_host_wifi_ent_enterprise_enable()
                                    : eh_host_wifi_ent_enterprise_disable());
    return 0;
}
static int cmd_wifi_ent_get_time_check(int argc, char **argv)
{
    bool d = false;
    esp_err_t e = eh_host_wifi_ent_get_disable_time_check(&d);
    if (e == ESP_OK) eh_out("wifi_ent_get_time_check", (int)e, d ? "disable=1" : "disable=0");
    else eh_out_rc("wifi_ent_get_time_check", e);
    return 0;
}
static int cmd_wifi_ent_set_ttls_phase2(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_ent_set_ttls_phase2", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_ent_set_ttls_phase2",
              eh_host_wifi_ent_set_ttls_phase2_method((esp_eap_ttls_phase2_types)atoi(argv[1])));
    return 0;
}
/* wifi_ent_set_ca_cert <bytes> | wifi_ent_set_pac_file <bytes> */
static int eh_ent_blob(const char *cmd, int argc, char **argv,
                       esp_err_t (*api)(const unsigned char *, int))
{
    if (argc < 2) { eh_out(cmd, -1, "err=USAGE"); return 0; }
    size_t n = (size_t)strtoul(argv[1], NULL, 0);
    unsigned char *b = eh_blob(n);
    eh_out_rc(cmd, b ? api(b, (int)n) : ESP_ERR_NO_MEM);
    free(b);
    return 0;
}
static int cmd_wifi_ent_set_ca_cert(int argc, char **argv)
{ return eh_ent_blob("wifi_ent_set_ca_cert", argc, argv, eh_host_wifi_ent_set_ca_cert); }
static int cmd_wifi_ent_set_pac_file(int argc, char **argv)
{ return eh_ent_blob("wifi_ent_set_pac_file", argc, argv, eh_host_wifi_ent_set_pac_file); }
/* wifi_ent_set_cert_key <cert_bytes> <key_bytes> [key_password] */
static int cmd_wifi_ent_set_cert_key(int argc, char **argv)
{
    if (argc < 3) { eh_out("wifi_ent_set_cert_key", -1, "err=USAGE"); return 0; }
    size_t nc = (size_t)strtoul(argv[1], NULL, 0), nk = (size_t)strtoul(argv[2], NULL, 0);
    const char *pw = argc > 3 ? argv[3] : NULL;
    unsigned char *c = eh_blob(nc), *k = eh_blob(nk);
    esp_err_t e = (c && k) ? eh_host_wifi_ent_set_certificate_and_key(c, (int)nc, k, (int)nk,
                      (const unsigned char *)pw, pw ? (int)strlen(pw) : 0) : ESP_ERR_NO_MEM;
    eh_out_rc("wifi_ent_set_cert_key", e);
    free(c);
    free(k);
    return 0;
}
/* wifi_ent_set_fast_params <provisioning> <max_pac_list_len> <pac_format_binary 0|1> */
static int cmd_wifi_ent_set_fast_params(int argc, char **argv)
{
    if (argc < 4) { eh_out("wifi_ent_set_fast_params", -1, "err=USAGE"); return 0; }
    esp_eap_fast_config c = { .fast_provisioning = atoi(argv[1]),
                              .fast_max_pac_list_len = atoi(argv[2]),
                              .fast_pac_format_binary = atoi(argv[3]) != 0 };
    eh_out_rc("wifi_ent_set_fast_params", eh_host_wifi_ent_set_fast_params(c));
    return 0;
}
#if EH_HOST_GOT_EAP_SET_DOMAIN_NAME
static int cmd_wifi_ent_set_domain_name(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_ent_set_domain_name", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_ent_set_domain_name", eh_host_wifi_ent_set_domain_name(argv[1]));
    return 0;
}
#endif
#if EH_HOST_GOT_SET_EAP_METHODS_API
static int cmd_wifi_ent_set_eap_methods(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_ent_set_eap_methods", -1, "err=USAGE"); return 0; }
    eh_out_rc("wifi_ent_set_eap_methods",
              eh_host_wifi_ent_set_eap_methods((esp_eap_method_t)strtoul(argv[1], NULL, 0)));
    return 0;
}
#endif
#endif /* ENT_READY */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_DPP_READY)
/* ── Wi-Fi DPP (QR bootstrap on the CP supplicant; the URI arrives as
 * WIFI_EVENT_DPP_URI_READY, printed by the app's event handler) ─────── */
static int cmd_wifi_dpp_init(int argc, char **argv)
{ eh_out_rc("wifi_dpp_init", eh_host_wifi_dpp_init(NULL)); return 0; }
static int cmd_wifi_dpp_deinit(int argc, char **argv)
{ eh_out_rc("wifi_dpp_deinit", eh_host_wifi_dpp_deinit()); return 0; }
/* wifi_dpp_bootstrap <chan_list> [info|-] [private key: hex of its DER form] */
static int cmd_wifi_dpp_bootstrap(int argc, char **argv)
{
    if (argc < 2) { eh_out("wifi_dpp_bootstrap", -1, "err=USAGE"); return 0; }
    const char *info = argc > 2 && strcmp(argv[2], "-") ? argv[2] : NULL;
    const char *key = argc > 3 ? argv[3] : NULL;
    eh_out_rc("wifi_dpp_bootstrap", eh_host_wifi_dpp_bootstrap_gen(argv[1], DPP_BOOTSTRAP_QR_CODE,
              key, info));
    return 0;
}
static int cmd_wifi_dpp_listen(int argc, char **argv)
{
    bool on = argc < 2 || atoi(argv[1]) != 0;
    eh_out_rc("wifi_dpp_listen", on ? eh_host_wifi_dpp_start_listen() : eh_host_wifi_dpp_stop_listen());
    return 0;
}
#endif /* DPP_READY */


#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_GPIO_EXP)
static int cmd_gpio_init(int argc, char **argv)
{
    eh_out("gpio_init", eh_host_feat_gpio_exp_init(), "");
    return 0;
}

static int cmd_gpio_set_level(int argc, char **argv)
{
    if (argc < 3) { eh_out("gpio_set_level", -1, "err=USAGE"); return 0; }
    eh_out_rc("gpio_set_level",
              eh_host_cp_gpio_set_level((uint32_t)strtoul(argv[1], NULL, 0),
                                        (uint32_t)strtoul(argv[2], NULL, 0)));
    return 0;
}

static int cmd_gpio_get_level(int argc, char **argv)
{
    if (argc < 2) { eh_out("gpio_get_level", -1, "err=USAGE"); return 0; }
    int lvl = -1;
    esp_err_t e = eh_host_cp_gpio_get_level((uint32_t)strtoul(argv[1], NULL, 0), &lvl);
    if (e == ESP_OK) { char f[24]; snprintf(f, sizeof(f), "level=%d", lvl); eh_out("gpio_get_level", (int)e, f); }
    else eh_out_rc("gpio_get_level", e);
    return 0;
}

static int cmd_gpio_set_direction(int argc, char **argv)
{
    if (argc < 3) { eh_out("gpio_set_direction", -1, "err=USAGE"); return 0; }
    eh_out_rc("gpio_set_direction",
              eh_host_cp_gpio_set_direction((uint32_t)strtoul(argv[1], NULL, 0),
                                            (uint32_t)strtoul(argv[2], NULL, 0)));
    return 0;
}

static int cmd_gpio_reset_pin(int argc, char **argv)
{
    if (argc < 2) { eh_out("gpio_reset_pin", -1, "err=USAGE"); return 0; }
    eh_out_rc("gpio_reset_pin", eh_host_cp_gpio_reset_pin((uint32_t)strtoul(argv[1], NULL, 0)));
    return 0;
}

static int cmd_gpio_input_enable(int argc, char **argv)
{
    if (argc < 2) { eh_out("gpio_input_enable", -1, "err=USAGE"); return 0; }
    eh_out_rc("gpio_input_enable", eh_host_cp_gpio_input_enable((uint32_t)strtoul(argv[1], NULL, 0)));
    return 0;
}

static int cmd_gpio_set_pull_mode(int argc, char **argv)
{
    if (argc < 3) { eh_out("gpio_set_pull_mode", -1, "err=USAGE"); return 0; }
    eh_out_rc("gpio_set_pull_mode",
              eh_host_cp_gpio_set_pull_mode((uint32_t)strtoul(argv[1], NULL, 0),
                                            (uint32_t)strtoul(argv[2], NULL, 0)));
    return 0;
}

/* gpio_config <pin> <mode> <pull_up 0|1> <pull_down 0|1> (mode: EH_HOST_CP_GPIO_MODE_*) */
static int cmd_gpio_config(int argc, char **argv)
{
    if (argc < 5) { eh_out("gpio_config", -1, "err=USAGE"); return 0; }
    eh_host_cp_gpio_config_t c = {
        .pin_bit_mask = 1ULL << strtoul(argv[1], NULL, 0),
        .mode         = (uint32_t)strtoul(argv[2], NULL, 0),
        .pull_up_en   = (uint32_t)atoi(argv[3]),
        .pull_down_en = (uint32_t)atoi(argv[4]),
    };
    eh_out_rc("gpio_config", eh_host_cp_gpio_config(&c));
    return 0;
}
#endif /* FEAT_GPIO_EXP */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_MEM_MONITOR)
/* sys_mem_monitor <0 no_change|1 disable|2 enable> [interval_sec] [report_always 0|1]
 * Prints the CP heap the response carries, so a non-zero total proves the CP ran it. */
static int cmd_sys_mem_monitor(int argc, char **argv)
{
    if (argc < 2) { eh_out("sys_mem_monitor", -1, "err=USAGE"); return 0; }
    eh_host_config_mem_monitor_t c = {
        .config        = (eh_host_mem_monitor_config_t)atoi(argv[1]),
        .interval_sec  = argc > 2 ? (uint32_t)atoi(argv[2]) : 10,
        .report_always = argc > 3 && atoi(argv[3]) != 0,
    };
    eh_host_curr_mem_info_t m = { 0 };
    esp_err_t e = eh_host_set_mem_monitor(&c, &m);
    if (e != ESP_OK) { eh_out_rc("sys_mem_monitor", e); return 0; }
    char f[64];
    snprintf(f, sizeof(f), "config=%d interval=%u total=%u", (int)m.config,
             (unsigned int)m.interval_sec, (unsigned int)m.curr_total_heap_size);
    eh_out("sys_mem_monitor", 0, f);
    return 0;
}
#endif /* FEAT_MEM_MONITOR */

/* ── PHY antenna selection ──────────────────────────────────────────── */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_PHY_ANT)
/* Values are passed through unclamped so the coprocessor's range checks are exercised. */
static int parse_u8(const char *s, uint8_t *out)
{
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);
    if (!*s || *end || v > UINT8_MAX) return -1;
    *out = (uint8_t)v;
    return 0;
}

static int cmd_phy_ant_set_gpio(int argc, char **argv)
{
    eh_host_phy_ant_gpio_config_t cfg = {0};
    if (argc < 1 + EH_HOST_PHY_ANT_GPIO_SLOTS) { eh_out("phy_ant_set_gpio", -1, "err=USAGE"); return 0; }
    for (int i = 0; i < EH_HOST_PHY_ANT_GPIO_SLOTS; i++) {
        const char *a = argv[1 + i];
        if (!strcmp(a, "-")) continue;
        if (parse_u8(a, &cfg.gpio_cfg[i].gpio_num)) { eh_out("phy_ant_set_gpio", -1, "err=USAGE"); return 0; }
        cfg.gpio_cfg[i].gpio_select = true;
    }
    eh_out_rc("phy_ant_set_gpio", eh_host_phy_ant_set_gpio(&cfg));
    return 0;
}

static int cmd_phy_ant_get_gpio(int argc, char **argv)
{
    eh_host_phy_ant_gpio_config_t cfg = {0};
    esp_err_t e = eh_host_phy_ant_get_gpio(&cfg);
    if (e != ESP_OK) { eh_out_rc("phy_ant_get_gpio", e); return 0; }
    char f[48] = "gpio=";
    for (int i = 0; i < EH_HOST_PHY_ANT_GPIO_SLOTS; i++) {
        size_t n = strlen(f);
        if (cfg.gpio_cfg[i].gpio_select) {
            snprintf(f + n, sizeof(f) - n, "%s%u", i ? "," : "", cfg.gpio_cfg[i].gpio_num);
        } else {
            snprintf(f + n, sizeof(f) - n, "%s-", i ? "," : "");
        }
    }
    eh_out("phy_ant_get_gpio", (int)e, f);
    return 0;
}

static int cmd_phy_ant_set(int argc, char **argv)
{
    uint8_t v[5];
    if (argc < 6) { eh_out("phy_ant_set", -1, "err=USAGE"); return 0; }
    for (int i = 0; i < 5; i++) {
        if (parse_u8(argv[1 + i], &v[i])) { eh_out("phy_ant_set", -1, "err=USAGE"); return 0; }
    }
    eh_host_phy_ant_config_t cfg = {
        .rx_ant_mode    = (eh_host_phy_ant_mode_t)v[0],
        .rx_ant_default = (eh_host_phy_ant_t)v[1],
        .tx_ant_mode    = (eh_host_phy_ant_mode_t)v[2],
        .enabled_ant0   = v[3],
        .enabled_ant1   = v[4],
    };
    eh_out_rc("phy_ant_set", eh_host_phy_ant_set(&cfg));
    return 0;
}

static int cmd_phy_ant_get(int argc, char **argv)
{
    eh_host_phy_ant_config_t cfg = {0};
    esp_err_t e = eh_host_phy_ant_get(&cfg);
    if (e != ESP_OK) { eh_out_rc("phy_ant_get", e); return 0; }
    char f[64];
    snprintf(f, sizeof(f), "rx=%d def=%d tx=%d ant0=%u ant1=%u",
             (int)cfg.rx_ant_mode, (int)cfg.rx_ant_default, (int)cfg.tx_ant_mode,
             cfg.enabled_ant0, cfg.enabled_ant1);
    eh_out("phy_ant_get", (int)e, f);
    return 0;
}
#endif /* FEAT_PHY_ANT */

/* ── BT controller + BLE TX power ───────────────────────────────────── */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_BT_TX_POWER_READY)
static int bt_parse_u32(const char *s, uint32_t *out)
{
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);
    if (!*s || *end || v > UINT32_MAX) return -1;
    *out = (uint32_t)v;
    return 0;
}

/* "P9" / "N12" -> its eh_power_level_t; a bare number passes through unchecked
 * so the host and CP range checks are exercised. */
static int bt_parse_level(const char *s, uint32_t *out)
{
    uint32_t x = 0;
    if ((s[0] == 'P' || s[0] == 'N') && bt_parse_u32(s + 1, &x) == 0 && x < 100) {
        *out = (s[0] == 'P' ? EH_PWR_LVL_BASE_P : EH_PWR_LVL_BASE_N) + x;
        return 0;
    }
    return bt_parse_u32(s, out);
}

static void bt_out_level(const char *cmd, eh_power_level_t lvl)
{
    char f[32] = {0};
    unsigned v = (unsigned)lvl;
    if (v >= EH_PWR_LVL_BASE_P && v < EH_PWR_LVL_INVALID) {
        snprintf(f, sizeof(f), "level=P%u", v - EH_PWR_LVL_BASE_P);
    } else if (v >= EH_PWR_LVL_BASE_N && v < EH_PWR_LVL_BASE_P) {
        snprintf(f, sizeof(f), "level=N%u", v - EH_PWR_LVL_BASE_N);
    } else {
        snprintf(f, sizeof(f), "level=INVALID");
    }
    eh_out(cmd, lvl == EH_PWR_LVL_INVALID ? -1 : 0, f);
}

static int cmd_bt_ctrl(int argc, char **argv)
{
    esp_err_t e = ESP_FAIL;
    if (argc < 2) { eh_out("bt_ctrl", -1, "err=USAGE"); return 0; }
    if (!strcmp(argv[1], "init"))         e = eh_host_bt_controller_init();
    else if (!strcmp(argv[1], "enable"))  e = eh_host_bt_controller_enable();
    else if (!strcmp(argv[1], "disable")) e = eh_host_bt_controller_disable();
    else if (!strcmp(argv[1], "deinit"))  e = eh_host_bt_controller_deinit(false);
    else { eh_out("bt_ctrl", -1, "err=USAGE"); return 0; }
    eh_out_rc("bt_ctrl", e);
    return 0;
}

static int cmd_bt_txpwr_set(int argc, char **argv)
{
    uint32_t type = 0, level = 0;
    if (argc < 3 || bt_parse_u32(argv[1], &type) || bt_parse_level(argv[2], &level)) {
        eh_out("bt_txpwr_set", -1, "err=USAGE");
        return 0;
    }
    eh_out_rc("bt_txpwr_set", eh_host_bt_ble_tx_power_set((eh_ble_power_type_t)type,
                                                          (eh_power_level_t)level));
    return 0;
}

static int cmd_bt_txpwr_get(int argc, char **argv)
{
    uint32_t type = 0;
    if (argc < 2 || bt_parse_u32(argv[1], &type)) { eh_out("bt_txpwr_get", -1, "err=USAGE"); return 0; }
    bt_out_level("bt_txpwr_get", eh_host_bt_ble_tx_power_get((eh_ble_power_type_t)type));
    return 0;
}

static int cmd_bt_txpwr_set_enh(int argc, char **argv)
{
    uint32_t type = 0, handle = 0, level = 0;
    if (argc < 4 || bt_parse_u32(argv[1], &type) || bt_parse_u32(argv[2], &handle) ||
        handle > UINT16_MAX || bt_parse_level(argv[3], &level)) {
        eh_out("bt_txpwr_set_enh", -1, "err=USAGE");
        return 0;
    }
    eh_out_rc("bt_txpwr_set_enh", eh_host_bt_ble_tx_power_set_enhanced(
                  (eh_ble_enhanced_power_type_t)type, (uint16_t)handle, (eh_power_level_t)level));
    return 0;
}

static int cmd_bt_txpwr_get_enh(int argc, char **argv)
{
    uint32_t type = 0, handle = 0;
    if (argc < 3 || bt_parse_u32(argv[1], &type) || bt_parse_u32(argv[2], &handle) ||
        handle > UINT16_MAX) {
        eh_out("bt_txpwr_get_enh", -1, "err=USAGE");
        return 0;
    }
    bt_out_level("bt_txpwr_get_enh", eh_host_bt_ble_tx_power_get_enhanced(
                     (eh_ble_enhanced_power_type_t)type, (uint16_t)handle));
    return 0;
}

#ifdef EH_API_BT_IDF_COMPAT
/* IDF API with the configured CP chip's native level values. */
static int cmd_bt_txpwr_set_idf(int argc, char **argv)
{
    uint32_t type = 0, level = 0;
    if (argc < 3 || bt_parse_u32(argv[1], &type) || bt_parse_u32(argv[2], &level)) {
        eh_out("bt_txpwr_set_idf", -1, "err=USAGE");
        return 0;
    }
    eh_out_rc("bt_txpwr_set_idf", esp_ble_tx_power_set((esp_ble_power_type_t)type,
                                                       (esp_power_level_t)level));
    return 0;
}

static int cmd_bt_txpwr_get_idf(int argc, char **argv)
{
    uint32_t type = 0;
    char f[24] = {0};
    if (argc < 2 || bt_parse_u32(argv[1], &type)) { eh_out("bt_txpwr_get_idf", -1, "err=USAGE"); return 0; }
    int native = (int)esp_ble_tx_power_get((esp_ble_power_type_t)type);
    snprintf(f, sizeof(f), "native=%d", native);
    eh_out("bt_txpwr_get_idf", 0, f);
    return 0;
}
#endif
#endif /* FEAT_BT_TX_POWER_READY */

/* ── external coexistence ───────────────────────────────────────────── */

#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_CP_EXT_COEX)
static int cmd_coex_init(int argc, char **argv)
{
    eh_out("coex_init", eh_host_feat_cp_ext_coex_init(), "");
    return 0;
}

static int cmd_coex_set_work_mode(int argc, char **argv)
{
    if (argc < 2) { eh_out("coex_set_work_mode", -1, "err=USAGE"); return 0; }
    eh_out_rc("coex_set_work_mode",
              eh_host_cp_ext_coex_set_work_mode((eh_host_cp_ext_coex_work_mode_t)atoi(argv[1])));
    return 0;
}

static int cmd_coex_set_grant_delay(int argc, char **argv)
{
    if (argc < 2) { eh_out("coex_set_grant_delay", -1, "err=USAGE"); return 0; }
    eh_out_rc("coex_set_grant_delay", eh_host_cp_ext_coex_set_grant_delay((uint8_t)atoi(argv[1])));
    return 0;
}

static int cmd_coex_set_validate_high(int argc, char **argv)
{
    if (argc < 2) { eh_out("coex_set_validate_high", -1, "err=USAGE"); return 0; }
    eh_out_rc("coex_set_validate_high", eh_host_cp_ext_coex_set_validate_high(atoi(argv[1]) != 0));
    return 0;
}

static int cmd_coex_disable(int argc, char **argv)
{
    eh_out_rc("coex_disable", eh_host_cp_ext_coex_disable());
    return 0;
}


/* ── registration table (new coverage = a new row) ──────────────────── */

#endif /* FEAT_CP_EXT_COEX */

typedef struct {
    const char *name;
    esp_console_cmd_func_t fn;
    const char *help;
} eh_api_entry_t;

/* ── raw transport throughput (mirrors kmod raw_tp_mode; CP needs
 *    CONFIG_ESP_RAW_THROUGHPUT_TRANSPORT=y) ─────────────────────────── */
#if CONFIG_ESP_HOSTED_HOST_FEAT_HEARTBEAT_READY
#include "eh_host_heartbeat.h"
static int cmd_sys_heartbeat(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: sys_heartbeat <0|1> [sec]\n");
        return 0;
    }
    int sec = (argc >= 3) ? atoi(argv[2]) : 0;
    eh_out_rc("sys_heartbeat", eh_host_heartbeat_configure(atoi(argv[1]) != 0, sec));
    return 0;
}
#endif

#if CONFIG_ESP_HOSTED_RAW_THROUGHPUT_TRANSPORT
#include "eh_host_raw_tp_stats.h"
static int cmd_raw_tp(int argc, char **argv)
{
    int rc = -1;
    if (argc >= 2 && !strcmp(argv[1], "stop")) {
        rc = eh_host_raw_tp_stop();
    } else if (argc >= 3 && !strcmp(argv[1], "start")) {
        uint8_t dir = !strcmp(argv[2], "tx")   ? ESP_TEST_RAW_TP__HOST_TO_ESP :
                      !strcmp(argv[2], "rx")   ? ESP_TEST_RAW_TP__ESP_TO_HOST :
                      !strcmp(argv[2], "both") ? ESP_TEST_RAW_TP__BIDIRECTIONAL : 0;
        if (dir)
            rc = eh_host_raw_tp_start(dir);
    } else {
        printf("usage: raw_tp start tx|rx|both | raw_tp stop\n");
    }
    eh_out_rc("raw_tp", rc);
    return 0;
}

/* esp_hosted_tx() with buff_zerocopy=1 and a free callback that zeroes the
 * buffer. With `raw_tp start rx` running, the CP raw_tp seq log must count
 * every frame: a frame read after its free arrives with seq 0 or garbage. */
#include "esp_hosted.h"
#define ZCOPY_HEADROOM 64
#define ZCOPY_LEN      512
static void zcopy_zero_free(void *p)
{
    memset(p, 0, ZCOPY_HEADROOM + ZCOPY_LEN);
    free(p);
}

static int cmd_raw_tp_zcopy(int argc, char **argv)
{
    int n = argc >= 2 ? atoi(argv[1]) : 200;
    int ok = 0;

    for (int i = 0; i < n; i++) {
        uint8_t *buf = malloc(ZCOPY_HEADROOM + ZCOPY_LEN);
        if (!buf)
            break;
        uint8_t *payload = buf + ZCOPY_HEADROOM;
        uint32_t seq = (uint32_t)i + 1;

        memset(payload, 0x5A, ZCOPY_LEN);
        payload[0] = (uint8_t)seq;
        payload[1] = (uint8_t)(seq >> 8);
        payload[2] = (uint8_t)(seq >> 16);
        payload[3] = (uint8_t)(seq >> 24);
        if (esp_hosted_tx(ESP_TEST_IF, 0, payload, ZCOPY_LEN, 1,
                          buf, zcopy_zero_free, 0) == 0)
            ok++;
    }
    printf("EH raw_tp_zcopy sent=%d ok=%d\n", n, ok);
    return 0;
}
#endif

static const eh_api_entry_t s_cmds[] = {
    { "sys_fw_version",         cmd_sys_fw_version,          "get CP firmware version" },
    { "sys_get_mac",            cmd_sys_get_mac,             "sys_get_mac <sta|ap>" },
    { "sys_set_mac",            cmd_sys_set_mac,             "sys_set_mac <sta|ap> <aa:bb:cc:dd:ee:ff>" },
    { "sys_iface_mac",          cmd_sys_iface_mac,           "sys_iface_mac get <type> | sys_iface_mac set <type> <aa:bb:cc:dd:ee:ff>" },
    { "sys_app_desc",           cmd_sys_app_desc,            "sys_app_desc — CP app descriptor (proj/ver)" },
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI)
    { "wifi_init",              cmd_wifi_init,               "wifi_init (defaults)" },
    { "wifi_deinit",            cmd_wifi_deinit,             "wifi_deinit" },
    { "wifi_start",             cmd_wifi_start,              "wifi_start" },
    { "wifi_stop",              cmd_wifi_stop,               "wifi_stop" },
    { "wifi_set_mode",          cmd_wifi_set_mode,           "wifi_set_mode <0-3>" },
    { "wifi_get_mode",          cmd_wifi_get_mode,           "wifi_get_mode" },
    { "wifi_set_ps",            cmd_wifi_set_ps,             "wifi_set_ps <0-2>" },
    { "wifi_get_ps",            cmd_wifi_get_ps,             "wifi_get_ps" },
    { "wifi_set_max_tx_power",  cmd_wifi_set_max_tx_power,   "wifi_set_max_tx_power <dbm*4>" },
    { "wifi_get_max_tx_power",  cmd_wifi_get_max_tx_power,   "wifi_get_max_tx_power" },
    { "wifi_set_country",       cmd_wifi_set_country,        "wifi_set_country <cc> <ieee80211d 0|1>" },
    { "wifi_get_country",       cmd_wifi_get_country,        "wifi_get_country" },
    { "wifi_set_country_struct", cmd_wifi_set_country_struct, "wifi_set_country_struct <cc> <schan> <nchan> <policy 0|1>" },
    { "wifi_get_country_struct", cmd_wifi_get_country_struct, "wifi_get_country_struct" },
    { "wifi_set_scan_params",   cmd_wifi_set_scan_params,    "wifi_set_scan_params <active_min> <active_max> <passive> <home_dwell>" },
    { "wifi_get_scan_params",   cmd_wifi_get_scan_params,    "wifi_get_scan_params" },
    { "wifi_scan_get_ap_record", cmd_wifi_scan_get_ap_record, "wifi_scan_get_ap_record" },
    { "wifi_sta_twt_config",    cmd_wifi_sta_twt_config,     "wifi_sta_twt_config <post_wakeup_event 0|1> <keep_alive 0|1>" },
#if EH_HOST_WIFI_DUALBAND_SUPPORT
    { "wifi_set_protocols",     cmd_wifi_set_protocols,      "wifi_set_protocols <sta|ap> <ghz_2g> <ghz_5g>" },
    { "wifi_get_protocols",     cmd_wifi_get_protocols,      "wifi_get_protocols <sta|ap>" },
    { "wifi_set_bandwidths",    cmd_wifi_set_bandwidths,     "wifi_set_bandwidths <sta|ap> <ghz_2g> <ghz_5g>" },
    { "wifi_get_bandwidths",    cmd_wifi_get_bandwidths,     "wifi_get_bandwidths <sta|ap>" },
#endif
    { "wifi_set_channel",       cmd_wifi_set_channel,        "wifi_set_channel <primary> [second]" },
    { "wifi_get_channel",       cmd_wifi_get_channel,        "wifi_get_channel" },
    { "wifi_set_protocol",      cmd_wifi_set_protocol,       "wifi_set_protocol <sta|ap> <bitmap>" },
    { "wifi_get_protocol",      cmd_wifi_get_protocol,       "wifi_get_protocol <sta|ap>" },
    { "wifi_set_bandwidth",     cmd_wifi_set_bandwidth,      "wifi_set_bandwidth <sta|ap> <bw>" },
    { "wifi_get_bandwidth",     cmd_wifi_get_bandwidth,      "wifi_get_bandwidth <sta|ap>" },
    { "wifi_set_inactive_time", cmd_wifi_set_inactive_time,  "wifi_set_inactive_time <sta|ap> <sec>" },
    { "wifi_get_inactive_time", cmd_wifi_get_inactive_time,  "wifi_get_inactive_time <sta|ap>" },
    { "wifi_disable_pmf_config",cmd_wifi_disable_pmf_config, "wifi_disable_pmf_config <sta|ap>" },
    { "wifi_set_band",          cmd_wifi_set_band,           "wifi_set_band <1=2G|2=5G>" },
    { "wifi_get_band",          cmd_wifi_get_band,           "wifi_get_band" },
    { "wifi_set_band_mode",     cmd_wifi_set_band_mode,      "wifi_set_band_mode <1=2G|2=5G|3=auto>" },
    { "wifi_get_band_mode",     cmd_wifi_get_band_mode,      "wifi_get_band_mode" },
    { "wifi_cfg_reset",         cmd_wifi_cfg_reset,          "wifi_cfg_reset — clear staged config" },
    { "wifi_cfg_set",           cmd_wifi_cfg_set,            "wifi_cfg_set <field> <val> (sta_ssid|sta_channel|ap_ssid|ap_channel|ap_authmode|ap_max_conn|ap_hidden|…)" },
    { "wifi_set_config",        cmd_wifi_set_config,         "wifi_set_config <sta|ap> — apply staged config" },
    { "wifi_get_config",        cmd_wifi_get_config,         "wifi_get_config <sta|ap>" },
    { "wifi_set_config_null",   cmd_wifi_set_config_null,    "wifi_set_config_null — NULL-arg guard (neg)" },
    { "wifi_scan_start",        cmd_wifi_scan_start,         "wifi_scan_start [block 0|1] [ssid|-] [channel] [show_hidden] [active|passive]" },
    { "wifi_scan_stop",         cmd_wifi_scan_stop,          "wifi_scan_stop" },
    { "wifi_clear_ap_list",     cmd_wifi_clear_ap_list,      "wifi_clear_ap_list" },
    { "wifi_scan_get_ap_num",   cmd_wifi_scan_get_ap_num,    "wifi_scan_get_ap_num" },
    { "wifi_scan_dump",         cmd_wifi_scan_dump,          "wifi_scan_dump (list scanned SSIDs)" },
    { "wifi_connect",           cmd_wifi_connect,            "wifi_connect (uses staged sta config)" },
    { "wifi_disconnect",        cmd_wifi_disconnect,         "wifi_disconnect" },
    { "wifi_restore",           cmd_wifi_restore,            "wifi_restore" },
    { "wifi_clear_fast_connect", cmd_wifi_clear_fast_connect, "wifi_clear_fast_connect" },
#if EH_HOST_GOT_EAP_OKC_SUPPORT
    { "wifi_set_okc_support",   cmd_wifi_set_okc_support,    "wifi_set_okc_support <0|1>" },
#endif
    { "wifi_set_storage",       cmd_wifi_set_storage,        "wifi_set_storage <0=flash|1=ram>" },
#ifdef ESP_PLATFORM
    { "host_restart",           cmd_host_restart,            "host_restart — esp_restart() the host" },
#endif
    { "wifi_ap_get_sta_list",   cmd_wifi_ap_get_sta_list,    "wifi_ap_get_sta_list (AP: associated STAs)" },
    { "wifi_ap_get_sta_aid",    cmd_wifi_ap_get_sta_aid,     "wifi_ap_get_sta_aid <aa:bb:cc:dd:ee:ff>" },
    { "wifi_deauth_sta",        cmd_wifi_deauth_sta,         "wifi_deauth_sta <aid>" },
    { "wifi_sta_get_rssi",      cmd_wifi_sta_get_rssi,       "wifi_sta_get_rssi (connected)" },
    { "wifi_sta_get_aid",       cmd_wifi_sta_get_aid,        "wifi_sta_get_aid (connected)" },
    { "wifi_sta_get_ap_info",   cmd_wifi_sta_get_ap_info,    "wifi_sta_get_ap_info (connected)" },
    { "wifi_sta_get_negotiated_phymode", cmd_wifi_sta_get_negotiated_phymode, "wifi_sta_get_negotiated_phymode (connected)" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ITWT_READY)
    { "wifi_itwt_setup",        cmd_wifi_itwt_setup,         "wifi_itwt_setup [setup_cmd bitmask_1 min_wake_dura wake_invl_mant twt_id timeout_ms]" },
    { "wifi_itwt_teardown",     cmd_wifi_itwt_teardown,      "wifi_itwt_teardown [flow_id]" },
    { "wifi_itwt_suspend",      cmd_wifi_itwt_suspend,       "wifi_itwt_suspend [flow_id] [suspend_ms]" },
    { "wifi_itwt_probe",        cmd_wifi_itwt_probe,         "wifi_itwt_probe [timeout_ms]" },
    { "wifi_itwt_offset",       cmd_wifi_itwt_offset,        "wifi_itwt_offset [offset_us]" },
    { "wifi_itwt_flow_status",  cmd_wifi_itwt_flow_status,   "wifi_itwt_flow_status" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ENT_READY)
    { "wifi_ent_enable",        cmd_wifi_ent_enable,         "wifi_ent_enable [0|1] (0 = disable)" },
    { "wifi_ent_set_identity",  cmd_wifi_ent_set_identity,   "wifi_ent_set_identity <identity>" },
    { "wifi_ent_clear_identity", cmd_wifi_ent_clear_identity, "wifi_ent_clear_identity" },
    { "wifi_ent_set_username",  cmd_wifi_ent_set_username,   "wifi_ent_set_username <username>" },
    { "wifi_ent_clear_username", cmd_wifi_ent_clear_username, "wifi_ent_clear_username" },
    { "wifi_ent_set_password",  cmd_wifi_ent_set_password,   "wifi_ent_set_password <password>" },
    { "wifi_ent_clear_password", cmd_wifi_ent_clear_password, "wifi_ent_clear_password" },
    { "wifi_ent_set_new_password", cmd_wifi_ent_set_new_password, "wifi_ent_set_new_password <password>" },
    { "wifi_ent_clear_new_password", cmd_wifi_ent_clear_new_password, "wifi_ent_clear_new_password" },
    { "wifi_ent_set_ca_cert",   cmd_wifi_ent_set_ca_cert,    "wifi_ent_set_ca_cert <bytes>" },
    { "wifi_ent_clear_ca_cert", cmd_wifi_ent_clear_ca_cert,  "wifi_ent_clear_ca_cert" },
    { "wifi_ent_set_cert_key",  cmd_wifi_ent_set_cert_key,   "wifi_ent_set_cert_key <cert_bytes> <key_bytes> [key_password]" },
    { "wifi_ent_clear_cert_key", cmd_wifi_ent_clear_cert_key, "wifi_ent_clear_cert_key" },
    { "wifi_ent_set_time_check", cmd_wifi_ent_set_time_check, "wifi_ent_set_time_check <disable 0|1>" },
    { "wifi_ent_get_time_check", cmd_wifi_ent_get_time_check, "wifi_ent_get_time_check" },
    { "wifi_ent_set_ttls_phase2", cmd_wifi_ent_set_ttls_phase2, "wifi_ent_set_ttls_phase2 <0..4>" },
    { "wifi_ent_set_suiteb",    cmd_wifi_ent_set_suiteb,     "wifi_ent_set_suiteb <0|1>" },
    { "wifi_ent_set_pac_file",  cmd_wifi_ent_set_pac_file,   "wifi_ent_set_pac_file <bytes>" },
    { "wifi_ent_set_fast_params", cmd_wifi_ent_set_fast_params, "wifi_ent_set_fast_params <provisioning> <max_pac_list_len> <binary 0|1>" },
    { "wifi_ent_use_cert_bundle", cmd_wifi_ent_use_cert_bundle, "wifi_ent_use_cert_bundle <0|1>" },
#if EH_HOST_GOT_EAP_SET_DOMAIN_NAME
    { "wifi_ent_set_domain_name", cmd_wifi_ent_set_domain_name, "wifi_ent_set_domain_name <name>" },
#endif
#if EH_HOST_GOT_SET_EAP_METHODS_API
    { "wifi_ent_set_eap_methods", cmd_wifi_ent_set_eap_methods, "wifi_ent_set_eap_methods <mask>" },
#endif
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_MEM_MONITOR)
    { "sys_mem_monitor",        cmd_sys_mem_monitor,         "sys_mem_monitor <0|1|2> [interval_sec] [report_always 0|1]" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_DPP_READY)
    { "wifi_dpp_init",          cmd_wifi_dpp_init,           "wifi_dpp_init" },
    { "wifi_dpp_deinit",        cmd_wifi_dpp_deinit,         "wifi_dpp_deinit" },
    { "wifi_dpp_bootstrap",     cmd_wifi_dpp_bootstrap,      "wifi_dpp_bootstrap <chan_list> [info|-] [key_der_hex]" },
    { "wifi_dpp_listen",        cmd_wifi_dpp_listen,         "wifi_dpp_listen [0|1] (0 = stop)" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_GPIO_EXP)
    { "gpio_init",              cmd_gpio_init,               "gpio_init" },
    { "gpio_set_level",         cmd_gpio_set_level,          "gpio_set_level <pin> <0|1>" },
    { "gpio_get_level",         cmd_gpio_get_level,          "gpio_get_level <pin>" },
    { "gpio_set_direction",     cmd_gpio_set_direction,      "gpio_set_direction <pin> <mode>" },
    { "gpio_reset_pin",         cmd_gpio_reset_pin,          "gpio_reset_pin <pin>" },
    { "gpio_config",            cmd_gpio_config,             "gpio_config <pin> <mode> <pull_up 0|1> <pull_down 0|1>" },
    { "gpio_input_enable",      cmd_gpio_input_enable,       "gpio_input_enable <pin>" },
    { "gpio_set_pull_mode",     cmd_gpio_set_pull_mode,      "gpio_set_pull_mode <pin> <0=down|1=up>" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_PHY_ANT)
    { "phy_ant_set_gpio",       cmd_phy_ant_set_gpio,        "phy_ant_set_gpio <g0> <g1> <g2> <g3> ('-' = unused)" },
    { "phy_ant_get_gpio",       cmd_phy_ant_get_gpio,        "phy_ant_get_gpio" },
    { "phy_ant_set",            cmd_phy_ant_set,             "phy_ant_set <rx> <def> <tx> <ant0> <ant1>" },
    { "phy_ant_get",            cmd_phy_ant_get,             "phy_ant_get" },
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_BT_TX_POWER_READY)
    { "bt_ctrl",                cmd_bt_ctrl,                 "bt_ctrl <init|enable|disable|deinit>" },
    { "bt_txpwr_set",           cmd_bt_txpwr_set,            "bt_txpwr_set <type> <P9|N12|raw>" },
    { "bt_txpwr_get",           cmd_bt_txpwr_get,            "bt_txpwr_get <type>" },
    { "bt_txpwr_set_enh",       cmd_bt_txpwr_set_enh,        "bt_txpwr_set_enh <type> <handle> <P9|N12|raw>" },
    { "bt_txpwr_get_enh",       cmd_bt_txpwr_get_enh,        "bt_txpwr_get_enh <type> <handle>" },
#ifdef EH_API_BT_IDF_COMPAT
    { "bt_txpwr_set_idf",       cmd_bt_txpwr_set_idf,        "bt_txpwr_set_idf <type> <esp_power_level_t value>" },
    { "bt_txpwr_get_idf",       cmd_bt_txpwr_get_idf,        "bt_txpwr_get_idf <type>" },
#endif
#endif
#if defined(CONFIG_ESP_HOSTED_HOST_FEAT_CP_EXT_COEX)
    { "coex_init",              cmd_coex_init,               "coex_init" },
    { "coex_set_work_mode",     cmd_coex_set_work_mode,      "coex_set_work_mode <0=leader|2=follower>" },
    { "coex_set_grant_delay",   cmd_coex_set_grant_delay,    "coex_set_grant_delay <us>" },
    { "coex_set_validate_high", cmd_coex_set_validate_high,  "coex_set_validate_high <0|1>" },
    { "coex_disable",           cmd_coex_disable,            "coex_disable" },
#endif
#if CONFIG_ESP_HOSTED_HOST_FEAT_HEARTBEAT_READY
    { "sys_heartbeat",          cmd_sys_heartbeat,           "sys_heartbeat <0|1> [sec]" },
#endif
#if CONFIG_ESP_HOSTED_RAW_THROUGHPUT_TRANSPORT
    { "raw_tp",                 cmd_raw_tp,                  "raw_tp start tx|rx|both | raw_tp stop" },
    { "raw_tp_zcopy",           cmd_raw_tp_zcopy,            "raw_tp_zcopy [n]: zero-copy TX with an early free" },
#endif
};


void eh_api_cmd_register_all(void)
{
    for (size_t i = 0; i < sizeof(s_cmds) / sizeof(s_cmds[0]); i++) {
        const esp_console_cmd_t c = {
            .command = s_cmds[i].name,
            .help    = s_cmds[i].help,
            .hint    = NULL,
            .func    = s_cmds[i].fn,
        };
        esp_console_cmd_register(&c);
    }
}
