// Check the rendered accessibility tree and touch/keyboard paths without a controller.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const args = {};
for (let index = 2; index < process.argv.length; index += 2) args[process.argv[index]] = process.argv[index + 1];
const {chromium} = require(args['--playwright'] || 'playwright');

// Inline chart and event labels are kept in the markup, outside the JS catalogs.
async function checkInlineLabels(page, language) {
  const {count, failures} = await page.evaluate(lang => {
    const failures = [];
    let count = 0;
    for (const section of ['chart', 'period', 'event']) {
      const nodes = document.querySelectorAll('[data-' + section + '-en]');
      if (!nodes.length) failures.push('Missing ' + section + ' labels');
      for (const node of nodes) {
        const de = node.dataset[section + 'De'], en = node.dataset[section + 'En'];
        if (!de?.trim() || !en?.trim() || node.textContent !== (lang === 'de' ? de : en)) {
          failures.push([section, node.id, de, en, node.textContent]);
        }
        ++count;
      }
    }
    return {count, failures};
  }, language);
  assert.deepEqual(failures, []);
  return count;
}

// Pass a different marker for each field through the dashboard's real formatter.
// Comparing with replaceAll also checks repeated fields and translated word order.
async function checkUiFormat(page, language) {
  const {count, failures} = await page.evaluate(lang => {
    const failures = [];
    let count = 0;
    for (const [key, pair] of Object.entries(uiCaptions)) {
      const template = pair[lang === 'en' ? 1 : 0];
      const fields = template.match(/\{\w+\}/g);
      if (!fields) continue;
      const values = Object.create(null);
      let expected = template;
      for (const field of fields) {
        const name = field.slice(1, -1);
        values[name] = '<' + name + '>';
        expected = expected.replaceAll(field, values[name]);
      }
      if (uiFormat(key, values) !== expected) failures.push(key);
      count++;
    }
    return {count, failures};
  }, language);
  assert(count > 0, 'No UI templates checked for ' + language);
  assert.deepEqual(failures, [], 'Formatting failures in ' + language + ' for ' + failures.join(', '));
  return count;
}

// Measure rendered text over solid CSS background layers. Image-backed controls are
// covered separately by the layout tests. Disabled controls are not actionable.
async function checkTextContrast(page, view, theme) {
  await page.emulateMedia({colorScheme: theme});
  const {count, failures} = await page.evaluate(() => {
    const canvas = document.createElement('canvas');
    canvas.width = canvas.height = 1;
    const ctx = canvas.getContext('2d', {willReadFrequently: true});
    const luminance = () => {
      const rgb = [...ctx.getImageData(0, 0, 1, 1).data].slice(0, 3).map(channel => {
        const s = channel / 255;
        return s <= 0.04045 ? s / 12.92 : ((s + 0.055) / 1.055) ** 2.4;
      });
      return 0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2];
    };
    const paint = color => { ctx.fillStyle = color; ctx.fillRect(0, 0, 1, 1); };
    let count = 0;
    const failures = [];
    for (const el of document.querySelectorAll('h1,h2,h3,h4,p,label,summary,button,a,dt,dd,th,td')) {
      if (!el.checkVisibility({checkOpacity: true, checkVisibilityCSS: true}) || el.matches(':disabled')) continue;
      if (!el.getClientRects().length || ![...el.childNodes].some(n => n.nodeType === 3 && n.textContent.trim())) continue;
      const layers = [];
      let solid = true;
      for (let parent = el; parent; parent = parent.parentElement) {
        const style = getComputedStyle(parent);
        if (style.backgroundImage !== 'none' || Number(style.opacity) !== 1) { solid = false; break; }
        layers.unshift(style.backgroundColor);
        if (style.backgroundColor.startsWith('rgb(')) break;
      }
      if (!solid) continue;
      paint('white');
      for (const layer of layers) paint(layer);
      const bg = luminance();
      const style = getComputedStyle(el);
      paint(style.color);
      const fg = luminance();
      const ratio = (Math.max(bg, fg) + 0.05) / (Math.min(bg, fg) + 0.05);
      const large = parseFloat(style.fontSize) >= 24 ||
        (Number(style.fontWeight) >= 700 && parseFloat(style.fontSize) >= 18.67);
      if (ratio < (large ? 3 : 4.5)) failures.push([el.id || el.innerText.slice(0, 48), ratio.toFixed(2)]);
      ++count;
    }
    return {count, failures};
  });
  assert(count >= 8, view + ' did not render enough text to check');
  assert.deepEqual(failures, [], view + '/' + theme + ': ' + JSON.stringify(failures));
}

