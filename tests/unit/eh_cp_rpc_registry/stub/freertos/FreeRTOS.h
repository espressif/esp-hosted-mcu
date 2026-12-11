/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* No scheduler: the registry lock is off until eh_cp_rpc_registries_init(). */
#pragma once
#include <stdint.h>
typedef void *SemaphoreHandle_t;
#define portMAX_DELAY 0xffffffffu
