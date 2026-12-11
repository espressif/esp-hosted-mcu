# Performance Tuning

[Home](../../README.md) · [Getting Started: Linux](../getting-started-linux.md) · [Getting Started: MCU](../getting-started-mcu.md) · [Troubleshooting](../troubleshooting.md)

A quick reference for squeezing throughput out of ESP-Hosted across co-processor chips and transports. Throughput scales with the bus you pick: **SDIO > SPI-HD > SPI-FD > UART**. Choose the fastest bus your hardware and chip support, then apply the per-chip Wi-Fi and TCP/IP tuning below.

> [!NOTE]
> Adjust every value to your host and co-processor memory budget. These figures may shift as more testing surfaces better numbers.

---

## 1. Quick start — high-performance config

Add the block for your co-processor to the host's `sdkconfig.defaults.esp32XX` file.

**Throughput test conditions:**

- **raw** — data pushed sender→receiver over the transport.
- **iPerf** — used to measure TCP and UDP throughput.

The reference setup (ESP32-P4 host paired with the co-processor under test, connected to an AP, iperf run against a backend PC):

```mermaid
flowchart TB
    ipAP["192.168.1.1"]:::ip
    ipP4["192.168.1.2"]:::ip
    ipHost["192.168.1.88 · test<br/>10.0.0.1 · control"]:::ip
    ipDev["10.0.0.2"]:::ip

    subgraph SB["Shield Box"]
        AP["AP / Router"]

        subgraph EVB["ESP32-P4-Function-EV-Board 1.2+"]
            direction LR
            C6["ESP32-C6<br/>Wi-Fi slave"]
            P4["ESP32-P4<br/>iperf app"]
            C6 ---|"SDIO"| P4
        end

        AP -.-|"Wi-Fi"| C6
        HOST["AP-backend<br/>iperf host"]
        AP ===|"LAN cable"| HOST
        P4 ---|"USB / UART"| HOST
    end

    DEV["Dev machine"]
    HOST ---|"control"| DEV

    ipAP -.- AP
    ipP4 -.- P4
    ipHost -.- HOST
    ipDev -.- DEV

    style SB fill:#fff7ec,stroke:#e8a33d,color:#333
    style EVB fill:#efeaf8,stroke:#8a7bbd,color:#333
    classDef node fill:#ffffff,stroke:#99aabb,color:#111
    classDef ip fill:none,stroke:none,color:#555
    class AP,C6,P4,HOST,DEV node

    linkStyle 0 stroke:#e8762d,stroke-width:2.5px
    linkStyle 1 stroke:#e8762d,stroke-width:2.5px
    linkStyle 2 stroke:#e8762d,stroke-width:2.5px
    linkStyle 3 stroke:#888888,stroke-width:1.5px,stroke-dasharray:5
    linkStyle 4 stroke:#0e9488,stroke-width:2px
    linkStyle 5 stroke:#cccccc,stroke-width:1px,stroke-dasharray:2 2
    linkStyle 6 stroke:#cccccc,stroke-width:1px,stroke-dasharray:2 2
    linkStyle 7 stroke:#cccccc,stroke-width:1px,stroke-dasharray:2 2
    linkStyle 8 stroke:#cccccc,stroke-width:1px,stroke-dasharray:2 2
```

> [!NOTE]
> The diagram shows the router and ESP board inside a shield box. The numbers below were taken in an *open-air* setup, without a shield box.

### 1.1 ESP32-C6 as co-processor

```ini
### sdkconfig for ESP32-P4 + C6 as co-processor

# Let P4 know, C6 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32C6=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32C6=y

# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=16
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=64
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=64
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=32
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=32

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=65534
CONFIG_LWIP_TCP_WND_DEFAULT=65534
CONFIG_LWIP_TCP_RECVMBOX_SIZE=64
CONFIG_LWIP_UDP_RECVMBOX_SIZE=64
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=64
CONFIG_LWIP_TCP_SACK_OUT=y
```

SDIO transport, 4-bit, 40 MHz, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C6 | 72 |
| Raw | C6 to P4 | 80 |
| iPerf, TCP | P4 to Test PC | 32 |
| iPerf, UDP | P4 to Test PC | 50 |
| iPerf, TCP | Test PC to P4 | 30 |
| iPerf, UDP | Test PC to P4 | 49 |

