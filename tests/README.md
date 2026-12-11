# ESP-Hosted tests

One test corpus runs on two benches: the **emulator** (no hardware) and **real
boards**. A test does not know which bench it runs on.

User guide: [docs/testing.md](../docs/testing.md).
What each test proves: [SCENARIOS.md](SCENARIOS.md).

---

## 1. Architecture

```
  python3 tools/eh.py test emu | hw   [-k …] [--regression] [--jobs N]
                    │
                    ▼
  pytest + eh plugin ── select (sanity / regression / -k), budgets, verdict line
                    │
                    ▼
  bench(example, role, transport)        one factory for every test
                    │
        ┌───────────┴─────────────────────────────┐
        ▼ emu                                     ▼ hw
  ┌─────────────┐  SDIO / SPI-FD /  ┌─────────────┐   ┌──────────┐ wire ┌──────────┐
  │ host        │  SPI-HD / UART    │ CP          │   │ host     │◄────►│ CP       │
  │ esp-emu P4  │◄──── bridge ─────►│ esp-emu C6  │   │ board    │      │ board    │
  └──────┬──────┘                   └──────┬──────┘   └────┬─────┘      └────┬─────┘
         │ user net: wake, inbound         │ modelled AP    │ serial console  │ real AP
         ▼                                 ▼                ▼                 ▼
     the test drives both consoles and reads both logs (host and CP)
```

- **Build cache.** Each firmware is built once per source + config fingerprint
  and shared by all tests that need it (`tests/.work/cache`). A change in source
  or config makes a new image. Nothing else is rebuilt.
- **Prewarm.** Before the first test, the run builds every image it needs, in
  parallel. The tests then spend no time on builds.
- **Bench caps.** The bench reports what it can do (`wake`, `net`,
  `gpio_loopback`, …). A test asks for a cap. It does not check the bench name.

## 2. Run tests

| Command | Runs |
|---|---|
| `python3 tools/eh.py test emu` | the sanity set on the emulator |
| `python3 tools/eh.py test emu --regression` | every test on the emulator |
| `python3 tools/eh.py test emu -k <expr>` | only the tests that match `<expr>` |
| `python3 tools/eh.py test emu --regression --jobs 3` | the regression, 3 tests in parallel |
| `python3 tools/eh.py test hw -k <expr>` | the same tests on real boards |
| `python3 tools/eh.py test emu-mcu --manual` | also the `manual` tests |
| `python3 tools/eh.py test emu -k <expr> --cp-overlay CONFIG_ESP_HOSTED_CP_RPC_CODEC_NANOPB=y` | the tests with every CP built with that sdkconfig line (repeatable); the CP is rebuilt with a fresh sdkconfig |
| `cmake -S tests/unit/eh_frame -B build_unit && cmake --build build_unit && ctest --test-dir build_unit` | the `eh_frame` wire-format unit test, on the build machine |
| `cmake -S tests/unit/eh_cp_pbc_msg -B build_unit_pbc_msg && cmake --build build_unit_pbc_msg && ctest --test-dir build_unit_pbc_msg` | the CP protobuf-c message ownership test (borrowed fields never freed), on the build machine |
| `cmake -S tests/unit/eh_cp_npb_evt -B build_unit_npb_evt && cmake --build build_unit_npb_evt && ctest --test-dir build_unit_npb_evt` | the CP nanopb DPP URI event, encoded by nanopb and decoded by protobuf-c as on the host, on the build machine |
| `cmake -S tests/unit/eh_cp_rpc_registry -B build_unit_rpc_registry && cmake --build build_unit_rpc_registry && ctest --test-dir build_unit_rpc_registry` | the CP RPC registry: range lookup, and RPC V1-style handlers that return their own buffer, on the build machine |
| `python3 -m pytest tests/unit/bt_tx_power --confcutdir=tests/unit/bt_tx_power` | the BLE TX power level tables against the IDF headers (`$EH_UNIT_IDF_PATH`, else `.deps/esp-idf`, else `$IDF_PATH`), on the build machine |
| `cmake -S tests/unit/eh_host_app_desc -B build_unit_app_desc && cmake --build build_unit_app_desc && ctest --test-dir build_unit_app_desc` | the host `AppGetDesc` response parser unit test, on the build machine |

