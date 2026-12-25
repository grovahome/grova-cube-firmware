// Replay a saved S3 dashboard and its two surrounding status reads offline.
// Use only the repository HTML after matching the served page byte for byte.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const {chromium} = require('playwright');
const [directory, revision, executablePath] = process.argv.slice(2);
assert.match(revision, /^[a-f0-9]{7,40}$/);
const read = file => fs.readFileSync(path.join(directory, file));
const source = execFileSync('git', ['show', revision + ':src/controller/page.h'], {encoding: 'utf8'});
const html = require('./dashboard_source.cjs').dashboardFromHeader(source);
assert(read('page.html').equals(Buffer.from(html)), 'Dashboard differs from repository revision');
const samples = ['before.json', 'after.json'].map(file => JSON.parse(read(file)));
const identity = ['cube_id', 'boot_session_id', 'firmware_version', 'firmware_elf_sha256', 'reset_reason'];
for (const key of identity) {
  assert(samples[0][key]);
  assert.equal(samples[0][key], samples[1][key], key);
}
const receipt = JSON.parse(read('receipt.json'));
for (const sample of samples) {
  for (const key of ['cube_id', 'boot_session_id', 'firmware_version', 'firmware_elf_sha256', 'equipment_revision']) {
    assert.equal(sample[key], receipt[key], key);
  }
  assert.equal(sample.hardware_profile, 'grova_founder_s3');
  assert.equal(sample.reset_reason, receipt.runtime_diagnostics.reset_reason);
  assert.equal(sample.rest_mode.enabled, true);
  assert.equal(sample.healthy, true);
  for (const key of ['task_count', 'minimum_free_heap', 'minimum_free_loop_stack']) {
    assert(Number.isSafeInteger(sample[key]) && sample[key] > 0);
    assert.equal(sample[key], receipt.runtime_diagnostics[key], key);
  }
  assert(sample.free_heap >= sample.minimum_free_heap);
}
assert.equal(receipt.all_outputs_off, true);
assert.equal(receipt.paused, true);
assert(samples[1].uptime_s >= samples[0].uptime_s);
const labels = {
  free_heap: 'Freier interner Heap',
  minimum_free_heap: 'Niedrigster freier Heap seit Start',
  largest_free_heap_block: 'Größter freier Heap-Block',
  free_psram: 'Freier PSRAM',
  minimum_free_psram: 'Niedrigster freier PSRAM seit Start',
  largest_free_psram_block: 'Größter freier PSRAM-Block'
};
const format = n => n.toLocaleString('de-DE', {maximumFractionDigits: 2});
async function check(browser, sample) {
  const page = await browser.newPage({serviceWorkers: 'block'});
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route('**/*', route => {
    const req = route.request();
    if (req.method() !== 'GET') errors.push(req.method());
    if (req.url() === 'http://grova.test/') return route.fulfill({contentType: 'text/html', body: html});
    if (req.url().split('?')[0] === 'http://grova.test/api/v1/status') return route.fulfill({json: sample});
    return route.abort();
  });
  await page.goto('http://grova.test/');
  await page.waitForFunction(() => document.querySelector('#system .row') && !statusBusy);
  const rows = await page.locator('#system .row').evaluateAll(nodes =>
    Object.fromEntries(nodes.map(node => [node.firstChild.textContent, node.lastChild.textContent])));
  const resets = {POWER_ON: 'Einschalten', SOFTWARE: 'Software-Neustart'};
  assert(Object.hasOwn(resets, sample.reset_reason), 'Need an independent label for this reset cause');
  assert.equal(rows['Letzte Neustartursache'], resets[sample.reset_reason]);
  assert.equal(rows['Firmware-Fingerabdruck (ELF SHA-256)'], sample.firmware_elf_sha256);
  assert.equal(rows['FreeRTOS-Tasks'], String(sample.task_count));
  assert.equal(rows['Kleinster freier Stack der Hauptschleife'], format(sample.minimum_free_loop_stack) + ' B');
  assert.equal(rows['WLAN-Signalstärke'], format(sample.wifi_rssi_dbm) + ' dBm');
  for (const [key, label] of Object.entries(labels)) {
    assert.equal(rows[label], format(sample[key] / 1024) + ' KiB', label);
  }
  const [download] = await Promise.all([page.waitForEvent('download'), page.evaluate(() => downloadDiagnostics())]);
  assert.equal(download.suggestedFilename(), 'grova-diagnose.json');
  const snapshot = JSON.parse(fs.readFileSync(await download.path()));
  for (const key of ['firmware_version', 'firmware_elf_sha256', 'reset_reason', 'task_count',
    'minimum_free_loop_stack', 'wifi_rssi_dbm', 'uptime_s', 'healthy', 'warning', ...Object.keys(labels)]) {
    assert.notEqual(sample[key], undefined, key);
    assert.equal(snapshot[key], sample[key], key);
  }
  assert.equal(snapshot.paused, sample.rest_mode.enabled);
  assert.deepEqual(errors, []);
  await page.close();
}
(async () => {
  const browser = await chromium.launch({headless: true, executablePath});
  try {
    for (const sample of samples) await check(browser, sample);
    console.log('S3 dashboard and diagnostic downloads agree on both samples', samples[0].boot_session_id);
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
