// Exercise the embedded page against a local fixture. No controller or login required.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const refresh = require('./refresh_fixture.cjs');
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i]] = process.argv[i + 1];
const { chromium } = require(args['--playwright'] || 'playwright');

(async () => {
  const status = JSON.parse(fs.readFileSync(args['--blank'], 'utf8'));
  status.equipment.push({
    id: 'dev1', name: 'Licht', profile: 'light_switch', output: 'OUT12_1', voltage: 12,
    mode: 'manual', plan: {enabled: false, slots: []}, applied_percent: 0, requested_percent: 0
  });
  status.outputs.find(o => o.id === 'OUT12_1').assigned = true;
  status.fan_ports[0].enabled = true;
  status.output_roles_assigned = true;
  status.rest_mode.enabled = false;
  const html = fs.readFileSync('src/controller/page.h', 'utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
  const browser = await chromium.launch({headless: true, executablePath: args['--browser']});
  try {
    const page = await browser.newPage({viewport: {width: 390, height: 844}});
    const commands = [], errors = [];
    let role = 'viewer', denied = false;
    page.on('pageerror', error => errors.push(error.message));
    await page.route('**/*', route => {
      const request = route.request();
      const path = new URL(request.url()).pathname;
      if (path === '/') return route.fulfill({contentType: 'text/html', body: html});
      if (path === '/api/v1/status') {
        return route.fulfill({json: status, headers: role ? {'X-GROVA-Role': role} : {}});
      }
      if (path === '/api/v1/control') {
        const payload = request.postDataJSON();
        commands.push(payload.cmd);
        if (denied) return route.fulfill({status: 403, json: {ok: false, error: 'ACCESS_ROLE'}});
        if (payload.cmd === 'set_rest_mode') status.rest_mode.enabled = payload.enabled;
        return route.fulfill({json: {ok: true}});
      }
      return route.fulfill({json: {samples: [], series: [], events: []}});
    });
    const idle = () => page.waitForFunction(() => connected && !statusBusy && !busy);
    const notice = page.locator('#accessNotice');
    const operating = ['#rest', '#fanvalue1', '#fans [data-energize]', '#equipment [data-energize]',
      '#fans [data-device-caption="stop"]', '#equipment [data-device-caption="stop"]'];
    const settings = ['#bulkEquipment', '#saveDisplay', '#rtcToggle', '#mqttHost', '#saveSharedDashboard',
      '#fans [data-device-caption="editFan"]', '#outputTests [data-output="OUT12_2"]'];
    const checkDisabled = async (selectors, expected) => {
      for (const selector of selectors) {
        assert.equal(await page.locator(selector).first().isDisabled(), expected, selector);
      }
    };
    await page.goto('http://grova.test/');
    await idle();
    assert.match(await notice.innerText(), /Nur lesen/);
    await checkDisabled([...operating, ...settings], true);
    await page.click('#nav-history');
    assert(await page.locator('#trendHistory').isVisible());
    await page.click('#nav-settings');
    assert(await page.locator('a[href="/wifi"]').isHidden());
    await page.selectOption('#uiLanguage', 'en');
    assert.match(await notice.innerText(), /Viewer/);
    await page.click('#nav-overview');
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1));
    assert.deepEqual(commands, []);

    // A role grant does not lift a device startup interlock.
    status.equipment[0].startup_remaining_ms = 2500;
    role = 'operator';
    await refresh(page);
    assert.match(await notice.innerText(), /Operator/);
    await checkDisabled(['#equipment [data-energize]'], true);
    status.equipment[0].startup_remaining_ms = 0;
    await refresh(page);
    await checkDisabled(operating, false);
    await checkDisabled(settings, true);
    await page.click('#equipment .device-row > summary');
    await page.click('#equipment [data-device-caption="stop"]');
    await idle();
    await page.click('#rest');
    await idle();
    assert.deepEqual(commands, ['stop_device', 'set_rest_mode']);
    assert(status.rest_mode.enabled);
    await checkDisabled(['#equipment [data-energize]', '#fans [data-energize]'], true);
    await page.click('#rest');
    assert(await page.locator('#confirmResume').isEnabled());

    // A role change during review must prevent the already open confirmation.
    role = 'viewer';
    await refresh(page);
    assert(await page.locator('#confirmResume').isDisabled());
    await page.click('#resumeDialog [value="cancel"]');
    assert.equal(commands.length, 2);
    role = 'operator';
    await refresh(page);
    await page.click('#rest');
    await page.click('#confirmResume');
    await idle();
    assert(!status.rest_mode.enabled);
    assert.equal(commands.length, 3);

    // The device remains authoritative if permissions change between polls.
    denied = true;
    await page.click('#rest');
    await idle();
    assert.match(await page.locator('#message').innerText(), /Your role does not allow/);
    assert(!status.rest_mode.enabled);
    status.outputs_ready = false;
    role = 'admin';
    await refresh(page);
    assert.match(await notice.innerText(), /Administrator/);
    await checkDisabled(['#equipment [data-energize]', '#fans [data-energize]'], true);
    status.outputs_ready = true;
    await refresh(page);
    await checkDisabled([...operating, ...settings], false);

    role = null;
    await refresh(page);
    await checkDisabled(operating, true);
    await page.reload();
    await idle();
    assert(await notice.isHidden());
    await checkDisabled([...operating, ...settings], false);
    assert.deepEqual(errors, []);
    console.log('Dashboard roles passed: Viewer, Operator, Administrator, role changes and standard profile');
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exit(1); });
