"""Exercise the application, pump journal and real fan modules together on a host."""
from pathlib import Path
import subprocess
import sys

from app_harness import app_command, check_pause_recovery

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
from host_build import build_directory


def build_command(directory):
    command = app_command(ROOT, directory, directory / 'stop-tests')
    fan_sources = sorted((ROOT / 'src/modules').glob('fan*.cpp'))
    return command + ['-DGROVA_TEST_REAL_FANS', *fan_sources]


def scenarios(binary):
    for action in ('pause', 'stop-all'):
        for storage in ('ok', 'reject'):
            subprocess.run([binary, '--plan-stop-order', action, storage], cwd=ROOT, check=True)
    for args in [('--event-readback',), ('--event-readback', 'marker'),
                 ('--event-readback', 'transient'), ('--budget-readback',)]:
        subprocess.run([binary, *args], cwd=ROOT, check=True)
    check_pause_recovery(ROOT, binary, binary.parent)
    # Check the OTA interlock with the production fan driver and a mocked PWM pin.
    before, after = binary.parent / 'released.bin', binary.parent / 'paused.bin'
    for args in [('--plan-save', before), ('--ota-boot-accept', before),
                 ('--ota-boot-output', before, after), ('--plan-paused-load', after)]:
        subprocess.run([binary, *args], cwd=ROOT, check=True)
    print('Founder OTA: idle fans accepted, 1/255 PWM blocked confirmation and held Pause on reboot')
    print('Real fan PWM stopped before journal writes and manual event faults revoked release')


if __name__ == '__main__':
    with build_directory('grova-stop-') as build:
        subprocess.run(build_command(build), cwd=ROOT, check=True)
        scenarios(build / 'stop-tests')
