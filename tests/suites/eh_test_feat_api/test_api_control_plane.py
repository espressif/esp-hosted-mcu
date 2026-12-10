# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0
"""Consolidated control-plane sweep for the native eh_host_* surface.

One emu/HW bench per transport drives the ENTIRE non-conflicting command corpus
(system + wifi scalars + struct-config + scan + gpio + coex) against the uniform
result contract `EH rc=<int> cmd=<name> [k=v ...]`. Folding these into a single
bench (was 8 separate tests) cuts ~8x bench bring-ups per transport and widens
coverage — every command is exercised on every transport in one shot.

Assertion strength:
  * scalars whose value is stable → get→set-different→get(matches)→revert(get) round-trip,
  * clamped/constrained scalars (tx_power) → set(ok)+get(well-formed),
  * scan / gpio / coex → sequenced, cap-aware (loopback / wired) per the bench caps.

Connect-dependent STA queries live in test_wifi_connected (separate bench: connect
mutates wifi state, so it cannot share the not-connected sweep's bench).
"""
import os
import re
import sys
import time

import pytest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..'))  # tests/
from infra.expect_helper import eh_test_expect, FATAL_PATTERNS
from targets.base import CAP_BT_CTRL, CAP_COEX_WIRED, CAP_GPIO_LOOPBACK, CAP_WIFI_ITWT

FAIL = FATAL_PATTERNS + ['bring-up timed out']
EX = 'system/api_exerciser'
# CP GPIO for the loopback round-trip. Must dodge every transport's own CP-side
# pins so the driven pin is never a live bus/handshake/data line:
#   spi_fd  HS=3 DR=4  bus MOSI7 MISO2 CLK6 CS10
#   spi_hd  4-line D0=7 D1=2 D2=5 D3=4 CLK6 CS10 DR=11
#   sdio    bus 18-23 ;  uart console 16/17 ;  reset 12/54
# GPIO 14 is free on all of them. (GPIO 5 is spi_hd's D2 — would fight the SPI bus;
# GPIO 4 is the spi_fd DR line — read the DR state, not the driven level.)


def _ready(bench, t, wake=False, overlay=None, cp_overlay=None):
    # wake=True asks the factory for a net-provisioned bench (emu: --net + the
    # `myssid` softap, caps gains `wifi_ap`) so a STA can actually associate.
    b = bench(EX, 'mcu_host', t, timeout='120s', wake=wake, overlay=overlay, cp_overlay=cp_overlay)
    if t == 'spi_hd':
        # Default build is 4-line; the host must switch up once the CP caps land.
        r = eh_test_expect(b['host'], r'SPI-HD data lines: 4 ',
                           fail=FAIL + [r'SPI-HD data lines: [12] '], timeout=60)
        assert r.ok, f'[{t}] data-line switch: {r.matched}'
    r = eh_test_expect(b['host'], r'EH api_exerciser ready', fail=FAIL, timeout=60)
    assert r.ok, f'[{t}] ready: {r.matched}'
    return b['host'], b['caps']


def _component_version():
    """The CP and host report the component version; idf_component.yml is its source."""
    yml = os.path.join(os.path.dirname(__file__), '..', '..', '..', 'idf_component.yml')
    with open(yml) as f:
        return re.search(r'^version:\s*"([^"]+)"', f.read(), re.M).group(1)


def _ok(host, t, cmd, extra=''):
    """Assert the command returns rc=0 (+ optional trailing field pattern)."""
    host.write(cmd)
    pat = r'EH rc=0 cmd=' + cmd.split()[0] + ((' ' + extra) if extra else '')
    r = eh_test_expect(host, pat, fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] {cmd}: {r.matched}'


def _drivable(host, t, cmd):
    """Assert the command produces a well-formed line (any rc, no crash)."""
    host.write(cmd)
    r = eh_test_expect(host, r'EH rc=-?\d+ cmd=' + cmd.split()[0], fail=FAIL, timeout=30)
    assert r.ok, f'[{t}] {cmd} drivable: {r.matched}'


def _reaches_cp(host, t, cmd):
    """Assert any rc except -1 (ESP_FAIL), which the host returns without
    sending anything when a request has no composer or no response parser.

    Sound only where the call is expected to succeed: ESP_FAIL is itself a
    documented return of some Wi-Fi APIs, so on a failure path rc=-1 cannot
    tell "never sent" from "the coprocessor tried and IDF refused"."""
    host.write(cmd)
    base = cmd.split()[0]
    r = eh_test_expect(host, r'EH rc=(?!-1\b)-?\d+ cmd=' + base, fail=FAIL, timeout=30)
    assert r.ok, f'[{t}] {cmd}: no result other than ESP_FAIL: {r.matched}'


def _rc(host, t, cmd, rcs, extra=''):
    """Assert the command returns one of `rcs` (+ optional trailing field pattern); returns the rc."""
    mark = _mark(host)
    host.write(cmd)
    alt = '|'.join(str(x) for x in rcs)
    pat = rf'EH rc=({alt}) cmd=' + cmd.split()[0] + ((' ' + extra) if extra else r'\b')
    r = eh_test_expect(host, pat, fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] {cmd}: want rc in {rcs}: {r.matched}'
    return int(re.search(pat, _since(host, mark)).group(1))


# esp_err_t values the BLE TX power step expects.
INVALID_ARG, INVALID_STATE, NOT_SUPPORTED = 0x102, 0x103, 0x106


