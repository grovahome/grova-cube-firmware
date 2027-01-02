// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950}});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
  let previewRevision=null,statusOffline=false;
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();if(req.url().endsWith('/api/v1/status?compression=deflate'))return statusOffline?route.abort('connectionfailed'):route.fulfill({json:d});
   if(req.url().endsWith('/api/v1/automation/preview?slot=5')){
    assert.equal(req.method(),'GET');
    return route.fulfill({json:{simulation:true,slot:5,equipment_revision:previewRevision??d.equipment_revision,
     automation_status:{reason:'ABOVE_MAXIMUM',demand_percent:100,winning_rule:0}}});
   }
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);
    if(p.cmd==='set_rest_mode'){
     d.rest_mode.enabled=p.enabled;
     if(p.enabled===true){
      d.schedule_resume_pending=false;d.schedule_run_enabled=false;
      delete d.schedule_resume_blocker;
     }
     if(p.enabled===true&&d.pause_save_failed===true){
      d.pause_save_failed=false;d.warning='OK';d.healthy=true;
      d.settings_ok=true;d.settings_checks.application=true;d.settings_checks.pause=true;
     }
    }
    if(p.cmd==='repair_fan_policy'){
     assert.equal(p.boot_session_id,d.boot_session_id);
     assert.equal(d.fan_policy_checks['FAN'+p.fan],false);
     d.fan_policy_checks['FAN'+p.fan]=true;
     d.settings_checks.fan=Object.values(d.fan_policy_checks).every(Boolean);
    }
    if(p.cmd==='set_mqtt_config'){
     Object.assign(d.mqtt,{host:p.host,port:p.port,user:p.user,tls:p.tls});
    }
    if(p.cmd==='restore_mqtt_inputs'){
     assert(d.rest_mode.enabled&&p.backup.cube_id===d.cube_id&&p.boot_session_id===d.boot_session_id);
     assert.deepEqual(p.expected_inputs,(d.mqtt.inputs||[]).map(({id,signal})=>({id,signal})));
     d.mqtt.inputs=p.backup.inputs;
    }
    if(p.cmd==='set_mqtt_inputs'){
     assert.deepEqual(p.expected_inputs,(d.mqtt.inputs||[]).map(({id,signal})=>({id,signal})));
     d.mqtt.inputs=p.inputs.map(input=>({...input,unit:'%',value:0,quality:'OK',age_upper_bound_ms:1000}));
    }
    if(p.cmd==='set_ota_hostname'){
     assert.equal(p.boot_session_id,d.boot_session_id);
     if(d.ota_hostname_settings_ok!==false){
      d.ota_hostname_settings_ok=false;d.ota_hostname_prefix='';
      return route.fulfill({status:400,json:{ok:false,error:'OTA_HOSTNAME',message:'Save failed'}});
     }
     d.ota_hostname_settings_ok=true;d.ota_hostname_prefix=p.prefix;
    }
    if(p.cmd==='set_schedule_timezone')d.schedule_timezone=p.timezone;
    if(p.cmd==='set_manual_time'){
     assert(d.rest_mode.enabled&&d.manual_time_available);
     assert.equal(p.boot_session_id,d.boot_session_id);
     d.epoch_s=p.epoch_s;d.time_synced=true;d.time_source='manual';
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
  d.devices[0].signals[0].age_ms=1200;
  d.devices[1].signals[1]={...d.devices[1].signals[1],valid:false,value:null,quality:'STALE'};
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  const diagnosticSnapshot=()=>page.evaluate(()=>{
   const save=downloadJson;
   let snapshot;
   downloadJson=(payload,name,limit,indent)=>{
    if(name!=='grova-diagnose.json'||new Blob([JSON.stringify(payload,null,indent)]).size>limit)
     throw Error('Unexpected diagnostic filename or size');
    snapshot=payload;
    return true;
   };
   try{downloadDiagnostics();}finally{downloadJson=save;}
   return snapshot;
  });
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  const sensors=page.locator('#sensorList article');
  const revealUses=async sensor=>{
   const toggle=sensor.locator('.sensor-settings-toggle');
   if(await toggle.getAttribute('aria-expanded')==='false')await toggle.click();
  };
  const showSensors=()=>page.click('#nav-sensors'),showOverview=()=>page.click('#nav-overview');
  assert.equal(await sensors.count(),0,'Hidden tab should defer building sensor cards');
  await refreshFixture();
  assert.equal(await sensors.count(),0,'Polling the overview should not build hidden cards');
  await page.click('#nav-sensors');
  assert.match(await sensors.nth(0).textContent(),/I²C-Port 0.*26 °C · Vor 1,2 s/);
  const stableCard=await sensors.first().elementHandle();
  d.devices[0].signals[0].age_ms=1700;
  await refreshFixture();
  assert(await stableCard.evaluate(card=>card.isConnected&&card.textContent.includes('Vor 1,7 s')));
  d.devices[0].signals[0].age_ms=1200;
  assert.match(await sensors.nth(1).textContent(),/I²C-Port 1.*27 °C.*Messwert veraltet/);
  d.fan_ports[0]={enabled:true,name:'Klima',mode:'automatic',fan_role:'exhaust',plan:{enabled:false,slots:[]},automation:{fallback_percent:35,rules:[{source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',direction:'lower',target:24,minimum:18,maximum:30,above_percent:100},{source:'SHT4x@ch1/0x44',signal:'climate.humidity_pct',direction:'lower',target:65,maximum:75,above_percent:70}]},automation_status:{reason:'ABOVE_MAXIMUM',demand_percent:100,winning_rule:0,warning_mask:10,execution_block:'NONE',evaluated_age_ms:5,rules:[{source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',unit:'C',input_state:'OK',value:32,age_ms:1200,observed_limit:'ABOVE_MAXIMUM',active_limit:'ABOVE_MAXIMUM',normal_demand_percent:100,requested_percent:100,selected:true,limit_action_percent:100,pending_ms:0,decision:'SELECTED'},{source:'SHT4x@ch1/0x44',signal:'climate.humidity_pct',unit:'%',input_state:'OK',value:80,age_ms:1500,observed_limit:'ABOVE_MAXIMUM',active_limit:'ABOVE_MAXIMUM',normal_demand_percent:100,requested_percent:70,selected:false,limit_action_percent:70,pending_ms:0,decision:'LOWER_PRIORITY'}]}};
  const primary=d.devices[0].source,reserve=d.devices[1].source;
  const rule=d.fan_ports[0].automation.rules[0],reading=d.fan_ports[0].automation_status.rules[0];
  rule.source_policy={sources:[primary,reserve],signal:rule.signal,quorum:1,max_spread:4};
  d.virtual_sensors.items=[{
   id:1,name:'VPD Regal',source:'virtual/000000000000/1',temperature_source:'SHT4x@ch0/0x44',
   humidity_source:'SHT4x@ch1/0x44',signals:[]
  }];
  d.fan1.current_pct=60;d.equipment_revision++;d.rest_mode.enabled=false;await refreshFixture();
  for(const sensor of await sensors.all()){
   assert.equal(await sensor.locator('.sensor-uses:visible').count(),0);
   await revealUses(sensor);
   assert.match(await sensor.innerText(),/Verwendet in Automatikregeln · Klima/);
   assert.match(await sensor.innerText(),/Eingang für virtuelle Sensoren · VPD Regal/);
  }
  await page.setViewportSize({width:390,height:900});
  await page.evaluate(()=>showView('sensors'));
  const measurements=sensors.nth(0).locator('.sensor-measurement');
  const changeUi=async lang=>{
   await page.click('#nav-settings');await page.selectOption('#uiLanguage',lang);
   await page.click('#nav-sensors');await idle();
  };
  await changeUi('en');
  assert.match(await sensors.nth(0).innerText(),/Used by automation rules · Klima/);
  assert.match(await sensors.nth(1).innerText(),/Backup source for automation rules · Klima/);
  assert.match(await measurements.filter({hasText:'Temperature'}).innerText(),/Input to virtual sensors · VPD Regal/);
  assert.equal(await page.getByRole('button',{name:'Edit VPD Regal'}).count(),1);
  // A measured leaf uses the leaf probe and the named reference air pair.
  // The leaf sensor's own humidity is unrelated to this rule.
  const originalFan=d.fan_ports[1],namedLeaf='virtual/000000000000/2';
  const leafSource='SHT4x@ch2/0x44';
  d.virtual_sensors.items.push({id:2,name:'Canopy',source:namedLeaf,
   temperature_source:reserve,humidity_source:primary,
   leaf_vpd:{mode:'measured_named_air',temperature_source:leafSource,temperature_signal:'climate.temperature_c',
    vapor_pressure_source_id:1,vapor_pressure_signal:'climate.vapor_pressure_kpa'}});
  d.fan_ports[1]={...originalFan,enabled:true,mode:'automatic',name:'Leaf fan',
   automation:{fallback_percent:20,rules:[{signal:'climate.leaf_vpd_kpa',source:namedLeaf,target:1,band:1,direction:'lower'}]}};
  const beforeIndirect=packets.length;
  await refreshFixture();
  const indirectUses=async()=>page.locator('#sensorList .sensor-measurement').evaluateAll(groups=>
   groups.filter(g=>g.querySelector('.sensor-uses')&&g.textContent.includes('Leaf fan')).map(g=>g.querySelector('a').dataset.series).sort());
  assert.deepEqual(await indirectUses(),[primary+'|climate.temperature_c',reserve+'|climate.humidity_pct',
   leafSource+'|climate.temperature_c'].sort());
  assert.match(await sensors.nth(0).textContent(),/Rules via virtual sensors · Leaf fan · Rule 1 .*Canopy/);
  assert.match(await sensors.nth(2).textContent(),/Leaf fan/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await changeUi('de');
  assert.match(await sensors.nth(0).textContent(),/Regeln über virtuelle Sensoren · Leaf fan · Regel 1 .*Canopy/);
  const derived=d.virtual_sensors.items[1],fanInput=d.fan_ports[1].automation.rules[0];
  derived.leaf_vpd={mode:'estimated_named_air',offset_k:-2,vapor_pressure_source_id:1,
   vapor_pressure_signal:'climate.vapor_pressure_kpa'};
  fanInput.signal='climate.leaf_vpd_estimated_kpa';
  await refreshFixture();
  assert.deepEqual(await indirectUses(),[primary+'|climate.temperature_c',reserve+'|climate.humidity_pct',
   reserve+'|climate.temperature_c'].sort());
  derived.margin={surface_temperature_source:primary,dew_point_source_id:1};
  fanInput.signal='climate.dew_point_margin_k';
  await refreshFixture();
  assert.deepEqual(await indirectUses(),[primary+'|climate.temperature_c',reserve+'|climate.humidity_pct'].sort());
  derived.comparison_reference_id=1;
  for(const [quantity,key] of [['temperature_difference_k','temperature_c'],['humidity_difference_pp','humidity_pct']]){
   fanInput.signal='climate.'+quantity;
   await refreshFixture();
   assert.deepEqual(await indirectUses(),[primary+'|climate.'+key,reserve+'|climate.'+key].sort());
  }
  d.fan_ports[1].mode='manual';
  await refreshFixture();
  assert.deepEqual(await indirectUses(),[]);
  // Regular outputs have no enabled field in controller status.
  const checkOutput=async(signal,expected,source=namedLeaf)=>{
   await page.evaluate(({snapshot,signal,source})=>{
    snapshot.equipment=[{name:'Leaf fan',mode:'automatic',automation:{rules:[{source,signal}]}}];
    renderSensorList(snapshot);
   },{snapshot:d,signal,source});
   assert.deepEqual(await indirectUses(),expected.slice().sort(),signal);
  };
  const localPair=[reserve+'|climate.temperature_c',primary+'|climate.humidity_pct'];
  await checkOutput('climate.air_vpd_kpa',localPair);
  await checkOutput('climate.leaf_vpd_kpa',[]);
  const co2=['SCD4x@ch3/0x62','SCD4x@ch4/0x62'];
  derived.co2_comparison={source:co2[0],reference_source:co2[1]};
  await checkOutput('climate.co2_difference_ppm',co2.map(s=>s+'|climate.co2_ppm'));
  const bothPairs=[...localPair,primary+'|climate.temperature_c',reserve+'|climate.humidity_pct'];
  const pressures=['BME280@ch5/0x76','BME280@ch6/0x76'];
  derived.drying_potential={pressure_mode:'measured',pressure_source:pressures[0],reference_pressure_source:pressures[1]};
  await checkOutput('climate.drying_potential_g_kg',[...bothPairs,...pressures.map(s=>s+'|climate.pressure_hpa')]);
  derived.drying_potential={pressure_mode:'standard'};
  await checkOutput('climate.drying_potential_estimated_g_kg',bothPairs);
  await checkOutput('climate.drying_potential_g_kg',[]);
  await checkOutput('climate.temperature_c',[primary+'|climate.temperature_c'],primary);
  assert.match(await sensors.nth(0).textContent(),/Verwendet in Automatikregeln · Leaf fan/);
  d.fan_ports[1]=originalFan;
  d.virtual_sensors.items.pop();
  await refreshFixture();
  assert.equal(packets.length,beforeIndirect);
  await changeUi('de');
  assert.match(await measurements.filter({hasText:'Temperatur'}).innerText(),/VPD Regal/);
  assert(!(await measurements.filter({hasText:'Luftfeuchtigkeit'}).innerText()).includes('VPD Regal'));
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  assert.equal(await page.locator('#warningPanel').isVisible(),true);assert.equal(await page.locator('#warningList p').count(),2);
  assert(await page.evaluate(()=>{
   const received=warningReceivedAt;
   setEventLanguage('en');
   const changed=structuredClone(state);
   changed.fan_ports[0].automation_status.rules[0].observed_limit='NEW_LIMIT';
   return received instanceof Date&&warningReceivedAt===received&&
    warningEntries(changed)[0].text.includes('Unknown limit status (NEW_LIMIT)')&&
    Object.keys(pumpBlockReasons).every(key=>warningBlocksEn[key])&&
    Object.values(warningCaptions).every(pair=>pair.length===2&&pair.every(Boolean));
  }));
  assert.equal(await page.locator('#warningCount').innerText(),'Caution: 2 active warnings');
  await page.locator('#warningDetails > summary').press('Enter');
  assert.match(await page.locator('#warningList').innerText(),/Temperature.*32 °C.*above maximum.*Limit action: 100 %/);
  assert.match(await page.locator('#warningList').innerText(),/Relative humidity.*takes precedence/);
  assert.equal(await page.locator('#warningList').getByRole('button',{name:'Open rule diagnostics'}).count(),1);
  await page.evaluate(()=>setEventLanguage('de'));
  const ruleWarning=page.locator('#warningList').getByRole('button',{name:'Zur Regeldiagnose',exact:true}).first();
  assert.equal(await page.locator('#diagnosisContent_FAN1 > *').count(),0);
  await refreshFixture();
  assert.equal(await page.locator('#diagnosisContent_FAN1 > *').count(),0);
  await ruleWarning.press('Enter');
  const diagnosis=page.locator('#diagnosis_FAN1');
  const diagnosisSummary=diagnosis.locator('summary');
  assert.equal(await diagnosis.getAttribute('open'),'');
  assert(await diagnosisSummary.isVisible());
  assert(await diagnosisSummary.evaluate(node=>node===document.activeElement));
  const unplugged=d.devices.pop();
  await refreshFixture();
  assert(await diagnosisSummary.evaluate(node=>node===document.activeElement));
  await showSensors();
  assert.match(await sensors.nth(1).textContent(),/Nicht mehr erkannt/);
  assert.match(await sensors.nth(1).textContent(),/Kein aktueller Messwert/);
  assert(!(await sensors.nth(1).textContent()).includes('27 °C'));
  await revealUses(sensors.nth(1));
  assert.match(await sensors.nth(1).innerText(),/Verwendet in Automatikregeln · Klima/);
  d.devices.push(unplugged);
  await refreshFixture();
  assert.match(await sensors.nth(1).textContent(),/27 °C/);
  await showOverview();
  const panel=page.locator('#diagnosisContent_FAN1');let text=await panel.innerText();assert(text.includes('32 °C')&&text.includes('1,2 s')&&text.includes('60 %')&&text.includes('100 %'));assert(text.includes('höherer Priorität'));
  const decision=d.fan_ports[0].automation_status;
  const beforeRuleLanguage=packets.length;
  await page.evaluate(()=>setUiLanguage('en'));
  assert(await panel.isVisible());
  assert.match(await panel.innerText(),/Device demand.*Last evaluation.*5 ms ago.*Reading age.*1\.2 s.*Higher priority limit action/s);
  assert.equal(await page.locator('#diagnosis_FAN1 summary').innerText(),'Rule diagnostics');
  await page.evaluate(()=>setUiLanguage('de'));
  assert.match(await panel.innerText(),/höherer Priorität/);
  assert.equal(packets.length,beforeRuleLanguage);
  const timing=panel.locator(':scope > .row').filter({hasText:/^Letzte Auswertung/});
  assert.match(await timing.innerText(),/vor 5 ms/);
  decision.evaluated_at_ms=4294967290;
  decision.evaluated_age_ms=1500;
  decision.execution_block='MANUAL_OVERRIDE';
  await refreshFixture();
  assert.match(await timing.innerText(),/vor 1,5 s.*4\.294\.967\.290 ms/);
  assert.match(await panel.innerText(),/Lokaler Handbetrieb hat Vorrang.*60 %/);
  assert.match(await panel.innerText(),/100 % \(letzte Auswertung\)/);
  assert.doesNotMatch(await panel.innerText(),/maßgeblich/);
  decision.evaluated_age_ms=null;
  decision.evaluated_at_ms=null;
  decision.execution_block='WAIT_EVALUATION';
  await refreshFixture();
  assert.equal(await timing.count(),0);
  assert.match(await panel.innerText(),/Noch nicht ausgewertet/);
  decision.evaluated_age_ms=0;
  decision.evaluated_at_ms=0;
  decision.execution_block='NONE';
  await refreshFixture();
  assert.match(await timing.innerText(),/vor 0 ms.*0 ms/);
  assert.match(await panel.innerText(),/Priorität 1.*maßgeblich/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  Object.assign(reading,{selected_source:reserve,selection_reason:'fallback',primary_quality:'STALE'});
  await refreshFixture();
  await showSensors();
  await revealUses(sensors.nth(1));
  assert((await sensors.nth(1).innerText()).includes('Ersatzquelle für Automatikregeln · Klima'));
  await showOverview();
  assert((await panel.innerText()).includes('Ersatzquelle ausgewählt · Hauptquelle: Messwert veraltet'));
  assert((await page.locator('#warningList').innerText()).includes(reserve));
  for(const field of ['selected_source','selection_reason','primary_quality'])delete reading[field];
  delete rule.source_policy;
  const boundTemperature=d.devices[0].signals[0];
  const savedTemperature={...boundTemperature},savedReading={...reading};
  Object.assign(boundTemperature,{valid:false,quality:'STALE',value:null,age_ms:30000});
  Object.assign(reading,{input_state:'STALE',value:null,age_ms:30000});
  await refreshFixture();
  await ruleWarning.press('Enter');
  assert(await diagnosisSummary.isVisible());
  const exactRule=panel.locator('section').filter({hasText:'Priorität 1'}).last();
  const exactText=await exactRule.textContent();
  assert(exactText.includes(primary)&&exactText.includes('Messwert veraltet')&&exactText.includes('Kein gültiger Messwert')&&exactText.includes('30 s'),exactText);
  await showSensors();
  assert((await measurements.filter({hasText:'Temperatur'}).textContent()).includes('Messwert veraltet'));
  assert((await sensors.nth(1).textContent()).includes('27 °C'));
  await showOverview();
  Object.assign(boundTemperature,savedTemperature,{quality:'OK',value:savedReading.value,age_ms:savedReading.age_ms});
  Object.assign(reading,savedReading);
  await refreshFixture();
  await ruleWarning.press('Enter');
  assert((await exactRule.innerText()).includes('32 °C'));
  await showSensors();
  assert((await measurements.filter({hasText:'Temperatur'}).textContent()).includes('32 °C'));
  await showOverview();
  Object.assign(boundTemperature,savedTemperature);
  await refreshFixture();
  await diagnosisSummary.click();
  const originalValue=d.fan_ports[0].automation_status.rules[0].value;
  d.fan_ports[0].automation_status.rules[0].value=33;
  await refreshFixture();
  assert(!(await panel.textContent()).includes('33 °C'));
  await diagnosisSummary.click();
  await panel.getByText('33 °C',{exact:true}).waitFor();
  d.fan_ports[0].automation_status.rules[0].value=originalValue;
  await refreshFixture();assert.equal(await page.locator('#diagnosis_FAN1').getAttribute('open'),'');
  // Measured limit violation during debounce is visible without claiming the action is active.
  const status=d.fan_ports[0].automation_status;status.rules[0].active_limit='NONE';status.rules[0].pending_ms=3000;status.rules[0].decision='DELAY';status.rules[0].selected=false;await refreshFixture();assert((await page.locator('#warningList').innerText()).includes('noch nicht aktiv'));assert((await panel.innerText()).includes('noch 3 s'));
  // Missing and stale inputs are listed individually and null never turns into 0 °C.
  status.reason='SENSOR_MISSING';status.demand_percent=35;status.rules[0]={...status.rules[0],input_state:'MISSING',value:null,age_ms:null,observed_limit:'NONE',active_limit:'NONE',normal_demand_percent:null,requested_percent:null,decision:'MISSING'};status.rules[1]={...status.rules[1],input_state:'STALE',value:null,age_ms:14000,observed_limit:'NONE',active_limit:'NONE',normal_demand_percent:null,requested_percent:null,decision:'STALE'};await refreshFixture();text=await panel.innerText();assert(text.includes('Kein gültiger Messwert')&&text.includes('14 s'));assert((await page.locator('#warningList').innerText()).includes('Ersatzverhalten: 35 %'));assert.equal(await page.locator('#warningList p').count(),2);
  // Paused diagnostics use fresh readings while controller requests are explicitly unavailable.
  d.rest_mode.enabled=true;status.execution_block='REST';status.rules[0]={...status.rules[0],input_state:'OK',value:32,age_ms:100,observed_limit:'ABOVE_MAXIMUM',decision:'REST'};await refreshFixture();assert((await panel.innerText()).includes('Betrieb pausiert'));assert((await panel.innerText()).includes('Nicht ausgewertet'));
  const previewButton=page.getByRole('button',{name:'Gespeicherte Regeln simulieren',exact:true});
  const previewResult=page.locator('#fanCard1 [role=status]');
  await previewButton.click();
  await page.waitForFunction(()=>document.querySelector('#fanCard1 [role=status]')?.textContent&&!document.querySelector('#fanCard1 [role=status]').textContent.includes('berechnet …'));
  assert.match(await previewResult.innerText(),/Berechnete Anforderung: 100 %.*Priorität 1.*über Maximum/);
  assert.equal(packets.length,0);
  previewRevision=d.equipment_revision-1;
  await previewButton.click();
  await page.waitForFunction(()=>document.querySelector('#fanCard1 [role=status]')?.textContent.includes('Gerätestand hat sich geändert'));
  const marginSignal='climate.dew_point_margin_k';
  d.equipment_revision++;
  const marginSource='virtual/000000000000/2';
  d.fan_ports[0].automation.rules[0]={source:marginSource,signal:marginSignal,direction:'lower',target:-1};
  status.rules[0]={...status.rules[0],source:marginSource,signal:marginSignal,unit:'K',value:-2.5,observed_limit:'NONE'};
  await refreshFixture();
  await panel.getByText('Priorität 1 · Taupunktabstand',{exact:true}).waitFor({state:'attached',timeout:5000});
  text=await panel.textContent();
  assert(text.includes('Taupunktabstand')&&text.includes('-2,5 K')&&text.includes('-1 K'),text);
  status.rules[0].input_state='STALE';
  await refreshFixture();
  assert.equal(await page.locator('#system > *').count(),0);
  await page.click('#nav-settings');
  await page.getByText('Erweitert',{exact:true}).click();
  assert.equal(await page.locator('#system > *').count(),0);
  const diagnosticsSummary=page.getByText('Diagnose & Ausgangstests',{exact:true});
  await diagnosticsSummary.click();
  await page.waitForFunction(()=>el('system').textContent.includes('Regelquellen'));
  assert.match(await page.locator('#system').textContent(),/Regelquellen0 gültig · 2 nicht nutzbar/);
  await diagnosticsSummary.click();
  await page.evaluate(()=>{
   window.diagnosticMutations=0;
   window.diagnosticObserver=new MutationObserver(changes=>{window.diagnosticMutations+=changes.length;});
   window.diagnosticObserver.observe(el('system'),{childList:true,subtree:true,characterData:true});
  });
  status.rules[0].input_state='OK';
  await refreshFixture();
  assert.equal(await page.evaluate(()=>window.diagnosticMutations),0);
  await page.evaluate(()=>window.diagnosticObserver.disconnect());
  assert.match(await page.locator('#system').textContent(),/Regelquellen0 gültig · 2 nicht nutzbar/);
  await diagnosticsSummary.click();
  await page.waitForFunction(()=>el('system').textContent.includes('Regelquellen1 gültig'));
  assert.match(await page.locator('#system').textContent(),/Regelquellen1 gültig · 1 nicht nutzbar/);
  await page.click('#nav-overview');
  d.missing_virtual_rule_references=1;
  d.unsupported_physical_rule_references=2;
  const psram={free_psram:65536,minimum_free_psram:0,largest_free_psram_block:16384};
  Object.assign(d,psram);
  d.minimum_free_loop_stack=768;
  d.wifi_rssi_dbm=-62;
  d.ota_ready=true;
  d.ota_hostname='GROVA-001122AABBCC';
  d.mqtt={configured:false,settings_ok:false};
  d.time_source='ntp';
  d.mux_present=false;
  d.i2c_root_scan={mux_state:'isolation_required',completed_count:0,scope_failure_count:3,
   transport_failure_count:1,inventory_age_ms:null};
  const fingerprint='a1'.repeat(32);
  d.firmware_elf_sha256=fingerprint;
  await refreshFixture();
  assert.doesNotMatch(await page.locator('#system').textContent(),/Fehlende virtuelle Regelquellen1/);
  assert.match(await page.locator('#warningList').textContent(),/Regelquellen prüfen · 1 fehlende virtuelle, 2 nicht unterstützte physische/);
  const systemLink=page.getByRole('button',{name:'Zur Systemdiagnose'});
  await systemLink.focus();
  await refreshFixture();
  assert(await systemLink.evaluate(node=>node===document.activeElement));
  await systemLink.press('Enter');
  assert(await page.locator('#system').isVisible());
  assert.match(await page.locator('#system').textContent(),/Fehlende virtuelle Regelquellen1/);
  assert(await page.locator('#system').evaluate(node=>node===document.activeElement));
  const expectedUsage={};
  for(const [index,id] of ['OUT12_1','OUT5_1','OUT12_2','0_10V_OUT_1','0_10V_OUT_2','FAN1','FAN2'].entries()){
   const row=id.startsWith('FAN')?d[id.toLowerCase()]:d.outputs.find(row=>row.id===id);
   expectedUsage[id]={on_ms:2**32+index,starts:index+1};
   row.commanded_usage_since_boot={...expectedUsage[id],private_name:'hidden'};
  }
  await refreshFixture();
  assert.deepEqual(await page.evaluate(()=>diagnosticCommandUsage({})),{});
  assert.deepEqual(await page.evaluate(()=>{
   const row=(id,on_ms,starts)=>({id,commanded_usage_since_boot:{on_ms,starts}});
   return diagnosticCommandUsage({outputs:[row('OUT12_1',0,0),row('OUT12_1',0,0),row('OUT5_1',-1,0),
    row('OUT12_2',true,0),row('0_10V_OUT_1',0,2**32),row('0_10V_OUT_2',1,0),row('private',4,2),null],
    fan1:row('',0,0),fan2:row('',2**53,0)});
  }),{FAN1:{on_ms:0,starts:0}});
  const [ruleDiagnostics]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const ruleExport=JSON.parse(fs.readFileSync(await ruleDiagnostics.path(),'utf8'));
  assert.deepEqual(ruleExport.commanded_usage_since_boot,expectedUsage);
  assert.deepEqual(ruleExport.rule_inputs,{valid:1,unavailable:1,pending:0});
  assert.equal(ruleExport.missing_virtual_rule_references,1);
  assert.equal(ruleExport.unsupported_physical_rule_references,2);
  assert.equal(ruleExport.wifi_rssi_dbm,-62);
  assert.equal(ruleExport.ota_hostname,undefined);
  assert.equal(ruleExport.mqtt_settings_ok,false);
  assert.equal(ruleExport.mqtt,undefined);
  assert.equal(ruleExport.mqtt_connect,undefined);
  assert.equal(ruleExport.minimum_free_loop_stack,768);
  assert.equal(ruleExport.firmware_elf_sha256,fingerprint);
  assert.equal(ruleExport.time_source,'ntp');
  assert.deepEqual(ruleExport.i2c_root_scan,d.i2c_root_scan);
  const [scrubbedDownload]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>{
    const current=state;
    const privateText='private-ssid@192.0.2.8';
    state={cube_id:privateText,ip:privateText,boot_session_id:'1234567890abcdef',
     firmware_version:privateText.repeat(1024),
     firmware_build_env:'grova_founder_s3',hardware_profile:'grova_founder_s3',
     firmware_build_date:'Dec  1 2026',firmware_build_time:'22:15:07',
     warning:privateText,time_source:'rtc',reset_reason:'SOFTWARE',
     rest_mode:{enabled:true},healthy:true,settings_ok:'yes',free_heap:-1,flash_bytes:16777216,
     schedule_resume_pending:true,schedule_resume_blocker:privateText,
     pause_save_failed:true,pause_save_reason:privateText,
     status_http_send_failures:4294967296,
     history_http_timing:{live:{response_count:4,send_failure_count:5,secret:privateText}},
     preview_http_timing:{climate_score:{response_count:4,send_failure_count:privateText}},
     snapshot_http_timing:{[privateText]:{response_count:4,send_failure_count:1}},
     timed_digital_cutoff:{deadline_count:1,last_lag_us:6,max_lag_us:4,secret:privateText},
     wifi_rssi_dbm:-62,settings_checks:{equipment:true,wifi:privateText},
     devices:[null,{valid:true,source:privateText}],virtual_sensors:{items:[{name:privateText}]},
     equipment:[null,{enabled:true,mode:'automatic',automation:{rules:privateText}}],
     fan_ports:{name:privateText},
     mqtt:{settings_ok:false,broker:privateText,password:privateText,last_connect_ms:-1,max_connect_ms:0,
      broker_lookup_pending:privateText,last_broker_lookup_ms:2,max_broker_lookup_ms:1,
      broker_lookup_failures:true,receive_budget_disconnects:-1,transport_write_failures:4294967296,
      receive_frame_disconnects:privateText,
      session_count:privateText,
      tcp_connect_pending:privateText,broker_handshake_pending:1,last_tcp_connect_ms:1,max_tcp_connect_ms:0,
      tcp_connect_failures:-1,minimum_free_mqtt_connect_stack:privateText,
      telemetry_timing:{last_build_us:180,max_build_us:100,last_send_us:true,max_send_us:privateText,
       last_bytes:0,max_bytes:4294967296,secret:privateText},
      telemetry_build_failures:-1,telemetry_oversize_skips:true,telemetry_publish_failures:privateText,
      telemetry_published_count:true,telemetry_compact_published_count:0,virtual_telemetry_published_count:-1,
      virtual_telemetry_timing:{max_build_us:privateText,build_failures:privateText,secret:privateText}},
     event_log:{events:[{name:privateText}]},
     i2c_root_scan:{mux_state:privateText,completed_count:-1,scope_failure_count:true,
      transport_failure_count:4294967296,inventory_age_ms:privateText},
     loop_timing:{last_us:0,max_us:9,max_stage_us:{web:2,mqtt:1.5,secret:privateText}}};
    try{downloadDiagnostics();}finally{state=current;}
   })
  ]);
  const scrubbedBytes=fs.readFileSync(await scrubbedDownload.path());
  assert(scrubbedBytes.length<=4096);
  assert(await page.evaluate(()=>{
   const createObjectURL=URL.createObjectURL;
   let attempted=false;
   URL.createObjectURL=()=>{attempted=true;return createObjectURL(new Blob([]));};
   try{downloadJson({text:'ä'.repeat(2048)},'oversized.json',4096);}
   finally{URL.createObjectURL=createObjectURL;}
   return !attempted;
  }));
  assert.deepEqual(JSON.parse(scrubbedBytes),{
   format:'grova-diagnostics',version:1,paused:true,pause_save_failed:true,
   firmware_build_env:'grova_founder_s3',hardware_profile:'grova_founder_s3',
   firmware_build_date:'Dec  1 2026',firmware_build_time:'22:15:07',
   time_source:'rtc',reset_reason:'SOFTWARE',healthy:true,flash_bytes:16777216,
   wifi_rssi_dbm:-62,settings_checks:{equipment:true},
   sensors:{physical_detected:1,physical_ready:1,virtual_configured:1},
   rule_inputs:{valid:0,unavailable:0,pending:0},mqtt_settings_ok:false,
   loop_timing:{last_us:0,max_us:9,max_stage_us:{web:2}}
  });
  for(const [key,bytes] of Object.entries(psram))assert.equal(ruleExport[key],bytes);
  const system=page.locator('#system');
  assert.match(await system.textContent(),/OTA-HostnameGROVA-001122AABBCC\.local/);
  const beforeWatch=packets.length;
  const bootLocale=page.locator('#bootLanguage');
  await page.locator('#outputTests > summary').click();
  const setpoint=page.locator('#value_0_10V_OUT_1');
  await setpoint.fill('3.5');
  const locks=()=>page.locator('#outputs button').evaluateAll(buttons=>buttons.map(b=>b.disabled));
  const originalLocks=await locks();
  await bootLocale.selectOption('en');
  assert.match(await page.locator('#outputTests .notice').innerText(),/Assigned ports are locked.*Actual voltage is not measured/);
  assert.match(await page.locator('#live_0_10V_OUT_1').innerText(),/0\.00 V setpoint/);
  assert.equal(await page.getByLabel('Voltage setpoint / V').first().inputValue(),'3.5');
  assert.deepEqual(await locks(),originalLocks);
  await bootLocale.selectOption('de');
  assert.match(await page.locator('#live_0_10V_OUT_1').innerText(),/0,00 V Soll/);
  assert.equal(await setpoint.inputValue(),'3.5');
  await page.locator('#outputTests > summary').click();
  assert.equal(packets.length,beforeWatch);
  await page.locator('#otaWatchPanel > summary').click();
  const watchButton=page.locator('#otaWatch');
  const watchRequests=[];
  await page.route('http://grova.test/api/v1/ota/progress',async route=>{
   const req=route.request();
   watchRequests.push([req.method(),req.headers()['x-grova-core']]);
   return route.fulfill({status:503,json:{error:'OTA_WATCH_UNAVAILABLE'}});
  });
  await watchButton.click();
  await page.waitForFunction(()=>document.querySelector('#otaWatchStatus').textContent.includes('belegt'));
  await bootLocale.selectOption('en');
  assert.equal(await page.locator('#otaWatchPanel').getAttribute('lang'),'en');
  assert.equal(await page.locator('#otaWatchPanel > summary').textContent(),'Monitor OTA transfer');
  assert.match(await page.locator('#otaWatchPanel .sub').textContent(),/two minutes.*separately/);
  assert.equal(await page.locator('#otaBytes').getAttribute('aria-label'),'Firmware transferred');
  assert.equal(await watchButton.textContent(),'Start monitoring');
  assert.match(await page.locator('#otaWatchStatus').textContent(),/busy or OTA unavailable/);
  assert.deepEqual(watchRequests,[['GET',d.cube_id]]);
  await page.evaluate(()=>{
   const original=window.fetch;
   window.watchCount=0;
   window.fetch=(url,options)=>{
    if(url!=='/api/v1/ota/progress')return original(url,options);
    ++window.watchCount;
    if(options.method&&options.method!=='GET')throw Error('Unexpected write');
    if(options.headers['X-GROVA-Core']!==state.cube_id||options.redirect!=='error')throw Error('Controller mismatch');
    const body=new ReadableStream({start(stream){
     window.pushOta=value=>stream.enqueue(new TextEncoder().encode(value));
     window.closeOta=()=>stream.close();
     options.signal.addEventListener('abort',()=>stream.error(Error('cancelled')),{once:true});
    }});
    return Promise.resolve(new Response(body,{headers:{'Content-Type':'application/x-ndjson'}}));
   };
   window.restoreWatch=()=>{window.fetch=original;};
  });
  const feed=async data=>page.evaluate(chunk=>window.pushOta(chunk),data);
  const event=(state,written,total=2048)=>JSON.stringify({state,written,total})+'\n';
  const ready=JSON.stringify({state:'ready',boot:d.boot_session_id})+'\n';
  const waitWatch=async text=>page.waitForFunction(part=>document.querySelector('#otaWatchStatus').textContent.includes(part),text);
  await watchButton.click();
  await waitWatch('Connecting');
  await feed(ready.slice(0,9));await feed(ready.slice(9));
  await waitWatch('Waiting for OTA');
  await feed(event('progress',0)+event('progress',1024));
  await waitWatch('1,024 of 2,048 bytes written');
  assert.equal(await watchButton.textContent(),'Stop monitoring');
  await bootLocale.selectOption('de');
  await waitWatch('1.024 von 2.048 Bytes geschrieben');
  assert.equal(await watchButton.textContent(),'Anzeige beenden');
  assert.equal(await page.locator('#otaBytes').getAttribute('aria-label'),'Übertragene Firmware');
  assert.equal(await page.locator('#otaBytes').evaluate(node=>node.position),0.5);
  await feed(event('progress',2048));
  await waitWatch('Abschluss wird geprüft');
  await bootLocale.selectOption('en');
  await waitWatch('Checking completion');
  assert.equal(await page.evaluate(()=>window.watchCount),1);
  await feed(event('failed',2048));
  await waitWatch('Transfer failed');
  await bootLocale.selectOption('de');
  await waitWatch('fehlgeschlagen');
  await watchButton.click();
  await feed(ready+event('progress',0)+event('progress',2048)+event('finished',2048));
  await waitWatch('Boot-Status prüfen');
  await bootLocale.selectOption('en');
  await waitWatch('check the firmware and boot status');
  await bootLocale.selectOption('de');
  const complete=ready+event('progress',0)+event('progress',2048);
  for(const input of [
   complete+'{"state":"failed","state":"finished","written":2048,"total":2048}\n',
   complete+event('finished',2048)+event('failed',2048),
   complete+event('finished',2048)+'{',
   complete+event('finished',2048).replace('2048','2048,"extra":0'),
   ready+event('progress',0)+event('progress',0)+event('progress',2048)+event('finished',2048),
   ready+event('progress',0)+event('progress',1024)+event('progress',1025)+event('failed',1025),
   ready+event('progress',0)+event('progress',1024)+event('failed',1023),
   ready+event('progress',0)+event('failed',1024,4096),
   ready+'{"state":"failed"}\n',
   ready.replace('"boot":','"boot":"0000000000000000","boot":')+event('failed',0,0)
  ]){
   await watchButton.click();await feed(input);
   await page.waitForFunction(()=>!otaWatch,null,{timeout:1200});
   assert.match(await page.locator('#otaWatchStatus').textContent(),/unterbrochen/,input);
  }
  for(const failure of [ready+event('failed',0,0),ready+event('progress',0)+event('failed',25),
      ready+event('progress',0)+event('progress',1024)+event('failed',2048)]){
   await watchButton.click();await feed(failure);
   await waitWatch('fehlgeschlagen');
  }
  for(const input of [ready+event('finished',2048),ready+event('progress',0)+event('progress',5)+event('progress',4),
      ready+event('progress',0)+event('progress',1,1024),ready.replace(d.boot_session_id,'ffffeeeeaaaa1111'),
      ready+event('progress',0)+' '.repeat(2049),ready+event('progress',0)+event('progress',2049)]){
   await watchButton.click();await feed(input);
   await waitWatch('unterbrochen');
  }
  await watchButton.click();await feed(ready+event('progress',0));
  await page.evaluate(()=>window.closeOta());await waitWatch('unterbrochen');
  await bootLocale.selectOption('en');
  await waitWatch('Monitoring interrupted');
  await bootLocale.selectOption('de');
  await watchButton.click();await feed(ready);await waitWatch('Warte auf OTA');
  await bootLocale.selectOption('en');
  await watchButton.click();await waitWatch('Monitoring stopped');
  await bootLocale.selectOption('de');
  await waitWatch('Anzeige beendet');
  assert.equal(await watchButton.textContent(),'Anzeige starten');
  assert.equal(packets.length,beforeWatch);
  await page.evaluate(()=>window.restoreWatch());
  await page.locator('#otaWatchPanel > summary').click();
  const failedTransferLabel='Letzter fehlgeschlagener OTA-Transfer';
  assert(!(await system.textContent()).includes(failedTransferLabel));
  delete d.ota_failure_count; // Legacy status reported the phase only.
  for(const [phase,label] of [['PAUSE','Pause oder Gerätespeicher nicht bestätigt'],['TARGET','Nur Anwendungsupdates zulässig'],
                             ['IMAGE','Founder-Firmware konnte nicht bestätigt werden']]){
   d.ota_last_error=phase;
   await refreshFixture();
   assert((await system.textContent()).includes('Letzter OTA-Abbruch'+label));
  }
  d.ota_last_error='RECEIVE';
  d.ota_failure_count=3;
  for(const written of [0,700,1024]){
   d.ota_last_failed_transfer={written_bytes:written,total_bytes:1024};
   await refreshFixture();
   assert((await system.textContent()).includes('Letzter OTA-AbbruchEmpfang fehlgeschlagen'));
   assert((await system.textContent()).includes(failedTransferLabel+written.toLocaleString('de-DE')+' von 1.024 Bytes geschrieben'));
  }
  for(const transfer of [{written_bytes:1025,total_bytes:1024},{total_bytes:1024},null]){
   d.ota_last_failed_transfer=transfer;
   await refreshFixture();
   assert(!(await system.textContent()).includes(failedTransferLabel));
   assert.match(await system.textContent(),/Fehlerangaben zum Update nicht prüfbar/);
  }
  delete d.ota_last_failed_transfer;
  delete d.ota_last_error;
  d.ota_failure_count=0;
  d.ota_hostname='rack-2-001122AABBCC';
  d.ota_hostname_prefix='rack-2';
  await refreshFixture();
  assert.match(await system.textContent(),/OTA-Hostnamerack-2-001122AABBCC\.local/);
  assert.equal(await page.locator('#otaPrefix').inputValue(),'rack-2');
  assert.equal(await page.locator('#saveOtaPrefix').isDisabled(),!d.rest_mode.enabled);
  await page.locator('#otaHostnamePanel > summary').click();
  const beforePrefix=packets.length;
  await page.locator('#otaPrefix').fill('row-a');
  await bootLocale.selectOption('en');
  assert.equal(await page.locator('#otaHostnamePanel').getAttribute('lang'),'en');
  assert.equal(await page.locator('#otaHostnamePanel > summary').textContent(),'Local OTA hostname');
  assert.equal(await page.getByLabel('Name prefix',{exact:true}).inputValue(),'row-a');
  assert.match(await page.locator('#otaPrefixHelp').textContent(),/blank for GROVA.*next restart/);
  assert.equal(await page.locator('#saveOtaPrefix').textContent(),'Save name');
  assert.match(await system.textContent(),/OTA hostnamerack-2-001122AABBCC\.local/);
  assert.equal(packets.length,beforePrefix);
  await page.locator('#saveOtaPrefix').click();
  await page.waitForFunction(()=>!busy&&!document.querySelector('#otaPrefixFault').hidden);
  assert.match(await page.locator('#otaPrefixFault').textContent(),/unconfirmed.*Pause/);
  assert.match(await page.locator('#message').textContent(),/Check Pause, prefix and storage/);
  await bootLocale.selectOption('de');
  assert.match(await page.locator('#message').textContent(),/Präfix und Speicher/);
  assert.match(await page.locator('#otaPrefixFault').textContent(),/unbestätigt/);
  assert.match(await system.textContent(),/OTA-Hostnamerack-2-001122AABBCC\.local/);
  assert.equal(await page.locator('#otaPrefix').inputValue(),'row-a');
  assert.equal(packets.length,beforePrefix+1);
  await page.locator('#saveOtaPrefix').click();
  await page.waitForFunction(()=>!busy&&document.querySelector('#otaPrefixFault').hidden);
  assert.match(await page.locator('#message').textContent(),/nächsten Neustart/);
  await bootLocale.selectOption('en');
  assert.match(await page.locator('#message').textContent(),/saved for the next restart/);
  assert.match(await system.textContent(),/OTA hostnamerack-2-001122AABBCC\.local/);
  await page.locator('#message').evaluate(node=>node.textContent='unrelated');
  await bootLocale.selectOption('de');
  assert.equal(await page.locator('#message').textContent(),'unrelated');
  const prefixCommand={cmd:'set_ota_hostname',prefix:'row-a',boot_session_id:d.boot_session_id};
  assert.deepEqual(packets.splice(beforePrefix),[prefixCommand,prefixCommand]);
  assert.equal(d.ota_hostname_prefix,'row-a');
  // A successful poll started before the lost acknowledgement cannot
  // confirm the current state. Deliver that response after the failure.
  let releaseRead,notifyRead;
  const received=new Promise(resolve=>{notifyRead=resolve;});
  const held=new Promise(resolve=>{releaseRead=resolve;});
  await page.route('http://grova.test/api/v1/status?compression=deflate',async route=>{
   const snapshot=structuredClone(d);
   notifyRead();
   await held;
   await route.fulfill({json:snapshot});
  },{times:1});
  await page.evaluate(()=>{pollStatus();});
  await received;
  statusOffline=true;
  await page.route('http://grova.test/api/v1/control',route=>route.abort(),{times:1});
  await page.locator('#saveOtaPrefix').click();
  await page.waitForFunction(()=>!busy&&lastCommandUncertain);
  releaseRead();
  await page.waitForFunction(()=>!statusBusy);
  await bootLocale.selectOption('en');
  assert.match(await page.locator('#message').textContent(),/No response.*No automatic retry/);
  assert.doesNotMatch(await system.textContent(),/\.local/);
  assert(await page.locator('#saveOtaPrefix').isDisabled());
  statusOffline=false;
  await refreshFixture();
  assert.match(await system.textContent(),/OTA hostnamerack-2-001122AABBCC\.local/);
  assert(await page.locator('#saveOtaPrefix').isEnabled());
  await bootLocale.selectOption('de');
  assert.equal(packets.length,beforePrefix);
  const savedPause=d.rest_mode.enabled;
  d.rest_mode.enabled=false;await refreshFixture();
  assert(await page.locator('#saveOtaPrefix').isDisabled());
  d.rest_mode.enabled=savedPause;await refreshFixture();
  d.ota_ready=false;
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),/OTA-Hostname/);
  d.ota_ready=true;
  d.ota_hostname='not-a-local-host';
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),/OTA-Hostname/);
  delete d.ota_hostname;
  for(const count of [17,0,-1,1.5,'17',4294967296,null,undefined]){
   d.task_count=count;
   await refreshFixture();
   const label=system.getByText('FreeRTOS-Tasks',{exact:true});
   assert.equal(await label.count(),count===17?1:0);
   if(count===17)assert.equal(await label.locator('..').textContent(),'FreeRTOS-Tasks17');
   const snapshot=await diagnosticSnapshot();
   assert.equal(snapshot.task_count,count===17?17:undefined);
  }
  const inputTiming={slots:2,external_slots:1,active:1,max_active:2,complete:9,rejected:2,idle:1,timeouts:3,
   disconnected:4,errors:1,max_elapsed_ms:5002,max_step_us:712};
  d.http_input={...inputTiming,credential:'private'};
  await refreshFixture();
  assert.match(await system.textContent(),/belegt \/ gesamt1 \/ 2 · davon 1 im PSRAM/);
  assert.match(await system.textContent(),/vollständig \/ abgelehnt9 \/ 2/);
  assert.match(await system.textContent(),/Zeitlimit \/ Abbruch \/ Fehler3 \/ 4 \/ 1/);
  assert.match(await system.textContent(),/712 µs \/ 5\.002 ms/);
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/HTTP input · longest step \/ longest receive time712 µs \/ 5,002 ms/);
  await bootLocale.selectOption('de');
  assert.deepEqual((await diagnosticSnapshot()).http_input,inputTiming);
  for(const invalid of [{active:3},{max_active:0},{slots:3},{external_slots:3},{idle:-1},{errors:true},{rejected:null}]){
   d.http_input={...inputTiming,...invalid};
   await refreshFixture();
   assert.doesNotMatch(await system.textContent(),/HTTP-Empfang/);
   assert.equal((await diagnosticSnapshot()).http_input,undefined);
  }
  delete d.http_input;
  const httpStatusFailures=/Unvollständige HTTP-Statussendungen seit Start/;
  delete d.status_http_send_failures;
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),httpStatusFailures);
  for(const [counter,expected] of [[0,0],[3,3],[-1,undefined],[4294967296,undefined]]){
   d.status_http_send_failures=counter;
   await refreshFixture();
   const label=system.getByText(httpStatusFailures);
   assert.equal(await label.count(),expected===undefined?0:1);
   if(expected!==undefined)assert.equal(await label.locator('..').textContent(),
    'Unvollständige HTTP-Statussendungen seit Start'+expected);
   const exported=await diagnosticSnapshot();
   assert(exported);
   assert.equal(exported.status_http_send_failures,expected);
  }
  d.last_status_write_failure={reason:'deadline',phase:'body',accepted_bytes:8632,requested_bytes:17064,extra:'private'};
  await refreshFixture();
  assert.match(await system.textContent(),/Zeitlimit erreicht · Antwortinhalt · 8\.632 von 17\.064 Byte/);
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/Deadline reached · Response body · 8,632 of 17,064 bytes/);
  await bootLocale.selectOption('de');
  const failureExport=await diagnosticSnapshot();
  assert.deepEqual(failureExport.last_status_write_failure,{reason:'deadline',phase:'body',accepted_bytes:8632,requested_bytes:17064});
  assert.deepEqual(await page.evaluate(()=>statusWriteFailure({reason:'no_socket',accepted_bytes:0,requested_bytes:17})),
   {reason:'no_socket',accepted_bytes:0,requested_bytes:17});
  assert.equal(await page.evaluate(()=>statusWriteFailure({reason:'toString',accepted_bytes:0,requested_bytes:17})),null);
  assert.equal(await page.evaluate(()=>statusWriteFailure({reason:'deadline',accepted_bytes:17,requested_bytes:17})),null);
  delete d.last_status_write_failure;
  delete d.status_http_send_failures;
  d.history_http_timing={live:{response_count:5,send_failure_count:2},
   sensor_series:{response_count:4,send_failure_count:1},daily:{response_count:1,send_failure_count:0}};
  d.preview_http_timing={sensor_redundancy:{response_count:9,send_failure_count:0}};
  d.snapshot_http_timing={sensor_descriptors:{response_count:4,send_failure_count:1},memory_blocks:{response_count:1,send_failure_count:1}};
  await refreshFixture();
  assert.match(await system.getByText('Unvollständige HTTP-Sendungen seit Start (Verlauf / Vorschau / Export)',{exact:true})
   .locator('..').textContent(),/3 \/ 0 \/ 2$/);
  d.snapshot_http_timing={events:{response_count:8,send_failure_count:2},signals:{response_count:4}};
  await refreshFixture();
  const httpRoutesLabel=system.getByText('Unvollständige HTTP-Sendungen seit Start (Verlauf / Vorschau / Export)',{exact:true});
  assert.match(await httpRoutesLabel.locator('..').textContent(),/3 \/ 0 \/ —$/);
  const [routeDownload]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const routeBytes=fs.readFileSync(await routeDownload.path());
  assert(routeBytes.length<=4096);
  const routeExport=JSON.parse(routeBytes);
  assert.deepEqual(routeExport.http_route_send_failures,{history:3,preview:0});
  for(const group of ['history','preview','snapshot']){
   assert(!Object.hasOwn(routeExport,group+'_http_timing'));
   delete d[group+'_http_timing'];
  }
  await refreshFixture();
  assert.equal(await httpRoutesLabel.count(),0);
  assert.match(await system.textContent(),/WLAN-Signalstärke-62 dBm/);
  assert.match(await system.textContent(),/MQTTKonfiguration nicht verfügbar/);
  assert.match(await system.textContent(),/I²C-MultiplexerIsolation erforderlich/);
  assert.match(await system.textContent(),/I²C-Root-ScanErster Durchlauf ausstehend/);
  assert.match(await system.textContent(),/I²C-Scanfehler \(Isolation \/ Übertragung\)3 \/ 1/);
  assert.match(await system.textContent(),/Kleinster freier Stack der Hauptschleife768 B/);
  assert(await system.getByText(fingerprint,{exact:true}).isVisible());
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
  assert.match(await system.textContent(),/Freier PSRAM64 KiB/);
  assert.match(await system.textContent(),/Niedrigster freier PSRAM seit Start0 KiB/);
  assert.match(await system.textContent(),/Größter freier PSRAM-Block16 KiB/);
  d.psram_bytes=0;
  for(const key of Object.keys(psram))delete d[key];
  delete d.wifi_rssi_dbm;
  d.mqtt.settings_ok=true;
  delete d.minimum_free_loop_stack;
  d.mux_present=true;
  d.i2c_root_scan={mux_state:'available',completed_count:2,scope_failure_count:3,
   transport_failure_count:1,inventory_age_ms:1500};
  d.firmware_elf_sha256=fingerprint.slice(1)+'\n';
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),/Freier PSRAM|freier PSRAM/);
  assert.doesNotMatch(await system.textContent(),/WLAN-Signalstärke/);
  assert.match(await system.textContent(),/MQTTDeaktiviert/);
  assert.match(await system.textContent(),/I²C-MultiplexerErkannt/);
  assert.match(await system.textContent(),/Letzter I²C-Root-ScanVor 1,5 s/);
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/Last I²C root scan1\.5 s ago/);
  assert.match(await system.textContent(),/MQTTDisabled/);
  assert.equal(await page.evaluate(()=>systemText('constructor')),await page.evaluate(()=>eventLanguages.en.unknown));
  await bootLocale.selectOption('de');
  assert.doesNotMatch(await system.textContent(),/Erster Durchlauf ausstehend/);
  assert.doesNotMatch(await system.textContent(),/freier Stack der Hauptschleife/);
  assert.equal(await system.getByText('Firmware-Fingerabdruck (ELF SHA-256)',{exact:true}).count(),0);
  const [withoutPsram]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const withoutPsramExport=JSON.parse(fs.readFileSync(await withoutPsram.path(),'utf8'));
  assert.equal(withoutPsramExport.psram_bytes,0);
  assert.equal(withoutPsramExport.wifi_rssi_dbm,undefined);
  assert.equal(withoutPsramExport.mqtt_settings_ok,true);
  assert.equal(withoutPsramExport.minimum_free_loop_stack,undefined);
  assert.equal(withoutPsramExport.firmware_elf_sha256,undefined);
  d.mqtt={...d.mqtt,configured:true,last_connect_ms:0,max_connect_ms:125,
   broker_lookup_pending:true,last_broker_lookup_ms:0,max_broker_lookup_ms:7000,
   broker_lookup_failures:2,receive_budget_disconnects:0,transport_write_failures:1,
   telemetry_timing:{last_build_us:2500,max_build_us:6000,max_send_us:10000,last_bytes:39000,max_bytes:39000},
   telemetry_build_failures:0,telemetry_oversize_skips:2,telemetry_publish_failures:1,
   telemetry_published_count:7,telemetry_compact_published_count:2,virtual_telemetry_published_count:0,
   virtual_telemetry_timing:{last_build_us:1000,max_build_us:2000,last_send_us:3000,max_send_us:4000,
    last_bytes:60,max_bytes:65,build_failures:0,oversize_skips:0,publish_failures:1,
    secret:'private-broker'}};
  await refreshFixture();
  await page.waitForFunction(()=>state?.mqtt?.max_connect_ms===125);
  assert.match(await system.textContent(),/MQTT-Verbindungsversuch \(zuletzt \/ Maximum\)0 ms \/ 125 ms/);
  assert.match(await system.textContent(),/MQTTBroker-Adresse wird ermittelt/);
  assert.match(await system.textContent(),/MQTT-Adressauflösung \(zuletzt \/ Maximum\)0 ms \/ 7\.000 ms/);
  assert.match(await system.textContent(),/MQTT-Transportfehler \(Auflösung \/ Empfang \/ Versand\)2 \/ 0 \/ 1/);
  assert.match(await system.textContent(),/MQTT-Statusaufbau \(zuletzt \/ Maximum\)2,5 ms \/ 6 ms/);
  assert.match(await system.textContent(),/MQTT-Statusversand \(zuletzt \/ Maximum\)— \/ 10 ms/);
  assert.match(await system.textContent(),/MQTT-Statusfehler \(Aufbau \/ Größe \/ Versand\)0 \/ 2 \/ 1/);
  assert.match(await system.textContent(),/MQTT-Signalaufbau.*1 ms \/ 2 ms/);
  assert.match(await system.textContent(),/MQTT-Signalversand.*3 ms \/ 4 ms/);
  assert.match(await system.textContent(),/Erfolgreiche MQTT-Sendungen.*7 \/ 0/);
  assert.match(await system.textContent(),/Kompakte MQTT-Statussendungen2/);
  const beforeTranslation=await diagnosticSnapshot();
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/MQTTResolving broker address/);
  assert.match(await system.textContent(),/MQTT address lookup \(latest \/ maximum\)0 ms \/ 7,000 ms/);
  assert.match(await system.textContent(),/MQTT status build \(latest \/ maximum\)2\.5 ms \/ 6 ms/);
  assert.match(await system.textContent(),/Successful MQTT sends.*7 \/ 0/);
  assert.deepEqual(await diagnosticSnapshot(),beforeTranslation);
  await bootLocale.selectOption('de');
  const [withMqttTiming]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const timingExport=JSON.parse(fs.readFileSync(await withMqttTiming.path(),'utf8'));
  assert.deepEqual(timingExport.mqtt_connect,{last_connect_ms:0,max_connect_ms:125});
  assert.deepEqual(timingExport.mqtt_transport,{broker_lookup_pending:true,last_broker_lookup_ms:0,
   max_broker_lookup_ms:7000,broker_lookup_failures:2,receive_budget_disconnects:0,transport_write_failures:1});
  assert.deepEqual(timingExport.mqtt_telemetry,{last_build_us:2500,max_build_us:6000,max_send_us:10000,
   last_bytes:39000,max_bytes:39000,telemetry_build_failures:0,telemetry_oversize_skips:2,telemetry_publish_failures:1,
   telemetry_published_count:7,telemetry_compact_published_count:2});
  assert.deepEqual(timingExport.mqtt_virtual_telemetry,{last_build_us:1000,max_build_us:2000,
   last_send_us:3000,max_send_us:4000,last_bytes:60,max_bytes:65,
   build_failures:0,oversize_skips:0,publish_failures:1,virtual_telemetry_published_count:0});
  assert.equal(timingExport.mqtt,undefined);
  Object.assign(d.mqtt,{telemetry_compact_published_count:8,
   broker_lookup_pending:false,tcp_connect_pending:true,broker_handshake_pending:false,
   last_tcp_connect_ms:38,max_tcp_connect_ms:132,tcp_connect_failures:3,minimum_free_mqtt_connect_stack:904,
   receive_frame_disconnects:2,session_count:4});
  await refreshFixture();
  assert.match(await system.textContent(),/MQTTTCP-Verbindung wird aufgebaut/);
  assert.doesNotMatch(await system.textContent(),/Kompakte MQTT-Statussendungen/);
  assert.match(await system.textContent(),/MQTT-TCP-Aufbau \(zuletzt \/ Maximum\)38 ms \/ 132 ms/);
  assert.match(await system.textContent(),/MQTT-Broker-Antwort \(zuletzt \/ Maximum\)0 ms \/ 125 ms/);
  assert.match(await system.textContent(),/MQTT-TCP-Fehler3/);
  assert.match(await system.textContent(),/Abgewiesene MQTT-Empfangspakete2/);
  assert.match(await system.textContent(),/Aufgebaute MQTT-Sitzungen seit Start4/);
  assert.match(await system.textContent(),/Kleinster freier Stack beim MQTT-Aufbau904 B/);
  Object.assign(d.mqtt,{tcp_connect_pending:false,broker_handshake_pending:true});
  await refreshFixture();
  assert.match(await system.textContent(),/MQTTWarte auf Broker-Antwort/);
  const worker=(await diagnosticSnapshot()).mqtt_transport;
  assert.deepEqual(worker,{broker_lookup_pending:false,tcp_connect_pending:false,broker_handshake_pending:true,
   last_broker_lookup_ms:0,max_broker_lookup_ms:7000,last_tcp_connect_ms:38,max_tcp_connect_ms:132,
   broker_lookup_failures:2,receive_budget_disconnects:0,transport_write_failures:1,tcp_connect_failures:3,
   minimum_free_mqtt_connect_stack:904,receive_frame_disconnects:2,session_count:4});
  Object.assign(d.mqtt,{broker_handshake_pending:false,retry_remaining_ms:59001});
  await refreshFixture();
  assert.match(await system.textContent(),/Neuer Versuch frühestens in 60 s/);
  assert.equal((await diagnosticSnapshot()).mqtt_transport.retry_remaining_ms,59001);
  d.mqtt.retry_remaining_ms=300001;
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),/Neuer Versuch frühestens/);
  assert.equal((await diagnosticSnapshot()).mqtt_transport.retry_remaining_ms,undefined);
  delete d.mqtt.retry_remaining_ms;
  for(const key of ['tcp_connect_pending','broker_handshake_pending','last_tcp_connect_ms','max_tcp_connect_ms',
   'tcp_connect_failures','minimum_free_mqtt_connect_stack'])delete d.mqtt[key];
  delete d.mqtt.last_connect_ms;
  delete d.mqtt.max_connect_ms;
  delete d.mqtt.telemetry_timing;
  delete d.mqtt.telemetry_build_failures;
  delete d.mqtt.telemetry_oversize_skips;
  delete d.mqtt.telemetry_publish_failures;
  delete d.mqtt.telemetry_published_count;
  delete d.mqtt.telemetry_compact_published_count;
  delete d.mqtt.virtual_telemetry_timing;
  delete d.mqtt.virtual_telemetry_published_count;
  delete d.mqtt.broker_lookup_pending;
  delete d.mqtt.last_broker_lookup_ms;
  delete d.mqtt.max_broker_lookup_ms;
  delete d.mqtt.broker_lookup_failures;
  delete d.mqtt.receive_budget_disconnects;
  delete d.mqtt.receive_frame_disconnects;
  delete d.mqtt.session_count;
  delete d.mqtt.transport_write_failures;
  delete d.firmware_elf_sha256;
  await refreshFixture();
  await page.waitForFunction(()=>state?.mqtt?.max_connect_ms===undefined);
  assert.doesNotMatch(await system.textContent(),/MQTT-Verbindungsversuch/);
  assert.doesNotMatch(await system.textContent(),/MQTT-Status/);
  assert.doesNotMatch(await system.textContent(),/Abgewiesene MQTT-Empfangspakete/);
  assert.doesNotMatch(await system.textContent(),/MQTT-Adressauflösung|MQTT-Transportfehler|Broker-Adresse wird ermittelt/);
  d.schedule_resume_pending=true;
  d.schedule_resume_blocker='WAIT_TIME';
  d.timed_digital_cutoff={deadline_count:2,last_lag_us:0,max_lag_us:42,unexpected:'private-text',
   outputs:{OUT5_1:{deadline_count:1,last_lag_us:0,max_lag_us:42,extra:'private-text'},
    OUT12_1:{deadline_count:3,last_lag_us:0,max_lag_us:42},unknown:'private-text'}};
  await refreshFixture();
  assert.match(await system.textContent(),/Automatischer Wiederanlauf wartetUhrzeit fehlt/);
  assert.equal(await page.evaluate(()=>scheduleResumeBlockerLabel({
   schedule_resume_pending:true,schedule_resume_blocker:'OUTPUT_TEST'
  })),'Ausgangstest aktiv');
  assert.match(await system.textContent(),/Digitale ZeitabschaltungenNicht prüfbar/);
  assert.doesNotMatch(await system.textContent(),/Timerverzögerung/);
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/Automatic restart pendingClock unavailable/);
  assert.match(await system.textContent(),/Timed digital cutoffsCannot verify/);
  await bootLocale.selectOption('de');
  const [rejectedCutoff]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  assert(!Object.hasOwn(JSON.parse(fs.readFileSync(await rejectedCutoff.path(),'utf8')),'timed_digital_cutoff'));
  const total={deadline_count:2,last_lag_us:0,max_lag_us:42};
  const first={deadline_count:1,last_lag_us:42,max_lag_us:42,extra:'private-text'};
  const second={deadline_count:1,last_lag_us:0,max_lag_us:0};
  const validTimer={...total,outputs:{OUT5_1:first,OUT12_1:second}};
  for(const invalid of [
   {...total,outputs:null},{...total,outputs:{}},{...total,outputs:{OUT5_1:first}},
   {...total,outputs:{...validTimer.outputs,unknown:first}},
   {...total,outputs:{...validTimer.outputs,OUT12_1:{...second,deadline_count:2}}},
   {...total,outputs:{...validTimer.outputs,OUT12_1:{...second,max_lag_us:3}}},
   {...validTimer,last_lag_us:7},{...validTimer,max_lag_us:43},
   {...total,deadline_count:0},{...total,deadline_count:1},{...total,deadline_count:4294967295}
  ])assert.equal(await page.evaluate(x=>timedCutoffDiagnostics(x),invalid),null);
  assert.deepEqual(await page.evaluate(x=>timedCutoffDiagnostics(x),total),total);
  assert.deepEqual(await page.evaluate(timer=>{
   const rows=['OUT12_1','OUT5_1','OUT12_2'].map(id=>({id,commanded_usage_since_boot:{on_ms:0,starts:0}}));
   const check=outputs=>statusCutoffDiagnostics({timed_digital_cutoff:timer,outputs});
   return [check([]),check(rows),check([rows[0],rows[0]]),check([{...rows[0],commanded_usage_since_boot:null}])];
  },total),[total,null,null,null]);
  const unused={deadline_count:0,last_lag_us:0,max_lag_us:0};
  assert.deepEqual(await page.evaluate(x=>timedCutoffDiagnostics(x),unused),unused);
  d.timed_digital_cutoff=validTimer;
  const timerPort=d.outputs.find(row=>row.id==='OUT12_1');
  timerPort.commanded_usage_since_boot={on_ms:0,starts:0};
  await refreshFixture();
  assert.match(await system.textContent(),/Digitale ZeitabschaltungenNicht prüfbar/);
  const [impossible]=await Promise.all([page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())]);
  const rejected=JSON.parse(fs.readFileSync(await impossible.path(),'utf8'));
  assert.equal(rejected.timed_digital_cutoff,undefined);
  assert.deepEqual(rejected.commanded_usage_since_boot.OUT12_1,{on_ms:0,starts:0});
  timerPort.commanded_usage_since_boot={on_ms:0,starts:1};
  await refreshFixture();
  assert.match(await system.textContent(),/Digitale Zeitabschaltungen2/);
  assert.match(await system.textContent(),/Firmware-Timerverzögerung \(zuletzt \/ Maximum\)0 µs \/ 42 µs/);
  await bootLocale.selectOption('en');
  assert.match(await system.textContent(),/Firmware timer lag \(last \/ peak\)0 µs \/ 42 µs/);
  assert.match(await system.textContent(),/OUT5_1 · Cutoffs \/ last timer lag1 \/ 42 µs/);
  const [resumeDiagnostics]=await Promise.all([
   page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const resumeAndCutoff=JSON.parse(fs.readFileSync(await resumeDiagnostics.path(),'utf8'));
  assert.equal(resumeAndCutoff.schedule_resume_blocker,'WAIT_TIME');
  assert.deepEqual(resumeAndCutoff.timed_digital_cutoff,{deadline_count:2,last_lag_us:0,max_lag_us:42,
   outputs:{OUT5_1:{deadline_count:1,last_lag_us:42,max_lag_us:42},OUT12_1:second}});
  await page.evaluate(()=>showOffline());
  assert.doesNotMatch(await system.textContent(),/Automatic restart pending|Timed digital cutoffs|timer lag/);
  await bootLocale.selectOption('de');
  assert.doesNotMatch(await system.textContent(),/Wiederanlauf wartet|Zeitabschaltungen|Timerverzögerung/);
  d.schedule_resume_pending=false;
  delete d.timed_digital_cutoff;
  await refreshFixture();
  assert.doesNotMatch(await system.textContent(),/Automatischer Wiederanlauf wartet|Zeitabschaltungen|Timerverzögerung/);
  delete d.schedule_resume_blocker;
  assert.equal(await system.getByText('Firmware-Fingerabdruck (ELF SHA-256)',{exact:true}).count(),0);
  for(const key of Object.keys(psram))assert.equal(withoutPsramExport[key],undefined);
  assert.match(await page.locator('#system').textContent(),/Ungültige physische Regelquellen2/);
  d.missing_virtual_rule_references=0;
  d.unsupported_physical_rule_references=0;
  await refreshFixture();
  assert(!(await page.locator('#system').textContent()).includes('Fehlende virtuelle Regelquellen'));
  assert(!(await page.locator('#warningList').textContent()).includes('Regelquellen prüfen'));
  assert(!('equipment' in ruleExport)&&!('fan_ports' in ruleExport));
  // Recovery clears central warnings; manual/disabled ports never show old sensor warnings.
  status.rules=[];await refreshFixture();assert.equal(await page.locator('#warningPanel').isVisible(),false);
  assert.match(await page.locator('#system').textContent(),/Regelquellen0 gültig · 0 nicht nutzbar · 2 ohne Prüfergebnis/);
  d.warning='SETTINGS';
  const previousChecks=d.settings_checks;
  d.settings_checks={equipment:true,clock:false,wifi:false};
  await refreshFixture();
  assert.match(await page.locator('#warningProtection').innerText(),/Einstellungen oder Speicher prüfen · Uhrzeit, WLAN/);
  const settingsWarningLink=page.getByRole('button',{name:'Zur Systemdiagnose',exact:true});
  await settingsWarningLink.press('Enter');
  assert(await page.locator('#system').evaluate(node=>node===document.activeElement));
  assert.match(await page.locator('#system').innerText(),/Uhrzeit, WLAN/);
  delete d.settings_checks;
  await refreshFixture();
  assert.equal(await page.locator('#warningProtection p').innerText(),'Board prüfen · Einstellungen oder Speicher prüfen');
  d.settings_checks={equipment:false};
  d.equipment_storage_checks={storage:false};
  await refreshFixture();
  assert.match(await page.locator('#warningProtection').innerText(),/Speicher nicht verfügbar/);
  d.equipment_storage_checks={storage:true,configuration:false,manual_events:false,scheduled_runs:false,
   pump_budget:'not-a-flag',name:'private-setting'};
  d.warning='RESUME_FAILED';
  await refreshFixture();
  assert.match(await page.locator('#system').textContent(),/Zuordnung ungültig/);
  assert.match(await page.locator('#warningProtection').innerText(),/manuelle Pumpenstarts und geplante Pumpenläufe/);
  await page.evaluate(()=>setEventLanguage('en'));
  assert.match(await page.locator('#warningProtection').innerText(),/Keep the controller paused.*manual pump starts and scheduled pump runs.*cannot restore/);
  await page.evaluate(()=>setEventLanguage('de'));
  assert.deepEqual((await diagnosticSnapshot()).equipment_storage_checks,
   {storage:true,configuration:false,manual_events:false,scheduled_runs:false});
  d.warning='OK';
  d.settings_checks={equipment:true};
  d.equipment_storage_checks={storage:true,configuration:true,manual_events:true,scheduled_runs:true,pump_budget:false};
  await refreshFixture();
  assert.match(await page.locator('#warningProtection').innerText(),/Pumpenbudget prüfen/);
  assert.equal((await diagnosticSnapshot()).equipment_storage_checks.pump_budget,false);
  delete d.equipment_storage_checks;
  d.warning='SETTINGS';
  d.settings_checks={fan:false};
  d.fan_policy_checks={FAN1:true,FAN2:false};
  const savedRest=d.rest_mode.enabled;
  d.rest_mode.enabled=false;
  await refreshFixture();
  const repairFan=page.getByRole('button',{name:'Lüfter 2 zurücksetzen'});
  assert(await repairFan.isDisabled());
  assert.equal(await page.getByRole('button',{name:'Lüfter 1 zurücksetzen'}).count(),0);
  d.rest_mode.enabled=true;await refreshFixture();
  const beforeRepair=packets.length;
  await bootLocale.selectOption('en');
  let prompt='';
  page.once('dialog',dialog=>{prompt=dialog.message();return dialog.dismiss();});
  await page.getByRole('button',{name:'Reset fan 2'}).click();
  assert.match(prompt,/Reset fan 2.*remain paused/);
  await bootLocale.selectOption('de');
  assert.equal(packets.length,beforeRepair);
  page.once('dialog',dialog=>dialog.accept());await repairFan.click();
  await page.waitForFunction(()=>el('repairFanPolicy2').hidden);
  assert.deepEqual(packets.splice(beforeRepair),[{cmd:'repair_fan_policy',confirm:true,fan:2,boot_session_id:d.boot_session_id}]);
  delete d.fan_policy_checks;d.rest_mode.enabled=savedRest;
  d.settings_checks=previousChecks;
  d.warning='OTA_BOOT';
  d.healthy=false;
  await refreshFixture();
  assert.match(await page.locator('#warningProtection').innerText(),/Firmware-Start konnte nicht bestätigt werden/);
  d.healthy=true;
  d.warning='OK';
  await page.click('#nav-sensors');
  d.fan_ports[0].mode='manual';await refreshFixture();assert(!(await page.locator('#sensorList').textContent()).includes('Verwendet in Automatikregeln'));assert.equal(await page.locator('#diagnosis_FAN1').count(),0);assert.equal(await page.locator('#warningPanel').isVisible(),false);
  d.devices=[
   {type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,valid:true},
   {type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,valid:false}
  ];
  d.virtual_sensors={...d.virtual_sensors,settings_ok:false};
  const wasPaused=d.rest_mode.enabled;
  d.rest_mode.enabled=false;
  await refreshFixture();
  assert.equal(await page.locator('#warningProtection p').innerText({timeout:5000}),'Konfiguration virtueller Sensoren nicht verfügbar.');
  assert.equal(await page.locator('#operationState').getAttribute('data-paused'),'false');
  await page.getByRole('button',{name:'Zur Systemdiagnose',exact:true}).press('Enter');
  assert(await page.locator('#system').evaluate(node=>node===document.activeElement));
  assert.match(await page.locator('#system').textContent(),/Konfiguration prüfenVirtuelle Sensoren/);
  assert.match(await page.locator('#system').textContent(),/Physische Sensoren1 \/ 2 messbereit/);
  assert.match(await page.locator('#system').textContent(),/Virtuelle SensorenKonfiguration nicht verfügbar/);
  d.virtual_sensors.settings_ok=true;
  d.virtual_sensors.items=[];
  d.rest_mode.enabled=wasPaused;
  await refreshFixture();
  assert.equal(await page.locator('#warningPanel').isVisible(),false);
  assert(!(await page.locator('#system').textContent()).includes('Konfiguration prüfen'));
  assert.match(await page.locator('#system').textContent(),/Virtuelle Sensoren0 konfiguriert/);
  d.optional_settings_checks={climate_inputs:false,targets:true,private_field:'private-setting'};
  await refreshFixture();
  await page.locator('#warningDetails > summary').click();
  assert.match(await page.locator('#warningList p').innerText(),/Standardwerte · Klimaquellen/);
  assert.match(await page.locator('#system').textContent(),/Optionale Einstellungen prüfenKlimaquellen/);
  assert.equal(await page.locator('#rest').isDisabled(),false);
  const optionalExport=await diagnosticSnapshot();
  assert.deepEqual(optionalExport.optional_settings_checks,{climate_inputs:false,targets:true});
  delete d.optional_settings_checks;
  await refreshFixture();
  assert.equal(await page.locator('#warningPanel').isVisible(),false);
  for(const failedStore of ['application','pause']){
   d.pause_save_failed=true;
   d.warning='PAUSE_SAVE_FAILED';
   d.healthy=false;
   d.settings_ok=false;
   d.settings_checks[failedStore]=false;
   d.rest_mode.enabled=true;
   await refreshFixture();
   assert.match(await page.locator('#warningProtection').innerText(),/Pause konnte nicht vollständig gespeichert werden/);
   const pauseReport=await diagnosticSnapshot();
   assert.equal(pauseReport.warning,'PAUSE_SAVE_FAILED');
   assert.equal(pauseReport.pause_save_failed,true);
   assert.equal(pauseReport.settings_checks[failedStore],false);
   assert.equal(pauseReport.paused,true);
   assert.equal(pauseReport.pause_save_reason,undefined); // Older firmware only reports a flag.
   if(failedStore==='application'){
    const help=page.locator('#lockHelp'),warning=page.locator('#warningProtection');
    for(const invalid of ['constructor','private-setting',['FAN_SAVE']]){
     d.pause_save_reason=invalid;await refreshFixture();
     assert.equal(await help.textContent(),'Die Pause konnte nicht vollständig gespeichert werden.');
     assert.doesNotMatch(await warning.innerText(),/private-setting|constructor|FAN_SAVE/);
     assert.equal((await diagnosticSnapshot()).pause_save_reason,undefined);
    }
    for(const [code,fragment] of [
     ['RECOVERY_CURRENT',/Speicherfehler seit dem Start/],['REST_INVALID',/Pauseneintrag/],
     ['INTENT_INVALID',/Betriebsvorgabe/],['FAN_SAVE',/Speichern des Lüfterstopps/],
     ['SAVE_UNCONFIRMED',/Speichern der Pause/],['RECOVERY_INHERITED',/Beim Start wurde eine Freigabesperre/]
    ]){
     d.pause_save_reason=code;await refreshFixture();
     assert.match(await help.innerText(),fragment);
     assert.match(await warning.innerText(),fragment);
     assert.match(await system.textContent(),fragment);
     assert.equal((await diagnosticSnapshot()).pause_save_reason,code);
    }
    await page.evaluate(()=>{setEventLanguage('en');setBootLanguage('en');});
    assert.match(await help.innerText(),/restart block/);
    assert.match(await warning.innerText(),/restart block/);
    assert.match(await system.textContent(),/Release blockedA restart block/);
    await page.evaluate(()=>{setEventLanguage('de');setBootLanguage('de');});
   }
   await page.getByRole('button',{name:'Pause erneut speichern',exact:true}).click();
   await page.waitForFunction(()=>state.pause_save_failed===false);
   // Ignore a stale reason until the next status clears the optional field.
   assert.equal((await diagnosticSnapshot()).pause_save_reason,undefined);
   assert.equal(await page.locator('#lockHelp').textContent(),'');
   assert.doesNotMatch(await system.textContent(),/Beim Start wurde eine Freigabesperre/);
   delete d.pause_save_reason;
   assert.deepEqual(packets.splice(0),[{cmd:'set_rest_mode',enabled:true}]);
   assert.equal(await page.locator('#resumeDialog').isVisible(),false);
   assert.equal(await page.getByRole('button',{name:'Betrieb fortsetzen',exact:true}).isEnabled(),true);
   assert.equal(await page.locator('#warningPanel').isVisible(),false);
  }
  const virtualSensors=d.virtual_sensors;
  delete d.virtual_sensors;
  await refreshFixture();
  assert.equal(await page.locator('#warningPanel').isVisible(),false);
  d.virtual_sensors=virtualSensors;
  // Offline data is labelled unknown; this page must not issue any control POST.
  statusOffline=true;
  await refreshFixture();
  await page.evaluate(()=>setEventLanguage('en'));
  assert.equal(await page.locator('#warningPanel').innerText(),'Warning status unknown');
  await page.evaluate(()=>setEventLanguage('de'));
  assert.equal(await page.locator('#warningPanel').innerText(),'Warnstatus unbekannt');
  assert.equal(packets.length,0);
  await page.evaluate(()=>showView('sensors'));
  assert.match(await page.locator('#sensorConnectionNotice').innerText(),/zuletzt empfangenen Stand/);
  await changeUi('en');
  assert.match(await page.locator('#sensorConnectionNotice').innerText(),/Connection lost.*last received status/);
  await changeUi('de');
  assert.equal(await sensors.count(),2);
  statusOffline=false;
  await refreshFixture();
  assert(await page.locator('#sensorConnectionNotice').isHidden());
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  const replacementId='grova-test-second-controller';
  d.cube_id=replacementId;
  d.devices=[];
  await refreshFixture();
  assert.equal(await sensors.count(),0);
  assert.match(await page.locator('#sensorList').innerText(),/Keine unterstützten Sensoren erkannt/);
  d.virtual_sensors.items=[{id:1,name:'VPD Regal',source:'virtual/000000000000/1',
   temperature_source:'SHT4x@ch3/0x44',humidity_source:'SHT4x@ch3/0x44',signals:[]}];
  await refreshFixture();
  assert.equal(await sensors.count(),1);
  assert.match(await sensors.first().innerText(),/Konfiguriert · nicht erkannt/);
  assert.match(await sensors.first().innerText(),/I²C-Port 3/);
  await revealUses(sensors.first());
  assert.match(await sensors.first().innerText(),/Eingang für virtuelle Sensoren · VPD Regal/);
  d.devices=[{type:'SHT4x',source:'SHT4x@ch3/0x44',channel:3,address:68,ready:true,valid:true,
   signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:25.1,age_ms:200}]}];
  await refreshFixture();
  assert.equal(await sensors.count(),1);
  assert.match(await sensors.first().innerText(),/Messbereit/);
  assert.match(await sensors.first().innerText(),/25,1 °C/);
  await revealUses(sensors.first());
  assert.match(await sensors.first().innerText(),/Eingang für virtuelle Sensoren · VPD Regal/);
  // Continue the clock tests in a fresh tab context for the replacement Core.
  assert(await page.locator('#coreChange').isVisible());
  assert.equal(packets.length,0);
  await Promise.all([page.waitForEvent('load'),page.locator('#coreChange button').click()]);
  await page.waitForFunction(id=>connected&&state?.cube_id===id&&el('coreChange').hidden,replacementId);
  await idle();
  await page.evaluate(()=>showView('settings'));
  const manualClock=page.getByRole('button',{name:'Browserzeit übernehmen'});
  assert(await page.locator('#manualClock').isHidden());
  const clockPanel=page.locator('#clock');
  delete d.rtc.boot_sample;  // Older firmware has no initial sample record.
  await refreshFixture();
  assert.doesNotMatch(await clockPanel.innerText(),/Hardware-Uhr beim Start/);
  d.rtc.used_for_boot=true;
  d.rtc.boot_sample=null;  // Later recovery must not imply a successful startup read.
  await refreshFixture();
  assert.match(await clockPanel.innerText(),/Hardware-Uhr beim Start\s+Zeit nicht übernommen/);
  d.rtc.boot_sample={epoch_s:Date.UTC(2026,11,3,6,2,4)/1000,uptime_ms:1375,backup_configured:true};
  await refreshFixture();
  assert.match(await clockPanel.innerText(),/2026-12-03 06:02:04 UTC/);
  d.manual_time_available=true;d.rest_mode.enabled=false;
  d.boot_session_id='a1234567890bcdef';
  await refreshFixture();
  assert(await manualClock.isVisible()&&await manualClock.isDisabled());
  assert(await page.locator('#manualClockHint').isVisible());
  d.rest_mode.enabled=true;
  await refreshFixture();
  assert(await manualClock.isEnabled());
  const epoch=Date.UTC(2026,11,3,15,45,20)/1000;
  await page.evaluate(stamp=>{Date.now=()=>stamp*1000;},epoch);
  await page.selectOption('#uiLanguage','en');
  assert.match(await clockPanel.innerText(),/Hardware clock at startup\s+2026-12-03 06:02:04 UTC/);
  const dismiss=page.waitForEvent('dialog').then(dialog=>{
   assert.match(dialog.message(),/Use browser time.*16:45:20.*Operation will stay paused/);
   return dialog.dismiss();
  });
  await Promise.all([page.getByRole('button',{name:'Use browser time'}).click(),dismiss]);
  assert.equal(packets.length,0);
  await page.selectOption('#uiLanguage','de');
  const accept=page.waitForEvent('dialog').then(dialog=>{
   assert.match(dialog.message(),/16:45:20.*Betrieb bleibt pausiert/);
   return dialog.accept();
  });
  await Promise.all([manualClock.click(),accept]);
  await page.waitForFunction(()=>state?.time_source==='manual'&&!busy);
  assert.deepEqual(packets,[{cmd:'set_manual_time',epoch_s:epoch,boot_session_id:d.boot_session_id}]);
  assert.match(await page.locator('#clock').innerText(),/Manuell bis zum nächsten NTP-Abgleich/);
  assert.match(await clockPanel.innerText(),/2026-12-03 06:02:04 UTC/);
  assert.match(await page.locator('#message').textContent(),/Browserzeit übernommen/);
  assert(await page.locator('#manualRtcOption').isHidden());
  d.manual_time_rtc_available=true;
  await refreshFixture();
  const writeRtc=page.getByRole('checkbox',{name:'Auch in der Hardware-Uhr speichern'});
  assert(await writeRtc.isVisible()&&await writeRtc.isEnabled());
  await writeRtc.check();
  const acceptRtc=page.waitForEvent('dialog').then(dialog=>{
   assert.match(dialog.message(),/Hardware-Uhr speichern.*Betrieb bleibt pausiert/);
   return dialog.accept();
  });
  await Promise.all([manualClock.click(),acceptRtc]);
  await page.waitForFunction(()=>!busy);
  assert.deepEqual(packets[1],{cmd:'set_manual_time',epoch_s:epoch,boot_session_id:d.boot_session_id,write_rtc:true});
  assert.match(await page.locator('#message').textContent(),/Hardware-Uhr gespeichert und geprüft/);
  for(const rtc of [false,true]){
   // Simulate time passing while the native confirmation blocks the event loop.
   const delayed=async change=>page.evaluate(async({change,rtc,epoch})=>{
    const messages=[],original=window.confirm,boot=state.boot_session_id;
    let now=epoch;
    el('manualRtcWrite').checked=rtc;
    Date.now=()=>now*1000;
    window.confirm=message=>{
     messages.push(message);
     if(change==='reboot')state.boot_session_id='0000000000000999';
     if(messages.length===1||change==='expired')now+=180;
     return messages.length===1||change!=='cancel';
    };
    try{await useBrowserTime();return messages;}
    finally{window.confirm=original;Date.now=()=>epoch*1000;state.boot_session_id=boot;}
   },{change,rtc,epoch});
   const count=packets.length;
   assert.equal((await delayed('reboot')).length,1);
   assert.equal((await delayed('cancel')).length,2);
   assert.equal((await delayed('expired')).length,2);
   assert.equal(packets.length,count);
   const previews=await delayed('accept');
   assert.match(previews[0],/16:45:20/);assert.match(previews[1],/16:48:20/);
   assert.equal(packets.length,count+1);
   assert.deepEqual(packets.at(-1),{cmd:'set_manual_time',epoch_s:epoch+180,boot_session_id:d.boot_session_id,
    ...(rtc?{write_rtc:true}:{})});
  }
  const downloadButton=page.getByRole('button',{name:'Diagnose herunterladen',includeHidden:true});
  await downloadButton.evaluate(button=>{for(let el=button.parentElement;el;el=el.parentElement)if(el.tagName==='DETAILS')el.open=true;});
  const [manualDiagnostics]=await Promise.all([
   page.waitForEvent('download'),downloadButton.click()
  ]);
  assert.equal(JSON.parse(fs.readFileSync(await manualDiagnostics.path(),'utf8')).time_source,'manual');
  d.manual_time_available=false;d.time_source='ntp';
  await refreshFixture();
  assert(await page.locator('#manualClock').isHidden());
  assert(await page.locator('#manualRtcOption').isHidden());
  d.rest_mode.enabled=false;await refreshFixture();
  const zoneSelect=page.locator('#scheduleZone'),saveZone=page.locator('#saveZone');
  assert(await zoneSelect.isDisabled()&&await saveZone.isDisabled());
  d.rest_mode.enabled=true;await refreshFixture();
  await zoneSelect.selectOption('UTC');await refreshFixture();
  assert.equal(await zoneSelect.inputValue(),'UTC');
  const packetCount=packets.length;
  page.once('dialog',dialog=>dialog.dismiss());await saveZone.click();
  assert.equal(packets.length,packetCount);
  page.once('dialog',dialog=>dialog.accept());await saveZone.click();await idle();
  assert.deepEqual(packets.slice(packetCount),[{cmd:'set_schedule_timezone',timezone:'UTC',boot_session_id:d.boot_session_id}]);
  await page.evaluate(()=>{
   showView('settings');
   for(let n=el('mqttTls').parentElement;n;n=n.parentElement)if(n.tagName==='DETAILS')n.open=true;
  });
  const saveBroker=page.getByRole('button',{name:'MQTT speichern'}),ca=page.locator('#mqttCa');
  await page.locator('#mqttPort').fill('1883');
  await page.locator('#mqttTls').check();
  assert.equal(await page.locator('#mqttPort').inputValue(),'8883');
  const beforeBroker=packets.length;
  await saveBroker.click();
  assert.equal(packets.length,beforeBroker);
  await ca.fill('-----BEGIN PRIVATE KEY-----');
  await saveBroker.click();
  assert.equal(packets.length,beforeBroker);
  const pem='-----BEGIN CERTIFICATE-----\nY2E=\n-----END CERTIFICATE-----';
  await ca.fill(pem);await page.locator('#mqttHost').fill('broker.test');
  await page.locator('#mqttPassword').fill('draft-secret');
  const switchSettings=lang=>page.evaluate(value=>setUiLanguage(value),lang);
  await switchSettings('en');
  assert.equal(await page.locator('#mqttHost').getAttribute('placeholder'),'IP address or hostname');
  assert.match(await page.locator('#mqttCaField').innerText(),/Public CA certificate.*initial TLS setup/s);
  assert.equal(await ca.inputValue(),pem);
  assert.equal(await page.locator('#mqttPassword').inputValue(),'draft-secret');
  assert.equal(await page.locator('#mqttPort').inputValue(),'8883');
  assert.match(await page.locator('#saveDisplay').textContent(),/Save display/);
  assert(!/draft-secret|Y2E=/.test(await page.locator('body').innerText()));
  await switchSettings('de');
  assert.equal(packets.length,beforeBroker);
  await page.locator('#mqttPassword').fill('');
  await saveBroker.click();await idle();
  assert.equal(packets.at(-1).tls_ca,pem);
  assert.equal(packets.at(-1).tls,true);
  assert.equal(await ca.inputValue(),'');
  await saveBroker.click();await idle();
  assert.equal(packets.length,beforeBroker+2);
  assert.equal(packets.at(-1).tls_ca,undefined);
  d.mqtt_connected=true;
  const inputPanel=page.locator('#mqttInputs');
  await inputPanel.locator('summary').click();
  await inputPanel.locator('#mqttInputId').fill('room');
  await inputPanel.locator('#mqttInputSignal').selectOption('climate.humidity_pct');
  await inputPanel.getByRole('button',{name:'Eingang hinzufügen'}).click();await idle();
  await inputPanel.getByRole('button',{name:'Entfernen'}).waitFor();
  assert.match(await inputPanel.locator('li').innerText(),/room.*0 %/);
  await switchSettings('en');
  assert.match(await inputPanel.locator('li').innerText(),/room.*umidity.*0 %.*Remove/s);
  assert.equal(await inputPanel.locator('#mqttInputId').inputValue(),'room');
  assert.equal(await inputPanel.locator('#mqttInputSignal').inputValue(),'climate.humidity_pct');
  await switchSettings('de');
  assert(await page.evaluate(()=>sensorOptions().some(([id])=>id==='mqtt/room|climate.humidity_pct')));
  const afterInput=packets.length;
  assert(await inputPanel.getByRole('button',{name:'Eingang hinzufügen'}).isDisabled());
  assert.match(await inputPanel.locator('#mqttInputHint').innerText(),/bereits eingerichtet/);
  await page.evaluate(()=>saveMqttInput());
  assert.equal(packets.length,afterInput);
  await inputPanel.getByRole('button',{name:'Entfernen'}).click();await idle();
  assert.deepEqual(packets.at(-1).inputs,[]);
  d.mqtt.inputs_ok=true;d.rest_mode.enabled=true;
  await refreshFixture();
  const archive={format:'grova-mqtt-inputs',version:1,cube_id:d.cube_id,inputs:[{id:'leaf',signal:'light.lux'}]};
  const restore=inputPanel.locator('#restoreMqttInputs'),file=inputPanel.locator('#mqttInputBackup');
  const loadInputs=async content=>{
   await file.setInputFiles({name:'inputs.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(content))});
   await idle();
  };
  for(const bad of [{...archive,cube_id:'elsewhere'},{...archive,inputs:[...archive.inputs,...archive.inputs]},
                    {...archive,inputs:[{...archive.inputs[0],value:5}]}]){
   await loadInputs(bad);assert(await restore.isDisabled());
  }
  const beforeRestore=packets.length;
  const reviewInputs=inputPanel.locator('#mqttInputRestoreReview');
  const downloadInputs=inputPanel.locator('#downloadMqttInputs');
  const priorClimate=d.virtual_climate,priorNamed=d.virtual_sensors.items,priorFans=d.fan_ports;
  const airKey='virtual/1312111017161514/1',external='mqtt/room';
  const room={id:'room',signal:'climate.humidity_pct'};
  d.mqtt.inputs=[{...room,source:external,unit:'%',value:51,age_ms:500}];
  d.virtual_climate={...priorClimate,input_mode:'fixed',temperature_source:primary,humidity_source:external};
  d.virtual_sensors.items=[{id:1,name:'Shelf',source:airKey,temperature_source:primary,humidity_source:external,signals:[]}];
  d.fan_ports=structuredClone(priorFans);
  const externalFan=(port,name,source,signal)=>({...port,name,enabled:true,mode:'automatic',
   automation:{fallback_percent:35,rules:[{source,signal,direction:'lower',target:1,band:1}]}});
  d.fan_ports[0]=externalFan(priorFans[0],'Supply',external,room.signal);
  d.fan_ports[1]=externalFan(priorFans[1],'Extract',airKey,'climate.air_vpd_kpa');
  await refreshFixture();
  const binding=inputPanel.locator('#mqttInputList li');
  assert.match(await binding.innerText(),/Supply.*Shelf.*Extract.*sekundengenau/s);
  assert.match(await binding.innerText(),/Feste Klimaquellen/);
  await loadInputs({...archive,inputs:[{id:'room',signal:'light.lux'}]});
  assert.match(await reviewInputs.innerText(),/room.*Supply.*Shelf.*Extract/s);
  await switchSettings('en');
  assert.match(await reviewInputs.innerText(),/Affected.*room.*Supply.*Shelf.*Extract/s);
  assert.match(await binding.innerText(),/Fixed climate sources.*one-second/s);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  // The same value can arrive while the rule dependencies change.
  d.fan_ports[1].mode='manual';
  await refreshFixture();
  assert.doesNotMatch(await reviewInputs.innerText(),/Extract/);
  assert.doesNotMatch(await binding.innerText(),/Extract/);
  await loadInputs({...archive,inputs:[room,...archive.inputs]});
  assert.doesNotMatch(await reviewInputs.innerText(),/Affected|Supply|Shelf/);
  d.virtual_climate={input_mode:'auto'};
  d.virtual_sensors.items=[];
  const supply=d.fan_ports[0].automation.rules[0];
  supply.source=primary;
  supply.source_policy={sources:[primary,external],signal:room.signal,quorum:1,max_spread:4};
  await refreshFixture();
  assert.match(await binding.innerText(),/Backup source for automation rules · Supply/);
  assert.doesNotMatch(await binding.innerText(),/one-second|Shelf|Extract/);
  d.virtual_climate=priorClimate;d.virtual_sensors.items=priorNamed;d.fan_ports=priorFans;
  await switchSettings('de');
  assert.equal(packets.length,beforeRestore);
  delete d.mqtt.inputs; // Firmware omits an empty bank.
  await refreshFixture();
  await loadInputs(archive);assert(await restore.isEnabled());
  await switchSettings('en');
  assert.match(await reviewInputs.innerText(),/Current: none.*After restore: leaf/);
  assert(await restore.isEnabled());
  assert(await downloadInputs.isEnabled());
  for(const invalid of [null,{},[null],[...archive.inputs,...archive.inputs],[{id:'leaf',signal:'other'}]]){
   d.mqtt.inputs=invalid;await refreshFixture();
   assert(await restore.isDisabled());
   assert(await downloadInputs.isDisabled());
   await loadInputs(archive);
   assert.match(await reviewInputs.innerText(),/Current assignments unavailable/);
   assert(await restore.isDisabled());
  }
  d.mqtt.inputs=[];await refreshFixture();
  assert(await restore.isDisabled());
  await switchSettings('de');
  assert.match(await reviewInputs.innerText(),/Aktuelle Zuweisungen fehlen/);
  await loadInputs(archive);assert(await restore.isEnabled());
  d.mqtt.inputs=[{id:'other',signal:'light.lux'}];
  await refreshFixture();
  assert(await restore.isDisabled());
  assert.equal(packets.length,beforeRestore);
  d.rest_mode.enabled=false;await refreshFixture();
  await loadInputs(archive);assert(await restore.isDisabled());
  d.rest_mode.enabled=true;await refreshFixture();
  assert(await restore.isEnabled());
  // A boot waiting for time is still released. The operator must be able to cancel it.
  Object.assign(d,{schedule_resume_pending:true,schedule_run_enabled:true,schedule_resume_blocker:'WAIT_TIME'});
  await refreshFixture();
  assert.equal(await page.locator('#rest').textContent(),'Alles pausieren');
  for(const id of ['restoreMqttInputs','resetTargets','saveOtaPrefix'])
   assert(await page.locator('#'+id).isDisabled(),id);
  await page.locator('#rest').click();await idle();
  assert.deepEqual(packets.splice(beforeRestore),[{cmd:'set_rest_mode',enabled:true}]);
  assert(!await page.locator('#resumeDialog').isVisible());
  await refreshFixture();
  assert(await restore.isEnabled());
  await restore.click();await idle();
  assert.equal(packets.length,beforeRestore+1);
  assert.deepEqual(packets.at(-1).backup,archive);
  await loadInputs(archive);assert(await restore.isDisabled());
  const [mqttFile]=await Promise.all([page.waitForEvent('download'),inputPanel.locator('#downloadMqttInputs').click()]);
  assert.deepEqual(JSON.parse(fs.readFileSync(await mqttFile.path(),'utf8')),archive);
  Object.assign(d.mqtt,{tls_clock_ready:false,tls_last_error:'HOSTNAME_MISMATCH',configured:true,
   last_tls_handshake_ms:84,max_tls_handshake_ms:131,tls_failures:1});
  d.mqtt_connected=false;
  await refreshFixture();
  assert.match(await system.textContent(),/Warte auf gültige Uhrzeit für TLS/);
  assert.match(await system.textContent(),/Brokername passt nicht zum Zertifikat/);
  assert.match(await system.textContent(),/MQTT-TLS-Aufbau \(zuletzt \/ Maximum\)84 ms \/ 131 ms/);
  assert.equal((await diagnosticSnapshot()).mqtt_transport.tls_failures,1);
  assert.equal(await zoneSelect.inputValue(),'UTC');
  assert.deepEqual(errors,[]);console.log('Diagnostics UI passed: values, rules, recovery, offline, mobile and confirmed browser time in Pause');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
