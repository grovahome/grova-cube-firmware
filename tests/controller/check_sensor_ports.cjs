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
 let role;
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
 assert.match(await advice(second.source).innerText(),de?/Seriennummern/:/serial numbers/);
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
 assert(await page.locator('#sensorExpert').evaluate(node=>node.open));
 const reference=page.locator('#sensorReference > summary');
 assert(await reference.evaluate(node=>node===document.activeElement&&node.parentElement.open));
 await reference.click();await page.locator('#sensorExpert > summary').click();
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
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1440,'de']]){
   await exercise(browser,width,lang);console.log('Sensor ports passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
