// Local display names must never change a source binding or send a command.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const sensor='SHT4x@ch2/0x44',other='SHT4x@ch1/0x44',temperature='climate.temperature_c';
const physical=sensor+'|'+temperature,feed='mqtt/room1|light.lux';
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const de=lang==='de',errors=[],writes=[],core=d.cube_id;
 d.signals=[[temperature,'C',23],['climate.humidity_pct','%',56]].map(([id,unit,value])=>
  ({id,unit,value,source:sensor,age_ms:800,valid:true,quality:'OK'}));
 d.devices=[{source:sensor,type:'SHT4x',channel:2,address:68,ready:true,valid:true,signals:d.signals}];
 d.devices.push({...d.devices[0],source:other,channel:1,signals:d.signals.map(s=>({...s,source:other}))});
 d.time_synced=true;
 const input={source:'mqtt/room1',id:'room1',signal:'light.lux',unit:'lx',quality:'OK',value:0};
 d.mqtt={...d.mqtt,inputs_ok:true,connected:true,inputs:[input]};
 const history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,
  samples:[0,30000,60000].map(uptime_ms=>({uptime_ms,epoch_s:null})),
  series:[{kind:'sensor',source:sensor,signal:temperature,unit:'C',values:[22,22.5,23]},
   {kind:'sensor',source:input.source,signal:input.signal,unit:'lx',values:[1,3,0]}]};
 const page=await browser.newPage({viewport:{width,height:844},isMobile:true,hasTouch:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   writes.push(url.pathname);return route.abort();
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:history});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector);
 const open=async()=>{
  await page.goto('http://grova.test/');
  await page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy);
  await loc('#nav-sensors').click();
 };
 const edit=key=>loc('[data-name-source="'+key+'"]');
 const pin=key=>loc('[data-card-key="'+key+'"]').click();
 const card=source=>loc('[data-sensor-source="'+source+'"]');
 const dialog=loc('dialog:modal'),field=dialog.getByRole('textbox');
 const save=async()=>{
  await dialog.getByRole('button',{name:de?'Speichern':'Save',exact:true}).click();
  await dialog.waitFor({state:'detached'});
 };
 const fits=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 const labels=async(key,name,origin)=>{
  const option=await page.evaluate(k=>new Map(sensorOptions()).get(k),key);
  const trend=await loc('#trendSeries option[value="'+key+'"]').textContent();
  const title=await loc('#signals article h3').filter({hasText:name}).textContent();
  for(const label of [option,trend,title]){
   assert(label.includes(name),label);
   assert(label.includes(origin),label);
  }
 };
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await open();
 const name='Kräuter <b>Nord</b>',mqttName='M'.repeat(32);
 await pin(physical);await pin(feed);
 await edit(sensor).click();
 assert.match(await dialog.innerText(),de?/diesem Port/:/this port/);
 assert(await field.evaluate(n=>n===document.activeElement));
 await field.fill('  '+name+'  ');
 await refresh(page);
 assert.equal(await field.inputValue(),'  '+name+'  ');
 await fits();await field.press('Enter');
 await dialog.waitFor({state:'detached'});
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.nameSource),sensor);
 assert((await card(sensor).innerText()).includes(name));
 assert(!(await card(other).innerText()).includes(name));
 assert.match(await card(sensor).innerText(),/SHT4x.*0x44/);
 assert((await loc('#climateTemperatureSource option[value="'+sensor+'"]').textContent()).includes(name));
 await labels(physical,name,'SHT4x');
 await edit(feed).click();
 assert.match(await dialog.innerText(),/MQTT/);
 await field.fill(mqttName);await save();
 await labels(feed,mqttName,'room1');
 await fits();await loc('#nav-overview').click();await fits();
 await open();
 assert((await card(sensor).innerText()).includes(name));
 assert((await loc('#mqttSensorList').innerText()).includes(mqttName));
 // Port and address alone cannot transfer the name to a different model.
 const original=d.devices[0],replacement='SHT3x@ch2/0x44';
 d.signals=original.signals.map(s=>({...s,source:replacement}));
 d.devices[0]={...original,source:replacement,type:'SHT3x',signals:d.signals};
 await refresh(page);
 assert(!(await card(replacement).innerText()).includes(name));
 const pinned=loc('#signals article').filter({has:loc('h3').filter({hasText:name})});
 assert.equal(await pinned.locator('.metric').textContent(),'—');
 d.devices[0]=original;d.signals=original.signals;await refresh(page);
 assert((await card(sensor).innerText()).includes(name));
 // A reused MQTT ID must not inherit a previous measurement's name.
 await edit(feed).click();await field.fill('Draft');
 d.mqtt.inputs=[{...input,signal:'climate.humidity_pct',unit:'%'}];
 await refresh(page);await field.press('Enter');
 assert(await dialog.getByRole('alert').isVisible());
 await field.press('Escape');
 assert(!(await loc('#mqttSensorList').innerText()).includes(mqttName));
 d.mqtt.inputs=[input];await refresh(page);
 assert((await loc('#mqttSensorList').innerText()).includes(mqttName));
 // Do not save a draft if a different Core answers at the same address.
 await edit(sensor).click();await field.fill('Draft');
 d.cube_id='grova-core-111122223333';await refresh(page);
 await field.press('Enter');assert(await dialog.getByRole('alert').isVisible());
 await open();
 assert(!(await card(sensor).innerText()).includes(name));
 assert(!(await loc('#mqttSensorList').innerText()).includes(mqttName));
 d.cube_id=core;await open();await edit(sensor).click();
 assert.equal(await field.inputValue(),name);
 await field.fill('   ');await save();await open();
 assert(!(await card(sensor).innerText()).includes(name));
 await edit(sensor).click();
 await field.fill('X\u202eY');await field.press('Enter');
 assert.match(await dialog.getByRole('alert').innerText(),/32/);
 await field.fill('Draft');
 await page.evaluate(()=>{Storage.prototype.setItem=()=>{throw Error('full');};});
 await field.press('Enter');
 assert.match(await dialog.getByRole('alert').innerText(),/Browser|browser/);
 await field.press('Escape');
 assert(!(await card(sensor).innerText()).includes('Draft'));
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Local sensor names passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