- `-k` filters the chosen set. `eh.py` adds `--sanity` only when you name
  nothing.
- `--jobs auto` = CPUs / 2. Each test runs 2 emulators.
- A full regression takes approximately 2.5 h (1 h builds, 1.5 h tests). Start
  it detached (`setsid nohup …`), so that it continues when the shell closes.

## 3. Layout

```
tests/
├── suites/<feature>/    shared tests: emu and hw
├── emu-mcu/, emu-linux/ emulator-only tests (power save, Linux host)
├── unit/                host C unit tests, no target
├── fw/                  test-only firmware (CP test apps, host super image)
├── infra/               build cache, prewarm, DUTs, flasher, wake helper, reporter
├── targets/             bench providers: emu.py, serial.py (hw), linux.py, rpi.py
├── boards/              board configs for real benches (p4-c5-core-board.json)
├── conftest.py          fixtures (bench, wifi_ap) and the selection plugin
└── pytest.ini           marks, timeouts
```

## 4. Marks and verdict

| Mark | Meaning |
|---|---|
| `sanity` | the fast set; it runs when you name nothing |
| `allow_fail(reason)` | a known open bug; a failure does not fail the run |
| `second_chance` | one rerun for a known emulator flake |
| `retired` | another test covers it; it never runs |
| `manual(reason)` | runs only when its file or node id is named, or with `--manual`; not counted as skipped |
| `wifi`, `nw_split`, `power_save`, … | feature tags, for `-k` and `-m` |

The run ends with one verdict line:

```
eh verdict: 245 passed · 2 allow_fail ⊗ · 12 blocking ✗ · 5 skipped  →  RED
```

## 5. Logs

```
tests/.work/runs/<date-time>/
├── live.log             the console of the run
├── events.jsonl         one line per test start and end
├── report.md            the summary
└── logs/<test>[.FAIL]/  host*.log, cp*.log, build logs, flash.log (hw)
```

## 6. Real boards

Write the bench in `tests/lab.local.json`. Git ignores this file. Do not commit it.

```json
{
  "host_port": "/dev/serial/by-id/<host>",
  "cp_port": "/dev/serial/by-id/<cp>",
  "host_target": "esp32p4", "cp_target": "esp32c5",
  "board": "p4-c5-core-board",
  "transports": ["sdio"],
  "wifi_ap": {"ssid": "<ssid>", "password": "<password>"}
}
```

- Use `/dev/serial/by-id/` names. The `ttyN` numbers change when you re-plug.
- The flasher writes only what changed (app image hash, partition layout).
- The build log masks secrets (`*PASSWORD*`, `*PSK*`, …).
- Some tests use emulator-only helpers (inbound traffic, the fixed emulator
  lease). On a bench, these parts need a bench variant.

### Wi-Fi AP profiles

Save each AP once. The file is `~/.config/esp_hosted/wifi_aps.json`, and all
checkouts use it:

```sh
python3 -m infra.wifi_aps add --name office-2g --location office \
    --ssid <ssid> --password <password> --band 2g --subnet 192.168.50.0/24
python3 -m infra.wifi_aps list        # passwords masked
python3 -m infra.wifi_aps which       # the AP this machine selects now
```

A run selects the AP in this order:

1. `EH_TP_SSID` and `EH_TP_PASS`, if you set them.
2. `EH_WIFI=<words>`. Each word must match a profile field (name, location,
   SSID, band, subnet, tags). Example: `EH_WIFI="home 5g"`.
3. The location. This is the profile whose `subnet` contains an address of
   this machine. That address is also the iperf peer (`EH_TP_PEER`), unless
   the profile sets `peer`.
4. `wifi_ap` in `tests/lab.local.json`, then in `tests/env.json`.

A 2.4 GHz-only coprocessor never selects a `5g` profile. The run fails and
lists the candidates if `EH_WIFI` matches zero or several profiles, or if the
location matches several.

## 7. Add a test

1. Select the feature folder in `suites/` (or `emu-mcu/` if the test needs the emulator).
2. Get a bench: `b = bench('<example>', 'mcu_host', transport)`.
3. Drive the console, read the log, assert one expected outcome.
4. Count events in the full log, not at the first match, so that a duplicate fails.
5. Run it: `python3 tools/eh.py test emu -k <name>`.
