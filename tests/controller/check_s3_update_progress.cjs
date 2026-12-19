// Optional read-only check of the Founder OTA stream during a separately supervised update.
// node tests/controller/check_s3_update_progress.cjs IP PREFLIGHT_JSON DASHBOARD_GZIP APPLICATION_BIN [--ready-only]
const assert = require('node:assert/strict');
const fs = require('node:fs');
const net = require('node:net');
const zlib = require('node:zlib');
const {chromium} = require('playwright');
const [ip, path, gzip, image] = process.argv.slice(2);
assert(net.isIPv4(ip) && /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(ip));
const before = JSON.parse(fs.readFileSync(path, 'utf8').replace(/^\uFEFF/, ''));
for (const flag of ['paused','all_outputs_off','healthy','settings_ok','ota_ready']) assert.equal(before[flag], true);
const size = fs.statSync(image).size;
const html = zlib.gunzipSync(fs.readFileSync(gzip));
const origin = 'http://' + ip;

async function main() {
  const browser = await chromium.launch({headless:true});
  try {
    const errors = [];
    const page = await browser.newPage({serviceWorkers:'block'});
    // Start at the real private origin. A synthetic navigation has no LAN address
    // space in Chromium and cannot open the otherwise same-origin stream.
    const status = origin + '/api/v1/status';
    await page.route('**/*', route => route.request().url() === status ? route.continue() : route.abort());
    const initial = await page.goto(status, {timeout:5000});
    await page.unroute('**/*');
    assert.equal(initial.status(), 200);
    assert.match(initial.headers()['content-type'], /^application\/json\b/);
    const d = await initial.json();
    for (const key of ['cube_id','boot_session_id','firmware_elf_sha256','equipment_revision']) {
      assert(Object.hasOwn(before,key));
      assert.equal(d[key], before[key], key);
    }
    assert(d.healthy && d.settings_ok && d.ota_ready && d.rest_mode.enabled);
    let streams = 0;
    page.on('response', res => {
      if (res.url().endsWith('/ota/progress')) console.log('Stream response',res.status(),res.headers()['content-type']);
    });
    page.on('pageerror', error => errors.push(error.message));
    await page.route('**/*', async route => {
      const req = route.request(), url = new URL(req.url());
      if (req.method() === 'GET' && url.origin === origin) {
        if (url.pathname === '/api/v1/status') {
          // Do not poll the controller while the ArduinoOTA handler owns the loop.
          return streams ? route.abort() : route.fulfill({json:d});
        }
        if (url.pathname === '/api/v1/ota/progress' && !streams &&
            req.headers()['x-grova-core'] === before.cube_id) {
          streams++;
          return route.continue();
        }
        if (url.pathname === '/favicon.ico' || url.pathname.startsWith('/api/v1/history')) {
          return route.fulfill({status:204});
        }
      }
      errors.push('Unexpected request ' + req.method() + ' ' + url.pathname);
      await route.abort();
    });
    await page.setContent(html.toString('utf8'));
    await page.waitForFunction(() => connected && !document.getElementById('otaWatch').disabled, null, {timeout:5000});
    await page.evaluate(() => {
      window.progressLog = [];
      const original = showOtaWatchMessage;
      showOtaWatchMessage = key => {
        original(key);
        const bar = document.getElementById('otaBytes');
        const last = window.progressLog.at(-1);
        if (!last || key !== last.key || bar.value !== last.written) {
          window.progressLog.push({key,written:bar.value,total:bar.max});
        }
      };
      document.getElementById('otaWatch').click();
    });
    await page.waitForFunction(() => otaWatchMessage === 'watchWaiting' || !otaWatch, null, {timeout:5000});
    assert.deepEqual(errors, []);
    assert.equal(await page.evaluate(() => otaWatchMessage),'watchWaiting');
    console.log('Ready on verified preflight boot. No update is sent by this test.');
    if (process.argv[6] === '--ready-only') {
      await page.evaluate(() => document.getElementById('otaWatch').click());
      await page.waitForFunction(() => !otaWatch && otaWatchMessage === 'watchStopped', null, {timeout:3000});
      assert.equal(streams, 1);
      assert.deepEqual(errors, []);
      console.log('Stopped monitoring without a transfer.');
      return;
    }
    await page.waitForFunction(() => !otaWatch, null, {timeout:126000});
    const log = await page.evaluate(() => window.progressLog);
    console.log(JSON.stringify(log));
    assert.equal(streams, 1);
    assert.deepEqual(errors, []);
    assert.equal(log.at(-1).key, 'watchFinished');
    const counts = log.filter(row => row.key === 'watchProgress');
    assert(counts.length >= 2 && counts.length <= 11);
    assert.equal(counts[0].written, 0);
    assert.equal(counts.at(-1).written, size);
    for (const [i,row] of counts.entries()) {
      assert.equal(row.total, size);
      if (i) assert(Math.floor(row.written * 10 / size) > Math.floor(counts[i-1].written * 10 / size));
    }
    console.log('Progress stream passed. Verify the new boot separately.');
  } finally {
    await browser.close();
  }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
