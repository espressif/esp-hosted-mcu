/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eh_cp_master_config.h"
#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_WIFI_READY
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_private/wifi.h"
#include "eh_transport.h"
#include "eh_cp_feat_rpc_ext_v2.h"
#include "eh_cp_feat_rpc.h"
#include "eh_cp_feat_rpc_ext_v2_priv.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_scan.h"
#include "eh_cp_feat_rpc_ext_v2_wifi_cfg.h"
#include "eh_common.h"
#include "eh_cp_linker_tags.h"
#include "eh_cp_feat_wifi_event.h"
#include "eh_cp_feat_wifi.h"
#if EH_CP_FEAT_NW_SPLIT_READY
#include "eh_cp_feat_nw_split.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ITWT_READY
#include "esp_wifi_he.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_DPP_READY
  #include "esp_dpp.h"
  #include "eh_cp_feat_wifi_ext_dpp_event.h"
#endif
#if EH_CP_FEAT_WIFI_EXT_ENT_READY
#include "esp_eap_client.h"
#include "eh_cp_feat_wifi_ext_ent.h"
#endif
#endif
#endif

#if EH_CP_FEAT_RPC_EXT_V2_READY
#if EH_CP_FEAT_WIFI_READY
static const char* TAG = "ehcp_wifi_rpc";

#if EH_CP_FEAT_WIFI_EXT_ENT_READY
esp_err_t req_wifi_sta_enterprise_enable(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RpcRespWifiStaEnterpriseEnable *resp_payload = resp->resp_wifi_sta_enterprise_enable;

	RPC_RET_FAIL_IF(esp_wifi_sta_enterprise_enable());

	return ESP_OK;
}

esp_err_t req_wifi_sta_enterprise_disable(Rpc *req,
		Rpc *resp, void *priv_data)
{
	RpcRespWifiStaEnterpriseDisable *resp_payload = resp->resp_wifi_sta_enterprise_disable;

	eh_cp_feat_wifi_ext_ent_clear_ca_cert();
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();
	RPC_RET_FAIL_IF(esp_wifi_sta_enterprise_disable());

	return ESP_OK;
}

esp_err_t req_eap_set_identity(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetIdentity *req_payload = req->req_eap_set_identity;
	RpcRespEapSetIdentity *resp_payload = resp->resp_eap_set_identity;

	RPC_RET_FAIL_IF(!req_payload->identity.data || req_payload->len <= 0);
	RPC_RET_FAIL_IF((size_t)req_payload->len > req_payload->identity.len);
	const unsigned char *identity = req_payload->identity.data;
	int len = req_payload->len;

	RPC_RET_FAIL_IF(esp_eap_client_set_identity(identity, len));
	return ESP_OK;
}

esp_err_t req_eap_clear_identity(Rpc *req, Rpc *resp, void *priv_data)
{
	esp_eap_client_clear_identity();

	return ESP_OK;
}

esp_err_t req_eap_set_username(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetUsername *req_payload = req->req_eap_set_username;
	RpcRespEapSetUsername *resp_payload = resp->resp_eap_set_username;

	RPC_RET_FAIL_IF(!req_payload->username.data || req_payload->len <= 0);
	RPC_RET_FAIL_IF((size_t)req_payload->len > req_payload->username.len);
	const unsigned char *username = req_payload->username.data;
	int len = req_payload->len;

	RPC_RET_FAIL_IF(esp_eap_client_set_username(username, len));

	return ESP_OK;
}

esp_err_t req_eap_clear_username(Rpc *req, Rpc *resp, void *priv_data)
{
	esp_eap_client_clear_username();

	return ESP_OK;
}

esp_err_t req_eap_set_password(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetPassword *req_payload = req->req_eap_set_password;
	RpcRespEapSetPassword *resp_payload = resp->resp_eap_set_password;

	RPC_RET_FAIL_IF(!req_payload->password.data || req_payload->len <= 0);
	RPC_RET_FAIL_IF((size_t)req_payload->len > req_payload->password.len);
	const unsigned char *password = req_payload->password.data;
	int len = req_payload->len;

	RPC_RET_FAIL_IF(esp_eap_client_set_password(password, len));

	return ESP_OK;
}

esp_err_t req_eap_clear_password(Rpc *req, Rpc *resp, void *priv_data)
{
	esp_eap_client_clear_password();

	return ESP_OK;
}