(async () => {
  const status = JSON.parse(fs.readFileSync(args['--blank'], 'utf8'));
  status.equipment.push(
    {id: 'dev1', name: 'Regallicht', profile: 'light_switch', output: 'OUT12_1', voltage: 12,
     mode: 'scheduled', plan: {enabled: true, slots: [{start_minute: 480, end_minute: 540, percent: 100}]},
     applied_percent: 0, requested_percent: 0, reason: 'REST'},
    {id: 'dev2', name: 'Pumpe', profile: 'pump', output: 'OUT5_1', voltage: 5,
     mode: 'manual', plan: {enabled: false, slots: []}, max_runtime_ms: 1000,
     applied_percent: 0, requested_percent: 0, reason: 'REST'});
  for (const output of status.outputs) output.assigned = status.equipment.some(d => d.output === output.id);
  const html = require('./dashboard_source.cjs').loadDashboard();
  const browser = await chromium.launch({headless: true, executablePath: args['--browser']});
  try {
    const page = await browser.newPage({hasTouch: true, viewport: {width: 390, height: 844}});
    const writes = [];
    await page.route('http://grova.test/**', route => {
      const request = route.request();
      if (request.method() !== 'GET') writes.push(request.url());
      const path = new URL(request.url()).pathname;
      if (path === '/') return route.fulfill({contentType: 'text/html', body: html});
      if (path === '/api/v1/status') return route.fulfill({json: status});
      return route.fulfill({json: {samples: [], series: [], events: []}});
    });
    await page.goto('http://grova.test/');
    const nav = page.getByRole('navigation', {name: 'Hauptnavigation'});
    await page.waitForFunction(() => connected && !statusBusy);
    const unnamed = [];
    for (const name of ['Übersicht', 'Geräte', 'Sensoren', 'Verlauf', 'System']) {
      const tab = nav.getByRole('button', {name, exact: true});
      await tab.tap();
      assert.equal(await tab.getAttribute('aria-current'), 'page');
      for (const theme of ['light', 'dark']) await checkTextContrast(page, name, theme);
      for (const role of ['button', 'link', 'textbox', 'combobox', 'checkbox', 'slider', 'spinbutton']) {
        const missing = await page.getByRole(role, {name: /^\s*$/}).evaluateAll(nodes =>
          nodes.map(node => node.id || node.outerHTML.slice(0, 90)));
        for (const id of missing) unnamed.push(name + ' / ' + role + ' / ' + id);
      }
    }
    await nav.getByRole('button', {name: 'Übersicht'}).tap();
    const release = page.locator('#rest');
    await release.tap();
    const review = page.getByRole('dialog', {name: 'Betrieb fortsetzen?'});
    assert(await review.isVisible());
    const cdp = await page.context().newCDPSession(page);
    const tree = await cdp.send('Accessibility.getFullAXTree');
    const dialog = tree.nodes.find(node => node.role.value === 'dialog');
    assert.equal(dialog.name.value, 'Betrieb fortsetzen?');
    const description = await page.locator('#resumeDescription').innerText();
    assert(description && dialog.description.value.includes(description));
    assert(dialog.description.value.includes('Regallicht'));
    await cdp.detach();
    assert(await review.getByRole('button', {name: 'Abbrechen'}).evaluate(el => el === document.activeElement));
    await page.keyboard.press('Tab');
    assert(await review.getByRole('button', {name: 'Betrieb freigeben'}).evaluate(el => el === document.activeElement));
    await page.keyboard.press('Escape');
    assert(!await review.isVisible());
    assert(await release.evaluate(el => el === document.activeElement));
    assert.deepEqual(writes, []);
    assert.deepEqual(unnamed, []);
    await page.locator('#nav-settings').tap();
    const language = page.locator('#uiLanguage');
    const choices = () => page.evaluate(() =>
      ['uiLanguage', 'eventLanguage', 'periodLanguage', 'bootLanguage', 'panelGuideLocale'].map(id => el(id).value));
    await language.waitFor();
    assert.deepEqual(await choices(), Array(5).fill('de'));
    await language.focus();
    await language.selectOption('en');
    assert(await language.evaluate(el => el === document.activeElement));
    assert.equal(await page.locator('html').getAttribute('lang'),'en');
    assert.equal(await page.locator('#connectorSelect option[value="FAN1"]').textContent(),'PWM fan 1');
    const catalogs = await page.evaluate(() => {
      const pairs={uiCaptions,operationLabels,panelCaptions,systemCaptions,warningCaptions,bootCaptions,
        pauseSaveReasonLabels,scheduleResumeBlockerLabels,chartCaptions,periodCaptions,eventChartCaptions,deviceCaptions};
      const failures=[];
      const fields=text=>(text.match(/\{\w+\}/g)||[]).sort().join(',');
      // A malformed token in both languages would otherwise compare equal.
      const validLabel=text=>typeof text==='string'&&text.trim()&&!/[{}]/.test(text.replace(/\{\w+\}/g,''));
      let count=0;
      for(const [name,entries] of Object.entries(pairs)){
        for(const [key,labels] of Object.entries(entries)){
          count++;
          if(!Array.isArray(labels)||labels.length!==2||!labels.every(validLabel)||
             fields(labels[0])!==fields(labels[1]))failures.push(name+'.'+key);
        }
      }
      for(const node of document.querySelectorAll('[data-ui]')){
        if(!Object.hasOwn(uiCaptions,node.dataset.ui)||node.textContent!==uiText(node.dataset.ui))failures.push(node.dataset.ui);
      }
      // Events use two separate objects. German quality text also includes
      // unrelated diagnostic labels, so check only the values used in the log.
      const {de,en}=eventLanguages;
      function compare(left,right,path){
        const keys=path==='event.quality'?['OK','VALID','STALE','INVALID','MISSING','unknown_sample_time']:
          new Set([...Object.keys(left),...Object.keys(right)]);
        for(const key of keys){
          const a=left[key],b=right[key],name=path+'.'+key;
          if(a&&b&&typeof a==='object'&&typeof b==='object')compare(a,b,name);
          else if(!validLabel(a)||!validLabel(b)||fields(a)!==fields(b))failures.push(name);
        }
      }
      compare(de,en,'event');
      // Comparing the maps alone misses a measurement absent in both languages.
      for(const id of Object.keys(physicalSignals)){
        if(!validLabel(de.signals[id])||!validLabel(en.signals[id]))failures.push('physical.'+id);
      }
      return {count,groups:Object.keys(pairs).length,failures,missing:uiText('missing.key'),inherited:uiText('constructor'),
        fallback:localizedCaption({sample:['Deutsch']},'sample','en')};
    });
    assert.deepEqual(catalogs.failures,[]);
    assert.equal(catalogs.missing,'Unknown');
    assert.equal(catalogs.inherited,'Unknown');
    assert.equal(catalogs.fallback,'Deutsch');
    const templates = await checkUiFormat(page, 'en');
    const inlineLabels = await checkInlineLabels(page, 'en');
    console.log(`Language coverage: ${catalogs.count} bilingual entries in ${catalogs.groups} catalogs with matching placeholders`);
    assert.deepEqual(await choices(), Array(5).fill('en'));
    assert.equal(await page.locator('#nav-settings').getAttribute('aria-current'), 'page');
    const english = page.getByRole('navigation', {name: 'Main navigation'});
    assert.deepEqual(await english.locator('button').allTextContents(), ['Overview','Devices','Sensors','History','System']);
    assert.equal(await english.locator('button svg').count(), 5);
    assert.equal(await page.getByText('Skip to content', {exact:true}).count(), 1);
    assert.equal(await page.locator('header').getAttribute('lang'), 'en');
    await page.setViewportSize({width:320,height:740});
    for (const name of ['Overview','Devices','Sensors','History','System']) {
      await english.getByRole('button', {name, exact:true}).tap();
      assert(await page.locator('[id^=view-]:visible').getByRole('heading', {name, level:2, exact:true}).first().isVisible());
      assert(await english.evaluate(node => node.scrollWidth <= node.clientWidth));
    }
    await page.reload();
    await page.waitForFunction(() => connected);
    assert.deepEqual(await choices(), Array(5).fill('en'));
    await page.evaluate(() => setBootLanguage('de',true));
    assert.equal(await language.inputValue(), '');
    await page.goto('http://grova.test/#onboarding');
    await page.reload();
    await page.waitForFunction(() => connected);
    assert.deepEqual(await choices(), ['', 'en','en','de','en']);
    assert.match(await page.locator('#onboardingStep').innerText(), /assigned/);
    assert.equal(await page.locator('#onboardingReview').innerText(), 'Review release');
    await page.locator('#nav-settings').tap();
    await language.selectOption('de');
    assert.equal(await page.locator('html').getAttribute('lang'),'de');
    assert.equal(await page.locator('#connectorSelect option[value="FAN2"]').textContent(),'PWM-Lüfter 2');
    assert.equal(await page.evaluate(()=>uiText('constructor')),'Unbekannt');
    assert.equal(await checkUiFormat(page, 'de'), templates);
    assert.equal(await checkInlineLabels(page, 'de'), inlineLabels);
    console.log('History and events switched ' + inlineLabels + ' inline labels in both languages');
    console.log('UI formatter passed for ' + templates + ' templates in both languages');
    assert.deepEqual(await choices(), Array(5).fill('de'));
    assert.equal(await nav.getByRole('button', {name:'Übersicht'}).count(), 1);
    await page.evaluate(() => {
      localStorage.clear();
      localStorage.setItem('grova.uiLanguage','constructor');
      localStorage.setItem('grova.eventLanguage','en');
    });
    await page.reload();
    await page.waitForFunction(() => connected);
    assert.deepEqual(await choices(), ['', 'en','de','de','de']);
    assert.equal(await nav.getByRole('button', {name:'Übersicht'}).count(), 1);
    await page.evaluate(() => {
      Storage.prototype.setItem = () => {throw Error('unavailable');};
      setUiLanguage('en',true);
    });
    assert.deepEqual(await choices(), Array(5).fill('en'));
    assert.deepEqual(writes, []);
    console.log('Accessibility: five touch destinations, control names, focus, language persistence and write-free cancellation passed');
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