def _bt_tx_power(host, t, caps):
    """BLE TX power on the CP controller. Chip-agnostic: N12/N0/P3/P9 exist on
    every chip; P1 only on ESP32 (an alias of P3); ESP32 has no _enhanced API."""
    # A host built without BLE TX power (e.g. for an ESP32-S2 CP) has no bt_* commands.
    mark = _mark(host)
    host.write('bt_ctrl')
    r = eh_test_expect(host, r'EH rc=-1 cmd=bt_ctrl|Unrecognized command', fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] bt_ctrl probe: {r.matched}'
    if 'cmd=bt_ctrl' not in _since(host, mark):
        return
    _drivable(host, t, 'bt_ctrl disable')
    _drivable(host, t, 'bt_ctrl deinit')
    # Argument checks: host (not a level name) and CP (type out of range), any state.
    _rc(host, t, 'bt_txpwr_set 11 7', [INVALID_ARG])
    # A CP built without BLE TX power has no handler: NOT_SUPPORTED, nothing more to test.
    if _rc(host, t, 'bt_txpwr_set 12 P9', [INVALID_ARG, NOT_SUPPORTED]) == NOT_SUPPORTED:
        return
    # Controller idle: the CP refuses without calling IDF.
    _rc(host, t, 'bt_txpwr_set 11 P9', [INVALID_STATE])
    _rc(host, t, 'bt_txpwr_get 11', [-1], 'level=INVALID')
    if CAP_BT_CTRL not in caps:
        return
    _ok(host, t, 'bt_ctrl init')
    _ok(host, t, 'bt_ctrl enable')
    for lvl in ('N12', 'N0', 'P3', 'P9'):
        _ok(host, t, f'bt_txpwr_set 11 {lvl}')
        _ok(host, t, 'bt_txpwr_get 11', f'level={lvl}')
    if _rc(host, t, 'bt_txpwr_set 11 P1', [0, NOT_SUPPORTED]) == 0:
        _ok(host, t, 'bt_txpwr_get 11', 'level=P3')
    if _rc(host, t, 'bt_txpwr_set_enh 0 0 P9', [0, NOT_SUPPORTED]) == 0:
        _ok(host, t, 'bt_txpwr_get_enh 0 0', 'level=P9')
        _rc(host, t, 'bt_txpwr_set_enh 8 0 P9', [NOT_SUPPORTED])
    # IDF API (compat esp_bt.h): write back the native value it reads; the level holds.
    _ok(host, t, 'bt_txpwr_set 11 P9')
    mark = _mark(host)
    host.write('bt_txpwr_get_idf 11')
    pat = r'EH rc=0 cmd=bt_txpwr_get_idf native=(\d+)'
    r = eh_test_expect(host, pat, fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] bt_txpwr_get_idf: {r.matched}'
    native = re.search(pat, _since(host, mark)).group(1)
    _ok(host, t, f'bt_txpwr_set_idf 11 {native}')
    _ok(host, t, 'bt_txpwr_get 11', 'level=P9')
    _ok(host, t, 'bt_ctrl disable')
    _ok(host, t, 'bt_ctrl deinit')


def _wifi_restore(host):
    host.write('wifi_restore')
    eh_test_expect(host, r'EH rc=-?\d+ cmd=wifi_restore', fail=FAIL, timeout=60)


def _get_is(host, t, get_cmd, field, val):
    """Assert a getter returns rc=0 with field=val."""
    base = get_cmd.split()[0]
    host.write(get_cmd)
    r = eh_test_expect(host, rf'EH rc=0 cmd={base}.*{field}={val}(\b|$)', fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] {get_cmd} expected {field}={val}: {r.matched}'


def _roundtrip(host, t, get_cmd, field, set_fmt, v1, v2):
    """Prove the setter changes state and the getter reflects it, non-destructively:
    set v1 → get(v1) → set v2 → get(v2) → set v1 → get(v1) (revert to baseline v1)."""
    for v in (v1, v2, v1):
        _ok(host, t, set_fmt.format(v))
        _get_is(host, t, get_cmd, field, v)


