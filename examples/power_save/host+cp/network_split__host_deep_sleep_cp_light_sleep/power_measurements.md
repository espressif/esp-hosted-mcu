# Light-sleep power

Host in **deep sleep**, coprocessor (CP) in **light sleep**, network-split. The
CP keeps the Wi-Fi association alive while the host sleeps and wakes it on
host-bound traffic. This page shows the measured parked current.

## ESP32-C5 on 2.4 GHz and 5 GHz

Bench: P4X-C5 core board v1.2, JS320 on `C5_3V3` (J35), `WIFI_PS_MIN_MODEM`,
beacon 100 TU, CP light-sleep minimum CPU 48 MHz (default). The P4 in deep
sleep adds 0.016 mA on its own rail.

| AP case | QA limit | This example (C5 CP) | Single-chip C5 (IDF) |
|---|:-:|:-:|:-:|
| 2.4 GHz DTIM 1 | 2.05 mA | 1.42 mA | 1.31 mA |
| 2.4 GHz DTIM 3 | 1.05 mA | 0.63 mA ¹ | 0.66 mA |
| 2.4 GHz DTIM 10 | 0.65 mA | 0.37 mA | 0.41 mA |
| 5 GHz DTIM 3 | 1.05 mA | 0.75 mA ¹ | 0.56 mA |
| 5 GHz DTIM 10 | 0.65 mA | 0.39 mA | 0.44 mA |

¹ Measured with CP light-sleep minimum CPU 12 MHz; the other rows use the 48 MHz default.

![C5 5 GHz DTIM 10 — 0.31 mA](image/c5_5g_dtim10_cp_min_48mhz.svg)

## Try it

Build and flash the example (see the [readme](README.md)), connect to your AP,
and put the host to sleep. To read the parked current you need a current meter
in the coprocessor's supply rail; the numbers above were taken with a Joulescope
JS320.

For an automated build → flash → sleep/wake → verify loop, the `test/` folder
has a soak harness:

```bash
python test/hw_ps_soak.py --help
```

### Measuring current (optional)

A Joulescope is **only** needed for the current numbers — without it the soak
still runs and verifies every sleep/wake cycle (just no power reading).

To measure:

1. Put the JS110 **in series with the coprocessor (C5) supply rail** — its
   `IN`/`OUT` terminals carry all of the C5's current (on the P4+C5 core board,
   use the current-measurement jumper/header for that rail).
2. Connect the JS110 to this machine over USB (close the Joulescope desktop app —
   only one process can claim the device).
3. Install the `joulescope` Python package in your test venv, then add `--power`:

   ```bash
   python test/hw_ps_soak.py --transports sdio --cycles 50 --dwell 30 --power \
       --ssid <SSID> --password <PW> \
       --host-port /dev/<P4_PORT> --cp-port /dev/<C5_PORT>
   ```
