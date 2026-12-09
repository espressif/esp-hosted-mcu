/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "eh_cp_master_config.h"
#include "eh_check.h"
#include "eh_cp_feat_rpc_ext_v2_npb_handlers.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#include "esp_eap_client.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#include "esp_wifi_he.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
#include "esp_dpp.h"
#endif

#define RESP_FAIL 1 /* resp of the protobuf-c RPC_RET_FAIL_IF(cond) */

#if EH_CP_FEAT_WIFI_EXT_ENT_READY
/* NULL unless 0 < len <= decoded size: the host's len must not exceed the
 * bytes that arrived. */
static const uint8_t *checked_bytes(const pb_bytes_array_t *a, int32_t len)
{
	if (!a || len <= 0 || (uint32_t)len > a->size) {
		return NULL;
	}
	return a->bytes;
}

/* Secrets leave no copy in the freed request buffer. */
static void wipe(pb_bytes_array_t *a)
{
	if (a) {
		memset(a->bytes, 0, a->size);
	}
}

/* For cert/key fields that may be absent: len 0 with no data, or
 * 0 < len <= decoded size. Returns false for any other combination. */
static bool optional_bytes(const pb_bytes_array_t *a, int32_t len, const uint8_t **out)
{
	*out = NULL;
	if (!a && len == 0) {
		return true;
	}
	if (!a || len <= 0 || (uint32_t)len > a->size) {
		return false;
	}
	*out = a->bytes;
	return true;
}

