// Reversible configuration, rule review and read-only update evidence.
const fs=require('node:fs'),assert=require('node:assert/strict');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const refresh=require('./refresh_fixture.cjs');
async function exercise(browser,width,lang){
 const page=await browser.newPage({viewport:{width,height:850}});
 page.setDefaultTimeout(10000);
 const errors=[],writes=[],previews=[],dialogs=[];
 page.on('pageerror',e=>{errors.push(e.message);console.error(e.message);});
 let accept=false,good=true,role='admin',change=false;
 page.on('dialog',async d=>{dialogs.push(d.message());await (accept?d.accept():d.dismiss());});
 await page.addInitScript(lang=>{
  window.setInterval=()=>0;localStorage.setItem('grova.uiLanguage',lang);
 },lang);
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 d.firmware_ota={acceptance:'accepted',running_slot:'ota_1',state:'valid'};
 d.update_self_test={settings:true,drivers:true,image:true,pause:true,idle:true,confirmed:true};
 d.equipment_revision=2;
 const fan=d.fan_ports[0];
 Object.assign(fan,{name:'Abluft',enabled:true,mode:'scheduled',
  plan:{enabled:true,since_token:20,slots:[{start_minute:100,end_minute:125,percent:50}]}});
 await page.route('**/*',async route=>{
  const request=route.request(),path=new URL(request.url()).pathname;
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:{'X-GROVA-Role':role}});
  if(path==='/api/v1/configuration/restore/preview'){
   const body=request.postDataJSON();previews.push(body);
   if(change){change=false;d.equipment_revision++;await refresh(page);}
   return route.fulfill({json:{valid:good,scope:'equipment',expected_revision:body.expected_revision,
    boot_session_id:d.boot_session_id,nvs:{record_bytes:120,minimum_entries:6,free_entries:100}}});
  }
  if(path==='/api/v1/control'){
   const p=request.postDataJSON();writes.push(p);
   if(p.cmd==='restore_equipment'){
    d.fan_ports=structuredClone(p.backup.configuration.fan_ports);
    d.equipment_revision++;
   }
   return route.fulfill({json:{ok:true}});
  }
  return route.fulfill({json:{samples:[],series:[],items:[]}});
 });
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 await page.click('#nav-settings');
 assert.equal(await page.getAttribute('#updateCheck','data-ok'),'true');
 d.update_self_test.idle=false;d.update_self_test.confirmed=false;d.firmware_ota.acceptance='safety_failed';
 await refresh(page);
 assert.equal(await page.getAttribute('#updateCheck','data-ok'),'false');
 assert(await page.isVisible('#updateResults'));
 assert.match(await page.innerText('#updateResults'),/Fehler|Failed/);
 delete d.update_self_test;await refresh(page);assert(await page.isHidden('#updateCheck'));
 await page.selectOption('#displayMode','simple');
 assert(await page.isHidden('#historyLanguages'));
 await page.click('#nav-sensors');
 assert(await page.isHidden('#sensorExpert'));
 await page.click('#more-sensors');assert(await page.isVisible('#sensorExpert'));
 await page.reload();await page.waitForFunction(()=>connected&&!statusBusy);
 await page.click('#nav-manage');
 assert(await page.isHidden('#bulkPanel'));await page.click('#more-manage');assert(await page.isVisible('#bulkPanel'));
 assert(await page.isHidden('#changeHistory'));
 d.equipment_revision++;fan.name='Dach';fan.plan.slots[0].percent=80;
 await refresh(page);
 await page.click('#changeTitle');
 assert.match(await page.innerText('#changeRows'),/Dach.*Abluft/);
 assert.match(await page.innerText('#changeRows'),/Zeitplan|Schedule/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
 d.rest_mode.enabled=false;await refresh(page);assert(await page.isDisabled('#undoRevision0'));
 d.rest_mode.enabled=true;await refresh(page);
 good=false;await page.click('#undoRevision0');await page.waitForFunction(()=>!el('undoRevision0').disabled);
 assert.equal(dialogs.length,0);good=true;
 await page.click('#undoRevision0');await page.waitForFunction(()=>!el('undoRevision0').disabled);
 assert.equal(dialogs.length,1);assert.equal(writes.length,0);
 change=true;accept=true;await page.click('#undoRevision0');
 await page.waitForFunction(()=>state.equipment_revision===4&&!el('undoRevision1').disabled);
 assert.equal(writes.length,0);
 await page.click('#undoRevision1');
 await page.waitForFunction(()=>!busy&&!pendingEquipment&&state.equipment_revision===5);
 assert.equal(writes.length,1);assert.equal(previews.length,4);
 const p=writes[0];
 assert.equal(p.cmd,'restore_equipment');assert.equal(p.expected_revision,4);
 assert.equal(p.expected_dependency_revision,d.virtual_sensors.revision);
 assert.equal(p.boot_session_id,d.boot_session_id);
 assert.equal(p.backup.configuration.fan_ports[0].plan.slots[0].percent,50);
 assert(!/since_token|override_remaining_s|automation_status|password/.test(JSON.stringify(p)));
 assert(d.rest_mode.enabled);
 assert.match(await page.innerText('#changeRows'),/Abluft.*Dach/);
 // Duplicate and opposite setpoints, distinct inputs, impossible groups and
 // touching deadbands. A cancellation must not send even a Pause command.
 accept=false;
 const results=await page.evaluate(async()=>{
  const base={source:'SHT4x@ch2/0x44',signal:'climate.temperature_c',target:20,hysteresis:1,direction:'lower',band:4};
  const opposite={...base,target:25,direction:'raise'};
  const config=(second,condition)=>({equipment:[],fan_ports:[{name:'Luft',mode:'automatic',enabled:true,
   automation:{rules:[base,second],condition}}]});
  const group={op:'and',args:[{op:'lt',rule:0,value:20},{op:'gt',rule:0,value:21}]};
  const tested=[config(opposite),config(base),config({...opposite,target:22}),config({...opposite,source:'X'}),
   config({...base,target:22},group),config({...opposite,curve:[{}]})].map(c=>ruleFindings(c).length);
  await submitEquipment({cmd:'configure_equipment',...config(opposite)},restoreContext());
  return tested;
 });
 assert.deepEqual(results,[1,1,0,0,1,0]);assert.equal(writes.length,1);
 assert.match(dialogs.at(-1),/Regelkonflikte|rule conflicts/);
 d.local_records.sensor_profiles=[1,1];await refresh(page);
 assert.equal(await page.locator('#changeRows button').count(),0);
 role='viewer';await refresh(page);assert(await page.isHidden('#changeHistory'));
 role='admin';await refresh(page);assert(await page.isHidden('#changeHistory'));
 d.equipment_revision++;d.fan_ports[0].name='Probe';await refresh(page);assert(await page.isVisible('#changeHistory'));
 d.boot_session_id='123456789abcdeff';await refresh(page);assert(await page.isHidden('#changeHistory'));
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch();
 try{
  for(const [width,lang] of [[320,'de'],[1280,'en']]){
   await exercise(browser,width,lang);console.log('UI modes, update evidence, rule review and paused undo passed',width,lang);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