UART transport on the ESP32-P4 Function EV board with the on-board C6, 2.4 GHz network, over the air. The UART uses the SDIO D0 and D1 lines: set `CONFIG_ESP_HOSTED_P4_DEV_BOARD_FUNC_BOARD=y` on both sides.

| Transport | Raw P4 to C6 | Raw C6 to P4 | TCP P4 to Test PC | UDP P4 to Test PC | TCP Test PC to P4 | UDP Test PC to P4 |
|---|--:|--:|--:|--:|--:|--:|
| UART, 4 Mbaud | 3.2 | 3.1 | 2.6 | 3.1 | 2.9 | 3.1 |
| UART, 5 Mbaud | 4.0 | 3.9 | 3.1 | 3.9 | 3.5 | 3.8 |
| UART, 8 Mbaud | 6.3 | 6.2 | 4.8 | 6.2 | 5.5 | 6.1 |
| UART, 10 Mbaud | 7.9 | 7.7 | 6.4 | 7.7 | 6.5 | 7.5 |
| UART, 16 Mbaud | 12.7 | 12.3 | 9.5 | 12.3 | 9.6 | 11.8 |

- ESP-IDF master (7461c076fe), 120 s per direction. No raw frames were lost, with the IDLE1 task watchdog check on.
- Above 5 Mbaud is outside the SoC specification; it was tested on this board only.

### 1.2 ESP32-C5 as co-processor

```ini
### sdkconfig for ESP32-P4 + C5 as co-processor

# Let P4 know, C5 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32C5=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32C5=y

# Optional PCB selection: Uncomment if you are using Pre designed PCB P4_C5_CORE_BOARD (to use correct GPIOs on that PCB)
# CONFIG_ESP_HOSTED_P4_C5_CORE_BOARD=y

# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=10
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=32
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=32
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=32
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=16

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=11520
CONFIG_LWIP_TCP_WND_DEFAULT=32768
CONFIG_LWIP_TCP_RECVMBOX_SIZE=48
CONFIG_LWIP_UDP_RECVMBOX_SIZE=48
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=48

CONFIG_LWIP_TCP_SACK_OUT=y
```

SDIO transport, 4-bit, 40 MHz, 5 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C5 | 72 |
| Raw | C5 to P4 | 81 |
| iPerf, TCP | P4 to Test PC | 23 |
| iPerf, UDP | P4 to Test PC | 67 |
| iPerf, TCP | Test PC to P4 | 32 |
| iPerf, UDP | Test PC to P4 | 68 |

UART transport, 921600 baud, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C5 | 0.74 |
| Raw | C5 to P4 | 0.74 |
| iPerf, TCP | P4 to Test PC | 0.71 |
| iPerf, UDP | P4 to Test PC | 0.71 |
| iPerf, TCP | Test PC to P4 | 0.65 |
| iPerf, UDP | Test PC to P4 | 0.70 |

UART transport, 5 Mbaud, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C5 | &lt;TBD&gt; |
| Raw | C5 to P4 | &lt;TBD&gt; |
| iPerf, TCP | P4 to Test PC | 3.82 |
| iPerf, UDP | P4 to Test PC | 3.86 |
| iPerf, TCP | Test PC to P4 | 3.66 |
| iPerf, UDP | Test PC to P4 | 3.73 |

UART transport, 8 Mbaud, 2.4 GHz network, over the air (outside the SoC specification, maximum 5 Mbaud; tested on the P4-C5 core board):

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C5 | 6.34 |
| Raw | C5 to P4 | 6.26 |
| iPerf, TCP | P4 to Test PC | 5.78 |
| iPerf, UDP | P4 to Test PC | 6.12 |
| iPerf, TCP | Test PC to P4 | 5.75 |
| iPerf, UDP | Test PC to P4 | 6.11 |

### 1.3 ESP32-C61 as co-processor

