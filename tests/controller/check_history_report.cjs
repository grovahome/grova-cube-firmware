// Check reports generated from synthetic SQLite fixtures, without a controller or web server.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const {chromium} = require('playwright');

async function run(directory) {
  execFileSync('python', [path.join(__dirname, 'history_report_examples.py'), directory]);
  const browser = await chromium.launch({executablePath: process.argv[2]});
  try {
    const page = await browser.newPage({offline: true});
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    page.on('request', request => errors.push(request.url()));
    async function load(name, adapt = html => html) {
      await page.goto('about:blank');
      await page.setContent(adapt(fs.readFileSync(path.join(directory, name + '.html'), 'utf8')));
    }
    const visibleRows = page.locator('#values tbody tr:visible');
    async function checkPrint(heading, expectedLabels) {
      const screen = await visibleRows.allTextContents();
      const selection = await page.locator('#selected').textContent();
      await page.evaluate(() => { window.print = () => { window.printRequested = true; }; });
      await page.locator('#print').press('Enter');
      assert(await page.evaluate(() => window.printRequested));
      await page.emulateMedia({media: 'print'});
      assert.equal(await page.locator('button:visible,select:visible,#comparison:visible,#chart:visible').count(), 0);
      assert.equal(await page.locator('#values thead tr:visible').first().textContent(), heading);
      assert.deepEqual(await visibleRows.locator('th').allTextContents(), expectedLabels);
      await page.emulateMedia({media: 'screen'});
      assert.deepEqual(await visibleRows.allTextContents(), screen);
      assert.equal(await page.locator('#selected').textContent(), selection);
    }
    const fits = async () => assert(await page.evaluate(() =>
      document.documentElement.scrollWidth <= innerWidth && document.querySelectorAll('#plot button').length > 0));
    await load('daily');
    await fits();
    assert.equal(await page.locator('#plot button').count(), 12);
    await page.locator('#plot button').nth(4).press('Enter');
    assert.match(await page.locator('#selected').textContent(), /17\.01\.2024/);
    assert.equal(await page.locator('#numbers b').first().textContent(), '–');
    assert.equal(await page.locator('#values .active td').last().textContent(), '0 / 1.440');
    await page.click('#prev');
    assert.equal(await page.locator('#prev').isDisabled(), true);
    assert.equal(await visibleRows.count(), 12);
    assert.equal(await visibleRows.last().locator('th').textContent(), '12.01.2024');
    await page.click('#next');
    await page.selectOption('#metric', '1');
    assert.match(await page.locator('#selected').textContent(), /%/);
    await page.setViewportSize({width: 320, height: 640});
    await page.waitForFunction(() => document.querySelectorAll('#plot button').length === 4);
    await fits();
    assert.equal(await visibleRows.count(), 4);
    assert.equal(await page.locator('#values .active td').last().textContent(), '3 / 1.440');
    const dates = Array.from({length: 24}, (_, i) => String(i + 1).padStart(2, '0') + '.01.2024');
    await checkPrint('Luftfeuchte · SHT4x · Beispieldaten · %', dates);
    await load('daily', html => html.replace('"climate.temperature_c"', '"constructor"'));
    assert.equal(await page.locator('#metric option').first().textContent(), 'constructor · SHT4x · Beispieldaten');
    await load('cycles');
    await fits();
    assert.equal(await page.locator('#cycles tbody tr').count(), 2);
    assert.match(await page.locator('#cycles tbody tr').last().textContent(), /7 \(\+1\)/);
    await page.selectOption('#scope', '0');
    await page.selectOption('#metric', 'humidity');
    await page.locator('#plot button').first().click();
    assert.equal(await page.locator('#selected').textContent(), 'Anzucht · %');
    assert.equal(await page.locator('#values .active td').nth(6).textContent(), '4');
    await checkPrint('Phasen · Zyklus 1 · Luftfeuchte · SHT4x · Beispieldaten · %',
                     ['Anzucht', 'Wachstum', 'Abschluss']);
    assert.deepEqual(errors, []);
    console.log('Offline report checks passed for UTC summaries, phase comparisons and print layouts.');
  } finally {
    await browser.close();
  }
}

const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'grova-reports-'));
run(temp).finally(() => fs.rmSync(temp, {recursive: true, force: true})).catch(error => {
  console.error(error);
  process.exitCode = 1;
});
