/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Private to eh_host_core sources (incl. per-port reconfigure TUs). */

#ifndef EH_HOST_CORE_INTERNAL_H_
#define EH_HOST_CORE_INTERNAL_H_

#include <stdint.h>
#include "eh_host_port_master_config.h"

#define EH_HOST_CONNECT_DOER_TIMEOUT_MS \
    ((uint32_t)EH_HOST_PORT_CP_BRINGUP_TIMEOUT_MS)

/* Cross-port floor: without it, Linux's 0 default makes every waiter -ETIMEDOUT. */
#define EH_HOST_CONNECT_WAITER_FLOOR_MS 5000u
#define EH_HOST_CONNECT_WAITER_TIMEOUT_MS \
    ((EH_HOST_CONNECT_DOER_TIMEOUT_MS > EH_HOST_CONNECT_WAITER_FLOOR_MS) \
        ? EH_HOST_CONNECT_DOER_TIMEOUT_MS \
        : EH_HOST_CONNECT_WAITER_FLOOR_MS)

/* Feature auto-init after the CP's INIT (MCU: own task), as long as a waiter waits. */
#define EH_HOST_FEAT_INIT_WAIT_MS EH_HOST_CONNECT_WAITER_TIMEOUT_MS

#endif /* EH_HOST_CORE_INTERNAL_H_ */