# The full ~40-RPC sweep runs on all four wires. spi_fd used to wedge under this
# volume — an EMULATOR-ONLY deadlock (never firmware: HS/DR are physical GPIO lines
# on real HW): the esp-emu SPI bridge multiplexed async HS/DR GPIO frames + SPI
# responses on one unix socket, and under load the CP-emu's send buffer filled while
# the host-emu drained lazily → the handshake assert never reached the host. Fixed in
# esp-emu (spi_bridge: HS/DR now ride a dedicated second socket — <path>.gpio —
# separate from SPI data, so a handshake edge can never queue behind a bulk response;
# mirrors the real wiring where HS/DR are their own pins read off-bus).
@pytest.mark.system
@pytest.mark.parametrize('transport', [
    pytest.param('sdio', marks=pytest.mark.sanity),  # sanity: full RPC sweep on the reliable wire
    'sdio_1', 'uart', 'spi_hd', 'spi_fd',
])
@pytest.mark.second_chance
@pytest.mark.xdist_group("emu_heavy")  # serialize: spi_fd RPC stalls if the emu is CPU-starved under parallel load
def test_control_plane(bench, transport, bench_gpio, request):
    host, caps = _ready(bench, transport)
    t = transport
    # The band-mode and protocol setters below persist in CP Wi-Fi NVS and survive
    # reflash: without a restore the board stays 11b/g for every later Wi-Fi test.
    request.addfinalizer(lambda: _wifi_restore(host))

    # ── system ──────────────────────────────────────────────────────────
    _ok(host, t, 'sys_fw_version', 'ver=' + re.escape(_component_version()))

    # Heartbeat interval range is 1 s..7 days: outside is rejected, not
    # clamped (2.x behaviour). A 1 s heartbeat must tick within a few seconds,
    # which a clamp to 10 s would not.
    for sec in (0, 604801):
        host.write(f'sys_heartbeat 1 {sec}')
        r = eh_test_expect(host, r'EH rc=-?[1-9]\d* cmd=sys_heartbeat', fail=FAIL, timeout=20)
        assert r.ok, f'[{t}] sys_heartbeat {sec}s not rejected: {r.matched}'
    _ok(host, t, 'sys_heartbeat 1 604800')
    _ok(host, t, 'sys_heartbeat 1 1')
    for _ in range(2):
        r = eh_test_expect(host, r'EH event cp_heartbeat \d+', fail=FAIL, timeout=4)
        assert r.ok, f'[{t}] no 1 s heartbeat: {r.matched}'
    _ok(host, t, 'sys_heartbeat 0')
    _ok(host, t, 'sys_get_mac sta', r'mac=([0-9a-f]{2}:){5}[0-9a-f]{2}')
    _ok(host, t, 'sys_get_mac ap', r'mac=([0-9a-f]{2}:){5}[0-9a-f]{2}')
    # set_mac needs the iface stopped; on a started stack it may reject — assert
    # the RPC path is well-formed either way (getter above is the strict check).
    _drivable(host, t, 'sys_set_mac sta 02:00:00:11:22:33')
    _ok(host, t, 'sys_app_desc', r'proj=\S+ ver=\S+ idf=\S+ sha=(?!0{64})[0-9a-f]{64} magic=abcd5432 sv=0 time= date= efuse=0-0 mmu=0')

    # ── wifi scalar round-trips (set v1→get→set v2→get→revert v1) ─────────
    _roundtrip(host, t, 'wifi_get_ps', 'ps', 'wifi_set_ps {}', 0, 2)
    _roundtrip(host, t, 'wifi_get_country', 'cc', 'wifi_set_country {} 0', 'US', 'JP')
    _roundtrip(host, t, 'wifi_get_inactive_time sta', 'sec', 'wifi_set_inactive_time sta {}', 5, 10)
    # setter + getter both exercised; the radio clamps/normalizes the value, so
    # assert the getter is well-formed rather than an exact echo of what was set.
    _drivable(host, t, 'wifi_set_channel 6');         _ok(host, t, 'wifi_get_channel', r'chan=\d+')
    # protocol/bandwidth setters are radio-reconfig HARD STOPS — moved to the end of
    # this test (see the tail) so their CP stall can't starve the RPCs below them.
    _ok(host, t, 'wifi_set_max_tx_power 40');         _ok(host, t, 'wifi_get_max_tx_power', r'power=-?\d+')
    _drivable(host, t, 'wifi_set_band 1');            _ok(host, t, 'wifi_get_band', r'band=\d+')
    _drivable(host, t, 'wifi_set_band_mode 1');       _ok(host, t, 'wifi_get_band_mode', r'band_mode=\d+')

    # negative: a missing required arg is rejected (rc!=0, err=USAGE), no crash
    host.write('wifi_set_ps')
    r = eh_test_expect(host, r'EH rc=-1 cmd=wifi_set_ps err=USAGE', fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] wifi_set_ps usage guard: {r.matched}'

    # ── wifi struct-config round-trips ────────────────────────────────────
    # STA config (mode stays STA): staged SSID must survive set→get.
    _ok(host, t, 'wifi_set_mode 1'); _ok(host, t, 'wifi_get_mode', 'mode=1')
    for c in ('wifi_cfg_reset', 'wifi_cfg_set sta_ssid testnet',
              'wifi_cfg_set sta_channel 6', 'wifi_set_config sta'):
        _ok(host, t, c)
    _ok(host, t, 'wifi_get_config sta', 'ssid=testnet')
    # bssid-pinned STA config marshals.
    for c in ('wifi_cfg_reset', 'wifi_cfg_set sta_ssid pinned',
              'wifi_cfg_set sta_bssid aa:bb:cc:dd:ee:ff', 'wifi_set_config sta'):
        _ok(host, t, c)
    # AP config needs APSTA so the AP iface is live; SSID must survive set→get.
    _ok(host, t, 'wifi_set_mode 3'); _ok(host, t, 'wifi_get_mode', 'mode=3')
    for c in ('wifi_cfg_reset', 'wifi_cfg_set ap_ssid apnet',
              'wifi_cfg_set ap_channel 6', 'wifi_set_config ap'):
        _ok(host, t, c)
    _ok(host, t, 'wifi_get_config ap', 'ssid=apnet')
    # AP-side getters (APSTA live): well-formed with zero associated STAs on emu —
    # sta_list returns num=0; get_sta_aid for an absent STA rejects cleanly.
    # (wifi_deauth_sta is a hard stop — see the tail — so it isn't run mid-sweep.)
    # The AP was created moments ago, so num can only be 0.
    _ok(host, t, 'wifi_ap_get_sta_list', 'num=0')
    _drivable(host, t, 'wifi_ap_get_sta_aid 24:0a:c4:00:00:09')
    _ok(host, t, 'wifi_set_mode 1')  # back to STA for a sane end state
    # NULL-arg guard: host-side returns non-zero + err field, never crashes.
    host.write('wifi_set_config_null')
    r = eh_test_expect(host, r'EH rc=-?[1-9]\d* cmd=wifi_set_config_null err=\w+', fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] null-arg guard: {r.matched}'

    # ── scan (sequenced: clear → count → start → stop → dump) ─────────────
    _ok(host, t, 'wifi_clear_ap_list')
    _ok(host, t, 'wifi_scan_get_ap_num', r'num=\d+')
    _drivable(host, t, 'wifi_scan_start 1')   # emu scan support varies; HW scans for real
    _drivable(host, t, 'wifi_scan_stop')

    # Count before dumping: scan_get_ap_records consumes the AP list.
    host.write('wifi_scan_get_ap_num')
    scanned = eh_test_expect(host, r'EH rc=0 cmd=wifi_scan_get_ap_num num=[1-9]\d*',
                             fail=FAIL, timeout=20).ok
    if not scanned:
        _drivable(host, t, 'wifi_scan_dump')   # nothing in range
    else:
        host.write('wifi_scan_dump')
        r = eh_test_expect(host, r'EH scan ap ssid=.* rssi=-\d+ ch=\d+ phy=\d{7}',
                           fail=FAIL, timeout=30)
        assert r.ok, f'[{t}] scan record lost rssi or phy bits: {r.matched}'

        # The unfiltered scan above found APs, so a filter on a name that
        # cannot exist must find none. Needs no particular AP on air.
        _ok(host, t, 'wifi_clear_ap_list')
        _drivable(host, t, 'wifi_scan_start 1 eh-no-such-ssid')
        _ok(host, t, 'wifi_scan_get_ap_num', 'num=0')

    _ok(host, t, 'wifi_clear_fast_connect')

    # ── misc wifi (drivable: storage set, restore, idempotent disconnect) ─
    _ok(host, t, 'wifi_set_storage 0')
    _drivable(host, t, 'wifi_disconnect')

    # ── gpio expander (loopback round-trip where the bench models it) ─────
    loopback = CAP_GPIO_LOOPBACK in caps
    _ok(host, t, 'gpio_init')

    # A pin the transport owns must be refused. The coprocessor reserved SPI,
    # SPI-HD and UART pins but not SDIO ones, on the reasoning that SDIO pins
    # are SoC-fixed. Fixed numbers do not stop gpio_set_direction from
    # reconfiguring the pad: the bus died mid-command and the host aborted on
    # TRANSPORT_FAILURE. rc must be non-zero AND the link must survive, which
    # the commands after this one prove.
    reserved = bench_gpio.get('reserved')
    if reserved is not None:
        # All of them: a single-pin check passes with the rest of the mask empty.
        pins = reserved if isinstance(reserved, list) else [reserved]
        for pin_r in pins:
            host.write(f'gpio_set_direction {pin_r} 2')
            r = eh_test_expect(host, r'EH rc=-?[1-9]\d* cmd=gpio_set_direction',
                               fail=FAIL, timeout=20)
            assert r.ok, (f'[{t}] transport pin {pin_r} was not refused: '
                          f'{r.matched}')
        _ok(host, t, 'gpio_init')   # link still up after every refusal

    pin = bench_gpio.get('pin')
    if pin is None:
        pass   # undeclared: could be a bus line, a strap or the wake pin
    else:
        _ok(host, t, f'gpio_set_direction {pin} 2')  # OUTPUT
        for level in (1, 0):
            _ok(host, t, f'gpio_set_level {pin} {level}')
            pat = (rf'EH rc=0 cmd=gpio_get_level level={level}' if loopback
                   else r'EH rc=0 cmd=gpio_get_level level=[01]')
            host.write(f'gpio_get_level {pin}')
            r = eh_test_expect(host, pat, fail=FAIL, timeout=20)
            assert r.ok, f'[{t}] gpio_get_level ({"loopback" if loopback else "drivable"}): {r.matched}'
        _ok(host, t, f'gpio_input_enable {pin}')
        _ok(host, t, f'gpio_set_pull_mode {pin} 1')
        _ok(host, t, f'gpio_reset_pin {pin}')

    # ── wifi iTWT (individual TWT; auto-enabled on HE-capable slaves) ──────
    # No AP/TWT peer on emu, so the setup family may reject — assert each RPC
    # round-trips cleanly (well-formed line, any rc, no crash).
    if CAP_WIFI_ITWT in caps:
        _drivable(host, t, 'wifi_itwt_setup')
        _drivable(host, t, 'wifi_itwt_suspend 0 100')
        _drivable(host, t, 'wifi_itwt_probe 500')
        _drivable(host, t, 'wifi_itwt_offset 0')
        _drivable(host, t, 'wifi_itwt_teardown 0')
        _drivable(host, t, 'wifi_itwt_flow_status')


    # ── external coex (config succeeds only where the coex wires exist) ───
    wired = CAP_COEX_WIRED in caps
    _ok(host, t, 'coex_init')
    for cmd in ('coex_set_work_mode 0', 'coex_set_grant_delay 10',
                'coex_set_validate_high 1', 'coex_disable'):
        if wired:
            _ok(host, t, cmd)
        else:
            _drivable(host, t, cmd)

    # ── BLE TX power (CP BT controller) ───────────────────────────────────
    _bt_tx_power(host, t, caps)

    # ── radio-reconfig / AP HARD STOPS, run LAST ──────────────────────────
    # wifi_set_protocol / wifi_set_bandwidth kick off a phymode + iTWT reconfig,
    # and wifi_deauth_sta drives the AP deauth path — each blocks the CP's RPC
    # handler for ~40s under emulation (no real radio to complete the op). Placed
    # at the very end so that stall can never starve an upstream RPC; drive the
    # path only, tolerant of the emu rc.
    _drivable(host, t, 'wifi_set_protocol sta 0x0b')
    _drivable(host, t, 'wifi_set_bandwidth sta 1')
    _drivable(host, t, 'wifi_deauth_sta 1')


