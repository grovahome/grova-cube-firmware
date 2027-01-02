// Port links are read-only and resolve exact sources, even when two chips share a lane.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip=(channel,address)=>({
 source:'SHT4x@'+(channel<0?'root0':'ch'+channel)+'/0x'+address.toString(16),type:'SHT4x',address,channel,
 ready:true,valid:true,signals:[{id:'climate.temperature_c',unit:'C',quality:'OK',valid:true,value:19}]
});
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),de=lang==='de',errors=[],writes=[];
 const primary=chip(7,68),second=chip(7,69),pending={...chip(0,68),source:'',ready:false,valid:false,signals:[]};
 const configured=chip(3,68).source;
 let role,descriptors;
 d.devices=[chip(-1,68),primary,second,pending];
 d.virtual_climate={input_mode:'fixed',temperature_source:configured,humidity_source:configured,quality:'MISSING'};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/sensors/descriptors'&&descriptors)return route.fulfill({json:descriptors});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const name='X'.repeat(32);
 await page.addInitScript(({lang,key,name})=>{
  // This fixture drives its own polls. A scheduled request must not overwrite
  // the aging sample immediately before its freshness deadline.
  const interval=window.setInterval.bind(window);
  window.setInterval=(callback,...args)=>callback.name==='pollStatus'?0:interval(callback,...args);
  localStorage.setItem('grova.uiLanguage',lang);localStorage.setItem(key,name);
 },{lang,key:'grova.sensor-name.v1:'+d.cube_id+':'+primary.source,name});
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
 await page.locator('#nav-sensors').click();
 const panel=page.locator('#sensorPorts'),grid=panel.locator('#sensorPortGrid'),ports=grid.locator(':scope > div');
 const target=source=>grid.locator('[data-port-source="'+source+'"]');
 const card=source=>page.locator('#sensorList article[data-sensor-source="'+source+'"]');
 const advice=source=>card(source).locator('.sensor-advice');
 const sameModel=de?/Gleiches Modell.*anderen Anschluss/:/same model.*another port/i;
 const powerOff=de?/ausgeschaltetem Core|Schalte den Core aus/:/power off the Core/i;
 assert(!await panel.evaluate(n=>n.open));
 await panel.locator('summary').click();await ports.first().waitFor();
 assert.equal(await ports.count(),8);assert.equal(await grid.getByRole('button').count(),3);
 assert.match(await ports.nth(0).innerText(),de?/Anschluss wird geprüft/:/Checking connection/);
 assert.doesNotMatch(await ports.nth(0).innerText(),/SHT4x/);
 assert.match(await advice('').innerText(),de?/Warte auf die Erkennung/:/Wait for identification/);
 assert.doesNotMatch(await card('').innerText(),/SHT4x|19/);
 assert.match(await advice(configured).innerText(),sameModel);
 assert.match(await advice(configured).innerText(),powerOff);
 assert.match(await advice(configured).innerText(),de?/Regeln bleiben/:/Rules stay/);
 assert.equal(await advice(primary.source).count(),0);
 assert.match(await ports.nth(1).innerText(),de?/Kein Sensor erkannt/:/No sensor detected/);
 assert.match(await target(configured).innerText(),de?/Konfiguriert/:/Configured/);
 assert.equal(await ports.nth(7).getByRole('button').count(),2);
 assert((await target(primary.source).innerText()).includes(name));
 assert.match(await target(second.source).innerText(),/0x45/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await panel.screenshot({path:args['--screenshots']+'/'+width+'.png'});
 await target(primary.source).focus();
 primary.valid=false;primary.signals=[];await refresh(page);
 assert.match(await target(primary.source).innerText(),de?/Warte auf Messwert/:/Waiting for a reading/);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.portSource),primary.source);
 await page.keyboard.press('Enter');
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),primary.source);
 second.binding_required=true;await refresh(page);
 assert.match(await target(second.source).innerText(),de?/Messwerte gesperrt/:/Readings blocked/);
 const review=card(second.source).getByRole('button',{name:de?'Sensorzuordnung prüfen':'Review sensor assignment'});
 assert.match(await advice(second.source).innerText(),de?/Bestätige den Wechsel/:/Confirm the switch/);
 assert.doesNotMatch(await card(second.source).innerText(),/19 °C/);
 assert(await review.isVisible());
 await review.focus();
 primary.ready=false;await refresh(page);
 assert(await review.evaluate(node=>node===document.activeElement));
 primary.ready=true;
 role='viewer';await refresh(page);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),second.source);
 assert.match(await advice(second.source).innerText(),/admin/i);
 assert.equal(await review.count(),0);
 role='admin';await refresh(page);
 assert(await review.isVisible());
 await review.click();
 // A failed descriptor read stays in the review, without entering the calibration menu.
 const dialog=page.locator('#bindingDialog');
 await dialog.locator('#bindingRetry').waitFor();
 assert(!await page.locator('#sensorExpert').evaluate(node=>node.open));
 assert(!await dialog.locator('#bindingAccept:enabled').isVisible());
 // The descriptor for the other address on the same channel must not be selected.
 descriptors={version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,max_sample_age_ms:10000,items:[
  {source:primary.source,serial_hex:'55556666',replacements_since_boot:0},
  {source:second.source,serial_hex:'AAAABBBB',previous_serial_hex:'CCCCDDDD',replacements_since_boot:1}]};
 await dialog.locator('#bindingRetry').click();
 await dialog.locator('#bindingAccept:enabled').waitFor();
 assert.match(await dialog.innerText(),/AAAABBBB/);assert.doesNotMatch(await dialog.innerText(),/55556666/);
 await dialog.locator('#bindingCancel').click();
 assert(await dialog.isHidden());
 await target(second.source).click();
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),second.source);
 d.devices=[primary];await refresh(page);
 assert.match(await target(second.source).innerText(),de?/Nicht mehr erkannt/:/No longer detected/);
 assert.match(await advice(second.source).innerText(),powerOff);
 assert.doesNotMatch(await advice(second.source).innerText(),sameModel);
 // A matching address, pending probe or a conflicting source ID cannot establish a match.
 const candidate=chip(2,69),wrong='AHT20@ch2/0x45';
 for(const change of [{source:wrong,type:'AHT20'},{ready:false},{source:wrong},{source:''}]){
  d.devices=[primary,{...candidate,...change}];await refresh(page);
  assert.doesNotMatch(await advice(second.source).innerText(),sameModel);
 }
 d.devices=[primary,candidate];await refresh(page);
 assert.match(await advice(second.source).innerText(),sameModel);
 assert.equal(await page.evaluate(()=>state.virtual_climate.temperature_source),configured);
 d.devices=[primary];await refresh(page);
 assert.doesNotMatch(await advice(second.source).innerText(),sameModel);
 d.boot_session_id='beefbeefbeefbeef';await refresh(page);
 assert.equal(await target(second.source).count(),0);
 // A third-party driver can use an address below 0x10 and a 28-character
 // model. Keep the same canonical address throughout setup and port changes.
 const type='LongProbe'.padEnd(28,'X'),quantity='climate.temperature_c';
 const lower={...chip(4,8),type,source:type+'@ch4/0x08'};
 const higher={...chip(4,10),type,source:type+'@ch4/0x0A'};
 await page.evaluate(sources=>{
  for(const source of sources)localStorage.setItem(sensorNameKey(source),'North');
 },[lower.source,higher.source]);
 d.equipment_revision=1;d.devices=[lower,higher];role='admin';await refresh(page);
 for(const sensor of d.devices){
  const suffix=sensor.source.slice(-4),link=target(sensor.source);
  const climate=page.locator('#climateTemperatureSource option[value="'+sensor.source+'"]');
  const rule=await page.evaluate(key=>new Map(sensorOptions()).get(key),sensor.source+'|'+quantity);
  for(const text of [await link.innerText(),await card(sensor.source).innerText(),await climate.textContent(),rule]){
   assert(text.includes(suffix)&&text.includes(type)&&text.includes('North'),text);
  }
 }
 await target(higher.source).focus();
 d.devices.reverse();role='viewer';await refresh(page);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.portSource),higher.source);
 await page.keyboard.press('Enter');
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),higher.source);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 d.devices=[lower];await refresh(page);
 assert((await page.locator('#openSensorChange').textContent()).includes('0x0A'));
 assert.match(await target(higher.source).innerText(),de?/Nicht mehr erkannt/:/No longer detected/);
 d.devices.push(higher);await refresh(page);
 // Expiry between two polls must not leave an obsolete value on the port
 // map or affect the neighbour with the same name and a different address.
 for(const aging of [higher.signals[0],higher]){
  aging.age_ms=9950;await refresh(page);
  await target(higher.source).filter({hasText:de?/veraltet/i:/stale/i}).waitFor();
  assert.doesNotMatch(await card(higher.source).innerText(),/19 °C/);
  assert.match(await advice(higher.source).innerText(),powerOff);
  assert.equal(await advice(lower.source).count(),0);
  assert.match(await target(lower.source).innerText(),de?/Messbereit/:/Ready/);
  assert.match(await card(lower.source).innerText(),/19 °C/);
  aging.age_ms=0;await refresh(page);
  assert.match(await card(higher.source).innerText(),/19 °C/);
 }
 // An invalid reading or an unavailable device must never expose the last number.
 higher.ready=false;await refresh(page);
 assert.match(await advice(higher.source).innerText(),powerOff);
 assert.doesNotMatch(await card(higher.source).innerText(),/19 °C/);
 higher.ready=true;
 const sample=higher.signals[0];
 for(const bad of [{quality:'INVALID',valid:false},{value:250},{unit:'mm'}]){
  higher.signals=[{...sample,...bad}];await refresh(page);
  assert.match(await advice(higher.source).innerText(),de?/Prüfe den Messbereich/:/Check the measurement range/);
  assert.doesNotMatch(await card(higher.source).innerText(),/19 °C|250 °C|19 mm/);
  assert.match(await card(lower.source).innerText(),/19 °C/);
 }
 higher.signals=[sample];await refresh(page);
 assert.equal(await advice(higher.source).count(),0);
 assert.match(await card(higher.source).innerText(),/19 °C/);
 d.i2c_root_scan.mux_state='isolation_required';await refresh(page);
 assert.equal(await ports.count(),0);
 assert.match(await panel.innerText(),de?/nicht erreichbar/:/unavailable/);
 d.i2c_root_scan.mux_state='available';await refresh(page);
 assert.equal(await ports.count(),8);
 assert(await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();return el('sensorPorts').hidden;}));
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
// Simulate a different chip on a port used by an existing climate rule.
// Only an explicit, current review may rebind the port to the new serial.
async function checkBinding(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),writes=[],errors=[];
 const sht=lang==='de',source=sht?'SHT4x@ch2/0x44':'SCD41@ch3/0x62';
 const held={source,type:sht?'SHT4x':'SCD41',channel:sht?2:3,address:sht?68:98,
  ready:true,binding_required:true,valid:false,age_ms:null,signals:[]};
 const values=[['climate.temperature_c','C',23.5],['climate.humidity_pct','%',61]];
 if(!sht)values.push(['climate.co2_ppm','ppm',573]);
 held.signals=values.map(([id,unit])=>({id,unit,valid:false,quality:'MISSING',age_ms:null,value:null}));
 const other=chip(5,68);
 other.age_ms=50;
 other.signals=values.slice(0,2).map(([id,unit],i)=>({id,unit,value:i?48:20,age_ms:50,valid:true,quality:'OK'}));
 for(const reading of other.signals)Object.assign(d.signals.find(s=>s.id===reading.id),reading,{source:other.source});
 const item={source,previous_serial_hex:sht?'1122AABB':'1122AABB3344',serial_hex:sht?'5566CCDD':'5566CCDD7788',
  replacements_since_boot:sht?0:2};
 let patch={},role='admin',reject=false;
 d.equipment_revision=6;
 Object.assign(d.fan_ports[0],{enabled:true,mode:'automatic',name:'Fan North',
  automation:{fallback_percent:0,rules:[{source,signal:values[0][0],target:25,direction:'lower'}]}});
 // Test both a fresh tab with an outstanding review and arrival between polls.
 d.devices=sht?[other]:[other,held];
 d.rest_mode.enabled=sht;
 d.schedule_run_enabled=!sht;
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.addInitScript(({lang,cube,source})=>{
  localStorage.setItem('grova.uiLanguage',lang);
  localStorage.setItem('grova.dashboard.hidden-signals.v1:'+cube,JSON.stringify({sources:[['climate.humidity_pct',source]]}));
  window.setInterval=()=>0;
 },{lang,cube:d.cube_id,source:other.source});
 await page.route('**/*',route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  if(req.method()!=='GET'){
   const cmd=req.postDataJSON();
   writes.push(cmd);
   if(req.method()!=='POST'||path!=='/api/v1/control'||req.headers()['x-grova-core']!==d.cube_id)return route.abort();
   if(cmd.cmd==='set_rest_mode'&&cmd.enabled===true){
    d.rest_mode.enabled=true;d.schedule_run_enabled=false;
   }else if(cmd.cmd==='confirm_sensor_replacement'){
    if(reject)return route.fulfill({status:409,json:{ok:false,error:'SENSOR_BINDING'}});
    delete held.binding_required;
   }else return route.abort();
   return route.fulfill({json:{ok:true}});
  }
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:{'X-GROVA-Role':role}});
  if(path==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  if(path==='/api/v1/sensors/descriptors'){
   const current={...item,reference_readings:held.signals.map(s=>({signal:s.id,quality:s.quality,age_ms:s.age_ms,
    raw_value:s.value,sampled_at_ms:s.valid?10000:null}))};
   if(!held.binding_required)delete current.previous_serial_hex;
   return route.fulfill({json:{version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,max_sample_age_ms:10000,
    items:[{source:other.source,serial_hex:'FF00AA11',replacements_since_boot:0},current],...patch}});
  }
  return route.fulfill({status:404,json:{}});
 });
 const dialog=page.locator('#bindingDialog'),accept=dialog.locator('#bindingAccept:enabled');
 const retry=dialog.locator('#bindingRetry'),pause=dialog.locator('#bindingPause:enabled');
 const pick=id=>dialog.locator('#bindingChoices input[type=checkbox][value="'+id+'"]');
 const pins=()=>page.evaluate(()=>['climate.temperature_c','climate.humidity_pct'].map(id=>dashboardCardSources.get(id)));
 const open=async()=>{
  assert(await page.locator('#adoptDetected').isVisible());
  await page.locator(sht?'#openSensorChange':'#adoptDetected').click();
  await dialog.waitFor();
 };
 const close=async()=>{
  if(await dialog.isVisible())await dialog.locator('#bindingCancel').click();
  await dialog.waitFor({state:'hidden'});
 };
 const review=async()=>{
  await open();await accept.waitFor();
  assert(await page.locator('#view-overview').isVisible());
  const text=await dialog.innerText();
  for(const label of [held.type,item.previous_serial_hex,item.serial_hex,'Fan North'])assert(text.includes(label),text);
  assert(await dialog.evaluate(n=>n.scrollWidth<=n.clientWidth&&n.getBoundingClientRect().width<=innerWidth));
 };
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 if(sht){
  d.devices.push(held);await refresh(page);
  await review();await pick('climate.temperature_c').check();await close();
  assert.deepEqual(await pins(),[undefined,other.source]);
  for(const fault of [{boot_session_id:'bbbbbbbbbbbbbbbb'},{cube_id:'grova-core-111122223333'},
   {items:[{...item,serial_hex:'wrong'}]},{items:[{...item,binding_error:true}]},
   {items:[{...item,serial_hex:item.previous_serial_hex}]},{items:[{...item,source:'SHT4x@ch1/0x44'}]}]){
   patch=fault;await open();await retry.waitFor();assert(!await accept.isVisible());await close();
  }
  patch={};await review();
  await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();});
  assert(!await accept.isVisible());await close();await refresh(page);
  await review();role='viewer';await refresh(page);
  assert(!await accept.isVisible());await close();role='admin';await refresh(page);
  await review();d.devices=[other];await refresh(page);
  assert(!await accept.isVisible());await close();d.devices=[other,held];await refresh(page);
  await review();d.boot_session_id='abcd1234abcd1234';await refresh(page);
  assert(!await accept.isVisible());await close();
  assert.deepEqual(writes,[]);
  await review();
 }else{
  await open();await pause.waitFor();
  assert(!await accept.isVisible());assert.deepEqual(writes,[]);
  await pause.click();await accept.waitFor();
  assert.equal(writes.length,1);
  assert.equal(writes[0].cmd,'set_rest_mode');assert.equal(writes[0].enabled,true);
  assert((await dialog.innerText()).includes(item.serial_hex));
 }
 const command={cmd:'confirm_sensor_replacement',boot_session_id:d.boot_session_id,confirm:true,...item};
 if(sht){
  // A rejected confirmation must not be sent again by the retry button.
  await pick('climate.temperature_c').check();
  reject=true;await accept.click();await retry.waitFor();assert.deepEqual(writes,[command]);
  assert.deepEqual(await pins(),[undefined,other.source]);
  reject=false;await retry.click();await accept.waitFor();assert.deepEqual(writes,[command]);
 }
 // Keep the existing humidity card and select only temperature for this browser.
 assert(!await pick('climate.humidity_pct').isChecked());
 await pick('climate.temperature_c').check();
 await refresh(page);assert(await pick('climate.temperature_c').isChecked());
 assert.deepEqual(await pins(),[undefined,other.source]);
 await accept.click();await page.waitForFunction(()=>!busy&&!statusBusy);
 assert.equal(writes.length,2);assert.deepEqual(writes.at(-1),command);
 assert(d.rest_mode.enabled);assert(await dialog.isVisible());assert(!await accept.isVisible());
 // Acknowledgement alone cannot produce a measurement. A stale sample must
 // also be rejected until the next status contains real, current values.
 const result=sht?/23,5\s*°C/:/573\s*ppm/;
 assert.doesNotMatch(await dialog.innerText(),result);
 held.valid=true;held.age_ms=10000;
 held.signals=values.map(([id,unit,value])=>({id,unit,value,valid:true,quality:'OK',age_ms:10000}));
 await refresh(page);assert.doesNotMatch(await dialog.innerText(),result);
 held.age_ms=30;held.signals.forEach(s=>s.age_ms=30);
 await refresh(page);assert.match(await dialog.innerText(),result);
 assert.deepEqual(await pins(),[source,other.source]);
 assert.match(await page.locator('#signals').innerText(),sht?/23,5\s*°C/:/23\.5\s*°C/);
 assert.match(await page.locator('#signals').innerText(),/48\s*%/);
 await close();assert.equal(writes.length,2);assert.deepEqual(errors,[]);
 await page.close();
}
// Local dashboard choices work during normal operation, including viewer sessions.
// Legacy Soil responses have no calibration metadata and must remain raw.
async function checkMainAndSoil(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),de=lang==='de',errors=[],writes=[];
 const temperature='climate.temperature_c',humidity='climate.humidity_pct';
 const climate=(channel,t,h)=>({...chip(channel,68),age_ms:50,signals:[
  {id:temperature,unit:'C',value:t,age_ms:50,valid:true,quality:'OK'},
  {id:humidity,unit:'%',value:h,age_ms:50,valid:true,quality:'OK'}]});
 const old=climate(2,21,57),next=climate(5,24,68);
 d.devices=[old,next];
 d.mux_present=true;d.i2c_root_scan={...d.i2c_root_scan,mux_state:'available'};
 for(const reading of old.signals)Object.assign(d.signals.find(s=>s.id===reading.id),reading,{source:old.source});
 d.rest_mode.enabled=false;d.schedule_run_enabled=true;
 // The display must follow zone numbers, never the order in the packet.
 const soil={channel:6,status:'ok',zones:[{zone:2,pf:17,age_ms:70},{zone:4,pf:12.5,age_ms:60},
  {zone:1,pf:0,age_ms:90},{zone:3,pf:13,age_ms:65}]};
 d.soil=[soil];
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.addInitScript(language=>{
  localStorage.setItem('grova.uiLanguage',language);
  window.setInterval=()=>0;
 },lang);
 await page.route('**/*',route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  if(req.method()!=='GET'||path==='/api/v1/control'){writes.push(path);return route.abort();}
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:{'X-GROVA-Role':'viewer'}});
  if(path==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector),overview=loc('#soilOverview article'),list=loc('#soilList article');
 const rows=card=>card.locator('.sensor-reading > :last-child').allTextContents();
 const topZone=de?'12,5 pF':'12.5 pF';
 const checkZones=async card=>{
  assert(await card.isVisible());
  assert.match(await card.innerText(),de?/Messbereit/:/Ready/);
  assert.match(await card.innerText(),/Soil.*FDC1004.*0x50/s);
  assert.match(await card.innerText(),de?/Rohwerte.*nicht kalibriert/:/Raw readings.*uncalibrated/);
  assert.doesNotMatch(await card.innerText(),/%/);
  assert.equal(await card.locator('button,input,select,a').count(),0);
  assert.deepEqual(await card.locator('.sensor-reading > :first-child').allTextContents(),
   [de?'Z04 · oben':'Z04 · top','Z03','Z02',de?'Z01 · unten':'Z01 · bottom']);
  assert.deepEqual(await rows(card),[topZone,'13 pF','17 pF','0 pF']);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 };
 await page.goto('http://grova.test/');await page.waitForFunction(()=>connected&&!statusBusy);
 await checkZones(overview);
 await loc('#nav-sensors').click();await checkZones(list);
 const card=loc('#sensorList [data-sensor-source="'+next.source+'"]');
 assert.equal(await card.locator('.sensor-settings-toggle').getAttribute('aria-expanded'),'false');
 const choose=card.locator('[data-review-source]'),dialog=loc('#bindingDialog');
 const pick=id=>dialog.locator('#bindingChoices input[value="'+id+'"]');
 const pins=()=>page.evaluate(()=>[...dashboardCardSources]);
 await choose.click();
 assert(await dialog.isVisible()&&await loc('#bindingPause').isHidden());
 assert(!await pick(temperature).isChecked()&&!await pick(humidity).isChecked());
 await pick(humidity).check();await loc('#bindingCancel').click();
 assert.deepEqual(await pins(),[]);
 await choose.click();assert(!await pick(humidity).isChecked());
 await pick(humidity).check();await refresh(page);
 assert(await pick(humidity).isChecked());
 await loc('#bindingAccept').click();await loc('#bindingCancel').click();
 assert.deepEqual(await pins(),[[temperature,old.source],[humidity,next.source]]);
 await page.reload();await page.waitForFunction(()=>connected&&!statusBusy);
 assert.deepEqual(await pins(),[[temperature,old.source],[humidity,next.source]]);
 assert.match(await loc('#signals').innerText(),/21\s*°C/);
 assert.match(await loc('#signals').innerText(),/68\s*%/);
 assert.doesNotMatch(await loc('#signals').innerText(),/24\s*°C|57\s*%/);
 // A nominally OK packet can still contain a missing or individually expired zone.
 const stale=de?/Messwert veraltet/:/Reading stale/;
 soil.zones[0].pf=null;await refresh(page);
 assert.match(await overview.innerText(),stale);
 assert.deepEqual(await rows(overview),[topZone,'13 pF','—','0 pF']);
 assert.doesNotMatch(await overview.textContent(),/17 pF/);
 soil.zones[0].pf=17;await refresh(page);await checkZones(overview);
 await loc('#nav-sensors').click();
 soil.zones[3].age_ms=9950;await refresh(page);
 await list.filter({hasText:stale}).waitFor();
 assert.deepEqual(await rows(list),[topZone,'—','17 pF','0 pF']);
 assert.doesNotMatch(await list.textContent(),/13 pF/);
 soil.zones[3].age_ms=50;soil.status='stale';await refresh(page);
 for(const item of [list,overview])assert.deepEqual(await rows(item),['—','—','—','—']);
 soil.status='saturated';soil.zones[0].pf=null;await refresh(page);
 assert.match(await list.innerText(),de?/Messgrenze erreicht/:/Measurement limit reached/);
 assert.equal((await rows(list))[2],'—');
 soil.status='ranging';await refresh(page);
 assert.match(await list.innerText(),de?/Messbereich wird angepasst/:/Adjusting range/);
 soil.zones[0].pf=17;
 soil.status='ok';await refresh(page);await checkZones(list);
 await loc('#sensorPorts summary').click();
 await loc('#sensorPortGrid > div').nth(6).filter({hasText:'Soil · FDC1004'}).waitFor();
 delete d.soil;await refresh(page);
 assert.equal(await list.count(),0);assert.equal(await overview.count(),0);
 assert.equal(await loc('#nav-sensors').getAttribute('data-count'),'2');
 for(const invalid of [{},[null,{channel:9,zones:[]},{channel:1}]]){
  d.soil=invalid;await refresh(page);
  assert.equal(await list.count(),0);
  assert.equal(await loc('#nav-sensors').getAttribute('data-count'),'2');
  assert.doesNotMatch(await loc('#sensorPorts').textContent(),/FDC1004/);
 }
 await loc('#nav-overview').click();
 d.soil=[soil];await refresh(page);
 assert.equal(await loc('#nav-sensors').getAttribute('data-count'),'3');
 assert.match(await loc('#openSensorChange').innerText(),/Soil/);
 assert(await loc('#adoptDetected').isHidden()&&await loc('#setupDetected').isHidden());
 await loc('#openSensorChange').click();
 assert(await list.evaluate(node=>node===document.activeElement));
 await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();});
 assert.equal(await list.count(),0);assert.equal(await overview.count(),0);
 await checkSoilCalibration(page,d,soil);
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
// Simulated references are deliberately different per zone and stay within one CAPDAC range.
// The legacy fixture above remains a read-only pF display with no EEPROM information.
async function checkSoilCalibration(page,d,s){
 const loc=selector=>page.locator(selector),overview=loc('#soilOverview article'),card=loc('#soilList article');
 const dialog=loc('#soilDialog'),save=loc('#soilSave'),reset=loc('#soilReset');
 const profile={substrate:'Factory',factory:true,mask:15,revision:1,
  dry:[1,2,3,4],wet:[11,12,13,14],capdac:[0,0,0,0]};
 const identity={state:'valid',id:'valid',a:'valid',b:'blank',serial:'1122334455667788',hardware:2,generation:8,profile};
 const blank={state:'blank',id:'blank',a:'blank',b:'blank'};
 const current=[3,5,7,9],dry=[1,1,2,3],wet=[11,11,12,13];
 const factory=[50,40,30,20],custom=[60,50,40,20];
 Object.assign(s,{instance:1,sample_ms:1000,eeprom:identity});
 for(const z of s.zones)Object.assign(z,{pf:current[z.zone-1],capdac:0});
 const reload=async()=>{
  await page.reload();await page.waitForFunction(()=>connected&&!statusBusy);
 };
 const tick=async(values=current)=>{
  s.sample_ms+=1000;
  d.uptime_s++;
  for(const z of s.zones)z.pf=values[z.zone-1];
  await refresh(page);
 };
 const check=async(expected,root=overview)=>{
  const rows=await root.locator('.sensor-reading > :last-child').allTextContents();
  assert.equal(rows.length,4);
  for(const [i,row] of rows.entries()){
   assert.match(row,/pF/);
   if(expected)assert.match(row,new RegExp('\\b'+expected[i]+'\\s*%'));
   else assert.doesNotMatch(row,/%/);
  }
 };
 const close=async()=>{
  if(await dialog.isVisible())await loc('#soilClose').click();
 };
 const open=async(root=overview)=>{
  await root.locator('[data-soil-calibrate]').click();
  assert(await dialog.isVisible());
  assert.match(await loc('#soilTitle').innerText(),/Soil kalibrieren|Calibrate Soil/);
  assert(await dialog.evaluate(n=>n.scrollWidth<=n.clientWidth));
 };
 const blocked=async()=>assert(await save.isHidden()||await save.isDisabled());
 const collect=async(button,values,repeat=false)=>{
  await tick(values);await loc(button).click();
  if(repeat){
   // Merely polling the same measurement must not finish the reference.
   for(let i=0;i<6;i++)await refresh(page);
   await blocked();
  }
  // A single outlier must not change the median used for any zone.
  for(let i=0;i<5;i++)await tick(i===3?values.map(v=>v+1):values);
 };
 const draft=async(second=wet,repeat=false)=>{
  await loc('#soilSubstrate').fill('Coir');
  await collect('#soilDry',dry);
  await collect('#soilWet',second,repeat);
 };
 const apply=async()=>{
  assert(await save.isVisible()&&await save.isEnabled());
  await save.click();await close();await tick();
 };
 await reload();await check(factory);
 // A factory calibration does not authorize extrapolation across CAPDAC settings
 // or a percentage computed from an expired zone.
 const top=s.zones.find(z=>z.zone===4);
 top.capdac=1;await tick();
 assert.doesNotMatch(await overview.locator('.sensor-reading').first().innerText(),/%/);
 top.capdac=0;top.age_ms=10000;await tick();
 assert.doesNotMatch(await overview.locator('.sensor-reading').first().innerText(),/%/);
 top.age_ms=60;await tick();await check(factory);
 // A profile with Z03 omitted keeps that zone in pF and has no four-zone mean.
 s.eeprom={...identity,profile:{...profile,mask:11,dry:[1,2,0,4],wet:[11,12,0,14]}};
 await tick();
 assert.doesNotMatch(await overview.locator('.soil-avg').innerText(),/%/);
 assert.doesNotMatch(await overview.locator('.sensor-reading').nth(1).innerText(),/%/);
 assert.match(await overview.locator('.sensor-reading').first().innerText(),/50\s*%/);
 s.eeprom=identity;await tick();
 await loc('#nav-sensors').click();await check(factory,card);
 await open(card);await draft(wet,true);await apply();await check(custom,card);
 // Reopening keeps the local override only for the selected module.
 await reload();await check(custom);
 s.eeprom={...identity,serial:'1122334455667789'};s.instance++;await tick();await check(factory);
 s.eeprom={...identity,generation:9};s.instance++;await tick();await check(factory);
 s.eeprom=identity;s.instance++;await tick();await check(custom);
 await open();await reset.click();await close();await tick();await check(factory);
 await reload();await check(factory);
 // One unusable zone invalidates the proposed four-zone calibration.
 await open();await draft([11,11,2,13]);await blocked();
 assert.match(await dialog.innerText(),/Z03/);
 await close();await tick();await check(factory);
 // A pending draft cannot survive a read error or a changed device.
 await open();await draft();assert(await save.isEnabled());
 s.eeprom={state:'io_error',id:'unread',a:'unread',b:'unread'};
 await tick();await blocked();await close();await check(null);
 s.eeprom=blank;s.instance++;await tick();await check(null);
 await open();await draft();assert(await save.isEnabled());
 s.instance++;await tick();await blocked();await close();await check(null);
 // A saved profile on a blank board needs an explicit choice after reload.
 await open();await draft();await apply();await check(custom);
 await reload();await check(null);
 await open();
 assert.match(await loc('#soilRecall').innerText(),/Coir/);
 await close();await tick();await check(null);
 await open();
 await loc('#soilRecall').click();await close();await tick();await check(custom);
 s.instance++;await tick();await check(null);
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1440,'de']]){
   await exercise(browser,width,lang);
   if(width<600)await checkBinding(browser,width,lang);
   if(width<600)await checkMainAndSoil(browser,width,lang);
   console.log('Sensor ports passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
