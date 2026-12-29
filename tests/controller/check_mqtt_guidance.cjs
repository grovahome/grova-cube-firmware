// Inspect live external readings and gateway examples without writing or contacting a broker.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
async function exercise(browser,width,lang){
 const de=lang==='de',d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const input={id:'room',source:'mqtt/room',signal:'climate.humidity_pct',quality:'OK',unit:'%',value:0,age_upper_bound_ms:1231};
 const second={id:'yard',source:'mqtt/yard',signal:'distance.mm',quality:'MISSING',unit:'mm',value:null};
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[input,second]};
 d.time_synced=true;
 Object.assign(d.fan_ports[0],{enabled:true,mode:'automatic',name:'Supply',
  automation:{fallback_percent:30,rules:[{source:input.source,signal:input.signal,direction:'lower',target:40,band:1}]}});
 d.virtual_sensors.items=[{id:1,name:'Shelf',source:'virtual/1312111017161514/1',signals:[],
  temperature_source:'SHT4x@ch0/0x44',humidity_source:input.source}];
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 const writes=[],errors=[],loc=selector=>page.locator(selector);
 let role;
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   writes.push(url.pathname);return route.abort();
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
 await loc('#nav-sensors').click();await loc('#addMqttSensor').click();
 const draft=loc('#mqttInputId'),settings=loc('#mqttInputList');
 await draft.fill('draft');
 await loc('#mqttInputSignal').selectOption('light.lux');
 assert.match(await settings.innerText(),/0 %/);
 await loc('#nav-sensors').click();
 const row=loc('#mqttSensorList article'),room=row.first(),yard=row.last();
 assert.equal(await row.count(),2);
 assert.match(await room.innerText(),de?/0 %.*empfangen.*höchstens 1,24 s.*Supply.*Shelf/s:/0 %.*received.*At most 1\.24 s.*Supply.*Shelf/s);
 assert.match(await yard.innerText(),de?/Topic, Einheit und Messzeit/:/topic, unit and measurement time/);
 await yard.locator('summary').click();
 const topic=yard.locator('pre').first(),sample=yard.locator('pre').last();
 assert.equal(await topic.innerText(),'grova/v1/cubes/'+d.cube_id+'/input/yard');
 const payload=JSON.parse(await sample.innerText());
 assert.equal(payload.unit,'mm');assert(payload.epoch_s<1800000000&&Number.isFinite(payload.value));
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await topic.evaluate(n=>window.reviewNode=n);
 d.fan_ports[0].mode='manual';
 const checkHidden=async expected=>{
  await refresh(page);
  assert.match(await room.innerText(),expected);
  assert.doesNotMatch(await room.innerText(),/0 %|Supply/);
  assert.doesNotMatch(await settings.textContent(),/0 %/);
  assert(await topic.isVisible()&&await topic.evaluate(n=>n===window.reviewNode));
 };
 // A paused poll cannot extend the last gateway reading. The settings and
 // sensor list must expire it together without discarding the input draft.
 await page.waitForFunction(()=>{
  if(statusBusy)return false;
  statusBusy=true;
  setupReceivedAt=performance.now();
  state.mqtt.inputs[0].age_upper_bound_ms=9950;
  renderMqttInputs();
  return true;
 });
 await room.filter({hasText:de?/veraltet/:/stale/}).waitFor({timeout:2200});
 assert.doesNotMatch(await settings.textContent(),/0 %/);
 assert.equal(await draft.inputValue(),'draft');
 await page.evaluate(()=>{statusBusy=false;});
 d.mqtt.connected=false;
 await checkHidden(/MQTT[- ]broker/i);
 d.mqtt.connected=true;d.time_synced=false;
 await checkHidden(de?/Uhrzeit/:/clock/);
 d.time_synced=true;input.quality='STALE';
 await checkHidden(de?/veraltet.*regelmäßig/s:/stale.*regularly/s);
 input.quality='OK';input.age_upper_bound_ms=10000;
 await checkHidden(de?/veraltet/:/stale/);
 input.age_upper_bound_ms=1000;input.unit='mm';
 await checkHidden(de?/Einheit/:/unit/);
 input.unit='%';delete input.age_upper_bound_ms;
 await refresh(page);
 assert.match(await room.innerText(),/0 %/);assert.doesNotMatch(await room.innerText(),/höchstens|At most/);
 assert.equal(await draft.inputValue(),'draft');assert.equal(await loc('#mqttInputSignal').inputValue(),'light.lux');
 Object.assign(second,{signal:'light.uv_index',unit:'index'});
 await refresh(page);assert(await topic.isHidden());await yard.locator('summary').click();
 assert.equal(JSON.parse(await sample.innerText()).unit,'index');
 d.mqtt.inputs_ok=false;await refresh(page);
 assert.equal(await row.locator('details').count(),0);
 assert.doesNotMatch(await room.innerText(),/0 %/);assert.doesNotMatch(await settings.textContent(),/0 %/);
 d.mqtt.inputs_ok=true;await refresh(page);
 assert(await page.evaluate(()=>{
  setupReceivedAt=performance.now()-10000;updateOnboarding();
  return el('mqttSensorPanel').hidden&&el('mqttInputList').hidden&&el('mqttInputExample').hidden;
 }));
 role='admin';await refresh(page);
 assert.equal(await row.count(),0);assert.doesNotMatch(await settings.textContent(),/0 %/);
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('MQTT sensor guidance passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