# The features these tests need, also set in the exerciser's own sdkconfig.defaults.
# The emulator runs its superset images instead (host_super, cp_full), which lack
# some of them, so the tests name all of them.
EXT_HOST_OVL = ('CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_ENT=y',
                'CONFIG_ESP_HOSTED_HOST_FEAT_WIFI_EXT_DPP=y',
                'CONFIG_ESP_HOSTED_HOST_FEAT_MEM_MONITOR=y')
# Without Suite-B the CP's IDF call returns ESP_FAIL, the same value the host
# returns when it sends nothing.
EXT_CP_OVL = ('CONFIG_ESP_WIFI_ENTERPRISE_SUPPORT=y', 'CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_ENT=y',
              'CONFIG_ESP_WIFI_SUITE_B_192=y',
              'CONFIG_ESP_WIFI_DPP_SUPPORT=y', 'CONFIG_ESP_HOSTED_CP_FEAT_WIFI_EXT_DPP=y',
              'CONFIG_ESP_HOSTED_CP_FEAT_DEBUG=y', 'CONFIG_ESP_HOSTED_CP_FEAT_DEBUG_MEM_MONITOR=y')
EXT_RESTORE = ('wifi_ent_clear_identity', 'wifi_ent_clear_username', 'wifi_ent_clear_password',
               'wifi_ent_clear_new_password', 'wifi_ent_clear_ca_cert', 'wifi_ent_clear_cert_key',
               'wifi_ent_set_time_check 0', 'wifi_ent_enable 0', 'wifi_dpp_deinit',
               'sys_mem_monitor 1')


