// Use the shipped dashboard with local responses. No request leaves the fixture.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const refresh = require('./refresh_fixture.cjs');
const args = {};
for(let i=2;i<process.argv.length;i+=2) args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const root='http://grova.test/';
const sensor='SHT4x@ch2/0x44';
const key=sensor+'|climate.temperature_c';
async function exercise(browser,width,lang,before=false){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const de=lang==='de',writes=[],errors=[];
 const html=fs.readFileSync(before?args['--before']:'src/controller/page.h','utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 const loc=selector=>page.locator(selector);
 const click=selector=>loc(selector).click();
 const idle=()=>page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy&&!equipmentSaving&&!pendingEquipment);
 const fits=async()=>assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),lang+' '+width+' overflow');
 const snap=async name=>{
  if(args['--screenshots']&&width===390)
   await page.screenshot({path:path.join(args['--screenshots'],(before?'before':'after')+'-'+name+'-'+lang+'.png')});
 };
 const samples=[0,30000,60000].map(uptime_ms=>({uptime_ms,epoch_s:null}));
 const history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples,
  series:[{kind:'sensor',source:sensor,signal:'climate.temperature_c',unit:'C',values:[22,22.5,23]},
          {kind:'output',source:'OUT5_1',signal:'actuation.percent',unit:'%',values:[0,0,0]}]};
 let offline=false;
 let holdReadback=false,mismatch=false,releaseReadback;
 const waitReadback=new Promise(resolve=>{releaseReadback=resolve;});

 await page.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url());
  if(url.origin!==new URL(root).origin)return route.abort();
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   const write=req.postDataJSON()||url.pathname;
   writes.push(write);
   if(write.cmd!=='configure_equipment'||write.start_plans!==false||!d.rest_mode.enabled||
      write.expected_revision!==d.equipment_revision)return route.abort();
   if(!mismatch){
    d.equipment=write.equipment.map(e=>({...e,requested_percent:0,applied_percent:0,reason:'REST'}));
    d.fan_ports=write.fan_ports;
    for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
    d.output_roles_assigned=true;
   }
   d.equipment_revision++;
   return route.fulfill({json:{ok:true}});
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(offline)return route.abort('connectionfailed');
  if(url.pathname==='/api/v1/status'&&holdReadback&&writes.length)await waitReadback;
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:history});
  return route.fulfill({status:404,json:{}});
 });
 await page.addInitScript(lang=>localStorage.setItem('grova.uiLanguage',lang),lang);
 await page.goto(root);await idle();
 if(!before){
  assert(await loc('#setupStart').isVisible());
  assert(await loc('#rest').isHidden());
  assert(await loc('#setupNoSensors').isVisible());
  await fits();
 }
 const signals=[['climate.temperature_c','C',23],['climate.humidity_pct','%',56]].map(([id,unit,value])=>
  ({id,unit,value,source:sensor,age_ms:800,valid:true,quality:'OK'}));
 d.signals=signals;
 d.devices=[{source:sensor,type:'SHT4x',channel:2,address:68,ready:true,valid:true,signals}];
 await refresh(page);await idle();await snap('overview');
 if(before){
  await click('#nav-manage');await click('#manageActions [data-add-device]');await snap('add');
  await page.close();return;
 }
 const intro=loc('#setupIntro');
 assert.match(await intro.innerText(),de?/1 Sensor erkannt/:/1 sensor detected/);
 assert.match(await intro.innerText(),de?/Temperatur/:/Temperature/);
 assert.equal(await loc('#setupStart').innerText(),de?'Core einrichten':'Set up Core');
 await click('#setupSensors');
 assert.match(await loc('#sensorList').innerText(),de?/Temperatur.*Luftfeuchtigkeit.*SHT4x/s:/Temperature.*Relative humidity.*SHT4x/s);
 await click('#nav-overview');
 await click('#setupStart');assert(await loc('#onboardingDevice').isVisible());
 await click('#onboardingOverview');assert.equal(page.url(),root);
 await page.evaluate(()=>window.dispatchEvent(new Event('offline')));
 assert(await intro.isHidden());
 await page.evaluate(()=>window.dispatchEvent(new Event('online')));
 assert(await intro.isHidden());
 await refresh(page);
 assert(await intro.isVisible());
 offline=true;await refresh(page);
 assert(await intro.isHidden());
 offline=false;await refresh(page);await idle();
 for(const [field,value] of [['equipment_revision',1],['equipment_revision',undefined],['output_roles_assigned',true],
  ['equipment_settings_ok',false],['settings_ok',false],['schedule_resume_pending',true]]){
  const prev=d[field];d[field]=value;await refresh(page);
  assert(await intro.isHidden(),field);d[field]=prev;
 }
 signals[0].quality='STALE';await refresh(page);assert(await intro.isHidden());
 signals[0].quality='OK';
 for(const s of signals)s.valid=false;
 await refresh(page);assert(await intro.isHidden());
 for(const s of signals)s.valid=true;
 await refresh(page);
 await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();});
 assert(await intro.isHidden());await refresh(page);
 d.fan_ports[0].enabled=true;await refresh(page);assert(await intro.isHidden());
 d.fan_ports[0].enabled=false;await refresh(page);
 await click('#monitorOnly');await page.reload();await idle();
 assert(await intro.isHidden());assert(await loc('#emptyEquipment').isHidden());
 assert(await loc('#signals').isVisible());await fits();await snap('monitor');
 await click('#nav-settings');await click('#systemSetup');
 assert(await loc('#onboardingDevice').isVisible());
 await click('#onboardingOverview');
 assert(await intro.isHidden());
 d.cube_id='grova-core-000000000001';
 await page.reload();await idle();assert(await intro.isVisible());
 assert.deepEqual(writes,[]);
 await click('#setupStart');await click('#onboardingDevice');await fits();await snap('add');
 assert.deepEqual(writes,[]);
 const answer=value=>click('#wizardPorts [data-answer="'+value+'"]');
 const port=id=>'#wizardPorts [data-connector="'+id+'"]';
 const next=()=>click('#wizardNext');
 const add=async()=>{
  await click('#nav-manage');
  await click('#manageActions [data-add-device]');
 };
 const save=async()=>{
  const count=writes.length;
  await next();await idle();
  assert.equal(writes.length,count+1);
  assert(await loc('#wizardReceipt').isVisible());
  assert.equal(await loc('#wizardReceipt').innerText(),de?'Gespeichert · Ausgänge bleiben pausiert':'Saved · Outputs remain paused');
  assert.equal(d.rest_mode.enabled,true);
  assert.equal(writes.at(-1).start_plans,false);
  await fits();
 };
 assert.equal(await loc('#wizardTitle').innerText(),de?'Was möchtest du anschliessen?':'What would you like to connect?');
 await answer('pump');
 assert.match(await loc('#wizardTitle').innerText(),de?/Spannung.*Pumpe/:/voltage.*pump/);
 await answer('unknown');
 assert.match(await loc('#wizardError').innerText(),de?/Typenschild/:/label/);
 assert.equal(await loc('#wizardPorts [data-connector]').count(),0);
 assert(await loc('#wizardNext').isHidden());await fits();
 await answer('12');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),2);
 assert.equal(await loc(port('OUT5_1')).count(),0);
 await click(port('OUT12_1'));
 assert.equal(await loc('#port_OUT12_1_profile').inputValue(),'pump');
 await click('#wizardBack');await click('#wizardBack');
 await answer('5');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),1);
 await click(port('OUT5_1'));await fits();
 await loc('#port_OUT5_1_name').fill('Basilikum');
 await next();await next();
 const review=loc('#wizardReview');
 assert.match(await review.innerText(),/Basilikum.*5 V.*(Manuell|Manual)/s);
 assert.deepEqual(writes,[]);
 await fits();await snap('review');
 holdReadback=true;
 const reading=page.waitForRequest(req=>writes.length===1&&new URL(req.url()).pathname==='/api/v1/status');
 await next();await reading;
 assert(await page.evaluate(()=>!!pendingEquipment));
 assert(await loc('#wizardReceipt').isHidden());
 holdReadback=false;releaseReadback();
 await idle();
 assert.equal(writes.length,1);
 assert(await loc('#wizardReceipt').isVisible());
 assert(await loc('#rest').isHidden());
 assert(await loc('#onboardingReview').isVisible());
 assert.equal(await loc('button[data-add-device]:visible').count(),1);
 await snap('saved');
 assert.equal(d.equipment[0].profile,'pump');
 assert.equal(d.equipment[0].voltage,5);
 assert.equal(d.equipment[0].output,'OUT5_1');
 assert.equal(d.equipment[0].plan.enabled,false);
 assert.match(await loc('#deviceLinks').innerText(),/Basilikum/);
 await click('#onboardingOverview');
 assert.match(await loc('#equipment').innerText(),/Basilikum/);
 assert.match(await loc('#equipment').innerText(),de?/pausiert/i:/paused/i);
 await click('#equipment .device-row > summary');
 await click('#equipment [data-series="OUT5_1|actuation.percent"]');
 assert.equal(await loc('#trendSeries').inputValue(),'OUT5_1|actuation.percent');
 await click('#nav-sensors');
 await click('#sensorList [data-series="'+key+'"]');
 assert.equal(await loc('#trendSeries').inputValue(),key);
 assert(await loc('#trendCanvas').isVisible());await fits();
 assert.equal(writes.length,1);
 const light=async(id,mode)=>{
  await add();await answer('light');await answer('light_switch');await answer('12');
  await click(port(id));await next();
  const input=loc('#port_'+id+'_mode');
  assert.equal(await input.inputValue(),'');
  await next();assert(await loc('#wizardError').isVisible());
  await input.selectOption('scheduled');
  if(mode==='manual')await input.selectOption('manual');
  await next();
  if(mode==='scheduled'){
   const slots=loc('#port_'+id+'_plan_slots');
   assert.equal(await slots.locator('.plan-start').inputValue(),'08:00');
   assert.equal(await slots.locator('.plan-end').inputValue(),'20:00');
   await next();
   assert.match(await review.innerText(),/08:00–20:00 · 100 %/);
   await snap('light');
  }else{
   assert.doesNotMatch(await review.innerText(),/08:00/);
  }
  await fits();await save();
  const saved=d.equipment.find(e=>e.output===id);
  assert.equal(saved.mode,mode);
  assert.equal(saved.plan.enabled,mode==='scheduled');
  assert.equal(saved.plan.slots.length,mode==='scheduled'?1:0);
 };
 await light('OUT12_1','scheduled');
 const plan=structuredClone(d.equipment.find(e=>e.output==='OUT12_1').plan);
 await light('OUT12_2','manual');
 assert.deepEqual(d.equipment.find(e=>e.output==='OUT12_1').plan,plan);
 // One occupied 12 V socket plus one claimed as the supply of an analog light.
 const secondary=d.equipment.find(e=>e.output==='OUT12_2');
 Object.assign(secondary,{output:'0_10V_OUT_1',profile:'light_0_10v',power_output:'OUT12_2',power_voltage:12});
 d.outputs.find(o=>o.id==='OUT12_2').assigned=false;
 d.equipment_revision++;await refresh(page);
 await add();await answer('pump');await answer('12');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),0);
 assert.match(await loc('#wizardPorts').innerText(),de?/Kein passender Anschluss/:/No matching port/);
 assert(await loc('#wizardNext').isHidden());await fits();
 await click('#wizardCancel');await add();await answer('fan');await answer('unknown');
 assert.match(await loc('#wizardError').innerText(),de?/Steuereingang/:/control input/);
 await answer('fan_0_10v');
 assert.equal(await loc('#wizardPorts [data-connector]').count(),1);
 await click(port('0_10V_OUT_2'));await next();await next();await next();
 mismatch=true;
 await next();
 await page.waitForFunction(()=>!pendingEquipment&&!busy&&!equipmentSaving);
 assert(await loc('#wizardReceipt').isHidden());
 assert(await loc('#wizardError').isVisible());
 assert.equal(writes.length,4);
 assert(writes.every(w=>w.cmd==='configure_equipment'&&w.start_plans===false));
 assert.equal(d.rest_mode.enabled,true);
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const lang of ['de','en']){
   if(args['--before'])await exercise(browser,390,lang,true);
   for(const width of [320,390,1440]){
    await exercise(browser,width,lang);
    console.log('Setup passed',lang,width);
   }
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