esp_err_t req_eap_set_new_password(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetNewPassword *req_payload = req->req_eap_set_new_password;
	RpcRespEapSetNewPassword *resp_payload = resp->resp_eap_set_new_password;

	RPC_RET_FAIL_IF(!req_payload->new_password.data || req_payload->len <= 0);
	RPC_RET_FAIL_IF((size_t)req_payload->len > req_payload->new_password.len);

	RPC_RET_FAIL_IF(esp_eap_client_set_password(req_payload->new_password.data, req_payload->len));

	return ESP_OK;
}

esp_err_t req_eap_clear_new_password(Rpc *req, Rpc *resp, void *priv_data)
{
	esp_eap_client_clear_new_password();

	return ESP_OK;
}

esp_err_t req_eap_set_ca_cert(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetCaCert *req_payload = req->req_eap_set_ca_cert;
	RpcRespEapSetCaCert *resp_payload = resp->resp_eap_set_ca_cert;

	RPC_RET_FAIL_IF(!req_payload->ca_cert.data || req_payload->ca_cert_len <= 0);
	/* The host-supplied *_len must not exceed the bytes actually decoded. */
	RPC_RET_FAIL_IF((size_t)req_payload->ca_cert_len > req_payload->ca_cert.len);
	int sup_ret = 0;
	if (eh_cp_feat_wifi_ext_ent_set_ca_cert(req_payload->ca_cert.data,
			req_payload->ca_cert_len, &sup_ret) != ESP_OK) {
		return ESP_ERR_NO_MEM;
	}
	RPC_RET_FAIL_IF(sup_ret);

	return ESP_OK;
}

esp_err_t req_eap_clear_ca_cert(Rpc *req, Rpc *resp, void *priv_data)
{
	eh_cp_feat_wifi_ext_ent_clear_ca_cert();

	return ESP_OK;
}

esp_err_t req_eap_set_certificate_and_key(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetCertificateAndKey *req_payload = req->req_eap_set_certificate_and_key;
	RpcRespEapSetCertificateAndKey *resp_payload = resp->resp_eap_set_certificate_and_key;

	RPC_RET_FAIL_IF((req_payload->client_cert.data && req_payload->client_cert_len <= 0) ||
			(req_payload->client_cert_len > 0 && !req_payload->client_cert.data));
	RPC_RET_FAIL_IF((req_payload->private_key.data && req_payload->private_key_len <= 0) ||
			(req_payload->private_key_len > 0 && !req_payload->private_key.data));
	RPC_RET_FAIL_IF((req_payload->private_key_password.data && req_payload->private_key_passwd_len <= 0) ||
			(req_payload->private_key_passwd_len > 0 && !req_payload->private_key_password.data));

	/* Each host-supplied *_len must not exceed the bytes actually decoded. */
	RPC_RET_FAIL_IF((size_t)req_payload->client_cert_len > req_payload->client_cert.len);
	RPC_RET_FAIL_IF((size_t)req_payload->private_key_len > req_payload->private_key.len);
	RPC_RET_FAIL_IF((size_t)req_payload->private_key_passwd_len > req_payload->private_key_password.len);

	int sup_ret = 0;
	if (eh_cp_feat_wifi_ext_ent_set_cert_and_key(
			req_payload->client_cert.data, req_payload->client_cert_len,
			req_payload->private_key.data, req_payload->private_key_len,
			req_payload->private_key_password.data, req_payload->private_key_passwd_len,
			&sup_ret) != ESP_OK) {
		return ESP_ERR_NO_MEM;
	}
	RPC_RET_FAIL_IF(sup_ret);

	return ESP_OK;
}

esp_err_t req_eap_clear_certificate_and_key(Rpc *req, Rpc *resp, void *priv_data)
{
	eh_cp_feat_wifi_ext_ent_clear_cert_and_key();

	return ESP_OK;
}

esp_err_t req_eap_set_disable_time_check(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetDisableTimeCheck *req_payload = req->req_eap_set_disable_time_check;
	RpcRespEapSetDisableTimeCheck *resp_payload = resp->resp_eap_set_disable_time_check;

	RPC_RET_FAIL_IF(esp_eap_client_set_disable_time_check(req_payload->disable));

	return ESP_OK;
}

esp_err_t req_eap_get_disable_time_check(Rpc *req, Rpc *resp, void *priv_data)
{
	bool disable = false;

	RpcRespEapGetDisableTimeCheck *resp_payload = resp->resp_eap_get_disable_time_check;

	RPC_RET_FAIL_IF(esp_eap_client_get_disable_time_check(&disable));

	resp_payload->disable = disable;

	return ESP_OK;
}