def _ext_restore(host):
    for cmd in EXT_RESTORE:
        host.write(cmd)
        eh_test_expect(host, r'EH rc=-?\d+ cmd=' + cmd.split()[0], fail=FAIL, timeout=20)
    _wifi_restore(host)


def _field(host, t, cmd, pat):
    """Runs cmd, asserts rc=0 and returns the first group of pat in its line."""
    mark = _mark(host)
    host.write(cmd)
    full = r'EH rc=0 cmd=' + cmd.split()[0] + ' ' + pat
    r = eh_test_expect(host, full, fail=FAIL, timeout=20)
    assert r.ok, f'[{t}] {cmd}: {r.matched}'
    return re.search(full, _since(host, mark)).group(1)


def _ext_ready(bench, t, request):
    host, caps = _ready(bench, t, overlay=EXT_HOST_OVL, cp_overlay=EXT_CP_OVL)
    request.addfinalizer(lambda: _ext_restore(host))
    return host, caps


# RPCs the control_plane sweep does not reach, one test per feature. A getter that
# reads back what the setter wrote, a CP value in the response, or a CP-side
# argument check proves the CP handler ran. Checks of known bugs come last in
# each test, so a failure there cannot hide the checks before it.
EXT_WIRES = ['sdio']


@pytest.mark.system
@pytest.mark.parametrize('transport', EXT_WIRES)
def test_ext_wifi_enterprise(bench, transport, request):
    host, _ = _ext_ready(bench, transport, request)
    t = transport
    # Only the time-check flag can be read back. The other setters are checked by
    # rc=0 from the CP; the clear calls return void, so rc=0 there means "sent".
    _roundtrip(host, t, 'wifi_ent_get_time_check', 'disable', 'wifi_ent_set_time_check {}', 0, 1)
    _ok(host, t, 'wifi_ent_enable 1')
    for f in ('identity', 'username', 'password', 'new_password'):
        _ok(host, t, f'wifi_ent_set_{f} eh-{f}')
        _ok(host, t, f'wifi_ent_clear_{f}')
    # The CP takes requests up to 16 KiB: a 16000 B cert fits. It drops a 17000 B
    # one without a reply, so the host times out (rc=-1) and the link stays up.
    for n in (2048, 8000, 12000, 16000):
        _ok(host, t, f'wifi_ent_set_ca_cert {n}')
    _rc(host, t, 'wifi_ent_set_ca_cert 17000', [-1])
    _ok(host, t, 'wifi_ent_get_time_check', 'disable=0')
    _ok(host, t, 'wifi_ent_clear_ca_cert')
    _ok(host, t, 'wifi_ent_set_cert_key 2048 1700 keypw')
    _ok(host, t, 'wifi_ent_clear_cert_key')
    for m in (0, 1, 4):
        _ok(host, t, f'wifi_ent_set_ttls_phase2 {m}')
    for cmd in ('wifi_ent_set_suiteb 1', 'wifi_ent_set_suiteb 0', 'wifi_ent_set_pac_file 2048',
                'wifi_ent_set_fast_params 1 2 1', 'wifi_ent_use_cert_bundle 1',
                'wifi_ent_use_cert_bundle 0', 'wifi_ent_enable 0'):
        _ok(host, t, cmd)
    _ok(host, t, 'wifi_ent_set_domain_name eh.example')
    _ok(host, t, 'wifi_ent_set_eap_methods 15')


