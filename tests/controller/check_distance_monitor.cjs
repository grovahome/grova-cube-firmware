// Local fill height and threshold alerts cannot write to the Core or cross source identities.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const signal='distance.mm',unit='mm',gateway='mqtt/yard';
function sensor(channel){
 const source='VL53L0X@ch'+channel+'/0x29';
 return {source,channel,address:41,type:'VL53L0X',valid:true,ready:true,age_ms:80,
  signals:[{id:signal,source,unit,valid:true,quality:'OK',age_ms:80,value:500}]};
}
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],de=lang==='de';
 const {cube_id,boot_session_id}=d,first=sensor(2),other=sensor(6),sample=first.signals[0];
 d.signals=[sample];d.devices=[first,other];d.time_synced=true;
 const input={source:gateway,id:'yard',signal,unit,quality:'OK',value:4000,age_upper_bound_ms:1500};
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[input]};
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
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 const loc=id=>page.locator(id),dialog=loc('dialog.distance-monitor');
 const go=async()=>{
  await page.goto('http://grova.test/');
  await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
  await loc('#nav-sensors').click();
 };
 const open=async(source=first.source)=>{
  const key=source===gateway?source+'|'+signal:source;
  if(source!==gateway){
   const toggle=loc('#sensorList article[data-sensor-source="'+source+'"] .sensor-settings-toggle');
   if(await toggle.getAttribute('aria-expanded')==='false')await toggle.click();
  }
  await loc('#sensorCard [data-setup-source="'+key+'"]').click();
  await loc('#assistantDistance').click();await dialog.waitFor();
 };
 const card=source=>loc('#sensorCard [data-distance-source="'+source+'"]');
 const empty=loc('#distance-empty'),full=loc('#distance-full'),minimum=loc('#distance-minimum');
 const save=dialog.locator('button.primary'),capture=dialog.getByRole('button',{name:de?/Messwert für/:/Use current/});
 const stored=()=>page.evaluate(source=>JSON.parse(localStorage.getItem(distanceKey(source))),first.source);
 const preview=dialog.getByRole('status',{includeHidden:true}),error=dialog.getByRole('alert');
 const low=loc('#distance-lowPercent'),capacity=loc('#distance-capacityLitres');
 const invalid=async(...names)=>{
  const marked=await dialog.locator('input[aria-invalid="true"]').evaluateAll(nodes=>nodes.map(n=>n.name));
  assert.deepEqual(marked,names);
  const linked=await dialog.locator('input[aria-describedby~="distanceError"]').evaluateAll(nodes=>nodes.map(n=>n.name));
  assert.deepEqual(linked,names);
  if(names.length)assert.equal(await error.getAttribute('id'),'distanceError');
  assert((await capacity.getAttribute('aria-describedby')).split(' ').includes('distanceShape'));
 };
 const bar=target=>target.evaluate(node=>node.style.getPropertyValue('--tank-fill'));
 const alert=de?/Warnung ·/:/Warning ·/,outside=de?/Außerhalb/:/Outside/;
 const value=async mm=>{sample.value=mm;await refresh(page);};
 const commit=async()=>{await save.click();await dialog.waitFor({state:'detached'});};
 const cancel=async()=>{await page.keyboard.press('Escape');await dialog.waitFor({state:'detached'});};
 await go();await open();
 assert.match(await dialog.innerText(),de?/kein Trockenlaufschutz/:/protect against dry running/);
 assert(await save.isDisabled());assert.equal(await capture.count(),2);
 await capture.first().click();assert.equal(await empty.inputValue(),'500');assert(await save.isDisabled());
 await invalid('full');
 await full.fill('29');assert(await save.isDisabled());assert.match(await error.innerText(),/30.*2000/);
 await invalid('full');
 await full.fill('500');assert(await save.isDisabled());
 await invalid('empty','full');
 await full.fill('600');assert(await save.isDisabled());
 await value(100);await capture.last().click();assert.equal(await full.inputValue(),'100');
 await invalid();
 await minimum.fill('2001');assert(await save.isDisabled());
 await invalid('minimum');
 await empty.fill('1');await invalid('empty','minimum');
 await dialog.locator('form').evaluate(form=>form.requestSubmit());
 assert.equal(await stored(),null);
 await empty.fill('500');
 await minimum.fill('300');assert.match(await preview.innerText(),/100 %/);
 await invalid();
 assert.match(await preview.innerText(),alert);
 assert(await dialog.evaluate(el=>el.scrollWidth<=el.clientWidth));
 if(args['--screenshots'])await dialog.screenshot({path:args['--screenshots']+'/distance-'+lang+'.png'});
 await commit();assert.deepEqual(await stored(),{empty:500,full:100,minimum:300});
 await value(300);
 assert.match(await card(first.source).innerText(),/50 %/);assert.match(await card(first.source).innerText(),alert);
 assert(await card(other.source).isHidden());
 assert.match(await loc('#signals [data-distance-source="'+first.source+'"]').textContent(),/50 %/);
 await value(500);assert.match(await card(first.source).innerText(),/0 %/);assert.doesNotMatch(await card(first.source).innerText(),alert);
 for(const mm of [90,550]){
  await value(mm);assert.match(await card(first.source).innerText(),outside);
  assert.doesNotMatch(await card(first.source).innerText(),/%/);
 }
 await value(300);await go();await open();assert.equal(await empty.inputValue(),'500');
 for(const overrides of [{quality:'STALE'},{value:null},{value:0},{age_ms:10000},{unit:'cm'}]){
  const original={...sample};Object.assign(sample,overrides);await refresh(page);
  assert(await card(first.source).isHidden());assert(await save.isDisabled());assert(await capture.first().isDisabled());
  Object.assign(sample,original);
 }
 first.binding_required=true;await refresh(page);assert(await save.isDisabled());
 delete first.binding_required;await refresh(page);assert(await save.isEnabled());
 // The sample can expire while the status itself is fresh and the next poll is pending.
 await page.evaluate(()=>{
  statusBusy=true;
  setupReceivedAt=performance.now();
  state.devices[0].signals[0].age_ms=9500;
  gateDistanceMonitor();
 });
 assert(await save.isEnabled());assert(await card(first.source).isVisible());
 await card(first.source).waitFor({state:'hidden',timeout:2000});
 assert(await save.isDisabled());assert(await capture.first().isDisabled());assert(await preview.isHidden());
 await page.evaluate(()=>{statusBusy=false;});await refresh(page);
 assert(await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();
  return [...document.querySelectorAll('.distance-status')].every(node=>node.hidden);}));
 await refresh(page);d.boot_session_id='0000111122223333';await refresh(page);
 assert(await save.isDisabled());await cancel();
 d.boot_session_id=boot_session_id;await refresh(page);
 // Legitimate external distances can exceed the optical driver's range, including a real zero.
 await open(gateway);assert.equal(await empty.inputValue(),'');
 await minimum.fill('4500');await commit();assert.match(await card(gateway).innerText(),alert);
 await open(gateway);await capture.first().click();
 await full.fill('0');await commit();
 input.value=0;await refresh(page);assert.match(await card(gateway).innerText(),/100 %/);
 d.mqtt.connected=false;await refresh(page);assert(await card(gateway).isHidden());
 d.mqtt.connected=true;await refresh(page);await open(gateway);
 input.signal='light.lux';input.unit='lx';await refresh(page);
 assert(await save.isDisabled());await cancel();
 // A changed Core cannot inherit the old display or write to the old calibration.
 await open();d.cube_id='grova-core-111122223333';await refresh(page);
 assert(await save.isDisabled());await cancel();await go();assert(await card(first.source).isHidden());
 d.cube_id=cube_id;await go();await open();
 // Keep an unsaved draft and the reason visible across status polls if the write failed.
 await page.evaluate(()=>{
  const set=Storage.prototype.setItem;
  Storage.prototype.setItem=function(key,value){
   if(key.startsWith('grova.distance-monitor.')){Storage.prototype.setItem=set;throw Error('quota');}
   return set.call(this,key,value);
  };
 });
 await minimum.fill('400');await save.click();await refresh(page);
 assert.match(await error.innerText(),de?/Browserspeicher/:/storage/);
 assert.equal((await stored()).minimum,300);assert.equal(await minimum.inputValue(),'400');
 // A newer calibration in another tab must not be overwritten on retry.
 await page.evaluate(source=>{
  localStorage.setItem(distanceKey(source),JSON.stringify({empty:500,full:100,minimum:320}));
  document.querySelector('dialog.distance-monitor form').requestSubmit();
 },first.source);
 assert(await save.isDisabled());assert.equal((await stored()).minimum,320);
 await cancel();await open();
 const reset=dialog.getByRole('button',{name:de?'Felder leeren':'Clear fields'});
 await reset.click();await cancel();assert.equal((await stored()).full,100);
 await open();await reset.click();await commit();assert.equal(await stored(),null);
 assert(await card(first.source).isHidden());
 // A tank warning is independent of the minimum distance alert. It can only
 // be evaluated inside a valid calibration and never affects the other port.
 await open();
 await dialog.locator('summary').click();
 await low.fill('25');assert(await save.isDisabled());
 assert.match(await error.innerText(),de?/leer und voll/:/empty and full/);
 await invalid('empty','full');
 await full.fill('200');await invalid('empty');
 // The next error can concern an optional field hidden while fixing the main fields.
 await low.fill('101');await dialog.locator('summary').click();assert(await low.isHidden());
 await empty.fill('800');await full.fill('200');
 assert(await low.isVisible());await invalid('lowPercent');
 for(const limit of ['-1','101']){
  await low.fill(limit);assert(await save.isDisabled());assert.match(await error.innerText(),/100/);
 }
 await low.fill('25');
 for(const size of ['0','-2']){
  await capacity.fill(size);assert(await save.isDisabled());assert.match(await error.innerText(),de?/Volumen/:/Volume/);
  await invalid('capacityLitres');
 }
 sample.quality='STALE';await refresh(page);
 await invalid();assert(await save.isDisabled());assert(await capture.first().isDisabled());
 sample.quality='OK';await refresh(page);await invalid('capacityLitres');
 await capacity.fill('12.5');
 await invalid();
 await value(500);
 assert.match(await preview.innerText(),de?/≈ 6,25 L/:/≈ 6\.25 L/);
 assert.equal(await bar(preview),'50%');
 assert(await dialog.evaluate(el=>el.scrollWidth<=el.clientWidth));
 await commit();
 assert.deepEqual(await stored(),{empty:800,full:200,minimum:null,lowPercent:25,capacityLitres:12.5});
 const note=card(first.source);
 assert(await card(other.source).isHidden());
 await value(649);assert.doesNotMatch(await note.innerText(),alert);
 await value(650);assert.match(await note.innerText(),alert);
 assert.match(await loc('#assistantDistanceStatus').innerText(),alert);
 assert.equal(await bar(note),'25%');
 assert.equal(await bar(loc('#signals [data-distance-source="'+first.source+'"]')),'25%');
 await value(800);assert.match(await note.innerText(),/≈ 0 L/);assert.match(await note.innerText(),alert);
 await value(200);assert.match(await note.innerText(),de?/≈ 12,5 L/:/≈ 12\.5 L/);
 for(const mm of [199,801]){
  await value(mm);assert.match(await note.innerText(),outside);
  assert.doesNotMatch(await note.innerText(),/%|≈/);assert.equal(await bar(note),'');
 }
 await value(500);await go();await open();
 assert(await low.isVisible());assert.equal(await low.inputValue(),'25');assert.equal(await capacity.inputValue(),'12.5');
 sample.quality='STALE';await refresh(page);
 assert(await preview.isHidden());assert.equal(await bar(preview),'');assert(await save.isDisabled());
 sample.quality='OK';await refresh(page);
 await capacity.fill('');await low.fill('0');await commit();await value(800);
 assert.match(await note.innerText(),alert);assert.doesNotMatch(await note.innerText(),/≈/);
 await open();await reset.click();await commit();assert.equal(await stored(),null);
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Local distance monitor passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
