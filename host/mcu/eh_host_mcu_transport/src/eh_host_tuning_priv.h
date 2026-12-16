/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* Bus side of the host run-time tuning (eh_host_tuning.h). Not public. */

#ifndef EH_HOST_TUNING_PRIV_H_
#define EH_HOST_TUNING_PRIV_H_

#include <stdint.h>

/* Queue wait in ms for one station frame of len bytes, from the STA_TX_Q tuning.
 * EH_HOST_PORT_WAIT_FOREVER when the frame must block. */
uint32_t eh_host_tuning_sta_tx_q_wait_ms(uint16_t len);

#endif /* EH_HOST_TUNING_PRIV_H_ */
