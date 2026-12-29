// Display names travel between two browser profiles. The Core is read-only throughout.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip='SHT4x@ch2/0x44',blocked='SHT4x@ch1/0x44',feed='mqtt/room1|light.lux';
const names={[chip]:'Nord: "A" <b>Nord</b>',[feed]:'L'.repeat(32)};
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),de=lang==='de',writes=[],errors=[];
 const prefix='grova.sensor-name.v1:'+d.cube_id+':';
 const reading={source:chip,id:'climate.temperature_c',unit:'C',age_ms:42,value:23,valid:true,quality:'OK'};
 d.devices=[{source:chip,type:'SHT4x',channel:2,address:68,ready:true,valid:true,signals:[reading]},
  {source:blocked,type:'SHT4x',channel:1,address:68,ready:true,valid:false,binding_required:true,signals:[]}];
 d.signals=[reading];d.time_synced=true;
 const input={source:'mqtt/room1',id:'room1',signal:'light.lux',unit:'lx',quality:'OK',value:0};
 d.mqtt={...d.mqtt,inputs_ok:true,connected:true,inputs:[input]};
 async function open(entries){
  const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
  page.setDefaultTimeout(6000);
  page.on('pageerror',e=>errors.push(e.message));
  await page.route('**/*',route=>{
   const req=route.request(),url=new URL(req.url());
   if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
   if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
   if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
   if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
   return route.fulfill({status:404,json:{}});
  });
  await page.addInitScript(({prefix,entries,lang})=>{
   localStorage.setItem('grova.uiLanguage',lang);
   for(const [id,value] of Object.entries(entries))localStorage.setItem(prefix+id,value);
  },{prefix,entries,lang});
  await page.goto('http://grova.test/');
  await page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy);
  await page.locator('#nav-sensors').click();
  await page.locator('#sensorNameBackup summary').click();
  await page.locator('#openSensorNames:enabled').waitFor();
  return page;
 }
 const sender=await open({...names,[blocked]:'Blocked','mqtt/room1|distance.mm':'Reused','other':'Other'});
 const [download]=await Promise.all([sender.waitForEvent('download'),sender.locator('#downloadSensorNames').click()]);
 const text=fs.readFileSync(await download.path(),'utf8'),file=JSON.parse(text);
 assert.deepEqual(file,{format:'grova-sensor-names',version:1,cube_id:d.cube_id,names});
 await sender.close();

 const page=await open({[chip]:'Old',[blocked]:'Keep'}),loc=selector=>page.locator(selector);
 const apply=loc('#applySensorNames'),notice=loc('#sensorNameNotice'),choices=loc('#sensorNameChoices input');
 const read=id=>page.evaluate(key=>localStorage.getItem(key),prefix+id);
 const load=async content=>{
  const buffer=Buffer.from(typeof content==='object'&&!Buffer.isBuffer(content)?JSON.stringify(content):content);
  await loc('#sensorNameFile').setInputFiles({name:'names.json',mimeType:'application/json',buffer});
  await page.waitForFunction(()=>!sensorSettingsDraft||sensorSettingsDraft.changes.length>0);
 };
 const invalid=de?/Ungültige Sicherung/:/Invalid sensor name/;
 for(const [bad,message] of [[{...file,cube_id:'grova-core-111122223333'},de?/anderen Core/:/different Core/],
   [text.padEnd(32769),/32 KiB/],[Buffer.from([0xff]),invalid],[{...file,names:{[chip]:''}},invalid],
   [{...file,names:{[chip]:'A\u202eB'}},invalid],[{...file,names:{[chip]:'N'.repeat(33)}},invalid],
   [text.replace('{','{"version":1,'),invalid],[{...file,extra:1},invalid]]){
  await load(bad);assert.match(await notice.innerText(),message);
  assert(await apply.isDisabled());assert.equal(await read(chip),'Old');
 }
 await load({...file,names:{...names,[blocked]:'New',[chip.replace('SHT4x','SHT3x')]:'Wrong','mqtt/room1|distance.mm':'Wrong'}});
 assert.match(await notice.innerText(),/\(3\)/);assert.equal(await choices.count(),2);
 assert.equal(await loc('#sensorNameChoices b').count(),0);
 assert(!(await choices.first().isChecked()));assert(await choices.last().isChecked());
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await refresh(page);assert(await apply.isEnabled());assert.equal(await read(feed),null);
 await choices.first().check();await refresh(page);assert(await choices.first().isChecked());
 // Reusing an input for another measurement invalidates the entire review.
 d.mqtt.inputs=[{...input,signal:'distance.mm',unit:'mm'}];await refresh(page);
 assert(await apply.isDisabled());assert.equal(await read(chip),'Old');
 d.mqtt.inputs=[input];await refresh(page);
 // A newer choice must win even if a previous read completes later.
 await page.evaluate(text=>{
  window.lateRead=previewSensorSettings({size:text.length,arrayBuffer:()=>new Promise(resolve=>{
   window.releaseFile=()=>resolve(new TextEncoder().encode(text).buffer);
  })});
 },text);
 await load({...file,names:{[chip]:'Again'}});
 await page.evaluate(()=>{window.releaseFile();return window.lateRead;});
 assert.equal(await choices.count(),1);
 await choices.first().check();
 // Simulate another tab saving a name between review and confirmation.
 await page.evaluate(key=>localStorage.setItem(key,'Other tab'),prefix+chip);
 await page.evaluate(()=>applySensorSettings());
 assert.equal(await read(chip),'Other tab');assert(await apply.isDisabled());
 await page.evaluate(key=>localStorage.setItem(key,'Old'),prefix+chip);
 await load(file);await choices.first().check();
 await page.evaluate(()=>{
  const set=Storage.prototype.setItem;
  Storage.prototype.setItem=function(key,value){
   if(key.endsWith('mqtt/room1|light.lux')){Storage.prototype.setItem=set;throw Error('full');}
   set.call(this,key,value);
  };
 });
 await apply.click();assert.match(await notice.innerText(),/Browser|browser/);
 assert.equal(await read(chip),'Old');assert.equal(await read(feed),null);
 await load(file);await apply.click();
 assert.equal(await read(chip),'Old');assert.equal(await read(feed),names[feed]);
 assert.equal(await read(blocked),'Keep');
 assert((await loc('#mqttSensorList').innerText()).includes(names[feed]));
 await load(file);assert.equal(await choices.count(),1);assert(await apply.isDisabled());
 await choices.first().check();await apply.click();
 assert.equal(await read(chip),names[chip]);
 assert((await loc('#sensorList').innerText()).includes(names[chip]));
 await load(file);assert.match(await notice.innerText(),de?/bereits überein/:/already match/);
 await load({...file,names:{[chip]:'Again'}});
 d.boot_session_id='deafdeafdeafdeaf';await refresh(page);
 assert(await apply.isDisabled());assert.equal(await read(chip),names[chip]);
 // Calibration is a separate, opt-in file. Only current distance sources
 // can transfer settings, even when a stale or blocked port has a saved key.
 const tank='VL53L0X@ch6/0x29',other='VL53L0X@ch5/0x29',remote='mqtt/depth';
 function probe(source,channel){
  const sample={source,id:'distance.mm',unit:'mm',age_ms:200,value:650,valid:true,quality:'OK'};
  return {source,type:'VL53L0X',channel,address:41,ready:true,valid:true,signals:[sample]};
 }
 const device=probe(tank,6),spare=probe(other,5);
 d.devices.push(device,spare);
 const external={...input,source:remote,id:'depth',signal:'distance.mm',unit:'mm',value:3000,age_upper_bound_ms:200};
 d.mqtt.inputs.push(external);
 const config={empty:800,full:200,minimum:null,lowPercent:25,capacityLitres:20};
 const previous={empty:1000,full:150,minimum:250};
 const gateway={empty:null,full:null,minimum:4000};
 const distanceKey=id=>'grova.distance-monitor.v1:'+d.cube_id+':'+id+'|distance.mm';
 const store=(tab,id,value)=>tab.evaluate(([key,value])=>localStorage.setItem(key,JSON.stringify(value)),[distanceKey(id),value]);
 const readTank=id=>page.evaluate(key=>JSON.parse(localStorage.getItem(key)),distanceKey(id));
 const source=await open({});
 await store(source,tank,config);await store(source,other,previous);await store(source,remote,gateway);
 spare.binding_required=true;await refresh(source);
 const exportTanks=source.locator('#downloadDistanceSettings');
 const [tankFile]=await Promise.all([source.waitForEvent('download'),exportTanks.click()]);
 const settings=JSON.parse(fs.readFileSync(await tankFile.path(),'utf8'));
 assert.deepEqual(settings,{format:'grova-distance-monitors',version:1,cube_id:d.cube_id,monitors:{[tank]:config,[remote]:gateway}});
 await source.close();
 await refresh(page);
 const changed=value=>({...settings,monitors:{[tank]:value}});
 for(const edit of [{empty:2001},{full:29},{empty:200},{capacityLitres:0},{minimum:'500'},
   {extra:1},{lowPercent:101},{full:null,empty:null},{minimum:undefined}]){
  await load(changed({...config,...edit}));
  assert.match(await notice.innerText(),invalid);assert(await apply.isDisabled());
 }
 await load(JSON.stringify(settings).replace('"full":200','"full":100,"full":200'));
 assert.match(await notice.innerText(),invalid);
 await load({...settings,cube_id:'grova-core-111122223333'});
 assert.match(await notice.innerText(),de?/anderen Core/:/different Core/);
 await load(changed(gateway));assert.match(await notice.innerText(),invalid);
 await load({...settings,monitors:{[other]:previous}});
 assert.match(await notice.innerText(),/\(1\)/);
 assert.equal(await readTank(tank),null);
 await load(settings);
 assert.equal(await choices.count(),2);assert(await apply.isDisabled());
 assert.match(await loc('#sensorNameChoices').innerText(),/800 mm.*200 mm.*25 %.*20 L/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await choices.first().check();
 device.signals[0].age_ms=10000;await refresh(page);
 assert(await apply.isDisabled());assert.equal(await readTank(tank),null);
 device.signals[0].age_ms=0;await refresh(page);
 await load(settings);await choices.first().check();
 await store(page,tank,previous);await page.evaluate(()=>applySensorSettings());
 assert(await apply.isDisabled());assert.deepEqual(await readTank(tank),previous);
 await load(settings);
 assert.match(await loc('#sensorNameChoices').innerText(),/250 mm.*→.*800 mm/);
 assert(await apply.isDisabled());await choices.first().check();await apply.click();
 assert.deepEqual(await readTank(tank),config);assert.equal(await readTank(remote),null);
 assert.match(await loc('#sensorCard [data-distance-source="'+tank+'"]').innerText(),/25 %.*5 L/);
 await load(settings);assert.equal(await choices.count(),1);await choices.first().check();
 external.signal='light.lux';external.unit='lx';await refresh(page);
 assert(await apply.isDisabled());assert.equal(await readTank(remote),null);
 external.signal='distance.mm';external.unit='mm';await refresh(page);
 await load(settings);await choices.first().check();await apply.click();
 assert.deepEqual(await readTank(remote),gateway);
 await load(settings);assert.match(await notice.innerText(),de?/bereits überein/:/already match/);
 assert.equal(await read(chip),names[chip]);
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);console.log('Sensor name and distance transfer passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
