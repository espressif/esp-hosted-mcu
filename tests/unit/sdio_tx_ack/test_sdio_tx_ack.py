# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: Apache-2.0
"""eh_sdio_tx_ack.h classifier unit test: built with the host C compiler, no target needed."""
import os
import shutil
import subprocess

import pytest

HERE = os.path.dirname(os.path.abspath(__file__))
INC = os.path.join(HERE, '..', '..', '..', 'host', 'mcu', 'eh_host_mcu_transport', 'src')


@pytest.mark.sanity
def test_sdio_tx_ack_classifier(lab_tmp):
    cc = shutil.which('cc') or shutil.which('gcc')
    if not cc:
        pytest.skip('no host C compiler')
    exe = os.path.join(str(lab_tmp), 'test_sdio_tx_ack')
    subprocess.run([cc, '-std=c99', '-Wall', '-Werror', '-fsanitize=address,undefined',
                    '-I', INC, os.path.join(HERE, 'test_sdio_tx_ack.c'), '-o', exe], check=True)
    r = subprocess.run([exe], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
    assert 'all passed' in r.stdout
