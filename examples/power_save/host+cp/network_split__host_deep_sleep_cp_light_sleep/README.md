# Power save: host deep sleep + CP light sleep

<!-- common-start -->
The lowest-power ESP-Hosted setup: the **host sleeps in deep sleep** and the **coprocessor (CP) sleeps in light sleep**. The CP keeps Wi-Fi connected while the host sleeps, and wakes the host only when the host is needed.

Example path: `examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/` ([GitHub](https://github.com/espressif/esp-hosted-mcu/tree/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep)).

<!-- common-ignore-start -->
**Contents**

- [1. Supported Platforms and Transports](#1-supported-platforms-and-transports)
- [2. What the default example does](#2-what-the-default-example-does)
- [3. Power Measurement](#3-power-measurement)
- [4. How it works](#4-how-it-works)
- [5. Set up](#5-set-up)
- [6. Customize](#6-customize)
- [7. FAQ](#7-faq)
<!-- common-ignore-stop -->

## 1. Supported Platforms and Transports

### 1.1 Supported Coprocessors

| Coprocessor | ESP32 | ESP32-C Series | ESP32-S2/S3 | ESP32-S31 |
| :----------: | :---: | :------------: | :---------: | :-------: |
| Support     | Yes   | Yes            | Yes         | Yes ¹     |

¹ ESP32-S31: supported, not tested yet.

### 1.2 Supported Host Devices

| Host Device | ESP32-P4 | ESP32-H2 | Other MCUs | Linux |
| :---------: | :------: | :------: | :--------: | :---: |
| Support     | Yes | Yes | [Yes](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/getting-started-mcu.md) | [Yes](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/getting-started-linux.md) |

### 1.3 Supported Connection buses

| Connection bus | SDIO | SPI Full-Duplex | SPI Half-Duplex | UART |
| :------------- | :--: | :-------------: | :-------------: | :--: |
| Linux host     | Yes  | Yes             | No              | No   |
| MCU host       | Yes  | Yes             | Yes             | Yes  |
## 2. What the default example does

| | Default |
|---|---|
| Host sleep | Deep sleep. You start it from the console (`host_power_save`) or the API |
| CP sleep | Light sleep, wakes for each DTIM beacon (Wi-Fi minimum modem) |
| Running mode | [Network split](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md): host and CP share one IP. The CP keeps the system connected and handles network traffic without waking the host |
| Wake-up line | One extra GPIO from the CP to the host |
| What the CP handles | Ping, ARP, keep-alive packets and its own ports (61440–65535). The host stays asleep |
| What wakes the host | TCP ports 22 and 8554, and an MQTT `wakeup-host` message. The [filter](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md#routing-decision) is customisable |
| After wake-up | The host uses the CP's link and IP at once (no reconnect, no DHCP) and runs its heavy workload |
| Automatic sleep | Your application can sleep the host at the right phase with a timer or the [API](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/power-save.md#key-apis) |

## 3. Power Measurement

Example setup: ESP32-P4 host + ESP32-C5HR8 CP. Other hosts and CPs from the tables above work too; their current differs. Config for all rows: *CP chip has PSRAM* on, SDIO, beacon 100 TU, Joulescope JS320, average current per rail.

| AP case | QA limit | This example (C5 CP) | Single-chip C5 (IDF) |
|---|:-:|:-:|:-:|
| 2.4 GHz DTIM 1 | 2.05 mA | 1.42 mA | 1.31 mA |
| 2.4 GHz DTIM 3 | 1.05 mA | 0.63 mA ¹ | 0.66 mA |
| 2.4 GHz DTIM 10 | 0.65 mA | 0.37 mA | 0.41 mA |
| 5 GHz DTIM 3 | 1.05 mA | 0.75 mA ¹ | 0.56 mA |
| 5 GHz DTIM 10 | 0.65 mA | 0.39 mA | 0.44 mA |

¹ Measured with CP light-sleep minimum CPU 12 MHz; the other rows use the 48 MHz default.

| Host | State | Current (P4 rail) |
|---|---|:-:|
| ESP32-P4 | Deep sleep | 0.016 mA |

<!-- common-ignore-start -->
Bench setup:

![Power bench: AP, C5 and P4 in an RF shield box, Joulescope on the C5 rail (option 1) or the P4 rail (option 2), on the DUT network 192.168.10.0/24; test PC on both networks; your laptop on the office LAN](image/power_bench_setup.svg)

Lowest case, 5 GHz DTIM 10 (default example, AP DTIM 10): 0.31 mA capture.

![C5 5 GHz DTIM 10](image/c5_5g_dtim10_cp_min_48mhz.svg)

Method and more data: [`power_measurements.md`](power_measurements.md).
<!-- common-ignore-stop -->

## 4. How it works

```mermaid
sequenceDiagram
    actor You
    participant Host as Host (ESP32-P4)
    participant CP as CP (ESP32-C5)
    participant AP

    Note over Host,CP: Defaults: Wi-Fi minimum modem, listen interval 3,<br/>CP light sleep Maximum
    Host->>CP: Wi-Fi power-save mode (at boot)
    You->>Host: Using cli/api<br/>sta SSID PASSWORD
    Host->>CP: Wi-Fi config + listen interval
    CP->>AP: connect
    You->>Host: Using cli/api<br/>host_power_save
    Note over Host: deep sleep
    loop idle
        Note over CP: light sleep, wakes for each DTIM beacon
        AP-->>CP: beacon
    end
    AP->>CP: incoming traffic
    alt Traffic for the host (customisable)
        CP->>Host: wake GPIO
        Note over Host: wakes and uses the CP's link
    else Traffic for the CP, or multicast/broadcast
        Note over CP: handles or drops it, host stays asleep
    end
```


<!-- common-stop -->

## 5. Set up

> [!IMPORTANT]
> **New here? Get a base example working first.** Follow **[Getting Started: MCU](../../../../docs/getting-started-mcu.md)** to wire the boards, install tools, choose a transport, and confirm the host↔co-processor handshake. The steps below only add what is specific to this example.

```text
power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/
├── cp/                  ESP coprocessor firmware
└── esp_host/            ESP-IDF MCU host app
```

Set up the tools once (from the repo root):

```bash
cd /path/to/esp_hosted
./install.sh      # install.fish for the fish shell
. ./export.sh     # . ./export.fish for the fish shell
```

### 5.1 Coprocessor

<!-- coprocessor-start -->
```bash
cd examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/cp
eh.py set-target esp32c5
# Optional, ESP32-P4 + ESP32-C5 core board only (board pins, wake-up GPIO, 32 kHz crystal). Use instead of the line above:
# eh.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.esp32c5;sdkconfig.defaults.p4-c5-core-board" set-target esp32c5
eh.py menuconfig
eh.py -p <cp_usb_serial_port> flash monitor
```

In `menuconfig`, check:

```text
Component config → ESP-Hosted → Configure coprocessor
├── CP transport → Communication bus             ← SDIO default; must match the host
└── Features → Host Power Save
     └── Host deep sleep - wakeup config
          ├── Slave out: Host wakeup GPIO        ← wire to the host wake-up GPIO
          └── Host Wakeup GPIO Level             ← must match the host

Example: CP Light Sleep on Host Deep Sleep
└── CP chip has PSRAM                            ← turn on if the CP has PSRAM (for example ESP32-C5HR8)
```
<!-- coprocessor-stop -->

### 5.2 Host

<!-- esp_host-start -->
```bash
cd examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/esp_host
eh.py set-target esp32p4
# Optional, ESP32-P4 + ESP32-C5 core board only (board pins, wake-up GPIO). Use instead of the line above:
# eh.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.esp32p4;sdkconfig.defaults.p4-c5-core-board" set-target esp32p4
eh.py menuconfig
eh.py -p <host_usb_serial_port> flash monitor
```

In `menuconfig`, check:

```text
Component config → ESP-Hosted → Configure host
├── Host transport → Communication bus           ← must match the CP
└── Features → Allow host to power save → Allow host to enter deep sleep
     ├── Host in: Host Wakeup GPIO               ← wire to the CP wake-up GPIO
     └── Host Wakeup GPIO Level                  ← must match the CP
```
<!-- esp_host-stop -->

### 5.3 Try it

1. On the host console, connect: `sta <SSID> <PASSWORD>`. Type `guide` for a walk-through of the commands.
2. Put the host to sleep: `host_power_save`.
3. From a PC on the same network, send a packet:

   ```bash
   cd esp_host/host_wakeup_demo_using_udp_packet
   ./host_wakeup_demo_using_test_packet.sh --ip <device_ip> --port 22 --protocol tcp     # host port: wakes the host
   ./host_wakeup_demo_using_test_packet.sh --ip <device_ip> --port 62000 --protocol udp  # CP port: host stays asleep
   ```

More: [`esp_host/readme_light_sleep.md`](esp_host/readme_light_sleep.md) (CP light-sleep integration), [`esp_host/readme_iperf.md`](esp_host/readme_iperf.md) (throughput).

## 6. Customize

- Lower current than the default: [FAQ 7.1](#71-how-do-i-get-lower-current-than-the-default)
- Which default settings matter for power: [FAQ 7.2](#72-which-settings-make-the-default-low-power)
- Decide what wakes the host: [FAQ 7.3](#73-can-i-decide-what-wakes-my-host)
- Wake the host on multicast or broadcast: [FAQ 7.4](#74-how-do-i-wake-the-host-on-multicast-or-broadcast-too)
- Keep the CP console while debugging: [FAQ 7.5](#75-how-do-i-keep-the-cp-console-while-debugging)
- Faster boot and host wake-up: [FAQ 7.6](#76-how-do-i-make-boot-and-host-wake-up-faster)

## 7. FAQ

### 7.1 How do I get lower current than the default?

| Change | How | Trade-off |
|---|---|---|
| Wake every listen interval instead of every DTIM beacon | Console `ps max`, and `menuconfig → Host power save example → STA listen interval` (for example 10) | CP may miss broadcast frames. Gains most when the AP's DTIM is short |
| Use a 32 kHz crystal on your own board | Add `CONFIG_RTC_CLK_SRC_EXT_CRYS=y` only if the board has the crystal on the CP | None. Without the crystal IDF uses the internal RC and logs a warning |
| Stop the PSRAM leak on a CP with PSRAM | `menuconfig → Example: CP Light Sleep on Host Deep Sleep → CP chip has PSRAM` | None. Without it the PSRAM CS pin leaks about 0.4 mA |

### 7.2 Which settings make the default low power?

They are in these files. Keep them when you copy the example.

| Side | Files |
|---|---|
| CP | [`cp/sdkconfig.defaults`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/cp/sdkconfig.defaults), [`cp/sdkconfig.defaults.esp32c5`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/cp/sdkconfig.defaults.esp32c5) (one file per target), [`cp/sdkconfig.defaults.p4-c5-core-board`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/cp/sdkconfig.defaults.p4-c5-core-board) (board) |
| Host | [`esp_host/sdkconfig.defaults`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/esp_host/sdkconfig.defaults), [`esp_host/sdkconfig.defaults.esp32p4`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/esp_host/sdkconfig.defaults.esp32p4), [`esp_host/sdkconfig.defaults.p4-c5-core-board`](https://github.com/espressif/esp-hosted-mcu/blob/main/examples/power_save/host+cp/network_split__host_deep_sleep_cp_light_sleep/esp_host/sdkconfig.defaults.p4-c5-core-board) (board) |

The settings that matter most:

| Setting | Why |
|---|---|
| Wake-up GPIO pair, same level on both sides | The only way the CP can wake the host from deep sleep |
| `ESP_HOSTED_CP_FEAT_HOST_PS_UNLOAD_BUS_WHILE_SLEEPING=y` | Releases the bus when the host sleeps. Without it the CP does not enter light sleep |
| `ESP_HOSTED_CP_LIGHT_SLEEP_POWER_MAX=y` | CP light sleep at maximum power saving |
| CP light-sleep minimum CPU 48 MHz (ESP32-C5) | Lower values make the C5 miss beacons on long sleeps |
| `ESP_WIFI_SLP_DEFAULT_MIN/MAX_ACTIVE_TIME=8/60`, `ESP_WIFI_SLP_BEACON_LOST_OPT=y` (ESP32-C5) | Shorter beacon wake window and early beacon-loss recovery |
| `ESP_PHY_MAC_BB_PD=y`, `ESP_WIFI_ENHANCED_LIGHT_SLEEP=y`, `PM_DFS_INIT_AUTO=y` (ESP32-C5) | Powers down the radio MAC/baseband in sleep; power management starts at boot |
| `ESP_CONSOLE_SECONDARY_NONE=y` (ESP32-C5) | A USB-Serial-JTAG console keeps a clock on and stops light sleep |
| `RTC_CLK_SRC_EXT_CRYS=y` (core board) | Uses the board's 32 kHz crystal for accurate sleep timing |

### 7.3 Can I decide what wakes my host?

Yes. With [network split](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md), the CP checks every received packet and decides: CP handles it, host gets it (wakes the host if asleep), or drop. See the [routing decision](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md#routing-decision).

| To wake the host on… | Change (CP `menuconfig`) |
|---|---|
| Other TCP or UDP ports | `ESP_HOSTED_HOST_TCP_DST_PORTS` (default `"22,8554"`), `ESP_HOSTED_HOST_UDP_DST_PORTS` |
| An MQTT message | Send `wakeup-host` from the broker (source port 1883). [Wake-on-MQTT](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md#wake-on-mqtt) |
| Multicast or broadcast | See FAQ 7.4 |
| Your own rule | Change `eh_cp_feat_nw_split_filter_packet()` on the CP. [Code reference](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md#code-reference) |

Host and CP port ranges must match and must not overlap. See [defaults](https://github.com/espressif/esp-hosted-mcu/blob/main/docs/features/network-split.md#defaults-this-repo).

### 7.4 How do I wake the host on multicast or broadcast too?

CP `menuconfig → ESP-Hosted → Configure coprocessor → Features → Host Power Save → Do not wake the host for multicast or broadcast IP` → off. Trade-off: more host wake-ups.

### 7.5 How do I keep the CP console while debugging?

`menuconfig → Example: CP Light Sleep on Host Deep Sleep → CP Light Sleep Power Management → Minimum`. Trade-off: higher current.

### 7.6 How do I make boot and host wake-up faster?

None of these are defaults. Add the ones you need to the CP or host `sdkconfig.defaults`.

| Change | Side | Saves | Trade-off |
|---|---|---|---|
| `CONFIG_SPIRAM_MEMTEST=n` | CP (with PSRAM) | 1.8 s per CP boot (8 MB) | PSRAM faults are not found at boot |
| `CONFIG_SPIRAM_MEMTEST=n` | Host (with PSRAM) | 0.9 s per boot and per wake (32 MB) | Same |
| `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP=y` | Host | 0.14 s per wake | App image is not checked on wake from deep sleep |
| `CONFIG_BOOTLOADER_LOG_LEVEL_ERROR=y`, `CONFIG_LOG_DEFAULT_LEVEL_WARN=y` | CP | 0.6 s per CP boot | Boot and info logs are not printed |

Measured times (median of 3, ESP32-P4 v1.3 host + ESP32-C5HR8 CP, SPI full-duplex):

| Case | Default | With the changes above |
|---|---|---|
| CP boot, until the host sees the CP ready | 3.53 s | 1.12 s |
| Host boot with host PSRAM, until the console is ready | 4.56 s | 3.67 s |
| Host wake with host PSRAM, from host start until it has its IP | 1.62 s | 0.76 s |

- Host boot is mostly the CP: the host resets the CP and waits about 2.3 s for it. Without host PSRAM, host boot is 3.47 s.
- On wake the host keeps the CP's Wi-Fi link and IP. It does not reset the CP, reconnect or run DHCP, so wake is much shorter than boot.
