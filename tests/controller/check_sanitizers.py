"""Run deterministic controller regressions with GCC runtime checks on Linux."""
from pathlib import Path
import subprocess
import sys

from app_harness import app_command, check_stop_scenarios

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests'))
from host_build import build_directory


def check(directory):
    binary = directory / 'founder-sanitized'
    # Apply the same flags to the controller, adapters, test code and link step.
    command = app_command(ROOT, directory, binary)
    command += ['-g1', '-fno-omit-frame-pointer', '-fsanitize=address,undefined',
                '-fno-sanitize-recover=all', '-no-pie']
    subprocess.run(command, cwd=ROOT, check=True)
    check_stop_scenarios(ROOT, binary, directory)
    subprocess.run([binary, '--quality-load'], cwd=ROOT, check=True)
    for mode in ('pause-save-warning', 'pause-release-storage', 'manual-actions',
                 'rule-resume', 'policy-capability', 'pump-window',
                 'plan-configuration-readback', 'event-readback', 'budget-readback',
                 'plan-reservation-readback', 'http-stop-order', 'history-stop-latency'):
        subprocess.run([binary, '--' + mode], cwd=ROOT, check=True)
    snapshot = directory / 'plan.bin'
    for mode in ('plan-integration', 'plan-save', 'plan-load', 'plan-history-save', 'plan-history-load'):
        subprocess.run([binary, '--' + mode, snapshot], cwd=ROOT, check=True)
    print('Controller regressions passed with AddressSanitizer and UndefinedBehaviorSanitizer')


if __name__ == '__main__':
    with build_directory('grova-sanitizers-') as build:
        check(build)
