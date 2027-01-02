// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.virtual_sensors={settings_ok:true,capacity:8,revision:0,items:[]};
 let nextVirtualId=1,changeRevisionOnSave=false;
 const previews=[];
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950},hasTouch:true});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();if(req.url().endsWith('/api/v1/status?compression=deflate'))return route.fulfill({json:d});
   if(req.url().endsWith('/api/v1/automation/preview')){
    assert.equal(req.method(),'POST');
    const draft=req.postDataJSON();
    previews.push(draft);
    if(draft.temperature_preview)return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:d.equipment_revision,
     history_replay:{minutes:draft.replay_minutes,interval_s:30,temperature_preview:{ahead_s:300,percent:[null,29,null],rollback_index:2,reason:'input_quality'},
      frames:[{uptime_ms:10000,demand_percent:0,missing_mask:0,winning_rule:-1},
       {uptime_ms:40000,demand_percent:24,missing_mask:0,winning_rule:0},
       {uptime_ms:70000,demand_percent:17,missing_mask:1,winning_rule:-1}]}}});
    if(draft.condition&&!draft.replay_minutes)return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:d.equipment_revision,
     automation_status:{reason:'TARGET_CONTROL',demand_percent:42,winning_rule:0},
     condition:{result:'FALSE',gated_demand_percent:0,window_means:draft.condition?.op==='mean_above'?[{
      source:'SHT4x@ch0/0x44',reason:'available',samples:3,value:22}]:undefined,medians:draft.condition?.median_samples?[{
      source:'SHT4x@ch0/0x44',reason:'available',samples_required:3,value:22,raw_value:30}]:undefined,target_operands:draft.condition?.right_target_rule!==undefined?[{
      node:0,right_target_rule:0,target:25,offset:2,comparison_value:27}]:undefined,trends:draft.condition?.op==='trend_below'?[{
      node:0,source:'SHT4x@ch0/0x44',reason:'available',samples:11,per_minute:-1.5}]:undefined,historical_operands:draft.condition?.lookback_minutes?[{
      node:0,source:'SHT4x@ch0/0x44',reason:'available',value:16,target_uptime_ms:1000,sampled_at_ms:4294966296}]:undefined,calendar_preview:{inputs:'fixed',until_epoch_s:1800000300,next_epoch_s:1800000000,result:'TRUE'},nodes:['FALSE','TRUE','UNKNOWN','UNKNOWN']}}});
    if(draft.replay_rule_priority)return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:d.equipment_revision,
     history_replay:{minutes:5,interval_s:30,source_policy:{priority:1,signal:'climate.temperature_c',quorum:1,max_spread:3,
      sources:['SHT4x@ch0/0x44','SHT4x@ch1/0x44']},
      frames:[{uptime_ms:1500,demand_percent:25,missing_mask:0,winning_rule:0,source_selection:[1,'fallback','STALE']}]}}});
    if(draft.replay_minutes)return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:d.equipment_revision,
     history_replay:{minutes:draft.replay_minutes,interval_s:30,frames:[
      {uptime_ms:10000,epoch_s:null,demand_percent:35,winning_rule:1,missing_mask:1,condition_result:"UNKNOWN",gated_demand_percent:null},
      {uptime_ms:40000,epoch_s:d.epoch_s,demand_percent:42,winning_rule:0,missing_mask:0,condition_result:"TRUE",gated_demand_percent:42}
     ]}}});
    return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:d.equipment_revision,has_test_readings:!!draft.test_readings,
     automation_status:previews.length===1
      ?{reason:'TARGET_CONTROL',demand_percent:42,winning_rule:0}
      :{reason:'TARGET_REACHED',demand_percent:0,winning_rule:-1,rules:[{pending_ms:5000}]}}});
   }
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);
    if(p.cmd==='set_rest_mode')d.rest_mode.enabled=p.enabled;
    if(p.cmd==='set_climate_inputs')d.virtual_climate={input_mode:p.mode,source:null,quality:'MISSING',
      temperature_source:p.temperature_source,humidity_source:p.humidity_source};
    if(p.cmd==='save_virtual_sensor'||p.cmd==='delete_virtual_sensor'){
     const registry=d.virtual_sensors;
     // Simulate another client saving between submission and validation.
     // A background status poll must not reveal this change before the click.
     if(changeRevisionOnSave&&p.cmd==='save_virtual_sensor'){
      changeRevisionOnSave=false;
      ++registry.revision;
     }
     if(p.expected_revision!==registry.revision)return route.fulfill({status:400,json:{ok:false,message:'Konfiguration geändert'}});
     const index=registry.items.findIndex(item=>item.id===p.id);
     if(p.cmd==='delete_virtual_sensor')registry.items.splice(index,1);
     else{
      const entry={id:p.id??nextVirtualId++,name:p.name,temperature_source:p.temperature_source,humidity_source:p.humidity_source,
        air_vpd_kpa:1.25,dew_point_c:9,absolute_humidity_g_m3:8};
      if(p.margin){entry.margin=p.margin;entry.dew_point_margin_k=12.5;}
      if(p.comparison_reference_id){
       entry.comparison_reference_id=p.comparison_reference_id;
       entry.temperature_difference_k=-1;
       entry.humidity_difference_pp=-5;
      }
      if(p.drying_potential){
       entry.drying_potential=p.drying_potential;
       entry.drying_potential_g_kg=1.90;
      }
      if(p.leaf_vpd){entry.leaf_vpd=p.leaf_vpd;entry.leaf_vpd_kpa=0.89;}
      if(p.co2_comparison){
       entry.co2_comparison=p.co2_comparison;
       entry.co2_difference_ppm=-185;
      }
      if(index<0)registry.items.push(entry);else registry.items[index]=entry;
     }
     ++registry.revision;
    }
    if(p.cmd==='configure_equipment'){
     assert.equal(p.expected_revision,d.equipment_revision);
     d.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,startup_remaining_ms:0,remaining_ms:0,requested_percent:0,applied_percent:0,reason:e.plan.enabled?'SCHEDULE':'REST'}));
     d.fan_ports=p.fan_ports;d.equipment_revision++;if(p.start_plans)d.rest_mode.enabled=false;
     for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
    }
    return route.fulfill({json:{ok:true,message:'Saved'}});
   }
   return route.fulfill({contentType:'text/html',body:html});
  });
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  const transitions=await page.evaluate(()=>{
   const host=document.createElement('div'),source='VL53L0X@ch6/0x29',signal='distance.mm';
   const editor=makeSensorEditor(host,'limits_test',{connection:'pwm'},{rules:[{source,signal}]});
   const field=key=>host.querySelector('.rule-'+key);
   const select=field('source');
   const change=key=>{
    if(!Array.from(select.options).some(option=>option.value===key))select.add(new Option(key,key));
    select.value=key;
    select.dispatchEvent(new Event('change'));
   };
   function read(){
    try{return editor.read().rules[0].target;}catch(error){return error.uiKey;}
   }
   const result={initial:read()};
   for(const target of [29,30,2000,2001]){
    field('target').value=target;result[target]=read();
   }
   change('mqtt/yard|distance.mm');field('target').value=3000;
   result.gateway=read();
   change(source+'|'+signal);result.local=read();
   change('SHT4x@ch0/0x44|climate.temperature_c');
   for(const [key,value] of Object.entries({target:28,min:20,max:32,below:10,above:90}))field(key).value=value;
   host.querySelector('.curve-input').value=23;
   change('SHT4x@ch1/0x44|climate.temperature_c');
   result.same=read();
   change(source+'|'+signal);
   result.changed=['target','min','max','below','above'].map(k=>field(k).value);
   result.curve=host.querySelector('.curve-input').value;
   result.beforeInput=read();
   field('target').value='700';field('min').value='25';result.badLimit=read();
   field('min').value='30';result.corrected=read();
   return result;
  });
  assert.deepEqual(transitions,{initial:300,29:'rSensorBounds',30:30,2000:2000,2001:'rSensorBounds',
   gateway:3000,local:'rSensorBounds',same:28,changed:['','','','',''],curve:'',
   beforeInput:'rInvalidTarget',badLimit:'rSensorBounds',corrected:700});
  const mixed=await page.evaluate(()=>{
   const evaluate=(quorum,target)=>{
    const signal='distance.mm',source='mqtt/yard',host=document.createElement('div');
    const source_policy={sources:[source,'VL53L0X@ch2/0x29'],signal,quorum,max_spread:50};
    const editor=makeSensorEditor(host,'mixed',{connection:'pwm'},{rules:[{signal,source,target,source_policy}]});
    const max=host.querySelector('.rule-target').max;
    let verdict;
    try{verdict=editor.read().rules[0].target;}catch(error){verdict=error.uiKey;}
    const select=host.querySelector('.rule-source-policy');
    select.value='';select.dispatchEvent(new Event('change'));
    return [max,verdict,host.querySelector('.rule-target').max];
   };
   return [evaluate(2,350),evaluate(1,3000),evaluate(1,2000)];
  });
  assert.deepEqual(mixed,[['2000','rQuorumTime','100000'],['2000','rSensorBounds','100000'],['2000',2000,'100000']]);
  // Source changes deliberately mark the editor dirty. Discard this simulated draft.
  await page.reload();await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  const assignment=await page.evaluate(()=>{
   const policy={signal:'climate.temperature_c',sources:['SHT4x@ch0/0x44','SHT4x@ch1/0x44'],quorum:1,max_spread:4};
   confirmedRedundancy={board:state.cube_id,policy};
   const host=document.createElement('div');
   const editor=makeSensorEditor(host,'policy_test',{connection:'pwm'},{rules:[
    {source:policy.sources[0],signal:policy.signal,target:24}
   ]});
   const selector=host.querySelector('.rule-source-policy');
   const implicit=editor.read().rules[0].source_policy;
   selector.value=JSON.stringify(policy);
   const assigned=editor.read();
   confirmedRedundancy=null;
   const reopened=makeSensorEditor(document.createElement('div'),'policy_reopen',{connection:'pwm'},assigned);
   const restored=reopened.read().rules[0].source_policy;
   reopened.box.querySelector('.rule-source-policy').value='';
   return [!!implicit,JSON.stringify(restored)===JSON.stringify(policy),!!reopened.read().rules[0].source_policy];
  });
  assert.deepEqual(assignment,[false,true,false]);
  await page.evaluate(()=>{
   const rules=[{source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',target:23,source_policy:{
    sources:['SHT4x@ch0/0x44','SHT4x@ch1/0x44'],signal:'climate.temperature_c',quorum:1,max_spread:3}}];
   const device={id:'dev1',automation:{rules}},panel=document.createElement('div');
   panel.id='ruleReplayCheck';document.body.append(panel);
   automationPreviewPanel(panel,0,device,{timed:false},{expected_revision:state.equipment_revision,equipment:[device]});
  });
  const replayPanel=page.locator('#ruleReplayCheck');
  assert(await replayPanel.locator('#draftReplayRule').isHidden());
  await replayPanel.locator('#draftReplayMinutes').selectOption('5');
  assert(await replayPanel.locator('#draftReplayRule').isVisible());
  await replayPanel.getByRole('button',{name:'Entwurf simulieren'}).click();
  await replayPanel.getByText('Ergebnisse pro Messpunkt',{exact:true}).click();
  const replayText=await replayPanel.locator('ol').innerText();
  assert.match(replayText,/Regel 1/);
  assert.match(replayText,/ch1|Kanal 1/i);
  assert.match(replayText,/veraltet/i);
  assert.equal(previews.pop().replay_rule_priority,1);
  assert.equal(await replayPanel.getByLabel(/Fünf-Minuten-Prognose/).count(),0);
  await replayPanel.evaluate(node=>node.remove());
  const beforeComparison=packets.length;
  await page.evaluate(()=>{
   const rules=[{source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',target:22,band:5,direction:'lower'}];
   const device={enabled:true,mode:'automatic',automation:{rules}},panel=document.createElement('div');
   panel.id='comparisonCheck';document.body.append(panel);
   automationPreviewPanel(panel,5,device,{timed:false,connection:'pwm'},{expected_revision:state.equipment_revision,equipment:[],fan_ports:[device]});
  });
  const comparisonPanel=page.locator('#comparisonCheck'),optIn=comparisonPanel.getByLabel(/Fünf-Minuten-Prognose/);
  assert(await optIn.isHidden());
  await comparisonPanel.locator('#draftReplayMinutes').selectOption('15');
  assert(await optIn.isVisible()&&!(await optIn.isChecked()));
  await optIn.check();
  await comparisonPanel.getByRole('button',{name:'Entwurf simulieren'}).click();
  await comparisonPanel.getByText('Ergebnisse pro Messpunkt',{exact:true}).click();
  assert.match(await comparisonPanel.getByRole('status').innerText(),/Prognose für 1 Messpunkt.*Ab Messpunkt 3/);
  assert.match(await comparisonPanel.getByRole('status').innerText(),/Ein Messwert fehlt, ist zu alt/);
  assert.match(await comparisonPanel.locator('ol').innerText(),/24 %.*Mit Prognose 29 %.*Ohne Prognose/s);
  const priorComparisons=previews.length;
  await page.evaluate(()=>setUiLanguage('en'));
  assert.match(await comparisonPanel.getByRole('status').innerText(),/Forecast for 1 sample.*Normal control only from sample 3/);
  assert.match(await comparisonPanel.locator('ol').innerText(),/24 %.*With forecast 29 %.*Without forecast/s);
  await page.evaluate(()=>setUiLanguage('de'));
  assert.equal(previews.length,priorComparisons);
  const trial=previews.pop();
  assert.equal(trial.temperature_preview,true);
  assert(!('temperature_preview' in trial.configuration));
  await comparisonPanel.locator('#draftConditions summary').first().click();
  await comparisonPanel.locator('#draftConditionEnabled').selectOption('preview');
  assert(await optIn.isHidden()&&!(await optIn.isChecked()));
  assert.equal(await comparisonPanel.locator('ol').count(),0);
  assert.equal(packets.length,beforeComparison);
  assert(await page.evaluate(()=>{
   const valid=(percent,rollback_index,extra={},base=24,interval=30000)=>validTemperaturePreview({
    interval_s:30,minutes:5,frames:percent.map((_,i)=>({uptime_ms:(0xffffff00+i*interval)>>>0,
     demand_percent:base,missing_mask:0})),temperature_preview:{ahead_s:300,percent,rollback_index,...extra}});
   return valid([null,24,29],null)&&valid([null,24,null],2,{reason:'spacing'})&&
    valid([null,null],null,{reason:'warmup'})&&!valid([24,null,24],null)&&!valid([24,null],null)&&
    !valid([24,null,null],2)&&!valid([null,24],1)&&!valid([24,24],null,{reason:'prior_error'})&&
    !valid([24,null],1,{reason:'constructor'})&&!valid([24,24],null,{},24,0)&&
    !valid([24,24],null,{},24,-30000)&&!valid([24,24,24],null,{},24,151000)&&
    [[0,1],[42,48],[90,89]].every(([base,predicted])=>!valid([predicted],null,{},base));
  }));
  await comparisonPanel.evaluate(node=>node.remove());
  assert((await page.locator('#virtualClimate').innerText()).includes('Kein gültiger Messwert'));
 d.virtual_climate={source:'SHT4x@ch0/0x44',quality:'OK',air_vpd_kpa:1.16672,dew_point_c:9.26,absolute_humidity_g_m3:8.62,wet_bulb_estimated_c:13.699};
 await refreshFixture();
 const climate=page.locator('#virtualClimate');
 assert(await climate.isVisible());
 assert((await climate.innerText()).includes('1,17 kPa'));
 assert((await climate.innerText()).includes('Feuchtkugeltemperatur (geschätzt)'));
 assert((await climate.innerText()).includes('13,7 °C'));
 await climate.locator('summary').click();
 assert((await climate.innerText()).includes('SHT4x@ch0/0x44'));
 d.virtual_climate={source:'SHT4x@ch0/0x44',quality:'STALE',air_vpd_kpa:null,dew_point_c:null,absolute_humidity_g_m3:null};
 await refreshFixture();
 assert((await climate.innerText()).includes('Messwert veraltet'));
 d.virtual_climate={source:null,quality:'MISSING'};
 await refreshFixture();
 assert(await climate.isVisible());
 d.virtual_climate={input_mode:'auto',quality:'MISSING',source:null};
 await refreshFixture();

 await page.locator('#climateTemperatureSource').selectOption('SHT4x@ch0/0x44');
 await page.locator('#climateHumiditySource').selectOption('SHT4x@ch1/0x44');
 await refreshFixture();
 assert.equal(await page.locator('#climateHumiditySource').inputValue(),'SHT4x@ch1/0x44');
 await page.locator('#saveClimateSources').click();
 await idle();
 assert.deepEqual(packets.at(-1),{cmd:'set_climate_inputs',mode:'fixed',
   temperature_source:'SHT4x@ch0/0x44',humidity_source:'SHT4x@ch1/0x44'});
 d.devices.pop();
 await refreshFixture();
 assert((await page.locator('#climateHumiditySource option:checked').innerText()).includes('Nicht verbunden'));
 await page.locator('#resetClimateSources').click();
 await idle();
 assert.deepEqual(packets.at(-1),{cmd:'set_climate_inputs',mode:'auto'});
 d.devices.push({type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[
   {id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]});
 await refreshFixture();
 await page.locator('#nav-sensors').click();
 await page.locator('#addNamedClimate').click();
 assert(await page.getByRole('checkbox',{name:'CO₂ vergleichen'}).isDisabled());
 assert(await page.locator('#namedCo2Availability').isVisible());
 await page.locator('#namedClimateName').fill('Oben');
 await page.locator('#namedClimateTemperature').selectOption('SHT4x@ch0/0x44');
 await page.locator('#namedClimateHumidity').selectOption('SHT4x@ch1/0x44');
 await refreshFixture();
 await page.locator('#saveNamedClimateButton').click();
 await idle();
 assert.deepEqual(d.virtual_sensors.items.map(item=>[item.id,item.name]),[[1,'Oben']]);
 assert((await page.locator('#namedClimateValues1').innerText()).includes('1,25 kPa'));
 d.virtual_sensors.items[0].signals=[
  {id:'climate.air_vpd_kpa',unit:'kPa',quality:'OK',value:1.42},
  {id:'climate.dew_point_c',unit:'C',quality:'STALE',value:null}
 ];
 await refreshFixture();
 const namedValues=await page.locator('#namedClimateValues1').innerText();
 assert(namedValues.includes('1,42 kPa')&&namedValues.includes('Messwert veraltet'));
 assert(!namedValues.includes('1,25 kPa'));
 await page.getByRole('button',{name:'Oben bearbeiten'}).click();
 const unavailable=d.devices.pop();
 await refreshFixture();
 assert((await page.locator('#namedClimateHumidity option:checked').innerText()).includes('Nicht verbunden'));
 await page.locator('#namedClimateName').fill('Zone A');
 const editsBeforeFault=packets.length;
 const language=lang=>page.evaluate(value=>setUiLanguage(value),lang);
 await language('en');
 assert.equal(await page.locator('#namedClimateEditorTitle').innerText(),'Edit climate sensor');
 assert.equal(await page.locator('#namedClimateName').inputValue(),'Zone A');
 assert.equal(await page.locator('#namedClimateHumidity').inputValue(),'SHT4x@ch1/0x44');
 assert.match(await page.locator('#namedClimateHumidity option:checked').innerText(),/Not connected|Disconnected/);
 await language('de');
 const savedChecks=d.settings_checks;
 for(const fault of [{pause_save_failed:true},{settings_checks:{application:false}},{settings_checks:{pause:false}}]){
  Object.assign(d,{pause_save_failed:false,settings_checks:savedChecks},fault);
  await refreshFixture();
  assert(await page.locator('#saveNamedClimateButton').isDisabled());
  assert(await page.locator('#removeNamedClimate').isDisabled());
  assert(await page.locator('#namedClimatePauseHint').isVisible());
  await page.evaluate(()=>document.getElementById('namedClimateForm').requestSubmit());
  assert.equal(packets.length,editsBeforeFault);
 }
 d.pause_save_failed=false;d.settings_checks=savedChecks;
 await refreshFixture();
 assert(await page.locator('#namedClimatePauseHint').isHidden());
 assert(await page.locator('#removeNamedClimate').isEnabled());
 assert.equal(await page.locator('#namedClimateName').inputValue(),'Zone A');
 await page.locator('#saveNamedClimateButton').click();
 await idle();
 assert.equal(d.virtual_sensors.items[0].id,1);
 assert.equal(d.virtual_sensors.items[0].name,'Zone A');
 assert.equal(d.virtual_sensors.items[0].humidity_source,'SHT4x@ch1/0x44');
 await page.getByRole('button',{name:'Zone A bearbeiten'}).click();
 changeRevisionOnSave=true;
 await page.locator('#namedClimateName').fill('Veralteter Entwurf');
 await page.locator('#saveNamedClimateButton').click();
 await idle();
 assert(!changeRevisionOnSave);
 assert.match(await page.locator('#message').innerText(),/Befehl abgelehnt/);
 await page.locator('#message summary').click();
 assert.match(await page.locator('#message').innerText(),/Controllerantwort.*Konfiguration geändert/s);
 assert.equal(d.virtual_sensors.items[0].name,'Zone A');
 await refreshFixture();
 const staleWrites=packets.length;
 await language('en');
 assert.match(await page.locator('#namedClimateStaleHint').innerText(),/Cancel this draft/);
 assert.equal(await page.locator('#namedClimateName').inputValue(),'Veralteter Entwurf');
 assert(await page.locator('#saveNamedClimateButton').isDisabled());
 assert(await page.locator('#removeNamedClimate').isDisabled());
 await page.evaluate(async()=>{await saveNamedClimate(false);await saveNamedClimate(true);});
 assert.equal(packets.length,staleWrites);
 await language('de');
 await page.locator('#namedClimateForm').getByRole('button',{name:'Abbrechen'}).click();
 await refreshFixture();
 await page.getByRole('button',{name:'Zone A bearbeiten'}).click();
 assert(await page.locator('#namedClimateStaleHint').isHidden());
 const previousBoot=d.boot_session_id;
 d.boot_session_id='fedcba9876543210';
 await refreshFixture();
 assert(await page.locator('#namedClimateStaleHint').isVisible());
 assert(await page.locator('#saveNamedClimateButton').isDisabled());
 assert(await page.locator('#removeNamedClimate').isDisabled());
 d.boot_session_id=previousBoot;
 await refreshFixture();
 assert(await page.locator('#namedClimateStaleHint').isVisible());
 assert(await page.locator('#saveNamedClimateButton').isDisabled());
 await page.getByRole('button',{name:'Zone A bearbeiten'}).click();
 await language('en');
 let deletePrompt='';
 page.once('dialog',dialog=>{deletePrompt=dialog.message();return dialog.dismiss();});
 await page.locator('#removeNamedClimate').click();
 assert.match(deletePrompt,/Remove virtual climate sensor/);
 assert.equal(packets.length,staleWrites);
 await language('de');
 page.once('dialog',dialog=>dialog.accept());
 await page.locator('#removeNamedClimate').click();
 await idle();
 assert.equal(d.virtual_sensors.items.length,0);
 d.devices.push(unavailable);
 await refreshFixture();
 const manage=async id=>{await page.locator('#nav-manage').click();if(!await page.locator('#connectorSelect').isVisible())await page.locator('#bulkEquipment').click();await page.locator('#connectorSelect').selectOption(id);};
  const save=async()=>{await page.locator('#saveEquipment').click();await idle();};
  await manage('FAN1');await page.locator('#port_FAN1_active').check();await page.locator('#port_FAN1_role').selectOption('exhaust');await page.locator('#port_FAN1_mode').selectOption('automatic');
  const clockLoss=page.locator('#port_FAN1_continue_on_clock_loss');
  assert.equal(await clockLoss.isChecked(),false);
  await clockLoss.check();
  await page.locator('#port_FAN1_sensor_add').click();let rules=page.locator('#port_FAN1_sensor_rules .sensor-rule');
  assert.equal(await rules.nth(0).locator('.rule-source option').count(),4);
  await rules.nth(0).locator('.rule-target').fill('24');await rules.nth(0).locator('.rule-min').fill('18');await rules.nth(0).locator('.rule-max').fill('30');await rules.nth(0).locator('.rule-above').fill('100');
  await page.locator('#port_FAN1_sensor_add').click();await rules.nth(1).locator('.rule-source').selectOption('SHT4x@ch1/0x44|climate.humidity_pct');await rules.nth(1).locator('.rule-target').fill('65');await rules.nth(1).locator('.rule-max').fill('75');await rules.nth(1).locator('.rule-above').fill('70');
  await rules.nth(1).getByRole('button',{name:'Höher priorisieren',exact:true}).click();assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'65');
  let before=packets.length;await rules.nth(0).locator('.rule-min').fill('80');await save();assert.equal(packets.length,before);assert((await page.locator('#message').innerText()).includes('Minimum'));await rules.nth(0).locator('.rule-min').fill('');
  const curvedRule=rules.nth(0);
  await curvedRule.locator('.rule-demand-model').selectOption('curve');
  const knots=curvedRule.locator('.curve-point');
  await knots.nth(0).locator('.curve-input').fill('55');
  await knots.nth(0).locator('.curve-percent').fill('15');
  await knots.nth(1).locator('.curve-input').fill('55');
  await knots.nth(1).locator('.curve-percent').fill('40');
  before=packets.length;
  await save();
  assert.equal(packets.length,before);
  assert.match(await page.locator('#message').innerText(),/Messwerte der Kennlinie müssen aufsteigen/);
  const ruleDraft=()=>page.evaluate(()=>Array.from(document.querySelectorAll('#port_FAN1_sensor_fields input,#port_FAN1_sensor_fields select'),
   input=>[input.className,input.value,input.checked,input.disabled]));
  const originalRules=await ruleDraft();
  await language('en');
  assert.match(await page.locator('#message').innerText(),/Curve readings must increase/);
  assert.match(await curvedRule.innerText(),/Priority 1.*Reading.*Target.*Custom curve.*Point 1.*Point 2/s);
  assert.match(await curvedRule.locator('.rule-source option:checked').textContent(),/humidity/i);
  assert.deepEqual(await ruleDraft(),originalRules);
  await language('de');
  assert.deepEqual(await ruleDraft(),originalRules);
  assert.equal(packets.length,before);
  await knots.nth(1).locator('.curve-input').fill('70');
  await curvedRule.getByRole('button',{name:'Stützpunkt hinzufügen'}).click();
  await knots.nth(2).locator('.curve-input').fill('85');
  await knots.nth(2).locator('.curve-percent').fill('100');
  await curvedRule.locator('.curve-hysteresis').fill('0.5');
  await curvedRule.locator('.curve-slew').fill('8');
  await page.locator('#port_FAN1_demand_policy').selectOption('lowest');
  await page.locator('#port_FAN1_fallback').fill('35');await save();
  assert.equal(d.fan_ports[0].continue_on_clock_loss,true);
  assert.equal(d.fan_ports[0].automation.demand_policy,'lowest');
  assert.deepEqual(d.fan_ports[0].automation.rules[0].curve,
   [{input:55,percent:15},{input:70,percent:40},{input:85,percent:100}]);
  assert.equal(d.fan_ports[0].automation.rules[0].curve_hysteresis,.5);
  assert.equal(d.fan_ports[0].automation.rules[0].curve_slew_pct_s,8);assert.equal(d.fan_ports[0].fan_role,'exhaust');assert.equal(d.fan_ports[0].automation.rules[0].source,'SHT4x@ch1/0x44');assert.equal(d.fan_ports[0].automation.rules[0].above_percent,70);assert.equal(d.fan_ports[0].automation.fallback_percent,35);
  await page.locator('#port_FAN1_demand_policy').selectOption('exclusive');
  await save();
  assert.equal(d.fan_ports[0].automation.demand_policy,'exclusive');
  const writesBeforePreview=packets.length;
  await page.evaluate(()=>startWizard('FAN1'));
  await page.locator('#wizardNext').click();
  await page.locator('#wizardNext').click();
  await rules.nth(1).locator('.rule-target').fill('25');
  await page.locator('#wizardNext').click();
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click({timeout:5000});
  const previewResult=page.locator('#wizardReview [role=status]');
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('42 %'));
  assert.match(await previewResult.innerText(),/42 %.*Priorität 1/);
  assert.equal(previews.at(-1).slot,5);
  assert.equal(previews.at(-1).configuration.fan_ports[0].automation.rules[1].target,25);
  assert.equal(previews.at(-1).configuration.fan_ports[0].automation.rules[0].curve.length,3);
  assert.equal(d.fan_ports[0].automation.rules[1].target,24);
  assert(!('test_readings' in previews.at(-1)));
  await page.getByText('Optionale Testmesswerte',{exact:true}).click();
  await page.locator('#draftReading1').fill('35.5');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('wartet noch'));
  const pendingPreview=await previewResult.innerText();
  assert.match(pendingPreview,/0 %.*Regel 1 wartet noch 5 s/);
  assert(!pendingPreview.includes('Zielbereich erreicht'));
  assert(pendingPreview.includes('Vorschau mit Testmesswerten'));
  assert.deepEqual(previews.at(-1).test_readings,[null,35.5]);
  const conditions=page.locator('#draftConditions');
  await page.setViewportSize({width:390,height:900});
  await conditions.locator('summary').click();
  await page.locator('#draftConditionEnabled').selectOption('preview');
  const operators=conditions.locator('.simulation-condition-op');
  await operators.first().selectOption('trend_below');
  await conditions.getByLabel('Trendfenster').selectOption('5');
  await conditions.getByLabel('Grenze in Messeinheiten pro Minute').fill('-1');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('11 Messwerte'));
  assert.deepEqual(previews.at(-1).condition,{op:'trend_below',rule:0,minutes:5,per_minute:-1});
  await operators.first().selectOption('mean_above');
  await conditions.getByLabel('Mittelungsfenster').selectOption('1');
  await conditions.getByLabel('Grenzwert für das Zeitmittel').fill('21');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Zeitmittel · SHT4x'));
  assert.deepEqual(previews.at(-1).condition,{op:'mean_above',rule:0,minutes:1,value:21});
  await operators.first().selectOption('gt');
  await conditions.getByLabel('Messwert für den Vergleich').selectOption('3');
  await conditions.getByLabel('Vergleichswert',{exact:true}).fill('0.0001');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/0,0001$/);
  await language('en');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/Median of 3 samples.*0\.0001$/);
  await language('de');
  await conditions.getByLabel('Vergleichswert',{exact:true}).fill('25');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Rohwert 30'));
  assert.deepEqual(previews.at(-1).condition,{op:'gt',rule:0,value:25,median_samples:3});
  await conditions.getByLabel('Vergleichen mit').selectOption('target');
  await conditions.getByLabel('Offset zum Sollwert').fill('2');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Vergleichswert mit Offset 27'));
  assert.deepEqual(previews.at(-1).condition,{op:'gt',rule:0,right_target_rule:0,offset:2});
  await conditions.getByLabel('Vergleichen mit').selectOption('history');
  await conditions.getByLabel('Minuten zurück').fill('3');
  await conditions.getByLabel('Offset zum zweiten Messwert').fill('1.5');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Bedingung:'));
  assert.deepEqual(previews.at(-1).condition,{op:'gt',rule:0,right_rule:0,offset:1.5,lookback_minutes:3});
  assert.match(await conditions.locator('#draftConditionText').innerText(),/vor 3 min/);
  assert.match(await previewResult.innerText(),/Verlauf für Bedingung 1 · SHT4x@ch0.0x44 · Messwert 16 · 2 s/);
  await operators.nth(0).selectOption('and');
  await operators.nth(2).selectOption('not');
  await operators.nth(3).selectOption('is_valid');
  await conditions.getByRole('button',{name:'Bedingung hinzufügen',exact:true}).press('Space');
  assert.equal(await operators.count(),5);
  assert(await operators.nth(4).evaluate(input=>input===document.activeElement));
  await operators.nth(4).selectOption('is_invalid');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/UND Regel 1.*messwert ungültig/i);
  await conditions.getByRole('button',{name:'Bedingung entfernen',exact:true}).last().tap();
  assert.equal(await operators.count(),4);
  assert(await operators.nth(2).evaluate(input=>input===document.activeElement));
  assert.match(await conditions.locator('#draftConditionText').innerText(),/Regel 1.*über dem Sollwert UND NICHT .*messwert gültig/i);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Bedingung: nicht erfüllt'));
  assert.match(await previewResult.innerText(),/Anforderung mit Bedingung: 0 %/);
  assert.match(await previewResult.innerText(),/Bei unveränderten Eingangswerten wechselt die Bedingung .* auf erfüllt/);
  assert.deepEqual(await conditions.locator('.condition-verdict').allTextContents(),['Nicht erfüllt','Erfüllt','Unbekannt','Unbekannt']);
  const savedVerdicts=previews.length,savedWrites=packets.length;
  await language('en');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/Rule 1.*above target AND NOT .*reading valid/i);
  assert.deepEqual(await conditions.locator('.condition-verdict').allTextContents(),['Not met','Met','Unknown','Unknown']);
  assert.deepEqual(await operators.evaluateAll(nodes=>nodes.map(n=>n.value)),['and','above_target','not','is_valid']);
  await language('de');
  assert.equal(previews.length,savedVerdicts);
  assert.equal(packets.length,savedWrites);
  assert.deepEqual(previews.at(-1).condition,{op:'and',args:[{op:'above_target',rule:0},{op:'not',args:[{op:'is_valid',rule:0}]}]});
  await operators.nth(1).selectOption('time_window');
  await conditions.getByLabel('Von',{exact:true}).fill('22:00');
  await conditions.getByLabel('Bis',{exact:true}).fill('06:00');
  await conditions.getByLabel('Samstag',{exact:true}).uncheck();
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Bedingung: nicht erfüllt'));
  assert.deepEqual(previews.at(-1).condition.args[0],{op:'time_window',start_minute:1320,end_minute:360,weekdays:95});
  await operators.nth(1).selectOption('date_range');
  await conditions.getByLabel('Erster Tag',{exact:true}).fill('2028-02-29');
  await conditions.getByLabel('Letzter Tag',{exact:true}).fill('2028-03-01');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/Vom 29.02.2028 bis 01.03.2028/);
  await language('en');
  assert.match(await conditions.locator('#draftConditionText').innerText(),/From 2028-02-29 to 2028-03-01/);
  await language('de');
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('Bedingung: nicht erfüllt'));
  assert.deepEqual(previews.at(-1).condition.args[0],{op:'date_range',start_date:20280229,end_date:20280301});
  await page.locator('#draftConditionEnabled').selectOption('save');
  const writesBeforeCalendarSave=packets.length;
  await page.locator('#wizardNext').click();
  assert.equal(packets.length,writesBeforeCalendarSave);
  assert.match(await page.locator('#wizardError').innerText(),/Bei Uhrausfall weiter regeln/);
  await page.locator('#draftConditionEnabled').selectOption('preview');
  await operators.nth(1).selectOption('above_target');
  await page.locator('#draftReplayMinutes').selectOption('15');
  assert(await page.locator('#draftReading1').isHidden());
  await page.locator('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview [role=status]')?.textContent.includes('2 Messpunkte'));
  assert.match(await previewResult.innerText(),/2 Messpunkte.*1 mit fehlenden Eingängen/);
  await page.getByText('Ergebnisse pro Messpunkt',{exact:true}).click();
  assert.match(await page.locator('#wizardReview ol').innerText(),/Nicht ausgewertet · Messwerte fehlen, Ersatzverhalten · Bedingung: unbekannt.*42 % · Regel 1 · Bedingung: erfüllt/s);
  const previewCount=previews.length;
  await language('en');
  assert.match(await previewResult.innerText(),/2 samples.*1 with missing inputs/);
  assert.match(await page.locator('#wizardReview ol').innerText(),/Not evaluated.*Condition: unknown.*42 % · Rule 1 · Condition: met/s);
  await language('de');
  assert.equal(previews.length,previewCount);
  const failures=await page.evaluate(()=>{
   const rule={signal:'climate.temperature_c',source_policy:{sources:['x','y'],quorum:1,max_spread:3}};
   const draft={condition:{op:'is_valid',rule:0},replay_minutes:5,replay_rule_priority:1};
   const sample={uptime_ms:0xffffff00,demand_percent:40,winning_rule:0,missing_mask:0,
    source_selection:[0,'primary','OK'],condition_result:'TRUE',gated_demand_percent:40};
   const report={minutes:5,interval_s:30,source_policy:{priority:1,signal:rule.signal,...rule.source_policy},
    frames:[sample,{...sample,uptime_ms:(sample.uptime_ms+30000)>>>0,condition_result:'UNKNOWN',gated_demand_percent:null}]};
   const check=r=>validAutomationReplay(r,draft,[rule]);
   if(!check(report))return ['millis wrap'];
   const faults=[
    r=>r.minutes=15,r=>r.interval_s=60,r=>r.frames[1].uptime_ms=0xffffff00,r=>r.frames[1].uptime_ms=300001,
    r=>r.frames[1].gated_demand_percent=0,r=>r.frames[0].gated_demand_percent=39,r=>r.frames[0].condition_result='FALSE',
    r=>r.frames[0].missing_mask=2,r=>r.frames[0].winning_rule=1,r=>r.frames[0].demand_percent=101,
    r=>r.frames[0].source_selection[0]=2,r=>r.source_policy.sources.reverse(),r=>r.source_policy.priority=2,
    r=>r.source_policy.quorum=2,r=>r.source_policy.max_spread=4,r=>r.source_policy.signal='light.lux',
    r=>r.frames[1].epoch_s=-1,r=>r.temperature_preview={}
   ];
   return faults.flatMap((fault,i)=>{const r=structuredClone(report);fault(r);return check(r)?[i]:[];});
  });
  assert.deepEqual(failures,[]);
  assert.equal(previews.at(-1).replay_minutes,15);
  assert(!('test_readings' in previews.at(-1)));
  assert.equal(previews.at(-1).condition.op,'and');
  assert.equal(packets.length,writesBeforePreview);
  await page.locator('#draftReplayMinutes').selectOption('0');
  await page.locator('#draftConditionEnabled').selectOption('save');
  const persistedTree=previews.find(preview=>preview.condition?.op==='and').condition;
  await page.locator('#wizardNext').click();
  await idle();
  assert.deepEqual(d.fan_ports[0].automation.condition,persistedTree);
  assert.equal(d.rest_mode.enabled,true);
  await page.reload();await idle();
  await page.evaluate(()=>startWizard('FAN1'));
  await page.locator('#wizardNext').click();
  await page.locator('#wizardNext').click();
  await page.locator('#wizardNext').click();
  await page.locator('#draftConditions summary').click();
  assert.equal(await page.locator('#draftConditionEnabled').inputValue(),'save');
  assert.equal(await page.locator('#draftConditions .simulation-condition-op').nth(2).inputValue(),'not');
  await page.locator('#draftConditionEnabled').selectOption('off');
  await page.locator('#wizardNext').click();
  await idle();
  assert(!d.fan_ports[0].automation.condition);
  await page.reload();await idle();await manage('FAN1');assert.equal(await rules.nth(1).locator('.rule-target').inputValue(),'25');assert.equal(await page.locator('#port_FAN1_role').inputValue(),'exhaust');assert.equal(await page.locator('#port_FAN1_demand_policy').inputValue(),'exclusive');assert.equal(await rules.nth(0).locator('.curve-point').count(),3);
  assert.equal(await clockLoss.isChecked(),true);
  d.devices=[];await refreshFixture();assert.equal(await rules.nth(1).locator('.rule-target').inputValue(),'25');assert((await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('Nicht verbunden'));await save();assert.equal(d.fan_ports[0].automation.rules.length,2);
  d.devices=[{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]}];await refreshFixture();assert(!(await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('Nicht verbunden'));assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'65');
  await manage('FAN2');await page.locator('#port_FAN2_active').check();await page.locator('#port_FAN2_role').selectOption('circulation');await page.locator('#port_FAN2_mode').selectOption('scheduled');await page.locator('#port_FAN2_pattern').selectOption('interval');await page.locator('#port_FAN2_every').fill('180');await page.locator('#port_FAN2_interval_duration').fill('10');await page.locator('#port_FAN2_interval_percent').fill('40');await save();assert.deepEqual(d.fan_ports[1].plan.interval,{every_minutes:180,anchor_minute:0,duration_minutes:10,percent:40});
  await page.locator('#nav-overview').click();await page.click('#fanCard1 .device-row>summary');await page.click('#fanCard2 .device-row>summary');assert((await page.locator('#fanCard2').innerText()).includes('Alle 180 min'));
  await page.click('#fanCard1 .saved-rules summary');
  assert((await page.locator('#fanCard1').innerText()).includes('Ziel 65'));
  // Clock-loss continuation can only be active outside Pause.
  const wasPaused=d.rest_mode.enabled;
  d.rest_mode.enabled=false;
  d.fan_ports[0].automation_status={execution_block:'NONE',continuing_without_clock:true};
  await refreshFixture();
  await page.locator('#diagnosis_FAN1 summary').click();
  await page.locator('#diagnosis_FAN1').getByText('Sensorregelung bei Uhrausfall aktiv',{exact:false}).waitFor();
  d.rest_mode.enabled=wasPaused;
  delete d.fan_ports[0].automation_status;
  await page.reload();await idle();await manage('FAN2');assert.equal(await page.locator('#port_FAN2_pattern').inputValue(),'interval');assert.equal(await page.locator('#port_FAN2_interval_percent').inputValue(),'40');
  // Sensor-driven bounded pump and relay validation.
  d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.humidity_pct',unit:'%',valid:true,value:50}]}];
  await refreshFixture();await manage('OUT5_1');await page.locator('#port_OUT5_1_active').check();await page.locator('#port_OUT5_1_profile').selectOption('pump');await page.locator('#port_OUT5_1_mode').selectOption('automatic');await page.locator('#port_OUT5_1_sensor_add').click();const pump=page.locator('#port_OUT5_1_sensor_rules .sensor-rule');await pump.locator('.rule-direction').selectOption('raise');await pump.locator('.rule-target').fill('60');await page.locator('#port_OUT5_1_sensor_pulse').fill('0.5');await page.locator('#port_OUT5_1_sensor_cooldown').fill('60');await save();const assigned=d.equipment.find(e=>e.profile==='pump');assert(assigned,await page.locator('#message').innerText());assert.equal(assigned.automation.pulse_ms,500);assert.equal(assigned.automation.cooldown_s,3600);assert.equal(assigned.automation.fallback_percent,0);
  await pump.locator('.rule-max').fill('80');await pump.locator('.rule-above').fill('50');before=packets.length;await save();assert.equal(packets.length,before);assert((await page.locator('#message').innerText()).includes('0 oder 100'));await pump.locator('.rule-above').fill('0');await save();
  assert.equal(await page.locator('#port_OUT5_1_continue_on_clock_loss').count(),0);
  const cooldownField=page.locator('#port_OUT5_1_sensor_cooldown');
  const beforeCooldown=packets.length;
  const checkedTimes=await page.evaluate(()=>{
   const field=document.createElement('input');
   field.type='number';field.step='any';
   let checked=0;
   for(let seconds=60;seconds<=86400;seconds++){
    field.value=String(seconds/60);
    if(cooldownSeconds(field.valueAsNumber)!==seconds)return -seconds;
    checked++;
   }
   return checked;
  });
  assert.equal(checkedTimes,86341);
  for(const value of ['','0.5','1.001','1440.1']){
   await cooldownField.fill(value);
   await save();
   assert.match(await page.locator('#message').innerText(),/Mindestpause ungültig/);
   assert.equal(packets.length,beforeCooldown);
  }
  await cooldownField.fill(String(62/60));
  await language('en');
  assert.match(await page.locator('#port_OUT5_1_sensor_fields').innerText(),/No watering without a sensor.*Cooldown after run/s);
  assert.equal(await cooldownField.inputValue(),String(62/60));
  await language('de');
  await save();
  assert.equal(d.equipment.find(e=>e.profile==='pump').automation.cooldown_s,62);
  await manage('FAN1');await page.locator('#port_FAN1_mode').selectOption('manual');await save();assert.equal(d.fan_ports[0].automation.rules.length,2);await page.locator('#port_FAN1_mode').selectOption('automatic');assert.equal(await rules.count(),2);
  assert(!('continue_on_clock_loss' in d.fan_ports[0]));
  // Deactivation never requires completing an unfinished sensor rule.
  await rules.nth(0).locator('.rule-target').fill('');await page.locator('#port_FAN1_active').uncheck();await save();assert.equal(d.fan_ports[0].enabled,false);
  d.devices[0].air_vpd_kpa=1.15;
  await refreshFixture();
  await manage('OUT5_1');
  assert.equal(await page.locator('#port_OUT5_1_sensor_rules option[value$="air_vpd_kpa"]').count(),0);
  await manage('FAN1');
  await page.locator('#port_FAN1_active').check();
  await page.locator('#port_FAN1_mode').selectOption('automatic');
  await page.locator('#port_FAN1_sensor_add').click();
  await rules.nth(0).locator('.rule-source').selectOption('SHT4x@ch0/0x44|climate.air_vpd_kpa');
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  await rules.nth(0).locator('.rule-target').fill('1.25');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.air_vpd_kpa');
  assert.equal(d.fan_ports[0].automation.rules[0].target,1.25);
  const namedSource='virtual/000000000000/2';
  d.virtual_sensors.items.push({id:2,source:namedSource,name:'Abluftzone',air_vpd_kpa:1.25,
    temperature_source:'SHT4x@ch0/0x44',humidity_source:'SHT4x@ch1/0x44',in_use:false,signals:[
     {id:'climate.air_vpd_kpa',value:1.25,unit:'kPa',quality:'OK'},
     {id:'climate.dew_point_c',value:12,unit:'C',quality:'OK'},
     {id:'climate.absolute_humidity_g_m3',value:null,unit:'g/m³',quality:'STALE'},
     {id:'climate.wet_bulb_estimated_c',value:15,unit:'C',quality:'OK'},
     {id:'climate.saturation_vapor_pressure_kpa',value:2.5,unit:'kPa',quality:'OK'},
     {id:'climate.vapor_pressure_kpa',value:1.25,unit:'kPa',quality:'OK'},
     {id:'climate.dew_point_margin_k',value:2,unit:'K',quality:'OK'},
     {id:'climate.leaf_vpd_kpa',value:0.8,unit:'kPa',quality:'OK'},
     {id:'climate.co2_difference_ppm',value:-185,unit:'ppm',quality:'OK'},
     {id:'climate.temperature_difference_k',value:-10,unit:'K',quality:'OK'},
     {id:'climate.humidity_difference_pp',value:-25,unit:'pp',quality:'OK'},
     {id:'climate.drying_potential_g_kg',value:-14.59,unit:'g/kg',quality:'OK'}
    ]});
  await refreshFixture();
  await rules.nth(0).locator('.rule-source').selectOption(namedSource+'|climate.air_vpd_kpa');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].source,namedSource);
  await rules.nth(0).locator('.rule-source').selectOption(namedSource+'|climate.wet_bulb_estimated_c');
  assert((await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('geschätzt'));
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  await rules.nth(0).locator('.rule-target').fill('14');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.wet_bulb_estimated_c');
  await rules.nth(0).locator('.rule-source').selectOption(namedSource+'|climate.dew_point_c');
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  await rules.nth(0).locator('.rule-target').fill('-5');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.dew_point_c');
  await rules.nth(0).locator('.rule-source').selectOption(namedSource+'|climate.absolute_humidity_g_m3');
  assert((await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('kein gültiger Wert'));
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  await rules.nth(0).locator('.rule-target').fill('10');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.absolute_humidity_g_m3');
  for(const [signal,target] of [['climate.saturation_vapor_pressure_kpa','2.25'],
    ['climate.vapor_pressure_kpa','1.05'], ['climate.leaf_vpd_kpa','-0.25']]){
   const key=namedSource+'|'+signal;
   await rules.nth(0).locator('.rule-source').selectOption(key);
   assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
   assert.equal(await rules.nth(0).locator('.rule-target').getAttribute('step'),'.01');
   assert.equal(await rules.nth(0).locator('.rule-band').inputValue(),'0.5');
   await rules.nth(0).locator('.rule-target').fill(target);
   await save();
   assert.equal(d.fan_ports[0].automation.rules[0].signal,signal);
   assert.equal(d.fan_ports[0].automation.rules[0].source,namedSource);
   assert.equal(d.fan_ports[0].automation.rules[0].target,Number(target));
   assert.equal(await rules.nth(0).locator('.rule-source').inputValue(),key);
   assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),target);
  }
  // A second named sensor uses the estimated mode and keeps its distinct signal ID.
  const estimatedSource='virtual/000000000000/3';
  d.virtual_sensors.items.push({id:3,source:estimatedSource,name:'Pflanzenzone',signals:[
    {id:'climate.leaf_vpd_estimated_kpa',value:0.9,unit:'kPa',quality:'OK'},
    {id:'climate.drying_potential_estimated_g_kg',value:-12.89,unit:'g/kg',quality:'OK'}
  ]});
  await refreshFixture();
  const leafRule=rules.nth(0);
  await leafRule.locator('.rule-source').selectOption(estimatedSource+'|climate.leaf_vpd_estimated_kpa');
  assert((await leafRule.locator('.rule-source option:checked').innerText()).includes('geschätzt'));
  await leafRule.locator('.rule-target').fill('0.9');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].source,estimatedSource);
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.leaf_vpd_estimated_kpa');
  const co2Key=namedSource+'|climate.co2_difference_ppm';
  await rules.nth(0).locator('.rule-source').selectOption(co2Key);
  assert((await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('[ppm]'));
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  assert.equal(await rules.nth(0).locator('.rule-band').inputValue(),'400');
  await rules.nth(0).locator('.rule-target').fill('-250');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.co2_difference_ppm');
  assert.equal(d.fan_ports[0].automation.rules[0].target,-250);
  assert.equal(await rules.nth(0).locator('.rule-source').inputValue(),co2Key);
  for(const [signal,unit,target,band] of [
    ['climate.temperature_difference_k','K','-12','4'],
    ['climate.humidity_difference_pp','Prozentpunkte','-30','10']
  ]){
   const key=namedSource+'|'+signal;
   const rule=rules.nth(0);
   await rule.locator('.rule-source').selectOption(key);
   assert((await rule.locator('.rule-source option:checked').innerText()).includes('['+unit+']'));
   assert.equal(await rule.locator('.rule-target').inputValue(),'');
   assert.equal(await rule.locator('.rule-band').inputValue(),band);
   await rule.locator('.rule-target').fill(target);
   await save();
   assert.equal(d.fan_ports[0].automation.rules[0].signal,signal);
   assert.equal(d.fan_ports[0].automation.rules[0].target,Number(target));
   assert.equal(await rule.locator('.rule-source').inputValue(),key);
  }
  for(const [source,signal,target,label] of [
    [namedSource,'climate.drying_potential_g_kg','-16','Trocknungspotenzial [g/kg]'],
    [estimatedSource,'climate.drying_potential_estimated_g_kg','-14','Trocknungspotenzial (geschätzt) [g/kg]']
  ]){
   const key=source+'|'+signal;
   const rule=rules.nth(0);
   await rule.locator('.rule-source').selectOption(key);
   assert((await rule.locator('.rule-source option:checked').innerText()).includes(label));
   assert.equal(await rule.locator('.rule-band').inputValue(),'2');
   await rule.locator('.rule-target').fill(target);
   await save();
   assert.equal(d.fan_ports[0].automation.rules[0].source,source);
   assert.equal(d.fan_ports[0].automation.rules[0].signal,signal);
   assert.equal(d.fan_ports[0].automation.rules[0].target,Number(target));
   assert.equal(await rule.locator('.rule-source').inputValue(),key);
  }
  const marginKey=namedSource+'|climate.dew_point_margin_k';
  await rules.nth(0).locator('.rule-source').selectOption(marginKey);
  assert((await rules.nth(0).locator('.rule-source option:checked').innerText()).includes('Taupunktabstand'));
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'');
  assert.equal(await rules.nth(0).locator('.rule-band').inputValue(),'4');
  await rules.nth(0).locator('.rule-target').fill('-2');
  await save();
  assert.equal(d.fan_ports[0].automation.rules[0].signal,'climate.dew_point_margin_k');
  assert.equal(d.fan_ports[0].automation.rules[0].source,namedSource);
  assert.equal(d.fan_ports[0].automation.rules[0].target,-2);
  assert.equal(await rules.nth(0).locator('.rule-source').inputValue(),marginKey);
  assert.equal(await rules.nth(0).locator('.rule-target').inputValue(),'-2');
  d.virtual_sensors.items.pop();
  d.virtual_sensors.items[0].in_use=true;
  d.virtual_sensors.items[0].rule_input_locks={margin:true,comparison:true,drying:true};
  await refreshFixture();
  await page.locator('#nav-sensors').click();
  await page.getByRole('button',{name:'Abluftzone bearbeiten'}).click();
  assert(await page.locator('#namedClimateRuleHint').isVisible());
  assert.match(await page.locator('#namedClimateRuleHint').innerText(),/Gespeicherte Regeln.*Regel 1 \(Taupunktabstand\)/);
  assert(await page.locator("#namedMarginEnabled").isDisabled());
  assert(await page.locator("#namedComparisonReference").isDisabled());
  assert(await page.locator("#namedDryingMode").isDisabled());
  assert(await page.locator("#namedLeafMode").isEnabled());
  assert(await page.locator('#namedClimateTemperature').isDisabled());
  assert(await page.locator('#removeNamedClimate').isDisabled());
  assert(await page.locator('#namedClimateName').isEditable());
  await page.locator('#namedClimateForm').getByRole('button',{name:'Abbrechen'}).click();
  nextVirtualId=3;
  for(const channel of [3,4])d.devices.push({type:'SCD41',source:'SCD41@ch'+channel+'/0x62',channel,address:98,
   signals:[{id:'climate.co2_ppm',unit:'ppm',valid:true,value:channel===3?535:720}]});
  d.devices[0].signals.push({id:'climate.temperature_c',unit:'C',valid:true,value:22});
  await refreshFixture();
  await page.locator('#addNamedClimate').click();
  await page.locator('#namedClimateName').fill('Scheibe');
  await page.locator('#namedClimateTemperature').selectOption('SHT4x@ch0/0x44');
  await page.locator('#namedClimateHumidity').selectOption('SHT4x@ch0/0x44');
  await page.locator('#namedMarginEnabled').check();
  await page.locator('#namedMarginSurface').selectOption('SHT4x@ch0/0x44');
  await page.locator('#namedMarginDewPoint').selectOption('2');
  assert(await page.locator('#namedDryingFields').isHidden());
  await page.getByLabel('Mit welchem Klimasensor vergleichen?').selectOption('2');
  const drying=page.getByLabel('Luftdruck für den Feuchtevergleich');
  assert(await drying.locator('option[value="measured"]').evaluate(option=>option.disabled));
  await drying.selectOption('standard');
  assert(await page.getByLabel('Luftdruck am Messort').isHidden());
  await page.getByRole('checkbox',{name:'CO₂ vergleichen'}).check();
  const co2Source=page.getByLabel('CO₂ am Messort'),co2Reference=page.getByLabel('CO₂ an der Referenz');
  assert.equal(await co2Source.locator('option').count(),3);
  await co2Source.selectOption('SCD41@ch3/0x62');
  assert(await co2Reference.locator('option[value="SCD41@ch3/0x62"]').evaluate(option=>option.disabled));
  await co2Reference.selectOption('SCD41@ch4/0x62');
  await page.locator('#namedLeafMode').selectOption('estimated');
  assert(await page.locator('#namedLeafSourceField').isHidden());
  await page.locator('#namedLeafOffset').fill('-2');
  const beforeLanguage=packets.length;
  const namedValuesSnapshot=()=>page.evaluate(()=>Array.from(document.querySelectorAll('#namedClimateForm input,#namedClimateForm select'),
   e=>[e.id,e.value,e.checked,e.disabled]));
  const beforeLanguageValues=await namedValuesSnapshot();
  await language('en');
  assert.equal(await page.locator('#namedClimateEditorTitle').innerText(),'Add climate sensor');
  assert.match(await page.locator('#namedClimateForm').innerText(),/Dew point from.*Drying potential.*Compare CO₂.*Leaf VPD/s);
  assert.deepEqual(await namedValuesSnapshot(),beforeLanguageValues);
  assert(await page.locator('#namedCo2Reference option[value="SCD41@ch3/0x62"]').evaluate(option=>option.disabled));
  await language('de');
  assert.deepEqual(await namedValuesSnapshot(),beforeLanguageValues);
  assert.equal(packets.length,beforeLanguage);
  await page.locator('#saveNamedClimateButton').click();
  await idle();
  assert.equal(packets.at(-1).margin.dew_point_source_id,2);
  assert.equal(packets.at(-1).comparison_reference_id,2);
  assert.deepEqual(packets.at(-1).drying_potential,{pressure_mode:'standard'});
  assert((await page.locator('#namedClimateValues3').innerText()).includes('Trocknungspotenzial (geschätzt)'));
  assert((await page.locator('#namedClimateValues3').innerText()).includes('1,9 g/kg'));
  assert.deepEqual(packets.at(-1).co2_comparison,{source:'SCD41@ch3/0x62',reference_source:'SCD41@ch4/0x62'});
  assert((await page.locator('#namedClimateValues3').innerText()).includes('-185 ppm'));
  const comparison=await page.locator('#namedClimateValues3').innerText();
  assert(comparison.includes('Abluftzone')&&comparison.includes('-1 K')&&comparison.includes('-5 Prozentpunkte'));
  assert.equal(packets.at(-1).margin.surface_signal,'climate.temperature_c');
  assert((await page.locator('#namedClimateValues3').innerText()).includes('12,5 K'));
  assert.deepEqual(packets.at(-1).leaf_vpd,{mode:'estimated',offset_k:-2});
  assert((await page.locator('#namedClimateValues3').innerText()).includes('Blatt-VPD (geschätzt)'));
  const comparingSensor=d.virtual_sensors.items.find(item=>item.id===3);
  comparingSensor.source='virtual/000000000000/3';
  const originalFan=d.fan_ports[1];
  d.fan_ports[1]={...originalFan,name:'Vergleichsgerät',automation:{fallback_percent:0,rules:[
   {source:comparingSensor.source,signal:'climate.temperature_difference_k',direction:'lower',target:2},
   {source:comparingSensor.source,signal:'climate.air_vpd_kpa',direction:'lower',target:1}
  ]}};
  await refreshFixture();
  await page.getByRole('button',{name:'Abluftzone bearbeiten'}).click();
  const impact=await page.locator('#namedClimateRuleHint').innerText();
  assert.match(impact,/Virtuelle Sensoren · Scheibe/);
  await language('en');
  assert.match(await page.locator('#namedClimateRuleHint').innerText(),/Virtual sensors · Scheibe.*Saved rules.*Vergleichsgerät · Rule 1.*Remove these assignments/);
  assert(await page.locator('#removeNamedClimate').isDisabled());
  await language('de');
  assert.match(impact,/Vergleichsgerät · Regel 1 \(Temperaturdifferenz\)/);
  assert(!impact.includes('Vergleichsgerät · Regel 2'));
  assert(await page.locator('#removeNamedClimate').isDisabled());
  const writesBeforeBlockedRemoval=packets.length;
  await page.evaluate(()=>saveNamedClimate(true));
  assert.equal(packets.length,writesBeforeBlockedRemoval);
  d.fan_ports[1]=originalFan;
  await refreshFixture();
  await page.getByRole('button',{name:'Scheibe bearbeiten'}).click();
  const comparisonReference=page.getByLabel('Mit welchem Klimasensor vergleichen?');
  assert.equal(await comparisonReference.inputValue(),'2');
  assert.equal(await comparisonReference.locator('option[value="3"]').count(),0);
  assert.equal(await drying.inputValue(),'standard');
  d.devices.push({type:'BME280',source:'BME280@ch5/0x76',channel:5,address:118,
   signals:[{id:'climate.pressure_hpa',unit:'hPa',valid:true,value:900}]});
  await refreshFixture();
  await drying.selectOption('measured');
  await page.getByLabel('Luftdruck am Messort').selectOption('BME280@ch5/0x76');
  await page.getByLabel('Luftdruck an der Referenz').selectOption('BME280@ch5/0x76');
  await page.locator('#saveNamedClimateButton').click();
  await idle();
  assert.deepEqual(packets.at(-1).drying_potential,{pressure_mode:'measured',
   pressure_source:'BME280@ch5/0x76',reference_pressure_source:'BME280@ch5/0x76'});
  await page.getByRole('button',{name:'Scheibe bearbeiten'}).click();
  await comparisonReference.selectOption('');
  assert(await page.locator('#namedDryingFields').isHidden());
  assert.equal(await co2Reference.inputValue(),'SCD41@ch4/0x62');
  await page.getByRole('checkbox',{name:'CO₂ vergleichen'}).uncheck();
  assert(await co2Reference.isDisabled());
  await page.locator('#namedLeafMode').selectOption('measured');
  assert(await page.locator('#namedLeafOffsetField').isHidden());
  await page.locator('#namedLeafSource').selectOption('SHT4x@ch0/0x44');
  await page.locator('#saveNamedClimateButton').click();
  await idle();
  assert.equal(packets.at(-1).comparison_reference_id,null);
  assert.equal(packets.at(-1).drying_potential,null);
  assert.equal(packets.at(-1).co2_comparison,null);
  assert.deepEqual(packets.at(-1).leaf_vpd,{mode:'measured',
   temperature_source:'SHT4x@ch0/0x44',temperature_signal:'climate.temperature_c'});
  assert((await page.locator('#namedClimateValues3').innerText()).includes('gemessene Blatttemperatur'));
  const namedAir=page.locator('#namedLeafAir');
  await page.getByRole('button',{name:'Scheibe bearbeiten'}).click();
  assert.equal(await namedAir.inputValue(),'');
  await namedAir.selectOption('2');
  await language('en');
  assert.equal(await namedAir.inputValue(),'2');
  assert.match(await page.locator('#namedLeafAirField').innerText(),/Vapor pressure for leaf VPD/);
  await language('de');
  await page.locator('#saveNamedClimateButton').click();
  await idle();
  assert.deepEqual(packets.at(-1).leaf_vpd,{mode:'measured_named_air',temperature_source:'SHT4x@ch0/0x44',
   temperature_signal:'climate.temperature_c',vapor_pressure_source_id:2,vapor_pressure_signal:'climate.vapor_pressure_kpa'});
  await page.getByRole('button',{name:'Scheibe bearbeiten'}).click();
  assert.equal(await namedAir.inputValue(),'2');
  assert.equal(await page.locator('#namedLeafMode').inputValue(),'measured');
  await page.locator('#namedLeafMode').selectOption('estimated');
  await page.locator('#namedLeafOffset').fill('-1');
  await page.locator('#saveNamedClimateButton').click();
  await idle();
  assert.deepEqual(packets.at(-1).leaf_vpd,{mode:'estimated_named_air',offset_k:-1,
   vapor_pressure_source_id:2,vapor_pressure_signal:'climate.vapor_pressure_kpa'});
  assert.match(await page.locator('#namedClimateValues3').innerText(),/Blatt-VPD \(geschätzt\).*Dampfdruck für Blatt-VPD.*Abluftzone/s);
  const actualSensors=d.virtual_sensors.items,unchangedPackets=packets.length;
  // Current firmware supplies a signals array even when a result is stale.
  const liveLeaf={...actualSensors.find(x=>x.id===3),source:'virtual/000000000000/3',
   comparison_reference_id:2,
   margin:{surface_temperature_source:'SHT4x@ch0/0x44',dew_point_source_id:2},
   drying_potential:{pressure_mode:'measured',pressure_source:'BME280@ch5/0x76',reference_pressure_source:'BME280@ch6/0x76'},
   signals:[{id:'climate.leaf_vpd_estimated_kpa',unit:'kPa',quality:'STALE',value:null}]};
  d.virtual_sensors.items=actualSensors.map(item=>item.id===3?liveLeaf:item);
  await refreshFixture();
  const detail=page.locator('#namedClimateValues3');
  assert.match(await detail.innerText(),/Dampfdruck für Blatt-VPD\s*Abluftzone/);
  assert.match(await detail.innerText(),/Taupunkt von\s*Abluftzone/);
  assert.match(await detail.innerText(),/Temperatur am Messpunkt\s*SHT4x@ch0/);
  assert.match(await detail.innerText(),/Luftdruck am Messort\s*BME280@ch5.*Luftdruck an der Referenz\s*BME280@ch6/s);
  assert.match(await detail.innerText(),/Blatttemperatur-Offset\s*-1 K/);
  await language('en');
  assert.match(await detail.innerText(),/Vapor pressure for leaf VPD\s*Abluftzone/);
  assert.match(await detail.innerText(),/Leaf temperature offset\s*-1 K/);
  liveLeaf.leaf_vpd={...liveLeaf.leaf_vpd,offset_k:-0.004,vapor_pressure_source_id:99};
  await refreshFixture();
  assert.match(await detail.innerText(),/Vapor pressure for leaf VPD\s*Missing reference/);
  assert.match(await detail.innerText(),/Leaf temperature offset\s*-0\.004 K/);
  liveLeaf.leaf_vpd={mode:'measured',temperature_source:'SHT4x@ch1/0x44',temperature_signal:'climate.temperature_c'};
  liveLeaf.signals=[{id:'climate.leaf_vpd_kpa',unit:'kPa',quality:'OK',value:1.25}];
  liveLeaf.drying_potential={pressure_mode:'standard'};
  await refreshFixture();
  assert.match(await detail.innerText(),/Temperature at the leaf\s*SHT4x@ch1/);
  assert.match(await detail.innerText(),/Vapor pressure for leaf VPD\s*This climate sensor/);
  assert.doesNotMatch(await detail.innerText(),/Leaf temperature offset|BME280|NaN/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.equal(packets.length,unchangedPackets);
  await language('de');
  const zone=(id,dependency)=>({...actualSensors[0],id,source:'virtual/000000000000/'+id,name:'Zone '+id,
   in_use:false,rule_input_locks:undefined,margin:dependency?{dew_point_source_id:dependency,
    surface_temperature_source:'SHT4x@ch0/0x44'}:undefined});
  d.virtual_sensors.items=[zone(3,2),zone(2,1),zone(1),zone(4)];
  await refreshFixture();
  await page.locator('#addNamedClimate').click();
  const blockedDew=id=>page.locator('#namedMarginDewPoint option[value="'+id+'"]').evaluate(option=>option.disabled);
  assert(!await blockedDew(2));
  assert(await blockedDew(3));
  assert(await namedAir.locator('option[value="3"]').evaluate(option=>option.disabled));
  assert(!await page.locator('#namedComparisonReference option[value="3"]').evaluate(option=>option.disabled));
  await page.locator('#namedClimateForm').getByRole('button',{name:'Abbrechen'}).click();
  await page.getByRole('button',{name:'Zone 1 bearbeiten'}).click();
  assert(await blockedDew(2));  // Would close a cycle.
  assert(await blockedDew(4));  // Existing consumers would reach level four.
  assert(await namedAir.locator('option[value="2"]').evaluate(option=>option.disabled));
  await page.locator('#namedClimateForm').getByRole('button',{name:'Abbrechen'}).click();
  assert.equal(packets.length,unchangedPackets);
  d.virtual_sensors.items=actualSensors;
  await refreshFixture();
  for(const width of [390,768]){await page.setViewportSize({width,height:900});for(const tab of ['overview','manage','settings']){await page.evaluate(t=>showView(t),tab);assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}}
  assert.deepEqual(errors,[]);console.log('Automation UI passed: concrete sensor signals, goals/limits/actions, priority, validation, reload, missing source, fan roles, intervals, bounded pump, removal and mobile');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
