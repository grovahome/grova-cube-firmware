// Exercise the shipped rule editor with unpaired and paired status responses.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip={source:'SHT4x@ch1/0x44',type:'SHT4x',address:68,channel:1,ready:true,valid:true,
 signals:[{id:'climate.temperature_c',valid:true,quality:'OK',unit:'C',value:22,age_ms:45}]};
const input={id:'garden',source:'mqtt/garden',signal:'climate.humidity_pct',quality:'OK',unit:'%',value:0,age_upper_bound_ms:1234};
const physical=chip.source+'|'+chip.signals[0].id,external=input.source+'|'+input.signal;
async function exercise(browser,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[];
 d.devices=[chip];d.time_synced=true;
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[input]};
 let role;
 const page=await browser.newPage();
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
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
 const freshRule=()=>page.evaluate(()=>{
  const host=document.createElement('div');
  makeSensorEditor(host,'test',{connection:'pwm'});
  host.querySelector('#test_sensor_add').click();
  const select=host.querySelector('.rule-source');
  return {value:select.value,options:[...select.options].map(o=>o.value)};
 });
 assert.equal((await freshRule()).value,physical);
 // A live zero reading beats a stale, missing, blocked or malformed local reading.
 for(const change of [{binding_required:true},{ready:false},{valid:false},{age_ms:10000},
  ...[{valid:false},{quality:'STALE'},{value:null},{unit:'mm'},{age_ms:-1},{age_ms:10000}]
   .map(delta=>({signals:[{...chip.signals[0],...delta}]}))]){
  d.devices=[{...chip,...change}];await refresh(page);
  assert.equal((await freshRule()).value,external,JSON.stringify(change));
 }
 d.devices=[];
 for(const mqtt of [{connected:false},{inputs_ok:false},
  ...[{quality:'STALE'},{value:null},{unit:'mm'},{source:'mqtt/other'},{age_upper_bound_ms:10000}]
   .map(delta=>({inputs:[{...input,...delta}]}))]){
  d.mqtt={connected:true,inputs_ok:true,inputs:[input],...mqtt};await refresh(page);
  assert.equal((await freshRule()).value,'',JSON.stringify(mqtt));
 }
 d.mqtt.inputs=[input];d.time_synced=false;await refresh(page);
 assert.equal((await freshRule()).value,'');
 // A new reading must not retarget an open draft, even if it is still blank.
 await page.evaluate(input=>{
  const host=document.createElement('div');document.body.append(host);
  const existing={source:input.source,signal:input.signal,target:50};
  window.sourceEditor=makeSensorEditor(host,'stored',{connection:'pwm'},{rules:[existing]});
  window.emptyEditor=makeSensorEditor(host,'draft',{connection:'pwm'});
  host.querySelector('#draft_sensor_add').click();
 },input);
 const draft=page.locator('#draft_sensor_rules .rule-source');
 const stored=page.locator('#stored_sensor_rules .rule-source');
 assert.match(await stored.locator('option:checked').innerText(),lang==='de'?/kein gültiger Wert/:/no valid reading/);
 d.time_synced=true;await refresh(page);
 assert.equal(await draft.inputValue(),'');
 assert.equal(await stored.inputValue(),external);
 assert.equal((await freshRule()).value,external);
 // Time also passes between status responses. Both values were live when received.
 await page.evaluate(chip=>{
  state.devices=[chip];
  state.devices[0].signals[0].age_ms=9800;
  state.mqtt.inputs[0].age_upper_bound_ms=9800;
  setupReceivedAt=performance.now()-500;
  refreshSensorOptions();
 },chip);
 assert.equal((await freshRule()).value,'');
 assert.equal(await stored.inputValue(),external);
 assert.match(await stored.locator('option:checked').innerText(),lang==='de'?/kein gültiger Wert/:/no valid reading/);
 // A paired Core can retain earlier MQTT bindings but never receives these inputs.
 role='admin';d.devices=[chip];await refresh(page);
 assert.deepEqual(await freshRule(),{value:physical,options:[physical]});
 assert.equal(await draft.inputValue(),'');
 assert.equal(await stored.inputValue(),external);
 assert.match(await stored.locator('option:checked').innerText(),lang==='de'?/Nicht verbunden/:/Disconnected/);
 const rule=await page.evaluate(()=>window.sourceEditor.read().rules[0]);
 assert.equal(rule.source,input.source);assert.equal(rule.signal,input.signal);assert.equal(rule.target,50);
 d.devices=[];await refresh(page);
 assert.deepEqual(await freshRule(),{value:'',options:['']});
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const lang of ['de','en']){
   await exercise(browser,lang);
   console.log('Rule source availability and stable assignments passed',lang);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
