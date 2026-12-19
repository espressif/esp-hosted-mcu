# SDIO Design

[Home](../../README.md) · [Getting Started: Linux](../getting-started-linux.md) · [Getting Started: MCU](../getting-started-mcu.md) · [Troubleshooting](../troubleshooting.md)

SDIO is the highest-throughput ESP-Hosted transport. It runs the standard SDMMC hardware protocol with SDIO commands; this page covers the wire-level protocol Hosted layers on top. For pin maps, OS configuration, and the verify step, see Getting Started: [Linux](../getting-started-linux.md#1-sdio) or [MCU](../getting-started-mcu.md#1-sdio).

---

## How the protocol works

SDIO runs the SDMMC hardware protocol with SDIO commands. The transport moves ESP-Hosted frames using a few load-bearing constants (`host/linux/eh_host_linux_kmod/driver/src/priv_include/esp_sdio_decl.h`, `common/eh_common/include/eh_common_interface.h`):

- **Block size = 512 bytes.** All DMA transfers are rounded **up to the nearest 512-byte block** (`data_left = ((len + 511) / 512) * 512`).
- **RX buffer / max frame = 1536 bytes** (smaller than SPI's 1600, chosen for block alignment).

Both directions are credit/length driven off co-processor registers — reads on `ESP_SLAVE_PACKET_LEN_REG`, writes gated by the co-processor's free-buffer counter.

### Co-processor → host (RX)

The co-processor exposes a **packet-length register** (`ESP_SLAVE_PACKET_LEN_REG`). The host reads it, masks with `0xFFFFF`, and subtracts a running `rx_byte_count` (which rolls over at `0x100000`) to learn how many new bytes are waiting.

```mermaid
sequenceDiagram
    participant C as Co-processor
    participant H as Host (SDIO master)
    C->>H: raise "new packet" interrupt
    H->>C: read ESP_SLAVE_PACKET_LEN_REG
    Note over H: new_bytes = (reg & 0xFFFFF) − rx_byte_count
    H->>C: read new_bytes, rounded up to a 512-byte multiple
    Note over H: stream mode → one read may hold<br/>several concatenated frames, walked apart by len
    H->>H: advance rx_byte_count
```

**Stream mode** (default) lets a single SDIO read carry **multiple frames concatenated**; the host walks them apart by each frame's header `len`. It is advertised to the host in the init handshake via the `SDIO_MODE` TLV (`0x18`), set from `CONFIG_EH_TRANSPORT_CP_SDIO_STREAMING_MODE`. Packet mode sends one frame per transfer (less host RAM, lower throughput).

On the MCU host, streaming RX staging slots are sized once at INIT: the advertised aggregate in software aggregation, or one max frame times the co-processor STREAM send-queue depth (14) in stream mode. See [RX staging slots](#rx-staging-slots) to keep only one of those buffers.

### Host → co-processor (TX)

Writes are **credit-based**: the co-processor publishes a rolling free-buffer counter (upper bits of the buffer register, masked with `ESP_TX_BUFFER_MASK = 0xFFF`). The host reads it, subtracts its own running `sdio_tx_buf_count` (mod `ESP_TX_BUFFER_MAX = 0x1000`) to learn how many buffers are free, and writes only if there is room — otherwise it retries and, failing that, exerts backpressure.

```mermaid
sequenceDiagram
    participant H as Host (SDIO master)
    participant C as Co-processor
    Note over H: frame dequeued for the co-processor
    H->>C: read free-buffer counter register
    Note over H: free = (CP counter − sdio_tx_buf_count) mod 0x1000
    alt enough buffers free
        H->>C: write frame (DMA, padded to a 512-byte block)
        H->>H: advance sdio_tx_buf_count
    else not enough
        Note over H: retry up to MAX_WRITE_BUF_RETRIES, then backpressure
    end
```

### Flow control

**RX backpressure** is signalled by two SDIO host-interrupt bits — start-throttle (bit 7) and stop-throttle (bit 6) — driven by the co-processor's RX queue occupancy against the `THROTTLE_HIGH`/`THROTTLE_LOW` thresholds negotiated at handshake. **TX backpressure** falls out of the credit scheme above (no free buffers → the host holds off). See [Architecture & Protocol](../architecture.md#6-priority-queues--flow-control) for the shared framing, queues, and handshake.

Code: `coprocessor/eh_cp_transport/src/eh_cp_transport_sdio.c` (co-processor), `host/linux/eh_host_linux_kmod/` (Linux), `host/mcu/eh_host_mcu_transport/` (MCU host).

---

## RX staging slots

Each streaming SDIO read on the MCU host lands in a DMA staging slot, then frames are copied out of it. The count is **Host SDIO RX staging slots** (`CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_SLOTS`, under **SDIO Configuration**). The range is 1–8. The default is 2: one aggregate stays staged while the next read fills the other slot.

Set the count to 1 when two aggregates do not fit in DMA RAM. Each slot is the size logged at boot (`preallocated N SDIO RX staging slot(s), … bytes each`), which is the co-processor's advertised E2H aggregate in software aggregation mode, or 14 × 1536 B (the co-processor STREAM send-queue depth) in stream mode. One slot uses half the staging RAM of the default. The read task waits until that buffer has been copied out before the next SDIO read, so the peak RX rate is lower and a busy slot is not dropped.

```ini
CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_SLOTS=1
```

The boot log for this setting is `preallocated 1 SDIO RX staging slot(s)`.

---

## ESP32-P4 host RX options

Six settings under **SDIO Configuration**, for an ESP32-P4 host in stream mode. All are off by default, and each can be turned on alone; none changes the co-processor or the wire format.

| Setting | What it changes |
|---|---|
| `CONFIG_ESP_HOSTED_HOST_SDIO_TASK_AFFINITY` | `0` leaves the four SDIO tasks unpinned. `1` pins all four to core 0. `2` pins read and write to core 0, and the RX drain and the Wi-Fi handoff to core 1 |
| `CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_PREFER_SRAM` | Takes the staging slots from internal DMA RAM while 96 KiB of it would stay free, otherwise from the usual allocator |
| `CONFIG_ESP_HOSTED_HOST_SDIO_RX_SINGLE_COPY` | Copies each STA/AP payload from the staging slot into the buffer handed to Wi-Fi, instead of into a packet buffer first and a second copy afterwards. If that allocation fails, the usual path is taken |
| `CONFIG_ESP_HOSTED_HOST_SDIO_TX_ACK_BATCH` | In SW_AGGR, up to four pure IPv4 TCP ACKs that are already queued share one transfer, where each small frame used to go alone. No timer and no wait |
| `CONFIG_ESP_HOSTED_HOST_SDIO_RX_CHAIN` | After a read, reads the slave's length register again at once and keeps reading while data waits, at most this many reads in a row, instead of sleeping until the next interrupt. The bus lock is released and the task yields between two reads |
| `CONFIG_ESP_HOSTED_HOST_SDIO_RX_LAZY_CLEAR` | Needs chained reads. Leaves NEW_PACKET set while data keeps coming and clears it when the length register reads zero, then looks once more. In SW_AGGR the co-processor waits until its aggregate is read, and the clear before the read was one more command on that wait |

```ini
CONFIG_ESP_HOSTED_HOST_SDIO_TASK_AFFINITY=2
CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_PREFER_SRAM=y
CONFIG_ESP_HOSTED_HOST_SDIO_RX_STAGING_SLOTS=3
CONFIG_ESP_HOSTED_HOST_SDIO_RX_SINGLE_COPY=y
CONFIG_ESP_HOSTED_HOST_SDIO_TX_ACK_BATCH=y
CONFIG_ESP_HOSTED_HOST_SDIO_RX_CHAIN=4
CONFIG_ESP_HOSTED_HOST_SDIO_RX_LAZY_CLEAR=y
```

Tested with an ESP32-C6 co-processor on ESP-Hosted 3.1.0, SDIO 4-bit at 40 MHz and ESP-IDF 6.1.1. The first five were measured together against the unchanged driver; the chained reads and the late clear only in use, without a controlled comparison. Other co-processors and hosts are not tested.

---

## MCU host packet buffers

On the MCU host, every frame that is about to be written, and every frame copied out of an SDIO read, uses one DMA buffer of the maximum SDIO frame size (1536 bytes). RX staging slots stay on their own: they hold the whole read (one aggregate in stream mode) until those frames are split out. In packet mode the read itself is one of these frame buffers.

By default each frame is allocated and freed on the DMA heap. Leave it that way while a 1536-byte DMA allocation still succeeds. That is the smaller footprint: nothing is reserved up front.

**Use a mempool for SDIO packet buffers** (`CONFIG_ESP_HOSTED_HOST_SDIO_USE_MEMPOOL`, off by default, under **SDIO Configuration**) reserves the frame buffers when the transport starts. The pool length is the host SDIO RX queue size plus 11 blocks — 3 Bluetooth, 3 serial, and 5 network — and each block is 1536 bytes. With the default RX queue of 20 that is 31 blocks (47616 bytes), taken as one contiguous DMA allocation. Transport start fails if that region is not free.

Turn the pool on when the DMA heap is fragmented: allocating one frame fails even though the free DMA bytes, added together, would still cover 1536 bytes. That shows up after a long run of mixed allocation sizes, or on a host whose internal DMA RAM is small and shared with other peripherals. A checkout from the fixed pool does not search the heap for a hole of that size.

The pool has a fixed length. When every block is in use, that TX or RX frame is dropped. The driver logs `mempool OOM start` on the first miss and `mempool OOM end` when a later allocation succeeds. The same warnings are logged when the option is off and the DMA heap cannot supply one frame; that log, with the option still off, is the signal to consider enabling it — provided a contiguous region of the full pool size is free at startup.

---

## See also

- [Architecture & Protocol](../architecture.md) — shared framing, queues, and the capability handshake.
- [Performance Tuning](performance.md) — SDIO clock, queue sizes, and per-chip configs.
- Wiring & bring-up: [Getting Started: Linux](../getting-started-linux.md#1-sdio) · [Getting Started: MCU](../getting-started-mcu.md#1-sdio).
