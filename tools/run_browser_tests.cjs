// Run existing acceptance scripts against mocked data. Never contacts a controller.
const fs = require('node:fs');
const path = require('node:path');
const execFile = require('node:util').promisify(require('node:child_process').execFile);
const root = path.resolve(__dirname, '..');
const available = [
  'check_ui.cjs', 'check_access_ui.cjs', 'check_accessibility_ui.cjs', 'check_automation_ui.cjs', 'check_backup_ui.cjs',
  'check_diagnostics_ui.cjs', 'check_system_monitor.cjs', 'check_warnings_ui.cjs', 'check_boot_evidence_ui.cjs', 'check_events_ui.cjs', 'check_fan_ui.cjs',
  'check_history_ui.cjs', 'check_history_view.cjs', 'check_mobile_history.cjs', 'check_schedule_ui.cjs',
  'check_core_layout.cjs', 'check_setup_ui.cjs', 'check_device_wizard_ui.cjs', 'check_wifi_wizard_ui.cjs',
  'check_sensor_names.cjs', 'check_sensor_file.cjs', 'check_sensor_ports.cjs', 'check_sensor_name_backup.cjs',
  'check_sensor_assistant.cjs', 'check_sensor_plan.cjs', 'check_distance_monitor.cjs', 'check_gateway_units.cjs', 'check_sensor_health.cjs',
  'check_rule_sources.cjs', 'check_sensor_guide.cjs', 'check_driver_wizard.cjs', 'check_sensor_profiles.cjs',
  'check_sensor_library.cjs', 'check_sensor_replacement.cjs', 'check_daily_report.cjs', 'check_rule_blocks.cjs', 'check_studio.cjs',
  'check_mqtt_guidance.cjs', 'check_system_backup.cjs', 'check_equipment_history.cjs', 'check_dashboard_transport.cjs',
];
const paths = new Set(['--blank', '--browser', '--playwright', '--dashboard-gzip']);

function parseArgs(argv) {
  const options = {};
  const selected = new Set();
  let jobs = 1;
  if (argv.length === 1 && argv[0] === '--list') {
    return { suites: available.slice(), jobs, forwarded: [], list: true };
  }
  for (let i = 0; i < argv.length; i += 2) {
    const key = argv[i], value = argv[i + 1];
    if (!value || value.startsWith('--')) throw new Error('Missing value for ' + key);
    if (key === '--suite') {
      const suite = available.find(name => name === value || name === 'check_' + value + '.cjs');
      if (!suite || selected.has(suite)) throw new Error('Unknown or duplicate browser suite: ' + value);
      selected.add(suite);
    } else if (key === '--jobs') {
      if (!/^[1-4]$/.test(value)) throw new Error('--jobs must be an integer from 1 to 4');
      jobs = Number(value);
    } else if (key === '--engine') {
      if (options[key] || !['chromium', 'firefox', 'webkit'].includes(value)) {
        throw new Error('Choose a single --engine: chromium, firefox or webkit');
      }
      options[key] = value;
    } else if (paths.has(key)) {
      options[key] = path.resolve(value);
    } else {
      throw new Error('Unknown option: ' + key);
    }
  }
  if (!options['--blank'] || !fs.statSync(options['--blank'], { throwIfNoEntry: false })?.isFile()) {
    throw new Error('Provide --blank with a fixture from tests/controller/run_tests.py --blank-output');
  }
  const transport = 'check_dashboard_transport.cjs';
  if (options['--engine'] && (selected.size !== 1 || !selected.has('check_core_layout.cjs'))) {
    throw new Error('--engine requires --suite core_layout alone');
  }
  if (selected.has(transport) && !options['--dashboard-gzip']) {
    throw new Error('dashboard_transport requires --dashboard-gzip');
  }
  const suites = selected.size ? [...selected] :
    available.filter(name => name !== transport || options['--dashboard-gzip']);
  return { suites, jobs, forwarded: Object.entries(options).flat(), list: false };
}

async function runPool(suites, jobs, runOne) {
  const results = [];
  let next = 0;
  async function worker() {
    while (next < suites.length) {
      const index = next++;
      results[index] = await runOne(suites[index]);
    }
  }
  await Promise.all(Array.from({ length: Math.min(jobs, suites.length) }, worker));
  return results;
}

async function main() {
  const { suites, jobs, forwarded, list } = parseArgs(process.argv.slice(2));
  if (list) return console.log(suites.join('\n'));
  const results = await runPool(suites, jobs, async suite => {
    console.log('Starting ' + suite);
    const file = path.join('tests/controller', suite);
    try {
      // Keep each suite isolated, with its own deadline and grouped output.
      const { stdout, stderr } = await execFile(process.execPath, [file, ...forwarded],
        { cwd: root, timeout: 180_000 });
      console.log('Browser suite: ' + suite + '\n' + stdout + stderr);
      return true;
    } catch (error) {
      const reason = error.killed ? 'timed out after 180 seconds' : error.signal || error.code || error.message;
      const prefix = process.env.GITHUB_ACTIONS ? '::error file=' + file + '::' : '';
      console.error(prefix + suite + ' failed (' + reason + ')\n' + (error.stdout || '') + (error.stderr || ''));
      return false;
    }
  });
  const failed = suites.filter((_, i) => !results[i]);
  if (failed.length) {
    console.error('Repeat failed suites with the same fixtures and ' + failed.map(s => '--suite ' + s).join(' '));
    process.exitCode = 1;
  } else {
    console.log('All ' + suites.length + ' browser suites passed.');
  }
}

module.exports = { parseArgs, runPool };
if (require.main === module) main().catch(error => {
  console.error(error.message);
  process.exitCode = 1;
});
