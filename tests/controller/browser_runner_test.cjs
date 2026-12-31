// Test the runner with local paths and in-memory jobs only.
const test = require('node:test');
const assert = require('node:assert/strict');
const {parseArgs, runPool} = require('../../tools/run_browser_tests.cjs');

const blank = ['--blank', __filename];
const gzip = ['--dashboard-gzip', __filename];
const transport = 'check_dashboard_transport.cjs';

test('listing needs no fixture and the default run remains serial', () => {
  assert.equal(parseArgs(['--list']).list, true);
  const defaults = parseArgs(blank);
  assert.equal(defaults.jobs, 1);
  assert.equal(defaults.list, false);
  assert.equal(defaults.suites.length, 37);
  assert.equal(new Set(defaults.suites).size, 37);
  assert(!defaults.suites.includes(transport));
  assert.deepEqual(parseArgs([...blank, ...gzip]).suites, [...defaults.suites, transport]);
});

test('suite names and filenames select only requested checks, without forwarding runner flags', () => {
  const options = parseArgs([...blank, '--suite', 'ui', '--jobs', '4', '--suite', 'check_fan_ui.cjs']);
  assert.deepEqual(options.suites, ['check_ui.cjs', 'check_fan_ui.cjs']);
  assert.equal(options.jobs, 4);
  assert.deepEqual(options.forwarded, blank);
  const selected = parseArgs([...blank, '--suite', 'dashboard_transport', ...gzip]);
  assert.deepEqual(selected.suites, [transport]);
  assert.deepEqual(selected.forwarded, [...blank, ...gzip]);
});

test('only the core layout suite supports engine selection', () => {
  for (const engine of ['chromium', 'firefox', 'webkit']) {
    const selection = parseArgs([...blank, '--suite', 'core_layout', '--engine', engine]);
    assert.deepEqual(selection.suites, ['check_core_layout.cjs']);
    assert.deepEqual(selection.forwarded, [...blank, '--engine', engine]);
  }
  const firefox = [...blank, '--engine', 'firefox'];
  assert.throws(() => parseArgs(firefox), /core_layout/);
  assert.throws(() => parseArgs([...firefox, '--suite', 'ui']), /core_layout/);
  assert.throws(() => parseArgs([...firefox, '--suite', 'core_layout', '--suite', 'ui']), /core_layout/);
  assert.throws(() => parseArgs([...blank, '--suite', 'core_layout', '--engine', 'chrome']), /single/);
  assert.throws(() => parseArgs([...firefox, '--suite', 'core_layout', '--engine', 'webkit']), /single/);
});

test('invalid inputs never silently select the full set of suites', () => {
  for (const argv of [
    [], ['--blank'], ['--blank', __filename + '.missing'],
    [...blank, '--invalid', 'ui'], [...blank, '--suite'], [...blank, '--jobs'],
    [...blank, '--suite', 'unknown'], [...blank, '--suite', '../check_ui.cjs'],
    [...blank, '--suite', 'ui', '--suite', 'check_ui.cjs'],
    [...blank, '--suite', 'dashboard_transport'],
    ...['0', '-1', '5', '1.5', '2jobs'].map(value => [...blank, '--jobs', value]),
  ]) {
    assert.throws(() => parseArgs(argv), JSON.stringify(argv));
  }
});

test('pool bounds concurrency, drains after a failure and returns results in input order', async () => {
  const suites = ['slow', 'failed', 'next', 'last'];
  const started = [], finished = [];
  let active = 0, peak = 0, release;
  const blocked = new Promise(resolve => { release = resolve; });
  const result = suite => ({suite, ok: suite !== 'failed'});
  const pending = runPool(suites, 2, async suite => {
    started.push(suite);
    peak = Math.max(peak, ++active);
    // Keep one slot occupied while the other completes multiple jobs.
    if (suite === 'slow') await blocked;
    else await Promise.resolve();
    --active;
    finished.push(suite);
    return result(suite);
  });
  // Drain microtasks without relying on elapsed time or CPU speed.
  await new Promise(setImmediate);
  release();
  assert.deepEqual(await pending, suites.map(result));
  assert.equal(peak, 2);
  assert.equal(active, 0);
  assert.deepEqual(started, suites);
  assert.deepEqual(finished, ['failed', 'next', 'last', 'slow']);
});

test('more slots than suites does not duplicate work', async () => {
  const calls = [];
  const stub = async suite => { calls.push(suite); return {suite}; };
  assert.deepEqual(await runPool(['only'], 4, stub), [{suite: 'only'}]);
  assert.deepEqual(await runPool([], 4, stub), []);
  assert.deepEqual(calls, ['only']);
});
