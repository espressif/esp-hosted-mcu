/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Conservative classifier: ordinary untagged IPv4/TCP ACK, no payload,
 * no fragmentation or extra TCP flags. Ethernet padding is allowed.
 * Every unrecognized frame keeps the original latency bypass. */
static inline bool eh_sdio_tx_is_ipv4_ack(const uint8_t *p, size_t n)
{
    if (!p || n < 54 || n > 256 || p[12] != 0x08 || p[13] != 0x00)
        return false;
    const uint8_t *ip = p + 14;
    size_t ihl = (ip[0] & 15u) * 4u;
    size_t total = ((size_t)ip[2] << 8) | ip[3];
    if ((ip[0] >> 4) != 4 || ihl < 20 || total < ihl + 20 ||
        total > n - 14 || ip[9] != 6 || (ip[6] & 0x3f) || ip[7])
        return false;
    const uint8_t *tcp = ip + ihl;
    size_t thl = (tcp[12] >> 4) * 4u;
    return thl >= 20 && thl == total - ihl &&
           (tcp[12] & 15u) == 0 && tcp[13] == 0x10;
}
