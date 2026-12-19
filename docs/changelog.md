# Unreleased

- cp: the CLI feature starts its console in its own task. Feature init, and with it `eh_cp_init()`, no longer waits for the console probe, which waits up to 500 ms for a terminal to answer (feature init 562 ms to 6 ms on an emulated ESP32-C6 with the CLI on)
- cp: `eh_cp_init()` returns once feature auto-init has finished, as the host's `esp_hosted_connect_to_slave()` does. The app can register feature callbacks, for example `eh_cp_feat_peer_data_register_callback()`, right after it. Before, such a call could return `ESP_ERR_INVALID_STATE`
- cp: `ESP_HOSTED_AUTO_CALL_INIT_BEFORE_APP_MAIN` is `n` by default on the co-processor. The app calls `eh_cp_init()` after its own setup, for example after `nvs_flash_init()`. Before, ESP-Hosted started before `app_main()`. A host `esp_wifi_init()` with NVS enabled could then arrive before the app initialised NVS, and fail ([GH#281](https://github.com/espressif/esp-hosted-mcu/issues/281)). A co-processor app that does not call `eh_cp_init()` must add the call, or set the option to `y`. A project with an existing `sdkconfig` keeps its old value
- host/sdio: after a co-processor reset, the host retries SDIO card init for `ESP_HOSTED_HOST_CP_BRINGUP_TIMEOUT_MS` (default 5000 ms, minimum 2000 ms), not for a fixed 2 s. A co-processor app that calls `eh_cp_init()` late in its setup can still connect. The co-processor SDIO slave must start within the reset settle time plus this timeout: 1.5 s + 5 s by default, before 1.5 s + 2 s. With the timeout set to 0, the host retries without limit
- pre-commit: the nano-printf specifier check skips `build` and other excluded trees while walking, instead of descending into them and filtering afterwards
- host: run-time tuning API `eh_host_set_tuning()` / `eh_host_get_tuning()` / `eh_host_clear_tuning()` (compat `esp_hosted_*_tuning()`, header `eh_host_tuning.h`). The first tunable, `STA_TX_Q`, selects what a station send does when the SDIO TX queue is full: `STA_TX_REALTIME()` (default) fails a packet longer than 256 bytes at once, so UDP `sendto()` returns -1 with `ENOMEM` and received traffic keeps more of the link; a shorter packet waits up to 10 ms (`small_pkt_timeout_ms`), so it cannot hold the lwIP thread for long. `STA_TX_BLOCKING()` waits for space, as before. The boot default can be set in `menuconfig` (`ESP_HOSTED_HOST_STA_TX_Q_TUNING`). See [Wi-Fi](features/wifi.md#when-the-link-is-slower-than-the-application-mcu-host)
- cp/wifi: a STA frame is kept until Wi-Fi accepts it. Before, the co-processor retried 16 times in 1 ms steps when the Wi-Fi TX pool was full, then dropped the frame. `ESP_ERR_WIFI_POST` (Wi-Fi task queue full) is now retried like `ESP_ERR_NO_MEM`. SoftAP frames keep the retry limit, renamed to `ESP_HOSTED_CP_WIFI_AP_TX_RETRY_LIMIT` (`sdkconfig.rename` maps the old name)
- host/sdio: when the co-processor has no free buffer, the host waits until it has one. Before, the host waited 12 ms and then dropped the whole aggregate (up to about 10 frames). A slow Wi-Fi link (congested network, weak signal) now slows the sender instead of losing frames. The host still reports a transport failure when the buffer-count read fails in 8 rounds in a row. The packet stats count each wait round (`tx_credit_stalls`)
- port/idf: `eh_host_port_task_delay_ms()` sleeps at least one tick. Before, a delay shorter than one tick (for example 1 ms at 100 Hz) only yielded, so a wait loop that used it did not sleep
- cp: Wi-Fi getters send 0 when ESP-IDF returns `ESP_OK` without setting the value. Before, the co-processor sent an uninitialised value. For example, `esp_wifi_sta_get_aid()` on a station that is not connected returned `ESP_OK` and a random AID, and `esp_wifi_get_protocols()` / `esp_wifi_get_bandwidths()` on a 2.4 GHz-only chip returned a random 5 GHz value
- host/cp: Wi-Fi DPP: the host sends the bootstrap channel list and info with a terminating NUL, as 2.x hosts do. The host also sends the key with its NUL. 2.x hosts send the key as a fixed 32 bytes. An empty key or info string counts as absent: the host does not send it, and the co-processor ignores it. The co-processor accepts each string with or without the NUL. Before, `esp_supp_dpp_bootstrap_gen()` with an info string or a key ended in `WIFI_EVENT_DPP_FAILED`
- host/cp: Wi-Fi Enterprise: `esp_eap_client_set_domain_name()` and `esp_eap_client_set_eap_methods()` reach the co-processor. Before, the host did not send them and returned `ESP_FAIL`. The host sends the domain name with its terminating NUL, as 2.x hosts do, and the co-processor accepts it with or without the NUL
- host/sdio: fixed maximum SDIO Clock to 40 MHz for ESP32, ESP32-P4/S3/S31
- host/sdio: link up 220 ms sooner (ESP32-P4 + ESP32-C5: 304 to 84 ms). Card init retries every 10 ms for up to 2 s, with no wait after success; the RX tasks check rx-ready every 10 ms, not 100 ms
- host/sdio (ESP32-P4): six optional RX/TX settings under **SDIO Configuration**, all off by default: worker core placement, internal RAM for the staging slots, one copy of Wi-Fi RX payloads, TCP ACK batching in SW_AGGR, chained RX reads and a late NEW_PACKET clear. See [SDIO Design](design/sdio.md#esp32-p4-host-rx-options)

- host/sdio: an RX frame whose header gives an offset or length past the bytes actually read is dropped. Before, the header was read before the NULL check, and the copy could read past the staging slot
- host/sdio: an RX frame the queue refuses is freed instead of leaked
- host/sdio: with more than two staging slots, the wake-ups of the drain task are counted instead of folded into one, and on ESP32-P4 the count of filled slots, shared by tasks on both cores, is atomic
- host/sdio: the Wi-Fi RX payload copy prefers PSRAM when there is PSRAM. With a large TCP window, the copies the network stack still holds used up internal RAM, and `bus_rx: payload copy alloc failed` dropped frames
- host/sdio: the `stream-rx drop` log line printed a value it was never given

- host: `esp_hosted_get_coprocessor_app_desc()` asks the co-processor for its app descriptor again, as in 2.x. Before, 3.x returned only the ESP-Hosted version in `version` and left the other fields empty. If the co-processor answers with an error, the call returns that error, for example `ESP_ERR_NOT_SUPPORTED` when the co-processor has no handler
- cp: the app descriptor always includes the ELF SHA-256, so the host can identify the co-processor image. `CONFIG_ESP_HOSTED_ALLOW_FULL_APP_DESC` (from 2.x) is back and adds the other fields

- examples/ota: updated HTTPS server to output logs with timestamps using local timezone
- host/sdio: a register read that fails CRC (`0x109`) is read again, up to 2 times. A failed data read, or a TX credit read that keeps failing, now posts `EH_HOST_EVENT_TRANSPORT_FAILURE`; before, RX could stop for good
- cp/usb: the USB OTG device bus is available only with RPC v2
- usb: enabled RNDIS option to transfer network data
  - RNDIS frames follow the Wi-Fi mode when the host switches between STA and SoftAP. `esp_wifi_set_mode(WIFI_MODE_APSTA)` returns `ESP_ERR_INVALID_ARG` and leaves the mode unchanged, because one standard RNDIS function carries a single interface
- cp/host_ps: `wakeup_host()` waits for the power-save transition lock for at most its timeout. A `host_power_save_on_ready_cb` that waited on a task requesting a wake (a console `wake-up`, for example) deadlocked both tasks
- host: `esp_hosted_tx()` copies the frame also when `buff_zerocopy=1`. SDIO and USB send it after the call returns, so the old zero-copy path read the buffer after it was freed
- host/cp: BLE TX power of the co-processor controller from the host: `esp_ble_tx_power_set/get[_enhanced]()` (IDF `esp_bt.h`, on hosts without a BT controller) and `eh_host_bt_ble_tx_power_*()`. On by default with the BT feature (`ESP_HOSTED_HOST_FEAT_BT_TX_POWER`, `ESP_HOSTED_CP_FEAT_BT_TX_POWER`). See [Bluetooth](features/bluetooth.md#ble-tx-power)
- host: ESP32-H21 can be selected as co-processor target (`ESP_HOSTED_CP_TARGET_ESP32H21`), and the MCU host accepts its chip id (`0x19`). No ESP32-H21 co-processor build is tested yet: IDF marks the chip as preview
- host/cp: PHY antenna selection over RPC (`ESP_HOSTED_HOST_FEAT_PHY_ANT`, `ESP_HOSTED_CP_FEAT_PHY_ANT`). See [PHY Antenna](features/phy-antenna.md)
- host: a co-processor without the handler for an RPC now returns `ESP_ERR_NOT_SUPPORTED` to the host caller
- host: with `ESP_HOSTED_AUTO_CALL_INIT_BEFORE_APP_MAIN=y`, the link starts on the first hosted call, not at boot, so transport task stacks get fast RAM on ESP32-P4 (GH#256). `eh_host_wait_auto_init_ready()` is removed: hosted calls start the link themselves
- host/usb: power-save enter and exit wait until the header-only frame has been written to the bus
- host/usb: added CDC queues to receive and transmit data based on serial, HCI, and data lanes
- cp/usb: CP builds without `esp_tinyusb` no longer warn about `TINYUSB_NET_MODE`
- host/usb: `eh_host_port_usb_deinit()` waits for the USB host event task to finish `usb_host_uninstall()` before returning, allowing back-to-back `esp_hosted_deinit()` / `esp_hosted_init()` cycles to succeed
- cp/usb: set espressif/esp_tinyusb dependency version to ">=2.2.0" (first version with ESP32-S31 support)
- host/usb: `ESP_HOSTED_HOST_RESET_GPIO` defaults to `-1` (no GPIO reset). Set a pin only when that GPIO is wired to the co-processor EN/RST line
- ci: build USB OTG CDC-ACM iperf on a merge request only (IDF latest) — ESP32-S31 co-processor (`examples/wifi/iperf/cp`, `sdkconfig.defaults.esp32s31`) and ESP32-P4 host (`examples/wifi/iperf/mcu_host`, `sdkconfig.defaults.esp32p4.usb`)

# Releases

# $${\color{green} \text{3.1.0}}$$

- cp/sdio: stream mode keeps 14 frames in flight on every target and advertises that depth, so the host staging slot is 14 × 1536 B. The in-flight depth no longer depends on the DMA descriptor size (ESP32 had dropped to 2 frames)
- USB OTG transport (Experimental)
  - host/cp: new USB OTG bus. The MCU is the USB host and the co-processor is the USB device. CDC-ACM carries the length-prefixed frames (RPC and data)
  - ESP32-S31 is a co-processor target
  - host examples: `sdkconfig.defaults.esp32p4.usb` builds an ESP32-P4 host against an ESP32-S31 co-processor on this bus in `examples/system/api_exerciser/mcu_host` and `examples/wifi/iperf/mcu_host`
  - host/usb: the MCU host can use ESP-IDF `usb_host_cdc_acm` (default) or CherryUSB. Default is `usb_host_cdc_acm`
  - docs: [USB OTG Host](design/usb-otg-host.md)
- cp/sdio: the init event advertises the RX buffer, as a count of 1536-byte frames, in packet and software-aggregation mode. It no longer sends `EH_TRANSPORT_CP_SDIO_TX_Q_SIZE`. The Kconfig option is unused and kept so existing sdkconfigs still parse
- host/sdio: streaming RX staging buffers are sized from the co-processor TX capacity when INIT arrives. The read task allocates them once, after every staging slot has been drained, so a buffer still in use is not freed. `ESP_HOSTED_HOST_SDIO_RX_STAGING_SLOTS=1` keeps a single buffer and the read waits until it has been copied out
- host/sdio: optional DMA mempool for packet buffers (`ESP_HOSTED_HOST_SDIO_USE_MEMPOOL`, off by default) when a 1536-byte DMA allocation fails on a fragmented heap
- cp: add ESP32-S31 as co-processor on SPI full-duplex, SPI half-duplex and UART. ESP32-S31 has no SDIO slave
- cp/bt: ESP32-S31 Bluetooth: BLE and Classic BT (BR/EDR) over hosted HCI, and HCI over a dedicated UART (H4). With a Bluedroid host on a dedicated UART, ESP32-S31 needs ESP-IDF with commit `64018e19824` (v6.2 or later)
- cp/bt: with HCI over a dedicated UART, the co-processor starts the Bluetooth controller itself. Before, the controller started only after a host RPC, which a standard HCI host does not send
- cp/bt: `ESP_HOSTED_CP_AUTO_STOP_BT_ON_HOSTED_DEINIT` stops and deinits the Bluetooth controller, but no longer releases the controller memory. Bluetooth can start again on the next hosted init. To release the memory, call `eh_cp_bt_deinit(true)` on the co-processor, or `eh_host_bt_controller_deinit(true)` on the host (RPC v2). After a release, Bluetooth cannot start until reboot
- examples/bt: the UART HCI hosts drop bytes that are not an H4 packet type and continue. Before, a stray byte at boot stopped the host with an assert
- examples/bt: the NimBLE UART HCI host opens the UART after NimBLE is initialized, and NimBLE handles an HCI Hardware Error event. Before, an early event stopped the host
- host/spi: TCP TX no longer stalls with `CONFIG_LWIP_TCPIP_CORE_LOCKING_INPUT=y`. A new task, `eh_spi_wifi_rx`, delivers Wi-Fi RX frames. When its queue is full, the frame is dropped and `wifi rx queue full` is logged
- host/spi: RPC and host caps frames are sent before data, so a data flood no longer blocks `raw_tp stop` or an RPC request
- cp/sdio: enabled SDIO packet mode operation
- host/task: removed division by sizeof(StackType_t). In IDF, the stack size should be specified as bytes
- host: with `CONFIG_ESP_HOSTED_DFLT_TASK_FROM_SPIRAM=y`, starting a detached Hosted task no longer corrupts the heap ([#254](https://github.com/espressif/esp-hosted-mcu/issues/254))
- openthread: hosted OpenThread carries spinel over the ESP-Hosted transport (SPI, SDIO, SPI-HD or UART) as `ESP_AUX_IF` frames. It needs an ESP-IDF with the OpenThread custom transport: `CONFIG_OPENTHREAD_RCP_CUSTOM` on the co-processor and `CONFIG_OPENTHREAD_RADIO_SPINEL_CUSTOM` on the host
- openthread: hosted OpenThread no longer has a dedicated UART option. The co-processor options `ESP_HOSTED_OT_TRANSPORT_HOSTED`, `ESP_HOSTED_OT_TRANSPORT_UART` and `ESP_HOSTED_OT_UART_*`, and the host options `ESP_HOSTED_OT_HOST_TRANSPORT_*` and `ESP_HOSTED_OT_HOST_UART_*`, are gone, and so are `eh_host_port_openthread_get_radio_config()` (`esp_hosted_openthread_get_radio_config()`) and the types `esp_hosted_openthread_radio_config_t`, `esp_hosted_openthread_uart_config_t`, `esp_hosted_openthread_radio_transport_t` and `HOSTED_OPENTHREAD_TRANSPORT_*`. For spinel on a dedicated UART, use standard OpenThread as in ESP-IDF `ot_rcp` / `ot_cli` (the ESP-Hosted OpenThread feature stays inactive on that link); on the co-processor, set `CONFIG_OPENTHREAD_RCP_UART=y` and start the RCP from the app (the `rcp_on_hosted_cp` and Zigbee co-processor examples do this from `EXAMPLE_RCP_UART_*`); on the host, set `CONFIG_OPENTHREAD_RADIO_SPINEL_UART=y` and copy the UART port, pins and baud rate into `ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG()`. Standard OpenThread needs no ESP-Hosted RPC
- openthread: the host gets `ESP_ERR_NOT_SUPPORTED` from `eh_host_openthread_rcp_start()` if the co-processor does not run hosted OpenThread
- openthread: `ESP_HOSTED_OPENTHREAD_RADIO_CONFIG()` gives the hosted OpenThread radio configuration. The cli and border_router host examples use the ESP-IDF example code with this macro
- openthread: `eh_host_openthread_rcp_start()` can be called more than once. The first spinel write calls it. On the co-processor, start also does init, and init does not change a started RCP
- zigbee: the thermostat example uses standard OpenThread RCP firmware on the co-processor, with spinel on a dedicated UART, and no ESP-Hosted OpenThread RPC
- new interface type `ESP_AUX_IF` (wire value 7) for auxiliary streams. The `pkt_type` header byte selects the stream (`eh_aux_type_t`). Co-processor API: `eh_cp_register_aux_rx_cb()`. Host API: `eh_host_transport_add_aux_channel()` and `eh_host_transport_aux_tx()`
- `ESP_ETH_IF` is renamed to `ESP_AUX_IF`. `ESP_ETH_IF` was never sent. Code that uses the name `ESP_ETH_IF` must change it
- host: a frame with an `if_type` that has no handler is now dropped. Before, the host parsed it as an RPC message
- co-processor: a frame from the host with an `if_type` that has no handler is now logged

# $${\color{green} \text{3.0.10}}$$

- host/spi_hd: report a Tx byte-count desync once as `EH_HOST_EVENT_TRANSPORT_FAILURE` instead of logging it forever
- frame: ignore flags on dummy frames. A corrupted SPI-FD idle frame could make the co-processor act on a power-save flag
- frame: trust power-save flags on a header-only frame only if its checksum holds. A corrupted frame could reset the SPI-HD co-processor Tx byte count and stall host rx
- wifi: support new IDF Wi-Fi fields `privacy_enhancements`, `rmac_auto_reset_int`, `wifi_task_stack_size`,
  `max_offchan_duration_ms` and `max_bandwidth_negotiation_enabled_2g/5g`
- host/wifi: `max_bandwidth_negotiation_enabled_2g/5g` builds only where the IDF headers have them (IDF v5.5.6, v6.0.4, v6.1.1 or later)
- wifi: `esp_wifi_set_okc_support()` now reaches the co-processor; it needs IDF v5.5 or later on both sides
- cp: builds on IDF v5.3.4+ and v5.4.3+ no longer reference `esp_wifi_set_okc_support()`, which IDF has only from v5.5
- cp: `esp_eap_client_set_eap_methods()` works on IDF v5.3.4+, v5.4.3+ and v5.5.1+; before, only on v5.4.3+ within v5.4
- cp: `wifi_ap_config_t::transition_disable` is carried on IDF v5.3.3+ within v5.3, as on the host
- cp/ota: OTA begin no longer erases the whole partition up front, so it no longer stalls for seconds or times out the RPC
- host/sdio: card init retries no longer fail with `can't acquire the channel` on the on-chip LDO
- host/sdio: 1-bit SDIO host builds work again ([#245](https://github.com/espressif/esp-hosted-mcu/issues/245))
- host/spi_hd: 2-line and 4-line builds now use 2/4 data lines; before, every transfer ran on 1 line
- spi_hd: 1-line mode uses D0 only, as in 2.x; the co-processor needs ESP-IDF v6.0.3 / v6.1 or later
- cp: the GPIO expander no longer touches the transport reset pin; SDIO speed and timing options now take effect
- bt (co-processor): drop `ESP_HOSTED_CP_BT_STACK_ENABLED`; a BT host stack on the co-processor now needs `ESP_HOSTED_CP_FEAT_BT=n`
- cp/heartbeat: no heartbeat while the host is in power save, so it no longer wakes the host every interval
- cp/heartbeat: interval is 1 s – 7 days; out-of-range is rejected, not clamped
- rf-cert: new optional feature giving the host the ESP-IDF PHY certification test APIs over RPC, for Wi-Fi and BLE. Off by default
- rf-cert: new console with the ESP-IDF `phy/cert_test` command set, and `examples/rf_cert`
- examples/zigbee: builds on IDF 6.1
- cp/wifi: new `ESP_HOSTED_CP_FEAT_WIFI_EXT_EAP_FAST`; EAP-FAST needs the internal TLS client
- host (Linux): builds again; `akm_dpp` is used only on ESP-IDF builds
- bt/nimble: NimBLE host builds link on IDF 6.x
- host/sdio: the max-frequency warning reports the clock in use after a runtime `set_config`
- host: with `ESP_HOSTED_HOST_AUTO_FEAT_INIT=n`, no feature auto-init code is built or linked
- proto: no protobuf names in flash (~38 KB smaller CP and host images); host logs show short RPC names
- host/uart, host/spi: data the co-processor sent before its reset is no longer taken as the new link
- host/uart: replies are read as they arrive; no 100 ms read timeout per short reply
- host: SPI, SPI-HD and UART now use the transport config set with `esp_hosted_*_set_config()` (they used the Kconfig values); a new config is accepted after `esp_hosted_deinit()`
- examples: a P4 host defaults to the P4 Function EV board with a C6 co-processor, and to the P4X Function EV board with a C5 co-processor
- examples: `mcu_transport_config` shows a staged manual bring-up (auto-init off) against a Wi-Fi + BLE co-processor
- nw_split: the host app gets one `IP_EVENT_STA_GOT_IP` per lease, and only the DHCP owner (host or co-processor) runs a DHCP client on the shared MAC
- host/wifi: STA events reach the app only after its `esp_wifi_start()`; `esp_wifi_stop()` stops the STA netif in every netif mode
- cp/wifi: a STA config set while Wi-Fi is stopped is applied at once, not cached
- host/wifi: at `esp_wifi_start()`, the host adopts a co-processor link that is already up only with network split

# $${\color{green} \text{3.0.9}}$$

- cp/host_ps: under network split, a sleeping host is no longer woken by IPv4 or IPv6 multicast, or IPv4 broadcast

# $${\color{green} \text{3.0.8}}$$

- nw_split: the lwIP source-port hook now reaches the build, so co-processor sockets stay inside the configured split range
- host/power_save: the auto-enter timer puts the host into deep sleep
- host: `ESP_HOSTED_VERSION_*` report the component version
- host: removed the slave-reset polarity Kconfig options; reset now always parks the pin HIGH
- wifi: carry ssid and password at full width, and return the AP-record, station, iTWT, country 5G-mask, scan-coex and WPA3 fields the RPCs dropped
- cp/rpc: bound the host-supplied scan record count before allocating
- cp: deinit returns every resource, so init/deinit cycles no longer leak
- throughput: host/sdio yields instead of busy-waiting the credit budget, and cp/wifi matches native buffers and retries TX when the pool is full
- cp/transport: reserve the SDIO bus pins and the host-wake pin
- host/transport: new Kconfig-gated packet stats for the SDIO datapath
- newlib-nano: dropped the printf and scanf specifiers it cannot parse, across host, co-processor and examples

# $${\color{green} \text{3.0.7}}$$

- host: updated OpenThread host configuration for UART Tx and Rx, and OpenThread document
- host: fix memory leak by saving allocated GPIO ISRs in a list when enabled. GPIO ISR is deallocated from list and freed when disabled.
- repo: 3.x moves to `espressif/esp-hosted-mcu` `main`; 2.x continues on `release/v2.x`
- ci: the pipeline tags the release and pushes to GitHub; the registry publishes from a `v3.*` tag instead of a branch push

# $${\color{green} \text{3.0.6}}$$

- bt: renamed the host BT stack adapter + API `esp_hosted_bt_stack*` → `esp_hosted_bt_host_stack*` (component, header, `setup()`/`teardown()`, `ESP_HOSTED_BT_HOST_STACK_CONFIG_*`); no back-compat
- bt (co-processor): Kconfig `ESP_HOSTED_BT_STACK_ENABLED` → `ESP_HOSTED_CP_BT_STACK_ENABLED`; no back-compat
- examples/bt: new `esp_hosted_custom/hci_demo` — bring-your-own BT stack (raw HCI via the custom path) showcase + test
- docs: new public host API reference — [`docs/api-reference.md`](api-reference.md)
- ci: premerge gate ran a missing `.py`; now `bash tools/check_override_path_depth.sh`

# $${\color{green} \text{3.0.5}}$$

- host: drop the backward `esp_wifi_remote` dependency — its header now resolves transitively via `esp_wifi` (`app -> esp_wifi_remote -> esp_hosted`); non-ESP hosts unchanged
- host/power: use `ESP_EXT1_WAKEUP_ANY_LOW` on post-ESP32 targets; keep `ALL_LOW` on ESP32

# $${\color{green} \text{3.0.4}}$$

- forbid enabling `esp_hosted` when CONFIG_ESP_HOST_WIFI_ENABLED=y
- fixed Wi-Fi DPP feature on co-processor
- **note:** DPP works only on ESP-IDF v5.5 and above with no or NULL supplicant callback

# $${\color{green} \text{3.0.3}}$$

- IDF 6.1+: skip PRIVATE-linking the source-less `esp_wifi_remote` shim (was a fatal configure error)
- fix auto-init worker-task leak across CP deinit/re-init cycles
- `shut_down_cp_when_unused` example: drop host power-save config
- light-sleep example: gate peripheral power-down on SoC support
- clear `esp_wifi_remote` channels on deinit; wakeup-GPIO pull matches idle level
- add 10-cycle CP cold-boot soak test (heap-poisoned)

# $${\color{green} \text{3.0.2}}$$

- dev-board support: P4x-C5, P4-EYE, M5Stack Tab5, and P4 C5/C6/C61 core boards (per-board GPIO defaults)
- iTWT auto-enabled on Wi-Fi 6 coprocessors; iTWT console commands added to the api_exerciser
- registry publish: strip bundled local-component deps so examples resolve from the copied `components/`
- pre-commit: added codespell spell-check; version header auto-syncs from `idf_component.yml`

# $${\color{green} \text{3.0.1}}$$

- registry cp/host example READMEs generated from the top README at publish time
- added `wifi/iperf` coprocessor example
- network-split examples use the shared `esp_hosted_examples_common` helper
- board-agnostic example configs; dropped orphaned `sdkconfig.ci*` files
- idempotent event-loop / netif init with default-netif wrappers
- feature-descriptor linker placement fixes (ldgen, section alignment)
- SDIO SW_AGGR build fails early on an unpatched ESP-IDF
- UART and SPI-FD default the CP reset line to active-low
- network-split code gated on the host feature, not a CP-only symbol
- renamed board choice `ESP_HOST_DEV_BOARD` to `ESP_HOSTED_DEV_BOARD`
- silenced benign multiple-definition report; dropped dead BT-UART symbols
- emu test parity (spi_fd, OTA); physical-core-aware `--jobs`
- default to ESP-IDF v6.0.2
- portable semaphore semantics (0 = poll, WAIT_FOREVER = block)


# $${\color{cyan} \text{3.0.0}}$$

### Migration and compatibility

- unified the supported MCU and Linux host/co-processor stacks
- added a migration guide for MCU 2.x release candidates and Linux FG 1.x/2.x
- added build-time legacy Linux compatibility images:
  - FG 1.x: `CONFIG_ESP_HOSTED_CP_LINUX_PEER_FG_V1`
  - FG 2.x: `CONFIG_ESP_HOSTED_CP_LINUX_PEER_FG_V2`
- current Linux and MCU builds use RPC-V2; legacy Linux compatibility images
  use RPC-V1 (`ctrlResp` / `ctrlEvnt`) and legacy wire interface IDs
- ESP-Hosted-FG is fully migrated; ESP-Hosted-NG is not fully migrated

### Release documentation

- added migration, pending-items, and license-inventory documentation

### ESP-IDF setup

- `set-idf-path <dir>` reuses that SDK, checks patch state, and directs the user to `patch-idf` before a co-processor build when needed


# $${\color{green} \text{2.12.11}}$$

- fixed SDIO deinit tearing down the shared SDMMC host (broke a co-existing SD card on the other slot)
- fixed public headers failing to build under `-Werror=undef` (e.g. Matter/external host consumers)

# $${\color{green} \text{2.12.10}}$$

- added `esp_wifi_disable_pmf_config()` support (host ↔ co-processor RPC); previously returned `ESP_ERR_NOT_SUPPORTED`
- fixed SDIO RX heap corruption on transport deinit and hardened RX buffer allocation

# $${\color{green} \text{2.12.9}}$$

- added gpios for `ESP32_P4X_C5_Function_EV_Board V2.0`
- fix build break for IDF v6 when enable power save (API renamed)
- update Kconfig to check for config `SOC_GPIO_SUPPORT_HP_PERIPH_PD_SLEEP_WAKEUP` introduced in IDF v6
- fixed bug causing a crash in SPI-HD interface with IDF v6.1 due to new uninitialised member in `spi_bus_config_t`
- reduced default number of buffers for SPI-HD and SPI-FD to resolve memory issues
- Zigbee:
  - added support for Zigbee
  - added Home Automation thermostat on a Zigbee Coordinator example
- added support for SPI-HD 1-bit mode (SPI 3-wire interface)
  - **NOTE**: SPI-HD 1-bit mode is only supported on ESP-IDF v6.1 and above and requires [git Commit bf10423](https://github.com/espressif/esp-idf/commit/bf10423a5b01888b33ab1f4e45ef5a880eed69e6)
- updated `_h_get_semaphore` and `_h_lock_mutex` to use milliseconds instead of seconds as a timeout parameter
- added `_h_thread_yield` for use by threads to request a context switch

# $${\color{green} \text{2.12.8}}$$

- SDIO: added `ESP_HOSTED_MEMPOOL_PREFER_SPIRAM` to allocate transport buffers from PSRAM (e.g. ESP32-P4), saving internal RAM; off by default
- OS APIs: `_h_get_semaphore` and `_h_lock_mutex` now take timeout in milliseconds (was seconds)
- added `_h_thread_yield` for threads to request a context switch

# $${\color{green} \text{2.12.7}}$$

- OpenThread: added OpenThread over dedicated UART support
  - co-processor is the OpenThead RCP (Radio Co-Processor)
  - added host examples: `host_openthread_border_router`, `host_openthread_cli`
- Common Mempool: fixed build error on ESP-IDF v6.x when using PicolibC with `CONFIG_LIBC_PICOLIBC_NEWLIB_COMPATIBILITY` disabled
- Host: removed Unicode encoded characters in cmake file to prevent Windows build failure

# $${\color{green} \text{2.12.6}}$$

## Bug Fixes

- make `TAG` in `mempool.c` static to avoid link-time clash with other components (#187)

# $${\color{green} \text{2.12.5}}$$

## Features

### External Coexistence: allow with BT on advanced coex chips
- Aligned Kconfig with IDF change that relaxes `ESP_COEX_EXTERNAL_COEXIST_ENABLE` dependency
- On chips with `SOC_EXTERNAL_COEX_ADVANCE`, external coexistence now works alongside BT controller
- Updated compile-time checks in `slave_ext_coex.h` to match (includes `soc/soc_caps.h`)

## Bug Fixes

- fixed CI to allow building ESP32 co-processor with ESP-IDF v5.5 for SPI-FD and UART transports: was running out of IRAM space
- fixed CI build failure when building co-processor with ESP-IDF release/v5.3
- added more ESP-IDF releases to CI for testing

### OTA: fix image size calculation for partition-based OTA
- Add 16-byte alignment padding before SHA256 hash in image size parser
- Previously sent 15 fewer bytes than actual image, causing hash mismatch

# $${\color{green} \text{2.12.4}}$$

## Bug Fixes

- fix build break on co-processor if using SPI-HD interface with 2 data lines

## Features

### Custom RPC callbacks: support user context pointer

  - Allows passing per-callback context without global state
  - User pointer is returned as-is on every invocation

##### API Changes

- `esp_hosted_register_custom_callback`

```c
// Old
esp_err_t esp_hosted_register_custom_callback(
    uint32_t msg_id,
    void (*callback)(uint32_t msg_id, const uint8_t *data, size_t data_len));

// New
esp_err_t esp_hosted_register_custom_callback(
    uint32_t msg_id,
    void (*callback)(uint32_t msg_id, const uint8_t *data, size_t data_len, void *user),
    void *user);
```

### Others

- used common mempool code for both Host and Co-processor
- made ESP-Hosted mempool code private to fix build break
- added parameter checking for RPC calls

## Bug Fixes

- Host: added NULL or validation checks for exposed user APIs

# $${\color{green} \text{2.12.3}}$$

## Bug Fixes

- Fixed `esp_wifi_scan_get_ap_records` to set the actual AP number this API returns

# $${\color{green} \text{2.12.2}}$$

## Bug Fixes

- Add slave target strings to `Kconfig` (required by Arduino build)

## Features

- Add api to get the co-processor name and chip id to identify the co-processor
- API Added
  - `esp_hosted_get_cp_info`
- Updated `examples/host_bt_controller_mac_addr` to request this information
- Extended RPC for GetCoprocessorFwVersion to include the co-processor name and chip id

# $${\color{green} \text{2.12.1}}$$

## Features

### Allow disabling Wi-Fi and/or Bluetooth

- Added Co-processor option to disable Wi-Fi support (for Bluetooth-only support)
- Re-organised co-processor code: moved Wi-Fi, Wi-Fi Enterprise and Network Split code into individual files
- Added initial support for ESP32-H4 as co-processor
  - only works with UART interface as ESP-Hosted Transport. SPI to be enabled later.
  - Bluetooth not yet enabled in ESP-IDF

### Co-processor: External Coexistence

- Add support to manage co-processor external Wi-Fi coexistence from the host.
- APIs Added
  - `esp_hosted_cp_ext_coex_set_work_mode`
  - `esp_hosted_cp_ext_coex_set_gpio_pin`
  - `esp_hosted_cp_ext_coex_set_grant_delay`
  - `esp_hosted_cp_ext_coex_set_validate_high`
  - `esp_hosted_cp_ext_coex_disable`
- Host Example Added
  - examples/host_manage_copro_ext_coex
- Documentation
  - examples/host_manage_copro_ext_coex/README.md
- Config
  - Host
    - ESP_HOSTED_CP_EXT_COEX
    - ESP_HOSTED_CP_EXT_COEX_ADVANCE
  - Slave
    - ESP_HOSTED_CP_EXT_COEX

### Other Features

- Added support for Bluetooth-only Co-processors (like ESP32-H2)
- Allow ESP-Hosted component to be manually disabled through idf menuconfig

## Bug Fixes

- ESP Slave FW validation fails because OTA image validation depends on non-existent IDF 6.0+ APIs (GitHub ##165)

# $${\color{cyan} \text{2.12.0}}$$

## Features

- Checked incoming image validity during OTA update
  - done for ESP-IDF v6.1.0 or greater
- Wi-Fi APIs
  - `esp_wifi_set_scan_parameters()`
  - `esp_wifi_get_scan_parameters()`
- Allow slave OTA only if correct SPI Flash Mode

## Bug Fixes

- Assert if slave uses SDIO streaming and host as SDIO packet mode
- Guard `esp_hosted_coprocessor.h`, `host_power_save.h`, `interface.h` for cplusplus inclusion
- Replace assert with graceful error on mempool alloc failure
- Building with and without bt enabled
- Disable auto connect upon sta mode started
- Add `esp_eap_client_set_eap_methods()` as `weak` in `esp_wifi_weak.c`

## Config

- Added ESP32-P4-Eye board GPIOs at slave and host Kconfig
- Fix host wakeup GPIO config

# $${\color{green} \text{2.11.7}}$$

## Features

- Added Co-processor Memory Monitor: sets up a heap memory monitor on the co-processor that periodically checks the amount of heap memory remaining. Co-processor sends memory info events to the host at periodic intervals or when heap memory falls below memory thresholds set by the host.
- Added `examples/host_hosted_cp_meminfo` as an example:
  - make a one time request of heap memory
  - request periodic memory reports
  - get a report only when heap memory falls below a threshold

## API Added

- `esp_hosted_set_mem_monitor`

## Event Added

- `ESP_HOSTED_EVENT_MEM_MONITOR`

## Documentation

Added performance with ESP32-C3 as co-processor, using SPI-FD interface, to Performance document.

# $${\color{green} \text{2.11.6}}$$

- Fix a build break on ESP-IDF master branch
- Add `ESP_HOSTED_WIFI_AUTO_CONNECT_ON_STA_START` to control whether WiFi station auto-connects on STA start on both host and slave sides. This allows disabling auto-connect to align behavior with standard ESP-IDF examples and avoids unintended connection attempts during initialization.
- Made FreeRTOS runtime stats logging optional
- Added option to allow slave to reuse application-created STA netif handle instead of creating its own handle
- Added option to disable sharing Bluetooth with Host, for cases where BT is only required on the co-processor

# $${\color{green} \text{2.11.5}}$$

## Bug Fixes

- Renamed `H_HOST_RESTART_NO_COMMUNICATION_WITH_SLAVE_TIMEOUT` to `H_HOST_RESTART_NO_COMMUNICATION_WITH_SLAVE_TIMEOUT_MS` to clarify units are in milliseconds.

# $${\color{green} \text{2.11.4}}$$

## Features

- ESP32-P4 C61 Core board support - Improvise

## Bug Fixes

- TCP iPerf stability with documented performance optimizations

## Tested

- Host power save and wake-up functionality
- Wake-up GPIOs:
  - P4 Core Board – C61: IO04
  - P4 Core Board – P4: IO06
  - GPIOs disabled by default (`-1`) due to no physical connection; verified via jumper wiring and solder
- Network split scenarios

# $${\color{green} \text{2.11.3}}$$

## Bug Fixes

- made UART Hosted interface more stable:
  - flush the input after reset. Rx line may toggle while resetting the co-processor, causing Host UART to store invalid data.
  - check that offset in received payload header is valid: discard packet for invalid offsets.
  - check flags in received payload only after the payload is considered valid

# $${\color{green} \text{2.11.2}}$$

Minor fix: On Timeout/Failure, Print RPC req str instead of RPCId

# $${\color{green} \text{2.11.1}}$$

Minor fixes: const qualifier violations while building

# $${\color{cyan} \text{2.11.0}}$$

## Bug Fixes

- remove double freeing of buffer if `chan_arr[buf_handle->if_type]->rx()` fails. Underlying rx function will free the memory

> [!WARNING]
> This version of ESP-Hosted onwards must be used with wifi-remote component v1.3.1 or greater. See the [Migration Guide](docs/migration.md) for more information.

# $${\color{cyan} \text{2.10.0}}$$

## Features: GPIO Expander

- **GPIO Expander**: Added feature to allow the host to control the GPIOs of the slave co-processor over the existing transport link. See [GPIO Expander Guide](./docs/gpio_expander.md).
- **GPIO Expander Example**: Added a new example `examples/host_gpio_expander` to demonstrate the usage of the GPIO expander feature.

## APIs Added

- `esp_hosted_cp_gpio_config`
- `esp_hosted_cp_gpio_reset_pin`
- `esp_hosted_cp_gpio_set_level`
- `esp_hosted_cp_gpio_get_level`
- `esp_hosted_cp_gpio_set_direction`
- `esp_hosted_cp_gpio_input_enable`
- `esp_hosted_cp_gpio_set_pull_mode`

# $${\color{green} \text{2.9.7}}$$

## Features

- Add example, [host_shuts_down_slave_to_power_save](https://components.espressif.com/components/espressif/esp_hosted/examples/host_shuts_down_slave_to_power_save)
  - Use `EN` pin on coprocessor to power off/on
  - Power down coprocessor when not in use
  - Power on coprocessor when required
  - Connect Wi-Fi on coprocessor wake up

## Bug Fixes

- Fix the memory leaks in hosted deinit -> init path

# $${\color{green} \text{2.9.5 - 2.9.6}}$$

Using shorter, more manageable names for esp hosted events
Before adoption, concise the event names from full string COPROCESSOR to just CP in event names

# $${\color{green} \text{2.9.4}}$$

## Features

- enabled ESP-Hosted events. Host can register an event handler to receive these events from co-processor:
  - INIT event, indicating the co-processor has started
  - HEARTBEAT event, when enabled by the host
  - TRANSPORT_FAILURE event, when ESP-Hosted encounters a transport failure
  - host can use these events to determine if the co-processor rebooted (unexpected INIT event) or hanged (missing HEARTBEAT)
- added `examples/host_hosted_events` as an example to show how the host can use either event to reinitialise a Station connection to an AP

## Bug Fixes

- fixed ESP-Hosted and SDIO issues that prevent transport reinitialisation
- fixed files to skip when running codespell during pre-commit

# $${\color{green} \text{2.9.3}}$$

## Bug Fixes

- removed setting `scan_method` and `sort_method` in co-processor when station is connecting. Use the values sent by the Host in the Wi-Fi config.
- fixed support for ESP32-S2 as a co-processor

# $${\color{green} \text{2.9.2}}$$

## Bug Fixes

- Slave OTA Example
  - Add version-aware OTA activation
  - Conditionally call esp_slave_ota_activate() only for slave FW >= v2.6.0
- Improved Slave OTA Documentation
  - Comprehensive code comments explaining OTA APIs and version checks
  - Mermaid sequence diagram showing complete OTA verification flow

# $${\color{green} \text{2.9.1}}$$

## Bug Fixes

- Correct esptool command usage (`write_flash` instead of invalid `write-flash`)
- Update Wi-Fi bandwidth enums for newer ESP-IDF compatibility

## Improvements

- Better validation and user-readable error messages for slave OTA
- Detect empty or uninitialized LittleFS and partition OTA sources
- Clear guidance when invalid or missing slave firmware binaries are detected

# $${\color{green} \text{2.9.0}}$$

## Bug Fixes

- Fix slave OTA failures on back-to-back updates by removing the hard dependency on `CONFIG_ESPTOOLPY_FLASHMODE_QIO`.
- Previously, mandating QIO flash mode caused consecutive OTA operations to fail; this is now resolved by removing the forced flash mode setting.

# $${\color{red} \text{2.8.5}}$$

## Features: Light Sleep Integration & Documentation

- **Light Sleep Documentation**: Added light-sleep integration guidance for the host/co-processor handshake.
- **Smart Wakeup Demo**: Added a new demo showcasing the slave waking the host MCU using specific network triggers (UDP packets).
  - Example: `examples/host_network_split__power_save/host_wakeup_demo_using_udp_packet`

## Bug Fixes & Stability

- **Memory Leak Fixes**:
  - Resolved memory leaks in the SDIO driver during unload/deinit by ensuring proper buffer cleanup and `sdio_slave_send_get_finished` usage.
  - Fixed memory leaks in `esp_hosted_cli` by adding proper deregistration APIs for Hosted-specific commands.
  - Cleanly handled timer memory removal in the Host Power Save component.
- **Concurrency & Race Conditions**:
  - Added semaphore protection (mutex) in `host_power_save.c` to prevent race conditions when multiple threads attempt to wake the host simultaneously.
- **Timing & Reset Improvements**:
  - Adjusted task delays in the host wakeup sequence to prevent the host from receiving incorrect or premature reset signals during the wake-up transition.

---

# $${\color{red} \text{2.8.4}}$$

## Features: Slave Auto Light sleep

- Auto Invoked when host triggers deep sleep
- Example implementation in example_light_sleep.c

# Known issue

There is memory leak when sdio driver unload is selected - working on the fix

# $${\color{red} \text{2.8.3}}$$

Add up mutex protection for callback array for Peer Data Transfer

# $${\color{red} \text{2.8.2}}$$

## Amend Peer Data Transfer example with custom msg id

Amend [Peer Data Transfer Example](https://components.espressif.com/components/espressif/esp_hosted/examples/host_peer_data_transfer):

Features:
- User can register callback-based dispatch for their own msg ids, both at host and slave
- Configurable handler slots via Kconfig (default: 3)

API:
- esp_err_t esp_hosted_send_custom_data(uint32_t msg_id, const uint8_t *data, size_t data_len)
- esp_err_t esp_hosted_register_cu
                                  stom_callback(uint32_t msg_id, void (*callback)(uint32_t msg_id, const uint8_t *data, size_t data_len));

Example (examples/host_peer_data_transfer):
- Uses animal sound theme (CAT→MEOW, DOG→WOOF, HUMAN→HELLO)
- Host sends CAT_MSG_ID, with byte stream. Slave sends back same stream with MEOW_MGD_ID and so on.

Configuration:
- Host: CONFIG_ESP_HOSTED_MAX_CUSTOM_MSG_HANDLERS (Kconfig)
- Slave: CONFIG_ESP_HOSTED_MAX_CUSTOM_MSG_HANDLERS (Kconfig.projbuild)
- Ported as H_MAX_CUSTOM_MSG_HANDLERS on host side

## Allow to disable app_main() from slave

**Kconfig : `CONFIG_ESP_HOSTED_COPROCESSOR_APP_MAIN`** at coprocessor menuconfig
- **Default**: Enabled (for slave example from registry)
- **Purpose**: Controls whether ESP-Hosted provides its own `app_main()`
- **When to disable**:
  - Using ESP-Hosted slave code base as a component in your application

# $${\color{red} \text{2.8.1}}$$

## Example: [Peer Data Transfer Example](https://components.espressif.com/components/espressif/esp_hosted/examples/host_peer_data_transfer)

## Features

- Supports sending and receiving arbitrary (preformatted) user data from/to host and slave
- Maximum payload size: 8166 bytes per packet

## APIs

- `esp_hosted_send_custom_data(data, length)`: Send raw binary data to coprocessor
- `esp_hosted_register_rx_callback_custom_data(callback)`: Register callback for receiving custom data

# $${\color{red} \text{2.8.0}}$$ - Network Split (Shared IP)

**Network Split (Shared IP)**

This major update allows the **Host MCU** and the **ESP Slave** to share a **single IP address** while running independent network stacks. This is ideal for low-power products where the Slave handles background tasks while the Host sleeps.

- Disabled by default. Enable using `CONFIG_ESP_HOSTED_NETWORK_SPLIT_ENABLED` config
- **Documentation**: [Network Split Guide](docs/features/network-split.md).

## Example: [Network Split with Host Power Save Example](https://components.espressif.com/components/espressif/esp_hosted/examples/host_network_split__power_save)

## **Key Additions**

- Smart Traffic Routing: `nw_split_router.c` automatically directs traffic through function, `nw_split_filter_and_route_packet()`
- **Port-based (TCP/UDP)**: Uses `CONFIG_LWIP_TCP_LOCAL_PORT_RANGE` and `CONFIG_LWIP_UDP_LOCAL_PORT_RANGE` to decide if the Host or Slave handles a packet.
- **Reserved Ports**: Mandate packets on specific ports (e.g., 80, 443) to the Host via `CONFIG_ESP_HOSTED_HOST_RESERVED_PORTS_CONFIGURED`.
- **Non TCP/UDP**: Built-in handling for `ARP`, `ICMP`, and `DHCP` on coprocessor (configurable) to offload host for other priority work or deep sleep
- iperf Performance
  - Demo of sharing same port: Port `5001` is shared smartly, allowing performance testing on either stack (at a time) without reconfiguring.
- Low-Power Support
  - (Optionally) Deeply integrated with [Host Power Save](docs/features/power-save.md)
- Smart Wakeup demo
  - The Slave can "wake up" the Host when it receives specific traffic or an MQTT message containing the `"wakeup-host"` string.
- **Collision Prevention**
  - Added `esp_hosted_lwip_src_port_hook.h` to ensure the Host and Slave never try to use the same source port.
- **Supported Targets**
  - **Slaves**: ESP32-C5, C6, S2, S3.
  - **Hosts**: ESP32-P4, H2, and non ESP MCUs.

ESP Component Registry Release: [2.8.0](https://components.espressif.com/components/espressif/esp_hosted/versions/2.8.0)

# $${\color{red} \text{2.7.4}}$$

## Bug Fixes

- fixed co-processor to properly allow wifi init and deinit
- fixed registration of event handlers in co-processor

# $${\color{red} \text{2.7.3}}$$

## Bug Fixes

- fixed RPC Response for OTA commands to return errors in responses correctly
- fixed double free bug in host OTA example

# $${\color{red} \text{2.7.2}}$$

## Bug Fixes

- Stable workaround for ota writes to slave

# $${\color{red} \text{2.7.1}}$$

- Add support for more PCBs:
  - ESP32-P4 Core Board - with on-board C5
  - ESP32-P4 Core Board - with on-board C6

# $${\color{red} \text{2.7.0}}$$

## Bug Fixes

Restructured the predecessor MCU commits.

# $${\color{red} \text{2.6.8}}$$

## Bug Fixes

- Clean up ESP-Hosted prints at host

# $${\color{red} \text{2.6.7}}$$

## Features

- Added Hosted API call to get co-processor Application Descriptor

# $${\color{red} \text{2.6.6}}$$

## Bug Fixes

- Fixed sta connection to remove extra disconnected event if incoming station config is different from current station config
- IRAM size limitation when using UART transport only applies to ESP32, not to all SOCs.
- workaround a bug in `esp_wifi_get_protocol()` that can cause memory corruption. See this [ESP-IDF Issue](https://github.com/espressif/esp-idf/issues/17502).
- updated CI pipelines to build mqtt/tcp example from Registry Component on master branch

# $${\color{red} \text{2.6.5}}$$

## Features

- Add example showing concurrent use of a SD Card and ESP-Hosted.

# $${\color{red} \text{2.6.4}}$$

## Bug Fixes

- Fix the `esp_wifi_deinit()` call from host

# $${\color{red} \text{2.6.3}}$$

## Bug Fixes

- Increase timing used to reset co-processors to work with a slower FreeRTOS clock tick
- Updated documentation on performance optimization

# $${\color{red} \text{2.6.2}}$$

## Bug Fixes

- fixed bug in enabling `esp_eap_client_set_eap_methods` on co-processor based on ESP-IDF version

# $${\color{red} \text{2.6.1}}$$

## Bug Fixes

Minor fixes in Slave OTA example

# $${\color{red} \text{2.6.0}}$$

- Added public OTA APIs for slave firmware updates
- Added host-triggered slave OTA example with support for HTTP, partition, and filesystem sources
- Support for LittleFS filesystem-based OTA updates
- Migration guide updated for 2.6.0

## APIs added

- `esp_hosted_ota_begin`
- `esp_hosted_ota_write`
- `esp_hosted_ota_end`
- `esp_hosted_ota_activate`

## APIs deprecated

- `esp_hosted_slave_ota` - Use the new [Host Performs Slave OTA Example](examples/host_performs_slave_ota/README.md) instead for more flexible OTA implementations with comprehensive documentation and multiple deployment methods

## Examples added

- `host_performs_slave_ota` - Host-triggered slave OTA example supporting HTTP URLs, partition sources and LittleFS filesystem sources

# $${\color{red} \text{2.5.12}}$$

## Features

- Add SPI (full and half duplex) and UART support for ESP32-C61
- Updated documentation on applying optimised Wi-Fi settings to sdkconfigs

## Bug Fixes

- Fixed build issues when raw throughput testing is enabled
- Fixed bug in co-processor causing SDIO to operate only in packet mode

# $${\color{red} \text{2.5.11}}$$

## Bug Fixes

- Fixes to use compatible version of `idf-build-apps` and constraints during CI pipeline builds
- Renamed CI pipelines to "sanity" and "regression"
- Prefix jobs with `sanity_` or `regression_` to make their names unique
- Enabled building of ESP-Hosted examples in regression pipeline
- Various bug fixes found in the process of fixing the CI pipelines

# $${\color{red} \text{2.5.10}}$$

## Features

- Version, 2.5.8 - 2.5.10:
  - Add staging branch workflow for safer component releases

# $${\color{red} \text{2.5.7}}$$

## Bug Fixes

- Fixed build break when CLI Commands are enabled on coprocessor

# $${\color{red} \text{2.5.6}}$$

## Bug Fixes

- Updated co-processor and some example `idf_component.yml` files to set component dependencies based on the ESP-IDF version in use

# $${\color{red} \text{2.5.5}}$$

## Bug Fixes

- Fixed build errors when using latest version of ESP-IDF
- Updated Wi-Fi Easy Connect (DPP) code to match current ESP-IDF master
- Adjusted CI pipeline

# $${\color{red} \text{2.5.4}}$$

## Features

- Added building with ESP-IDF v5.3 in CI
- Added building ESP-Hosted examples in CI

## Bug Fixes

- Fixed building with ESP32-H2 as host in CI (was skipping build)

# $${\color{red} \text{2.5.3}}$$

## Bug Fixes

- Fix the ESP-IDF CI

# $${\color{red} \text{2.5.2}}$$

## Features

- Add support to get and set the BT Controller Mac Address
- To support set BT Controller Mac Address, BT Controller is now disabled by default on the co-processor, and host must enable the BT Controller. See [Initializing the Bluetooth Controller](docs/features/bluetooth.md#31-initializing-the-bluetooth-controller) for details
- Updated all ESP-Hosted BT related examples to account for new BT Controller behaviour

## APIs added

- `esp_hosted_bt_controller_init`
- `esp_hosted_bt_controller_deinit`
- `esp_hosted_bt_controller_enable`
- `esp_hosted_bt_controller_disable`
- `esp_hosted_iface_mac_addr_set`
- `esp_hosted_iface_mac_addr_get`
- `esp_hosted_iface_mac_addr_len_get`

# $${\color{red} \text{2.5.1}}$$

## Bug Fixes

- Added dependency on `esp_driver_gpio`

# $${\color{red} \text{2.5.0}}$$

## Bug Fixes

- Remove dependency on deprecated `driver` component and added necessary dependencies instead

# $${\color{red} \text{2.4.3}}$$

## Features

- Add support for Wi-Fi Easy Connect (DPP)
- [Espressif documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_dpp.html) on Wi-Fi Easy Connect (DPP)
- [ESP-Hosted Enrollee Example](examples/wifi/dpp/README.md) using DPP to securely onboard a ESP32P4 with C6 board to a network with the help of a QR code and an Android 10+ device

## APIs added

- `esp_supp_dpp_init`
- `esp_supp_dpp_deinit`
- `esp_supp_dpp_bootstrap_gen`
- `esp_supp_dpp_start_listen`
- `esp_supp_dpp_stop_listen`

# $${\color{red} \text{2.4.2}}$$

## Bug Fixes

- Fix ignored lwip hook header in slave example

# $${\color{red} \text{2.4.1}}$$

## Bug Fixes

- Reduced ESP32 bootloader size

# $${\color{red} \text{2.4.0}}$$

## Features

- Added support for Wi-Fi Enterprise

## APIs added

- `esp_wifi_sta_enterprise_enable`
- `esp_wifi_sta_enterprise_disable`
- `esp_eap_client_set_identity`
- `esp_eap_client_clear_identity`
- `esp_eap_client_set_username`
- `esp_eap_client_clear_username`
- `esp_eap_client_set_password`
- `esp_eap_client_clear_password`
- `esp_eap_client_set_new_password`
- `esp_eap_client_clear_new_password`
- `esp_eap_client_set_ca_cert`
- `esp_eap_client_clear_ca_cert`
- `esp_eap_client_set_certificate_and_key`
- `esp_eap_client_clear_certificate_and_key`
- `esp_eap_client_set_disable_time_check`
- `esp_eap_client_get_disable_time_check`
- `esp_eap_client_set_ttls_phase2_method`
- `esp_eap_client_set_suiteb_192bit_certification`
- `esp_eap_client_set_pac_file`
- `esp_eap_client_set_fast_params`
- `esp_eap_client_use_default_cert_bundle`
- `esp_wifi_set_okc_support`
- `esp_eap_client_set_domain_name`
- `esp_eap_client_set_eap_methods`

# $${\color{red} \text{2.3.3}}$$

## Features

- Added SDIO support for ESP32-C61

# $${\color{red} \text{2.3.2}}$$

## Features

- Add host example to showcase transport config before `esp_hosted_init()`

# $${\color{red} \text{2.3.1}}$$

## Bug Fixes

- Fixed a build break caused by refactoring

# $${\color{red} \text{2.3.0}}$$

## Features

- Refactored common and port specific code

# $${\color{red} \text{2.2.4}}$$

## Bug Fixes

- Fixed SPI Full Duplex startup sequence
- Fixed incorrect Handshake GPIO assignment for C5 on Module
- Added valid CPU frequencies in ITWT Example for H2

# $${\color{red} \text{2.2.3}}$$

## Bug Fixes

- Fixed itwt build break for IDF v5.3.1

# $${\color{red} \text{2.2.2}}$$

## Features

- Added support for Wi-Fi Power Save and ITWT
- Added ITWT example
- Updated copyright check to allow Unlicensed or CC0-1.0 files

## APIs added

- `esp_wifi_set_inactive_time()`
- `esp_wifi_get_inactive_time()`
- `esp_wifi_sta_twt_config()`
- `esp_wifi_sta_itwt_setup()`
- `esp_wifi_sta_itwt_teardown()`
- `esp_wifi_sta_itwt_suspend()`
- `esp_wifi_sta_itwt_get_flow_id_status()`
- `esp_wifi_sta_itwt_send_probe_req()`
- `esp_wifi_sta_itwt_set_target_wake_time_offset()`

# $${\color{red} \text{2.2.1}}$$

## Features

- Allow external code to override Hosted BT Tx function by making it a `weak` reference

# $${\color{red} \text{2.2.0}}$$

## Features

- Add support for fragmentation of packets from sdio host to slave

# $${\color{red} \text{2.1.11}}$$

## Bug Fixes

- Fixed SoftAP operation issues