@pytest.mark.system
@pytest.mark.parametrize('transport', EXT_WIRES)
def test_ext_wifi_dpp(bench, transport, request):
    host, _ = _ext_ready(bench, transport, request)
    t = transport
    # The URI the CP generates comes back as an event, with the info string when
    # the host gives one.
    for info, uri in (('', r'DPP:C:81/6;M:[0-9a-f:]+;K:'),
                      (' eh-test', r'DPP:C:81/6;M:[0-9a-f:]+;I:eh-test;K:')):
        _ok(host, t, 'wifi_dpp_init')
        _ok(host, t, 'wifi_dpp_bootstrap 6' + info)
        r = eh_test_expect(host, r'EH event dpp_uri_ready len=\d+ uri=' + uri, fail=FAIL, timeout=20)
        assert r.ok, f'[{t}] dpp bootstrap{info}: {r.matched}'
        _ok(host, t, 'wifi_dpp_listen 1')
        _ok(host, t, 'wifi_dpp_listen 0')
        _ok(host, t, 'wifi_dpp_deinit')
    # A given private key fixes the public key in the URI: the same K: twice. The key
    # is the hex of its DER form, built as IDF's dpp-enrollee example does from a raw
    # P-256 key. Test-only key.
    key = ('30310201010420'
           'd4ae18c42c2ed25a09d0dc5031106518eb834f4975a1bf268bcf0a84b32cb708'
           'a00a06082a8648ce3d030107')
    ks = []
    for _ in range(2):
        _ok(host, t, 'wifi_dpp_init')
        mark = _mark(host)
        _ok(host, t, 'wifi_dpp_bootstrap 6 - ' + key)
        uri = r'EH event dpp_uri_ready len=\d+ uri=DPP:C:81/6;M:[0-9a-f:]+;K:([^;]+);'
        r = eh_test_expect(host, uri, fail=FAIL, timeout=20)
        assert r.ok, f'[{t}] dpp bootstrap with key: {r.matched}'
        ks.append(re.search(uri, _since(host, mark)).group(1))
        _ok(host, t, 'wifi_dpp_deinit')
    assert ks[0] == ks[1], f'[{t}] same key, different K: {ks}'


@pytest.mark.system
@pytest.mark.parametrize('transport', EXT_WIRES)
def test_ext_wifi_settings(bench, transport, substrate, request):
    host, _ = _ext_ready(bench, transport, request)
    t = transport
    # The emulator's CP is a 2.4 GHz-only C6 with a soft AP on air; a bench
    # may have neither.
    emu = substrate == 'emu'
    _ok(host, t, 'wifi_set_country_struct JP 1 13 1')
    _ok(host, t, 'wifi_get_country_struct', 'cc=JP schan=1 nchan=13 policy=1')
    base = _field(host, t, 'wifi_get_scan_params', r'(active=\d+-\d+ passive=\d+ home_dwell=\d+)')
    _ok(host, t, 'wifi_set_scan_params 50 120 360 30')
    _ok(host, t, 'wifi_get_scan_params', 'active=50-120 passive=360 home_dwell=30')
    a_min, a_max, pas, dwell = re.findall(r'\d+', base)
    _ok(host, t, f'wifi_set_scan_params {a_min} {a_max} {pas} {dwell}')
    _ok(host, t, 'wifi_get_scan_params', re.escape(base))
    _ok(host, t, 'wifi_scan_start 1')
    if emu:
        _ok(host, t, 'wifi_scan_get_ap_record', r'ssid=\S+ rssi=-\d+ ch=\d+')
    else:
        _drivable(host, t, 'wifi_scan_get_ap_record')
    # The 5 GHz values are written back unchanged; on the 2.4 GHz-only emulator CP
    # they are 0, which keeps the known bug below from failing these steps.
    proto, p5 = re.findall(r'0x[0-9a-f]+', _field(host, t, 'wifi_get_protocols sta',
                                                  r'(ghz_2g=0x[0-9a-f]+ ghz_5g=0x[0-9a-f]+)'))
    p5 = '0x0' if emu else p5
    # On a dual-band CP in auto band mode, IDF refuses the single-band getters
    # (ESP_ERR_NOT_SUPPORTED) and points to the *_protocols / *_bandwidths ones.
    dual = p5 != '0x0'
    _rc(host, t, f'wifi_set_protocols sta 0x1f {p5}', [0x102])   # 0x10 is 11a: 5 GHz only
    _ok(host, t, f'wifi_set_protocols sta 0x7 {p5}')
    _ok(host, t, 'wifi_get_protocols sta', 'ghz_2g=0x7 ')
    _ok(host, t, f'wifi_set_protocols sta {proto} {p5}')
    if dual:
        _rc(host, t, 'wifi_get_protocol sta', [0x106])
    else:
        _ok(host, t, 'wifi_get_protocol sta', f'proto=0x{int(proto, 16):02x}')
    b5 = '0' if emu else _field(host, t, 'wifi_get_bandwidths sta', r'ghz_2g=\d ghz_5g=(\d+)')
    _ok(host, t, f'wifi_set_bandwidths sta 1 {b5}')
    _ok(host, t, 'wifi_get_bandwidths sta', 'ghz_2g=1 ')
    if dual:
        _rc(host, t, 'wifi_get_bandwidth sta', [0x106])
    else:
        _ok(host, t, 'wifi_get_bandwidth sta', 'bw=1')
    for cmd in ('wifi_sta_twt_config 1 0', 'wifi_disable_pmf_config sta',
                'wifi_set_okc_support 1', 'wifi_set_okc_support 0'):
        _ok(host, t, cmd)
    # A 2.4 GHz-only CP reports no 5 GHz protocol or bandwidth.
    if emu:
        _ok(host, t, 'wifi_get_protocols sta', r'ghz_2g=0x[0-9a-f]+ ghz_5g=0x0\b')
        _ok(host, t, 'wifi_get_bandwidths sta', r'ghz_2g=\d ghz_5g=0\b')


