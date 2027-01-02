// Physical setup is a local layout operation, even when the Core allows writes.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
function sensor(type,address,channel,measurements){
 const source=type+'@ch'+channel+'/0x'+address.toString(16).toUpperCase();
 const signals=measurements.map(([id,unit,value])=>({source,id,unit,value,quality:'OK',valid:true,age_ms:50}));
 return {source,type,address,channel,valid:true,ready:true,age_ms:50,signals};
}
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const air=sensor('SHT4x',68,3,[['climate.temperature_c','C',23.5],['climate.humidity_pct','%',60]]);
 const light=sensor('VEML7700',16,1,[['light.lux','lx',640]]);
 const tank=sensor('VL53L0X',41,6,[['distance.mm','mm',500]]);
 d.devices=[tank,light,air];
 d.signals=d.devices.flatMap(item=>item.signals);
 const keys=[air,light,tank].flatMap(item=>item.signals.map(s=>s.source+'|'+s.id));
 const errors=[],writes=[],de=lang==='de';
 let role='';
 const page=await browser.newPage({viewport:{width,height:844},isMobile:width<600,hasTouch:width<600});
 page.setDefaultTimeout(7000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 await page.addInitScript(lang=>{
  localStorage.setItem('grova.uiLanguage',lang);
  const set=Storage.prototype.setItem;
  window.layoutSaves=0;
  Storage.prototype.setItem=function(key,value){
   if(key.startsWith('grova.dashboard.hidden-signals.'))window.layoutSaves++;
   return set.call(this,key,value);
  };
 },lang);
 const loc=s=>page.locator(s),click=s=>loc(s).click();
 const fit=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth&&
  (!el('sensorPlan').open||el('sensorPlan').scrollWidth<=el('sensorPlan').clientWidth)));
 const layout=()=>page.evaluate(()=>dashboardCardLayout());
 const count=()=>page.evaluate(()=>window.layoutSaves);
 const checked=()=>loc('#planRows input:checked').evaluateAll(items=>items.map(item=>item.value));
 const profile=id=>loc('#planProfile').selectOption(id);
 const apply=loc('#planApply'),search=loc('#planSearch'),values=loc('#planRows .plan-value');
 const matches=()=>loc('#planRows input:visible').evaluateAll(items=>items.map(item=>item.value));
 await page.goto('http://grova.test/');
 await loc('#quickApply').waitFor();
 assert.equal(await loc('#quickSensors .row').count(),3);
 assert.match(await loc('#quickSensors').innerText(),/SHT4x.*VEML7700.*VL53L0X/s);
 await fit();await click('#quickPlan [data-ui=planEdit]');
 assert.deepEqual(await checked(),keys);
 await fit();
 assert.deepEqual(await values.allTextContents(),[de?'23,5 °C':'23.5 °C','60 %','640 lx','500 mm']);
 await search.fill('sht41 port 3 0x44 temp');await fit();
 assert.deepEqual(await matches(),[keys[0]]);
 assert.deepEqual(await checked(),keys); // Typing does not discard the remaining choices.
 assert(await apply.isDisabled());
 assert.match(await loc('#planNotice').innerText(),/3/);
 await search.fill('SHT41 port 1');
 assert.deepEqual(await matches(),[]);assert(await loc('#planOnly').isDisabled());
 await search.fill('Port 6 mm');
 await click('#planOnly');
 assert.deepEqual(await checked(),[keys[3]]);
 assert.equal(await loc('#planProfile').inputValue(),'custom');
 assert.equal(await search.inputValue(),'');assert(await apply.isEnabled());
 await profile('climate');assert.deepEqual(await checked(),keys.slice(0,2));
 await profile('light');assert.deepEqual(await checked(),[keys[2]]);
 await profile('distance');assert.deepEqual(await checked(),[keys[3]]);
 await loc('#planRows input:checked').uncheck();assert(await apply.isDisabled());
 await profile('all');
 await loc('#planRows input').first().uncheck();
 // Reordering the bus response or updating values must leave the draft alone.
 d.devices.reverse();air.signals[0].value++;
 await search.fill('SHT4x');
 await refresh(page);assert.deepEqual(await checked(),keys.slice(1));
 assert.equal(await values.first().textContent(),de?'24,5 °C':'24.5 °C');
 assert.equal(await search.inputValue(),'SHT4x');
 await click('#planClear');assert(await apply.isEnabled());
 await page.keyboard.press('Escape');assert.equal(await count(),0);
 await click('#quickApply');
 await loc('#planDone').waitFor();await fit();
 const pinned=await layout();
 assert.deepEqual(pinned.sourceCards,keys);assert.deepEqual(pinned.order,keys);
 assert.equal(await count(),1);
 assert.equal(await loc('#signals article').count(),4);
 await click('#planTanks button');
 assert.equal(await loc('#distance-empty').inputValue(),'');
 await page.keyboard.press('Escape');await click('#planDone');
 await page.reload();await loc('#setupIntro').waitFor();
 assert(await loc('#quickApply').isHidden());assert.deepEqual(await layout(),pinned);
 await click('#nav-sensors');
 assert(await loc('#sensorReference summary').isHidden());
 await click('#sensorExpert > summary');
 assert(await loc('#sensorReference summary').isVisible());
 await click('#openSensorPlan');await profile('distance');
 const oldBoot=d.boot_session_id;
 d.boot_session_id='1234567890abcdef';await refresh(page);
 assert(await apply.isDisabled());await click('#planRefresh');
 assert(await apply.isEnabled());assert.equal(await count(),0);
 // A blocked chip cannot supply a reading even with plausible numeric data.
 tank.binding_required=true;await refresh(page);
 assert.deepEqual(await values.allTextContents(),['—','—','—','—']);
 assert(await apply.isDisabled());await click('#planRefresh');
 assert.deepEqual(await checked(),keys.slice(0,3));
 assert.equal(await loc('#planProfile option[value="distance"]').count(),0);
 await click('#planClose');await click('#nav-overview');
 await loc('#planPartial').waitFor();
 assert(await loc('#quickApply').isHidden());
 await click('#planPartial button');await apply.click();
 assert(await loc('#planTanks').isHidden());await click('#planDone');
 assert.deepEqual(await layout(),pinned);
 tank.binding_required=false;d.boot_session_id=oldBoot;
 const second=sensor('SHT4x',68,7,[['climate.temperature_c','C',23.5],['climate.humidity_pct','%',60]]);
 d.devices.push(second);await refresh(page);
 await click('#nav-sensors');await click('#openSensorPlan');
 // Undo restores the exact prior card order and source selection.
 await search.fill('SHT41 Anschluss 7');await click('#planOnly');
 assert.equal((await checked()).length,2);
 await loc('#planFirst').check();
 await apply.click();
 assert.equal((await layout()).sourceCards.length,6);
 await click('#planUndo');
 assert.deepEqual(await layout(),pinned);
 assert(await loc('#planUndo').isHidden());
 await click('#planDone');
 await page.reload();await loc('#setupIntro').waitFor();assert.deepEqual(await layout(),pinned);
 await click('#nav-sensors');await click('#openSensorPlan');await profile('climate');
 assert.equal((await checked()).length,4);
 assert.equal(await loc('#planFirst').isChecked(),false);
 second.signals[0].age_ms=10000;await refresh(page);
 assert(await apply.isDisabled());await click('#planRefresh');
 await profile('climate');assert.equal((await checked()).length,3);
 // If a sample expires during the last click it must not partially commit.
 const before=await count();
 await page.evaluate(()=>{
  state.devices.find(s=>s.channel===7).signals[1].age_ms=10000;
  el('planApply').click();
 });
 assert.equal(await count(),before);assert.deepEqual(await layout(),pinned);
 await refresh(page);await click('#planRefresh');
 role='viewer';await refresh(page);
 assert(await apply.isDisabled());await click('#planRefresh');await profile('light');
 await apply.click();await click('#planDone');
 assert.deepEqual(await layout(),pinned);
 // Undo cannot overwrite a more recent tab, even before a storage event.
 await click('#nav-sensors');await click('#openSensorPlan');await apply.click();
 const writesBeforeUndo=await count();
 await page.evaluate(()=>{localStorage.setItem(dashboardCardsStorageKey(state.cube_id),'[]');el('planUndo').click();});
 assert.equal(await count(),writesBeforeUndo+1);
 assert.equal(await page.evaluate(()=>localStorage.getItem(dashboardCardsStorageKey(state.cube_id))),'[]');
 assert.match(await loc('#planNotice').innerText(),de?/anderen Tab/:/another tab/);
 await click('#planDone');
 // Another tab's newer layout wins. No saving to the device or silent overwrite.
 await click('#nav-sensors');await click('#openSensorPlan');
 await page.evaluate(()=>{localStorage.setItem(dashboardCardsStorageKey(state.cube_id),'[]');el('planApply').click();});
 assert(await apply.isDisabled());assert.match(await loc('#planNotice').innerText(),de?/anderen Tab/:/another tab/);
 await fit();
 if(width===1280){
  // Use the installed catalogue, selecting the richest driver at shared
  // addresses. Eight ports then exercise every source with no collisions.
  const models=JSON.parse(require('node:child_process').execFileSync('python',['-c',
   'import json; from sensor_inventory import MODELS; print(json.dumps(MODELS))'],
   {cwd:require('node:path').resolve(__dirname,'../../tools'),encoding:'utf8'}));
  const quantities=await page.evaluate(()=>physicalSignals);
  const byAddress=new Map();
  for(const [type,[addresses,ids]] of Object.entries(models))for(const address of addresses){
   if((byAddress.get(address)?.ids.length||0)<ids.length)byAddress.set(address,{type,ids});
  }
  d.devices=[];
  for(let port=0;port<8;port++)for(const [address,{type,ids}] of byAddress){
   d.devices.push(sensor(type,address,port,ids.map(id=>[id,quantities[id].unit,quantities[id].example])));
  }
  const samples=d.devices.flatMap(item=>item.signals);
  d.signals=[...new Map(samples.map(s=>[s.id,s])).values()];
  await page.reload();await loc('#setupIntro').waitFor();
  assert(await loc('#quickApply').isHidden()); // Require review for larger inventories.
  await click('#quickPlan [data-ui=planEdit]');
  assert.equal((await checked()).length,samples.length);
  await search.fill('Port 7');
  const found=await matches();
  assert.equal(found.length,samples.length/8);assert(found.every(key=>key.includes('@ch7/')));
  await click('#planClear');
  assert.equal((await checked()).length,samples.length);
  await fit();await apply.click();await click('#planDone');
  const saved=await layout();
  assert.equal(saved.sourceCards.length,samples.length);
  assert.equal(await loc('#signals article').count(),samples.length);
  assert.equal(await count(),1);
  await page.reload();await loc('#setupIntro').waitFor();
  assert.deepEqual(await layout(),saved);
  console.log('Multi-sensor inventory passed',d.devices.length,'devices',samples.length,'readings');
 }
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']]){
   await exercise(browser,width,lang);console.log('Multi-sensor setup and profiles passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});