```ini
### sdkconfig for ESP32-P4 + C61 as co-processor

# Let P4 know, C61 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32C61=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32C61=y

# Optional PCB selection: Uncomment if you are using Pre designed PCB P4_C61_CORE_BOARD (to use correct GPIOs on that PCB)
# CONFIG_ESP_HOSTED_P4_C61_CORE_BOARD=y

# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=10
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=16
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=16
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=16
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=16

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=12930
CONFIG_LWIP_TCP_WND_DEFAULT=22488
CONFIG_LWIP_TCP_RECVMBOX_SIZE=48
CONFIG_LWIP_UDP_RECVMBOX_SIZE=64
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=48
CONFIG_LWIP_IP_REASS_MAX_PBUFS=15

CONFIG_LWIP_TCP_SACK_OUT=y

CONFIG_LWIP_TCPIP_CORE_LOCKING=y
CONFIG_LWIP_TCPIP_CORE_LOCKING_INPUT=y
```

SPI-FD transport, 40 MHz, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C61 | 25 |
| Raw | C61 to P4 | 26 |
| iPerf, TCP | P4 to Test PC | 12 |
| iPerf, UDP | P4 to Test PC | 18 |
| iPerf, TCP | Test PC to P4 | 15 |
| iPerf, UDP | Test PC to P4 | 23 |

### 1.4 ESP32-C2 as co-processor

```ini
# Let P4 know, C2 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32C2=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32C2=y

### sdkconfig for ESP32-P4 + C2 as co-processor
# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=10
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=32
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=32
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=6
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=6

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=16384
CONFIG_LWIP_TCP_WND_DEFAULT=32768
CONFIG_LWIP_TCP_RECVMBOX_SIZE=20
CONFIG_LWIP_UDP_RECVMBOX_SIZE=20
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=20

CONFIG_LWIP_TCP_SACK_OUT=y
```

SPI-FD transport, 40 MHz, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C2 | 25 |
| Raw | C2 to P4 | 26 |
| iPerf, TCP | P4 to Test PC | 12 |
| iPerf, UDP | P4 to Test PC | 18 |
| iPerf, TCP | Test PC to P4 | 13 |
| iPerf, UDP | Test PC to P4 | 15 |

### 1.5 ESP32-S2 as co-processor

```ini
### sdkconfig for ESP32-P4 + S2 as co-processor

# Let P4 know, S2 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32S2=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32S2=y

# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=8
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=24
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=24
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=16
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=16

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=17280
CONFIG_LWIP_TCP_WND_DEFAULT=28000
CONFIG_LWIP_TCP_RECVMBOX_SIZE=32
CONFIG_LWIP_UDP_RECVMBOX_SIZE=32
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=32

CONFIG_LWIP_TCP_SACK_OUT=y
```

SPI-FD transport, 40 MHz, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to S2 | 25 |
| Raw | S2 to P4 | 26 |
| iPerf, TCP | P4 to Test PC | 8 |
| iPerf, UDP | P4 to Test PC | 11 |
| iPerf, TCP | Test PC to P4 | 12 |
| iPerf, UDP | Test PC to P4 | 15 |

### 1.6 ESP32-C3 as co-processor

```ini
### sdkconfig for ESP32-P4 + C3 as co-processor

# Let P4 know, C3 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32C3=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32C3=y

# Wi-Fi Performance
CONFIG_WIFI_RMT_STATIC_RX_BUFFER_NUM=20
CONFIG_WIFI_RMT_DYNAMIC_RX_BUFFER_NUM=40
CONFIG_WIFI_RMT_DYNAMIC_TX_BUFFER_NUM=40
CONFIG_WIFI_RMT_AMPDU_TX_ENABLED=y
CONFIG_WIFI_RMT_TX_BA_WIN=32
CONFIG_WIFI_RMT_AMPDU_RX_ENABLED=y
CONFIG_WIFI_RMT_RX_BA_WIN=32

# TCP/IP Performance
CONFIG_LWIP_TCP_SND_BUF_DEFAULT=40960
CONFIG_LWIP_TCP_WND_DEFAULT=40960
CONFIG_LWIP_TCP_RECVMBOX_SIZE=64
CONFIG_LWIP_UDP_RECVMBOX_SIZE=64
CONFIG_LWIP_TCPIP_RECVMBOX_SIZE=64
```

SPI-FD transport, 40 MHz, 2.4 GHz network, over the air:

