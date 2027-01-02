// Optional live UI-013 check. Use a paused Founder and the matching native dashboard fixture.
// node tests/controller/check_s3_dashboard.cjs HOST POSTFLIGHT_JSON DASHBOARD_GZIP
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const net = require('node:net');
const zlib = require('node:zlib');
const {chromium} = require('playwright');
const [host, receiptFile, gzipFile] = process.argv.slice(2);
assert(net.isIPv4(host) && /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(host));
const receipt = JSON.parse(fs.readFileSync(receiptFile, 'utf8').replace(/^\uFEFF/, ''));
for (const flag of ['paused', 'all_outputs_off', 'healthy', 'settings_ok']) assert.equal(receipt[flag], true);
const compiled = fs.readFileSync(gzipFile);
const statusPath = '/api/v1/status';
const names = new Map([['/', 'page'], [statusPath, 'status'], ['/api/v1/history', 'history'],
  ['/api/v1/history/summary', 'summary']]);
const requests = [], samples = [];
let initial;

function inspect(d) {
  for (const key of ['cube_id', 'boot_session_id', 'equipment_revision', 'firmware_version', 'firmware_elf_sha256']) {
    assert(Object.hasOwn(receipt, key));
    assert.equal(d[key], receipt[key], key);
  }
  assert(d.rest_mode.enabled === true && d.healthy === true && d.settings_ok === true);
  assert.deepEqual(d.outputs.map(o => o.id).sort(), ['0_10V_OUT_1', '0_10V_OUT_2', 'OUT12_1', 'OUT12_2', 'OUT5_1']);
  for (const output of d.outputs) assert.equal(output.percent, 0);
  for (const fan of [d.fan1, d.fan2]) {
    assert.equal(fan.current_pct, 0);
    assert.equal(fan.target_pct, 0);
  }
  // An idle Core omits the route group when every count is zero.
  if (!Object.hasOwn(d, 'control_http_timing')) assert.equal(d.http_route_counts_omit_zero, true);
  assert.equal(d.status_http_send_failures, 0);
  const activity = s => [s.control_http_timing,
    ...[...s.outputs, s.fan1, s.fan2].map(o => {
      const usage = o.commanded_usage_since_boot;
      assert(Number.isSafeInteger(usage?.starts) && Number.isSafeInteger(usage.on_ms));
      return usage;
    })];
  const counters = activity(d);
  if (initial) assert.deepEqual(counters, activity(initial), 'Activity changed');
  const page = d.dashboard_http_timing;
  assert(page && page.active <= 2);
  samples.push({uptime: d.uptime_s, heap: d.minimum_free_heap, block: d.largest_free_heap_block,
    psram: d.minimum_free_psram, psramBlock: d.largest_free_psram_block, stack: d.minimum_free_loop_stack,
    loop: d.loop_timing.last_us, peak: d.loop_timing.max_us, page});
}

// Never forward arbitrary browser requests or follow redirects. Only serve the matched page.
function read(path, width = 0) {
  const key = names.get(path.split('?')[0]);
  assert(key);
  const at = performance.now();
  return new Promise((resolve, reject) => {
    const req = http.get({hostname: host, path, agent: false, timeout: 3000,
      headers: {'Accept-Encoding': key === 'page' ? 'gzip' : 'identity'}}, res => {
      const chunks = [];
      res.on('error', reject);
      res.on('data', c => chunks.push(c));
      res.on('end', () => {
        try {
          assert.equal(res.statusCode, 200);
          const body = Buffer.concat(chunks);
          requests.push({width, key, at, ms: performance.now() - at, bytes: body.length});
          if (key === 'page') {
            assert.equal(res.headers['content-encoding'], 'gzip');
            assert(compiled.equals(body), 'S3 page does not match the compiled dashboard');
            return resolve({contentType: 'text/html', body: zlib.gunzipSync(compiled)});
          }
          const json = JSON.parse(body);
          if (key === 'status') inspect(json);
          if (key === 'history') assert(json.samples.length > 0);
          resolve({json});
        } catch (error) { reject(error); }
      });
    });
    req.on('timeout', () => req.destroy(Error('Read timeout')));
    req.on('error', reject);
  });
}

async function main() {
  initial = (await read(statusPath)).json;
  const start = initial.dashboard_http_timing;
  assert.equal(start.active, 0);
  const browser = await chromium.launch({headless: true});
  const errors = [];
  try {
    const widths = [390, 1440];
    const pages = await Promise.all(widths.map(async width => {
      const page = await browser.newPage({viewport: {width, height: 900}, isMobile: width === 390,
        hasTouch: width === 390, serviceWorkers: 'block'});
      page.on('pageerror', e => errors.push(e.message));
      await page.route('**/*', async route => {
        try {
          const req = route.request(), url = new URL(req.url());
          assert.equal(req.method(), 'GET');
          assert.equal(url.origin, 'http://grova.test');
          if (url.pathname === '/favicon.ico') return route.fulfill({status: 204});
          const data = await read(url.pathname + url.search, width);
          await route.fulfill(data);
        } catch (e) { errors.push(e.message); await route.abort(); }
      });
      return page;
    }));
    await Promise.all(pages.map(async page => {
      await page.goto('http://grova.test/');
      await page.waitForFunction(() => connected && !historyBusy && historyData?.samples.length > 0,
        null, {timeout: 6000});
    }));
    const count = (width, key) => requests.filter(r => r.width === width && r.key === key).length;
    const deadline = performance.now() + 15000;
    while (widths.some(width => count(width, 'status') < 4)) {
      assert(performance.now() < deadline && !errors.length, 'Missing status polls');
      await new Promise(resolve => setTimeout(resolve, 100));
    }
    await Promise.all(pages.map(page => page.waitForFunction(() =>
      connected && !statusBusy && !historyBusy && document.querySelectorAll('#signals canvas').length > 0,
      null, {timeout: 3000})));
    await Promise.all(pages.map(page => page.close()));
    const end = (await read(statusPath)).json.dashboard_http_timing;
    assert.deepEqual(errors, []);
    assert.equal(end.active, 0);
    assert.equal(end.completed, start.completed + 2);
    for (const key of ['errors', 'timeouts', 'busy']) assert.equal(end[key], start[key], key);
    const downloads = requests.filter(r => r.key === 'page');
    assert.equal(downloads.length, 2);
    assert(Math.max(...downloads.map(r => r.at)) < Math.min(...downloads.map(r => r.at + r.ms)), 'No overlap');
    for (const width of widths) {
      assert(count(width, 'page') === 1 && count(width, 'history') >= 1 && count(width, 'summary') >= 1);
    }
    assert(requests.every(r => r.ms < 1000), 'Client latency');
    for (const s of samples) {
      assert(s.heap >= 131072 && s.block >= 98304 && s.psram >= 4194304 && s.psramBlock >= 4194304);
      assert(s.stack >= 1024 && s.loop > 0 && s.peak >= s.loop && s.peak <= 750000, 'Stack or loop budget');
    }
  } finally {
    await browser.close();
    console.log(JSON.stringify({requests, samples, errors}));
  }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
