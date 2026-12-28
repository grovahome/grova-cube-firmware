// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.schedule_changes={OUT12_1:{minute:600,days_ahead:0,percent:0}};
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 let dropSaveReply=false;
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950},timezoneId:'America/New_York'});page.on('pageerror',e=>errors.push(e.message));
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();if(req.url().endsWith('/api/v1/status?compression=deflate'))return route.fulfill({json:d});
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);
    if(p.cmd==='set_rest_mode')d.rest_mode.enabled=p.enabled;
    if(p.cmd==='configure_equipment'){
     assert.equal(p.expected_revision,d.equipment_revision);
     d.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,startup_remaining_ms:0,remaining_ms:0,requested_percent:0,applied_percent:0,reason:e.plan.enabled?'SCHEDULE':'REST'}));
     d.fan_ports=p.fan_ports;d.equipment_revision++;if(p.start_plans)d.rest_mode.enabled=false;
     for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
     if(dropSaveReply){dropSaveReply=false;return route.abort();}
    }
    return route.fulfill({json:{ok:true,message:'Saved'}});
   }
   return route.fulfill({contentType:'text/html',body:html});
  });
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  const bulk=async id=>{await page.locator('#nav-manage').click();if(!await page.locator('#connectorSelect').isVisible())await page.locator('#bulkEquipment').click();await page.locator('#connectorSelect').selectOption(id);};
  await bulk('OUT12_1');
  await page.locator('#port_OUT12_1_active').check();await page.locator('#port_OUT12_1_profile').selectOption('light_switch');
  assert.equal(await page.locator('#port_OUT12_1_name').inputValue(),'Licht');assert.equal(await page.locator('#port_OUT12_1_plan_enabled').isChecked(),false);
  assert.equal(await page.locator('#port_OUT12_1_mode').inputValue(),'');
  await page.selectOption('#port_OUT12_1_mode','scheduled');
  assert.equal(await page.locator('#port_OUT12_1_plan_enabled').isChecked(),true);
  const slots=page.locator('#port_OUT12_1_plan_slots .plan-slot');
  await slots.nth(0).locator('.plan-start').fill('08:00');await slots.nth(0).locator('.plan-end').fill('10:00');
  await page.locator('#port_OUT12_1_plan_add').click();await slots.nth(1).locator('.plan-start').fill('12:00');await slots.nth(1).locator('.plan-end').fill('14:00');
  await refreshFixture();assert.equal(await slots.count(),2);assert.equal(await slots.nth(1).locator('.plan-start').inputValue(),'12:00');
  // Reject overlaps before any request is sent.
  await slots.nth(1).locator('.plan-start').fill('09:00');await page.locator('#saveEquipment').click();assert.equal(packets.length,0);
  assert((await page.locator('#message').innerText()).includes('überschneiden'));
  const scheduleLanguage=lang=>page.evaluate(value=>setUiLanguage(value),lang);
  await scheduleLanguage('en');
  assert.match(await page.locator('#message').innerText(),/must not overlap/);
  assert.match(await page.locator('#port_OUT12_1_plan_fields').innerText(),/Timing.*From.*Until.*Remove.*Add time window/s);
  assert.equal(await slots.nth(1).locator('.plan-start').inputValue(),'09:00');
  assert.equal(packets.length,0);
  await scheduleLanguage('de');
  await slots.nth(1).locator('.plan-start').fill('12:00');await page.locator('#saveEquipment').click();await idle();
  assert.equal(d.equipment[0].voltage,12);assert.equal(d.equipment[0].plan.slots.length,2);assert.equal(d.equipment[0].plan.slots[1].start_minute,720);assert.equal(packets.at(-1).start_plans,false);assert.equal(d.rest_mode.enabled,true);
  await page.reload();await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  assert.equal(await page.locator('#port_OUT12_1_plan_slots .plan-slot').count(),2);
  await page.locator('#nav-overview').click();await page.locator('#rest').click();assert.match(await page.locator('#resumeDevices').innerText(),/Licht/);await page.locator('#confirmResume').click();await idle();await page.click('#equipment .device-row>summary');assert((await page.locator('#equipment').innerText()).includes('08:00–10:00'));assert((await page.locator('#dev1_next').innerText()).includes('heute 10:00 · Aus'));assert.equal(await page.locator('#dev1_history').count(),0);
  await page.locator('#equipment').getByRole('button',{name:'Zeitplan bearbeiten'}).click();await page.locator('#wizardNext').click();await page.locator('#wizardNext').click();
  assert.equal(await page.locator('#port_OUT12_1_plan_slots .plan-slot').count(),2);
  if(args['--screenshot'])await page.locator('#assignmentCard').screenshot({path:args['--screenshot']});
  // Editing an active plan pauses first. Starting operation remains a separate action.
  await page.locator('#wizardBack').click();await page.locator('#wizardBack').click();
  await page.locator('#port_OUT12_1_name').fill('Regallicht');const before=packets.length;
  for(let i=0;i<4;i++)await page.locator('#wizardNext').click();await idle();assert.equal(packets[before].cmd,'set_rest_mode');assert.equal(packets[before].enabled,true);assert.equal(packets[before+1].cmd,'configure_equipment');assert.equal(d.equipment[0].name,'Regallicht');assert.equal(d.rest_mode.enabled,true);await bulk('OUT12_1');
  await page.locator('#port_OUT12_1_plan_slots .plan-slot').nth(1).getByRole('button',{name:'Entfernen'}).click();await page.locator('#saveEquipment').click();await idle();assert.equal(d.equipment[0].plan.slots.length,1);
  // Pump UI has pulse duration, no continuous ON window.
  await page.locator('#connectorSelect').selectOption('OUT5_1');await page.locator('#port_OUT5_1_active').check();await page.locator('#port_OUT5_1_profile').selectOption('pump');await page.locator('#port_OUT5_1_mode').selectOption('scheduled');
  assert.equal(await page.locator('#port_OUT5_1_plan_slots .plan-end').count(),0);assert.equal(await page.locator('#port_OUT5_1_plan_slots .plan-duration').count(),1);
  const beforeBudgetSave=packets.length;
  const limit=page.locator('#port_OUT5_1_daily_runtime');
  for(const invalid of ['0','0.0001','86400.001']){
   await limit.fill(invalid);
   await page.locator('#saveEquipment').click();
   assert.match(await page.locator('#message').innerText(),/Tageslimit/);
   assert.equal(packets.length,beforeBudgetSave);
  }
  await limit.fill('12.345');
  const pulseField=page.locator('#port_OUT5_1_plan_slots .plan-duration');
  const pattern=page.locator('#port_OUT5_1_pattern');
  const catchUp=page.locator('#port_OUT5_1_catchup');
  await pulseField.fill('0.0015');
  await page.locator('#saveEquipment').click();
  assert.match(await page.locator('#message').innerText(),/ganze Millisekunden/);
  await pulseField.fill('1.001');
  await pattern.selectOption('interval');
  const intervalDuration=page.locator('#port_OUT5_1_interval_duration');
  await intervalDuration.fill('0.0009');
  await page.locator('#saveEquipment').click();
  await scheduleLanguage('en');
  assert.match(await page.locator('#message').innerText(),/whole milliseconds/);
  assert.equal(await intervalDuration.inputValue(),'0.0009');
  assert.match(await page.locator('#port_OUT5_1_plan_fields').innerText(),/Run time.*seconds.*Missed watering time/s);
  assert.equal(packets.length,beforeBudgetSave);
  await intervalDuration.fill('1.001');
  assert.equal(await page.evaluate(()=>equipmentPayload().equipment.find(e=>e.profile==='pump').plan.interval.runtime_ms),1001);
  await scheduleLanguage('de');
  await pattern.selectOption('windows');
  assert.equal(await pulseField.inputValue(),'1.001');
  dropSaveReply=true;
  await page.locator('#port_OUT5_1_catchup').selectOption('30');await page.locator('#saveEquipment').click();await idle();
  assert.equal(d.equipment.find(e=>e.profile==='pump').max_daily_runtime_ms,12345);
  assert.equal(d.equipment.find(e=>e.profile==='pump').plan.catch_up_minutes,30);
  assert.equal(d.equipment.find(e=>e.profile==='pump').plan.slots[0].runtime_ms,1001);
  // Imported settings allow every integer from 0 to 60, including non-presets.
  await page.reload();await page.waitForSelector('#port_OUT5_1_active',{state:'attached'});await idle();
  assert.equal(await page.locator('#port_OUT5_1_catchup').inputValue(),'30');
  const delays=await page.evaluate(()=>{
   const profile=state.device_catalog.find(p=>p.id==='pump'),plan=state.equipment.find(e=>e.profile==='pump').plan;
   const panel=document.createElement('section');panel.hidden=true;document.body.append(panel);
   try{
    const editor=makePlanEditor(panel,'catchUpCheck',profile,plan);
    return Array.from({length:61},(_,minutes)=>{
     editor.renderPlan(profile,{...plan,catch_up_minutes:minutes});
     return readPlan('catchUpCheck',profile).catch_up_minutes;
    });
   }finally{panel.remove();}
  });
  assert.deepEqual(delays,Array.from({length:61},(_,i)=>i));
  d.equipment.find(e=>e.profile==='pump').plan.catch_up_minutes=7;
  await page.reload();await page.waitForSelector('#port_OUT5_1_active',{state:'attached'});await idle();
  assert.equal(await catchUp.inputValue(),'7');
  await scheduleLanguage('en');
  assert.match(await catchUp.locator('option:checked').textContent(),/7 minutes later/);
  assert.equal(await page.evaluate(()=>equipmentPayload().equipment.find(e=>e.profile==='pump').plan.catch_up_minutes),7);
  await scheduleLanguage('de');
  assert.equal(await catchUp.inputValue(),'7');
  assert.equal(await limit.inputValue(),'12.345');
  assert.deepEqual(packets.slice(beforeBudgetSave).map(p=>[p.cmd,p.start_plans]),[['configure_equipment',false]]);
  assert.equal(d.rest_mode.enabled,true);
  const pump=d.equipment.find(e=>e.profile==='pump');pump.last_run={state:'INTERRUPTED_UNKNOWN',scheduled_date_key:2026001,scheduled_minute:480,durable:true};
  pump.runtime_budget_ready=true;pump.runtime_budget_remaining_ms=10000;
  d.schedule_changes.OUT5_1={minute:480,days_ahead:1,percent:100,runtime_ms:1001};
  await refreshFixture();await page.locator('#nav-overview').click();
  await page.locator('#'+pump.id+'_live').locator('..').click();
  assert.match(await page.locator('#'+pump.id+'_next').innerText(),/morgen 08:00 · Impuls · 1,001 s/);
  assert((await page.locator('#'+pump.id+'_history').innerText()).includes('Abschluss unklar'));
  assert.equal(await page.locator('#'+pump.id+'_budget').innerText(),'Heute verfügbar (UTC): 10 s von 12,345 s');
  assert(!(await page.locator('#'+pump.id+'_history').innerText()).includes('regulär beendet'));
  const beforeBlocked=packets.length;
  const chooseLanguage=async lang=>{
   await page.click('#nav-settings');await page.selectOption('#uiLanguage',lang);
   await page.click('#nav-overview');await idle();
  };
  await chooseLanguage('en');
  assert.equal(await page.locator('#'+pump.id+'_budget').innerText(),'Available today (UTC): 10 s of 12.345 s');
  assert.match(await page.locator('#'+pump.id+'_history').innerText(),/completion unknown.*will not repeat.*Water flow is not measured/);
  assert.equal(await page.locator('#'+pump.id+'_reason').innerText(),'Controller paused');
  assert.match(await page.locator('#'+pump.id+'_live').locator('xpath=ancestor::article').innerText(),/Output command/);
  assert.equal(packets.length,beforeBlocked);
  d.rest_mode.enabled=false;
  pump.reason='PUMP_DAILY_LIMIT';pump.runtime_budget_remaining_ms=200;
  await refreshFixture();
  assert.equal(await page.locator('#'+pump.id+'_live').innerText(),'Off');
  assert.match(await page.locator('#'+pump.id+'_reason').innerText(),/daily limit.*pump pulse/i);
  assert.match(await page.locator('#warningProtection').innerText(),/daily budget insufficient for this pulse/i);
  await chooseLanguage('de');
  assert.equal(await page.locator('#'+pump.id+'_live').innerText(),'Aus');
  assert.match(await page.locator('#'+pump.id+'_reason').innerText(),/Tageslimit.*Pumpenimpuls/);
  assert.match(await page.locator('#'+pump.id+'_live').locator('xpath=ancestor::article').innerText(),/Ausgangsbefehl/);
  for(const [block,label] of [['PUMP_COOLDOWN',/Mindestpause.*noch 1 s/],
     ['PUMP_INPUT_CHANGED',/Messwert.*Impuls entfällt/],['PUMP_TIME_CHANGED',/Budgettag.*Impuls entfällt/],
     ['PUMP_CLOCK_REVERSED',/Uhrzeit liegt vor/],['PUMP_MINUTE_USED',/lokale Minute.*verbucht/]]){
   pump.reason=block;
   pump.automation_status={execution_block:block,cooldown_remaining_s:1,demand_percent:100,winning_rule:0};
   await refreshFixture();
   assert.equal(await page.locator('#'+pump.id+'_live').innerText(),'Aus');
   assert.match(await page.locator('#'+pump.id+'_reason').innerText(),label);
  }
  delete pump.automation_status;
  assert.equal(packets.length,beforeBlocked);
  d.rest_mode.enabled=true;await refreshFixture();
  assert.equal(await page.locator('#'+pump.id+'_reason').innerText(),'Controller pausiert');
  // Manual devices have neither plan summaries nor planned watering history.
  await bulk('OUT5_1');await page.selectOption('#port_OUT5_1_mode','manual');await page.click('#saveEquipment');await idle();
  await page.click('#nav-overview');assert.equal(await page.locator('#'+pump.id+'_history').count(),0);assert.equal(await page.locator('#'+pump.id+'_next').count(),0);assert.equal(await page.locator('#'+pump.id+'_duration').count(),1);
  d.rest_mode.enabled=false;
  await refreshFixture();
  const startButton=page.locator('[data-device="'+pump.id+'"]');
  const staleButton=await startButton.elementHandle(),beforeRevision=packets.length;
  assert(await startButton.isEnabled());
  d.equipment_revision++;
  await refreshFixture();
  await staleButton.evaluate(button=>button.click());
  await idle();
  assert.equal(packets.length,beforeRevision);
  assert.match(await page.locator('#message').textContent(),/Zuordnung prüfen/);
  await startButton.evaluate(button=>button.click());
  await idle();
  assert.equal(packets.length,beforeRevision+1);
  const pulse=packets.at(-1);
  assert.equal(pulse.cmd,'run_device');
  assert.equal(pulse.id,pump.id);
  assert.equal(pulse.expected_revision,d.equipment_revision);
  assert.equal(pulse.boot_session_id,d.boot_session_id);
  await startButton.evaluate(button=>button.nextElementSibling.click());
  await idle();
  assert.deepEqual(packets.at(-1),{cmd:'stop_device',id:pump.id});
  d.rest_mode.enabled=true;
  await refreshFixture();
  await page.locator('#dev1_live').locator('..').click();
  d.time_synced=false;await refreshFixture();assert((await page.locator('#dev1_next').innerText()).includes('gültige Uhrzeit'));d.time_synced=true;
  // Forecast from the Core, independent of browser timezone and device name.
  const times=await page.evaluate(()=>{
   const pulse={timed:true,max_runtime_ms:1000,connection:'dc_switch'};
   const d={time_synced:true,epoch_s:Date.parse('2026-03-29T00:59:00Z')/1000,schedule_timezone:'Europe/Berlin',
    next_action:{name:'Pumpe',minute:150,tomorrow:true,days_ahead:1,pulse:true,variable:false,percent:100},
    schedule_changes:{OUT12_1:{minute:360,days_ahead:1,percent:0},
     OUT5_1:{minute:150,days_ahead:1,percent:100,runtime_ms:500}}};
   const next=()=>nextPlanAction(d,'OUT5_1',pulse);
   const values=[nextActionText(d),next(),nextPlanAction(d,'OUT12_1',{timed:false,connection:'dc_switch'})];
   Object.assign(d.schedule_changes.OUT5_1,{days_ahead:0,minute:180});
   values.push(next()); // Catch up at 03:00 after the skipped minute.
   Object.assign(d.schedule_changes.OUT5_1,{days_ahead:2,minute:1});
   values.push(next());
   d.schedule_changes.OUT5_1.runtime_ms=0;
   values.push(next());
   delete d.schedule_changes.OUT5_1;
   values.push(next());
   delete d.schedule_changes;
   values.push(next());
   return values;
  });
  assert.match(times[0],/Morgen 02:30/);
  assert.match(times[1],/morgen 02:30 · Impuls · 0,5 s/);
  assert.match(times[2],/morgen 06:00 · Aus/);
  assert.match(times[3],/heute 03:00 · Impuls/);
  assert.match(times[4],/übermorgen 00:01/);
  assert.match(times[5],/nicht prüfbar/);
  assert.match(times[6],/Keine geplante Aktion/);
  assert.match(times[7],/nicht prüfbar/);
  await bulk('OUT5_1');await page.uncheck('#port_OUT5_1_active');await page.click('#saveEquipment');await idle();
  await page.selectOption('#connectorSelect','OUT12_1');await page.uncheck('#port_OUT12_1_active');await page.click('#saveEquipment');await idle();await page.click('#nav-overview');assert.equal(await page.locator('#equipment article').count(),0);assert.equal(await page.locator('#equipment [id$="_next"]').count(),0);assert.equal(await page.locator('#equipment [id$="_history"]').count(),0);
  for(const tab of ['overview','manage','settings']){await page.setViewportSize({width:390,height:844});await page.evaluate(t=>showView(t),tab);assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);}
  assert.deepEqual(errors,[]);console.log('Schedule UI passed: output → light → two windows → save/reload, overlap rejection, active edit, removal, pulse UI and mobile layout');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
