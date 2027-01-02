// Use the shipped dashboard with local responses. No request leaves the fixture.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const refresh = require('./refresh_fixture.cjs');
const args = {};
for(let i=2;i<process.argv.length;i+=2) args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const root='http://grova.test/';
const sensor='SHT4x@ch2/0x44';
const key=sensor+'|climate.temperature_c';
async function exercise(browser,width,lang,before=false){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const de=lang==='de',writes=[],errors=[];
 const html = require('./dashboard_source.cjs').loadDashboard(before ? args['--before'] : undefined);
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 const loc=selector=>page.locator(selector);
 const click=selector=>loc(selector).click();
 // A background response may legitimately restore fresh values between
 // browser calls. Expire the sample and inspect the rendered state together.
 const assertHiddenAfterExpiry=async target=>{
  const hidden=await target.evaluate(element=>{
   setupReceivedAt=performance.now()-10000;
   updateOnboarding();
   return element.hidden&&!element.checkVisibility({checkVisibilityCSS:true});
  });
  assert(hidden,'Expired status must hide '+target);
 };
 const idle=()=>page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy&&!equipmentSaving&&!pendingEquipment);
 const fits=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),lang+' '+width+' overflow');
 const snap=async name=>{
  if(args['--screenshots']&&width===390)
   await page.screenshot({path:path.join(args['--screenshots'],(before?'before':'after')+'-'+name+'-'+lang+'.png')});
 };
 const samples=[0,30000,60000].map(uptime_ms=>({uptime_ms,epoch_s:null}));
 const history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples,
  series:[{kind:'sensor',source:sensor,signal:'climate.temperature_c',unit:'C',values:[22,22.5,23]},
          {kind:'output',source:'OUT5_1',signal:'actuation.percent',unit:'%',values:[0,0,0]}]};
 let offline=false,previewCalls=0,role;
 let holdReadback=false,mismatch=false,releaseReadback;
 const waitReadback=new Promise(resolve=>{releaseReadback=resolve;});

 await page.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url());
  if(url.origin!==new URL(root).origin)return route.abort();
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   const write=req.postDataJSON()||url.pathname;
   writes.push(write);
   if(write.cmd!=='configure_equipment'||write.start_plans!==false||!d.rest_mode.enabled||
      write.expected_revision!==d.equipment_revision)return route.abort();
   if(!mismatch){
    d.equipment=write.equipment.map(e=>({...e,requested_percent:0,applied_percent:0,reason:'REST'}));
    d.fan_ports=write.fan_ports;
    for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
    d.output_roles_assigned=true;
   }
   d.equipment_revision++;
   return route.fulfill({json:{ok:true}});
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(offline)return route.abort('connectionfailed');
  if(url.pathname==='/api/v1/status'&&holdReadback&&writes.length)await waitReadback;
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/automation/preview'&&url.search==='?slot=5'){
   previewCalls++;
   // The firmware simulates demand without evaluating interlocks.
   const {execution_block,...automation_status}=d.fan_ports[0].automation_status;
   return route.fulfill({json:{simulation:true,slot:5,equipment_revision:d.equipment_revision,automation_status}});
  }
  if(url.pathname==='/api/v1/history')return route.fulfill({json:history});
  return route.fulfill({status:404,json:{}});
 });
 await page.addInitScript(lang=>localStorage.setItem('grova.uiLanguage',lang),lang);
 await page.goto(root);await idle();
 if(!before){
  assert(await loc('#setupStart').isVisible());
  assert(await loc('#rest').isHidden());
  assert(await loc('#setupNoSensors').isVisible());
  assert.match(await loc('#setupNoSensors').innerText(),de?/ausgeschaltetem Core/:/Core powered off/);
  assert.match(await loc('#climateQuality').innerText(),de?/automatisch/:/automatically/);
  assert(await loc('#climateHelp').isHidden());
  await fits();
 }
 const signals=[['climate.temperature_c','C',23],['climate.humidity_pct','%',56]].map(([id,unit,value])=>
  ({id,unit,value,source:sensor,age_ms:800,valid:true,quality:'OK'}));
 d.signals=signals;
 d.devices=[{source:sensor,type:'SHT4x',channel:2,address:68,ready:true,valid:true,signals}];
 await refresh(page);await idle();await snap('overview');
 if(!before)assert(await loc('#sensorChange').isHidden(),'Setup already shows the first sensor');
 if(before&&!html.includes('id="setupStart"')){
  await click('#nav-manage');await click('#manageActions [data-add-device]');await snap('add');
  await page.close();return;
 }
 // A different sensor can still supply the dashboard alias.
 const initialClimate=d.virtual_climate;
 const bound={...d.devices[0],signals:structuredClone(signals)};
 const other={...bound,channel:1,source:'SHT4x@ch1/0x44',signals};
 d.devices=[other,bound];d.signals=signals.map(r=>({...r,source:other.source}));
 d.virtual_climate={input_mode:'fixed',temperature_source:other.source,humidity_source:sensor,quality:'MISSING',dew_point_c:null};
 Object.assign(bound.signals[1],{value:null,quality:'MISSING',valid:false});
 await refresh(page);
 const climate=loc('#climateQuality'),help=loc('#climateHelp');
 const center=selector=>loc(selector).evaluate(n=>n.scrollIntoView({block:'center'}));
 await center('#virtualClimate');await snap('dew');
 if(!before){
  assert.match(await climate.innerText(),de?/Keine aktuelle Luftfeuchtigkeit.*Port 2.*kein Taupunkt/:/No current humidity.*port 2.*Dew point/);
  await fits();
  await help.focus();await page.keyboard.press('Enter');
  const focused=()=>page.evaluate(()=>document.activeElement.dataset.sensorSource);
  assert.equal(await focused(),sensor);await refresh(page);assert.equal(await focused(),sensor);
  await click('#nav-overview');
  Object.assign(bound.signals[1],{quality:'STALE',value:33});
  d.virtual_climate.quality='STALE';await refresh(page);
  assert.match(await climate.innerText(),de?/Luftfeuchtigkeit.*veraltet/:/Humidity.*stale/);
  await click('#nav-sensors');
  assert.doesNotMatch(await loc('#sensorList').textContent(),/33 %/);
  await click('#nav-overview');
  d.devices=[other];d.virtual_climate.quality='MISSING';await refresh(page);
  await help.click();assert.equal(await focused(),sensor);await click('#nav-overview');
  d.devices.push(bound);bound.signals[1]={...signals[1]};await refresh(page);
  assert.match(await climate.innerText(),de?/Grund unbekannt/:/Cause unknown/);
  assert.doesNotMatch(await climate.innerText(),/Port 2/i);
  d.virtual_climate={input_mode:'auto',quality:'MISSING'};await refresh(page);
  assert.match(await climate.innerText(),de?/Keine Quelle/:/No source/);
  d.virtual_climate={quality:'OK',source:sensor,dew_point_c:12.5};await refresh(page);
  assert.match(await loc('#virtualClimateValues').innerText(),/12[.,]5/);
  offline=true;await refresh(page);
  assert.match(await climate.innerText(),/Core offline/);
  assert(await help.isHidden());assert(await loc('#virtualClimateValues').isHidden());
  await page.evaluate(()=>window.dispatchEvent(new Event('online')));
  assert(await loc('#virtualClimateValues').isHidden());
  // A fresh reply from a local access point is stronger evidence than
  // the browser's network hint.
  await page.evaluate(()=>Object.defineProperty(navigator,'onLine',{value:false,configurable:true}));
  offline=false;await refresh(page);assert(await loc('#virtualClimateValues').isVisible());
  assert.equal(await climate.textContent(),'');
  await page.evaluate(()=>delete navigator.onLine);
  await assertHiddenAfterExpiry(loc('#virtualClimateValues'));
 }
 d.devices=[bound];d.signals=signals;bound.signals=signals;d.virtual_climate=initialClimate;await refresh(page);
 await click('#nav-overview');
 async function exerciseFan(){
  const original=structuredClone(d);
  d.rest_mode.enabled=false;d.schedule_run_enabled=true;d.equipment_revision++;d.output_roles_assigned=true;
  d.virtual_climate={input_mode:'auto',source:sensor,quality:'OK',dew_point_c:19,air_vpd_kpa:.65,
   absolute_humidity_g_m3:16,wet_bulb_estimated_c:20};
  d.signals[1].value=78;
  const rules=[{source:sensor,signal:'climate.humidity_pct',direction:'lower',target:65,band:20,
    hysteresis:1,maximum:75,above_percent:60},{source:sensor,signal:'climate.temperature_c',direction:'lower',
    target:22,band:5,hysteresis:.5}];
  const readings=rules.map(({source,signal},i)=>({source,signal,input_state:'OK',unit:i?'C':'%',valid:true,
   value:i?23:78,age_ms:800,normal_demand_percent:i?20:65,requested_percent:i?20:60,
   observed_limit:i?'NONE':'ABOVE_MAXIMUM',active_limit:i?'NONE':'ABOVE_MAXIMUM',
   decision:i?'LOWER_PRIORITY':'SELECTED',selected:!i}));
  const status={reason:'ABOVE_MAXIMUM',winning_rule:0,demand_percent:60,execution_block:'NONE',
   evaluated_age_ms:100,warning_mask:2,rules:readings};
  const fan=d.fan_ports[0];
  Object.assign(fan,{enabled:true,mode:'automatic',name:de?'Abluft':'Extractor',fan_role:'exhaust',
    automation_ready:true,automation:{rules,demand_policy:'highest',fallback_percent:30},automation_status:status});
  Object.assign(d.fan1,{enabled:true,current_pct:45,target_pct:60,rpm:980,mode:'AUTO',
    commanded_usage_since_boot:{on_ms:302000,starts:1}});
  await page.reload();await idle();
  const reason=loc('#fanReason1'),card=loc('#fanCard1'),row='#fanCard1 .device-row > summary';
  const level=loc('#fan1'),diagnosis=loc('#diagnosis_FAN1'),preview=loc('#fanCard1 .rule-preview');
  await center(row);await snap('fan');await fits();
  if(before){
   await click(row);
   if(await loc('#fanCard1 .saved-rules').count()){
    await click('#fanCard1 .saved-rules summary');await center('#fanCard1 .saved-rules');
   }else await center('#fanCard1 .notice');
   await snap('rules');
  }else{
   assert.match(await reason.innerText(),de?/Regel 1.*Luftfeuchtigkeit 78 %.*fordert 60 % an/:/Rule 1.*humidity 78 %.*requests 60 %/i);
   assert.match(await level.innerText(),de?/45 % Ansteuerung.*980 U\/min/:/45% command.*980 rpm/);
   await click(row);
   await click('#fanCard1 .saved-rules summary');
   const summary=loc('#fanCard1 .rule-summary');
   const first=summary.locator('p').first();
   assert.match(await first.locator('span').innerText(),de?/^Über 75 % Luftfeuchtigkeit fordert diese Regel 60 % an\./:
    /^Above 75 % relative humidity, this rule requests 60 %\./);
   assert.match(await first.locator('small').innerText(),de?/Ziel 65 %.*Regelbereich.*20 %.*Hysterese 1 %/:
    /Target 65 %.*Control band.*20 %.*Hysteresis 1 %/);
   assert.match(await summary.innerText(),/22 °C/);
   const examples=await page.evaluate(()=>{
    const base={source:state.signals[0].source,signal:'climate.temperature_c',
     direction:'raise',target:21.5,band:3,hysteresis:.5,delay_s:30};
    const describe=(extra,profile={connection:'pwm'})=>ruleDescription({...base,...extra},{},profile,0);
    return [
     describe({minimum:18,maximum:29,above_percent:0}),
     describe({minimum:18,below_percent:100},{timed:true}),
     describe({maximum:25,above_percent:0},{connection:'dc_switch'}),
     describe({curve:[{input:12,percent:25},{input:30,percent:0}]},{connection:'0_10v'})
    ];
   });
   const [limits,pulse,relay,curve]=examples;
   assert.match(limits.statement,de?/^Bei Temperatur unter 18 °C warnt.*\nBei Temperatur über 29 °C fordert diese Regel 0 % an/:
    /^When temperature is below 18 °C, this rule issues a warning.*\nWhen temperature is above 29 °C, this rule requests 0 %/);
   assert.match(limits.statement,de?/Unterhalb des Ziels/:/below target/);
   assert.match(limits.parameters,/21[,.]5 °C.*3 °C.*0[,.]5 °C.*30 s/);
   assert.match(pulse.statement,de?/einen begrenzten Impuls/:/a limited pulse/);
   assert.match(relay.statement,de?/Aus/:/Off/);
   assert.doesNotMatch(relay.statement+pulse.statement,/100 %/);
   assert.match(curve.statement,de?/Kennlinie/:/curve/);
   assert.doesNotMatch(curve.statement,/Ziel|target/);
   assert.match(curve.parameters,/12 °C → 25 %.*30 °C → 0 %/);
   await fits();await center('#fanCard1 .saved-rules');await snap('rules');
   await click('#fanCard1 .saved-rules summary');
   const simulate=card.getByRole('button',{name:de?'Gespeicherte Regeln simulieren':'Simulate saved rules'});
   await simulate.click();
   await page.waitForFunction(()=>document.querySelector('.rule-preview').textContent.includes('78 %'));
   assert.match(await preview.innerText(),de?/Simulation.*78 %.*60 % anfordern/:/Simulation.*request 60 %.*78 %/);
   assert.equal(previewCalls,1);
   await click('#diagnosis_FAN1 summary');
   assert.match(await diagnosis.locator('h4').first().innerText(),de?/Priorität 1.*maßgeblich/:/Priority 1.*deciding rule/);
   // A different rule wins at the same requested AND applied percentages.
   Object.assign(status,{winning_rule:1,reason:'TARGET_CONTROL',warning_mask:0});
   Object.assign(readings[0],{selected:false,observed_limit:'NONE',active_limit:'NONE',value:65,
    normal_demand_percent:0,requested_percent:0,decision:'INACTIVE'});
   Object.assign(readings[1],{selected:true,value:25,normal_demand_percent:60,requested_percent:60,decision:'SELECTED'});
   d.signals[1].value=65;d.signals[0].value=25;
   await refresh(page);
   assert.match(await reason.innerText(),de?/Regel 2.*25 °C.*60 %.*zuvor Regel 1/:/Rule 2.*25 °C.*60 %.*previously rule 1/);
   assert.match(await level.innerText(),/45 ?%.*980/);
   assert.match(await diagnosis.locator('h4').first().innerText(),de?/Priorität 2.*maßgeblich/:/Priority 2.*deciding rule/);
   await fits();
   fan.override_remaining_s=60;status.execution_block='MANUAL_OVERRIDE';await refresh(page);
   assert.match(await reason.innerText(),de?/Manuell übersteuert/:/Manual override/);
   assert.doesNotMatch(await diagnosis.innerText(),/maßgeblich|deciding rule/);
   d.rest_mode.enabled=true;d.schedule_run_enabled=false;d.fan1.current_pct=0;
   status.execution_block='REST';await refresh(page);
   assert.match(await reason.innerText(),de?/pausiert/:/paused/);
   await click('#rest');assert.match(await loc('#resumeDevices').innerText(),/75 %.*60 %/);
   await fits();await click('#resumeDialog [value="cancel"]');
   fan.override_remaining_s=0;d.rest_mode.enabled=false;d.schedule_run_enabled=true;
   Object.assign(status,{reason:'SENSOR_MISSING',execution_block:'NONE',winning_rule:1,demand_percent:30});
   Object.assign(readings[1],{valid:false,input_state:'MISSING',value:null,requested_percent:null,selected:false});
   await refresh(page);
   assert.match(await reason.innerText(),de?/Messwert fehlt/:/Reading missing/);
   assert.doesNotMatch(await reason.innerText(),/60|Regel 2|Rule 2/);
   await simulate.click();
   await page.waitForFunction(()=>/Keine Vorschau|No preview/.test(document.querySelector('.rule-preview').textContent));
   assert.equal(previewCalls,2);
   await click('#warningDetails > summary');await click('#warningList [data-source]');
   assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),sensor);
   await click('#nav-overview');
   offline=true;await refresh(page);
   assert.match(await reason.innerText(),de?/Verbindung unterbrochen/:/Connection lost/);
   assert.doesNotMatch(await diagnosis.innerText(),/60 %|25 °C/);
   offline=false;await refresh(page);
   assert.deepEqual(writes,[]);await fits();
  }
  Object.assign(d,original);
 }
 const intro=loc('#setupIntro');
 assert.match(await intro.innerText(),de?/1 Sensor erkannt/:/1 sensor detected/);
 assert.match(await intro.innerText(),de?/Temperatur/:/Temperature/);
 assert.equal(await loc('#setupStart').innerText(),de?'Core einrichten':'Set up Core');
 await click('#setupSensors');
 assert.match(await loc('#sensorList').innerText(),de?/SHT4x.*Temperatur.*Luftfeuchtigkeit/s:/SHT4x.*Temperature.*Relative humidity/s);
 await click('#nav-overview');
 await click('#setupStart');assert(await loc('#onboardingDevice').isVisible());
 await click('#onboardingOverview');assert.equal(page.url(),root);
 await page.evaluate(()=>window.dispatchEvent(new Event('offline')));
 assert(await intro.isHidden());
 await page.evaluate(()=>window.dispatchEvent(new Event('online')));
 assert(await intro.isHidden());
 await refresh(page);
 assert(await intro.isVisible());
 offline=true;await refresh(page);
 assert(await intro.isHidden());
 offline=false;await refresh(page);await idle();
 for(const [field,value] of [['equipment_revision',1],['equipment_revision',undefined],['output_roles_assigned',true],
  ['equipment_settings_ok',false],['settings_ok',false],['schedule_resume_pending',true]]){
  const prev=d[field];d[field]=value;await refresh(page);
  assert(await intro.isHidden(),field);d[field]=prev;
 }
 signals[0].quality='STALE';await refresh(page);assert(await intro.isHidden());
 signals[0].quality='OK';
 for(const s of signals)s.valid=false;
 await refresh(page);assert(await intro.isHidden());
 for(const s of signals)s.valid=true;
 await refresh(page);
 await assertHiddenAfterExpiry(intro);await refresh(page);
 d.fan_ports[0].enabled=true;await refresh(page);assert(await intro.isHidden());
 d.fan_ports[0].enabled=false;await refresh(page);
 await click('#monitorOnly');await page.reload();await idle();
 assert(await intro.isHidden());assert(await loc('#emptyEquipment').isHidden());
 assert(await loc('#signals').isVisible());await fits();await snap('monitor');
 if(!before){
  // The new probe measures the same quantities. The existing aliases stay on port 2.
  const notice=loc('#sensorChange'),layout=()=>page.evaluate(()=>dashboardCardLayout());
  const count=()=>loc('#nav-sensors').getAttribute('data-count');
  const initialLayout=await layout(),boot=d.boot_session_id;
  assert(await notice.isHidden(),'An initial inventory is not a new connection');
  assert.equal(await count(),'1');
  const second={...other,source:'',ready:false,valid:false,
   signals:signals.map(({id,unit})=>({id,unit,value:null,valid:false,quality:'MISSING'}))};
  d.devices.push(second);await refresh(page);
  assert(await notice.isHidden(),'An address alone does not identify a sensor');
  assert.equal(await count(),'1');
  await click('#nav-sensors');
  const probing=loc('#sensorList article').last();
  assert.match(await probing.textContent(),de?/Anschluss wird geprüft/:/Checking connection/);
  assert.doesNotMatch(await probing.textContent(),/SHT4x|Temperatur/);
  assert.match(await loc('#addNamedClimate').textContent(),de?/Virtuellen Sensor/:/virtual sensor/);
  await click('#nav-overview');
  Object.assign(second,{source:other.source,ready:true});await refresh(page);
  assert(await notice.isVisible());
  const waiting=await notice.innerText();
  assert.match(waiting,de?/Sensor erkannt/:/Sensor detected/);
  assert.match(waiting,de?/I²C-Port 1/:/I²C port 1/);
  assert.match(waiting,de?/Temperatur.*Luftfeuchtigkeit/s:/Temperature.*Relative humidity/s);
  assert.match(waiting,de?/Warte auf Messwert/:/Waiting for a reading/);
  await fits();
  second.valid=true;second.signals=signals.map(r=>({...r,source:second.source}));
  await refresh(page);
  const ready=de?/Messbereit/:/Ready/;
  assert.match(await notice.innerText(),ready);
  assert.equal(await count(),'2');
  assert.match(await loc('#signals article').first().innerText(),de?/I²C-Port 2/:/I²C port 2/);
  await click('#openSensorChange');
  assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),second.source);
  await click('#nav-overview');await refresh(page);assert(await notice.isHidden());
  d.devices.pop();await refresh(page);
  assert(await notice.isVisible());
  assert.match(await notice.innerText(),de?/Nicht mehr erkannt/:/No longer detected/);
  await click('#dismissSensorChange');await refresh(page);assert(await notice.isHidden());
  d.devices.push(second);await refresh(page);
  assert(await notice.isVisible());
  assert.match(await notice.innerText(),de?/Wieder erkannt/:/Detected again/);
  await assertHiddenAfterExpiry(notice);await refresh(page);
  // A serial replacement can be observed without seeing a disconnect between polls.
  second.binding_required=true;second.valid=false;await refresh(page);
  assert(await notice.isVisible());
  assert.match(await notice.innerText(),de?/Messwerte gesperrt/:/Readings blocked/);
  assert.doesNotMatch(await notice.innerText(),ready);
  offline=true;await refresh(page);assert(await notice.isHidden());
  assert.equal(await count(),null);
  offline=false;await refresh(page);
  assert.match(await notice.innerText(),de?/Messwerte gesperrt/:/Readings blocked/);
  d.devices.pop();d.boot_session_id='beefbeefbeefbeef';await refresh(page);
  assert(await notice.isHidden(),'A restart must reset the inventory');
  d.boot_session_id=boot;await refresh(page);
  d.devices.push(second,{...second,source:'SHT4x@ch7/0x44',channel:7});await refresh(page);
  assert.match(await notice.innerText(),de?/Änderungen an 2 Sensoren/:/Changes to 2 sensors/);
  await click('#openSensorChange');
  assert(await loc('#view-sensors').isVisible());
  d.devices=[bound];await refresh(page);await click('#nav-overview');
  await click('#dismissSensorChange');
  assert.deepEqual(await layout(),initialLayout);

  // A distance chip uses the same inventory, rule picker and history as other physical sensors.
  const source='VL53L0X@ch3/0x29',signal='distance.mm',unit='mm',distanceKey=source+'|'+signal;
  const reading={source,id:signal,unit,value:214,valid:true,quality:'OK',age_ms:300};
  const label=de?/Abstand/:/Distance/;
  d.devices.push({source,type:'VL53L0X',channel:3,address:41,ready:true,valid:true,signals:[reading]});
  d.signals=[...signals,reading];
  history.series.push({kind:'sensor',source,signal,unit,values:[208,211,214]});
  await refresh(page);await idle();await page.evaluate(()=>refreshHistory());
  assert.match(await notice.innerText(),label);
  assert.match(await loc('#signals').innerText(),/214 mm/);
  assert.match(await page.evaluate(k=>new Map(sensorOptions()).get(k),distanceKey),label);
  await click('#openSensorChange');
  const card=loc('#sensorList [data-sensor-source="'+source+'"]');
  assert.match(await card.innerText(),label);
  assert.match(await card.innerText(),/VL53L0X.*0x29.*214 mm/s);
  const device=d.devices.at(-1);
  device.valid=false;
  Object.assign(reading,{value:null,valid:false,quality:'MISSING'});
  for(const [issue,advice] of [['out_of_range',de?/Messbereichs.*30 bis 2\.000 mm/s:/Out of range.*30 to 2,000 mm/s],
   ['invalid_range',de?/Abstand nicht messbar.*freie Sicht/s:/No reliable distance.*clear view/s]]){
   device.reading_issue=issue;
   await refresh(page);
   assert.match(await card.innerText(),advice);
   assert.doesNotMatch(await card.innerText(),/214 mm|Warte auf Messwert|Waiting for a reading/);
  }
  device.valid=true;delete device.reading_issue;
  Object.assign(reading,{value:214,valid:true,quality:'OK'});
  await refresh(page);
  assert.match(await card.innerText(),/214 mm/);
  assert.doesNotMatch(await card.innerText(),/freie Sicht|clear view/);
  await click('#sensorExpert > summary');
  await click('#sensorRedundancy > summary');
  await loc('#redundancySignal').selectOption(signal);
  assert.equal(await loc('#redundancySources option').textContent(),source);
  await card.locator('[data-series]').click();
  assert.equal(await loc('#trendSeries').inputValue(),distanceKey);
  assert.match(await loc('#trendSeries option:checked').textContent(),label);
  d.devices.pop();d.signals=signals;history.series.pop();

  // An external sensor uses the existing MQTT form. A preview must never post a reading.
  const {mqtt,time_synced}=d;
  d.mqtt={...mqtt,inputs_ok:true,connected:false};d.time_synced=false;
  await refresh(page);await click('#nav-sensors');await fits();
  await click('#addMqttSensor');
  const status=loc('#mqttInputStatus'),id=loc('#mqttInputId'),example=loc('#mqttInputExample');
  assert(await id.isVisible());assert(await id.evaluate(n=>n===document.activeElement));
  assert.match(await status.innerText(),/MQTT[- ]broker/i);
  await click('#mqttInputBroker');
  assert(await loc('#mqttHost').evaluate(n=>n===document.activeElement));
  await id.fill('room/1');assert(await example.isHidden());
  await id.fill('room1');assert(await example.isVisible());
  assert.equal(await loc('#mqttInputSource').innerText(),'mqtt/room1');
  assert.equal(await loc('#mqttInputTopic').innerText(),'grova/v1/cubes/'+d.cube_id+'/input/room1');
  const select=loc('#mqttInputSignal');
  assert.equal(await select.locator('option').count(),7);
  for(const [quantity,expected] of [['climate.temperature_c','C'],['climate.humidity_pct','%'],
   ['climate.pressure_hpa','hPa'],['climate.co2_ppm','ppm'],['light.uv_index','index'],
   ['distance.mm','mm'],['light.lux','lx']]){
   await select.selectOption(quantity);
   const payload=JSON.parse(await loc('#mqttInputPayload').innerText());
   assert.equal(payload.unit,expected);assert.equal(payload.v,1);
   assert(Number.isInteger(payload.epoch_s)&&Number.isFinite(payload.value));
  }
  await fits();
  d.mqtt.connected=true;await refresh(page);assert.match(await status.innerText(),de?/Uhrzeit/:/clock/);
  d.time_synced=true;await refresh(page);assert.match(await status.innerText(),de?/MQTT verbunden/:/MQTT connected/);
  const external={source:'mqtt/room1',signal:'light.lux',unit:'lx'};
  history.series.push({...external,kind:'sensor',values:[1,3,0]});
  d.mqtt.inputs=[{...external,id:'room1',quality:'OK',value:0}];
  await click('#nav-overview');await idle();await page.evaluate(()=>refreshHistory());
  await click('#nav-sensors');await refresh(page);
  const feeds=loc('#mqttSensorList'),feedKey='mqtt/room1|light.lux';
  const pinned=loc('#signals article').filter({hasText:'mqtt/room1'});
  assert.match(await feeds.innerText(),/mqtt\/room1.*0 lx/s);
  assert.equal(await pinned.count(),0);
  await feeds.locator('[data-card-key]').click();
  assert.deepEqual(await layout(),{...initialLayout,sourceCards:[feedKey]});
  await fits();await feeds.getByRole('link').click();
  assert.equal(await loc('#trendSeries').inputValue(),feedKey);
  await click('#nav-overview');
  assert.match(await pinned.innerText(),/0 lx/);
  assert.equal(await count(),'1','MQTT must not change the physical inventory');
  const readingState=loc('#signals [data-series="'+feedKey+'"]');
  assert.equal(await readingState.count(),1);
  // A stale or changed binding must never borrow a sample from another sensor.
  const input=d.mqtt.inputs[0];
  d.mqtt.inputs=[{...input,quality:'STALE'}];await refresh(page);
  assert.match(await pinned.innerText(),de?/veraltet/:/stale/);
  assert.doesNotMatch(await pinned.innerText(),/0 lx/);
  d.mqtt.inputs=[{...input,signal:'climate.humidity_pct',unit:'%',value:64},
   {...input,id:'room2',source:'mqtt/room2',value:55}];
  await refresh(page);assert.equal(await pinned.locator('.metric').innerText(),'—');
  d.mqtt.inputs=[input];d.mqtt.connected=false;await refresh(page);
  assert.equal(await pinned.locator('.metric').innerText(),'—');
  await click('#nav-sensors');
  assert.match(await feeds.innerText(),de?/kein gültiger Messwert/:/no valid reading/);
  assert.doesNotMatch(await feeds.innerText(),/0 lx/);
  d.mqtt.connected=true;await refresh(page);
  assert.equal(await pinned.locator('.metric').textContent(),'0 lx');
  offline=true;await refresh(page);assert(await feeds.isHidden());
  assert.equal(await pinned.locator('.metric').textContent(),'—');
  assert(await example.evaluate(n=>n.hidden));
  assert.doesNotMatch(await status.textContent(),de?/MQTT verbunden/:/MQTT connected/);
  history.series.pop();
  offline=false;d.mqtt=mqtt;d.time_synced=time_synced;await refresh(page);
  assert(await feeds.isHidden());
  assert.equal(await pinned.locator('.metric').textContent(),'—');
  await click('#nav-overview');await click('#editLayout');
  // Removing the orphaned card also removes its checkbox.
  await click('#dashboardCardChoices input[value="'+feedKey+'"]:not([data-width])');
  await page.keyboard.press('Escape');
  assert.equal(await pinned.count(),0);
  assert.deepEqual(await layout(),initialLayout);
  assert.deepEqual(writes,[]);
 }
 await click('#nav-settings');await click('#systemSetup');
 assert(await loc('#onboardingDevice').isVisible());
 await click('#onboardingOverview');
 assert(await intro.isHidden());
 await exerciseFan();
 if(before&&html.includes('id="receiptOverview"')){await page.close();return;}
 d.cube_id='grova-core-000000000001';
 await page.reload();await idle();assert(await intro.isVisible());
 assert.deepEqual(writes,[]);
 await click('#setupStart');await click('#onboardingDevice');await fits();await snap('add');
 assert.deepEqual(writes,[]);
 const answer=value=>click('#wizardPorts [data-answer="'+value+'"]');
 const port=id=>'#wizardPorts [data-connector="'+id+'"]';
 const next=()=>click('#wizardNext');
 const add=async()=>{
  await click('#nav-manage');
  await click(await loc('#wizardReceipt [data-add-device]').isVisible()?'#wizardReceipt [data-add-device]':'#manageActions [data-add-device]');
 };
 const save=async()=>{
  const count=writes.length;
  await next();await idle();
  assert.equal(writes.length,count+1);
  assert(await loc('#wizardReceipt').isVisible());
  if(before)assert.equal(await loc('#wizardReceipt').innerText(),de?'Gespeichert · Ausgänge bleiben pausiert':'Saved · Outputs remain paused');
  else assert.match(await loc('#receiptTitle').innerText(),de?/Licht eingerichtet.*Ausgänge bleiben pausiert/s:/Light set up.*Outputs remain paused/s);
  assert.equal(d.rest_mode.enabled,true);
  assert.equal(writes.at(-1).start_plans,false);
  await fits();
 };
 assert.equal(await loc('#wizardTitle').innerText(),de?'Was möchtest du anschliessen?':'What would you like to connect?');
 await answer('pump');
 assert.match(await loc('#wizardTitle').innerText(),de?/Spannung.*Pumpe/:/voltage.*pump/);
 await answer('unknown');
 assert.match(await loc('#wizardError').innerText(),de?/Typenschild/:/label/);
 assert.equal(await loc('#wizardPorts [data-connector]').count(),0);
 assert(await loc('#wizardNext').isHidden());await fits();
 await answer('12');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),2);
 assert.equal(await loc(port('OUT5_1')).count(),0);
 await click(port('OUT12_1'));
 assert.equal(await loc('#port_OUT12_1_profile').inputValue(),'pump');
 await click('#wizardBack');await click('#wizardBack');
 await answer('5');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),1);
 await click(port('OUT5_1'));await fits();
 await loc('#port_OUT5_1_name').fill('Basilikum');
 await next();await next();
 const review=loc('#wizardReview');
 assert.match(await review.innerText(),/Basilikum.*5 V.*(Manuell|Manual)/s);
 assert.deepEqual(writes,[]);
 await fits();await snap('review');
 holdReadback=true;
 const reading=page.waitForRequest(req=>writes.length===1&&new URL(req.url()).pathname==='/api/v1/status');
 await next();await reading;
 assert(await page.evaluate(()=>!!pendingEquipment));
 assert(await loc('#wizardReceipt').isHidden());
 holdReadback=false;releaseReadback();
 await idle();
 assert.equal(writes.length,1);
 assert(await loc('#wizardReceipt').isVisible());
 assert(await loc('#rest').isHidden());
 if(before)assert(await loc('#onboardingReview').isVisible());
 else{
  assert(await loc('#onboarding').isHidden());
  assert.match(await loc('#receiptTitle').innerText(),de?/Pumpe eingerichtet.*Ausgänge bleiben pausiert/s:/Pump set up.*Outputs remain paused/s);
  assert.equal(await page.evaluate(()=>document.activeElement.id),'receiptOverview');
  assert.equal(await loc('#wizardReceipt .primary').count(),1);
  assert(await loc('#receiptOverview').evaluate(n=>{
   const rect=n.getBoundingClientRect();
   return document.elementFromPoint(rect.x+10,rect.y+10)===n;
  }));
  await refresh(page);assert(await loc('#wizardReceipt').isVisible());
  // A matching configuration must still be rejected if pause evidence conflicts.
  assert(await page.evaluate(payload=>{
   const pending={payload,cube:state.cube_id,expected:payload.expected_revision,boot:state.boot_session_id};
   const active=structuredClone(state);active.outputs.find(o=>o.id==='OUT5_1').percent=100;
   const normalized=structuredClone(state);
   Object.assign(normalized.equipment[0].plan,{since_token:12345,catch_up_minutes:0});
   normalized.equipment[0].automation={fallback_percent:0,rules:[],pulse_ms:1000,cooldown_s:3600};
   const changed=structuredClone(normalized);
   changed.equipment[0].max_daily_runtime_ms=60000;
   return equipmentReadback(state,pending)&&equipmentReadback(normalized,pending)&&
    !equipmentReadback(changed,pending)&&!equipmentReadback(active,pending)&&
    !equipmentReadback({...state,cube_id:'another-core'},pending)&&
    !equipmentReadback({...state,boot_session_id:'another-boot'},pending)&&
    !equipmentReadback({...state,equipment_revision:pending.expected+2},pending)&&
    !equipmentReadback({...state,fan1:{current_pct:1}},pending)&&
    !equipmentReadback({...state,schedule_resume_pending:true},pending)&&
    !equipmentReadback({...state,pause_save_failed:true},pending)&&
    !equipmentReadback({...state,rest_mode:{enabled:false}},pending);
  },writes[0]));
 }
 assert.equal(await loc('button[data-add-device]:visible').count(),1);
 await snap('saved');
 assert.equal(d.equipment[0].profile,'pump');
 assert.equal(d.equipment[0].voltage,5);
 assert.equal(d.equipment[0].output,'OUT5_1');
 assert.equal(d.equipment[0].plan.enabled,false);
 assert.match(await loc('#deviceLinks').innerText(),/Basilikum/);
 await click(before?'#onboardingOverview':'#receiptOverview');
 assert.equal(page.url(),root);
 assert(await loc('#wizardReceipt').isHidden());
 assert.match(await loc('#equipment').innerText(),/Basilikum/);
 assert.match(await loc('#equipment').innerText(),de?/pausiert/i:/paused/i);
 await click('#equipment .device-row > summary');
 await click('#equipment [data-series="OUT5_1|actuation.percent"]');
 assert.equal(await loc('#trendSeries').inputValue(),'OUT5_1|actuation.percent');
 await click('#nav-sensors');
 await click('#sensorList [data-series="'+key+'"]');
 assert.equal(await loc('#trendSeries').inputValue(),key);
 assert(await loc('#trendCanvas').isVisible());await fits();
 assert.equal(writes.length,1);
 const light=async(id,mode)=>{
  await add();await answer('light');await answer('light_switch');await answer('12');
  await click(port(id));await next();
  const input=loc('#port_'+id+'_mode');
  assert.equal(await input.inputValue(),'');
  await next();assert(await loc('#wizardError').isVisible());
  await input.selectOption('scheduled');
  if(mode==='manual')await input.selectOption('manual');
  await next();
  if(mode==='scheduled'){
   const slots=loc('#port_'+id+'_plan_slots');
   assert.equal(await slots.locator('.plan-start').inputValue(),'08:00');
   assert.equal(await slots.locator('.plan-end').inputValue(),'20:00');
   await next();
   assert.match(await review.innerText(),/08:00–20:00 · 100 %/);
   await snap('light');
  }else{
   assert.doesNotMatch(await review.innerText(),/08:00/);
  }
  await fits();await save();
  const saved=d.equipment.find(e=>e.output===id);
  assert.equal(saved.mode,mode);
  assert.equal(saved.plan.enabled,mode==='scheduled');
  assert.equal(saved.plan.slots.length,mode==='scheduled'?1:0);
 };
 await light('OUT12_1','scheduled');
 const plan=structuredClone(d.equipment.find(e=>e.output==='OUT12_1').plan);
 await light('OUT12_2','manual');
 assert.deepEqual(d.equipment.find(e=>e.output==='OUT12_1').plan,plan);
 if(!before){
  await click('#receiptOverview');await click('#rest');
  assert.match(await loc('#resumeDevices').innerText(),/08:00–20:00 · 100 %/);
  assert.equal(await loc('#resumeDevices li').count(),1);
  await click('#resumeDialog [value="cancel"]');
  assert.equal(writes.length,3);
 }
 // One occupied 12 V socket plus one claimed as the supply of an analog light.
 const secondary=d.equipment.find(e=>e.output==='OUT12_2');
 Object.assign(secondary,{name:de?'Pflanzenlicht':'Grow light',output:'0_10V_OUT_1',profile:'light_0_10v',power_output:'OUT12_2',power_voltage:12});
 d.outputs.find(o=>o.id==='OUT12_2').assigned=false;
 d.equipment_revision++;await refresh(page);
 await add();await answer('pump');await answer('12');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),0);
 assert.match(await loc('#wizardPorts').innerText(),de?/Kein passender Anschluss/:/No matching port/);
 assert(await loc('#wizardNext').isHidden());await fits();await snap('ports');
 if(before){await page.close();return;}
 assert.match(await loc('#wizardPorts').innerText(),de?/12 V.*1 ist durch.*12 V.*2 versorgt bereits „Pflanzenlicht“/s:/12 V.*1 is in use.*12 V.*2 already powers “Grow light”/s);
 assert.equal(await loc('#wizardBack').innerText(),de?'Auswahl ändern':'Change selection');
 await click('#wizardBack');assert(await loc('#wizardPorts [data-answer="unknown"]').isVisible());
 await click('#wizardCancel');await add();await answer('fan');await answer('unknown');
 assert.match(await loc('#wizardError').innerText(),de?/Steuereingang/:/control input/);
 await answer('fan_0_10v');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),1);
 await click(port('0_10V_OUT_2'));await next();await next();await next();
 mismatch=true;
 await next();
 await page.waitForFunction(()=>!pendingEquipment&&!busy&&!equipmentSaving);
 assert(await loc('#wizardReceipt').isHidden());
 assert(await loc('#wizardError').isVisible());
 assert.equal(writes.length,4);
 assert(writes.every(w=>w.cmd==='configure_equipment'&&w.start_plans===false));
 assert.equal(d.rest_mode.enabled,true);
 // Paired firmware never subscribes to unsigned readings, even for an administrator.
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:['a','b'].map(id=>({
  id,signal:'light.lux',unit:'lx',quality:'OK',value:55
 }))};d.time_synced=true;
 await loc('#mqttInputs').evaluate(n=>n.open=true);
 for(role of ['viewer','operator','admin']){
  await refresh(page);
  for(const name of ['addMqttSensor','mqttInputForm','mqttRestoreControls','mqttSensorPanel','mqttInputExample'])
   assert(await loc('#'+name).evaluate(n=>n.hidden),role+' '+name);
  assert.match(await loc('#mqttInputStatus').textContent(),de?/Kopplung/:/paired Core/);
  assert.equal(await loc('#mqttInputList li').count(),2);
  assert.doesNotMatch(await loc('#mqttInputList').textContent(),/55 lx/);
  assert.equal(await loc('#mqttInputList button').count(),0);
  assert.equal(await loc('#downloadMqttInputs').isEnabled(),role==='admin');
 }
 d.mqtt.inputs.pop();await refresh(page);
 assert.equal(await loc('#mqttInputList button').count(),1);
 assert.equal(writes.length,4);
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const lang of ['de','en']){
   if(args['--before'])await exercise(browser,390,lang,true);
   for(const width of [320,390,1440]){
    await exercise(browser,width,lang);
    console.log('Setup passed',lang,width);
   }
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
