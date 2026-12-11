/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once
#include "freertos/FreeRTOS.h"
#define xSemaphoreCreateMutex()  ((SemaphoreHandle_t)0)
#define xSemaphoreTake(m, t)     ((void)(m), (void)(t), 1)
#define xSemaphoreGive(m)        ((void)(m), 1)