esp_err_t req_eap_set_ttls_phase2_method(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetTtlsPhase2Method *req_payload = req->req_eap_set_ttls_phase2_method;
	RpcRespEapSetTtlsPhase2Method *resp_payload = resp->resp_eap_set_ttls_phase2_method;

	RPC_RET_FAIL_IF(esp_eap_client_set_ttls_phase2_method(req_payload->type));

	return ESP_OK;
}

esp_err_t req_eap_set_suiteb_certification(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetSuiteb192bitCertification *req_payload = req->req_eap_set_suiteb_certification;
	RpcRespEapSetSuiteb192bitCertification *resp_payload = resp->resp_eap_set_suiteb_certification;

	RPC_RET_FAIL_IF(esp_eap_client_set_suiteb_192bit_certification(req_payload->enable));

	return ESP_OK;
}

esp_err_t req_eap_set_pac_file(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetPacFile *req_payload = req->req_eap_set_pac_file;
	RpcRespEapSetPacFile *resp_payload = resp->resp_eap_set_pac_file;

	RPC_RET_FAIL_IF(!req_payload->pac_file.data || req_payload->pac_file_len <= 0);
	RPC_RET_FAIL_IF((size_t)req_payload->pac_file_len > req_payload->pac_file.len);
	const unsigned char *pac_file = req_payload->pac_file.data;
	int pac_file_len = req_payload->pac_file_len;

	RPC_RET_FAIL_IF(esp_eap_client_set_pac_file(pac_file, pac_file_len));

	return ESP_OK;
}

esp_err_t req_eap_set_fast_params(Rpc *req, Rpc *resp, void *priv_data)
{
	esp_eap_fast_config fast_config = {0};

	RpcReqEapSetFastParams *req_payload = req->req_eap_set_fast_params;
	RpcRespEapSetFastParams *resp_payload = resp->resp_eap_set_fast_params;

	/* eap_fast_config is an optional nested message; a host that omits it
	 * must get a clean error, not a NULL deref. */
	RPC_RET_FAIL_IF(!req_payload->eap_fast_config);
	fast_config.fast_provisioning = req_payload->eap_fast_config->fast_provisioning;
	fast_config.fast_max_pac_list_len = req_payload->eap_fast_config->fast_max_pac_list_len;
	fast_config.fast_pac_format_binary = req_payload->eap_fast_config->fast_pac_format_binary;

	RPC_RET_FAIL_IF(esp_eap_client_set_fast_params(fast_config));

	return ESP_OK;
}

esp_err_t req_eap_use_default_cert_bundle(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapUseDefaultCertBundle *req_payload = req->req_eap_use_default_cert_bundle;
	RpcRespEapUseDefaultCertBundle *resp_payload = resp->resp_eap_use_default_cert_bundle;

	RPC_RET_FAIL_IF(esp_eap_client_use_default_cert_bundle(req_payload->use_default_bundle));

	return ESP_OK;
}

#if EH_CP_WIFI_GOT_EAP_OKC
esp_err_t req_wifi_set_okc_support(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqWifiSetOkcSupport *req_payload = req->req_wifi_set_okc_support;

	esp_wifi_set_okc_support(req_payload->enable);
	return ESP_OK;
}

#endif
#if EH_CP_WIFI_GOT_EAP_SET_DOMAIN_NAME
esp_err_t req_eap_set_domain_name(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetDomainName *req_payload = req->req_eap_set_domain_name;
	RpcRespEapSetDomainName *resp_payload = resp->resp_eap_set_domain_name;

	/* A protobuf bytes field has no terminator, and IDF reads a C string: copy and terminate. */
	RPC_RET_FAIL_IF(!req_payload->domain_name.data || !req_payload->domain_name.len);
	char *domain_name = calloc(1, req_payload->domain_name.len + 1);
	if (!domain_name) {
		return ESP_ERR_NO_MEM;
	}
	memcpy(domain_name, req_payload->domain_name.data, req_payload->domain_name.len);
	int rc = esp_eap_client_set_domain_name(domain_name);
	free(domain_name);
	RPC_RET_FAIL_IF(rc);
	return ESP_OK;
}

#endif
#if EH_CP_WIFI_GOT_SET_EAP_METHODS
esp_err_t req_eap_set_eap_methods(Rpc *req, Rpc *resp, void *priv_data)
{
	RpcReqEapSetEapMethods *req_payload = req->req_eap_set_eap_methods;
	RpcRespEapSetEapMethods *resp_payload = resp->resp_eap_set_eap_methods;

    RPC_RET_FAIL_IF(esp_eap_client_set_eap_methods(req_payload->methods));

	return ESP_OK;
}

#endif
#endif
#endif
#endif
