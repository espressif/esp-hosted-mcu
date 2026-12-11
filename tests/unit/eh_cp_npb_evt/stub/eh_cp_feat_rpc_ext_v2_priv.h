/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* The part of the protobuf-c private header that the nanopb event file uses. */
#pragma once
#include <stddef.h>
#include <stdint.h>
typedef struct {
	uint32_t msg_id;
	const uint8_t *data;
	size_t len;
} eh_cp_custom_evt_t;
