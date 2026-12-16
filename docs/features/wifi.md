# Wi-Fi

[Home](../../README.md) · [Getting Started: Linux](../getting-started-linux.md) · [Getting Started: MCU](../getting-started-mcu.md) · [Troubleshooting](../troubleshooting.md)

Wi-Fi is the core of ESP-Hosted: the co-processor owns the radio, and your host application uses it as if the radio were local. API calls and network data travel across the transport link, so a host with no Wi-Fi hardware gains a full station and SoftAP.

---

## Host support

| Linux host | MCU host |
| :---: | :---: |
| Yes | Yes |

**Supported modes:** Station, SoftAP, AP+STA, and Scan (with connect / disconnect).

---

## How it works

A Wi-Fi API call from your application is turned into a *Hosted Call*, transported to the co-processor, and replayed there against the real ESP-IDF Wi-Fi library. The response — and any network data — is packaged as a *Hosted Response* and sent back. For plain network data, ESP-Hosted does no conversion; it just adds its transport header and forwards the frame.

```mermaid
flowchart LR
    A[Host app] -->|esp_wifi_xxx| B[ESP-Hosted / Wi-Fi Remote]
    B -->|SPI / SDIO / UART| C[Co-processor]
    C --> D[ESP-IDF Wi-Fi + radio]
    D -->|response / data| B --> A
```

> [!NOTE]
> On an MCU host the split is transparent — `esp_wifi_*()` behaves as if the radio were on-chip. On a **Linux host**, Wi-Fi control flows through the ESP-Hosted **RPC control path** from your example app; ESP-Hosted does **not** present a native `wlan0` to the kernel by default, so `wpa_supplicant` / NetworkManager are not the primary interface.

For the full call-flow and header details, see the [Wi-Fi Design](../design/wifi.md) page.

---

## Enable / disable

Wi-Fi is the primary function of ESP-Hosted and is **enabled by default** — no extra config. On an MCU host the Wi-Fi Remote layer provides the control path, so you just call the standard `esp_wifi_*()` APIs after `esp_hosted_init()`; on Linux, scan / connect / SoftAP run through the RPC calls in the `c_app` or `py_app`. There is no meaningful "off" switch — it is the core capability on most setups. The only hard requirement is a Wi-Fi-capable co-processor (C6/C5/C3/C2/S2/S3/ESP32…); chips with no Wi-Fi (H2/H4) cannot serve it — see [supported co-processors](../getting-started-mcu.md#supported-esp-co-processors).

---

## When the link is slower than the application (MCU host)

The host puts each station frame in the SDIO TX queue. When the Wi-Fi link sends slower than the application (weak signal, congested channel), the queue becomes full. Select what a send does then, at run time, with `eh_host_set_tuning()` (compat `esp_hosted_set_tuning()`):

| Preset | When the TX queue is full | Use it for |
| :--- | :--- | :--- |
| `STA_TX_BLOCKING()` (default) | The send waits for space. No frame is lost. Received traffic also slows down while the send waits | TCP, bulk transfer |
| `STA_TX_REALTIME()` | A packet longer than 256 bytes fails at once: UDP `sendto()` returns -1 with `errno` `ENOMEM` (as ESP-IDF Wi-Fi). TCP gets no error and sends the segment again. Shorter packets (TCP ACK, ping reply, RTCP) wait as with BLOCKING | Live audio and video over UDP: lower the bitrate when `sendto()` fails |

When `sendto()` fails with `ENOMEM`, wait before the next send (for example one FreeRTOS tick) instead of sending again at once. A sender that loops without a wait takes the CPU from other tasks: in a bench test with a high-priority sender, the host RPC round trip (p95) went from about 10 ms to 40-100 ms.

```c
#include "esp_hosted.h"

eh_host_tuning_t t = { .sta_tx_q = STA_TX_REALTIME() };
esp_hosted_set_tuning(STA_TX_Q, &t);
/* ... */
esp_hosted_clear_tuning(STA_TX_Q);      /* back to the default */
```

To change only one value, start from a preset and set the field: `enqueue_timeout_ms` (how long a packet waits before the send fails) and `block_small_pkt_len` (packets of this length or shorter always wait). To change the boot default without code, enable `Enable station TX queue tuning` in `menuconfig` under Host core → Tuning (`ESP_HOSTED_HOST_STA_TX_Q_TUNING`); its defaults are those of `STA_TX_REALTIME()`. The API still changes it at run time, and `esp_hosted_clear_tuning()` goes back to the `menuconfig` value. The setting stays in RAM until the host reboots; a co-processor reset does not change it. Only the SDIO transport has it now; other transports return `ESP_ERR_NOT_SUPPORTED`. With `ESP_HOSTED_HOST_PKT_STATS`, `in_fail` in the `STA TX` stats line counts the sends that failed. See `eh_host_tuning.h`.

---

## Start here

- [Wi-Fi Station](../../examples/wifi/sta/README.md) — connect to an access point; the best first example on either host.

---

## See also

- [Wi-Fi Design](../design/wifi.md) — call flow and internals.
- [Network Split](network-split.md) — keep the connection alive on the co-processor while the host sleeps.
- [Getting Started: MCU](../getting-started-mcu.md)
