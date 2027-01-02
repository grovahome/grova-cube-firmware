"""Build the same native Founder application for the default and paired test profiles."""
from pathlib import Path
import runpy
import subprocess
import sys


def app_command(root, temp, binary, compiler="g++", zig=False, paired=False):
    target = "grova_founder_s3_access" if paired else "grova_founder_s3"
    api_command = [compiler] + (['c++'] if zig else [])
    for generator in ('embed_profile_catalog.py', 'embed_dashboard.py'):
        subprocess.run([sys.executable, str(root / 'tools' / generator), temp], cwd=root, check=True)
    api_command += ['-I', temp]
    api_command += ['-DGROVA_FOUNDER_APP=1', 'src/controller/dashboard_layout.cpp', 'src/controller/output_test.cpp']
    api_command += ['src/controller/sensor_offsets.cpp', 'src/controller/phase_cursor.cpp']
    api_command += ['src/controller/usage_meter.cpp']
    api_command += [
        '-std=c++17', '-Wall', '-Wextra', '-DARDUINOJSON_ENABLE_ARDUINO_STRING=1',
        '-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0', '-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',
        '-DARDUINOJSON_ENABLE_PROGMEM=0', '-Itests/controller/include', '-Itests/host/include', '-Isrc',
        '-Iinclude', f'-I.pio/libdeps/{target}/ArduinoJson/src', 'tests/controller/app_test.cpp',
        '-Itests/host/wifi_include', 'src/controller/app.cpp', 'src/controller/sensor_redundancy.cpp',
        'src/controller/virtual_sensors.cpp', 'src/controller/equipment.cpp',
        'src/controller/equipment_config.cpp', 'src/controller/equipment_journal.cpp',
        'src/controller/automation.cpp', 'src/controller/event_log.cpp', 'src/controller/history.cpp',
        'src/controller/web.cpp', 'src/modules/wifi_web.cpp', 'src/controller/profile_bindings.cpp',
        'src/controller/outputs.cpp', 'src/controller/timed_digital.cpp', 'src/modules/rest_mode.cpp',
        'src/modules/signal_registry.cpp',
    ]
    if paired:
        api_command += ['-DGROVA_PAIRED_ACCESS=1', 'src/controller/access.cpp', 'src/controller/https.cpp',
                        '-Wl,--wrap=mbedtls_ssl_close_notify', '-lsodium', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-lssl', '-lcrypto', '-lz']
    if paired or (sys.platform in ('linux', 'darwin') and not zig):
        api_command.append('-DGROVA_TEST_INFLATE=1')
        if not paired:
            api_command.append('-lz')
    else:
        # Preserve the standalone Windows/Zig fixture without a zlib SDK.
        read = runpy.run_path(str(root / 'tools/embed_dashboard.py'))['read_dashboard']
        (Path(temp) / 'dashboard_fixture.inc').write_bytes(f'R"HTML({read()})HTML"'.encode())
    return api_command + ['-o', str(binary)]


def check_pause_recovery(root, binary, directory):
    """Restart from each NVS snapshot in a fresh process with storage available."""
    subprocess.run([binary, '--pause-recovery', 'active-stop'], cwd=root, check=True)
    for fault in ('pause', 'stop', 'retry', 'release-read', 'release-commit', 'active-release'):
        snapshot = directory / f'pause-{fault}.bin'
        subprocess.run([binary, '--pause-recovery', fault, snapshot], cwd=root, check=True)
        subprocess.run([binary, '--pause-recovery', 'reboot', snapshot], cwd=root, check=True)


def check_stop_scenarios(root, binary, directory):
    for scenario in ('local', 'remote', 'pause', 'all', 'device', 'fan', 'retry'):
        subprocess.run([binary, '--stop-contract', scenario], cwd=root, check=True)
    check_pause_recovery(root, binary, directory)
    for fault in ('repair', 'fan'):
        subprocess.run([binary, '--pause-recovery', fault], cwd=root, check=True)
