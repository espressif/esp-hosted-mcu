/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* nanopb DPP URI event: encoded by the CP codec, decoded as a protobuf-c host does. */

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pb_encode.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "esp_dpp.h"
#include "gen_v2.h"
#include "eh_check.h"

esp_err_t eh_cp_npb_evt_dpp_uri_ready(npb_Rpc *ntfy, const uint8_t *data, size_t len,
                                      eh_cp_npb_buf_t *bufs);

/* Referenced by other events in the same file; not under test. */
uint32_t hb_num;

void eh_check_narrow_warn(long long val, const char *what, const char *function)
{
	(void)val; (void)what; (void)function;
}

void eh_cp_npb_fill_sta_cfg(npb_wifi_sta_config *c, const wifi_sta_config_t *a, bool with_reserved)
{
	(void)c; (void)a; (void)with_reserved;
}

static uint8_t s_evt[64];

/* Overwrites the stack the handler used, so a pointer into it encodes garbage. */
__attribute__((noinline)) static void scribble_stack(void)
{
	volatile uint8_t junk[512];

	memset((void *)junk, 0xA5, sizeof(junk));
}

static size_t make_evt(const char *uri, uint32_t claimed_len)
{
	wifi_event_dpp_uri_ready_t h = { .uri_data_len = claimed_len };
	size_t n = strlen(uri);

	memcpy(s_evt, &h, sizeof(h));
	memcpy(s_evt + sizeof(h), uri, n);
	return sizeof(h) + n;
}

static void uri_round_trip(void)
{
	const char *uri = "DPP:C:81/1;K:MDkwEwYHKoZIzj0CAQ;;";
	size_t len = make_evt(uri, (uint32_t)strlen(uri));
	npb_Rpc ntfy = { .msg_type = npb_RpcType_Event, .msg_id = npb_RpcId_Event_WifiDppUriReady,
	                 .which_payload = npb_RpcId_Event_WifiDppUriReady };
	eh_cp_npb_buf_t bufs[EH_CP_NPB_EVT_BUFS];
	uint8_t wire[128];
	pb_ostream_t os = pb_ostream_from_buffer(wire, sizeof(wire));

	assert(eh_cp_npb_evt_dpp_uri_ready(&ntfy, s_evt, len, bufs) == ESP_OK);
	scribble_stack();
	assert(pb_encode(&os, npb_Rpc_fields, &ntfy));

	Rpc *host = rpc__unpack(NULL, os.bytes_written, wire);
	assert(host && host->payload_case == RPC__PAYLOAD_EVENT_WIFI_DPP_URI_READY);
	assert(host->event_wifi_dpp_uri_ready->qrcode.len == strlen(uri));
	assert(!memcmp(host->event_wifi_dpp_uri_ready->qrcode.data, uri, strlen(uri)));
	rpc__free_unpacked(host, NULL);
}

static void uri_longer_than_event(void)
{
	size_t len = make_evt("DPP:short", 40);
	npb_Rpc ntfy = { 0 };
	eh_cp_npb_buf_t bufs[EH_CP_NPB_EVT_BUFS];

	assert(eh_cp_npb_evt_dpp_uri_ready(&ntfy, s_evt, len, bufs) == ESP_FAIL);
}

int main(void)
{
	uri_round_trip();
	uri_longer_than_event();
	printf("eh_cp_npb_evt_dpp: OK\n");
	return 0;
}