@pytest.mark.system
@pytest.mark.parametrize('transport', EXT_WIRES)
def test_ext_system(bench, transport, bench_gpio, request):
    host, caps = _ext_ready(bench, transport, request)
    t = transport
    mac = _field(host, t, 'sys_iface_mac get 0', r'mac=([0-9a-f:]{17})')
    _ok(host, t, 'sys_iface_mac set 0 02:11:22:33:44:55', 'mac=02:11:22:33:44:55')
    _ok(host, t, 'sys_iface_mac get 0', 'mac=02:11:22:33:44:55')
    _ok(host, t, f'sys_iface_mac set 0 {mac}')
    _ok(host, t, 'sys_iface_mac get 0', f'mac={mac}')
    # The CP checks an enable: no interval, or no threshold without report_always.
    _rc(host, t, 'sys_mem_monitor 2 0 1', [0x102])
    _rc(host, t, 'sys_mem_monitor 2 10 0', [0x102])
    # The response echoes the request's config; a query (0) reads the interval set.
    _ok(host, t, 'sys_mem_monitor 2 10 1', r'config=2 interval=10 total=[1-9]\d*')
    _ok(host, t, 'sys_mem_monitor 0', r'config=0 interval=10 total=[1-9]\d*')
    _ok(host, t, 'sys_mem_monitor 1')
    pin = bench_gpio.get('pin')
    if pin is not None:
        _ok(host, t, 'gpio_init')
        _ok(host, t, f'gpio_config {pin} 2 0 0')
        for level in (1, 0):
            _ok(host, t, f'gpio_set_level {pin} {level}')
            if CAP_GPIO_LOOPBACK in caps:
                _ok(host, t, f'gpio_get_level {pin}', f'level={level}')
        _ok(host, t, f'gpio_reset_pin {pin}')

_SPI_ASSOC_FLAKE = ("emu-under-load: post-assoc wifi_sta_get_ap_info times out (rc=-1, "
    "'no response ... msg_id=294') ~1/3 on SPI under --jobs auto — the emulated C6, "
    "CPU-starved by oversubscription, stalls its RPC/app tasks after assoc while the "
    "SPI transport stays alive (HS-traced). The emu WFI wall-pacing fix (handle_wfi "
    "gated on gpspi_slave.has_bridge()) did NOT make it reliably pass — a clean 3x "
    "verification still failed 1/3 with the identical signature. NOT a transport/"
    "handshake/data-path drop. Assoc over SPI is proven on all 4 wires by "
    "wifi_sta_connect + nw_split_host_ip. allow_fail (non-blocking) + second_chance "
    "(isolated retry usually recovers it) until the emu-load starvation is actually "
    "resolved (or regression runs at non-oversubscribed concurrency).")


# ── scan against measured IDF (intent/idf-measured.md M32-M40) ──────────
SCAN_DONE = re.compile(r'EH event wifi_scan_done status=(\d+) number=(\d+)')
NOT_STARTED = 12290


def _mark(dut):
    with dut._lock:
        return len(dut._buf)


def _since(dut, mark):
    with dut._lock:
        return dut._buf[mark:]


def _scan_step(host, cmds, settle=3.0, wait=20):
    """Run cmds; return (rcs, scan-done list [(status, number)], log segment)."""
    mark = _mark(host)
    for cmd in cmds:
        host.write(cmd)
        eh_test_expect(host, r'EH rc=-?\d+ cmd=' + cmd.split()[0], fail=FAIL, timeout=wait)
    time.sleep(settle)
    seg = _since(host, mark)
    rcs = [int(x) for x in re.findall(r'EH rc=(-?\d+) cmd=wifi_scan_\w+', seg)]
    done = [(int(a), int(b)) for a, b in SCAN_DONE.findall(seg)]
    return rcs, done, seg


def _scan_checks(host, ssid, bad):
    """Idle station, started: every row's rc and SCAN_DONE as IDF posts them."""
    def row(name, ok, got):
        if not ok:
            bad.append(f'{name}: {got}')

    _ok_rc = lambda rcs: rcs and all(r == 0 for r in rcs)
    host.write('wifi_stop')
    eh_test_expect(host, r'EH rc=0 cmd=wifi_stop', fail=FAIL, timeout=20)
    rcs, done, _ = _scan_step(host, ['wifi_scan_start 1'], settle=2)
    row('M32 scan before start', rcs == [NOT_STARTED] and not done, (rcs, done))
    host.write('wifi_start')
    eh_test_expect(host, r'EH rc=0 cmd=wifi_start', fail=FAIL, timeout=20)
    time.sleep(1)

    rcs, done, seg = _scan_step(host, ['wifi_clear_ap_list', 'wifi_scan_start 1'])
    row('M33 blocking active', _ok_rc(rcs) and len(done) == 1 and done[0][0] == 0 and done[0][1] >= 1,
        (rcs, done))
    rc_at, ev_at = seg.find('cmd=wifi_scan_start'), seg.find('EH event wifi_scan_done')
    row('M33 SCAN_DONE before the blocking scan returns', 0 <= ev_at < rc_at, (ev_at, rc_at))

    host.write('wifi_scan_dump')
    mark = _mark(host)
    rec = rf'EH scan ap ssid="?{re.escape(ssid)}"? rssi=-\d+ ch=(\d+)'
    m = eh_test_expect(host, rec, fail=FAIL, timeout=20)
    found = re.search(rec, _since(host, mark)) if m.ok else None
    if not found:
        bad.append(f'scan dump has no record for {ssid}')
    else:
        ch = int(found.group(1))
        other = 6 if ch != 6 else 11
        rcs, done, _ = _scan_step(host, [f'wifi_scan_start 1 {ssid} {ch}'])
        row(f'M34 channel {ch}', _ok_rc(rcs) and done == [(0, 1)], (rcs, done))
        rcs, done, _ = _scan_step(host, [f'wifi_scan_start 1 {ssid} {other}'])
        row(f'M34 channel {other}', _ok_rc(rcs) and done == [(0, 0)], (rcs, done))

    rcs, done, _ = _scan_step(host, ['wifi_scan_start 1 - 0 0 passive'], settle=4, wait=30)
    row('M33 blocking passive', _ok_rc(rcs) and len(done) == 1 and done[0][0] == 0 and
        done[0][1] >= 1, (rcs, done))

    rcs, done, _ = _scan_step(host, ['wifi_scan_start 0'], settle=8)
    row('M35 non-blocking', _ok_rc(rcs) and len(done) == 1 and done[0][0] == 0, (rcs, done))
    rcs, done, _ = _scan_step(host, ['wifi_scan_start 0', 'wifi_scan_start 0'], settle=8)
    row('M36 non-blocking while scanning', _ok_rc(rcs) and [d[0] for d in done] == [1, 0],
        (rcs, done))
    rcs, done, _ = _scan_step(host, ['wifi_scan_start 0', 'wifi_scan_stop'], settle=3)
    row('M37 stop while scanning', _ok_rc(rcs) and [d[0] for d in done] == [1], (rcs, done))
    rcs, done, _ = _scan_step(host, ['wifi_scan_stop'], settle=2)
    row('M38 stop idle', rcs == [0] and not done, (rcs, done))


