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
  await page.waitForFunction(()=>!sensorNameDraft||sensorNameDraft.changes.length>0);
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
  window.lateRead=previewSensorNames({size:text.length,arrayBuffer:()=>new Promise(resolve=>{
   window.releaseFile=()=>resolve(new TextEncoder().encode(text).buffer);
  })});
 },text);
 await load({...file,names:{[chip]:'Again'}});
 await page.evaluate(()=>{window.releaseFile();return window.lateRead;});
 assert.equal(await choices.count(),1);
 await choices.first().check();
 // Simulate another tab saving a name between review and confirmation.
 await page.evaluate(key=>localStorage.setItem(key,'Other tab'),prefix+chip);
 await page.evaluate(()=>applySensorNames());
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
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);console.log('Sensor name transfer passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
