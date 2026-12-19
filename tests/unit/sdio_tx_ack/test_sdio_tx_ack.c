/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/* eh_sdio_tx_ack.h: only pure IPv4 TCP ACKs are batched, and no input can read past the frame. */
#include "eh_sdio_tx_ack.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void frame(uint8_t *p) {
    memset(p, 0, 256); p[12]=8; p[14]=0x45; p[17]=40;
    p[23]=6; p[46]=0x50; p[47]=0x10;
}
int main(void) {
    uint8_t p[256]; frame(p);
    assert(eh_sdio_tx_is_ipv4_ack(p,54));
    assert(eh_sdio_tx_is_ipv4_ack(p,60));
    assert(!eh_sdio_tx_is_ipv4_ack(NULL,54));
    for(size_t n=0;n<54;n++) assert(!eh_sdio_tx_is_ipv4_ack(p,n));
    for(int flag=0;flag<256;flag++) {p[47]=flag; assert(eh_sdio_tx_is_ipv4_ack(p,54)==(flag==16));}
    frame(p); p[17]=41; assert(!eh_sdio_tx_is_ipv4_ack(p,55));
    frame(p); p[20]=0x20; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[21]=1; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[20]=0x40; assert(eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[12]=0x86; p[13]=0xdd; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[12]=0x81; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[17]=52; p[46]=0x80; assert(eh_sdio_tx_is_ipv4_ack(p,66));
    frame(p); p[46]=0x51; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[23]=17; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    frame(p); p[14]=0x4f; assert(!eh_sdio_tx_is_ipv4_ack(p,54));
    uint32_t x=123456789;
    for (int k=0;k<100000;k++) {
        size_t n=k%257; uint8_t f[n ? n : 1];
        for(size_t i=0;i<n;i++){x=x*1664525u+1013904223u; f[i]=x>>24;}
        if(n>=14){f[12]=8;f[13]=0;}
        if(n>=34){f[14]=0x45;f[23]=6;}
        (void)eh_sdio_tx_is_ipv4_ack(f,n);
    }
    puts("all passed: ACK classifier, 100000 malformed-frame inputs");
}
