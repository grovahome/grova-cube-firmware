// Follow setup into the production rule editor. No selection is a command.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {execFileSync}=require('node:child_process');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip={source:'SHT4x@ch1/0x44',type:'SHT4x',address:68,channel:1,ready:true,valid:true,
 signals:[{id:'climate.temperature_c',valid:true,quality:'OK',unit:'C',value:22,age_ms:45},
          {id:'climate.humidity_pct',valid:true,quality:'OK',unit:'%',value:54,age_ms:80}]};
const laser={source:'VL53L0X@ch6/0x29',type:'VL53L0X',address:41,channel:6,ready:true,valid:true,
 signals:[{id:'distance.mm',valid:true,quality:'OK',unit:'mm',value:378,age_ms:20}]};
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[];
 d.devices=[chip];
 Object.assign(d.fan_ports[0],{enabled:true,name:'Zuluft',mode:'manual'});
 let role;
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',error=>{errors.push(error.message);console.error(error.message);});
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector),click=selector=>loc(selector).click();
 const panel=loc('#sensorAssistant'),target=loc('#assistantDevice'),signal=loc('#assistantSignal');
 const setup=source=>'[data-setup-source="'+source+'"]';
 const suggested=async id=>{
  const buttons=loc('#assistantTools .primary');
  assert.deepEqual(await buttons.evaluateAll(nodes=>nodes.map(n=>n.id)),id?[id]:[]);
  if(id){
   assert(await buttons.isVisible()&&await buttons.isEnabled());
   assert.equal(await buttons.getAttribute('aria-describedby'),'assistantAdvice');
   assert((await loc('#assistantAdvice').innerText()).trim());
  }
 };
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 assert(await panel.isHidden());
 d.devices.push(laser);
 await refresh(page);
 await click('#setupDetected');
 assert(await panel.isVisible());
 assert.equal(await signal.inputValue(),'distance.mm');
 assert.match(await loc('#assistantValue').innerText(),/378.*mm/);
 assert(await loc('#assistantDistance').isVisible());
 assert(await signal.isHidden());  // One measurement needs no selector.
 assert.match(await loc('#assistantValue').innerText(),lang==='de'?/Abstand/:/Distance/);
 await suggested('assistantDistance');
 assert(await loc('#assistantReserve').isHidden());
 assert(await loc('#assistantRule').isDisabled());
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await panel.screenshot({path:args['--screenshots']+'/assistant-'+lang+'.png'});
 // A rejected optical reading gives a specific recovery hint. No control
 // request or silent fallback value is appropriate while the next shot is pending.
 for(const [reading_issue,hint] of [['out_of_range','rangeCheckTarget'],['invalid_range','rangeCheckView']]){
  d.devices[1]={...laser,reading_issue,valid:false,signals:[{...laser.signals[0],value:null,quality:'INVALID',valid:false}]};
  await refresh(page);
  assert.equal(await loc('#assistantAdvice').innerText(),await page.evaluate(key=>uiText(key),hint));
  await suggested(null);
  for(const id of ['assistantDistance','assistantPin','assistantRule','assistantHealth'])assert(await loc('#'+id).isDisabled());
 }
 d.devices[1]=laser;await refresh(page);
 await suggested('assistantDistance');
 await click('#assistantPin');
 const pinned=()=>page.evaluate(()=>visibleSourceCards.has('VL53L0X@ch6/0x29|distance.mm'));
 assert(await pinned());
 await refresh(page);await click('#assistantPin');
 assert(!await pinned());
 await target.selectOption('FAN1');
 assert.match(await loc('#assistantNote').innerText(),lang==='de'?/Betriebsmodus/:/operating mode/);
 await click('#assistantRule');
 assert.equal(await loc('#port_FAN1_mode').inputValue(),'automatic');
 assert.equal(await loc('#port_FAN1_sensor_rules .rule-source').inputValue(),laser.source+'|distance.mm');
 assert.equal(await loc('#port_FAN1_sensor_rules .rule-target').inputValue(),'');
 await click('#wizardNext');
 assert(await loc('#wizardReview').isHidden());
 await loc('#port_FAN1_sensor_rules .rule-target').fill('400');
 await click('#wizardNext');
 assert(await loc('#wizardReview').isVisible(),await loc('#wizardError').innerText());
 await click('#wizardBack');await click('#wizardCancel');await click('#nav-sensors');
 // A mode switch never reactivates old rules without choosing that explicitly.
 const prior=loc('#assistantPrior');
 const oldConfig={fallback_percent:80,rules:[
  {source:'SHT4x@ch7/0x44',signal:'climate.temperature_c',target:24,band:4,hysteresis:.5,delay_s:0,direction:'lower'}
 ]};
 d.fan_ports[0].automation=oldConfig;d.equipment_revision++;
 await refresh(page);
 await target.selectOption('FAN1');
 assert(await prior.isVisible());
 assert(await loc('#assistantRule').isDisabled());
 assert.match(await loc('#assistantNote').innerText(),/80.*%.*SHT4x@ch7/);
 await prior.selectOption('only');
 d.equipment_revision++;await refresh(page);
 assert.equal(await prior.inputValue(),'');
 for(const present of [false,true]){
  if(present){
   oldConfig.rules[0].source=chip.source;
   d.equipment_revision++;
   await refresh(page);
   assert.doesNotMatch(await loc('#assistantNote').innerText(),/Kein aktueller Messwert|No current reading/);
  }
  for(const option of ['keep','only']){
   await prior.selectOption(option);
   await click('#assistantRule');
   await loc('#port_FAN1_sensor_rules .rule-target').last().fill('350');
   await click('#wizardNext');
   const prepared=await page.evaluate(()=>equipmentPayload().fan_ports[0].automation);
   assert.deepEqual(prepared.rules.map(r=>r.source),option==='keep'?[oldConfig.rules[0].source,laser.source]:[laser.source]);
   assert.equal(prepared.fallback_percent,option==='keep'?80:0);
   const review=await loc('#wizardReview').innerText();
   if(option==='only')assert.match(review,lang==='de'?/inaktiven Regeln ersetzt/:/replaces the inactive rules/);
   else if(present)assert.doesNotMatch(review,/Kein aktueller Messwert|No current reading/);
   else assert.match(review,lang==='de'?/Kein aktueller Messwert.*SHT4x@ch7/:/No current reading.*SHT4x@ch7/);
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
   if(option==='keep'&&present){
    // Reordering rules preserves their identity. Removing one requires
    // selecting a replacement while retaining an unrelated time window.
    const actions=loc('#port_FAN1_sensor_rules .sensor-rule').last().locator(':scope > .actions button');
    const condition=()=>page.evaluate(()=>equipmentPayload().fan_ports[0].automation.condition);
    await click('#draftConditions summary');
    await loc('#draftConditionEnabled').selectOption('save');
    const operators=loc('#draftConditions .simulation-condition-op');
    await operators.first().selectOption('and');
    await operators.nth(2).selectOption('time_window');
    const original=await condition();
    await click('#wizardBack');
    await actions.first().click();
    await click('#wizardNext');
    assert.equal((await condition()).args[0].rule,1);
    await click('#wizardBack');
    await actions.last().click();
    await click('#wizardNext');
    assert.equal(await loc('#draftConditionEnabled').inputValue(),'save');
    const missing=loc('#draftConditions select').filter({has:loc('option[value=""]')});
    assert.equal(await missing.inputValue(),'');
    await click('#wizardNext');
    assert.match(await loc('#wizardError').innerText(),lang==='de'?/Wähle eine Regel/:/Select a rule/);
    await missing.selectOption('0');
    assert.deepEqual(await condition(),original);
   }
   await click('#wizardCancel');await click('#nav-sensors');
   assert.deepEqual(await page.evaluate(()=>state.fan_ports[0].automation),oldConfig);
  }
 }
 // A full rule set or a positional condition cannot be extended implicitly.
 // Explicitly replacing inactive rules is still possible after reviewing the loss.
 const guarded={...oldConfig,condition:{op:'time_window',start_minute:480,end_minute:1200}};
 const full={...oldConfig,rules:Array.from({length:6},(_,i)=>({...oldConfig.rules[0],source:'SHT4x@ch'+i+'/0x44'}))};
 for(const config of [guarded,full]){
  d.fan_ports[0].automation=config;d.equipment_revision++;
  await refresh(page);
  await target.selectOption('FAN1');
  assert.equal(await prior.inputValue(),'');
  assert(await prior.locator('option[value="keep"]').evaluate(option=>option.disabled));
  assert(await loc('#assistantRule').isDisabled());
  const reason=config===guarded?/Zusatzbedingung|condition/:/sechs Regeln|six rules/;
  assert.match(await loc('#assistantNote').innerText(),reason);
  await prior.selectOption('only');
  await click('#assistantRule');
  await loc('#port_FAN1_sensor_rules .rule-target').fill('350');
  await click('#wizardNext');
  assert.match(await loc('#wizardReview').innerText(),reason);
  const draft=await page.evaluate(()=>equipmentPayload().fan_ports[0].automation);
  assert.deepEqual(draft.rules.map(r=>r.source),[laser.source]);
  assert.equal(draft.condition,undefined);
  await click('#wizardCancel');await click('#nav-sensors');
  assert.deepEqual(await page.evaluate(()=>state.fan_ports[0].automation),config);
 }
 d.fan_ports[0].automation=oldConfig;d.equipment_revision++;
 await refresh(page);
 assert(!(await prior.locator('option[value="keep"]').evaluate(option=>option.disabled)));
 await click('#assistantClose');
 await refresh(page);assert(await panel.isHidden());
 // The first live signal is offered once. Recovery of an earlier one and
 // expiration of the user's selected signal must not retarget any action.
 const expired=(index)=>({...chip,signals:chip.signals.map((s,i)=>i===index?{...s,age_ms:10000}:s)});
 d.devices[0]=expired(0);await refresh(page);
 await click('#sensorList article[data-sensor-source="'+chip.source+'"] .sensor-settings-toggle');
 await click(setup(chip.source));
 assert(await signal.isVisible());
 assert.equal(await signal.inputValue(),'climate.humidity_pct');
 await suggested('assistantPin');
 assert(await loc('#assistantPinAll').isHidden());
 d.devices[0]=expired(1);await refresh(page);
 assert.equal(await signal.inputValue(),'climate.humidity_pct');
 await suggested(null);
 d.devices[0]=chip;await refresh(page);
 await suggested('assistantPinAll');
 assert.equal(await signal.inputValue(),'climate.humidity_pct');
 assert.deepEqual(await page.evaluate(()=>dashboardCardLayout().sourceCards),[]);
 // The displayed selection can change between rendering and a click.
 await page.evaluate(()=>{
  state.devices[0].signals[0].age_ms=10000;
  el('assistantPinAll').click();
 });
 assert.deepEqual(await page.evaluate(()=>dashboardCardLayout().sourceCards),[]);
 assert(await loc('#assistantFeedback').isVisible());
 await refresh(page);await suggested('assistantPinAll');
 const expected=chip.signals.map(s=>chip.source+'|'+s.id);
 await page.evaluate(()=>{
  const set=Storage.prototype.setItem;
  window.layoutSaves=0;
  Storage.prototype.setItem=function(key,value){
   if(key===dashboardCardsStorageKey(state.cube_id))window.layoutSaves++;
   return set.call(this,key,value);
  };
 });
 await click('#assistantPinAll');
 assert.equal(await page.evaluate(()=>window.layoutSaves),1);
 assert.deepEqual(await page.evaluate(()=>JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id))).sourceCards),expected);
 assert(await loc('#assistantPinAll').isHidden());
 assert.equal(await page.evaluate(()=>document.activeElement.id),'assistantPin');
 await suggested('assistantHealth');
 await refresh(page);
 assert.deepEqual(await page.evaluate(()=>dashboardCardLayout().sourceCards),expected);
 assert.equal(await page.evaluate(()=>window.layoutSaves),1);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await signal.selectOption('climate.humidity_pct');
 await target.selectOption('new');
 d.devices.reverse();await refresh(page);
 assert.equal(await signal.inputValue(),'climate.humidity_pct');
 assert.equal(await target.inputValue(),'new');
 assert(await loc('#assistantDistance').isHidden());
 await click('#assistantRule');
 await click('#wizardPorts [data-answer="fan"]');await click('#wizardPorts [data-answer="fan_pwm"]');
 await click('#wizardPorts button');
 await click('#wizardNext');await click('#wizardNext');
 const row=loc('#port_FAN2_sensor_rules .rule-source');
 assert.equal(await row.inputValue(),chip.source+'|climate.humidity_pct');
 await loc('#port_FAN2_sensor_rules .rule-target').fill('66');
 await click('#wizardBack');await click('#wizardBack');
 await loc('#port_FAN2_name').fill('Drying');
 await click('#wizardBack');await click('#wizardPorts button');
 assert.equal(await loc('#port_FAN2_name').inputValue(),'Drying');
 await click('#wizardNext');await click('#wizardNext');
 assert.equal(await row.count(),1);
 assert.equal(await loc('#port_FAN2_sensor_rules .rule-target').inputValue(),'66');
 await click('#wizardCancel');await click('#nav-sensors');await click('#assistantClose');
 const backup={...chip,source:'SHT4x@ch3/0x44',channel:3};
 d.devices.push(backup);await refresh(page);
 assert(await panel.isVisible());
 assert.equal(await loc('#assistantSource').getAttribute('title'),backup.source);
 assert.match(await loc('#assistantSource').innerText(),lang==='de'?/SHT4x.*I²C-Port 3.*0x44/:/SHT4x.*I²C port 3.*0x44/);
 await suggested('assistantReserve');
 assert.match(await loc('#assistantAdvice').innerText(),/1/);
 role='viewer';await refresh(page);
 assert(await loc('#assistantReserve').isHidden());
 assert(await loc('#assistantRules').isHidden());
 await suggested('assistantPinAll');
 role='admin';await refresh(page);
 await suggested('assistantReserve');
 await click('#assistantReserve');
 assert.equal(await loc('#redundancyPrimary').inputValue(),backup.source);
 assert.equal(await loc('#redundancyFallback').inputValue(),chip.source);
 assert.equal(await loc('#redundancySignal').inputValue(),'climate.temperature_c');
 assert(await loc('#rememberRedundancy').isDisabled());
 d.devices.pop();await refresh(page);
 assert(await loc('#assistantRule').isHidden());
 assert(await loc('#assistantValue').isHidden());
 d.devices.push({...backup,binding_required:true});await refresh(page);
 assert(await loc('#assistantName').isHidden());assert(await loc(setup(backup.source)).isHidden());
 await click(setup(chip.source));role='viewer';await refresh(page);
 assert(await loc('#assistantRules').isHidden());
 role=undefined;d.boot_session_id='1122334455667788';await refresh(page);
 assert(await loc('#assistantName').isHidden());
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
// A delayed GET must never be mistaken for acknowledgement of a new Pause.
async function exerciseSave(browser,scenario){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],events=[];
 d.devices=[laser];
 d.rest_mode.enabled=false;d.schedule_run_enabled=true;
 Object.assign(d.fan_ports[0],{enabled:true,name:'Zuluft',mode:'manual'});
 const page=await browser.newPage({viewport:{width:390,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 const {promise:blocked,resolve:release}=Promise.withResolvers();
 let hold=false;
 await page.route('**/*',async route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status'){
   events.push('status');
   const body=JSON.stringify(d);
   if(hold){hold=false;await blocked;}
   else if(scenario==='offline'&&writes.length)return route.abort();
   return route.fulfill({contentType:'application/json',body});
  }
  if(path==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  if(path==='/api/v1/control'){
   const cmd=req.postDataJSON();
   writes.push(cmd);events.push(cmd.cmd);
   if(cmd.cmd==='set_rest_mode'){
    d.rest_mode.enabled=cmd.enabled;d.schedule_run_enabled=false;
    if(scenario==='conflict')d.equipment_revision++;
    if(scenario==='early'){
     release();
     await page.waitForFunction(()=>!statusBusy);
    }
   }else if(cmd.cmd==='configure_equipment'){
    d.equipment_revision++;d.fan_ports=cmd.fan_ports;
   }
   return route.fulfill({json:{ok:true}});
  }
  return route.fulfill({status:404,json:{}});
 });
 // Only this case controls the status polling order explicitly.
 await page.addInitScript(()=>{
  const schedule=window.setInterval.bind(window);
  window.setInterval=(fn,...rest)=>fn.name==='pollStatus'?0:schedule(fn,...rest);
 });
 const loc=selector=>page.locator(selector),click=selector=>loc(selector).click();
 const payload=()=>page.evaluate(()=>equipmentPayload());
 try{
  await page.goto('http://grova.test/');
  await page.waitForFunction(()=>connected&&!statusBusy);
  await click('#nav-sensors');
  await click('#sensorList article[data-sensor-source="'+laser.source+'"] .sensor-settings-toggle');
  await click('[data-setup-source="'+laser.source+'"]');
  await loc('#assistantDevice').selectOption('FAN1');await click('#assistantRule');
  await loc('#port_FAN1_sensor_rules .rule-target').fill('350');
  await click('#wizardNext');await click('#draftConditions summary');
  const mode=loc('#draftConditionEnabled');
  await mode.selectOption('preview');
  await loc('.simulation-condition-op').first().selectOption('time_window');
  await click('#wizardBack');await click('#wizardNext');
  assert.equal(await mode.inputValue(),'preview');
  assert.equal((await payload()).fan_ports[0].automation.condition,undefined);
  await mode.selectOption('save');
  const before=await payload();
  assert.deepEqual(before.fan_ports[0].automation.condition,{op:'time_window',start_minute:480,end_minute:1200});
  await click('#wizardBack');await click('#wizardNext');
  assert.deepEqual(await payload(),before);
  events.length=0;hold=true;
  const started=page.waitForRequest(r=>new URL(r.url()).pathname==='/api/v1/status');
  await page.evaluate(()=>{refresh();});await started;
  await click('#wizardNext');
  if(scenario!=='early'){
   await page.waitForFunction(()=>el('message').textContent===uiText('cmdPause'));
   assert.deepEqual(events,['status','set_rest_mode']);
   release();
  }
  await page.waitForFunction(()=>!busy&&!equipmentSaving&&!statusBusy&&!pendingEquipment);
  assert.equal(writes[0].enabled,true);
  if(scenario==='conflict'||scenario==='offline'){
   assert.deepEqual(events,['status','set_rest_mode','status']);
   assert(await loc('#wizardNext').isDisabled());
   assert(await loc('#wizardReview').isVisible());
  }else{
   assert.deepEqual(events,['status','set_rest_mode','status','configure_equipment','status']);
   assert.deepEqual(writes[1],before);
   assert(await loc('#wizardReceipt').isVisible());
  }
  assert.deepEqual(errors,[]);
 }finally{release();await page.close();}
}
async function exercisePreview(browser){
 const temp=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'grova-sensor-preview-'));
 const page=await browser.newPage({viewport:{width:390,height:844},offline:true});
 const issues=[];
 page.on('pageerror',e=>issues.push(e.message));
 const url='http://preview.test/';
 page.on('request',req=>{if(req.url()!==url)issues.push(req.url());});
 page.setDefaultTimeout(5000);
 try{
  const file=path.join(temp,'preview.html'),example=path.join(temp,'example.json');
  const sample=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
  sample.note='</script><script>window.injected=true</script>';
  fs.writeFileSync(example,JSON.stringify(sample));
  const build=(...flags)=>execFileSync(process.env.PYTHON||'python',['-S',
   path.resolve(__dirname,'../../tools/preview_web.py'),'--blank-status',args['--blank'],'--output',file,...flags]);
  build('--example-status',example);
  await page.route(url,route=>route.fulfill({path:file,contentType:'text/html'}));
  await page.goto(url);
  await page.waitForFunction(()=>connected&&!statusBusy);
  assert(await page.locator('#previewBanner').isVisible());
  assert.equal(await page.evaluate(()=>window.injected),undefined);
  assert.equal(await page.locator('#previewMode').inputValue(),'blank');
  build('--sensor-demo');
  await page.reload();
  await page.waitForFunction(()=>connected&&!statusBusy);
  assert.equal(await page.inputValue('#previewMode'),'distance');
  assert(await page.locator('#previewLight').isHidden());
  const bannerNote=page.locator('#previewBanner .distance-status');
  const calibration=()=>page.evaluate(()=>localStorage.getItem(distanceKey('VL53L0X@ch6/0x29')));
  await page.click('#previewTank');
  const dialog=page.locator('dialog.distance-monitor');
  assert.match(await dialog.locator('[role=status]').innerText(),/50 %.*≈ 10 L/);
  assert(await page.locator('#distance-lowPercent').isVisible());
  await page.keyboard.press('Escape');
  await dialog.waitFor({state:'detached'});
  assert.equal(await calibration(),null);
  assert(await bannerNote.isHidden());
  await page.click('#previewTank');
  await dialog.locator('button.primary').click();
  assert.deepEqual(JSON.parse(await calibration()),{empty:800,full:200,minimum:null,lowPercent:25,capacityLitres:20});
  await page.fill('#previewMm','650');
  await page.waitForFunction(()=>el('previewBanner').querySelector('.distance-status.notice')?.textContent.includes('25 %'));
  assert.match(await bannerNote.innerText(),/25 %.*≈ 5 L/);
  await page.fill('#previewMm','500');
  await page.click('#previewSetup');
  await page.locator('#assistantValue').waitFor();
  assert.match(await page.innerText('#assistantValue'),/500.*mm/);
  await page.click('#assistantDistance');
  await page.fill('#distance-lowPercent','30');
  await page.click('dialog.distance-monitor button.primary');
  await page.click('#previewTank');
  assert.equal(await page.inputValue('#distance-lowPercent'),'30');
  await page.keyboard.press('Escape');
  await dialog.waitFor({state:'detached'});
  const note=page.locator('#sensorList .distance-status');
  assert.match(await note.innerText(),/50 %/);
  assert.match(await page.innerText('#assistantDistanceStatus'),/50 %/);
  assert.equal(await page.locator('#assistantTools .primary').getAttribute('id'),'assistantPin');
  await page.fill('#previewMm','350');
  await page.waitForFunction(()=>document.querySelector('#sensorList .distance-status')?.textContent.includes('75 %'));
  assert.match(await page.innerText('#previewBanner .distance-status'),/75 %/);
  assert.match(await page.innerText('#assistantDistanceStatus'),/75 %/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  if(args['--screenshots'])await page.screenshot({path:args['--screenshots']+'/preview.png'});
  // A second simulated sensor uses the same lookup and selection path as a Core.
  await page.selectOption('#previewMode','mixed');
  await page.waitForFunction(()=>state.devices.length===2);
  await page.click('#previewClimate');
  await page.waitForSelector('#assistantPinAll');
  await page.click('#assistantPinAll');
  assert(await page.evaluate(()=>['climate.temperature_c','climate.humidity_pct'].every(signal=>
   visibleSourceCards.has('SHT4x@ch3/0x44|'+signal))));
  await page.fill('#previewMm','650');
  await page.waitForFunction(()=>state.environment.distance_mm===650&&state.devices.length===2);
  await page.check('#previewBlocked');
  await page.waitForFunction(()=>state.devices[0].reading_issue==='invalid_range');
  assert(await bannerNote.isHidden());
  assert(await page.isDisabled('#previewTank')&&await page.isDisabled('#previewMm'));
  assert.match(await page.innerText('#assistantValue'),/23[,.]5/);
  await page.click('#previewSetup');
  await page.waitForFunction(()=>sensorAssistant?.source===state.devices[0].source);
  assert.equal(await page.innerText('#assistantAdvice'),await page.evaluate(()=>uiText('rangeCheckView')));
  assert(await page.isDisabled('#assistantDistance'));
  await page.click('#previewClimate');
  await page.waitForFunction(()=>sensorAssistant?.source===state.devices[1].source);
  assert.match(await page.innerText('#assistantValue'),/23[,.]5/);
  await page.uncheck('#previewBlocked');
  await bannerNote.waitFor();
  assert.match(await bannerNote.innerText(),/25 %.*≈ 5 L/);
  assert(await page.isEnabled('#previewTank')&&await page.isEnabled('#previewMm'));
  await page.click('#sensorGuide summary');
  await page.fill('#driverSearch','SHT41 0x44');
  await page.click('[data-guide-source="SHT4x@ch3/0x44"]');
  assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),'SHT4x@ch3/0x44');
  await page.selectOption('#previewMode','blank');
  await page.waitForFunction(()=>!state.devices.length);
  assert(await page.locator('#assistantValue').isHidden());
  assert(await page.locator('#previewSetup').isHidden());
  // A starter kit can be selected from the demo or be present on first load.
  const kit=[['VL53L0X@ch6/0x29',['distance.mm']],['SHT4x@ch3/0x44',['climate.temperature_c','climate.humidity_pct']],
   ['VEML7700@ch1/0x10',['light.lux']]];
  const checkKit=async()=>{
   await page.waitForFunction(()=>connected&&!statusBusy&&state.devices.length===3);
   assert.deepEqual(await page.evaluate(()=>state.devices.map(d=>[d.source,d.signals.map(s=>s.id)])),kit);
   assert.deepEqual(await page.evaluate(()=>[state.environment.temperature_c,state.environment.humidity_pct,
    state.environment.lux,state.rest_mode.enabled,state.equipment.length]),[23.5,60,640,true,0]);
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  };
  await page.selectOption('#previewMode','starter');
  await checkKit();
  await page.click('#previewLight');
  await page.waitForFunction(()=>sensorAssistant?.source===state.devices[2].source);
  assert.match(await page.innerText('#assistantValue'),/640.*lx/);
  await page.check('#previewBlocked');
  await page.waitForFunction(()=>!state.devices[0].valid);
  assert.match(await page.innerText('#assistantValue'),/640.*lx/);
  assert(await bannerNote.isHidden());
  await page.selectOption('#previewMode','mixed');
  await page.waitForFunction(()=>state.devices.length===2);
  assert(await page.locator('#previewLight').isHidden());
  assert.equal(await page.evaluate(()=>state.environment.lux),null);
  assert(!(await page.isChecked('#previewBlocked')));
  await page.evaluate(()=>localStorage.clear());
  build('--sensor-demo','--starter-kit');
  await page.setViewportSize({width:320,height:844});
  await page.reload();
  await checkKit();
  assert.equal(await page.inputValue('#previewMode'),'starter');
  assert.equal(await page.evaluate(()=>state.environment.distance_mm),500);
  assert.equal(await calibration(),null);
  await page.evaluate(()=>location.hash='#eigener-sensor');
  await page.reload();
  await page.locator('#driverModel').waitFor();
  assert(await page.locator('#view-sensors').isVisible());
  await page.click('#driverSample');
  assert(await page.locator('#driverDownload').isVisible());
  await page.evaluate(()=>location.hash='#sensorwechsel');
  await page.reload();
  await page.locator('#replacementCheck0').click();
  await page.locator('#replacementApply0').click();
  await page.waitForFunction(()=>!busy&&!pendingEquipment&&state.fan_ports[0].automation.rules[0].source==='SHT4x@ch0/0x44');
  assert(await page.evaluate(()=>state.rest_mode.enabled));
  await page.click('#nav-manage');
  await page.click('#changeTitle');
  page.once('dialog',d=>d.accept());
  await page.click('#undoRevision0');
  await page.waitForFunction(()=>!busy&&!pendingEquipment&&state.fan_ports[0].automation.rules[0].source==='SHT4x@ch3/0x44');
  assert(await page.evaluate(()=>state.rest_mode.enabled));
  await page.getByRole('button',{name:'24 Stunden und Vorfall',exact:true}).click();
  await page.waitForFunction(()=>monitorBook?.synced===289);
  await page.locator('#monitorLong[open] .monitor-charts').waitFor();
  assert.deepEqual(await page.evaluate(()=>[monitorBook.rows.length,monitorBook.incident.warnings]),[288,['cpu0']]);
  await page.evaluate(()=>location.hash='#selbsttest');await page.reload();
  await page.waitForSelector('#updateCheck[data-ok=true] #updateResults');
  await page.evaluate(()=>location.hash='#sicherung');await page.reload();
  const [snapshot]=await Promise.all([page.waitForEvent('download'),page.click('#systemExport')]);
  const exported=JSON.parse(fs.readFileSync(await snapshot.path(),'utf8'));
  assert.equal(exported.format,'grova.system-backup');
  assert.equal(exported.cube_id,sample.cube_id);
  await page.evaluate(()=>location.hash='#scan');await page.reload();
  await page.locator('[data-profile-channel="5"]').click();
  const models=await page.locator('#driverWizard').innerText();
  assert.match(models,/TMP102/);assert.match(models,/LM75B/);
  assert.deepEqual(issues,[]);
  console.log('Offline preview passed with sensor setup, replacement, undo, system report, update check and backup');
 }finally{await page.close();fs.rmSync(temp,{recursive:true,force:true});}
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  await exercisePreview(browser);
  for(const scenario of ['early','late','conflict','offline'])await exerciseSave(browser,scenario);
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Sensor setup passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
