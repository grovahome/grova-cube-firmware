"""Exercise production Founder drivers with a deterministic bus and GPIO adapter."""
from itertools import permutations
from pathlib import Path
import argparse,gzip,shutil,subprocess,sys
from app_harness import app_command, check_stop_scenarios
from profile_contract_cases import profile_cases
p=argparse.ArgumentParser();p.add_argument('--compiler',default='g++');p.add_argument('--zig',action='store_true');p.add_argument('--status-output',type=Path);p.add_argument('--blank-output',type=Path);p.add_argument('--dashboard-gzip',type=Path);p.add_argument('--boot-frames',type=Path)
p.add_argument('--ota-application', type=Path, action='append', default=[],
               help='Also exercise the final OTA callback with a compiled Founder application')
p.add_argument('--save-app-harness', type=Path, help='Keep a new native executable for cross-version tests')
p.add_argument('--check-ha-discovery', action='store_true', help='Render Home Assistant climate templates with Jinja2')
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tests'))
sys.path.insert(0, str(root / 'tools'))
from host_build import build_directory
from history_archive_cases import check_history_checkpoint
from virtual_core_cases import check_virtual_core

with build_directory('grova-founder-tests-') as temp:
    intent_binary = Path(temp) / 'operation_intent_tests.exe'
    subprocess.run([a.compiler] + (['c++'] if a.zig else []) + [
        '-std=c++11', '-Wall', '-Wextra', '-Isrc', 'tests/controller/operation_intent_test.cpp',
        '-o', str(intent_binary),
    ], cwd=root, check=True)
    subprocess.run([str(intent_binary)], cwd=root, check=True)
    http_binary = Path(temp) / "http_request_tests.exe"
    subprocess.run([a.compiler] + (["c++"] if a.zig else []) + [
        "-std=c++17", "-Wall", "-Wextra", "-Isrc", "tests/controller/http_request_test.cpp",
        "-o", str(http_binary),
    ], cwd=root, check=True)
    subprocess.run([str(http_binary)], cwd=root, check=True)
    monitor_binary = Path(temp) / 'system_monitor_tests.exe'
    subprocess.run([a.compiler] + (['c++'] if a.zig else []) + [
        '-std=c++17', '-Wall', '-Wextra', '-Itests/controller/include', '-Isrc',
        '-I.pio/libdeps/grova_founder_s3/ArduinoJson/src', 'tests/controller/system_monitor_test.cpp',
        '-o', str(monitor_binary),
    ], cwd=root, check=True)
    subprocess.run([str(monitor_binary)], cwd=root, check=True)
    subprocess.run([str(monitor_binary), 'fail'], cwd=root, check=True)
    history_binary=Path(temp)/'history_tests.exe'
    subprocess.run([a.compiler]+(['c++'] if a.zig else [])+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/history_test.cpp','-o',str(history_binary)],cwd=root,check=True)
    subprocess.run([str(history_binary)],cwd=root,check=True)
    log_binary=Path(temp)/'event_log_tests.exe'
    subprocess.run([a.compiler]+(['c++'] if a.zig else [])+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/event_log_test.cpp','-o',str(log_binary)],cwd=root,check=True)
    subprocess.run([str(log_binary)],cwd=root,check=True)
    auto_binary=Path(temp)/'automation_tests.exe'
    subprocess.run([a.compiler]+(['c++'] if a.zig else [])+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/automation_test.cpp','-o',str(auto_binary)],cwd=root,check=True)
    subprocess.run([str(auto_binary)],cwd=root,check=True)
    climate_binary = Path(temp) / 'virtual_climate_tests.exe'
    climate_command = [a.compiler] + (['c++'] if a.zig else [])
    subprocess.run(climate_command + ['-std=c++17', '-Wall', '-Wextra',
                   '-Itests/controller/include', '-Isrc', 'tests/controller/virtual_climate_test.cpp',
                   '-o', str(climate_binary)], cwd=root, check=True)
    subprocess.run([str(climate_binary)], cwd=root, check=True)
    schedule_binary=Path(temp)/'schedule_tests.exe'
    subprocess.run([a.compiler]+(['c++'] if a.zig else [])+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/schedule_test.cpp','-o',str(schedule_binary)],cwd=root,check=True)
    subprocess.run([str(schedule_binary)],cwd=root,check=True)
    clock_binary = Path(temp) / 'founder_clock_tests.exe'
    subprocess.run([a.compiler] + (['c++'] if a.zig else []) + [
        '-std=c++17', '-Wall', '-Wextra', '-Itests/controller/include', '-Itests/host/include',
        '-Isrc', '-Iinclude', 'tests/controller/clock_test.cpp', 'src/controller/clock.cpp',
        '-o', str(clock_binary),
    ], cwd=root, check=True)
    subprocess.run([str(clock_binary)], cwd=root, check=True)
    for mode in ('initial', 'backup-failed', 'disabled', 'set-failed'):
        subprocess.run([str(clock_binary), '--boot-sample', mode], cwd=root, check=True)
    subprocess.run([str(clock_binary), '--timezone'], cwd=root, check=True)
    subprocess.run([str(clock_binary), '--clock-readback'], cwd=root, check=True)
    subprocess.run([str(clock_binary), '--manual-rtc'], cwd=root, check=True)
    subprocess.run([str(clock_binary), '--invalid-rtc-setting'], cwd=root, check=True)
    for key in ('rtc-policy', 'timezone'):
        subprocess.run([str(clock_binary), '--clock-commit', key], cwd=root, check=True)
    for key in ('rtc-policy', 'rtc', 'timezone'):
        subprocess.run([str(clock_binary), '--clock-probe', key], cwd=root, check=True)
    subprocess.run([str(clock_binary), '--disabled-rtc'], cwd=root, check=True)
    led_binary=Path(temp)/'led_tests.exe'
    subprocess.run([a.compiler]+(['c++'] if a.zig else [])+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/led_test.cpp','-o',str(led_binary)],cwd=root,check=True)
    subprocess.run([str(led_binary)],cwd=root,check=True)
    boot_binary=Path(temp)/'boot_tests.exe'
    boot_command=[a.compiler]+(['c++'] if a.zig else [])
    subprocess.run(boot_command+['-std=c++17','-Wall','-Wextra','-Isrc','tests/controller/boot_test.cpp','-o',str(boot_binary)],cwd=root,check=True)
    subprocess.run([str(boot_binary)]+([str(a.boot_frames)] if a.boot_frames else []),cwd=root,check=True)
    inputs_binary = Path(temp) / 'inputs_tests.exe'
    subprocess.run(boot_command + ['-std=c++17', '-Wall', '-Wextra',
                   '-Itests/controller/include', '-Isrc', '-Iinclude',
                   'tests/controller/inputs_test.cpp', 'src/controller/inputs.cpp',
                   '-o', str(inputs_binary)], cwd=root, check=True)
    subprocess.run([str(inputs_binary)], cwd=root, check=True)
    display_binary=Path(temp)/'display_tests.exe'
    display_command=[a.compiler]+(['c++'] if a.zig else [])
    subprocess.run(display_command+['-std=c++17','-Wall','-Wextra','-Itests/controller/include','-Itests/host/include','-Isrc','-Iinclude','-I.pio/libdeps/grova_founder_s3/ArduinoJson/src','-DGROVA_FOUNDER_APP=1','tests/controller/display_test.cpp','src/controller/display.cpp','src/controller/output_test.cpp','src/controller/i2c_bus.cpp','src/modules/signal_registry.cpp','-o',str(display_binary)],cwd=root,check=True)
    subprocess.run([str(display_binary)],cwd=root,check=True)
    fan_output_binary = Path(temp) / 'fan_output_tests.exe'
    subprocess.run(boot_command + [
        '-std=c++17', '-Wall', '-Wextra', '-DGROVA_FOUNDER_APP=1',
        '-Itests/controller/include', '-Itests/host/include', '-Isrc', '-Iinclude',
        '-I.pio/libdeps/grova_founder_s3/ArduinoJson/src',
        'tests/controller/fan_output_test.cpp', 'src/controller/output_test.cpp',
        'src/controller/outputs.cpp', 'src/controller/timed_digital.cpp',
        'src/modules/fan.cpp', 'src/modules/fan_arbiter.cpp', 'src/modules/fan_control.cpp',
        'src/modules/fan_demand.cpp', 'src/modules/fan_device.cpp', 'src/modules/fan_hw_driver.cpp',
        'src/modules/fan_interval.cpp', 'src/modules/fan_schedule.cpp', 'src/modules/fan_policy.cpp',
        'src/modules/rest_mode.cpp', 'src/modules/signal_registry.cpp',
        '-o', str(fan_output_binary),
    ], cwd=root, check=True)
    subprocess.run([str(fan_output_binary)], cwd=root, check=True)

    binary=Path(temp)/'founder_tests.exe'
    command=[a.compiler]+(['c++'] if a.zig else [])
    command+=['-std=c++17','-Wall','-Wextra','-Itests/controller/include','-Isrc','-Iinclude','tests/controller/test.cpp','src/controller/i2c_bus.cpp','src/controller/rtc.cpp','src/controller/outputs.cpp','src/controller/timed_digital.cpp','src/modules/signal_registry.cpp','-o',str(binary)]
    subprocess.run(command,cwd=root,check=True)
    subprocess.run([str(binary)],cwd=root,check=True)

    subprocess.run([str(binary),'fail_timer'],cwd=root,check=True)

    api_binary=Path(temp)/'founder_app_tests.exe'
    api_command = app_command(root, temp, api_binary, a.compiler, a.zig)
    subprocess.run(api_command,cwd=root,check=True)
    check_virtual_core(root, api_binary)
    identity, compressed = (Path(temp) / name for name in ("dashboard.html", "dashboard.html.gz"))
    headers = Path(temp) / 'dashboard.headers'
    subprocess.run([str(api_binary), '--dashboard-transfer', str(identity), str(compressed), str(headers)],
                   cwd=root, check=True)
    if gzip.decompress(compressed.read_bytes()) != identity.read_bytes():
        raise ValueError("The compressed HTTP response differs from the uncompressed dashboard")
    if a.dashboard_gzip:
        a.dashboard_gzip.parent.mkdir(parents=True, exist_ok=True)
        a.dashboard_gzip.write_bytes(compressed.read_bytes())
        Path(str(a.dashboard_gzip) + '.headers').write_bytes(headers.read_bytes())
    print(f"Dashboard HTTP body: {identity.stat().st_size} bytes identity, {compressed.stat().st_size} bytes gzip", flush=True)
    subprocess.run([str(api_binary), '--mqtt-input-restore'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--ota-hostname'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--auto-policy-capacity'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-replay-policy'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--auto-exact-history'], cwd=root, check=True)
    rule_trace = Path(temp) / 'running-rule.jsonl'
    subprocess.run([str(api_binary), '--auto-source-policy', str(rule_trace)], cwd=root, check=True)
    subprocess.run([sys.executable, 'tests/controller/record_redundancy_test.py', '--native-trace', str(rule_trace)],
                   cwd=root, check=True)
    subprocess.run([str(api_binary), '--http-ingress'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--http-ingress-internal'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--status-reservation'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--status-capacity'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--status-capacity-complex'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--snapshot-http-timing'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--analog-usage'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--direct-http'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--http-origin'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--profile-catalog'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--event-pages'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--dashboard-layout'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--scoped-reset'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--control-ack-memory'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-boot-session'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--rapid-restarts'], cwd=root, check=True)
    for scenario in ('--event-readback', '--budget-readback', '--plan-reservation-readback'):
        subprocess.run([str(api_binary), scenario], cwd=root, check=True)
    event_snapshot = Path(temp) / 'event-ring.bin'
    wrapped = Path(temp) / 'event-ring-wrapped.bin'
    subprocess.run([str(api_binary), '--event-journal-save', event_snapshot, wrapped], cwd=root, check=True)
    for state in ('partial', 'wrapped', 'probe', 'other-slot', 'cursor', 'gap', 'shortened', 'control', 'duplicate'):
        source = wrapped if state == 'wrapped' else event_snapshot
        subprocess.run([str(api_binary), '--event-journal-load', source, state], cwd=root, check=True)
    budget_history = Path(temp) / 'budget-history.bin'
    subprocess.run([str(api_binary), '--budget-history-save', budget_history], cwd=root, check=True)
    for state in ('intact', 'probe', 'missing', 'marker-read', 'marker-probe', 'legacy', 'save', 'ack',
                  *map(str, range(8))):
        subprocess.run([str(api_binary), '--budget-history-load', budget_history, state], cwd=root, check=True)
    subprocess.run([str(api_binary), '--initial-budget-marker'], cwd=root, check=True)
    print('Daily budget presence: 16 cold starts and a failed first marker write passed', flush=True)
    remapped = Path(temp) / 'sensor-remapped.bin'
    for scenario in ('--auto-remap-save', '--auto-remap-load'):
        subprocess.run([str(api_binary), scenario, remapped], cwd=root, check=True)
    reused = Path(temp) / 'sensor-reused.bin'
    for scenario in ('--auto-reuse-save', '--auto-reuse-load'):
        subprocess.run([str(api_binary), scenario, reused], cwd=root, check=True)
    for fault in ('checksum', 'truncated', 'token', 'time'):
        subprocess.run([str(api_binary), '--auto-reuse-damaged', reused, fault], cwd=root, check=True)
    for scenario in ('--plan-remap-minute', '--rule-resume', '--rule-blocks', '--policy-capability', '--pump-window'):
        subprocess.run([str(api_binary), scenario], cwd=root, check=True)
    started_snapshot = Path(temp) / 'sensor-started.bin'
    subprocess.run([str(api_binary), '--auto-pump-started', started_snapshot], cwd=root, check=True)
    subprocess.run([str(api_binary), '--auto-budget-started', started_snapshot, '0'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--auto-budget-reversed-time', started_snapshot], cwd=root, check=True)
    pump_prefix = str(Path(temp) / 'pump-')
    for path, scenario, charge in [('manual', '--pump-budget', '600'),
                                   ('plan', '--plan-pump-budget', '500'),
                                   ('auto', '--auto-pump-budget', '500')]:
        prefix = pump_prefix + path
        subprocess.run([str(api_binary), scenario, prefix], cwd=root, check=True)
        if path == 'auto':
            subprocess.run([str(api_binary), '--auto-budget-missing-time', prefix + '-reserved'], cwd=root, check=True)
            subprocess.run([str(api_binary), '--auto-budget-delayed-clock', prefix + '-reserved', '0'], cwd=root, check=True)
        for state, reserved in [('-reserved', '0'), ('-charged', charge)]:
            subprocess.run([str(api_binary), f'--{path}-budget-load', prefix + state, reserved], cwd=root, check=True)
    for release in ('mixed', 'paused', 'released'):
        subprocess.run([str(api_binary), '--plan-remapped-load', pump_prefix + 'plan-' + release, release],
                       cwd=root, check=True)
    print('Pump restart: manual, scheduled and sensor reservations survived both write boundaries', flush=True)
    subprocess.run([str(api_binary), '--concurrent-faults'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--mqtt-output-replay'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--manual-actions'], cwd=root, check=True)
    for change in ('expired', 'local', 'backward', 'budget-backward', 'lost', 'midnight', 'within', 'group'):
        subprocess.run([str(api_binary), '--pulse-write-clock', change], cwd=root, check=True)
    for mode in ('--plan-pump-budget', '--auto-pump-budget'):
        subprocess.run([str(api_binary), mode, '--clock-change'], cwd=root, check=True)
        subprocess.run([str(api_binary), mode, '--clock-loss'], cwd=root, check=True)
        for timing in ('--clock-reverse', '--clock-reverse-free', '--clock-window', '--clock-same-minute'):
            subprocess.run([str(api_binary), mode, timing], cwd=root, check=True)
    for timing in ('--clock-replaced', '--clock-catch-up'):
        subprocess.run([str(api_binary), '--plan-pump-budget', timing], cwd=root, check=True)
    for change in ('fresh', 'ledger', 'budget', 'changed', 'wrap', 'quorum', 'fallback'):
        subprocess.run([str(api_binary), '--auto-pulse-freshness', change], cwd=root, check=True)
    subprocess.run([str(api_binary), '--pause-interlock'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--pause-save-warning'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--pause-release-storage'], cwd=root, check=True)
    check_stop_scenarios(root, api_binary, Path(temp))
    for mode in ('--pump-startup-wrap', '--http-memory-recovery', '--http-ota-watch', '--http-wifi', '--http-service-test', '--http-stop-order', '--dashboard-cutoff', '--control-send-budget', '--http-rejection-budget', '--status-send-budget'):
        subprocess.run([str(api_binary), mode], cwd=root, check=True)
    subprocess.run([str(api_binary), '--read-send-budget'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--temperature-preview'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--temperature-isolation'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--temperature-feedback'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--pid-preview'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--climate-score'], cwd=root, check=True)
    subprocess.run([sys.executable, 'tests/controller/compare_recipe_api.py', str(api_binary)], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-median-condition'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--weekly-temperature-reference'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-allocation-failures'], cwd=root, check=True)
    check_history_checkpoint(root, api_binary, temp)
    for mode in ('--history-retention', '--history-retention-load'):
        subprocess.run([str(api_binary), mode, Path(temp) / 'retention-nvs.bin'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-fragmentation'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-render'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-stop-latency'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-recipe-capacity'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-json-shape'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-id-shape'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-deadline-shape'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-demand-types'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-output-shape'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--command-assignment'], cwd=root, check=True)
    for mode in ('--auto-simple-safety', '--auto-advanced-safety', '--auto-curve-outputs', '--auto-exclusive-events',
                 '--auto-pulse-arbitration', '--auto-cooldown-wrap', '--auto-override-diagnostics'):
        subprocess.run([str(api_binary), mode], cwd=root, check=True)
    subprocess.run([str(api_binary), '--exact-signal'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--api-v1-contract'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--preview-sensor-redundancy'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--restore-preflight'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--initial-budget-space'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--restore-context'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--restore-setting'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--boot-nvs'], cwd=root, check=True)
    for mode in ('--zone-config', '--zone-load'):
        subprocess.run([str(api_binary), mode, Path(temp) / 'zone-nvs.bin'], cwd=root, check=True)
    for mode in ('--phase-clock', '--phase-load'):
        subprocess.run([str(api_binary), mode, Path(temp) / 'phase-nvs.bin'], cwd=root, check=True)
    for mode in ('--usage-meter', '--usage-meter-load'):
        subprocess.run([str(api_binary), mode, Path(temp) / 'meter-nvs.bin'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--sensor-offsets'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--sensor-profiles'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--sensor-replacement'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--api-error-contract'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--timezone-command'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--manual-time'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--optional-startup'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--virtual-readback'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-trend-condition'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-replay-skew'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--history-capture-timing'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--status-signal-age'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--virtual-signal-capture-time'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--profile-climate'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--vapor-inputs'], cwd=root, check=True)
    subprocess.run([str(api_binary), '--leaf-air'], cwd=root, check=True)
    for example in sorted((root / 'profiles' / 'examples').glob('*.json')):
        subprocess.run([str(api_binary), '--portable-profile-example', str(example)], cwd=root, check=True)
    for layout in ('a', 'b'):
        subprocess.run([str(api_binary), f'--portable-layout-{layout}',
                        str(root / 'profiles/examples/temperature-ventilation.json')], cwd=root, check=True)
    for name, raw, binding_status, import_status in profile_cases():
        case = Path(temp) / f'{name}.json'
        case.write_bytes(raw)
        subprocess.run([str(api_binary), '--portable-profile-contract', str(case),
                        str(binding_status), str(import_status)], cwd=root, check=True)
    result=subprocess.run([str(api_binary)]+(['status'] if a.status_output else []),cwd=root,check=True,text=True,capture_output=bool(a.status_output))
    if a.status_output:
        lines=result.stdout.splitlines();a.status_output.write_text(lines[0],encoding='utf-8');print('\n'.join(lines[1:]))

    blank=subprocess.run([str(api_binary),'--blank'],cwd=root,check=True,text=True,capture_output=True)
    if a.blank_output:a.blank_output.write_text(blank.stdout.strip(),encoding='utf-8')
    snapshot=Path(temp)/'nvs-snapshot.bin'
    for scenario in ('save', 'load', 'fault'):
        subprocess.run([str(api_binary), '--led-pwm', scenario, str(Path(temp)/'led-nvs.bin')],
                       cwd=root, check=True)
    print("LED-001 simulated 12 V PWM: both ports, 0/50/100, interlocks, restart and driver faults passed", flush=True)
    for args in [('--virtual-climate',),('--named-virtual',),('--named-vpd-fan',),('--virtual-recovery',),('--virtual-scope-reset',),('--dew-graph',),('--leaf-vpd',),('--climate-comparison',),('--co2-comparison',),('--drying-potential',),('--vpd-fan',),('--driver-failure',),('--app-storage-failure',),('--storage-failure',),('--empty-config',),('--empty-ledger',),('--profile-matrix',),('--small-pulse',),('--reboot-save',str(snapshot)),('--reboot-load',str(snapshot))]:
        if a.check_ha_discovery and args[0] == '--named-vpd-fan':
            from ha_discovery_test import check_discovery, check_climate_signals
            capture = Path(temp) / 'vpd.jsonl'
            subprocess.run([str(api_binary), *args, str(capture)], cwd=root, check=True)
            check_discovery(capture)
            climate = Path(temp) / 'climate.jsonl'
            subprocess.run([str(api_binary), '--ha-signals', str(climate)], cwd=root, check=True)
            check_climate_signals(climate)
        else:
            subprocess.run([str(api_binary),*args],cwd=root,check=True)
    sensor_snapshot = Path(temp) / 'bound-sensor.bin'
    for mode in ('save', 'load', 'changed', 'legacy'):
        subprocess.run([str(api_binary), '--bound-sensor-' + mode, str(sensor_snapshot)], cwd=root, check=True)
    for key in ('configuration', 'virtual-sensors'):
        recovered = Path(temp) / (key + '-probe.bin')
        subprocess.run([str(api_binary), '--bound-sensor-probe', sensor_snapshot, key, recovered], cwd=root, check=True)
        subprocess.run([str(api_binary), '--bound-sensor-revoked', recovered], cwd=root, check=True)
    for scope in ('equipment', 'virtual'):
        for fault in ('rest', 'operation', 'readback', 'commit', 'commit-read', 'commit-length'):
            restored = Path(temp) / f'{scope}-{fault}-restore.bin'
            subprocess.run([str(api_binary), '--bound-sensor-restore', sensor_snapshot, scope, fault, restored],
                           cwd=root, check=True)
            subprocess.run([str(api_binary), '--bound-sensor-restored', restored, scope, fault], cwd=root, check=True)
    revoked_snapshot = Path(temp) / 'revoked-sensor.bin'
    for fault in ('fail-intent', 'fail-rest', 'repair-intent', 'repair-rest', 'repair-pause'):
        subprocess.run([str(api_binary), '--bound-sensor-' + fault, str(sensor_snapshot), str(revoked_snapshot)],
                       cwd=root, check=True)
        subprocess.run([str(api_binary), '--bound-sensor-revoked', str(revoked_snapshot)], cwd=root, check=True)
    def equipment_restart(*args):
        subprocess.run([str(api_binary), *args], cwd=root, check=True)

    prefix = str(Path(temp) / 'equipment-write-')
    for fault in ('normal', 'write', 'commit', 'read'):
        snapshot_path = prefix + 'reset-' + fault
        equipment_restart('--auto-reset-equipment', snapshot_path, fault)
        equipment_restart('--auto-reset-load', snapshot_path, fault)
    print('Scoped equipment reset: verified writes, four cold starts and retained pump budgets passed')
    for order in permutations("EVTD"):
        for completed in range(5):
            case = (prefix + 'scopes', ''.join(order), str(completed))
            equipment_restart('--reset-series', *case)
            equipment_restart('--reset-series-load', *case)
    print('Independent resets: all 24 orders and 96 write failures checked after cold start')
    for fault in ('normal', 'rest', 'intent', 'read-rest', 'read-intent', 'fan', 'ledger'):
        snapshot_path = prefix + 'ota-' + fault
        equipment_restart('--plan-ota-start', snapshot_path, fault)
        equipment_restart('--plan-active-cut-load', snapshot_path, '1')
    equipment_restart('--plan-ota-start', prefix + 'ota-both', 'both')
    equipment_restart('--storage-recovered', prefix + 'ota-both', '3')
    print('Founder OTA start: eight storage scenarios interrupted active plans and held Pause after restart')
    for unconfirmed in ('operation', 'rest'):
        snapshot_path = prefix + 'commit-' + unconfirmed
        equipment_restart('--plan-commit-failure', snapshot_path, unconfirmed)
        equipment_restart('--plan-active-cut-load', snapshot_path, '1')
    for failed_write in ('rest', 'operation'):
        cut = prefix + 'baseline-cut-' + failed_write
        equipment_restart('--plan-baseline-cut', cut, failed_write)
        equipment_restart('--plan-active-cut-load', cut, '1')
    equipment_restart('--plan-baseline-save', prefix + 'baseline')
    for baseline in ('intact', 'zero', 'bad-day'):
        repaired = prefix + 'baseline-' + baseline
        equipment_restart('--plan-baseline-load', prefix + 'baseline', baseline, repaired)
        if baseline != 'intact':
            equipment_restart('--plan-cut-load', repaired, '1')
    equipment_restart('--plan-lost-save-ack', prefix + 'no-ack')
    equipment_restart('--plan-cut-load', prefix + 'no-ack', '2')
    equipment_restart('--plan-interrupted-save', prefix)
    for mask in range(1, 64):
        recovered = prefix + 'storage-' + str(mask)
        equipment_restart('--storage-boot', prefix + 'initial', str(mask), recovered)
        equipment_restart('--storage-recovered', recovered, str(mask))
    for fault in ('probe', 'read', 'short', *map(str, range(8))):
        equipment_restart('--storage-recovered', prefix + 'storage-3', '3', fault)
    print('Founder storage recovery: 63 paired boots and 11 recovery block read faults passed', flush=True)
    for write in ('rest', 'operation', 'intact'):
        repaired = prefix + 'fan-repair-' + write
        equipment_restart('--plan-fan-repair', prefix + 'initial', '1', write, repaired)
        equipment_restart('--plan-active-cut-load', repaired, '1')
    # Exercise both Rest values for each equipment/operation pair. Snapshots
    # 2 and 3 already contain Pause, the other four contain Run.
    blocked_boots = 0
    for source, revision in (('initial', '1'), ('5', '2'), ('old-config', '1'), ('old-release', '2'),
                             ('2', '1'), ('3', '2')):
        invert = 'open-rest' if source in ('2', '3') else 'close-rest'
        for gate in ((), (invert,)):
            for fault in ('brownout-both', 'brownout-probe', 'brownout-read', 'watchdog-storage', 'ota-rest-read'):
                recovered = f'{prefix}{source}-{fault}-{blocked_boots}'
                equipment_restart('--plan-' + fault, prefix + source, recovered, *gate)
                equipment_restart('--plan-active-cut-load', recovered, revision)
                blocked_boots += 1
    print(f'Founder blocked boot: {blocked_boots} two-boot recovery cases passed', flush=True)
    for scenario in ('paused-settings', 'manual-clock', 'manual-rtc', 'mqtt-input-restore'):
        equipment_restart('--plan-' + scenario, prefix + 'initial', prefix + scenario)
        equipment_restart('--plan-cut-load', prefix + scenario, '1')
    for scenario in ('budget-repair-intent', 'budget-repair-rest', 'setup-pause',
                     'rtc-repair', 'rtc-repair-fault'):
        repaired = prefix + scenario
        equipment_restart('--plan-' + scenario, prefix + 'initial', '1', repaired)
        equipment_restart('--plan-cut-load', repaired, '1')
    for repair in ('both-probes', 'intent-probe', 'rest-probe'):
        restored = prefix + repair + '-restored'
        equipment_restart('--plan-repair-' + repair, prefix + 'initial', restored)
        equipment_restart('--plan-active-cut-load', restored, '1')
    for repair in ('intent-read', 'rest-read', 'legacy', 'write-fault', 'missing', 'config', 'mapping'):
        restored = prefix + repair + '-restored'
        equipment_restart('--plan-repair-' + repair, prefix + 'initial', restored)
        equipment_restart('--plan-cut-load', restored, '1')
    for step, revision in enumerate(('1', '1', '2', '2'), start=1):
        equipment_restart('--plan-cut-load', prefix + str(step), revision)
    equipment_restart('--plan-completed-load', prefix + '5', '2')
    for stale, revision in [('old-release', '2'), ('old-config', '1')]:
        repaired = prefix + stale + '-repaired'
        equipment_restart('--plan-interrupted-load', prefix + stale, revision, repaired)
        equipment_restart('--plan-cut-load', repaired, revision)
    # Combine the opposite Rest byte with the four remaining configuration/intent pairs.
    for source, revision, gate in [('old-release', '2', 'close-rest'), ('old-config', '1', 'close-rest'),
                                   ('2', '1', 'open-rest'), ('3', '2', 'open-rest')]:
        equipment_restart('--plan-cut-load', prefix + source, revision, gate)
    equipment_restart('--plan-completed-load', prefix + 'initial', '1')
    print('Founder equipment restart: 12 configuration, operation and Rest combinations passed', flush=True)
    plan_snapshot=Path(temp)/'plan-nvs.bin'
    for scenario in ('--plan-configuration-readback', '--plan-baseline-readback', '--plan-baseline-write-failure'):
        subprocess.run([str(api_binary), scenario], cwd=root, check=True)
    for mode in ('--plan-dst-skip', '--plan-dst-catchup', '--plan-dst-fold', '--plan-next-unconsumed', '--plan-next-startup-boundary', '--plan-http-send-stall'):
        subprocess.run([str(api_binary), mode], cwd=root, check=True)
    for mode in ['--plan-integration','--plan-local','--plan-interlocks','--plan-clock-step','--plan-save','--plan-load','--plan-revision-load','--plan-torn-revision-load','--plan-legacy-intent-load','--plan-legacy-revision-load','--plan-legacy-fingerprint-load','--plan-legacy-timezone-load','--plan-changed-zone-load','--plan-changed-content-load','--plan-no-intent-load','--plan-corrupt-intent-load','--plan-paused-save','--plan-paused-load','--plan-release-fail-save','--plan-release-fail-load','--plan-corrupt','--plan-history-save','--plan-history-load','--plan-calendar-restart-save','--plan-calendar-restart-load','--plan-reserved-save','--plan-reserved-load','--plan-journal-faults','--plan-history-stop','--plan-journal-migration']:
        subprocess.run([str(api_binary),mode,str(plan_snapshot)],cwd=root,check=True)
    ota_snapshot = Path(temp) / 'ota-nvs.bin'
    subprocess.run([str(api_binary), '--plan-save', str(ota_snapshot)], cwd=root, check=True)
    for fault in ('empty-with-run', 'probe', 'empty-with-time', 'legacy-with-run',
                  'analog-port', 'started-elapsed', 'unknown-elapsed', 'interrupted-no-start',
                  'reserved-start', 'failed-start', 'skipped-start',
                  'zero-token', 'bad-day', 'bad-century', 'legacy-day', 'zero-duration', 'missing-start'):
        subprocess.run([str(api_binary), '--plan-invalid-journal', str(ota_snapshot), fault], cwd=root, check=True)
    for path, journal in ((event_snapshot, 'manual'), (ota_snapshot, 'scheduled')):
        for fault in ('missing', 'probe', 'read', 'short', 'legacy', 'failed-save', 'unconfirmed', *map(str, range(8))):
            equipment_restart('--journal-presence', path, journal, fault)
    for mode in ('--event-readback', '--plan-reservation-readback'):
        equipment_restart(mode, 'marker')
    print('Journal presence: 30 cold starts and both first-marker readback faults passed', flush=True)
    # Each cold start reads the same release saved by the production command.
    for length in (*range(40), 41):
        subprocess.run([str(api_binary), '--plan-truncated-intent-load', str(ota_snapshot), str(length)],
                       cwd=root, check=True)
    for offset in range(40):
        subprocess.run([str(api_binary), '--plan-flipped-intent-load', str(ota_snapshot), str(offset)],
                       cwd=root, check=True)
    print('Founder release storage: 41 invalid lengths and 40 single-byte mutations held Pause')
    for scenario in ['accept', 'settings', 'driver', 'output', 'rest', 'confirm', 'state', 'image-read', 'image-empty',
                     'missing', 'factory', 'misaligned', 'new', 'invalid', 'aborted', 'unknown', 'still-pending',
                     'unrecorded', 'readback']:
        post_boot = Path(temp) / f'after-ota-{scenario}.bin'
        subprocess.run([str(api_binary), '--ota-boot-' + scenario, str(ota_snapshot), str(post_boot)],
                       cwd=root, check=True)
        subprocess.run([str(api_binary), '--plan-paused-load', str(post_boot)], cwd=root, check=True)
    print('Founder OTA boot (19 scenarios): acceptance, interlocks and Pause across a second boot passed')
    for fault in ('driver', 'settings', 'confirm', 'accepted', 'uncertain', 'bad-return', 'record',
                  'reverse', 'aborted', 'wrong-state', 'source-read',
                  'lost-pause', 'power', 'unverified-source', 'unselected', 'not-new', 'same-image',
                  'preflight-empty', 'candidate-changed', 'source-changed', 'source-empty', 'source-invalid',
                  'missing', 'overlap', 'wrong-boot', 'extra-slot', 'no-state', 'sdk-refused', 'sdk-returned'):
        subprocess.run([str(api_binary), '--ota-return', str(ota_snapshot), fault], cwd=root, check=True)
    print('Verified Founder OTA return, recovery exclusions, saved Pause and manual release passed')

    for mode in ['--fan-integration','--fan-save','--fan-load','--auto-integration','--auto-save','--auto-load','--auto-clock-loss','--auto-clock-loss-config','--auto-clock-loss-enabled','--backup-integration','--backup-save','--backup-load']:
        subprocess.run([str(api_binary),mode,str(plan_snapshot)],cwd=root,check=True)
    print('Blank boot, unavailable/corrupt storage and fresh-process restart passed')

    ranging_binary = Path(temp) / 'founder_vl53l0x.exe'
    ranging_command = [a.compiler] + (['c++'] if a.zig else [])
    ranging_command += ['-std=c++17', '-Wall', '-Wextra', '-Itests/controller/vl53l0x', '-Isrc',
                        'tests/controller/vl53l0x_test.cpp', '-o', str(ranging_binary)]
    subprocess.run(ranging_command, cwd=root, check=True)
    subprocess.run([str(ranging_binary)], cwd=root, check=True)

    eeprom_binary = Path(temp) / 'module_eeprom_tests.exe'
    subprocess.run([a.compiler] + (['c++'] if a.zig else []) + [
        '-std=c++17', '-Wall', '-Wextra', '-Isrc', 'tests/controller/module_eeprom_test.cpp',
        '-o', str(eeprom_binary)], cwd=root, check=True)
    subprocess.run([str(eeprom_binary)], cwd=root, check=True)

    device_binary=Path(temp)/'founder_device_tests.exe'
    device_command=[a.compiler]+(['c++'] if a.zig else [])
    device_command+=['-I.pio/libdeps/grova_founder_s3/ArduinoJson/src']
    device_command+=['-std=c++17','-Wall','-Wextra','-Itests/controller/include','-Itests/host/include','-Isrc','-Iinclude','tests/controller/devices_test.cpp','src/controller/devices.cpp','src/controller/i2c_bus.cpp','src/modules/signal_registry.cpp','-o',str(device_binary)]
    subprocess.run(device_command,cwd=root,check=True)
    subprocess.run([str(device_binary)],cwd=root,check=True)
    subprocess.run([str(device_binary), 'rollover'],cwd=root,check=True)
    subprocess.run([str(device_binary), 'replacement'],cwd=root,check=True)
    subprocess.run([str(device_binary), 'distance'],cwd=root,check=True)
    from sensor_recovery_test import check_native, check_native_inventory
    for fault in ("stale", "channels", "mux"):
        capture = Path(temp) / (fault + ".jsonl")
        subprocess.run([str(device_binary), fault, str(capture)], cwd=root, check=True)
        check_native(blank.stdout, capture, fault)

    def compile_sensor_profile(source, binary, extra_includes=()):
        command = [a.compiler] + (["c++"] if a.zig else [])
        command += ["-std=c++17", "-Wall", "-Wextra", *extra_includes, "-I.pio/libdeps/grova_founder_s3/ArduinoJson/src",
                    "-Itests/controller/include", "-Itests/host/include", "-Isrc", "-Iinclude", source,
                    "src/controller/i2c_bus.cpp", "src/modules/signal_registry.cpp", "-o", binary]
        subprocess.run(command, cwd=root, check=True)

    for test in ("sensor_profile_test", "sensor_profile_store_test", "sensor_profile_devices_test"):
        binary = Path(temp) / (test + ".exe")
        compile_sensor_profile(f"tests/controller/{test}.cpp", binary)
        subprocess.run([str(binary)], cwd=root, check=True)

    inventory_binary = Path(temp) / "founder_inventory.exe"
    inventory = Path(temp) / "device_catalog.json"
    compile_sensor_profile("tests/controller/full_inventory.cpp", inventory_binary)
    with inventory.open("wb") as output:
        subprocess.run([str(inventory_binary)], cwd=root, stdout=output, check=True)
    check_native_inventory(inventory)
    subprocess.run([str(api_binary), "--status-capacity-inventory", str(inventory)], cwd=root, check=True)
    bmp_inventory = Path(temp) / "device_catalog_bmp.json"
    with bmp_inventory.open("wb") as output:
        subprocess.run([str(inventory_binary), "bmp"], cwd=root, stdout=output, check=True)
    check_native_inventory(bmp_inventory, bmp=True)

    # Apply the driver kit in a temporary tree. Check default hooks first,
    # then supply only the three chip-specific functions using the fake bus.
    from new_sensor_test import check_extra_inventory, extra_sensor_profile
    profile = Path(temp) / "extra-sensor"
    metadata = extra_sensor_profile(profile)
    generated = ["-I", profile / "src"]
    stub_binary = profile / "test_stubs.exe"
    subprocess.run([a.compiler, *(["c++"] if a.zig else []), "-std=c++11", "-Wall", "-Wextra",
                    *generated, "-Isrc", "tests/controller/sensor_conversion_test.cpp", "-o", stub_binary],
                   cwd=root, check=True)
    subprocess.run([stub_binary], cwd=root, check=True)
    compile_sensor_profile("tests/controller/full_inventory.cpp", inventory_binary, generated)
    with inventory.open("wb") as output:
        subprocess.run([inventory_binary], cwd=root, stdout=output, check=True)
    check_extra_inventory(metadata, inventory)
    subprocess.run([str(api_binary), "--status-capacity-inventory", str(inventory)], cwd=root, check=True)
    extension_binary = profile / "test_extension.exe"
    compile_sensor_profile("tests/controller/sensor_extension_test.cpp", extension_binary,
                           ["-Itests/controller/extension", *generated])
    subprocess.run([extension_binary], cwd=root, check=True)

    wifi_binary=Path(temp)/'founder_wifi_tests.exe'
    wifi_command=[a.compiler]+(['c++'] if a.zig else [])
    wifi_command+=['-std=c++17','-DGROVA_FOUNDER_APP=1','-Itests/host/wifi_include','-Itests/host/include','-Isrc','-Iinclude','tests/controller/wifi_identity_test.cpp','tests/controller/wifi_glue.cpp','src/modules/wifi_ota.cpp','src/modules/rest_mode.cpp','-o',str(wifi_binary)]
    wifi_command.append('-DGROVA_FIRMWARE_VERSION="founder-dev.20260101.0"')
    subprocess.run(wifi_command,cwd=root,check=True)
    subprocess.run([str(wifi_binary), '--plan-capability'], cwd=root, check=True)
    subprocess.run([str(wifi_binary), '--channels'], cwd=root, check=True)
    subprocess.run([str(wifi_binary), '--reinstall', *a.ota_application], cwd=root, check=True)
    subprocess.run([str(wifi_binary), *a.ota_application], cwd=root, check=True)

    web_binary=Path(temp)/'founder_wifi_web_tests.exe'
    web_command=[a.compiler]+(['c++'] if a.zig else [])
    web_command+=['-std=c++17','-DGROVA_FOUNDER_APP=1','-Itests/host/wifi_include','-Itests/host/include','-Isrc','-Iinclude','tests/host/wifi_web_test.cpp','tests/controller/wifi_glue.cpp','src/modules/wifi_web.cpp','src/modules/wifi_ota.cpp','src/modules/rest_mode.cpp','-o',str(web_binary)]
    subprocess.run(web_command,cwd=root,check=True)
    subprocess.run([str(web_binary)],cwd=root,check=True)

    network_binary = Path(temp) / 'founder_network_tests.exe'
    network_command = [a.compiler] + (['c++'] if a.zig else [])
    subprocess.run(network_command + ['-std=c++17', '-Wall', '-Wextra',
                   '-DARDUINOJSON_ENABLE_ARDUINO_STRING=1', '-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0',
                   '-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0', '-DARDUINOJSON_ENABLE_PROGMEM=0',
                   '-Itests/controller/include', '-Itests/host/include', '-Itests/host/wifi_include',
                   '-Isrc', '-Iinclude', '-I.pio/libdeps/grova_founder_s3/ArduinoJson/src',
                   'tests/controller/network_test.cpp', 'src/controller/network.cpp', 'src/controller/timed_digital.cpp', 'src/modules/signal_registry.cpp', '-o', str(network_binary)],
                   cwd=root, check=True)
    subprocess.run([str(network_binary)], cwd=root, check=True)
    for scenario in ("corrupt", "unavailable", "dns", "tcp-dial", "receive-budget", "write-budget",
                     "configuration-text", "reconnect-backoff", "broker-records", "tls-config", "external-inputs", "virtual-telemetry", "snapshot-backpressure",
                     "snapshot-wifi-loss", "snapshot-broker-change", "stalled-cutoff"):
        subprocess.run([str(network_binary), scenario], cwd=root, check=True)

    if a.save_app_harness:
        a.save_app_harness.parent.mkdir(parents=True, exist_ok=True)
        with api_binary.open('rb') as source, a.save_app_harness.open('xb') as target:
            shutil.copyfileobj(source, target)
        shutil.copymode(api_binary, a.save_app_harness)