| Type | Direction | MBits/s |
|------------|---------------|--------:|
| Raw | P4 to C3 | 26 |
| Raw | C3 to P4 | 26 |
| iPerf, TCP | P4 to Test PC | 19 |
| iPerf, UDP | P4 to Test PC | 25 |
| iPerf, TCP | Test PC to P4 | 18 |
| iPerf, UDP | Test PC to P4 | 20 |

---

### 1.7 ESP32-S31 as co-processor

```ini
### sdkconfig for ESP32-P4 + S31 as co-processor

# Let P4 know, S31 is attached as slave
CONFIG_SLAVE_IDF_TARGET_ESP32S31=y
CONFIG_ESP_HOSTED_CP_TARGET_ESP32S31=y

# S31 test board wired to the P4-Function-EV-Board J1 header (set on both sides)
CONFIG_ESP_HOSTED_S31_DEV_BOARD=y
```

Use the Wi-Fi and TCP/IP settings of [1.3](#13-esp32-c61-as-co-processor). ESP32-P4 rev v1.0 host, SPI at 40 MHz, 2.4 GHz network, over the air:

| Transport | Raw P4 to S31 | Raw S31 to P4 | TCP P4 to Test PC | UDP P4 to Test PC | TCP Test PC to P4 | UDP Test PC to P4 |
|---|--:|--:|--:|--:|--:|--:|
| SPI-FD | 29 | 27 | 23 | 29 | 20 | 20 |
| SPI-HD, 1 line | 24 | 24 | 20 | 23 | 16 | 19 |
| SPI-HD, 2 lines | 34 | 35 | 26 | 32 | 22 | 26 |
| SPI-HD, 4 lines | 44 | 45 | 31 | 41 | 25 | 31 |
| UART, 4 Mbaud | 3.2 | 3.1 | 3.0 | 3.1 | 2.9 | 2.9 |
| UART, 5 Mbaud | 3.9 | 3.9 | 3.8 | 3.9 | 3.6 | 3.6 |
| UART, 8 Mbaud | 6.3 | 6.3 | 5.9 | 6.2 | 5.6 | 5.7 |
| UART, 10 Mbaud | 7.9 | 7.8 | 7.6 | 7.7 | 7.1 | 7.1 |
| UART, 16 Mbaud | 12.6 | 12.4 | 12.1 | 12.3 | 10.7 | 11.1 |

- The SPI-FD TCP values were measured with `CONFIG_LWIP_TCPIP_CORE_LOCKING_INPUT=n`.
- UART: no raw frames were lost. Above 5 Mbaud is outside the SoC specification; it was tested on this board only. For the raw runs at 5 Mbaud and higher, `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=n` on the host: the raw TP TX task starves IDLE1, and the task watchdog print stalls UART TX. The likely cause is the ESP-IDF UART busy-wait in [2.4](#24-uart-lowest-performance).
- UART UDP offered load was about 0.8 × baud.

---

## 2. Transport optimization

Throughput ranks **SDIO > SPI-HD > SPI-FD > UART**. Tune the transport you chose.

### 2.1 SDIO (highest performance)

- **Clock speed:** start at 20 MHz, optimize up to 50 MHz.
- **Bus width:** use 4-bit mode.
- **Hardware:** PCB with controlled impedance, external pull-ups (51 kΩ).
- **Checksum:** optional (SDIO hardware handles verification).

```ini
CONFIG_ESP_HOSTED_SDIO_CLOCK_FREQ_KHZ=40000
CONFIG_ESP_HOSTED_SDIO_BUS_WIDTH=4
```

> [!NOTE]
> See [MCU host packet buffers](sdio.md#mcu-host-packet-buffers) for the trade-off between per-frame DMA allocation and a reserved SDIO mempool.

### 2.2 SPI Full-Duplex

- **Clock speed:** ESP32 ≤ 10 MHz, others ≤ 40 MHz.
- **Hardware:** use `IO_MUX` pins, short traces (≤ 10 cm for jumpers).
- **Checksum:** mandatory (SPI hardware lacks error detection).

```ini
CONFIG_ESP_HOSTED_SPI_CLK_FREQ=40
```

### 2.3 SPI Half-Duplex

- **Data lines:** use 4-line (Quad SPI) mode.
- Same optimizations as SPI Full-Duplex apply; see the SPI Half-Duplex design page for the protocol detail.

### 2.4 UART (lowest performance)

- **Baud rate:** up to 5 Mbaud, the ESP32-P4 and ESP32-C5 maximum. Kconfig accepts up to 8 Mbaud, which is outside the SoC specification. Higher rates lose frames: see [UART timing budget](uart.md#timing-budget). Use 921600 for jumper wires.
- **ESP-IDF:** v5.4.4, v5.5.2 to v5.5.5 and v6.0.1 to v6.1.1 busy-wait in `uart_write_bytes()` when the TX ring buffer is full ([esp-idf#19203](https://github.com/espressif/esp-idf/issues/19203)). The sending task starves lower-priority tasks and can trip the task watchdog. ESP-IDF master has the fix ([2fae42b0f2d](https://github.com/espressif/esp-idf/commit/2fae42b0f2d)).
- **ISR placement:** the co-processor UART ISR must be in IRAM (`CONFIG_UART_ISR_IN_IRAM`). The UART transport selects it.
- **Best for:** low-throughput applications and debugging.
- **Measured values:** see [ESP32-C5 as co-processor](#12-esp32-c5-as-co-processor).

---

## 3. Memory optimization

Trim the footprint for constrained hosts:

```ini
# Reduce queue sizes
CONFIG_ESP_HOSTED_SDIO_TX_Q_SIZE=10    # Default: 20
CONFIG_ESP_HOSTED_SDIO_RX_Q_SIZE=10    # Default: 20
# One RX staging buffer instead of two (lower peak RX rate)
CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_SLOTS=1
```

- Disable features you do not use (e.g. Bluetooth).
- Use external RAM for more headroom (PSRAM is supported).
- Apply the [ESP-IDF internal-RAM optimization tricks](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/performance/ram-usage.html).

### 3.1 Coprocessor image size

`coprocessor/sdkconfig.defaults.min_flash` builds the smallest coprocessor image. Add it after the example's own defaults:

```sh
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;<esp_hosted>/coprocessor/sdkconfig.defaults.min_flash" build
```

| profile | settings | `examples/wifi/sta/cp`, ESP32-C5, app binary |
|---|---|---|
| default | protobuf-c codec, -O2, INFO logs, asserts on | 1170704 B |
| nanopb | `CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB=y` | 1075104 B (−8.2 %) |
| min_flash | nanopb, `-Os`, WARN logs, silent asserts | 907296 B (−22.5 %) |

Measured with ESP-IDF v6.2 development (bdc0746c657). Trade-offs:
- nanopb: same wire format. It rejects requests with fields longer than the IDF field (the host call returns `ESP_ERR_NOT_SUPPORTED`), and it uses about 0.5 KB more heap per request.
- `-Os`: slower code. RPC latency and throughput with `-Os` are not measured yet.
- Silent asserts: a failed assert resets without file and line, so field logs are harder to read.
- WARN logs: INFO lines, such as connection and RPC traces, are not printed.

---

## 4. Hardware guidelines

### 4.1 Critical requirements

1. **Signal integrity:** PCB for production; jumpers only for prototyping.
2. **Power supply:** stable 3.3 V, proper decoupling capacitors.
3. **Trace length:** match lengths, especially clock vs data.
4. **Pull-ups:** required for SDIO (51 kΩ) on CMD, D0–D3.

### 4.2 PCB design checklist

- [] Equal trace lengths for communication signals.
- [] Ground plane for signal stability.
- [] Controlled-impedance traces (50 Ω typical).
- [] Series termination resistors for high-speed signals.
- [] Extra GPIOs reserved for future features (deep sleep, etc.).

### 4.3 Development workflow

1. **Proof of concept:** start with jumper wires, low clock speeds.
2. **Incremental optimization:** raise the transport clock step by step.
3. **Hardware validation:** move to PCB for final validation.
4. **Performance tuning:** optimize buffers and configurations.
5. **Disable features:** switch off any unused ESP-IDF or ESP-Hosted components for more memory.

> [!IMPORTANT]
> Verify raw transport throughput before layering networking on top — a flaky bus looks like a broken feature.