esp_err_t eh_cp_npb_req_wifi_sta_enterprise_enable(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_wifi_sta_enterprise_enable.resp = esp_wifi_sta_enterprise_enable();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_wifi_sta_enterprise_disable(npb_Rpc *req, npb_Rpc *resp)
{
	eh_cp_feat_wifi_ext_ent_clear_ca_cert();
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();
	resp->resp_wifi_sta_enterprise_disable.resp = esp_wifi_sta_enterprise_disable();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_identity(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetIdentity *in = &req->req_eap_set_identity;
	const uint8_t *p = checked_bytes(in->identity, in->len);

	resp->resp_eap_set_identity.resp = p ? esp_eap_client_set_identity(p, in->len) : RESP_FAIL;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_clear_identity(npb_Rpc *req, npb_Rpc *resp)
{
	esp_eap_client_clear_identity();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_username(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetUsername *in = &req->req_eap_set_username;
	const uint8_t *p = checked_bytes(in->username, in->len);

	resp->resp_eap_set_username.resp = p ? esp_eap_client_set_username(p, in->len) : RESP_FAIL;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_clear_username(npb_Rpc *req, npb_Rpc *resp)
{
	esp_eap_client_clear_username();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_password(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetPassword *in = &req->req_eap_set_password;
	const uint8_t *p = checked_bytes(in->password, in->len);

	resp->resp_eap_set_password.resp = p ? esp_eap_client_set_password(p, in->len) : RESP_FAIL;
	wipe(in->password);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_clear_password(npb_Rpc *req, npb_Rpc *resp)
{
	esp_eap_client_clear_password();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_new_password(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetNewPassword *in = &req->req_eap_set_new_password;
	const uint8_t *p = checked_bytes(in->new_password, in->len);

	/* esp_eap_client_set_password, as the protobuf-c handler does */
	resp->resp_eap_set_new_password.resp = p ? esp_eap_client_set_password(p, in->len) : RESP_FAIL;
	wipe(in->new_password);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_clear_new_password(npb_Rpc *req, npb_Rpc *resp)
{
	esp_eap_client_clear_new_password();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_ca_cert(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetCaCert *in = &req->req_eap_set_ca_cert;
	const uint8_t *p = checked_bytes(in->ca_cert, in->ca_cert_len);
	int sup_ret = 0;

	if (!p) {
		resp->resp_eap_set_ca_cert.resp = RESP_FAIL;
		return ESP_OK;
	}
	if (eh_cp_feat_wifi_ext_ent_set_ca_cert(p, in->ca_cert_len, &sup_ret) != ESP_OK) {
		return ESP_ERR_NO_MEM;
	}
	resp->resp_eap_set_ca_cert.resp = sup_ret;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_clear_ca_cert(npb_Rpc *req, npb_Rpc *resp)
{
	eh_cp_feat_wifi_ext_ent_clear_ca_cert();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_certificate_and_key(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetCertificateAndKey *in = &req->req_eap_set_certificate_and_key;
	const uint8_t *cert, *key, *pw;
	int sup_ret = 0;
	esp_err_t ret = ESP_OK;

	if (!optional_bytes(in->client_cert, in->client_cert_len, &cert) ||
	    !optional_bytes(in->private_key, in->private_key_len, &key) ||
	    !optional_bytes(in->private_key_password, in->private_key_passwd_len, &pw)) {
		resp->resp_eap_set_certificate_and_key.resp = RESP_FAIL;
	} else if (eh_cp_feat_wifi_ext_ent_set_cert_and_key(cert, in->client_cert_len,
	                   key, in->private_key_len, pw, in->private_key_passwd_len,
	                   &sup_ret) != ESP_OK) {
		ret = ESP_ERR_NO_MEM;
	} else {
		resp->resp_eap_set_certificate_and_key.resp = sup_ret;
	}
	wipe(in->private_key);
	wipe(in->private_key_password);
	return ret;
}

esp_err_t eh_cp_npb_req_eap_clear_certificate_and_key(npb_Rpc *req, npb_Rpc *resp)
{
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_disable_time_check(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_eap_set_disable_time_check.resp =
		esp_eap_client_set_disable_time_check(req->req_eap_set_disable_time_check.disable);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_get_disable_time_check(npb_Rpc *req, npb_Rpc *resp)
{
	bool disable = false;

	resp->resp_eap_get_disable_time_check.resp = esp_eap_client_get_disable_time_check(&disable);
	if (!resp->resp_eap_get_disable_time_check.resp) {
		resp->resp_eap_get_disable_time_check.disable = disable;
	}
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_ttls_phase2_method(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_eap_set_ttls_phase2_method.resp =
		esp_eap_client_set_ttls_phase2_method(req->req_eap_set_ttls_phase2_method.type);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_suiteb_certification(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_eap_set_suiteb_certification.resp =
		esp_eap_client_set_suiteb_192bit_certification(req->req_eap_set_suiteb_certification.enable);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_pac_file(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetPacFile *in = &req->req_eap_set_pac_file;
	const uint8_t *p = checked_bytes(in->pac_file, in->pac_file_len);

	resp->resp_eap_set_pac_file.resp = p ? esp_eap_client_set_pac_file(p, in->pac_file_len) : RESP_FAIL;
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_set_fast_params(npb_Rpc *req, npb_Rpc *resp)
{
	npb_Rpc_Req_EapSetFastParams *in = &req->req_eap_set_fast_params;
	esp_eap_fast_config fast = {0};

	if (!in->has_eap_fast_config) {
		resp->resp_eap_set_fast_params.resp = RESP_FAIL;
		return ESP_OK;
	}
	fast.fast_provisioning = in->eap_fast_config.fast_provisioning;
	fast.fast_max_pac_list_len = in->eap_fast_config.fast_max_pac_list_len;
	fast.fast_pac_format_binary = in->eap_fast_config.fast_pac_format_binary;
	resp->resp_eap_set_fast_params.resp = esp_eap_client_set_fast_params(fast);
	return ESP_OK;
}

esp_err_t eh_cp_npb_req_eap_use_default_cert_bundle(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_eap_use_default_cert_bundle.resp =
		esp_eap_client_use_default_cert_bundle(req->req_eap_use_default_cert_bundle.use_default_bundle);
	return ESP_OK;
}

#if EH_CP_WIFI_GOT_EAP_OKC
esp_err_t eh_cp_npb_req_wifi_set_okc_support(npb_Rpc *req, npb_Rpc *resp)
{
	esp_wifi_set_okc_support(req->req_wifi_set_okc_support.enable);
	return ESP_OK;
}

#endif
#if EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME
esp_err_t eh_cp_npb_req_eap_set_domain_name(npb_Rpc *req, npb_Rpc *resp)
{
	const pb_bytes_array_t *a = req->req_eap_set_domain_name.domain_name;
	char *name;

	if (!a) {
		resp->resp_eap_set_domain_name.resp = RESP_FAIL;
		return ESP_OK;
	}
	/* the supplicant takes a C string; the wire bytes may lack the NUL */
	name = calloc(1, a->size + 1);
	if (!name) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(name, a->bytes, a->size);
	resp->resp_eap_set_domain_name.resp = esp_eap_client_set_domain_name(name);
	free(name);
	return ESP_OK;
}

#endif
#if EH_CP_WIFI_GOT_SET_EAP_METHODS
esp_err_t eh_cp_npb_req_eap_set_eap_methods(npb_Rpc *req, npb_Rpc *resp)
{
	resp->resp_eap_set_eap_methods.resp =
		esp_eap_client_set_eap_methods(req->req_eap_set_eap_methods.methods);
	return ESP_OK;
}

#endif
#endif
