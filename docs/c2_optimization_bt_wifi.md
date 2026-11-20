# ESP-Hosted Optimization Guide for ESP32-C2 with Bluetooth and Wi-Fi Enabled

<details>
<summary>Table of Contents</summary>

1. [Introduction](#1-introduction)

2. [Optimizations for the ESP32-C2 Co-processor](#2-optimizations-for-the-esp32-c2-co-processor)

	2.1 [Using the provided `sdkconfig.defaults.esp32c2-BtEnable`](#21-using-the-provided-sdkconfigdefaultsesp32c2-btenable)

	2.2 [Manually setting up via Kconfig](#22-manually-setting-up-via-kconfig)

3. [Optimizations for the ESP32-P4 Host](#3-optimizations-for-the-esp32-p4-host)

4.  [Wi-Fi Performance](#4-wi-fi-performance)

5.  [References](#5-references)

</details>

## 1 Introduction

The ESP32-C2 (ESP8684) comes with 256K of SRAM. Due to the small RAM size, by default, ESP-Hosted runs on the ESP32-C2 with only Wi-Fi enabled.

It is possible to get Bluetooth (BLE) and Wi-Fi to run on the ESP32-C2 with ESP-Hosted, but it requires memory optimizations. The optimizations will reduce the number of buffers ESP-Hosted and Wi-Fi use to allow Bluetooth to operate, and also move some software components from IRAM to FLASH.

> [!NOTE]
> These memory optimizations will reduce the performance of Wi-Fi, compared to running Wi-Fi only using the standard ESP32-C2 configuration.

As an example, an ESP32-C2 co-processor connected to a ESP32-P4 host with SPI-Full Duplex is used. **Adjust as required for your configuration.**

These optimizations are done on both the ESP32-C2 co-processor and the host.

With these optimizations, the ESP32-C2 can build and run while running both Bluetooth and Wi-Fi connections.

**These optimizations are not final. They enable the ESP32-C2 to run without encountering memory issues.**

The optimizations are done based on the [ESP Memory Usage Optimization document](https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/advanced-development/performance/reduce-ram-usage.html#memory-usage-comparison) and this [sample `sdkconfig` optimizations](https://github.com/Jacques-Zhao/ble_wifi_mbetlds_mem_opt_demo/blob/main/sdkconfig.defaults.opt.1). View the document and sample `sdkconfig` for further optimization options.

## 2 Optimizations for the ESP32-C2 Co-processor

There are two ways you can set the configuration for the ESP32-C2: using the provided `sdkconfig.defaults.esp32c2-BtEnable`, or by using `menuconfig`.

### 2.1 Using the provided `sdkconfig.defaults.esp32c2-BtEnable`

> [!NOTE]
> `sdkconfig.defaults.esp32c2-BtEnable` assumes you are using SPI-Full Duplex as the ESP-Hosted transport. Adjust the settings as required.

In the `slave` directory, append the contents of `sdkconfig.defaults.esp32c2-BtEnable` to `sdkconfig.defaults.esp32c2`.

Using bash:

```bash
cat sdkconfig.defaults.esp32c2-BtEnable >> sdkconfig.defaults.esp32c2
```

Using Powershell:

```powershell
Add-Content -Path ".\sdkconfig.defaults.esp32c2" -Value (Get-Content -Path ".\sdkconfig.defaults.esp32c2-BtEnable")
```

Now do `idf.py set-target esp32c2`, `idf.py fullclean` and `idf.py menuconfig` to setup the ESP32-C2 as a co-processor.

### 2.2 Manually setting up via Kconfig

> [!NOTE]
> This section assumes you are using SPI-Full Duplex as the ESP-Hosted transport. Adjust the settings as required.

You can also modify the settings for an already configured ESP32-C2 project. In the `slave` directory, do `idf.py menuconfig` to configure these items in `Component config`, followed by `Example Configuration`:

```
Component config
├── Bluetooth
│   └── [*] Bluetooth                                          <─── ENABLE
│       ├── Host (Disabled)                                    <─── DISABLE
│       └── Controller (Enabled)                               <─── ENABLE
│
├── ESP-Driver:SPI Configurations
│   ├── [ ] Place transmitting functions of SPI slave in IRAM  <─── DISABLE
│   └── [ ] Place SPI slave ISR function into IRAM             <─── DISABLE
│
└── Wi-Fi
    ├── [ ] WiFi IRAM speed optimization                       <─── DISABLE
    ├── [ ] WiFi RX IRAM speed optimization                    <─── DISABLE
    └── [ ] WiFi SoftAP Support                                <─── DISABLE
```

```
Example Configuration
├── [*] Enable BT sharing via hosted                           <─── ENABLE
└── Bus Config in between Host and Co-processor
    ├── Transport layer (SPI Full-duplex)                      <─── set to SPI Full-duplex
    └── SPI Full-duplex Configuration
        ├── (6) ESP to Host SPI queue size                     <─── set to 6
        └── (6) Host to ESP SPI queue size                     <─── set to 6
```

## 3 Optimizations for the ESP32-P4 Host

> [!NOTE]
> This section targets the ESP32-P4 as the host. Adjust the settings as required.

In your application directory, do `idf.py menuconfig` to configure these items in `Component config`

```
Component config
├── Wi-Fi Remote
│   ├── choose slave target (esp32c2)                         <─── set to esp32c2
│   └── Wi-Fi configuration
│       ├── (4) Max number of WiFi static Rx buffers          <─── set to 4
│       ├── (12) Max number of WiFi dynamic Rx buffers        <─── set to 12
│       ├── (12) Max number of WiFi dynamic Tx buffers        <─── set to 12
│       ├── (8)     WiFi AMPDU TX BA window size              <─── set to 8
│       ├── (8)     WiFi AMPDU RX BA window size              <─── set to 8
│       └── [ ] WiFi SoftAP Support                           <─── DISABLE
│
└── LWIP
    └── TCP
        ├── (6144) Default send buffer size                   <─── set to 6144
        ├── (7808) Default receive window size                <─── set to 7808
        └── [*]    Support sending selective acknowledgements <─── ENABLE
```

Now build and flash the binaries to the ESP32-C2 co-processor and ESP32-P4 host. The system should be able to connect to a Wi-Fi network while doing BLE operations.

## 4 Wi-Fi Performance

Using SPI-FD Transport, running at 40MHz, connected to a 2.4GHz network over the air

| Type       | Direction     | MBits/s |
|------------|---------------|--------:|
| Raw        | P4 To C2      |      24 |
| Raw        | C2 To P4      |      25 |
| iperf, TCP | P4 to Test PC |     1.6 |
| iperf, UDP | P4 to Test PC |     2.0 |
| iperf, TCP | Test PC to P4 |     2.0 |
| iperf, UDP | Test PC to P4 |     6.0 |

Factors limiting Wi-Fi performance:

- co-existence between Wi-Fi and Bluetooth
- small number of transport buffers on the co-processor
- small number of Wi-Fi buffers allocated on the co-processor
- limited TCP buffer size

## 5 References

- [ESP Memory Usage Optimization document](https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/advanced-development/performance/reduce-ram-usage.html#memory-usage-comparison)
- [sample `sdkconfig` optimizations](https://github.com/Jacques-Zhao/ble_wifi_mbetlds_mem_opt_demo/blob/main/sdkconfig.defaults.opt.1)
