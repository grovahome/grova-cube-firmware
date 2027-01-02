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
  const html = require('./dashboard_source.cjs').loadDashboard();
  const browser = await chromium.launch({headless: true, executablePath: args['--browser']});
  try {
    const page = await browser.newPage({viewport: {width: 390, height: 844}});
    const commands = [], outputTests = [], errors = [];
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
        if (payload.cmd === 'test_output') outputTests.push(payload);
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
    const search=page.locator('#settingSearch'), matches=page.locator('#settingResults button');
    const searchCount=page.locator('#settingMatches');
    await search.fill('Broker');
    assert.equal(await matches.count(),0);
    assert.match(await searchCount.innerText(),/Keine passende/);
    await page.selectOption('#uiLanguage', 'en');
    assert.match(await searchCount.innerText(),/No matching/);
    await search.fill('diagnostics');
    await search.press('Enter');
    assert(await page.locator('#diagnosticsTitle').evaluate(node=>node.parentElement.open&&node===document.activeElement));
    assert.equal(await search.inputValue(),'');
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
    // A throttled tab can receive a click before the status expiry timer fires.
    // A stale reading must never start a device. Stop and Pause stay available.
    assert.deepEqual(await page.evaluate(() => {
      setupReceivedAt -= setupFreshMs;
      document.querySelector('#equipment [data-energize]').click();
      setupStatus(false);
      return ['#equipment [data-energize]', '#fans [data-energize]',
        '#equipment [data-device-caption="stop"]', '#fans [data-device-caption="stop"]', '#rest']
        .map(selector => document.querySelector(selector).disabled);
    }), [true, true, false, false, false]);
    await refresh(page);
    assert.deepEqual(commands, []);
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
    assert(await page.evaluate(() => {
      setupReceivedAt -= setupFreshMs;
      el('confirmResume').click();
      return el('resumeDialog').open && el('confirmResume').disabled;
    }));
    await refresh(page);
    assert(await page.locator('#confirmResume').isEnabled());
    assert.equal(commands.length, 2);

    // A role change during review must prevent the already open confirmation.
    role = 'viewer';
    await refresh(page);
    assert(await page.locator('#confirmResume').isDisabled());
    await page.click('#resumeDialog [value="cancel"]');
    assert.equal(commands.length, 2);
    role = 'operator';
    const boot = status.boot_session_id;
    delete status.boot_session_id;
    await refresh(page);
    assert(await page.locator('#rest').isDisabled());
    status.boot_session_id = boot;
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
    // Bind positive raw demand to the observed boot, leave OFF unbound.
    denied = false;
    for (const caption of ['on', 'off']) {
      await page.locator('#outputTests [data-output="OUT12_2"][data-caption="' + caption + '"]')
        .evaluate(button => button.click());
      await idle();
    }
    // A free analog port uses one button for both 0 V and positive demand.
    assert.deepEqual(await page.evaluate(() => {
      const input = el('value_0_10V_OUT_1');
      const button = document.querySelector('#outputTests [data-output="0_10V_OUT_1"]');
      setupStatus(false);
      const disabled = [4, 0, 5, 0].map(value => {
        input.value = value;
        input.dispatchEvent(new Event('input'));
        return button.disabled;
      });
      button.click();
      return disabled;
    }), [true, false, true, false]);
    await idle();
    assert.deepEqual(outputTests, [
      {cmd: 'test_output', output: 'OUT12_2', state: true, boot_session_id: boot},
      {cmd: 'test_output', output: 'OUT12_2', state: false},
      {cmd: 'test_output', output: '0_10V_OUT_1', percent: 0}
    ]);

    // A search result opens only its enclosing sections. Existing edits and
    // focus survive polling. No automatic write or exposure of typed values.
    await page.click('#nav-settings');
    const writes=commands.length;
    await search.fill('MQTT');
    assert.equal(await matches.count(),2);
    await search.press('Enter');
    assert(await matches.first().evaluate(node=>node===document.activeElement));
    await refresh(page);
    assert(await matches.first().evaluate(node=>node===document.activeElement));
    await search.fill('Broker');
    await matches.first().click();
    const host=page.locator('#mqttHost');
    assert(await host.isVisible());
    await host.fill('local-draft.test');
    await search.fill('local-draft.test');
    assert.equal(await matches.count(),0);
    await search.press('Escape');
    assert.equal(await search.inputValue(),'');
    await search.fill('wifi');
    await search.press('Enter');
    assert(await page.locator('h3[data-ui="wifiLabel"]').evaluate(node=>node===document.activeElement));
    assert.equal(await host.inputValue(),'local-draft.test');
    await search.fill('broker');
    assert.equal(await matches.count(),1);
    role = null;
    await refresh(page);
    assert.equal(await matches.count(),0);
    assert.equal(commands.length,writes);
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
