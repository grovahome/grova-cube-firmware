// Exercise the gateway's real offline descriptor through the dashboard file picker.
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const blank=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
const node='001122AA55FF',tool=path.resolve(__dirname,'../../tools/founder_sensor_node.py');
const describe=(signal,cube=blank.cube_id)=>execFileSync(process.env.PYTHON||'python',
 ['-S',tool,'describe',cube,node,signal],{encoding:'utf8'});
const signals=['climate.temperature_c','climate.humidity_pct','climate.pressure_hpa','climate.co2_ppm',
 'light.lux','light.uv_index','distance.mm'];
const files=signals.map(signal=>describe(signal)),distance=files.at(-1);
const wrongCore=describe('distance.mm','grova-core-111122223333');

async function exercise(browser,width,lang){
 const d=structuredClone(blank),de=lang==='de',errors=[],writes=[];
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[]};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   const data=req.postDataJSON();
   writes.push([req.method(),url.pathname,data]);
   if(data?.cmd==='set_mqtt_inputs')d.mqtt.inputs=data.inputs;
   return route.fulfill({json:{ok:true}});
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector);
 const id=loc('#mqttInputId'),signal=loc('#mqttInputSignal'),add=loc('#addMqttInput');
 const review=loc('#mqttSensorReview'),hint=loc('#mqttInputHint'),example=loc('#mqttInputExample');
 const load=async(text,result)=>{
  await loc('#mqttSensorFile').setInputFiles({name:'sensor.json',mimeType:'application/json',buffer:Buffer.from(text)});
  await review.filter({hasText:result}).waitFor();
 };
 const idle=()=>page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy);
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');await idle();
 await loc('#nav-sensors').click();
 // Inspect synchronously before the deferred details toggle can fill the form.
 const opened=await page.evaluate(()=>{
  el('addMqttSensor').click();
  return el('mqttInputs').open&&document.activeElement===el('mqttInputId')&&
   !el('openMqttSensor').disabled&&!!el('mqttInputStatus').textContent;
 });
 assert(opened);
 const open=loc('#openMqttSensor');
 assert(await open.isVisible());assert(await open.isEnabled());
 d.mqtt.inputs_ok=false;await refresh(page);
 assert(await open.isDisabled());assert(await add.isDisabled());
 d.mqtt.inputs_ok=true;await refresh(page);
 assert(await open.isEnabled());
 await id.fill('room/1');
 assert(await add.isDisabled());assert.match(await hint.innerText(),de?/Kleinbuchstaben/:/lowercase/);
 const recognized=de?/001122AA55FF erkannt/:/001122AA55FF recognized/;
 for(const text of files){
  const desc=JSON.parse(text);
  await load(text,recognized);
  assert.equal(await id.inputValue(),desc.input_id);
  assert.equal(await signal.inputValue(),desc.signal);
  assert.equal(await loc('#mqttInputSource').innerText(),'mqtt/'+desc.input_id);
  assert.equal(await loc('#mqttInputTopic').innerText(),desc.topic);
  const payload=JSON.parse(await loc('#mqttInputPayload').innerText());
  assert.equal(payload.unit,desc.unit);
  assert(payload.value>=desc.minimum&&payload.value<=desc.maximum);
  assert(await add.isEnabled());
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 }
 const invalid=de?/keine gültige Sensorbeschreibung/:/not contain a valid sensor description/;
 const desc=JSON.parse(distance);
 const badFields=[{v:2},{unit:'cm'},{minimum:-1},{maximum:100001},{signal:'other'},{input_id:'test'},
  {timeout_ms:20000},{min_publish_interval_ms:1},{topic:desc.topic+'x'},{extra:'x'}];
 for(const [text,message] of [[wrongCore,de?/anderen Core/:/different Core/],
  ...badFields.map(fields=>[JSON.stringify({...desc,...fields}),invalid]),
  [distance.replace('{','{"unit":"cm",'),invalid],[Buffer.from([0xff]),invalid],[distance.padEnd(2049),'2 KiB']]){
  await load(text,message);
  assert.equal(await id.inputValue(),desc.input_id);assert.equal(await signal.inputValue(),desc.signal);
  assert(await add.isDisabled());assert(await example.isHidden());
 }
 // Hold the read open until an edit or a new boot session supersedes the file.
 const startRead=()=>page.evaluate(text=>{
  const file={size:text.length,arrayBuffer:()=>new Promise(resolve=>{
   window.releaseRead=()=>resolve(new TextEncoder().encode(text).buffer);
  })};
  window.readDone=readMqttSensor(file);
 },distance);
 const finishRead=()=>page.evaluate(()=>{window.releaseRead();return window.readDone;});
 await startRead();await load(files[0],recognized);await finishRead();
 assert.equal(await signal.inputValue(),signals[0]);
 await startRead();await id.fill('manual');await finishRead();
 assert.equal(await id.inputValue(),'manual');assert(await review.isHidden());assert(await add.isEnabled());
 await startRead();d.boot_session_id='1111222233334444';await refresh(page);await finishRead();
 assert.equal(await id.inputValue(),'manual');assert(await add.isDisabled());
 assert.match(await review.innerText(),de?/geändert/:/changed/);

 await load(distance,recognized);
 const binding={id:desc.input_id,signal:desc.signal},existing={id:'room',signal:'light.lux'};
 const full=['a','b','c','d'].map(id=>({...existing,id}));
 for(const [inputs,message] of [[[binding],de?/bereits eingerichtet/:/already configured/],
  [[{...binding,signal:'light.lux'}],de?/anderen Messgröße/:/another measurement/],
  [full,de?/vier Eingänge/:/four inputs/]]){
  d.mqtt.inputs=inputs;await refresh(page);
  assert.match(await hint.innerText(),message);assert(await hint.isVisible());assert(await add.isDisabled());
 }
 d.mqtt.inputs=[existing];await refresh(page);
 assert(await hint.isHidden());assert(await add.isEnabled());assert.deepEqual(writes,[]);
 await add.click();await idle();
 assert.deepEqual(writes,[['POST','/api/v1/control',{cmd:'set_mqtt_inputs',expected_inputs:[existing],inputs:[existing,binding]}]]);
 assert(await add.isDisabled());assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('MQTT sensor files passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
