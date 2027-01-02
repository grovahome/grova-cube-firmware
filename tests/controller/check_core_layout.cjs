// Exercise the embedded HTML with an isolated status fixture. Optional screenshot capture.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i]] = process.argv[i + 1];
const playwright = require(args['--playwright'] || 'playwright');
const engine = args['--engine'] || 'chromium';
assert(['chromium','firefox','webkit'].includes(engine),'Unknown browser engine: '+engine);

(async () => {
  const html = require('./dashboard_source.cjs').loadDashboard(args['--page'] || undefined);
  const status = JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
  const sensors = [
    ['SHT4x',3,68,'climate.temperature_c','C',23.4],
    ['SHT4x',3,68,'climate.humidity_pct','%',63.2],
    ['SCD41',2,98,'climate.co2_ppm','ppm',812],
    ['VEML7700',1,16,'light.lux','lx',8540],
  ];
  const samples = Array.from({length:11},(_,i)=>({uptime_ms:i*30000,epoch_s:null}));
  const series = [];
  status.signals = [];
  for(const [type,channel,address,id,unit,value] of sensors){
    const source=type+'@ch'+channel+'/0x'+address.toString(16).toUpperCase();
    let device=status.devices.find(d=>d.source===source);
    if(!device){device={source,type,channel,address,ready:true,signals:[]};status.devices.push(device);}
    const reading={source,id,unit,value,age_ms:1200,valid:true,quality:'OK'};
    device.signals.push(reading);status.signals.push(reading);
    const offsets=[-.6,-.4,-.2,-.3,-.4,-.2,0,.1,0,-.1,0];
    series.push({kind:'sensor',source,signal:id,unit,values:offsets.map(n=>value+n*(unit==='ppm'||unit==='lx'?30:1))});
  }
  for(const [index,name,profile,output] of [[1,'Pumpe','pump','OUT5_1'],[2,'Licht','light_0_10v','0_10V_OUT_1']]){
    status.equipment.push({id:'dev'+index,name,profile,output,enabled:true,mode:'manual',plan:{enabled:false,slots:[]},
      applied_percent:0,requested_percent:0,max_runtime_ms:10000,reason:'REST'});
    status.outputs.find(o=>o.id===output).assigned=true;
  }
  Object.assign(status.virtual_climate,{quality:'OK',source:status.signals[0].source,air_vpd_kpa:1.06,dew_point_c:16,absolute_humidity_g_m3:13.3,wet_bulb_estimated_c:18.7});
  const browser=await playwright[engine].launch({headless:true,executablePath:args['--browser']});
  try{
    // Firefox supports touch and narrow viewports but not mobile viewport emulation.
    const context=await browser.newContext({viewport:{width:390,height:844},colorScheme:'light',isMobile:engine!=='firefox',hasTouch:true});
    const page=await context.newPage();
    // This fixture refreshes explicitly. Avoid aborting a background status
    // request during reload, which WebKit reports as a page error.
    await page.addInitScript(()=>{
      const interval=window.setInterval.bind(window);
      window.setInterval=(callback,...args)=>callback.name==='pollStatus'?0:interval(callback,...args);
    });
    const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
    const errors=[],writes=[];let offline=false;
    page.on('pageerror',error=>errors.push(error.message));
    await page.route('**/*',route=>{
      const url=new URL(route.request().url());
      assert.equal(url.origin,'http://grova.test');
      if(route.request().method()!=='GET'){writes.push(url.pathname);return route.abort();}
      if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
      if(url.pathname==='/api/v1/status')return route.fulfill({status:offline?503:200,json:status});
      if(url.pathname==='/api/v1/history')return route.fulfill({json:{
        volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples,series
      }});
      return route.fulfill({status:404,json:{}});
    });
    await page.goto('http://grova.test/');
    await page.waitForFunction(()=>connected&&!historyBusy&&
      (historyData||(typeof chartStatus!=='undefined'&&chartStatus==='unavailable')));
    assert.deepEqual(await page.evaluate(()=>historyData&&[historyData.samples.length,historyData.series.length]),
      [samples.length,series.length],'Expected the full live history fixture before checking the layout');
    const capture=async name=>{
      if(args['--screenshots']){
        fs.mkdirSync(args['--screenshots'],{recursive:true});
        await page.screenshot({path:path.join(args['--screenshots'],name+'.png')});
      }
    };
    const chooseLanguage=async lang=>{
      await page.click('#nav-settings');
      await page.selectOption('#uiLanguage',lang);
      await page.click('#nav-overview');
      await page.waitForFunction(()=>!historyBusy&&!statusBusy);
    };
    const layout=()=>page.evaluate(()=>dashboardCardLayout());
    const originalLayout=await layout();
    if(!args['--page']){
      // Updating a sample must preserve keyboard focus and the trend canvas.
      const first=page.locator('#signals article').first();
      const historyLink=first.locator('[data-series]');
      await historyLink.focus();
      const card=await first.elementHandle();
      const oldValue=await first.locator('.metric').textContent();
      const canvas=await first.locator('canvas').elementHandle();
      const reading=status.signals[0],value=reading.value;
      reading.value+=2;
      await refreshFixture();
      assert.equal(await card.evaluate(node=>node.isConnected&&node.contains(document.activeElement)),true);
      assert.equal(await canvas.evaluate(node=>node.isConnected),true);
      assert.notEqual(await first.locator('.metric').textContent(),oldValue);
      assert.equal(await first.locator('[data-target]').getAttribute('data-value'),String(reading.value));
      reading.value=value;
      await refreshFixture();
      assert.equal(await first.locator('.metric').textContent(),oldValue);
      await historyLink.blur();
      // Let a sample expire between polls, then publish a fresh one. A
      // neighbouring reading on the same module keeps its own lifetime.
      const neighbour=page.locator('#signals article').nth(1).locator('.metric');
      const priorHumidity=await neighbour.innerText();
      await page.evaluate(()=>{
        state.signals[0].age_ms=9950;
        setupReceivedAt=performance.now();
        renderReadingCards(state);
      });
      await first.locator('.metric').filter({hasText:'—'}).waitFor({timeout:2600});
      assert.equal(await first.locator('[data-target]').count(),0);
      assert.equal(await neighbour.innerText(),priorHumidity);
      await refreshFixture();
      assert.equal(await first.locator('.metric').textContent(),oldValue);
    }
    // Reuse the four-reading fixture so a comparison starts from identical data.
    async function dailyOverview(lang,width){
      const de=lang==='de';
      await page.setViewportSize({width,height:width===1440?900:844});
      await chooseLanguage(lang);
      if(!args['--page'])await refreshFixture();
      const top=()=>page.evaluate(()=>window.scrollTo(0,0));
      const fits=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),
        'Overview overflow '+lang+' '+width);
      const shot=async name=>{
        await top();
        await capture((args['--page']?'before':'after')+'-'+name+'-'+lang+'-'+width);
      };
      await shot('daily');
      if(args['--page'])return;
      const details=page.locator('#overviewDetails'),alert=page.locator('#overviewAlert');
      const panel=page.locator('#warningPanel');
      assert(await panel.isHidden(),'A logged warning is not a live warning');
      assert(await alert.isHidden()&&await page.isHidden('#overviewResources'));
      const bottom=width===1440?900:(await page.locator('nav').boundingBox()).y;
      for(const selector of ['#signals','#nextAction','#deviceState .device-row:first-child']){
        const box=await page.locator(selector).first().boundingBox();
        assert(box.y>=0&&box.y+box.height<=bottom,selector+' outside '+lang+' '+width);
      }
      await page.click('#overviewDetails > summary');
      assert(await alert.isVisible()&&await page.isVisible('#overviewResources'));
      assert.match(await details.innerText(),de?/Früherer Eintrag/:/Past event/);
      await page.click('#overviewDetails > summary');
      const backup={format:'grova-dashboard-layout',version:1,layout:{
        hidden:['widget.resources','widget.alerts','widget.climate','widget.trends','widget.unknown'],
        order:['light.lux','climate.temperature_c'],wide:['light.lux'],
        sources:[['climate.temperature_c',status.signals[0].source]],
        sourceCards:[status.signals[0].source+'|climate.temperature_c']
      }};
      await page.click('#nav-settings');
      const section=page.locator('[data-ui="backupLayout"]');
      if(!await section.evaluate(s=>s.parentElement.open))await section.click();
      await page.setInputFiles('#dashboardLayoutFile',{name:'custom.json',mimeType:'application/json',
        buffer:Buffer.from(JSON.stringify(backup))});
      await page.click('#applyDashboardBackup');
      const [download]=await Promise.all([page.waitForEvent('download'),page.click('[data-ui="layoutDownload"]')]);
      assert.deepEqual(JSON.parse(fs.readFileSync(await download.path())),backup);
      await page.reload();
      await page.waitForFunction(()=>connected&&!statusBusy&&!historyBusy&&historyData);
      assert.deepEqual(await layout(),backup.layout);
      assert(await details.isHidden()&&await page.isHidden('#virtualClimate'));
      assert.match(await page.locator('#signals article').first().innerText(),/8[,.]540/);
      assert.equal(await page.locator('#signals canvas').count(),0);
      await fits();
      const old=structuredClone(status);
      status.rest_mode.enabled=false;status.schedule_run_enabled=true;status.time_synced=true;
      const name='A'.repeat(39);
      status.equipment[0].name=name;
      status.equipment_revision++;
      status.next_action={name,tomorrow:true,minute:485,variable:false,pulse:false,percent:100};
      status.warning='SETTINGS';
      await refreshFixture();
      assert((await page.innerText('#nextAction')).includes(name));
      assert(await panel.isVisible()&&await alert.isHidden());
      await fits();await shot('custom');
      status.warning='OK';
      Object.assign(status.signals[0],{value:null,valid:false,quality:'MISSING'});
      // A pinned physical source has its own readings in addition to the alias.
      Object.assign(status.devices[0].signals[0],status.signals[0]);
      await refreshFixture();
      assert(await panel.isHidden());
      assert.match(await page.innerText('#signals'),de?/Kein aktueller Messwert/:/No current reading/);
      offline=true;await refreshFixture();
      assert(await page.isVisible('#warningUnknown')&&await alert.isHidden());
      assert(!((await page.innerText('#nextAction')).includes(name)));
      assert(await page.isDisabled('#rest'));
      await fits();await shot('offline');
      offline=false;delete status.next_action;Object.assign(status,old);
      await refreshFixture();await page.click('#editLayout');await page.click('#resetDashboardCards');
      await page.locator('#dashboardSettings .heading button').click();
      assert.deepEqual(await layout(),originalLayout);
      for(const view of ['manage','sensors','history','settings','overview']){
        await page.click('#nav-'+view);await fits();
      }
    }
    async function compactOverview(lang){
      await chooseLanguage(lang);
      // Include both sides of the transition from bottom to side navigation.
      for(const [width,height] of [[320,568],[360,640],[640,360],[740,360],[741,320],[844,390]]){
        const label=engine+' '+lang+' '+width+'x'+height;
        await page.setViewportSize({width,height});
        // Polling is disabled here. Keep this a live layout test even when
        // resizing across all viewports outlasts the status freshness window.
        await refreshFixture();
        await page.evaluate(()=>window.scrollTo(0,0));
        const nav=await page.locator('nav').boundingBox();
        const bottom=width<=740?nav.y:height;
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'Horizontal overflow '+label);
        assert(nav.y>=0&&nav.y+nav.height<=height,'Navigation outside '+label);
        for(const selector of ['#signals','.next-action','#rest']){
          const box=await page.locator(selector).boundingBox();
          assert(box.height>0&&box.y>=0&&box.y+box.height<=bottom,selector+' outside '+label+' '+JSON.stringify({box,bottom}));
        }
        assert(await page.locator('nav button,#rest').evaluateAll(nodes=>nodes.length===6&&nodes.every(node=>{
          const box=node.getBoundingClientRect();
          return box.height>=44&&box.width>=44;
        })),'Small touch target '+label);
        // Wide system fonts can also wrap the four-column landscape labels.
        const fit=await page.evaluate(bottomNav=>{
          const saved=document.body.style.fontFamily;
          try{
            document.body.style.fontFamily='"DejaVu Sans",system-ui,sans-serif';
            const box=sel=>document.querySelector(sel).getBoundingClientRect();
            return {limit:bottomNav?box('nav').top:innerHeight,
             last:Math.max(...['#rest','#signals','.next-action'].map(sel=>box(sel).bottom))};
          }finally{document.body.style.fontFamily=saved;}
        },width<=740);
        assert(fit.last<=fit.limit,'Wide font '+label+' '+JSON.stringify(fit));
        await capture('compact-'+lang+'-'+width);
      }
    }
    for(const lang of ['de','en']){
      for(const width of [320,390,1440])await dailyOverview(lang,width);
      if(!args['--page'])await compactOverview(lang);
    }
    assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
    await page.setViewportSize({width:390,height:844});
    await chooseLanguage('de');
    if(args['--page']){
      await capture('uebersicht');
      await page.click('#nav-manage');
      await capture('geraete');
      return;
    }
    await chooseLanguage('en');
    assert.equal(await page.locator('[data-ui] :is(input,select,button,textarea)').count(),0);
    assert.deepEqual(await layout(),originalLayout);
    assert.equal(await page.locator('#metricsHeading').innerText(),'Live readings');
    assert(await page.locator('#overviewResources').isHidden());
    await page.click('#overviewDetails > summary');
    assert.equal(await page.locator('#resourceHeading').innerText(),'Available memory');
    await page.click('#overviewDetails > summary');
    const temp=page.locator('#signals article').first();
    assert.match(await temp.innerText(),/Temperature[\s\S]*23\.4/);
    assert.match(await temp.innerText(),/About 5 min/);
    assert.equal(await temp.getByRole('link',{name:'History: Temperature'}).count(),1);
    assert.match(await page.locator('#virtualClimateValues').textContent(),/Air VPD.*Dew point.*Absolute humidity.*Estimated wet-bulb/);
    assert.equal(await page.locator('#signals canvas').count(),4);
    await page.click('#nav-manage');
    assert.equal(await page.locator('#bulkEquipment').innerText(),'Edit all ports');
    const diagram=page.locator('#portMap');
    await diagram.locator('summary').click();
    assert.equal(await diagram.locator('h3').innerText(),'Port diagram');
    assert.equal(await diagram.locator('[data-connector="sensors"]').first().getAttribute('aria-label'),'Sensors on eight I²C ports');
    await diagram.locator('[data-connector="water"]').click();
    assert.match(await page.locator('#mapInfo').innerText(),/Water safety contact.*not implemented/);
    await page.click('#nav-sensors');
    assert.equal(await page.locator('#sensorCard h3').innerText(),'Connected sensors');
    const physical=page.locator('#sensorList article').filter({hasText:'SHT4x'}).first();
    assert.match(await physical.innerText(),/I²C port 3 · 0x44/);
    assert.match(await physical.innerText(),/23\.4 °C/);
    assert(await physical.locator('.sensor-age').first().isHidden());
    assert.equal(await physical.getByRole('link',{name:'History: Temperature'}).count(),1);
    const sensorSettings=physical.locator('.sensor-settings-toggle');
    assert.equal(await sensorSettings.getAttribute('aria-expanded'),'false');
    assert(await physical.locator('[data-setup-source]').isHidden());
    assert.equal(await physical.getByRole('button',{name:'Add to dashboard: Temperature'}).count(),0);
    await sensorSettings.click();
    assert.equal(await sensorSettings.getAttribute('aria-expanded'),'true');
    assert.match(await physical.innerText(),/23\.4 °C · 1\.2 s ago/);
    assert.equal(await physical.getByRole('button',{name:'Add to dashboard: Temperature'}).count(),1);

    // A stale tab must never overwrite a newer layout from this same origin.
    const other=await context.newPage();
    await other.route('**/*',route=>route.fulfill({contentType:'text/html',body:'<title>Second tab</title>'}));
    await other.goto('http://grova.test/');
    await page.bringToFront();
    const storageKey=await page.evaluate(()=>dashboardCardsStorageKey(state.cube_id));
    const saveOther=value=>other.evaluate(([key,value])=>{
      if(value===null)localStorage.removeItem(key);
      else localStorage.setItem(key,JSON.stringify(value));
    },[storageKey,value]);
    const persisted=()=>other.evaluate(key=>JSON.parse(localStorage.getItem(key)),storageKey);
    const newer={...originalLayout,wide:['light.lux']};
    await saveOther(newer);
    const add=physical.getByRole('button',{name:'Add to dashboard: Temperature'});
    await add.click();
    assert.match(await page.innerText('#message'),/another tab/);
    assert.deepEqual(await persisted(),newer);
    assert.deepEqual(await layout(),newer);
    await add.click();
    const pinned={...newer,sourceCards:[status.signals[0].source+'|climate.temperature_c']};
    assert.deepEqual(await persisted(),pinned);
    await refreshFixture();
    assert.equal(await sensorSettings.getAttribute('aria-expanded'),'true');
    await physical.locator('[data-setup-source]').click();
    await saveOther(originalLayout);
    await page.click('#assistantPinAll');
    assert.match(await page.innerText('#assistantFeedback'),/another tab/);
    assert.deepEqual(await persisted(),originalLayout);
    assert.deepEqual(await layout(),originalLayout);
    await page.click('#assistantClose');
    await page.click('#nav-overview');await page.click('#editLayout');
    await saveOther(pinned);
    await page.getByRole('button',{name:'Move down: Temperature',exact:true}).click();
    assert.match(await page.innerText('#dashboardLayoutStatus'),/another tab/);
    assert.deepEqual(await persisted(),pinned);
    assert.deepEqual(await layout(),pinned);
    await saveOther(null);
    await page.click('#resetDashboardCards');
    assert.equal(await persisted(),null);
    assert.deepEqual(await layout(),originalLayout);
    await page.locator('#dashboardSettings .heading button').click();
    await other.close();
    assert.match(await page.locator('#namedClimateStatus').textContent(),/of 8 saved/);
    await page.click('#nav-history');
    assert.equal(await page.locator('#historyRecipe > summary').textContent(),'Custom measurement');
    await page.click('#nav-settings');
    assert.match(await page.locator('#clock').innerText(),/Hardware clock/);
    assert.equal(await page.locator('#backupPreview').textContent(),'No backup selected yet.');
    assert.equal(await page.locator('#applicationProfileStatus').textContent(),'No profile selected yet.');
    assert.match(await page.locator('#view-settings').innerText(),/Outputs stay locked.*Unsaved drafts will be replaced/);
    await chooseLanguage('de');
    assert.match(await page.locator('#mapInfo').textContent(),/Wasser-Schutzkontakt.*noch nicht implementiert/);
    assert.equal(await page.locator('#backupPreview').textContent(),'Noch keine Sicherung ausgewählt.');
    await chooseLanguage('en');
    assert.deepEqual(await layout(),originalLayout);
    await page.getByRole('button',{name:'Edit view',exact:true}).click();
    const editor=page.locator('#dashboardSettings');
    assert.equal(await editor.getAttribute('lang'),'en');
    assert.equal(await editor.getByRole('checkbox',{name:'Mini charts'}).count(),1);
    assert.equal(await editor.getByRole('checkbox',{name:'Profile preview'}).count(),1);
    assert.equal(await editor.getByRole('checkbox',{name:'Zones'}).count(),1);
    const search=editor.getByLabel('Find reading cards');
    await search.fill('unknown');
    assert.equal(await page.locator('#dashboardCardSearchEmpty').innerText(),'No matching reading cards.');
    await search.fill('temperature');
    const move=editor.getByRole('button',{name:'Move down: Temperature',exact:true});
    const wide=editor.getByRole('checkbox',{name:'Wide: Temperature',exact:true});
    await wide.check();
    // Swapping two search hits leaves the nonmatching humidity, CO₂ and light slots intact.
    const up=editor.getByRole('button',{name:'Move up: Temperature',exact:true});
    const cardRows=editor.locator('#dashboardCardChoices input:not([data-width])');
    const rowValues=()=>cardRows.evaluateAll(items=>items.map(item=>item.value));
    const beforeMove=await rowValues(),swapped=[...beforeMove];
    const slot=swapped.indexOf(status.signals[0].source+'|climate.temperature_c');
    assert(slot>1);
    [swapped[0],swapped[slot]]=[swapped[slot],swapped[0]];
    assert(await up.isDisabled());
    await move.press('Enter');
    assert.deepEqual(await rowValues(),swapped);
    assert.deepEqual((await layout()).order,swapped);
    assert(await move.isDisabled());
    assert(await cardRows.nth(slot).evaluate(input=>document.activeElement===input));
    await up.press('Space');
    assert.deepEqual(await rowValues(),beforeMove);
    assert(await cardRows.first().evaluate(input=>document.activeElement===input));
    await search.fill('');
    await move.click();
    const picker=editor.getByLabel('Reading source: Temperature',{exact:true});
    await picker.selectOption('SHT4x@ch3/0x44');
    assert.equal(await picker.locator('option').first().innerText(),'Automatic');
    await editor.getByRole('button',{name:'Save in this browser',exact:true}).click();
    const custom=await layout();
    assert(custom.wide.includes('climate.temperature_c'));
    assert.equal(custom.order[1],'climate.temperature_c');
    assert.deepEqual(custom.sources,[['climate.temperature_c','SHT4x@ch3/0x44']]);
    assert.match(await page.locator('#dashboardLayoutStatus').innerText(),/saved in this browser/);
    await editor.getByRole('button',{name:'Done'}).click();
    await chooseLanguage('de');
    assert.deepEqual(await layout(),custom);
    assert.match(await page.locator('#signals article').nth(1).locator('.metric').innerText(),/23,4/);
    await page.click('#editLayout');
    assert.match(await page.locator('#dashboardLayoutStatus').innerText(),/in diesem Browser gespeichert/);
    await page.locator('#dashboardCardSearch').fill('');
    await page.click('#resetDashboardCards');
    await editor.getByRole('button',{name:'Fertig'}).click();
    assert.deepEqual(await layout(),originalLayout);
    status.rest_mode.enabled=false;
    status.schedule_run_enabled=true;
    for(const device of status.equipment)device.reason='MANUAL';
    await refreshFixture();
    assert.equal(await page.locator('#rest').innerText(),'Alles pausieren');
    const devicesBox=await page.locator('#deviceState').boundingBox();
    const mobileNav=await page.locator('nav').boundingBox();
    assert(devicesBox.y+devicesBox.height<=mobileNav.y);
    await capture('uebersicht');
    status.rest_mode.enabled=true;status.schedule_run_enabled=false;
    for(const device of status.equipment)device.reason='REST';
    await refreshFixture();
    await page.click('#nav-manage');
    const card=page.locator('#deviceLinks button').first();
    assert.match(await card.innerText(),/Pumpe[\s\S]*Aus[\s\S]*Controller pausiert/);
    await card.click();await page.locator('#wizardHeader').waitFor();await page.click('#wizardCancel');
    await page.click('#nav-overview');
    const fits=()=>page.evaluate(()=>{
      const nav=document.querySelector('nav').getBoundingClientRect();
      return [...document.querySelectorAll('#lockState,#signals article,#nextAction,#deviceState')].every(node=>{
        const box=node.getBoundingClientRect();return box.top>=0&&box.bottom<=nav.top&&box.height>0;
      });
    });
    assert.equal(await page.locator('#signals article').count(),4);assert(await fits());
    await page.click('#rest');await page.locator('#resumeDialog').waitFor();
    await page.getByRole('button',{name:'Abbrechen',exact:true}).click();
    for(const width of [320,820,1440]){
      await page.setViewportSize({width,height:width===820?1180:width===320?844:900});
      await refreshFixture();
      const columns=width===1440?4:2;
      for(const selector of ['#signals','#virtualClimateValues']){
        const tracks=await page.locator(selector).evaluate(grid=>getComputedStyle(grid).gridTemplateColumns.split(' ').length);
        assert.equal(tracks,columns,selector+' at '+width);
      }
      for(const view of ['manage','sensors','history','settings','overview']){
        await page.click('#nav-'+view);
        assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),view+' at '+width);
      }
    }
    await page.locator('#nav-overview').evaluate(node=>node.blur());
    await capture('desktop');
    const rows=page.locator('.device-row'),original=await rows.nth(1).boundingBox();
    await rows.first().locator(':scope > summary').click();
    assert.equal((await rows.nth(1).boundingBox()).height,original.height);
    assert(await rows.first().locator('input').isVisible());
    await page.click('#climateInputSettings summary');
    assert(await page.locator('#climateTemperatureSource').isVisible());
    await page.click('#editLayout');
    const climateWidget=page.getByRole('checkbox',{name:'Berechnetes Raumklima',exact:true});
    const scheduleWidget=page.getByRole('checkbox',{name:'Nächste Aktion',exact:true});
    const memoryWidget=page.getByRole('checkbox',{name:'Speicherreserven',exact:true});
    const widget=name=>page.getByRole('checkbox',{name,exact:true});
    const trends=widget('Mini-Verläufe'),metrics=widget('Live-Messwerte');
    const alert=widget('Letzte Warnung im Protokoll');
    const originalLog=status.event_log;
    status.event_log={count:3,events:[
      {sequence:8,type:'BOOT',severity:'info'},
      {sequence:7,type:'SENSOR',severity:'warning',name:'Nord'},
      {sequence:6,type:'SENSOR',severity:'warning',name:'Süd'}]};
    status.warning='SETTINGS';
    await refreshFixture();
    assert.match(await page.locator('#overviewAlert').textContent(),/^#7 .*Nord/);
    await alert.uncheck();
    assert(await page.locator('#overviewAlert').isHidden());
    assert(await page.locator('#warningPanel').isVisible());
    await trends.uncheck();
    assert.equal(await page.locator('#signals canvas').count(),0);
    assert(await page.locator('#trendPeriod').isHidden());
    assert.equal(await page.locator('#signals article').count(),4);
    await metrics.uncheck();
    await refreshFixture();
    assert(await page.locator('#signals').isHidden());
    assert(await page.locator('#operationState').isVisible());
    await metrics.check();
    await trends.check();
    await alert.check();
    assert.equal(await page.locator('#signals canvas').count(),4);
    assert(await page.locator('#overviewAlert').isHidden());
    await page.locator('#overviewDetails').evaluate(details=>details.open=true);
    assert(await page.locator('#overviewAlert').isVisible());
    status.warning='OK';status.event_log={count:0,events:[]};
    status.free_heap=2048;status.free_psram=0;
    await refreshFixture();
    const resources=page.locator('#overviewResources');
    assert.match(await resources.textContent(),/Freier interner Heap2 KiBFreier PSRAM0 KiB/);
    delete status.free_heap;delete status.free_psram;
    await refreshFixture();
    assert.match(await resources.textContent(),/Keine Speichermessung/);
    await memoryWidget.uncheck();
    await climateWidget.uncheck();
    await scheduleWidget.uncheck();
    await refreshFixture();
    assert(await page.locator('#virtualClimate').isHidden());
    assert(await resources.isHidden());
    assert(await page.locator('#nextAction').isHidden());
    assert(await page.locator('#operationState').isVisible());
    await page.evaluate(()=>{
      const saved=JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id)));
      if(!saved.hidden.includes('widget.climate')||!saved.hidden.includes('widget.schedule'))throw Error('Missing widget IDs');
      saved.hidden.push('widget.unknown');
      applyDashboardCards(saved);
      renderSensors(state);
    });
    assert.equal(await page.locator('#dashboardWidgetChoices input').count(),8);
    assert(await page.locator('#overviewAlert').isHidden());
    assert(await page.locator('#overviewProfile').isHidden());
    assert(await page.locator('#overviewZones').isHidden());
    status.event_log=originalLog;
    assert.equal(await climateWidget.isChecked(),false);
    await climateWidget.check();
    await scheduleWidget.check();
    await page.getByRole('button',{name:'In diesem Browser speichern'}).click();
    assert.match(await page.locator('#dashboardLayoutStatus').innerText(),/in diesem Browser gespeichert/);
    await page.getByRole('button',{name:'Fertig',exact:true}).click();
    status.schedule_resume_pending=true;
    await refreshFixture();
    assert.match(await page.locator('#lockState').innerText(),/Wiederanlauf ausstehend/);
    status.schedule_resume_pending=false;
    status.rest_mode.enabled=false;
    status.schedule_run_enabled=false;
    await refreshFixture();
    assert.match(await page.locator('#lockState').innerText(),/Manuell freigegeben · Zeitpläne pausiert/);
    assert.match(await page.locator('#nextAction').innerText(),/Zeitpläne pausiert/);
    status.time_synced=true;
    status.schedule_run_enabled=true;status.equipment[1].mode='automatic';
    status.equipment[1].reason='MANUAL';status.equipment[1].automation_status={reason:'TARGET_CONTROL',execution_block:'NONE'};status.equipment[1].applied_percent=45;
    await refreshFixture();assert.match(await page.locator('#lockState').innerText(),/Automatik freigegeben/);
    assert.match(await page.locator('#nextAction').innerText(),/Keine geplante Aktion/);
    await page.click('#nav-manage');
    assert.match(await page.locator('#deviceLinks').innerText(),/45 % Ansteuerung[\s\S]*Zielregelung · Entscheidende Regel unbekannt/);
    await chooseLanguage('en');await page.click('#nav-manage');
    assert.match(await page.locator('#deviceLinks').innerText(),/45% command[\s\S]*Target control · Deciding rule unknown/);
    await chooseLanguage('de');
    await page.click('#nav-manage');
    offline=true;await refreshFixture();assert.match(await card.innerText(),/Unbekannt/);
    assert.equal(await page.locator('#rest').isDisabled(),true);
    offline=false;status.equipment=[];status.signals[0].quality='STALE';status.signals[0].valid=false;
    status.signals[1].quality='MISSING';status.signals[1].value=null;status.signals[1].valid=false;
    await refreshFixture();assert.match(await page.locator('#deviceLinks').innerText(),/Noch keine Geräte/);
    await page.click('#nav-overview');
    const cards=page.locator('#signals article');
    assert.match(await cards.nth(0).innerText(),/Messwert veraltet/);
    assert.match(await cards.nth(1).innerText(),/Kein aktueller Messwert/);
    for(const index of [0,1])assert.equal(await cards.nth(index).locator('.metric').innerText(),'—');
    await chooseLanguage('en');
    assert.match(await cards.nth(0).innerText(),/Reading stale/);
    assert.match(await cards.nth(1).innerText(),/No current reading/);
    assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
    console.log(engine+' core layout passed: compact portrait and landscape, desktop, status, history, empty, stale, offline, read-only navigation and details.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
