// Browser acceptance for the production embedded page. No device or network service is contacted.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const blank=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const html = require('./dashboard_source.cjs').loadDashboard();
 const d=structuredClone(blank),packets=[],errors=[];let mode='',offline=false,historyGap=false,historyPoints=11;
 let statusRequests=0,historyRequests=0,releaseStatus,notifyHeldStatus;
 let sharedLayout={version:1,revision:0,layout:null},conflictLayout=false;
 const offsets={revision:0,settings_ok:true,items:[]};
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1180,height:1000}});page.on('pageerror',e=>errors.push(e.message));
  await page.addInitScript(()=>{
   const schedule=window.setInterval.bind(window);
   window.setInterval=(callback,delay,...args)=>{
    const timer=schedule(callback,delay,...args);
    (window.testTimers??={})[delay]=callback;
    if(callback.name==='pollStatus')window.testStatusPoll={timer,delay};
    return timer;
   };
  });
  let redundancyRequests=0;
  const serve=async route=>{
   const req=route.request();
   if(req.url().endsWith('/api/v1/configuration/restore/preview')){
    const p=req.postDataJSON();
    assert.equal(req.method(),'POST');
    assert.deepEqual(p,{expected_revision:sharedLayout.revision,backup:{format:'grova-dashboard-layout',version:1,layout:sharedLayout.layout}});
    return route.fulfill({json:{valid:true,scope:'dashboard_layout',expected_revision:p.expected_revision,boot_session_id:d.boot_session_id}});
   }
   if(req.url().endsWith('/api/v1/sensors/redundancy/preview')){
    ++redundancyRequests;
    const policy=req.postDataJSON();
    assert.deepEqual(policy,{signal:'climate.temperature_c',sources:['SHT4x@ch0/0x44','SHT4x@ch1/0x44'],quorum:1,max_spread:2});
    if(mode==='preview-unavailable')return route.fulfill({status:503,json:{}});
    const primary=mode==='preview-primary',skew=mode==='preview-skew'||mode==='wrong-skew';
    const observations=policy.sources.map((source,i)=>i||primary||skew?{source,quality:'OK',age_ms:i&&skew?2861:0,value:20}:
     {source,quality:'MISSING'});
    if(mode==='wrong-sources')observations.reverse();
    const report={cube_id:d.cube_id,boot_session_id:d.boot_session_id,signal:policy.signal,
     quorum:policy.quorum,observations,sample_skew_ms:mode==='wrong-skew'?100:skew?2861:0,max_sample_skew_ms:2000,
     state:skew?'sample_skew':primary?'primary':'fallback',valid_sources:primary||skew?2:1,spread:0};
    if(!skew)Object.assign(report,{selected_source:policy.sources[primary?0:1],value:20});
    if(mode==='bad-source')report.selected_source=policy.sources[0];
    if(mode==='bad-value')report.value=19;
    if(mode==='bad-state')report.state='primary';
    if(mode==='bad-spread')report.spread=2;
    if(mode==='bad-quorum')report.state='below_quorum';
    if(mode==='bad-limit')report.max_sample_skew_ms=5000;
    if(mode==='bad-timing')observations[1].timing='unknown_sample_time';
    return route.fulfill({json:report});
   }
   if(req.url().endsWith('/api/v1/sensors/descriptors')){
    const reading={signal:'climate.temperature_c',quality:'OK',raw_value:21.5,sampled_at_ms:99000,age_ms:42};
    if(mode==='stale-reference')reading.age_ms=10000;
    if(mode==='later-reference')reading.raw_value=23;
    if(mode==='limit-reference')reading.raw_value=85;
    if(mode==='outside-reference')reading.raw_value=86;
    if(mode==='low-reference')reading.raw_value=-41;
    if(mode==='precise-reference')reading.raw_value=22.249;
    const serial_hex=mode==='swapped-reference'?'abcdef01':'00000001';
    const offset=offsets.items.find(row=>row.serial_hex===serial_hex);
    if(offset)Object.assign(reading,{offset_milli:offset.offset_milli,corrected_value:reading.raw_value+offset.offset_milli/1000});
    if(mode==='wrong-corrected'&&offset)reading.corrected_value+=2;
    const snapshot={version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,max_sample_age_ms:10000,
     display_offsets:offsets,
     items:[{source:'SHT4x@ch0/0x44',serial_hex:mode==='policy-swap'?'00000022':'00000011'},{source:'SHT4x@ch2/0x44',serial_hex,reference_readings:[reading]},
      {source:'SCD41@ch3/0x62',serial_hex:'00000000007B',reference_readings:[{...reading,
       signal:'climate.co2_ppm',raw_value:mode==='co2-next'?580:525},
       {...reading,signal:'climate.temperature_c',raw_value:24},{...reading,signal:'climate.humidity_pct',raw_value:50}]}]};
    if(mode==='twice-reference')snapshot.items[1].reference_readings.push(reading);
    if(mode==='replacement')Object.assign(snapshot.items[1],{previous_serial_hex:'ABCD1234',replacements_since_boot:2});
    if(mode==='binding-error')snapshot.items[1].binding_error=true;
    if(mode==='duplicate-offset')snapshot.display_offsets={...offsets,items:[...offsets.items,...offsets.items]};
    if(mode==='old-limit')snapshot.max_sample_age_ms=10001;
    return route.fulfill({json:snapshot});
   }
   if(req.url().endsWith('/api/v1/dashboard/layout'))return route.fulfill({json:sharedLayout});
   if(req.url().endsWith('/api/v1/status?compression=deflate')){
    ++statusRequests;
    if(mode==='hold-status'){
     const snapshot=structuredClone(d);
     await new Promise(resolve=>{releaseStatus=resolve;notifyHeldStatus();});
     return route.fulfill({json:snapshot});
    }
    if(mode==='hang-status'){await new Promise(r=>setTimeout(r,5600));try{await route.fulfill({json:d});}catch{}return;}
    return route.fulfill({status:offline?503:200,json:offline?{error:'offline'}:d});
   }
   if(req.url().endsWith('/api/v1/control')){
    assert.equal(req.headers()['x-grova-core'],d.cube_id);
    if(mode==='changed-core'){
     mode='changed-core-replied';
     return route.fulfill({status:409,json:{ok:false,error:'CORE_CHANGED',message:'Controller identity changed'}});
    }
    const p=req.postDataJSON();packets.push(p);
    if(p.cmd==='confirm_sensor_replacement')mode='';
    if(p.cmd==='set_sensor_offset'){
     const {source,serial_hex,signal,offset_milli}=p;
     offsets.items=offset_milli?[{source,serial_hex,signal,offset_milli}]:[];
     offsets.revision++;
    }
    if(p.cmd==='set_dashboard_layout'||p.cmd==='reset_dashboard_layout'){
     assert.equal(p.boot_session_id,d.boot_session_id);
     assert.equal(p.confirm,p.cmd==='reset_dashboard_layout'?true:undefined);
     if(conflictLayout||p.expected_layout_revision!==sharedLayout.revision){
      return route.fulfill({status:400,json:{ok:false,message:'Layout wurde geändert.'}});
     }
     const layout=p.cmd==='reset_dashboard_layout'
      ?{hidden:[],order:[],wide:[],sourceCards:[],sources:[]}:p.layout;
     sharedLayout={version:1,revision:sharedLayout.revision+1,layout};
     return route.fulfill({json:{ok:true,message:'Layout saved'}});
    }
    if(mode==='lost-request')return route.abort();
    if(mode==='reject-write')return route.fulfill({status:400,json:{ok:false,message:'Speichern fehlgeschlagen'}});
    if(p.cmd==='repair_pump_budget')delete d.pump_budget_repair_needed;
    if(p.cmd==='configure_equipment'){
     if(p.expected_revision!==d.equipment_revision)return route.fulfill({status:400,json:{ok:false,message:'Configuration changed'}});
     d.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,startup_remaining_ms:0,remaining_ms:0,requested_percent:0,applied_percent:0,reason:'REST'}));
     d.fan_ports=p.fan_ports;d.equipment_revision++;
     for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
    }
    if(p.cmd==='set_rest_mode')d.rest_mode.enabled=p.enabled;
    if(p.cmd==='set_rest_mode'&&mode==='boot-after-pause')d.boot_session_id='1122334455667788';
    if(p.cmd==='set_rest_mode'&&mode==='unsaved-pause')d.pause_save_failed=true;
    if(mode==='drop-ack')return route.abort();
    if(mode==='ack-offline')offline=true;
    return route.fulfill({json:{ok:true,message:'Applied'}});
   }
   if(req.url().includes('/api/v1/history'))++historyRequests;
   if(req.url().endsWith('/api/v1/history'))return route.fulfill({json:{volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,
    samples:Array.from({length:historyPoints},(_,i)=>({uptime_ms:i*30000+(i>=5?6000:0),epoch_s:null})),series:[
    {kind:'sensor',source:'SHT4x@root0/0x44',signal:'climate.humidity_pct',unit:'%',values:Array.from({length:historyPoints},(_,i)=>48-i/5)},
    {kind:'sensor',source:'virtual/000000000000/1',signal:'climate.air_vpd_kpa',unit:'kPa',values:Array(historyPoints).fill(null)},
    {kind:'sensor',source:'virtual/000000000000/2',signal:'climate.air_vpd_kpa',unit:'kPa',values:Array(historyPoints).fill(null)},
    {kind:'sensor',source:'SHT4x@ch3/0x44',signal:'climate.temperature_c',unit:'C',values:Array(historyPoints).fill(null)},
    {kind:'sensor',source:'SHT4x@root0/0x44',signal:'climate.temperature_c',unit:'C',values:Array.from({length:historyPoints},(_,i)=>historyGap&&i===5?null:22+i/10)}
   ]}});
   return route.fulfill({contentType:'text/html',body:html});
  };
  await page.route('http://grova.test/**',serve);
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT5_1_active',{state:'attached'});await idle();
  assert.equal(await page.locator('#equipment article').count(),0);assert.equal(await page.locator('#fanCard1').isVisible(),false);assert(await page.locator('#emptyEquipment').isHidden());
  assert(await page.locator('#setupStart').isVisible());assert(await page.locator('#rest').isHidden());
  assert.equal(await page.locator('#lockState').innerText(),'Ausgänge pausiert');assert.equal(packets.length,0);
  assert.equal(await page.locator('#nextAction').innerText(),'Zeitpläne pausiert.');
  // Shared safety summaries and keyboard navigation belong to every view.
  const originalWarning=d.warning;
  await page.keyboard.press('Tab');
  const skipLink=page.getByRole('link',{name:'Zum Inhalt springen'});
  assert(await skipLink.evaluate(link=>link===document.activeElement&&link.getBoundingClientRect().width>1));
  await page.keyboard.press('Enter');
  assert.equal(await page.evaluate(()=>document.activeElement.id),'appContent');
  assert.equal(await page.locator('#nav-overview').getAttribute('aria-current'),'page');
  await page.keyboard.press('Tab');
  assert(await page.evaluate(()=>el('appContent').contains(document.activeElement)));
  const repairPanel=page.locator('#pumpBudgetRepairPanel'),repair=page.locator('#pumpBudgetRepair');
  assert(await repairPanel.isHidden());
  const originalTime=d.time_synced;
  d.pump_budget_repair_needed=true;d.time_synced=false;
  await refreshFixture();
  assert(await repairPanel.isVisible()&&await repair.isDisabled());
  d.time_synced=true;d.rest_mode.enabled=false;
  await refreshFixture();
  assert(await repair.isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  assert(await repair.isEnabled());
  await page.evaluate(()=>setUiLanguage('en'));
  let ledgerPrompt='';
  page.once('dialog',dialog=>{ledgerPrompt=dialog.message();return dialog.dismiss();});
  await repair.click();
  assert.match(ledgerPrompt,/all three switched outputs.*next UTC day/);
  await page.evaluate(()=>setUiLanguage('de'));
  assert.equal(packets.length,0);
  page.once('dialog',dialog=>{assert.match(dialog.message(),/UTC-Tag vollständig reserviert/);return dialog.accept();});
  await repair.click();
  await page.waitForFunction(()=>!busy&&!state.pump_budget_repair_needed);
  assert.deepEqual(packets.splice(0),[{cmd:'repair_pump_budget',confirm:true,boot_session_id:d.boot_session_id,expected_revision:d.equipment_revision}]);
  assert(await repairPanel.isHidden());
  d.time_synced=originalTime;
  await refreshFixture();
  d.warning='SETTINGS';
  await refreshFixture();
  await page.waitForFunction(()=>state?.warning==='SETTINGS');
  const operation=page.locator('#operationState'),warnings=page.locator('#warningPanel');
  const contrastTargets=['#nav-overview','#nav-settings','#lockState','#lockHelp','#warningProtection p'];
  for(const colorScheme of ['light','dark']){
   await page.emulateMedia({colorScheme});
   const ratios=await page.evaluate(selectors=>{
    const canvas=document.createElement('canvas');
    canvas.width=canvas.height=1;
    const context=canvas.getContext('2d',{willReadFrequently:true});
    const luminance=()=>{
     const rgb=[...context.getImageData(0,0,1,1).data].slice(0,3).map(channel=>{
      const value=channel/255;
      return value<=.04045?value/12.92:((value+.055)/1.055)**2.4;
     });
     return rgb[0]*.2126+rgb[1]*.7152+rgb[2]*.0722;
    };
    return selectors.map(selector=>{
     const target=document.querySelector(selector),layers=[];
     for(let node=target;node;node=node.parentElement)layers.unshift(getComputedStyle(node).backgroundColor);
     context.clearRect(0,0,1,1);
     for(const color of layers){context.fillStyle=color;context.fillRect(0,0,1,1);}
     const background=luminance();
     context.fillStyle=getComputedStyle(target).color;
     context.fillRect(0,0,1,1);
     const foreground=luminance();
     return (Math.max(background,foreground)+.05)/(Math.min(background,foreground)+.05);
    });
   },contrastTargets);
   ratios.forEach((ratio,index)=>assert(ratio>=4.5,
    `${colorScheme}: ${contrastTargets[index]} text contrast is ${ratio.toFixed(2)}`));
  }
  await page.emulateMedia({colorScheme:'no-preference'});
  const views=['overview','manage','sensors','history','settings'];
  for(const width of [320,390,1180]){
   await page.setViewportSize({width,height:844});
   await page.locator('#nav-overview').focus();
   if(width===320){
    // Re-selecting the current tab must reveal the safety summaries after scrolling.
    assert.equal(await page.locator('#nav-overview').getAttribute('aria-current'),'page');
    await page.evaluate(()=>window.scrollTo(0,document.documentElement.scrollHeight));
    assert(await operation.evaluate(node=>node.getBoundingClientRect().top<0));
   }
   for(const [index,view] of views.entries()){
    const nav=page.locator('#nav-'+view);
    if(index)await page.keyboard.press('Tab');
    assert.equal(await page.evaluate(()=>document.activeElement.id),'nav-'+view);
    await page.keyboard.press(index%2?'Space':'Enter');
    assert.equal(await nav.getAttribute('aria-current'),'page');
    assert.equal(await page.locator('nav [aria-current="page"]').count(),1);
    for(const name of views)assert.equal(await page.locator('#view-'+name).isVisible(),name===view);
    assert.equal(await page.evaluate(()=>document.activeElement.id),'nav-'+view);
    assert.equal(await operation.getAttribute('data-paused'),'true');
    assert.match(await operation.innerText(),/Ausgänge pausiert/);
    assert.match(await warnings.innerText(),/Einstellungen oder Speicher prüfen/);
    const layout=await page.evaluate(()=>{
     const banners=['operationState','warningPanel'].map(id=>document.getElementById(id).getBoundingClientRect());
     return {scrollY,scrollWidth:document.documentElement.scrollWidth,
      visible:banners.every(rect=>rect.width>0&&rect.left>=0&&rect.right<=innerWidth&&rect.top>=0&&rect.bottom<=innerHeight)};
    });
    assert(layout.visible&&layout.scrollWidth<=width,`${view} at ${width}px: ${JSON.stringify(layout)}`);
   }
  }
  await page.setViewportSize({width:320,height:844});
  await page.locator('#nav-sensors').press('Enter');
  const referenceWrites=packets.length;
  assert(await page.locator('#sensorRedundancy summary').isHidden());
  await page.locator('#sensorExpert > summary').click();
  await page.locator('#sensorRedundancy summary').click();
  await page.locator('#redundancyPrimary').fill('SHT4x@ch0/0x44');
  await page.locator('#redundancyFallback').fill('SHT4x@ch1/0x44');
  await page.locator('#redundancySpread').fill('2');
  await page.getByRole('button',{name:'Quellenauswahl prüfen'}).click();
  await page.waitForFunction(()=>el('redundancyResult').textContent.includes('Ersatzquelle · SHT4x@ch1/0x44'));
  await page.locator('#rememberRedundancy').click();
  await page.waitForFunction(()=>el('redundancyStorage').textContent.includes('im Browser gespeichert'));
  const changeSensorLanguage=lang=>page.evaluate(value=>setUiLanguage(value),lang);
  await changeSensorLanguage('en');
  assert.match(await page.locator('#redundancyResult').innerText(),/Fallback source.*SHT4x@ch1.*Value 20.*Valid 1 of 2/);
  assert.match(await page.locator('#redundancyStorage').innerText(),/Saved the selection/);
  assert.equal(await page.locator('#redundancySpread').inputValue(),'2');
  assert.equal(await page.locator('#redundancySignal').inputValue(),'climate.temperature_c');
  assert(await page.locator('#rememberRedundancy').isEnabled());
  await changeSensorLanguage('de');
  assert.equal(redundancyRequests,1);
  const changes=page.locator('#redundancyChanges li'),checkSources=page.getByRole('button',{name:'Quellenauswahl prüfen'});
  mode='preview-primary';
  await checkSources.click();
  await page.waitForFunction(()=>el('redundancyChanges').firstChild?.textContent.includes('→ Hauptquelle'));
  mode='preview-unavailable';
  await checkSources.click();
  await page.waitForFunction(()=>el('redundancyChanges').firstChild?.textContent.includes('nicht verfügbar'));
  assert(await page.locator('#rememberRedundancy').isDisabled());
  mode='';
  await checkSources.click();
  await page.waitForFunction(()=>el('redundancyChanges').firstChild?.textContent.includes('Erste Beobachtung · Ersatzquelle'));
  assert.equal(await changes.count(),4);
  mode='preview-skew';await checkSources.click();
  await page.waitForFunction(()=>el('redundancyResult').textContent.includes('Messzeitabstand'));
  assert.match(await page.locator('#redundancyResult').innerText(),/2\.861 ms.*Grenze 2\.000 ms/);
  await changeSensorLanguage('en');
  assert.match(await page.locator('#redundancyResult').innerText(),/Samples too far apart.*2,861 ms.*limit 2,000 ms/);
  assert.match(await changes.first().innerText(),/Fallback source.*→ Samples too far apart/);
  assert.equal(await changes.count(),5);
  // Board 1 rounds the exported temperatures separately from their spread.
  await page.evaluate(()=>{
   const sources=['SHT4x@ch2/0x44','SCD41@ch3/0x62'],policy={sources,quorum:1,max_spread:2};
   const report={observations:sources.map((source,i)=>({source,quality:'OK',age_ms:440*i,value:i?22.51125:22.76227})),
    quorum:1,valid_sources:2,spread:0.251015,sample_skew_ms:440,max_sample_skew_ms:2000,state:'primary',
    selected_source:sources[0],value:22.76227};
   validateRedundancy(report,policy);
   delete report.selected_source;delete report.value;
   validateRedundancy({...report,state:'disagreement'},{...policy,max_spread:0});
   validateRedundancy({quorum:1,valid_sources:0,max_sample_skew_ms:2000,state:'below_quorum',
    observations:sources.map(source=>({source,quality:'MISSING'}))},policy);
  });
  for(const variant of ['bad-source','bad-value','bad-state','bad-spread','bad-quorum','bad-limit','bad-timing']){
   mode=variant;
   await page.evaluate(()=>previewRedundancy());
   assert.match(await page.locator('#redundancyResult').innerText(),/conflicts with the readings|sample ages|timing information/,variant);
   assert(await page.locator('#rememberRedundancy').isDisabled());
  }
  await changeSensorLanguage('de');
  for(const [variant,reason] of [['wrong-sources','Quellenreihenfolge'],['wrong-skew','Alter der Quellen']]){
   mode=variant;
   await checkSources.click();
   await page.waitForFunction(text=>el('redundancyResult').textContent.includes(text),reason);
   assert(await page.locator('#rememberRedundancy').isDisabled());
  }
  const previousIp=d.ip,previousConnected=d.wifi_connected;
  d.wifi_connected=true;
  for(const address of ['192.0.2.11','192.0.2.12']){
   d.ip=address;await refreshFixture();
   assert((await page.locator('#connection').textContent()).includes(address));
   assert(await page.locator('#coreChange').isHidden());
  }
  d.ip=previousIp;d.wifi_connected=previousConnected;
  const policyBoard=d.cube_id;
  d.cube_id='grova-core-alternate';await refreshFixture();
  const changedCore=page.locator('#coreChange');
  assert(await changedCore.isVisible());
  assert((await changedCore.innerText()).includes(policyBoard));
  assert((await changedCore.innerText()).includes(d.cube_id));
  assert.equal(await page.evaluate(()=>send({cmd:'set_rest_mode',enabled:false})),false);
  assert.equal(packets.length,0);
  assert.equal(await page.locator('#redundancyPrimary').inputValue(),'');
  assert.equal(await changes.count(),0);
  mode='policy-swap';d.cube_id=policyBoard;await refreshFixture();
  await page.waitForFunction(()=>el('redundancyIdentity').textContent.includes('gespeichert 00000011, aktuell 00000022'));
  await changeSensorLanguage('en');
  assert.match(await page.locator('#redundancyIdentity').innerText(),/Sensor replaced.*saved 00000011, current 00000022/);
  await changeSensorLanguage('de');
  mode='';
  assert.equal(await page.locator('#redundancyPrimary').inputValue(),'SHT4x@ch0/0x44');
  assert.equal(await page.locator('#redundancySpread').inputValue(),'2');
  assert(await page.locator('#rememberRedundancy').isDisabled());
  await page.locator('#forgetRedundancy').click();
  assert(await page.locator('#forgetRedundancy').isDisabled());
  await page.locator('#sensorRedundancy summary').click();
  await page.locator('#sensorReference summary').click();
  await page.waitForFunction(()=>!el('compareSensorReference').disabled);
  await page.locator('#sensorReferenceValue').fill('22.25');
  await page.locator('#compareSensorReference').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Offset 0,75 °C'));
  await changeSensorLanguage('en');
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/Raw value 21\.5 °C.*Reference 22\.25 °C.*offset 0\.75 °C/);
  assert.equal(await page.locator('#sensorReferenceValue').inputValue(),'22.25');
  assert(await page.locator('#rememberSensorReference').isEnabled());
  await changeSensorLanguage('de');
  await page.locator('#rememberSensorReference').click();
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/im Browser gespeichert/);
  for(const variant of ['outside-reference','low-reference','twice-reference','old-limit']){
   mode=variant;
   await page.evaluate(()=>compareSelectedSensorReference());
   assert.match(await page.locator('#sensorReferenceResult').innerText(),/außerhalb|nicht verfügbar/,variant);
   assert(await page.locator('#rememberSensorReference').isDisabled());
   await page.evaluate(()=>storeSensorReference());
   assert.equal(await page.evaluate(()=>recordedReference().raw),21.5);
  }
  mode='precise-reference';
  await page.evaluate(()=>compareSelectedSensorReference());
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/Offset 0,001 °C/);
  await changeSensorLanguage('en');
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/offset 0\.001 °C/);
  await changeSensorLanguage('de');
  await page.evaluate(()=>{referenceCandidate.pair.raw=86;storeSensorReference();});
  assert.equal(await page.evaluate(()=>recordedReference().raw),21.5);
  assert(await page.locator('#rememberSensorReference').isDisabled());
  mode='';
  const downloadReference=page.waitForEvent('download');
  await page.locator('#exportSensorReference').click();
  const referenceFile=JSON.parse(fs.readFileSync(await (await downloadReference).path(),'utf8'));
  assert.deepEqual(Object.keys(referenceFile).sort(),['cube_id','format','pair','serial_hex','signal','source','version'].sort());
  assert.equal(referenceFile.pair.raw,21.5);
  assert.equal(referenceFile.serial_hex,'00000001');
  await page.locator('#forgetSensorReference').click();
  const importFile=page.locator('#importSensorReference');
  const putFile=payload=>importFile.setInputFiles({name:'reference.json',mimeType:'application/json',
   buffer:Buffer.isBuffer(payload)?payload:Buffer.from(JSON.stringify(payload))});
  for(const [bad,message] of [[{...referenceFile,cube_id:'other'},'anderen Core'],
   [{...referenceFile,serial_hex:'12345678'},'anderen Core'],[{...referenceFile,signal:'climate.humidity_pct'},'anderen Core'],
   [{...referenceFile,pair:{...referenceFile.pair,raw:86}},'ungültige Felder'],
   [{...referenceFile,pair:{...referenceFile.pair,extra:true}},'ungültige Felder'],
   [Buffer.alloc(2049),'2048 Byte'],[Buffer.from([0xff]),'Ungültige Referenzdatei']]){
   await putFile(bad);await page.waitForFunction(s=>el('sensorReferenceResult').textContent.includes(s),message);
   assert(await page.locator('#rememberSensorReference').isDisabled());
  }
  mode='swapped-reference';await putFile(referenceFile);
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('hat gewechselt'));
  assert(await page.locator('#readCorrectedSensor').isDisabled());
  mode='';await putFile(referenceFile);
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Referenzdatei geprüft'));
  await changeSensorLanguage('en');
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/Reference file checked.*Save in the browser/);
  await changeSensorLanguage('de');
  assert(await page.locator('#readCorrectedSensor').isDisabled());
  await page.locator('#rememberSensorReference').click();
  assert(await page.locator('#readCorrectedSensor').isEnabled());
  mode='later-reference';
  await page.locator('#readCorrectedSensor').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('korrigierte Vorschau 23,75 °C'));
  mode='limit-reference';
  await page.locator('#readCorrectedSensor').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Vorschau außerhalb'));
  await page.locator('#sensorReference summary').click();
  await page.locator('#sensorReference summary').click();
  await page.waitForFunction(()=>!el('readCorrectedSensor').disabled);
  mode='stale-reference';
  await page.locator('#compareSensorReference').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Kein frischer Rohwert'));
  mode='swapped-reference';
  await page.locator('#compareSensorReference').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('hat gewechselt'));
  await page.getByRole('button',{name:'Sensorliste aktualisieren'}).click();
  await page.waitForFunction(()=>!el('compareSensorReference').disabled&&el('sensorReferenceChannel').value.includes('abcdef01'));
  assert(await page.locator('#readCorrectedSensor').isDisabled());
  mode='';
  await page.getByRole('button',{name:'Sensorliste aktualisieren'}).click();
  await page.waitForFunction(()=>!el('readCorrectedSensor').disabled);
  await page.locator('#forgetSensorReference').click();
  assert(await page.locator('#readCorrectedSensor').isDisabled());
  await page.locator('#sensorReferenceValue').fill('86');
  await page.locator('#compareSensorReference').click();
  assert.match(await page.locator('#sensorReferenceResult').innerText(),/außerhalb/);
  mode='';
  await page.locator('#sensorReferenceChannel').selectOption(JSON.stringify(['SCD41@ch3/0x62','00000000007B','climate.co2_ppm']));
  await page.locator('#sensorReferenceValue').fill('550');
  await page.locator('#compareSensorReference').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Offset 25 ppm'));
  await page.locator('#rememberSensorReference').click();
  mode='co2-next';
  await page.locator('#readCorrectedSensor').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Vorschau 605 ppm'));
  for(const [signal,reference,offset] of [['climate.temperature_c','23','-1 °C'],['climate.humidity_pct','53','3 Prozentpunkte']]){
   await page.locator('#sensorReferenceChannel').selectOption(JSON.stringify(['SCD41@ch3/0x62','00000000007B',signal]));
   assert(await page.locator('#readCorrectedSensor').isDisabled());
   await page.locator('#sensorReferenceValue').fill(reference);
   await page.locator('#compareSensorReference').click();
   await page.waitForFunction(text=>el('sensorReferenceResult').textContent.includes('Offset '+text),offset);
   if(signal==='climate.humidity_pct'){
    await changeSensorLanguage('en');
    assert.match(await page.locator('#sensorReferenceResult').innerText(),/3 percentage points/);
    await changeSensorLanguage('de');
   }
   await page.locator('#rememberSensorReference').click();
  }
  await page.locator('#sensorReferenceChannel').selectOption(JSON.stringify(['SCD41@ch3/0x62','00000000007B','climate.co2_ppm']));
  await page.locator('#readCorrectedSensor').click();
  await page.waitForFunction(()=>el('sensorReferenceResult').textContent.includes('Vorschau 605 ppm'));
  mode='';
  await page.locator('#sensorReference summary').click();
  assert.equal(packets.length,referenceWrites);
  await warnings.getByRole('button',{name:'Zur Systemdiagnose'}).press('Enter');
  assert.equal(await page.locator('#nav-settings').getAttribute('aria-current'),'page');
  assert.equal(await page.evaluate(()=>document.activeElement.id),'system');
  await refreshFixture();await idle();
  assert.equal(await page.evaluate(()=>document.activeElement.id),'system');

  const guide=page.locator('#panelGuide'),languageBefore=d.oled_language,oledBefore=d.oled_present;
  const guideWrites=packets.length;
  d.oled_present=true;d.oled_language='de';
  await refreshFixture();await idle();
  await guide.locator('summary').first().click();
  await page.waitForFunction(()=>el('panelSteps').textContent.length>0);
  assert.match(await guide.innerText(),/Menue → Optionen → Sprache/);
  await guide.locator('select').selectOption('en');
  assert.match(await guide.innerText(),/Display language · Deutsch/);
  assert.equal(await page.evaluate(()=>localStorage.getItem('grova.panelGuideLocale')),'en');
  assert.equal(await page.evaluate(()=>panelWord('missing','en')),'Unknown');
  assert.equal(await page.evaluate(()=>panelWord('constructor','de')),'Unbekannt');
  d.oled_language='en';
  await refreshFixture();await idle();
  assert.match(await guide.innerText(),/Menu → Settings → Language/);
  d.oled_language='unknown';
  await refreshFixture();await idle();
  assert.match(await guide.innerText(),/Display language unavailable/);
  d.oled_language=languageBefore;d.oled_present=oledBefore;
  assert.equal(packets.length,guideWrites);
  offline=true;
  await refreshFixture();
  await page.waitForFunction(()=>!connected);
  assert.match(await guide.innerText(),/Display language unavailable/);
  await guide.locator('summary').first().click();
  await page.locator('#nav-overview').press('Enter');
  assert.equal(await page.locator('#nav-overview').getAttribute('aria-current'),'page');
  assert.match(await operation.innerText(),/Ausgangszustand unbekannt/);
  assert.match(await warnings.innerText(),/Warnstatus unbekannt/);
  assert.equal(await page.locator('#rest').isDisabled(),true);
  offline=false;d.warning=originalWarning;
  await refreshFixture();
  await page.waitForFunction(()=>connected&&state?.warning!=='SETTINGS');
  assert.equal(await operation.getAttribute('data-paused'),'true');
  assert.equal(await warnings.isHidden(),true);
  assert.equal(packets.length,0);
  await page.setViewportSize({width:1180,height:1000});

  // Reappearance of the original ID must not unlock a mixed draft.
  assert(await changedCore.isVisible());
  assert.equal(await page.evaluate(()=>send({cmd:'set_rest_mode',enabled:false})),false);
  await Promise.all([page.waitForEvent('load'),changedCore.locator('button').click()]);
  await page.waitForFunction(()=>connected&&state?.cube_id&&el('coreChange').hidden);
  mode='changed-core';
  assert.equal(await page.evaluate(()=>send({cmd:'set_rest_mode',enabled:false})),false);
  assert.equal(mode,'changed-core-replied');
  assert(await changedCore.isVisible());
  assert.equal(await page.evaluate(()=>send({cmd:'set_rest_mode',enabled:false})),false);
  assert.equal(packets.length,0);
  mode='';
  await page.reload();await page.waitForFunction(()=>connected&&state?.cube_id);await idle();
  assert(await changedCore.isHidden());

  await page.locator('#nav-sensors').click();
  await page.locator('#sensorExpert > summary').click();
  await page.locator('#sensorReference summary').click();
  await page.waitForFunction(()=>!el('compareSensorReference').disabled);
  await page.locator('#sensorReferenceValue').fill('22.25');
  await page.locator('#compareSensorReference').click();
  await page.locator('#rememberSensorReference').click();
  const saveOffset=page.locator('#saveSensorOffset');
  assert(await saveOffset.isEnabled());
  d.rest_mode.enabled=false;
  await refreshFixture();
  assert(await saveOffset.isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  await changeSensorLanguage('en');
  let offsetPrompt='';
  page.once('dialog',dialog=>{offsetPrompt=dialog.message();return dialog.dismiss();});
  await saveOffset.click();
  assert.match(offsetPrompt,/Save display correction.*0\.75 °C/);
  await changeSensorLanguage('de');
  assert.equal(packets.length,0);
  page.once('dialog',dialog=>dialog.accept());
  await saveOffset.click();
  await page.waitForFunction(()=>el('offsetList').textContent.includes('korrigiert'));
  assert.match(await page.locator('#offsetList').innerText(),/Rohwert 21,5 °C.*korrigiert 22,25 °C/);
  const expectedOffset={cmd:'set_sensor_offset',expected_revision:0,boot_session_id:d.boot_session_id,
   confirm:true,source:'SHT4x@ch2/0x44',serial_hex:'00000001',signal:'climate.temperature_c',offset_milli:750};
  assert.deepEqual(packets,[expectedOffset]);
  await changeSensorLanguage('en');
  assert.match(await page.locator('#offsetList').innerText(),/Raw value 21\.5 °C.*corrected 22\.25 °C/);
  d.rest_mode.enabled=false;
  await refreshFixture();
  await changeSensorLanguage('de');
  assert(await page.locator('#offsetList button').isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  for(const variant of ['wrong-corrected','duplicate-offset']){
   mode=variant;
   await page.evaluate(()=>loadSensorReferences());
   assert.match(await page.locator('#sensorReferenceResult').innerText(),/Anzeigekorrekturen nicht verfügbar/);
   assert(await saveOffset.isDisabled());
   assert.equal(await page.locator('#offsetList button').count(),0);
  }
  mode='';
  await page.evaluate(()=>loadSensorReferences());
  assert.deepEqual(packets,[expectedOffset]);
  mode='swapped-reference';
  await page.locator('#reloadOffsets').click();
  await page.waitForFunction(()=>el('offsetList').textContent.includes('Kein passender Messwert'));
  assert(await saveOffset.isDisabled());
  page.once('dialog',dialog=>dialog.accept());
  await page.locator('#offsetList button').click();
  await page.waitForFunction(()=>referenceSnapshot?.display_offsets?.revision===2);
  assert.deepEqual(packets.at(-1),{...expectedOffset,offset_milli:0,expected_revision:1});
  assert.equal(await page.locator('#offsetList li').count(),0);
  mode='binding-error';
  await page.evaluate(()=>loadSensorReferences());
  const bindingButton=page.locator('#sensorReplacements button');
  assert.match(await page.locator('#sensorReplacements').innerText(),/Speicher prüfen/);
  assert.equal(await bindingButton.count(),0);
  mode='replacement';
  await page.evaluate(()=>loadSensorReferences());
  assert.match(await page.locator('#sensorReplacements').innerText(),/ABCD1234 → 00000001/);
  assert.equal(await page.locator('#sensorReferenceChannel option').filter({hasText:'SHT4x@ch2'}).count(),0);
  d.rest_mode.enabled=false;
  await refreshFixture();
  assert(await bindingButton.isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  await changeSensorLanguage('en');
  const packetCount=packets.length;
  // Another tab can edit a rule while this review is open.
  const previousFan=d.fan_ports[0];
  d.fan_ports[0]={...previousFan,enabled:true,name:'Zuluft',mode:'automatic',
   automation:{rules:[{source:'SHT4x@ch2/0x44',signal:'climate.temperature_c',target:25,direction:'lower'}]}};
  await refreshFixture();
  assert.match(await page.locator('#sensorReplacements').innerText(),/Zuluft/);
  let reviewText;
  page.once('dialog',dialog=>{reviewText=dialog.message();return dialog.dismiss();});
  await bindingButton.click();
  assert.match(reviewText,/Zuluft/);
  d.fan_ports[0]=previousFan;
  await refreshFixture();
  assert.doesNotMatch(await page.locator('#sensorReplacements').innerText(),/Zuluft/);
  assert.equal(packets.length,packetCount);
  await changeSensorLanguage('de');
  page.once('dialog',dialog=>dialog.accept());
  await bindingButton.click();
  await page.waitForFunction(()=>!el('sensorReplacements').childElementCount&&!busy);
  assert.deepEqual(packets.at(-1),{cmd:'confirm_sensor_replacement',boot_session_id:d.boot_session_id,confirm:true,
   source:'SHT4x@ch2/0x44',serial_hex:'00000001',previous_serial_hex:'ABCD1234',replacements_since_boot:2});
  mode='';
  await page.locator('#sensorReference summary').click();
  await page.locator('#nav-overview').click();

  const clock=d.time_synced;
  d.time_synced=true;d.rest_mode.enabled=false;d.schedule_run_enabled=true;
  d.next_action={name:'Grow Light',minute:1080,tomorrow:false,percent:100,pulse:false,variable:false};
  await refreshFixture();await idle();
  assert.equal(await page.locator('#nextAction').innerText(),'Heute 18:00 · Grow Light · Ein');
  d.next_action.days_ahead=2;
  await refreshFixture();await idle();
  assert.equal(await page.locator('#nextAction').innerText(),'Übermorgen 18:00 · Grow Light · Ein');
  d.time_synced=clock;d.rest_mode.enabled=true;d.schedule_run_enabled=false;delete d.next_action;
  await refreshFixture();await idle();
  await page.locator('#nav-manage').click();await page.locator('#bulkEquipment').click();await page.locator('#connectorSelect').selectOption('all');
  assert.equal(await page.locator('#equipmentEditor .port').count(),7);assert.equal(await page.locator('select[id$="_voltage"]').count(),0);
  for(const cb of await page.locator('#portEditorFields input[type="checkbox"]').all())assert.equal(await cb.isChecked(),false);
  await page.locator('#port_OUT5_1_active').check();await page.locator('#port_OUT5_1_profile').selectOption('pump');await page.locator('#port_OUT5_1_name').fill('Pumpe A');await page.locator('#port_OUT5_1_runtime').fill('1.5');
  assert((await page.locator('#port_OUT5_1_protection').innerText()).includes('Trockenlauferkennung'));
  const setEditorLanguage=lang=>page.evaluate(value=>setUiLanguage(value),lang);
  const beforeEditor=packets.length;
  await setEditorLanguage('en');
  assert.match(await page.locator('#port_OUT5_1_protection').innerText(),/Timed cutoff.*dry run detection.*Physical qualification pending/);
  assert.equal(await page.locator('#port_OUT5_1_profile option:checked').textContent(),'Pump');
  assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Pumpe A');
  assert.equal(await page.locator('#port_OUT5_1_runtime').inputValue(),'1.5');
  assert.equal(await page.locator('#bulkEquipment').innerText(),'Close port editor');
  assert.equal(await page.locator('#saveEquipment').innerText(),'Save in Pause');
  await setEditorLanguage('de');
  assert.equal(packets.length,beforeEditor);
  await refreshFixture();assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Pumpe A');
  const savedRevision=d.equipment_revision+1;
  await page.locator('#saveEquipment').click();
  // A poll started before the acknowledgement cannot confirm the save.
  // Wait for the new revision to be read back, even if the network is idle.
  await page.waitForFunction(revision=>!busy&&!equipmentSaving&&!pendingEquipment&&
   state?.equipment_revision===revision,savedRevision,{timeout:10000});
  assert.deepEqual(packets.slice(beforeEditor).map(p=>p.cmd),['configure_equipment']);
  assert.equal(d.equipment[0].voltage,5);
  assert.equal(d.equipment[0].max_runtime_ms,1500);
  assert.equal(await page.locator('#saveEquipment').isDisabled(),false);
  // Another client changes the saved configuration while this browser has a draft.
  await page.locator('#port_OUT5_1_name').fill('Mein Entwurf');d.equipment_revision++;d.equipment[0].name='Extern';await refreshFixture();
  assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Mein Entwurf');assert.equal(await page.locator('#saveEquipment').isDisabled(),true);
  await page.locator('#discardEquipment').click();assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Extern');
  const editorBoot=d.boot_session_id,beforeBootChange=packets.length;
  await page.locator('#port_OUT5_1_name').fill('Draft');
  d.boot_session_id='1234567890abcdef';
  await refreshFixture();
  assert(await page.locator('#saveEquipment').isDisabled());
  await setEditorLanguage('en');
  assert.match(await page.locator('#assignmentHelp').innerText(),/controller session changed/);
  d.boot_session_id=editorBoot;
  await refreshFixture();
  await setEditorLanguage('de');
  assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Draft');
  assert(await page.locator('#saveEquipment').isDisabled());
  await page.evaluate(()=>saveEquipment());
  assert.equal(packets.length,beforeBootChange);
  await page.locator('#discardEquipment').click();
  assert(await page.locator('#saveEquipment').isEnabled());
  for(const fault of ['boot-after-pause','unsaved-pause']){
   const start=packets.length;
   d.rest_mode.enabled=false;
   await refreshFixture();
   await page.locator('#port_OUT5_1_name').fill('Edited');
   mode=fault;
   await page.locator('#saveEquipment').click();await idle();
   mode='';
   assert.deepEqual(packets.slice(start).map(p=>p.cmd),['set_rest_mode']);
   assert.equal(d.equipment[0].name,'Extern');
   if(fault==='boot-after-pause')assert(await page.locator('#saveEquipment').isDisabled());
   else assert.match(await page.locator('#message').innerText(),/Pause nicht bestätigt/);
   d.boot_session_id=editorBoot;d.pause_save_failed=false;
   await refreshFixture();
   await page.locator('#discardEquipment').click();
  }
  // Control the next poll: it can reconcile a lost ACK before Playwright
  // observes the disabled save button. Drain any request already in flight.
  const pollDelay=await page.evaluate(()=>{
   const {timer,delay}=window.testStatusPoll;
   clearInterval(timer);
   return delay;
  });
  await idle();
  // Applied POST whose acknowledgement was lost: reconcile by status, never repeat the POST.
  await page.locator('#port_OUT5_1_name').fill('Antwort verloren');mode='drop-ack';let before=packets.length;
  await page.locator('#saveEquipment').click();
  await page.waitForFunction(()=>!busy&&!equipmentSaving&&pendingEquipment?.uncertain);
  await setEditorLanguage('en');
  assert.match(await page.locator('#message').innerText(),/Execution unknown.*No automatic retry/);
  await setEditorLanguage('de');
  assert.match(await page.locator('#message').innerText(),/Keine automatische Wiederholung/);
  assert.equal(packets.length,before+1);
  assert.equal(await page.locator('#saveEquipment').isDisabled(),true);
  mode='';
  await page.evaluate(()=>window.testTimers[3000]());
  await idle();
  assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Antwort verloren');
  assert.equal(await page.evaluate(()=>pendingEquipment),null);
  assert.equal(await page.locator('#saveEquipment').isDisabled(),false);
  assert.equal(packets.length,before+1);
  assert.match(await page.locator('#message').innerText(),/Belegung vom Core bestätigt/);
  // A second browser can win the same revision after a lost request.
  const other=await browser.newPage();
  await other.route('http://grova.test/**',serve);
  await other.goto('http://grova.test/');
  await other.waitForFunction(()=>connected&&!statusBusy);
  await other.click('#nav-manage');await other.click('#bulkEquipment');
  await other.selectOption('#connectorSelect','all');
  await other.fill('#port_OUT5_1_name','Andere Belegung');
  await page.fill('#port_OUT5_1_name','Meine Pumpe');
  mode='lost-request';
  await page.click('#saveEquipment');
  await page.waitForFunction(()=>!busy&&!equipmentSaving&&pendingEquipment?.uncertain);
  mode='';
  await other.click('#saveEquipment');
  await other.waitForFunction(()=>!busy&&!pendingEquipment&&!equipmentSaving);
  await other.close();
  assert.equal(d.equipment[0].name,'Andere Belegung');
  await refreshFixture();
  assert.equal(packets.length,before+3);
  assert.equal(await page.inputValue('#port_OUT5_1_name'),'Meine Pumpe');
  assert(await page.evaluate(()=>equipmentDirty&&!pendingEquipment));
  assert.match(await page.locator('#message').innerText(),/Keine neue Belegung bestätigt/);
  assert(await page.locator('#saveEquipment').isDisabled());
  await page.click('#discardEquipment');
  assert.equal(await page.inputValue('#port_OUT5_1_name'),'Andere Belegung');
  // Failed durable save retains both the old overview and the unsaved draft.
  await page.locator('#port_OUT5_1_name').fill('Nicht gespeichert');mode='reject-write';await page.locator('#saveEquipment').click();await idle();
  const rejectedCount=packets.length;
  await setEditorLanguage('en');
  assert.match(await page.locator('#message').innerText(),/Command rejected/);
  await page.getByText('Controller response',{exact:true}).click();
  assert.match(await page.locator('#message').innerText(),/Speichern fehlgeschlagen/);
  await setEditorLanguage('de');
  assert.match(await page.locator('#message').innerText(),/Befehl abgelehnt.*Controllerantwort.*Speichern fehlgeschlagen/s);
  assert.equal(packets.length,rejectedCount);
  assert.equal(d.equipment[0].name,'Andere Belegung');assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Nicht gespeichert');mode='';await page.locator('#discardEquipment').click();
  // ACK succeeded, but subsequent status refresh failed. Do not rebuild from stale state.
  await page.locator('#port_OUT5_1_name').fill('Status fehlt');mode='ack-offline';await page.locator('#saveEquipment').click();await idle();assert.equal(await page.locator('#port_OUT5_1_name').inputValue(),'Status fehlt');assert.equal(await page.locator('#discardEquipment').isDisabled(),true);
  offline=false;mode='';await refreshFixture();assert.equal(await page.evaluate(()=>pendingEquipment),null);assert.equal(await page.locator('#discardEquipment').isDisabled(),false);
  // A bounded read timeout must release the poll lock and disable activation.
  mode='hang-status';const started=Date.now();
  const timedOut=await page.evaluate(async()=>({refreshed:await refresh(),busy:statusBusy,connected}));
  assert(Date.now()-started<6500,'Status timeout completed within its expected bound');
  assert.deepEqual(timedOut,{refreshed:false,busy:false,connected:false});
  assert.equal(await page.locator('#rest').isDisabled(),true);
  mode='';
  const recovered=await page.evaluate(async()=>{await refresh();return {busy:statusBusy,connected};});
  assert.deepEqual(recovered,{busy:false,connected:true});
  // Foreground recovery waits for a request started after the tab returns.
  d.boot_session_id='0000000000000001';
  await refreshFixture();
  const session=await page.evaluate(()=>historySession), beforeVisibility=packets.length;
  mode='hold-status';
  const oldStatus=new Promise(resolve=>{notifyHeldStatus=resolve;});
  await page.evaluate(()=>{pollStatus();});
  await oldStatus;
  const requestsBeforeHide=statusRequests;
  await page.evaluate(()=>{
   Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});
   document.dispatchEvent(new Event('visibilitychange'));
  });
  await page.evaluate(()=>window.testTimers[3000]());
  d.boot_session_id='0000000000000002';
  d.uptime_s=(d.uptime_s||0)+5;
  await page.evaluate(()=>{
   delete document.hidden;
   document.dispatchEvent(new Event('visibilitychange'));
  });
  assert.equal(await page.locator('#rest').isDisabled(),true);
  assert.equal(statusRequests,requestsBeforeHide);
  const freshStatus=new Promise(resolve=>{notifyHeldStatus=resolve;});
  releaseStatus();
  await freshStatus;
  assert.equal(await page.locator('#rest').isDisabled(),true);
  assert.equal(await page.evaluate(()=>state.boot_session_id),'0000000000000001');
  mode='';
  releaseStatus();
  await page.waitForFunction(()=>state?.boot_session_id==='0000000000000002'&&connected&&!statusBusy);
  assert.equal(statusRequests,requestsBeforeHide+1);
  assert.equal(await page.evaluate(()=>historySession),session+1);
  assert.equal(await page.locator('#rest').isDisabled(),false);
  assert.equal(packets.length,beforeVisibility);
  // The hidden timer stays idle even without a request in progress.
  await page.evaluate(()=>showView('overview'));
  await page.evaluate(()=>{el('trendRange').value='daily';changeTrendRange();});
  await page.waitForFunction(()=>!historyBusy&&!trendAggregateBusy&&chartStatus==='missingTier');
  const requestsBeforeHiddenTick=[statusRequests,historyRequests];
  await page.evaluate(async()=>{
   Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});
   try {
    for(const delay of [3000,30000])window.testTimers[delay]();
    await new Promise(resolve=>setTimeout(resolve,100));
   } finally {
    delete document.hidden;
   }

  });
  assert.deepEqual([statusRequests,historyRequests],requestsBeforeHiddenTick);
  // A status reply started in the foreground must not start history reads after hiding.
  assert.equal(await page.locator('#trendRange').inputValue(),'daily');
  d.boot_session_id='0000000000000003';
  mode='hold-status';
  const statusBeforeHiding=new Promise(resolve=>{notifyHeldStatus=resolve;});
  await page.evaluate(()=>pollStatus());
  await statusBeforeHiding;
  const historyBeforeHiding=historyRequests;
  await page.evaluate(()=>{
   Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});
   document.dispatchEvent(new Event('visibilitychange'));
  });
  mode='';
  releaseStatus();
  await page.waitForFunction(()=>!statusBusy&&state.boot_session_id==='0000000000000003');
  assert.equal(historyRequests,historyBeforeHiding);
  const visibleHistory=page.waitForRequest(req=>req.url().endsWith('/api/v1/history'));
  const visibleDailyHistory=page.waitForRequest(req=>req.url().endsWith('/api/v1/history/daily'));
  await page.evaluate(()=>{
   delete document.hidden;
   document.dispatchEvent(new Event('visibilitychange'));
  });
  await Promise.all([visibleHistory,visibleDailyHistory]);
  await page.waitForFunction(()=>!historyBusy&&!trendAggregateBusy&&chartStatus==='missingTier');
  await page.evaluate(()=>{el('trendRange').value='60';changeTrendRange();});
  await page.evaluate(delay=>setInterval(pollStatus,delay),pollDelay);
  // Map navigation is read-only; unsupported interfaces remain placeholders.
  before=packets.length;await page.click('#nav-manage');await page.click('#portMap > summary');await page.locator('#controllerMap [data-connector="adc1"]').click();assert.match(await page.locator('#mapInfo').innerText(),/noch nicht in der Firmware verfügbar/);await page.locator('#controllerMap [data-connector="sensors"]').click();assert.equal(await page.locator('#sensorCard').isVisible(),true);assert.equal(packets.length,before);
  await page.locator('#nav-manage').click();
  const mapSensorButton=page.locator('#mapPorts button[data-connector="sensors"]');
  await mapSensorButton.focus();
  const originalDevices=d.devices;
  d.devices=[{source:'SHT4x@root0/0x44',type:'SHT4x',channel:-1,address:68,valid:true}];
  await refreshFixture();
  assert.match(await mapSensorButton.textContent(),/SHT4x/);
  assert.equal(await mapSensorButton.evaluate(button=>button===document.activeElement),true);
  await page.keyboard.press('Enter');
  assert.equal(await page.evaluate(()=>document.activeElement.id),'view-sensors');
  d.devices=originalDevices;
  await page.locator('#nav-manage').click();
  const managedDevice=page.locator('#deviceLinks button[data-connector="OUT5_1"]');
  await managedDevice.focus();
  const originalEquipment=d.equipment,originalName=d.equipment[0].name;
  d.equipment[0].name='Extern umbenannt';
  await refreshFixture();
  assert.match(await managedDevice.textContent(),/Extern umbenannt/);
  assert.equal(await managedDevice.evaluate(button=>button===document.activeElement),true);
  d.equipment=[];
  await refreshFixture();
  assert.equal(await managedDevice.count(),0);
  assert.equal(await page.evaluate(()=>document.activeElement.id),'bulkEquipment');
  d.equipment=originalEquipment;
  d.equipment[0].name=originalName;
  await refreshFixture();
  assert.equal(await page.evaluate(()=>document.activeElement.id),'bulkEquipment');
  assert.equal(packets.length,before);
  await page.locator('#nav-manage').click();await page.locator('#connectorSelect').selectOption('all');await page.locator('#port_OUT5_1_active').uncheck();await page.locator('#saveEquipment').click();await idle();assert.equal(d.equipment.length,0);
  await page.locator('#nav-overview').click();assert.equal(await page.locator('#emptyEquipment').isVisible(),true);
  await page.reload();await page.waitForSelector('#port_OUT5_1_active',{state:'attached'});assert.equal(await page.locator('#equipment article').count(),0);
  d.devices=[{source:'SHT4x@root0/0x44',type:'SHT4x',channel:-1,address:68,valid:true}];
  d.uptime_s=600;
  d.signals=[
   {id:'climate.temperature_c',unit:'C',valid:true,value:23.4,age_ms:1200,source:'SHT4x@root0/0x44'},
   {id:'climate.humidity_pct',unit:'%',valid:true,value:48.5,age_ms:1200,source:'SHT4x@root0/0x44'},
   {id:'climate.co2_ppm',unit:'ppm',valid:true,value:1234,age_ms:4500}
  ];
  await refreshFixture();
  const metrics=page.locator('#signals > article');
  await metrics.nth(2).waitFor({state:'attached'});
  for(const [width,columns] of [[320,2],[390,2],[768,2],[1180,3]]){
   await page.setViewportSize({width,height:844});
   await page.evaluate(()=>showView('overview'));
   const boxes=await metrics.evaluateAll(cards=>cards.map(card=>({top:card.offsetTop,left:card.offsetLeft})));
   assert.equal(boxes.filter(box=>box.top===boxes[0].top).length,columns);
   assert(!(await metrics.nth(0).innerText()).includes('Vor 1,2 s'));
   assert(!(await metrics.nth(0).innerText()).includes('SHT4x · Systembus'));
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  }
  await page.click('#nav-history');
  await page.locator('#trendSeries').selectOption('SHT4x@ch3/0x44|climate.temperature_c');
  await page.click('#nav-overview');
  const temperatureLink=metrics.nth(0).getByRole('link',{name:'Verlauf: Temperatur'});
  assert((await metrics.nth(0).innerText()).includes('Ca. 5 min · +1'));
  assert((await metrics.nth(1).innerText()).includes('Ca. 5 min · -2 Prozentpunkte'));
  const temperatureCurve=metrics.nth(0).locator('[data-trend] canvas');
  assert(await temperatureCurve.isVisible());
  assert(await temperatureCurve.evaluate(canvas=>
   canvas.getContext('2d').getImageData(0,0,canvas.width,canvas.height).data.some((v,i)=>i%4===3&&v>0)));
  await page.waitForFunction(()=>!historyBusy);
  historyGap=true;
  await page.evaluate(()=>refreshHistory());
  assert(!(await metrics.nth(0).locator('[data-trend]').isVisible()));
  assert((await metrics.nth(0).innerText()).includes('23,4'));
  historyGap=false;
  await page.evaluate(()=>refreshHistory());
  assert(await metrics.nth(0).locator('[data-trend]').isVisible());
  await temperatureLink.focus();
  await refreshFixture();
  // A poll can replace the cards between locator resolution and evaluation.
  // Check the focused element and its exact series in the same browser turn.
  const focusedSeries=selector=>page.evaluate(selector=>{
   const active=document.activeElement;
   return active?.matches(selector)?active.dataset.series:null;
  },selector);
  assert.equal(await focusedSeries('#signals > article:first-child a'),'SHT4x@root0/0x44|climate.temperature_c');
  await temperatureLink.press('Enter');
  assert.equal(await page.locator('#trendSeries').inputValue(),'SHT4x@root0/0x44|climate.temperature_c');
  assert(await page.locator('#trendSeries').evaluate(select=>document.activeElement===select));
  assert.equal(await metrics.nth(2).getByRole('link').count(),0);
  await page.evaluate(()=>localStorage.setItem(historyTargetsStorageKey(state.cube_id),'{broken json'));
  await page.reload();
  await temperatureLink.click();
  assert.equal(await page.locator('#trendTargetLower').inputValue(),'');
  d.devices.push({source:'SHT4x@ch3/0x44',type:'SHT4x',channel:3,address:68,valid:true,
   signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:25,age_ms:200}]});
  await page.evaluate(()=>showView('sensors'));
  await refreshFixture();
  await page.setViewportSize({width:390,height:844});
  const sensorMeasurement=page.locator('#sensorList article').filter({hasText:'I²C-Port 3'}).locator('.sensor-reading');
  assert.match(await sensorMeasurement.innerText(),/25 °C/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  const sensorHistoryLink=sensorMeasurement.getByRole('link',{name:'Verlauf: Temperatur'});
  await sensorHistoryLink.focus();
  await refreshFixture();
  assert.equal(await focusedSeries('#sensorList .sensor-reading a'),'SHT4x@ch3/0x44|climate.temperature_c');
  await sensorHistoryLink.press('Enter');
  assert.equal(await page.locator('#trendSeries').inputValue(),'SHT4x@ch3/0x44|climate.temperature_c');
  await page.click('#nav-overview');
  await temperatureLink.click();
  const commandsBeforeAnalysis=packets.length;
  await page.locator('#historyTools > summary').click();
  await page.locator('#trendAnalysis > summary').click();
  await page.locator('#trendTargetLower').fill('20');
  await page.locator('#trendTargetUpper').fill('24');
  await page.getByRole('button',{name:'Zielbereich auswerten'}).click();
  assert((await metrics.nth(0).innerText()).includes('Im Bereich · Analysebereich 20–24 °C'));
  assert(!(await metrics.nth(1).locator('[data-target]').isVisible()));
  await page.locator('#trendSeries').selectOption('SHT4x@ch3/0x44|climate.temperature_c');
  assert((await metrics.nth(0).innerText()).includes('Im Bereich · Analysebereich'));
  assert.equal(await page.locator('#trendTargetLower').inputValue(),'');
  await page.locator('#trendSeries').selectOption('SHT4x@root0/0x44|climate.temperature_c');
  assert.equal(await page.locator('#trendTargetLower').inputValue(),'20');
  for(const [value,position] of [[19.9,'Unterhalb'],[20,'Im Bereich'],[24,'Im Bereich'],[24.1,'Oberhalb']]){
   d.signals[0].value=value;
   await refreshFixture();
   assert((await metrics.nth(0).locator('[data-target]').innerText()).startsWith(position+' ·'));
  }
  await page.reload();
  await temperatureLink.waitFor({timeout:10000});
  assert((await metrics.nth(0).locator('[data-target]').innerText()).startsWith('Oberhalb ·'));
  await page.click('#nav-overview');
  await temperatureLink.click();
  assert.equal(await page.locator('#trendTargetLower').inputValue(),'20');
  const originalController=d.cube_id;
  d.cube_id='grova-test-replacement';
  await refreshFixture();
  assert(!(await metrics.nth(0).locator('[data-target]').isVisible()));
  d.cube_id=originalController;
  await refreshFixture();
  assert((await metrics.nth(0).locator('[data-target]').innerText()).startsWith('Oberhalb ·'));
  await page.click('#nav-overview');
  await temperatureLink.click();
  await page.locator('#historyTools > summary').click();
  await page.locator('#trendAnalysis > summary').click();
  const clearTarget=page.getByRole('button',{name:'Analysebereich entfernen'});
  await clearTarget.click();
  assert(!(await metrics.nth(0).locator('[data-target]').isVisible()));
  assert.equal(await page.locator('#trendTargetLower').inputValue(),'');
  assert(await clearTarget.isDisabled());
  assert.equal(packets.length,commandsBeforeAnalysis);
  await page.click('#nav-overview');
  d.signals[1]={...d.signals[1],value:null,valid:false,age_ms:null};
  await refreshFixture();
  assert.equal(await metrics.count(),3);
  assert((await metrics.nth(1).innerText()).includes('Kein aktueller Messwert'));
  assert(!(await metrics.nth(1).innerText()).includes('48,5'));
  assert.equal(await metrics.nth(1).locator('[data-trend]').count(),0);
  d.signals[1]={...d.signals[1],value:49.1,valid:true,age_ms:300};
  await refreshFixture();
  assert((await metrics.nth(1).innerText()).includes('49,1 %'));
  await page.evaluate(()=>showOffline());
  assert(await page.locator('#signalConnectionNotice').isVisible());
  assert(!(await metrics.nth(0).locator('[data-trend]').isVisible()));
  assert((await metrics.nth(1).innerText()).includes('49,1 %'));
  await refreshFixture();
  assert(!(await page.locator('#signalConnectionNotice').isVisible()));
  await page.setViewportSize({width:390,height:844});for(const tab of ['overview','manage','settings']){await page.evaluate(t=>showView(t),tab);assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);}
  await page.evaluate(()=>showView('overview'));
  await page.waitForFunction(()=>!historyBusy);
  historyPoints=0;
  d.uptime_s=1;
  await refreshFixture();
  await page.waitForFunction(()=>!historyBusy);
  const restartTrend=metrics.nth(0).locator('[data-trend]');
  assert.match(await restartTrend.innerText(),/Mini-Verlauf sammelt Messpunkte · 0 \/ 11/);
  assert(!(await temperatureCurve.isVisible()));
  historyPoints=4;
  await page.evaluate(()=>refreshHistory());
  assert.match(await restartTrend.innerText(),/4 \/ 11/);
  assert(!(await temperatureCurve.isVisible()));
  historyPoints=11;
  await page.evaluate(()=>refreshHistory());
  assert(await temperatureCurve.isVisible());
  await page.locator('#editLayout').click();
  const temperatureChoice=page.locator('#dashboardCardChoices').getByRole('checkbox',{name:'Temperatur',exact:true});
  await temperatureChoice.uncheck();
  assert.equal(await metrics.getByRole('heading',{includeHidden:true,name:'Temperatur',exact:true}).count(),0);
  await page.reload();
  await metrics.first().waitFor();
  assert.equal(await metrics.getByRole('heading',{includeHidden:true,name:'Temperatur',exact:true}).count(),0);
  await page.locator('#editLayout').click();
  assert(!(await temperatureChoice.isChecked()));
  await temperatureChoice.focus();
  await temperatureChoice.press('Space');
  assert(await temperatureChoice.evaluate(input=>input===document.activeElement));
  assert.equal(await metrics.getByRole('heading',{includeHidden:true,name:'Temperatur',exact:true}).count(),1);
  const choices=page.locator('#dashboardCardChoices input[type=checkbox]:not([data-width])');
  for(const choice of await choices.all())await choice.uncheck();
  assert.equal(await metrics.count(),0);
  assert.match(await page.locator('#signals').innerText(),/Keine Messwertkarte sichtbar/);
  assert(await page.locator('#dashboardSettings').isVisible());
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await temperatureChoice.check();
  assert.equal(await metrics.count(),1);
  await page.locator('#dashboardCardChoices').getByRole('checkbox',{name:'Luftfeuchtigkeit',exact:true}).check();
  await page.getByRole('button',{name:'Nach oben: Luftfeuchtigkeit'}).click();
  assert.match(await metrics.first().innerText(),/Luftfeuchtigkeit/);
  await page.getByRole('checkbox',{name:'Breit: Luftfeuchtigkeit'}).check();
  await page.reload();
  await metrics.first().waitFor();
  assert.match(await metrics.first().innerText(),/Luftfeuchtigkeit/);
  const firstCard=await metrics.first().boundingBox(),grid=await page.locator('#signals').boundingBox();
  assert(Math.abs(firstCard.width-grid.width)<1);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.locator('#editLayout').click();
  const resetCards=page.getByRole('button',{name:'Standardansicht wiederherstellen'});
  await resetCards.click();
  assert.equal(await metrics.count(),3);
  assert.match(await metrics.first().innerText(),/Temperatur/);
  assert.equal(await page.locator('#signals .card-wide').count(),0);
  assert(await resetCards.isDisabled());
  await page.reload();
  await metrics.nth(2).waitFor();
  assert.match(await metrics.first().innerText(),/Temperatur/);
  assert.equal(await page.locator('#signals .card-wide').count(),0);
  await page.locator('#editLayout').click();
  const sourceSelect=page.locator('#dashboardCardChoices select[data-signal="climate.temperature_c"]');
  assert.match(await sourceSelect.locator('option[value="SHT4x@ch3/0x44"]').innerText(),/I²C-Port 3 · 0x44/);
  await sourceSelect.selectOption('SHT4x@ch3/0x44');
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  const pinnedCard=metrics.filter({has:page.getByRole('heading',{includeHidden:true,name:'Temperatur',exact:true})});
  assert.match(await pinnedCard.innerText(),/25 °C/);
  await page.reload();
  await pinnedCard.waitFor();
  assert.match(await pinnedCard.innerText(),/25 °C/);
  const disconnected=d.devices.pop();
  await refreshFixture();
  assert.match(await pinnedCard.innerText(),/Kein aktueller Messwert/);
  d.devices.push(disconnected);
  await refreshFixture();
  assert.match(await pinnedCard.innerText(),/25 °C/);
  await pinnedCard.getByRole('link',{name:'Verlauf: Temperatur'}).click();
  assert.equal(await page.locator('#trendSeries').inputValue(),'SHT4x@ch3/0x44|climate.temperature_c');
  await page.click('#nav-overview');
  await page.locator('#editLayout').click();
  await sourceSelect.selectOption('');
  assert.match(await pinnedCard.innerText(),/24,1 °C/);
  await sourceSelect.selectOption('SHT4x@ch3/0x44');
  await resetCards.click();
  assert.equal(await sourceSelect.inputValue(),'');
  assert.match(await pinnedCard.innerText(),/24,1 °C/);
  const layoutStatus=page.locator('#dashboardLayoutStatus');
  const saveShared=page.locator('#saveSharedDashboard'),loadShared=page.locator('#loadSharedDashboard');
  const beforeLayout=packets.length;
  await loadShared.click();
  await page.waitForFunction(()=>el('dashboardLayoutStatus').textContent.includes('noch kein Layout'));
  assert.equal(packets.length,beforeLayout);
  await sourceSelect.selectOption('SHT4x@ch3/0x44');
  conflictLayout=true;
  await saveShared.click();
  await page.waitForFunction(()=>el('dashboardLayoutStatus').textContent.includes('Layout wurde geändert.'));
  assert.equal(sharedLayout.revision,0);
  conflictLayout=false;
  await saveShared.click();
  await page.waitForFunction(()=>el('dashboardLayoutStatus').textContent.includes('Core gespeichert.'));
  assert.equal(sharedLayout.revision,1);
  assert.deepEqual(sharedLayout.layout.sources,[['climate.temperature_c','SHT4x@ch3/0x44']]);
  await resetCards.click();
  assert.equal(await sourceSelect.inputValue(),'');
  // A second tab can save while the layout revision request is in flight.
  const storeLayout=layout=>page.evaluate(value=>{
   localStorage.setItem(dashboardCardsStorageKey(state.cube_id),JSON.stringify(value));
  },layout);
  const empty=await page.evaluate(()=>dashboardCardLayout());
  const concurrent={...empty,wide:['climate.temperature_c']};
  for(const [button,layout] of [[loadShared,concurrent],[saveShared,empty]]){
   await page.route('**/api/v1/dashboard/layout',async route=>{
    await storeLayout(layout);
    await route.fulfill({json:sharedLayout});
   },{times:1});
   await button.click();
   await page.waitForFunction(()=>!dashboardLayoutBusy&&el('dashboardLayoutStatus').textContent.includes('anderen Tab'));
   assert.deepEqual(await page.evaluate(()=>dashboardCardLayout()),layout);
   assert.deepEqual(await page.evaluate(()=>JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id)))),layout);
   assert.equal(packets.length,beforeLayout+2);
  }
  // The editor stays usable during a Core lookup. A full local store must not
  // let the response discard a session-only edit or send the old layout.
  for(const [button,expected] of [[loadShared,concurrent],[saveShared,empty]]){
   await page.route('**/api/v1/dashboard/layout',async route=>{
    await page.evaluate(()=>{
     const write=Storage.prototype.setItem;
     try{
      Storage.prototype.setItem=()=>{throw Error('quota');};
      el('dashboardCardChoices').querySelector('[data-width][value="climate.temperature_c"]').click();
     }finally{Storage.prototype.setItem=write;}
    });
    await route.fulfill({json:sharedLayout});
   },{times:1});
   await button.click();
   await page.waitForFunction(()=>!dashboardLayoutBusy);
   assert.match(await layoutStatus.innerText(),/aktuelle Anordnung bleibt erhalten/);
   assert.deepEqual(await page.evaluate(()=>dashboardCardLayout()),expected);
   assert.deepEqual(await page.evaluate(()=>JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id)))),empty);
   assert.equal(packets.length,beforeLayout+2);
  }
  await loadShared.click();
  await page.waitForFunction(()=>el('dashboardLayoutStatus').textContent.includes('Core übernommen.'));
  assert.equal(await sourceSelect.inputValue(),'SHT4x@ch3/0x44');
  assert.match(await layoutStatus.innerText(),/Layout vom Core übernommen/);
  assert.equal(packets.length,beforeLayout+2);
  await page.locator('#dashboardSettings').getByText('Fertig',{exact:true}).click();await page.click('#nav-settings');
  await page.getByText('Layout-Sicherung',{exact:true}).click();
  const [layoutDownload]=await Promise.all([page.waitForEvent('download'),
   page.getByRole('button',{name:'Layout herunterladen'}).click()]);
  const exportedLayout=fs.readFileSync(await layoutDownload.path());
  assert.deepEqual(JSON.parse(exportedLayout),{format:'grova-dashboard-layout',version:1,layout:sharedLayout.layout});
  await page.click('#nav-overview');await page.click('#editLayout');await resetCards.click();
  await page.locator('#dashboardSettings').getByText('Fertig',{exact:true}).click();await page.click('#nav-settings');
  const layoutFile=page.locator('#dashboardLayoutFile'),restoreLayout=page.locator('#applyDashboardBackup');
  for(const invalid of [
   Buffer.from(JSON.stringify({format:'grova-core-equipment',version:1,layout:sharedLayout.layout})),
   Buffer.alloc(12289),
  ]){
   await layoutFile.setInputFiles({name:'invalid.json',mimeType:'application/json',buffer:invalid});
   await page.waitForFunction(()=>el('dashboardBackupStatus').textContent.includes('nicht geladen.'));
   assert(await restoreLayout.isDisabled());
  }
  await layoutFile.setInputFiles({name:'layout.json',mimeType:'application/json',buffer:exportedLayout});
  await page.waitForFunction(()=>!el('applyDashboardBackup').disabled);
  assert.equal(await sourceSelect.inputValue(),'');
  await page.locator('#checkDashboardBackup').click();
  await page.waitForFunction(()=>el('dashboardBackupStatus').textContent.includes('Revision 1 geprüft'));
  await page.selectOption('#uiLanguage','en');
  assert.match(await page.locator('#dashboardBackupStatus').innerText(),/Layout checked on the Core at revision 1/);
  assert.equal(await layoutFile.evaluate(input=>input.files[0].name),'layout.json');
  assert(await restoreLayout.isEnabled());
  await page.selectOption('#uiLanguage','de');
  assert.equal(await sourceSelect.inputValue(),'');
  await storeLayout(concurrent);
  await restoreLayout.click();
  assert.match(await page.locator('#dashboardBackupStatus').innerText(),/anderen Tab/);
  assert.deepEqual(await page.evaluate(()=>dashboardCardLayout()),concurrent);
  assert.equal(await layoutFile.evaluate(input=>input.files[0].name),'layout.json');
  assert(await restoreLayout.isEnabled());
  await restoreLayout.click();
  assert.equal(await sourceSelect.inputValue(),'SHT4x@ch3/0x44');
  assert.equal(packets.length,beforeLayout+2);
  assert.equal(sharedLayout.revision,1);
  await page.click('#nav-overview');await page.click('#editLayout');
  page.once('dialog',dialog=>dialog.dismiss());
  await page.locator('#resetSharedDashboard').click();
  assert.equal(packets.length,beforeLayout+2);
  page.once('dialog',dialog=>dialog.accept());
  await page.locator('#resetSharedDashboard').click();
  await page.waitForFunction(()=>el('dashboardLayoutStatus').textContent.includes('zurückgesetzt.'));
  assert.equal(sharedLayout.revision,2);
  assert.deepEqual(sharedLayout.layout.sources,[]);
  assert.equal(await sourceSelect.inputValue(),'SHT4x@ch3/0x44');
  await resetCards.click();
  d.virtual_sensors.items=[
   {id:1,name:'Regal oben',source:'virtual/000000000000/1',signals:[{id:'climate.air_vpd_kpa',unit:'kPa',value:1.2,quality:'OK'}]},
   {id:2,name:'Regal unten',source:'virtual/000000000000/2',signals:[{id:'climate.air_vpd_kpa',unit:'kPa',value:0.8,quality:'OK'}]}
  ];
  await refreshFixture();
  const virtualChoice=page.getByRole('checkbox',{name:'Regal unten · Luft-VPD',exact:true});
  assert(!(await virtualChoice.isChecked()));
  await virtualChoice.check();
  const virtualCard=metrics.filter({has:page.getByRole('heading',{includeHidden:true,name:'Regal unten · Luft-VPD',exact:true})});
  assert.match(await virtualCard.innerText(),/0,8 kPa/);
  const vpdReading=d.virtual_sensors.items[1].signals[0];
  const vpdKey='virtual/000000000000/2|climate.air_vpd_kpa';
  Object.assign(vpdReading,{value:null,quality:'STALE'});
  await refreshFixture();
  assert.equal(await virtualCard.locator('.metric').innerText(),'—');
  assert.equal(await virtualCard.locator('a[data-series]').getAttribute('data-series'),vpdKey);
  Object.assign(vpdReading,{value:0.8,quality:'OK'});
  await refreshFixture();
  assert.equal(await virtualCard.locator('.metric').innerText(),'0,8 kPa');
  assert(await virtualChoice.isChecked());
  await page.locator('#dashboardSettings').getByText('Fertig',{exact:true}).click();
  await virtualCard.getByRole('link',{name:'Verlauf: Regal unten · Luft-VPD'}).click();
  assert.equal(await page.locator('#trendSeries').inputValue(),vpdKey);
  assert.equal(await metrics.getByRole('heading',{includeHidden:true,name:'Regal oben · Luft-VPD',exact:true}).count(),0);
  await page.evaluate(()=>{
   const key=dashboardCardsStorageKey(state.cube_id),saved=JSON.parse(localStorage.getItem(key));
   saved.virtual=saved.sourceCards;
   delete saved.sourceCards;
   localStorage.setItem(key,JSON.stringify(saved));
  });
  await page.reload();
  await virtualCard.waitFor();
  d.virtual_sensors.items[1].signals[0].quality='MISSING';
  await refreshFixture();
  assert.match(await virtualCard.innerText(),/Kein aktueller Messwert/);
  d.signals=[];
  await page.reload();
  await virtualCard.waitFor();
  await page.locator('#editLayout').click();
  await virtualChoice.uncheck();
  assert.equal(await metrics.count(),0);
  assert.match(await page.locator('#signals').innerText(),/Keine Messwertkarte sichtbar/);
  assert(await page.locator('#dashboardSettings').isVisible());
  const search=page.getByRole('searchbox',{name:'Messwertkarten suchen'});
  await search.fill('keine passende Karte');
  await page.getByText('Keine passenden Messwertkarten.').waitFor();
  await search.fill('TEMPERATUR Port 3');
  assert.equal(await page.locator('#dashboardCardChoices').getByRole('checkbox').count(),2);
  assert(await page.getByText('Keine passenden Messwertkarten.').isHidden());
  await search.clear();
  const exactChoice=page.getByRole('checkbox',{name:'Temperatur · SHT4x · I²C-Port 3 · 0x44',exact:true});
  d.devices[0].signals=[{id:'climate.temperature_c',unit:'C',valid:true,value:23.1}];
  await refreshFixture();
  await page.getByRole('checkbox',{name:'Temperatur · SHT4x · Systembus · 0x44',exact:true}).check();
  await exactChoice.check();
  assert.match(await metrics.filter({has:page.getByRole('heading',{includeHidden:true,name:'Temperatur · SHT4x · Systembus · 0x44',exact:true})}).innerText(),/23,1 °C/);
  const exactCard=metrics.filter({has:page.getByRole('heading',{includeHidden:true,name:'Temperatur · SHT4x · I²C-Port 3 · 0x44',exact:true})});
  assert.match(await exactCard.innerText(),/25 °C/);
  const exactDevice=d.devices.pop();
  await page.reload();
  await exactCard.waitFor();
  assert.match(await exactCard.innerText(),/Kein aktueller Messwert/);
  d.devices.push(exactDevice);
  await refreshFixture();
  assert.match(await exactCard.innerText(),/25 °C/);
  await page.setViewportSize({width:390,height:844});
  const exactHistory=exactCard.getByRole('link',{name:'Verlauf: Temperatur · SHT4x · I²C-Port 3 · 0x44'});
  await exactHistory.click();
  assert.equal(await page.locator('#trendSeries').inputValue(),'SHT4x@ch3/0x44|climate.temperature_c');
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  const mountedExactCard=metrics.filter({hasText:'Temperatur · SHT4x · I²C-Port 3 · 0x44'});
  const beforeSensorCards=packets.length;
  await page.evaluate(()=>showView('sensors'));
  const sourceCard=page.locator('#sensorList article[data-sensor-source="SHT4x@ch3/0x44"]');
  await sourceCard.locator('.sensor-settings-toggle').click();
  const sourceMeasurement=sourceCard.locator('.sensor-measurement');
  await sourceMeasurement.getByRole('button',{name:'Vom Dashboard entfernen: Temperatur'}).click();
  assert.equal(await mountedExactCard.count(),0);
  const addCard=sourceMeasurement.getByRole('button',{name:'Zum Dashboard hinzufügen: Temperatur'});
  assert(await addCard.evaluate(button=>button===document.activeElement));
  await addCard.press('Enter');
  assert.equal(await mountedExactCard.count(),1);
  assert.equal(packets.length,beforeSensorCards);
  const namedCard=page.locator('#namedClimateList article').filter({hasText:'Regal oben'});
  const addVirtual=namedCard.getByRole('button',{name:'Zum Dashboard hinzufügen: Regal oben · Luft-VPD'});
  await addVirtual.click();
  assert.equal(await metrics.filter({hasText:'Regal oben · Luft-VPD'}).count(),1);
  const removeVirtual=namedCard.getByRole('button',{name:'Vom Dashboard entfernen: Regal oben · Luft-VPD'});
  assert(await removeVirtual.evaluate(button=>button===document.activeElement));
  await removeVirtual.press('Enter');
  assert.equal(await metrics.filter({hasText:'Regal oben · Luft-VPD'}).count(),0);
  assert.equal(packets.length,beforeSensorCards);
  await page.evaluate(()=>showView('overview'));
  await page.locator('#editLayout').click();
  const topVirtualChoice=page.getByRole('checkbox',{name:'Regal oben · Luft-VPD',exact:true});
  await topVirtualChoice.check();
  await page.evaluate(()=>showView('sensors'));
  assert(await removeVirtual.isVisible());
  await page.evaluate(()=>showView('overview'));
  await page.click('#editLayout');await resetCards.click();
  await page.evaluate(()=>showView('sensors'));
  assert(await addVirtual.isVisible());
  if(args['--preview']){const preview=await browser.newPage();preview.on('pageerror',e=>errors.push(e.message));await preview.setContent(fs.readFileSync(args['--preview'],'utf8'));await preview.waitForSelector('#setupIntro:visible, #emptyEquipment:visible');assert((await preview.locator('body').innerText()).includes('KEINE HARDWARE'));await preview.locator('select[onchange="previewPreset(this.value)"]').selectOption('example');await preview.waitForFunction(()=>state?.equipment.length===2);await preview.locator('select[onchange="previewPreset(this.value)"]').selectOption('blank');await preview.waitForFunction(()=>state?.equipment.length===0);await preview.close();}
  assert.deepEqual(errors,[]);console.log('Browser acceptance passed: empty boot, fixed ports, profile limits, draft retention, version conflict, lost ACK, write failure, stale status, timeout, removal/reload, map and mobile layout');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
