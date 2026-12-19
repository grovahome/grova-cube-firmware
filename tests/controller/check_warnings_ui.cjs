// Chromium, production dashboard and simulated status only. All requests are intercepted.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i]] = process.argv[i+1];
const {chromium} = require(args['--playwright'] || 'playwright');
const refresh = require('./refresh_fixture.cjs');
const html = file => fs.readFileSync(file, 'utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];

function fixture(lang) {
  const d = JSON.parse(fs.readFileSync(args['--blank'], 'utf8'));
  const source = 'SHT4x@ch0/0x44';
  const readings = [['climate.temperature_c','C',32,30], ['climate.humidity_pct','%',80,75]];
  d.signals = readings.map(([id,unit,value]) => ({id,source,unit,value,age_ms:1200,quality:'OK',valid:true}));
  d.devices = [{type:'SHT4x',channel:0,address:68,source,ready:true,signals:d.signals}];
  d.time_synced = true;
  d.epoch_s = 1797663600;
  d.wifi_connected = true;
  d.fan_ports[0] = {
    enabled:true, name:lang==='de'?'Abluft':'Exhaust', mode:'automatic', fan_role:'exhaust',
    plan:{enabled:false,slots:[]}, automation_ready:true,
    automation:{fallback_percent:35,rules:readings.map(([signal,,,maximum]) =>
      ({signal,source,direction:'lower',target:maximum-5,maximum,above_percent:100}))},
    automation_status:{reason:'ABOVE_MAXIMUM',demand_percent:100,winning_rule:0,execution_block:'REST',
      rules:d.signals.map(({id,unit,value},i) => ({signal:id,source,unit,value,input_state:'OK',
        age_ms:1200,observed_limit:'ABOVE_MAXIMUM',active_limit:'ABOVE_MAXIMUM',selected:i===0}))}
  };
  d.fan1.enabled = true;
  d.equipment_revision++;
  return d;
}

async function run(browser, width, lang, before) {
  const de = lang==='de', d = fixture(lang), errors = [], writes = [];
  const page = await browser.newPage({viewport:{width,height:844},isMobile:width<600,hasTouch:width<600,
    colorScheme:width===320?'dark':'light'});
  page.on('pageerror', error => errors.push(error.message));
  const body = html(before ? args['--before'] : 'src/controller/page.h');
  let offline = false, hold;
  await page.route('**/*', async route => {
    const request = route.request(), url = new URL(request.url());
    if (request.method()!=='GET' || url.pathname==='/api/v1/control') writes.push(request.url());
    if (url.pathname==='/') return route.fulfill({contentType:'text/html',body});
    if (url.pathname==='/api/v1/status') {
      if (offline) return route.abort('connectionfailed');
      if (hold) await hold;
      return route.fulfill({json:d});
    }
    return route.fulfill({json:{}});
  });
  await page.addInitScript(language => {
    localStorage.setItem('grova.uiLanguage', language);
    // Request status explicitly to make the delayed response reproducible.
    const interval = window.setInterval;
    window.setInterval = (fn,...args) => fn.name==='pollStatus' ? 0 : interval(fn,...args);
  }, lang);
  await page.goto('http://grova.test/');
  await page.waitForFunction(() => connected && !statusBusy);
  const panel = page.locator('#warningPanel'), summary = page.locator('#warningDetails > summary');
  const list = page.locator('#warningList'), protection = page.locator('#warningProtection');
  const snapshot = async name => {
    if (!args['--screenshots'] || width!==390) return;
    console.log(name,lang,'panel height',(await panel.boundingBox()).height,
      'devices top',(await page.locator('#deviceState').boundingBox()).y);
    await page.screenshot({path:path.join(args['--screenshots'], name+'-'+lang+'.png')});
  };
  await snapshot(before?'before':'after');
  if (before) {
    assert.deepEqual(errors, []);
    return page.close();
  }
  const caption = n => de ? 'Achtung: '+n+' aktive Warnung'+(n===1?'':'en')
    : 'Caution: '+n+' active warning'+(n===1?'':'s');
  const unknown = de?'Warnstatus unbekannt':'Warning status unknown';
  const focused = locator => locator.evaluate(node => document.activeElement===node);
  const fits = async () => assert(await page.evaluate(() => document.documentElement.scrollWidth<=innerWidth));
  const fan = d.fan_ports[0], status = fan.automation_status, readings = status.rules;
  const buttons = list.getByRole('button',{name:de?'Zur Regeldiagnose':'Open rule diagnostics'});
  assert.equal(await summary.innerText(),caption(2));
  assert(await list.isHidden());
  const bar = await summary.boundingBox();
  assert(bar.height>=44 && bar.height<=48,
    `Warning summary at ${width}px (${lang}) measured ${bar.height}px, expected 44–48px`);
  await fits();
  if (width<600) await summary.tap();
  else await summary.click();
  assert(await list.isVisible());
  await snapshot('open');
  assert.equal(await buttons.count(),1);
  assert.equal(await list.locator('h3').innerText(),fan.name);
  assert.equal(await list.locator('p').count(),2);
  assert.match(await list.innerText(),/32 °C[\s\S]*80 %/);
  await fits();
  if (width<600) await summary.tap();
  else await summary.click();
  assert(await list.isHidden());
  await summary.press('Enter');
  assert(await list.isVisible());
  await summary.focus();
  await refresh(page);
  assert(await focused(summary));
  await page.keyboard.press('Tab');
  assert(await focused(buttons));
  readings[0].value = 33;
  await refresh(page);
  assert(await focused(buttons));
  assert.match(await list.innerText(),/33 °C/);
  status.rules = readings.slice(0,1);
  await refresh(page);
  assert.equal(await summary.innerText(),caption(1));
  assert(await focused(buttons));
  const second = structuredClone(fan);
  second.name = de?'Umluft':'Circulation';
  d.fan_ports[1] = second;
  d.fan2.enabled = true;
  d.equipment_revision++;
  await refresh(page);
  assert.equal(await summary.innerText(),caption(2));
  assert.equal(await buttons.count(),2);
  assert.deepEqual(await list.locator('h3').allInnerTexts(),[fan.name,second.name]);
  assert(await focused(buttons.first()));
  await buttons.last().press('Enter');
  assert(await focused(page.locator('#diagnosis_FAN2 > summary')));
  await summary.press('Space');
  assert(await list.isHidden());
  d.active_faults = ['OUTPUT_INIT','FAN_FAULT'];
  d.warning = 'OUTPUT_INIT';
  d.outputs_ready = false;
  status.execution_block = 'TACHO_FAULT';
  await refresh(page);
  assert(await list.isHidden());
  assert(await protection.isVisible());
  const reasons = await protection.innerText();
  assert.match(reasons,de?/Ausgangstreiber nicht bereit/:/Output driver unavailable/);
  assert.match(reasons,de?/Drehzahlfehler/:/Fan speed fault/);
  assert.match(reasons,de?/Abluft · Drehzahlfehler/:/Exhaust · Fan speed fault/);
  assert.equal(await protection.locator('p').count(),3);
  await fits();
  status.execution_block = 'REST';
  status.rules = [];
  second.automation_status.rules = [];
  await refresh(page);
  assert(await summary.isHidden());
  assert(await protection.isVisible());
  offline = true;
  await refresh(page);
  assert.equal(await panel.innerText(),unknown);
  await page.evaluate(() => window.dispatchEvent(new Event('online')));
  assert.equal(await panel.innerText(),unknown);
  d.active_faults = [];
  d.outputs_ready = true;
  d.warning = 'OK';
  offline = false;
  await refresh(page);
  assert(await panel.isHidden());
  status.rules = readings;
  await refresh(page);
  assert.equal(await summary.innerText(),caption(2));
  assert(await list.isHidden());
  await summary.press('Space');
  assert(await list.isVisible());
  // A reply already in flight before a network transition cannot clear "unknown".
  let release;
  hold = new Promise(resolve => {release=resolve;});
  const request = page.waitForRequest(r => r.url().includes('/api/v1/status'));
  const pending = refresh(page);
  await request;
  await page.evaluate(() => {
    window.dispatchEvent(new Event('offline'));
    window.dispatchEvent(new Event('online'));
  });
  assert.equal(await panel.innerText(),unknown);
  release();
  await pending;
  assert.equal(await panel.innerText(),unknown);
  status.rules = readings.slice(0,1);
  await refresh(page);
  assert.equal(await summary.innerText(),caption(1));
  assert(await list.isVisible());
  status.rules = [];
  await refresh(page);
  assert(await panel.isHidden());
  assert.deepEqual(writes, []);
  assert.deepEqual(errors, []);
  await page.close();
}

(async () => {
  const browser = await chromium.launch({executablePath:args['--browser']});
  try {
    for (const lang of ['de','en']) {
      if (args['--before']) await run(browser,390,lang,true);
      for (const width of [320,390,1440]) {
        await run(browser,width,lang,false);
        console.log('Warning panel passed',width,lang);
      }
    }
  } finally { await browser.close(); }
})().catch(error => {console.error(error);process.exitCode=1;});
