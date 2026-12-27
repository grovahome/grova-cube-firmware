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
    async function load(name) {
      await page.goto('about:blank');
      await page.setContent(fs.readFileSync(path.join(directory, name + '.html'), 'utf8'));
    }
    const fits = async () => assert(await page.evaluate(() =>
      document.documentElement.scrollWidth <= innerWidth && document.querySelectorAll('#plot button').length > 0));
    await load('daily');
    await fits();
    assert.equal(await page.locator('#plot button').count(), 12);
    await page.locator('#plot button').nth(4).press('Enter');
    assert.match(await page.locator('#selected').textContent(), /17\.01\.2024/);
    assert.equal(await page.locator('#numbers b').first().textContent(), '–');
    await page.click('#prev');
    assert.equal(await page.locator('#prev').isDisabled(), true);
    await page.click('#next');
    await page.selectOption('#metric', '1');
    assert.match(await page.locator('#selected').textContent(), /%/);
    await page.setViewportSize({width: 320, height: 640});
    await page.waitForFunction(() => document.querySelectorAll('#plot button').length === 4);
    await fits();
    await load('cycles');
    await fits();
    assert.equal(await page.locator('#cycles tbody tr').count(), 2);
    assert.match(await page.locator('#cycles tbody tr').last().textContent(), /7 \(\+1\)/);
    await page.selectOption('#scope', '0');
    await page.selectOption('#metric', 'humidity');
    await page.locator('#plot button').first().click();
    assert.equal(await page.locator('#selected').textContent(), 'Anzucht · %');
    assert.equal(await page.locator('#values .active td').nth(6).textContent(), '4');
    assert.deepEqual(errors, []);
    console.log('Offline report checks passed for UTC summaries and phase comparisons.');
  } finally {
    await browser.close();
  }
}

const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'grova-reports-'));
run(temp).finally(() => fs.rmSync(temp, {recursive: true, force: true})).catch(error => {
  console.error(error);
  process.exitCode = 1;
});
