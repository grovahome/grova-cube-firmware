// UI-007 / UI-012 / TEST-003. Exercise a full rolling history in a touch viewport.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i]] = process.argv[i + 1];
const {chromium} = require(args['--playwright'] || 'playwright');

function ring(start) {
  // A 60-minute window straddling the 32-bit tick rollover.
  const samples = Array.from({length: 120}, (_, i) => ({
    uptime_ms: ((start + i - 60) * 30000) >>> 0, epoch_s: null,
  }));
  const series = [];
  function sensor(source, signal, unit, base) {
    const values = samples.map((_, i) => start + i === 118 ? null : base + ((start + i) % 10));
    series.push({kind: 'sensor', source, signal, unit, values});
  }
  for (let lane = 0; lane < 8; ++lane) {
    const co2 = 'SCD41@ch' + lane + '/0x62';
    for (const source of ['SHT4x@ch' + lane + '/0x44', 'SHT4x@ch' + lane + '/0x45', co2]) {
      sensor(source, 'climate.temperature_c', 'C', 20);
      sensor(source, 'climate.humidity_pct', '%', 50);
    }
    sensor(co2, 'climate.co2_ppm', 'ppm', 600);
  }
  sensor('VEML7700@ch0/0x10', 'light.lux', 'lx', 500);
  for (const source of ['FAN1','FAN2','OUT5_1','OUT12_1','OUT12_2','0_10V_OUT_1','0_10V_OUT_2']) {
    series.push({kind: 'output', source, signal: 'actuation.percent', unit: '%', values: samples.map(() => 0)});
  }
  assert.equal(series.length, 64);
  return {volatile: true, capacity: 120, interval_s: 30, max_series: 64, omitted: 0, samples, series};
}

(async () => {
  const html = fs.readFileSync('src/controller/page.h', 'utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
  const status = JSON.parse(fs.readFileSync(args['--blank'], 'utf8'));
  const browser = await chromium.launch({headless: true, executablePath: args['--browser']});
  try {
    const page = await browser.newPage({viewport: {width: 320, height: 740}, isMobile: true, hasTouch: true});
    const session = await page.context().newCDPSession(page);
    await session.send('Emulation.setCPUThrottlingRate', {rate: 4});
    const errors = [], unexpected = [];
    let history = ring(0);
    page.on('pageerror', error => errors.push(error.message));
    await page.route('**/*', route => {
      const req = route.request(), url = new URL(req.url());
      if (req.method() !== 'GET' || url.origin !== 'http://grova.test') {
        unexpected.push([req.method(), req.url()]);
        return route.abort();
      }
      if (url.pathname === '/') return route.fulfill({contentType: 'text/html', body: html});
      if (url.pathname === '/api/v1/status') return route.fulfill({json: status});
      if (url.pathname === '/api/v1/history') return route.fulfill({json: history});
      return route.fulfill({status: 404, json: {}});
    });
    await page.goto('http://grova.test/');
    await page.waitForFunction(() => connected && historyData?.series.length === 64 && !historyBusy);
    await page.tap('#nav-history');
    await page.tap('#trendPeriods [data-range="60"]');
    await page.tap('#trendDetails > summary');
    await page.selectOption('#trendSeries', 'SHT4x@ch0/0x44|climate.temperature_c');
    await page.tap('#trendPointDetails > summary');
    const point = page.locator('#trendPoint');
    await point.focus();
    await point.press('End');
    await point.press('ArrowLeft');
    const detail = page.locator('#trendPointValue');
    const gap = await detail.innerText();
    assert.match(gap, /Kein gültiger Messwert/);
    assert.match(await point.getAttribute('aria-valuetext'), /119 von 120/);
    const times = [];
    for (let start = 1; start <= 5; ++start) {
      history = ring(start);
      times.push(await page.evaluate(async () => {
        const before = performance.now();
        await refreshHistory();
        await new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)));
        return Math.round(performance.now() - before);
      }));
      assert.equal(await point.inputValue(), String(118 - start));
      assert((await point.getAttribute('aria-valuetext')).includes((119 - start) + ' von 120'));
      assert.equal(await detail.innerText(), gap);
      assert.equal(await point.evaluate(node => node === document.activeElement), true);
      assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1));
    }
    await point.press('ArrowRight');
    assert.match(await detail.innerText(), /29 °C/);
    assert.deepEqual(errors, []);
    assert.deepEqual(unexpected, []);
    console.log('Mobile 320px, Chromium 4x CPU slowdown, 64 x 120 history. Refresh through two frames (ms):', times);
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