@pytest.mark.system
@pytest.mark.wifi
@pytest.mark.parametrize('transport', [
    pytest.param('sdio', marks=pytest.mark.sanity),  # sanity: connect path on the reliable wire
    'uart',
    'spi_hd',
    'spi_fd',
])
@pytest.mark.second_chance
@pytest.mark.xdist_group("emu_heavy")  # serialize: spi_fd assoc flakes under parallel load
def test_wifi_connected(bench, transport, sta_ap):
    """Connect to the bench's AP, then assert the connect-only STA queries return
    live data. Sequence: stage sta config → set_config → connect → poll a query
    until associated → assert ap_info/rssi/aid → disconnect. Gated on the bench
    advertising an associable AP (emu virtual AP / HW creds); else skip."""
    host, caps = _ready(bench, transport, wake=True)
    t = transport
    # Cap-gate: only benches that advertise an associable AP can run this. Instant
    # skip (no wasted polling) when absent — e.g. a HW bench with no AP wired.
    if 'wifi_ap' not in caps:
        pytest.skip(f'[{t}] bench has no associable AP (no wifi_ap cap)')

    # Bench-declared; env vars override.
    ssid = os.environ.get('EH_TEST_AP_SSID') or (sta_ap or {}).get('ssid')
    pw = os.environ.get('EH_TEST_AP_PASS') or (sta_ap or {}).get('password')
    if not ssid:
        pytest.skip(f'[{t}] bench declares no AP credentials')

    _ok(host, t, 'wifi_set_mode 1')

    # A C5 boots in band mode 1 (2.4 GHz) and ends a 5 GHz connect in
    # reason 201, NO_AP_FOUND. AUTO leaves a 2.4 GHz bench unaffected.
    if (sta_ap or {}).get('band') == '5g':
        _ok(host, t, 'wifi_set_band_mode 3')   # 1=2G 2=5G 3=auto

    for c in ('wifi_cfg_reset', f'wifi_cfg_set sta_ssid {ssid}',
              f'wifi_cfg_set sta_password {pw}', 'wifi_set_config sta'):
        _ok(host, t, c)
    scan_bad = []
    _scan_checks(host, ssid, scan_bad)
    _ok(host, t, 'wifi_connect')

    # Association is async — WAIT for the STA_CONNECTED event the host surfaces on
    # its console, rather than busy-polling wifi_sta_get_ap_info. Each poll is a
    # full RPC round-trip; over the slow spi_fd emu link under parallel
    # load a poll loop keeps both emulators spinning on the bus and starves the
    # co-scheduled jobs' CPU (and the very assoc it waits on). Blocking on the
    # event lets the host idle (emu WFI-skips) so other jobs get the core.
    ev_to = 100 if t.startswith('spi') else 30  # SPI assoc on the emu is slow/variable
    r = eh_test_expect(host, r'EH event wifi_sta_connected', fail=FAIL, timeout=ev_to)
    assert r.ok, f'[{t}] STA never signalled connected to {ssid}: {r.matched}'

    # Connected — one query returns live AP data. A couple of retries absorb any
    # event→query settle, but this is NOT the old 20x poll-through-assoc loop.
    # rssi= is load-bearing: an ssid-only match passes with rssi=0. An
    # associated STA always reports a negative RSSI.
    associated = False
    for _ in range(3):
        host.write('wifi_sta_get_ap_info')
        if eh_test_expect(host,
                          rf'EH rc=0 cmd=wifi_sta_get_ap_info ssid={ssid} rssi=-\d+',
                          fail=FAIL, timeout=5).ok:
            associated = True
            break
    assert associated, (f'[{t}] ap_info did not report {ssid} with a negative '
                        f'rssi after connect event')

    # The remaining connect-only queries exercise their RPC paths. A bench
    # without a real radio answers some of them with an error, so gate on the
    # request reaching the CP rather than on rc=0.
    _reaches_cp(host, t, 'wifi_sta_get_rssi')
    _reaches_cp(host, t, 'wifi_sta_get_aid')
    _reaches_cp(host, t, 'wifi_sta_get_negotiated_phymode')

    rcs, done, seg = _scan_step(host, ['wifi_scan_start 1'])
    if not (rcs == [0] and len(done) == 1 and done[0][0] == 0 and
            'EH event wifi_sta_disconnected' not in seg):
        scan_bad.append(f'M40 scan while connected: {(rcs, done)}')
    _ok(host, t, 'wifi_disconnect')
    assert not scan_bad, f'[{t}] scan vs IDF:\n' + '\n'.join(scan_bad)
