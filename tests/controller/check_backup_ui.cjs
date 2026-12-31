// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 let profileRequests=0,compatibleProfile=false,profileTarget=25,backupUnavailable=false,statusUnavailable=false;
 let alterReview=null,alterRoles=null;
 let profileSource='SHT4x@ch0/0x44',profileSignal='climate.temperature_c';
 const profilePath='profiles/examples/temperature-ventilation.json';
 const rawProfile=fs.readFileSync(profilePath,'utf8'),profileFixture=JSON.parse(rawProfile);
 const metadata=Object.fromEntries(['id','version','name','category','author','license'].map(key=>[key,profileFixture[key]]));
 let catalogMode='unavailable',catalogPreview=false,catalogRequests=0,previewSpace;
 let writeMode='';const backup={format:'grova-core-equipment',version:1,hardware_profile:d.hardware_profile,firmware_version:'test',configuration:{schema:1,revision:17,equipment:[{id:'dev1',profile:'light_switch',name:'Regallicht',output:'OUT12_1',voltage:12,mode:'scheduled',plan:{enabled:true,slots:[{start_minute:480,end_minute:1200,percent:100}]}}],fan_ports:d.fan_ports}};
 d.virtual_sensors={settings_ok:true,backup_restore_available:true,reset_available:true,revision:2,capacity:8,items:[]};
 const virtualBackup={format:'grova-virtual-climate',version:1,controller:d.cube_id.slice('grova-core-'.length),
  next_id:2,items:[{id:1,name:'Nord',temperature_source:'SHT4x@ch0/0x44',humidity_source:'SHT4x@ch1/0x44'}]};
 let sensorExport=virtualBackup;
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950}});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  await page.addInitScript(()=>{
   const schedule=window.setInterval.bind(window);
   // Observe explicit status refreshes without a background poll racing the save response.
   window.setInterval=(callback,delay,...args)=>callback.name==='pollStatus'
    ?schedule(()=>{if(!window.suppressStatusPoll)callback();},delay,...args):schedule(callback,delay,...args);
  });
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();
   if(req.url().endsWith('/api/v1/configuration/restore/preview')){
    assert.equal(req.method(),'POST');
    const payload=req.postDataJSON();
    assert.deepEqual(Object.keys(payload).sort(),['backup','expected_revision']);
    const named=payload.backup.format==='grova-virtual-climate';
    assert.equal(payload.expected_revision,named?d.virtual_sensors.revision:d.equipment_revision);
    return route.fulfill({json:{valid:true,scope:named?'virtual_sensors':'equipment',
     expected_revision:payload.expected_revision,boot_session_id:d.boot_session_id,nvs:previewSpace}});
   }
   if(req.url().endsWith('/api/v1/profiles/catalog')){
    assert.equal(req.method(),'GET');
    catalogRequests++;
    if(catalogMode==='unavailable')return route.fulfill({status:503});
    if(catalogMode==='oversized')return route.fulfill({body:' '.repeat(65537)});
    const entry={...metadata,profile:rawProfile};
    if(catalogMode==='mismatch')entry.id='wrong-package';
    return route.fulfill({json:{format:'grova-bundled-profile-catalog',schema_version:1,profiles:[entry]}});
   }
   if(req.url().endsWith('/api/v1/profiles/bindings/preview')){
    assert.equal(req.method(),'POST');
    assert.equal(req.postDataJSON().format,'grova-application-profile');
    profileRequests++;
    if(catalogPreview){
     assert.equal(req.postData(),rawProfile);
     if(catalogMode==='incompatible')return route.fulfill({status:422,json:{error:'PROFILE_FIRMWARE'}});
    }
    const roles={equipment_revision:d.equipment_revision,sensor_roles:{
     air_temperature:{required:true,quantity:profileSignal,candidates:[{source:profileSource,quality:'OK'}]}
    },device_roles:{exhaust_fan:{required:true,capability:'variable',zone:req.postDataJSON().zones?'north':undefined,
     candidates:compatibleProfile?[{slot:5,name:'Abluft'}]:[]}}};
    alterRoles?.(roles);
    return route.fulfill({json:roles});
   }
   if(req.url().endsWith('/api/v1/profiles/import/preview')){
    assert.equal(req.method(),'POST');
    const payload=req.postDataJSON();
    assert.deepEqual(payload.sensor_bindings,{air_temperature:profileSource});
    assert.deepEqual(payload.device_bindings,{exhaust_fan:5});
    assert.equal(payload.expected_revision,d.equipment_revision);
    const preview={equipment_revision:d.equipment_revision,
     changes:[{role:'exhaust_fan',slot:5,name:'Abluft',rule_count:1}],
     configuration:{equipment:d.equipment,fan_ports:[{
      enabled:true,name:'Abluft',mode:'automatic',plan:{enabled:false,slots:[]},
      automation:{fallback_percent:0,rules:[
       {source:profileSource,signal:profileSignal,target:profileTarget,direction:'lower',band:5,hysteresis:0.5,delay_s:5}
      ]}
     },d.fan_ports[1]]}};
    alterReview?.(preview,preview.changes[0],preview.configuration.fan_ports[0].automation.rules[0]);
    return route.fulfill({json:preview});
   }
   if(req.url().endsWith('/api/v1/virtual-sensors/configuration'))return route.fulfill({json:sensorExport});
   if(req.url().endsWith('/api/v1/configuration')){
    if(backupUnavailable)return route.fulfill({status:503,json:{message:'Backup unavailable'}});
    return route.fulfill({json:{...backup,configuration:{...backup.configuration,revision:d.equipment_revision}}});
   }
   if(req.url().endsWith('/api/v1/status?compression=deflate')){
    if(statusUnavailable)return route.fulfill({status:503,json:{message:'Status unavailable'}});
    return route.fulfill({json:d});
   }
   if(req.url().endsWith('/api/v1/dashboard/layout'))return route.fulfill({json:{version:1,revision:7,layout:null}});
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);if(p.cmd==='restore_equipment'){assert.equal(p.expected_revision,d.equipment_revision);d.rest_mode.enabled=true;if(writeMode==='reject')return route.fulfill({json:{ok:false,message:'Speichern fehlgeschlagen'}});d.equipment=p.backup.configuration.equipment.map(e=>({...e,applied_percent:0,requested_percent:0,startup_remaining_ms:0,remaining_ms:0,max_runtime_ms:0,reason:'REST'}));d.fan_ports=p.backup.configuration.fan_ports;d.equipment_revision++;if(writeMode==='drop-ack')return route.abort();return route.fulfill({json:{ok:true,message:'Restored and paused'}});}
    if(p.cmd==='reset_dashboard_layout')return route.fulfill({json:{ok:true,message:'Layout reset'}});
    if(p.cmd==='reset_equipment'){
     assert.equal(d.rest_mode.enabled,true);
     assert.deepEqual(p,{cmd:'reset_equipment',expected_revision:d.equipment_revision,boot_session_id:d.boot_session_id,confirm:true});
     if(writeMode==='reject')return route.fulfill({status:400,json:{ok:false,message:'Reset failed'}});
     d.equipment=[];
     d.fan_ports=[1,2].map(n=>({enabled:false,mode:'manual',name:'Lüfter '+n,plan:{enabled:false,slots:[]}}));
     d.equipment_revision++;
     for(const output of d.outputs)output.assigned=false;
     if(writeMode==='drop-ack')return route.abort();
    }
    if(p.cmd==='reset_climate_targets')d.targets={temperature_c:23,humidity_pct:65};
    if(p.cmd==='reset_virtual_sensors'){
     assert.equal(d.rest_mode.enabled,true);
     assert.equal(p.expected_revision,d.virtual_sensors.revision);
     d.virtual_sensors.items=[];
     d.virtual_sensors.settings_ok=true;
     delete d.virtual_sensors.write_unverified;
     d.virtual_sensors.revision++;
     return route.fulfill({json:{ok:true,message:'Reset complete'}});
    }
    if(p.cmd==='restore_virtual_sensors'){
     assert.equal(p.expected_revision,d.virtual_sensors.revision);
     d.virtual_sensors.items=p.backup.items;
     d.virtual_sensors.revision++;
     d.rest_mode.enabled=true;
    }
    if(p.cmd==='set_rest_mode')d.rest_mode.enabled=p.enabled;
    if(p.cmd==='configure_equipment'){
     assert.equal(p.expected_revision,d.equipment_revision);
     if(p.pause_before_save){
      assert.equal(p.start_plans,false);
      d.rest_mode.enabled=true;
      if(writeMode==='reject')return route.fulfill({status:400,json:{ok:false,message:'Profil konnte nicht gespeichert werden.'}});
      if(writeMode==='drop-before-save')return route.abort();
     }
     d.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,startup_remaining_ms:0,remaining_ms:0,requested_percent:0,applied_percent:0,reason:e.plan.enabled?'SCHEDULE':'REST'}));
     d.fan_ports=p.fan_ports;d.equipment_revision++;if(p.start_plans)d.rest_mode.enabled=false;
     for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
     if(p.pause_before_save&&writeMode==='drop-ack')return route.abort();
    }
    return route.fulfill({json:{ok:true,message:'Saved'}});
   }
   return route.fulfill({contentType:'text/html',body:html});
  });
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  await page.locator('#nav-settings').click();const downloadPromise=page.waitForEvent('download');await page.locator('#exportConfiguration').click();const download=await downloadPromise,saved=JSON.parse(fs.readFileSync(await download.path(),'utf8'));assert.equal(saved.format,'grova-core-equipment');assert.equal(packets.length,0);
  const profileFile=page.locator('#applicationProfileFile');
  const profileInput=(name,buffer)=>({name,mimeType:'application/json',buffer});
  const unicodeName='Lüftung \uFFFD \u{1f331}';
  const validUtf8=Buffer.from(JSON.stringify({...profileFixture,name:unicodeName,schema_version:2,
   overview:{"widget.schedule":false,"widget.trends":false,"widget.profiles":true,"widget.zones":false},
   phases:[{id:"observe",minimum_active_s:60}],zones:{north:{devices:["exhaust_fan"],sensors:["air_temperature"]}}}));
  const invalidUtf8=Buffer.from(validUtf8);
  const multibyteOffset=invalidUtf8.indexOf(Buffer.from('ü'));
  assert(multibyteOffset>=0);
  invalidUtf8[multibyteOffset+1]=0xff;
  const withBom=Buffer.concat([Buffer.from([0xef,0xbb,0xbf]),validUtf8]);
  for(const file of [profileInput('invalid-utf8.json',invalidUtf8),profileInput('bom.json',withBom)]){
   await profileFile.setInputFiles(file);
   await page.waitForFunction(()=>el('applicationProfileStatus').textContent!=='Profilrollen werden geprüft …');
   assert.equal(profileRequests,0);
   assert.equal(await page.locator('#applicationProfileBindings').isVisible(),false);
   assert.match(await page.locator('#applicationProfileStatus').innerText(),/UTF-8 ohne BOM/);
  }
  await profileFile.setInputFiles(profileInput('valid-utf8.json',validUtf8));
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.includes('ohne passenden Kandidaten'));
  assert(await page.getByRole('heading',{name:unicodeName,exact:true}).isVisible());
  assert(await page.locator('#profile-role-exhaust_fan').isDisabled());
  assert(await page.getByLabel(/Zone north/).isVisible());
  assert(await page.getByRole('listitem').filter({hasText:'observe · mindestens 60 s aktive Zeit'}).isVisible());
  const phaseInstall=page.getByRole('button',{name:'Nur Phasenplan auf dem Core speichern'});
  assert(await phaseInstall.isEnabled());
  const phaseLanguage=lang=>page.selectOption('#uiLanguage',lang);
  await phaseLanguage('en');
  assert(await page.getByText('observe · at least 60 s active time').isVisible());
  let phasePrompt='';
  page.once('dialog',dialog=>{phasePrompt=dialog.message();return dialog.dismiss();});
  await page.getByRole('button',{name:'Save only the phase plan on the Core'}).click();
  assert.match(phasePrompt,/Save only.*Outputs will remain paused/);
  await phaseLanguage('de');
  assert.equal(packets.length,0);
  page.once('dialog',dialog=>dialog.accept());
  await phaseInstall.click();await idle();
  assert.deepEqual(packets.pop(),{cmd:'profile_phase',action:'install',confirm:true,boot_session_id:d.boot_session_id,
   expected_revision:0,expected_generation:0,profile_id:profileFixture.id,profile_version:profileFixture.version,
   phases:[{id:'observe',minimum_active_s:60}]});
  const emptyPhase=d.profile_phase;
  d.profile_phase={...emptyPhase,revision:1,generation:2,count:2,position:0,profile_id:'trial',profile_version:'1.0.0',
   id:'observe',next_id:'review',minimum_active_s:60,active_s:59,saved_active_s:0,unsaved:true,armed:true,counting:false};
  await refreshFixture();
  assert(await phaseInstall.isDisabled());
  await page.locator('#phaseClock summary').click();
  assert(await page.locator('#phaseNext').isDisabled());
  assert(await page.locator('#phaseSave').isEnabled());
  await phaseLanguage('en');
  assert.match(await page.locator('#phaseCurrent').innerText(),/59 s active, minimum 60 s.*Waiting for release.*Next up review/);
  const validClock=d.profile_phase;
  for(const change of [{position:1},{position:-1},{count:0},{count:17},{next_id:'observe'},
    {next_id:null},{profile_version:'1.2'},{profile_id:'x y'},{active_s:'60'},{minimum_active_s:-1},
    {minimum_active_s:31622401},{saved_active_s:61},{unsaved:false},{armed:1},{counting:1},
    {counting:true,armed:false},{settings_ok:false}]){
   d.profile_phase={...validClock,active_s:60,...change};
   await refreshFixture();
   assert.match(await page.locator('#phaseCurrent').innerText(),/Phase data unavailable/);
   for(const id of ['phaseArm','phaseNext','phaseSave','phaseClear'])assert(await page.locator('#'+id).isDisabled(),id);
   assert(await page.getByRole('button',{name:'Save only the phase plan on the Core'}).isDisabled());
  }
  for(const change of [{revision:0xffffffff},{generation:0xffffffff},{counting:true}]){
   d.profile_phase={...validClock,active_s:60,...change};
   await refreshFixture();
   assert(await page.locator('#phaseNext').isDisabled());
   assert(await page.locator('#phaseClear').isDisabled());
  }
  d.profile_phase={...validClock,position:1,next_id:undefined,active_s:1000};
  await refreshFixture();
  assert.match(await page.locator('#phaseCurrent').innerText(),/1,000 s active.*Last phase/);
  assert(await page.locator('#phaseNext').isDisabled());
  assert(await page.locator('#phaseSave').isEnabled());
  d.profile_phase={...validClock,active_s:0,minimum_active_s:0};
  await refreshFixture();
  assert(await page.locator('#phaseSave').isEnabled()); // Sub-second progress is significant.
  assert(await page.locator('#phaseNext').isEnabled());
  page.once('dialog',dialog=>{phasePrompt=dialog.message();return dialog.dismiss();});
  await page.locator('#phaseNext').click();
  assert.match(phasePrompt,/Switch to review.*zero.*remain paused/);
  assert.equal(packets.length,0);
  await phaseLanguage('de');
  d.profile_phase=validClock;
  d.profile_phase.active_s=60;
  d.rest_mode.enabled=false;
  await refreshFixture();
  for(const id of ['phaseArm','phaseNext','phaseSave','phaseClear'])assert(await page.locator('#'+id).isDisabled());
  d.rest_mode.enabled=true;
  d.profile_phase.armed=false;
  await refreshFixture();
  assert(await page.locator('#phaseNext').isDisabled());
  assert(await page.locator('#phaseArm').isEnabled());
  d.profile_phase.armed=true;await refreshFixture();
  page.once('dialog',dialog=>dialog.accept());
  await page.locator('#phaseNext').click();await idle();
  assert.deepEqual(packets.pop(),{cmd:'profile_phase',action:'next',confirm:true,boot_session_id:d.boot_session_id,
   expected_revision:1,expected_generation:2});
  d.profile_phase=emptyPhase;await refreshFixture();
  const applyView=page.getByRole('button',{name:'Profilansicht in diesem Browser übernehmen'});
  await page.locator('#nav-overview').click();
  assert((await page.locator('#overviewProfile').innerText()).includes(unicodeName));
  assert.match(await page.locator('#overviewZones').innerText(),/north · Exhaust fan/);
  const beforeLanguage=packets.length;
  await page.evaluate(()=>setUiLanguage('en',true));
  assert.match(await page.locator('#overviewProfile').innerText(),/Not applied yet/);
  assert((await page.locator('#overviewProfile').innerText()).includes(unicodeName));
  assert.match(await page.locator('#overviewZones').innerText(),/Draft · north · Exhaust fan/);
  await page.evaluate(()=>setUiLanguage('de',true));
  assert.match(await page.locator('#overviewProfile').innerText(),/Noch nicht übernommen/);
  assert.equal(packets.length,beforeLanguage);
  const savedFans=d.fan_ports;
  d.fan_ports=savedFans.map((fan,i)=>({...fan,name:i?'Air B':'Air A',enabled:true,mode:'automatic',
   zone:i?'south':'north',automation_status:{execution_block:'NONE',demand_percent:i?20:70,rules:[]}}));
  await refreshFixture();await idle();
  const installedZones=page.locator('#overviewZones [data-stored-zone]');
  assert.equal(await installedZones.count(),2);
  assert.match(await installedZones.first().innerText(),/Gespeichert · north · Air A \(pausiert\)/);
  assert.match(await page.locator('#overviewZones').innerText(),/Entwurf · north/);
  d.rest_mode.enabled=false;
  await refreshFixture();await idle();
  assert.match(await installedZones.first().innerText(),/Regelbedarf 70/);
  assert.match(await installedZones.last().innerText(),/Regelbedarf 20/);
  d.fan_ports[0].automation_status.execution_block='WAIT_EVALUATION';
  await refreshFixture();await idle();
  assert.match(await installedZones.first().innerText(),/gesperrt/);
  assert.match(await installedZones.last().innerText(),/Regelbedarf 20/);
  d.rest_mode.enabled=true;d.fan_ports=savedFans;
  await refreshFixture();await idle();
  assert.equal(await installedZones.count(),0);
  assert.equal(packets.length,0);
  await page.locator('#nav-settings').click();
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.schedule')),false);
  await applyView.click();
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.schedule')),true);
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.climate')),false);
  assert.equal(await page.evaluate(()=>JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id)))
    .hidden.includes('widget.schedule')),true);
  await page.locator('#nav-overview').click();
  assert(await page.locator('#overviewZones').isHidden());
  assert(await page.locator('#overviewProfile').isVisible());
  assert(await page.evaluate(()=>hiddenOverviewSignals.has('widget.trends')));
  const savedBoot=d.boot_session_id;
  d.boot_session_id='ab'.repeat(8);
  await refreshFixture();
  assert(await page.locator('#overviewProfile').isHidden());
  assert.equal(await page.locator('#overviewZones li').count(),0);
  await page.locator('#nav-settings').click();
  assert(await applyView.isDisabled());
  assert(await phaseInstall.isDisabled());
  d.boot_session_id=savedBoot;
  await refreshFixture();

  assert.equal(packets.length,0);
  assert.equal(catalogRequests,0);
  await page.getByText('Profilbibliothek auf dem Core',{exact:true}).click();
  const loadCatalog=page.getByRole('button',{name:'Profilbibliothek laden'});
  const useCatalog=page.getByRole('button',{name:'Ausgewähltes Profil prüfen'});
  for(const mode of ['unavailable','mismatch','oversized']){
   catalogMode=mode;
   await loadCatalog.click();
   await page.waitForFunction(()=>el('profileCatalogStatus').textContent.includes('nicht verfügbar'));
   assert.equal(await useCatalog.isVisible(),false);
   assert(await page.getByRole('heading',{name:unicodeName,exact:true}).isVisible());
  }
  assert.equal(profileRequests,1);
  catalogMode='incompatible';
  catalogPreview=true;
  await loadCatalog.click();
  await useCatalog.click();
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.includes('Firmware inkompatibel'));
  assert.equal(await page.locator('#overviewProfile').textContent(),'');
  assert.equal(await page.locator('#applicationProfileBindings').isVisible(),false);
  assert.equal(packets.length,0);
  catalogMode='ok';
  compatibleProfile=true;
  await useCatalog.click();
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.includes('2 Pflichtrollen warten'));
  await page.locator('#profile-role-air_temperature').selectOption('SHT4x@ch0/0x44');
  await page.locator('#profile-role-exhaust_fan').selectOption('5');
  assert.match(await page.locator('#applicationProfileStatus').innerText(),/Alle Pflichtrollen zugeordnet/);
  assert.equal(profileRequests,3);
  catalogPreview=false;
  await page.locator('#applicationProfileValidate').click();
  await page.getByText('Geplante Änderungen',{exact:true}).waitFor();
  assert.match(await page.locator('#applicationProfileBindings').innerText(),/Abluft.*Oberhalb des Ziels für Temperatur.*Sollwert 25 °C/s);
  const profilePanel=page.locator('#applicationProfileBindings');
  await page.selectOption('#uiLanguage','en');
  assert.match(await profilePanel.innerText(),/Sensor roles.*Required.*Device roles.*Planned changes.*Abluft.*Temperature.*Target 25 °C.*lower.*missing.*0 %/is);
  assert.equal(await page.locator('#profile-role-air_temperature').inputValue(),'SHT4x@ch0/0x44');
  assert.equal(await page.locator('#profile-role-exhaust_fan').inputValue(),'5');
  assert(await page.getByRole('button',{name:'Apply and pause'}).isEnabled());
  await page.selectOption('#uiLanguage','de');
  const [profileBackup]=await Promise.all([page.waitForEvent('download'),
   page.getByRole('button',{name:'Aktuelle Konfiguration sichern',exact:true}).click()]);
  const savedBeforeProfile=JSON.parse(fs.readFileSync(await profileBackup.path(),'utf8'));
  assert.equal(savedBeforeProfile.format,'grova-core-equipment');
  assert.equal(packets.length,0);
  const choose=async value=>{await page.locator('#backupFile').setInputFiles({name:'grova-backup.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(value))});await page.waitForFunction(()=>!el('backupPreview').textContent.startsWith('Sicherung wird geprüft'));};
  const loadEquipment=buffer=>page.evaluate(async content=>{
   await previewConfiguration(new File([content],'equipment.json'));
   return [el('checkEquipmentBackup').disabled,el('restoreConfiguration').disabled];
  },buffer);
  const original=JSON.stringify(backup);
  const padded=original+' '.repeat(65536-Buffer.byteLength(original));
  const paddedState=await loadEquipment(padded);
  assert.deepEqual(paddedState,[false,false],await page.locator('#backupPreview').innerText());
  assert.deepEqual(await loadEquipment(padded+' '),[true,true]);
  const requestBoundary=async (record,virtual)=>page.evaluate(({record,virtual})=>{
   const target=virtual?record.items[0]:record.configuration.equipment[0];
   target.name='Grün';
   const size=new TextEncoder().encode(JSON.stringify(restoreCommand(record,restoreContext(),virtual))).byteLength;
   target.name+='x'.repeat(16384-size);
   const atLimit=JSON.stringify(record);
   target.name+='x';
   return [atLimit,JSON.stringify(record)];
  },{record,virtual});
  const [exactEquipment,overEquipment]=await requestBoundary(backup,false);
  assert.deepEqual(await loadEquipment(exactEquipment),[false,false]);
  assert.deepEqual(await loadEquipment(overEquipment),[true,true]);
  assert.match(await page.locator('#backupPreview').innerText(),/16 KiB/);
  await choose({...backup,hardware_profile:'wrong'});assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);assert((await page.locator('#backupPreview').innerText()).includes('Nicht geladen'));assert.equal(packets.length,0);
  await choose({...backup,configuration:{...backup.configuration,equipment:[null]}});assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);assert.equal(packets.length,0);
  const primary='SHT4x@ch0/0x44', signal='climate.temperature_c';
  const policy={signal,sources:[primary,'SHT4x@ch1/0x44'],quorum:1,max_spread:2};
  const assignment={...backup.configuration.fan_ports[0],automation:{rules:[
   {source:primary,signal,source_policy:policy,target:24,direction:'lower'}]}};
  const policyBackup={...backup,configuration:{...backup.configuration,schema:8,
   fan_ports:[assignment,backup.configuration.fan_ports[1]]}};
  await choose(policyBackup);
  assert.deepEqual(await page.evaluate(()=>backupDraft.configuration.fan_ports[0].automation.rules[0].source_policy),policy);
  const zonedFan={...assignment,enabled:true,mode:'automatic',zone:'north'};
  const zoned={...policyBackup.configuration,schema:9,fan_ports:[zonedFan,backup.configuration.fan_ports[1]]};
  await choose({...policyBackup,configuration:zoned});
  assert.match(await page.locator('#backupItems').textContent(),/Zone north/,await page.locator('#backupPreview').textContent());
  for(const bad of [{...zoned,schema:8},{...zoned,fan_ports:[{...zonedFan,zone:'invalid value'},zoned.fan_ports[1]]}]){
   await choose({...policyBackup,configuration:bad});
   assert.equal(await page.evaluate(()=>backupDraft),null);
  }
  const branches={...zoned,schema:10,fan_ports:[{...zonedFan,automation:{demand_policy:'branches',
   rules:[{source:primary,signal,target:24,direction:'lower',band:1,hysteresis:0,delay_s:0}],
   condition:{op:'gt',rule:0,right_target_rule:0},then_percent:80,else_percent:30,fallback_percent:0}},zoned.fan_ports[1]]};
  await choose({...policyBackup,configuration:branches});
  assert.equal(await page.evaluate(()=>backupDraft.configuration.fan_ports[0].automation.else_percent),30);
  await choose({...policyBackup,configuration:{...branches,schema:9}});
  assert.equal(await page.evaluate(()=>backupDraft),null);
  await choose({...policyBackup,configuration:{...policyBackup.configuration,schema:11}});
  assert.equal(await page.evaluate(()=>backupDraft),null);
  const modern='virtual/1312111017161514/777';
  const checkMissing=async(source,kind)=>{
   const signal=kind==='signal'?'climate.dew_point_margin_k':'climate.air_vpd_kpa';
   const fanWithRule={...backup.configuration.fan_ports[0],enabled:true,mode:'automatic',
    automation:{fallback_percent:25,rules:[{source,signal,target:1.5,direction:'lower',band:1}]}};
   await choose({...backup,configuration:{...backup.configuration,fan_ports:[fanWithRule,backup.configuration.fan_ports[1]]}});
   await page.route('**/configuration/restore/preview',route=>route.fulfill({status:400,json:{
    valid:false,scope:'equipment',error:'RESTORE_PREVIEW_INVALID',
    ...(kind?{missing_virtual_reference:{source,signal,kind},message:'Controller detail'}:
      {message:'Virtueller Sensor fehlt: '+source+'. Zuerst die virtuellen Sensoren wiederherstellen, danach die Geräte und Regeln erneut prüfen.'})
   }}),{times:1});
   await page.locator('#checkEquipmentBackup').click();
   await page.waitForFunction(()=>!restoreCheckPending.equipment);
   const label=page.locator('#equipmentBackupCheck');
   assert((await label.textContent()).includes(source));
   assert.match(await label.innerText(),kind==='signal'?/Taupunktabstand/:/virtuellen Sensoren wiederherstellen.*erneut prüfen/);
   assert(await page.locator('#restoreConfiguration').isDisabled());
   await page.selectOption('#uiLanguage','en');
   assert.match(await label.innerText(),kind==='signal'?/Dew-point margin/:/Missing virtual sensor virtual\/.*check devices/);
   assert((await label.textContent()).includes(source));
   assert(await page.locator('#restoreConfiguration').isDisabled());
   await page.selectOption('#uiLanguage','de');
  };
  await checkMissing('virtual/000000000000/777');
  await checkMissing(modern);
  await checkMissing(modern,'sensor');
  await checkMissing(modern,'signal');
  assert.equal(packets.length,0);
  await choose(backup);
  const reviewState=()=>page.evaluate(()=>[
   el('backupFile').files[0]?.name,el('backupPreview').textContent,
   el('checkEquipmentBackup').disabled,el('restoreConfiguration').disabled
  ]);
  const selectedBackup=await reviewState();
  assert.equal(selectedBackup[0],'grova-backup.json');
  await page.selectOption('#uiLanguage','en');
  const translated=await reviewState();
  assert.equal(translated[0],selectedBackup[0]);
  assert.deepEqual(translated.slice(2),selectedBackup.slice(2));
  assert.match(translated[1],/grova-backup.json.*Devices 1.*safety limits/);
  assert.match(await page.locator('#backupItems').textContent(),/Regallicht.*Output 1.*DC light.*Scheduled/);
  await page.selectOption('#uiLanguage','de');
  assert.deepEqual(await reviewState(),selectedBackup);
  assert.equal(packets.length,0);
  for(const free_entries of [258,null,false]){
   previewSpace={record_bytes:8206,minimum_entries:259,free_entries};
   await page.locator('#checkEquipmentBackup').click();
   await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('Speicherplatz')&&
    !el('checkEquipmentBackup').disabled);
   assert(await page.locator('#restoreConfiguration').isDisabled());
   assert.equal(packets.length,0);
  }
  for(const initial_budget_entries of [6,3,null]){
   previewSpace={record_bytes:320,initial_budget_entries,minimum_entries:18,free_entries:17};
   await page.locator('#checkEquipmentBackup').click();
   await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('Speicherplatz')&&
    !el('checkEquipmentBackup').disabled);
   if(initial_budget_entries===6){
    assert.match(await page.locator('#equipmentBackupCheck').innerText(),/18 Einträge/);
    await page.selectOption('#uiLanguage','en');
    assert.match(await page.locator('#equipmentBackupCheck').innerText(),/18 entries needed, 17 free/);
    assert(await page.locator('#restoreConfiguration').isDisabled());
    await page.selectOption('#uiLanguage','de');
   }
   assert(await page.locator('#restoreConfiguration').isDisabled());
   assert.equal(packets.length,0);
  }
  // A failed retry cannot turn a blocked import into a verified one.
  await page.route('**/configuration/restore/preview',route=>route.abort(),{times:1});
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>!el('checkEquipmentBackup').disabled&&
   el('equipmentBackupCheck').textContent.includes('fehlgeschlagen'));
  assert(await page.locator('#restoreConfiguration').isDisabled(),'failed retry cleared the storage block');
  await page.evaluate(()=>showOffline());
  await refreshFixture();
  assert(await page.locator('#restoreConfiguration').isDisabled());
  previewSpace=undefined;
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>!el('checkEquipmentBackup').disabled&&
   el('equipmentBackupCheck').textContent.includes('Speicherplatz'));
  assert(await page.locator('#restoreConfiguration').isDisabled(),'missing storage evidence cleared the block');
  await page.evaluate(()=>restoreConfiguration());
  assert.equal(packets.length,0);
  previewSpace={record_bytes:320,initial_budget_entries:6,minimum_entries:18,free_entries:18};
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('geprüft.'));
  assert(await page.locator('#restoreConfiguration').isEnabled());
  previewSpace=undefined;
  d.virtual_sensors.revision++;
  await refreshFixture();
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
  assert(await page.locator('#restoreConfiguration').isDisabled());
  await page.evaluate(()=>restoreConfiguration());
  assert.equal(packets.length,0);
  await choose(backup);
  const delayed=Promise.withResolvers(),release=Promise.withResolvers();
  await page.route('**/configuration/restore/preview',async route=>{
   const request=route.request().postDataJSON();
   const reply={valid:true,scope:'equipment',expected_revision:request.expected_revision,boot_session_id:d.boot_session_id};
   delayed.resolve();
   await release.promise;
   await route.fulfill({json:reply});
  },{times:1});
  await page.locator('#checkEquipmentBackup').click();
  await delayed.promise;
  try{
   d.virtual_sensors.revision++;
   await refreshFixture();
  }finally{release.resolve();}
  await page.waitForFunction(()=>!restoreCheckPending.equipment);
  assert(await page.locator('#restoreConfiguration').isDisabled());
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
  await choose(backup);
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('geprüft.'));
  d.boot_session_id='fedcba9876543210';
  await refreshFixture();
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
  assert(await page.locator('#restoreConfiguration').isDisabled());
  await page.evaluate(()=>restoreConfiguration());
  await choose(backup);
  assert.equal(packets.length,0);
  assert((await page.locator('#backupPreview').innerText()).includes('1 Geräte'));await page.locator('#backupDetails summary').click();assert((await page.locator('#backupItems').innerText()).includes('Regallicht'));assert.equal(await page.locator('#restoreConfiguration').isDisabled(),false);
  d.rest_mode.enabled=false;await refreshFixture();await page.locator('#restoreConfiguration').click();await idle();assert.equal(packets.length,1);assert.equal(packets[0].cmd,'restore_equipment');assert.equal(packets[0].expected_revision,0);assert.equal(d.rest_mode.enabled,true);assert.equal(d.equipment[0].applied_percent,0);assert((await page.locator('#backupPreview').innerText()).includes('Wiederhergestellt'));assert.match(await page.locator('#applicationProfileStatus').innerText(),/Gerätestand hat sich geändert/);assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);
  assert.equal(packets[0].boot_session_id,d.boot_session_id);
  assert.equal(packets[0].expected_dependency_revision,d.virtual_sensors.revision);
  await choose(backup);d.equipment_revision++;await refreshFixture();assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);await page.evaluate(()=>restoreConfiguration());assert.equal(packets.length,1);
  await choose(backup);writeMode='reject';const name=d.equipment[0].name;
  await page.locator('#restoreConfiguration').click();await idle();
  assert.equal(d.equipment[0].name,name);
  assert.match(await page.locator('#message').innerText(),/Befehl abgelehnt/);
  await page.locator('#message summary').click();
  assert.match(await page.locator('#message').innerText(),/Controllerantwort.*Speichern fehlgeschlagen/s);
  assert.equal(await page.locator('#restoreConfiguration').isDisabled(),false);
  writeMode='drop-ack';await page.locator('#restoreConfiguration').click();await page.waitForFunction(()=>!busy);writeMode='';await refreshFixture();assert.equal(packets.filter(p=>p.cmd==='restore_equipment').length,3);assert.equal(d.rest_mode.enabled,true);assert.equal(await page.evaluate(()=>pendingEquipment),null);
  assert.match(await page.locator('#backupPreview').innerText(),/Wiederhergestellt/);
  // Even an acknowledged restore must wait for readback from the same boot.
  await choose(backup);
  statusUnavailable=true;
  await page.click('#restoreConfiguration');
  await page.waitForFunction(()=>!busy&&!statusBusy&&!!pendingEquipment?.acknowledged&&!connected);
  assert(await page.evaluate(()=>!!backupDraft));
  assert.doesNotMatch(await page.locator('#backupPreview').innerText(),/Wiederhergestellt/);
  d.boot_session_id='0000000000000009';
  statusUnavailable=false;
  await refreshFixture();
  assert(await page.evaluate(()=>!pendingEquipment&&!!backupDraft));
  assert.match(await page.locator('#message').innerText(),/Neustart/);
  assert(await page.locator('#restoreConfiguration').isDisabled());
  assert.equal(packets.filter(p=>p.cmd==='restore_equipment').length,4);
  await page.locator('#virtualBackupPanel summary').click();
  const getVirtualFile=page.waitForEvent('download');
  await page.locator('#downloadVirtualBackup').click();
  const virtualFile=await getVirtualFile;
  assert.equal(JSON.parse(fs.readFileSync(await virtualFile.path(),'utf8')).format,'grova-virtual-climate');
  const chooseVirtual=value=>page.locator('#virtualBackupFile').setInputFiles({name:'klima.json',
    mimeType:'application/json',buffer:Buffer.from(JSON.stringify(value))});
  await chooseVirtual({...virtualBackup,controller:'wrong'});
  await page.waitForFunction(()=>el('virtualBackupStatus').textContent.includes('Nicht geladen'));
  assert(await page.locator('#restoreVirtualBackup').isDisabled());
  const zone=(id,dependency)=>({...virtualBackup.items[0],id,name:'Zone '+id,
   source:'virtual/'+virtualBackup.controller+'/'+id,token_high:0,token_low:0,
   ...(dependency===undefined?{}:{margin:{surface_temperature_source:'SHT4x@ch0/0x44',
    surface_signal:'climate.temperature_c',dew_point_source_id:dependency,dew_point_signal:'climate.dew_point_c'}})});
  const graph=items=>({...virtualBackup,version:6,next_id:5,items});
  const showGraph=(items,version=6)=>page.evaluate(async data=>{
   await previewVirtualBackup(new File([JSON.stringify(data)],'zones.json'));
   return [el('checkVirtualBackup').disabled,el('restoreVirtualBackup').disabled];
  },{...graph(items),version});
  const priorCommands=packets.length;
  sensorExport={...virtualBackup,version:7,next_id:9,items:Array.from({length:8},(_,i)=>({
   ...zone(i+1,i?1:undefined),name:'Temperatur und Feuchte im Bereich '+(i+1),
   comparison_reference_id:i?1:2,
   co2_comparison:{source:'SCD41@ch1/0x62',reference_source:'SCD41@ch2/0x62'},
   drying_potential:{pressure_mode:'measured',pressure_source:'BME280@ch2/0x76',reference_pressure_source:'BME280@ch2/0x76'},
   leaf_vpd:i?{mode:'measured_named_air',temperature_signal:'climate.temperature_c',temperature_source:'SHT4x@ch0/0x44',
     vapor_pressure_source_id:1,vapor_pressure_signal:'climate.vapor_pressure_kpa'}:{mode:'estimated',offset_k:-2}
  }))};
  const formatted=Buffer.from(JSON.stringify(sensorExport,null,2));
  const compact=Buffer.from(JSON.stringify(sensorExport));
  assert(formatted.length>8192&&compact.length<8192);
  const [largeDownload]=await Promise.all([page.waitForEvent('download'),page.locator('#downloadVirtualBackup').click()]);
  const bytes=fs.readFileSync(await largeDownload.path());
  assert.deepEqual(JSON.parse(bytes),sensorExport);
  const loadVirtual=buffer=>page.evaluate(async content=>{
   await previewVirtualBackup(new File([content],'sensors.json'));
   return [el('checkVirtualBackup').disabled,el('restoreVirtualBackup').disabled];
  },buffer.toString('utf8'));
  assert.deepEqual(await loadVirtual(bytes),[false,false],`Reopen ${bytes.length} downloaded bytes`);
  assert.equal(bytes.length,compact.length);
  assert.deepEqual(await loadVirtual(formatted),[false,false]);
  assert.deepEqual(await loadVirtual(Buffer.alloc(65537,32)),[true,true]);
  const [exactSensors,overSensors]=await requestBoundary(sensorExport,true);
  assert.deepEqual(await loadVirtual(exactSensors),[false,false]);
  assert.deepEqual(await loadVirtual(overSensors),[true,true]);
  assert.match(await page.locator('#virtualBackupStatus').innerText(),/16 KiB/);
  assert.equal(packets.length,priorCommands);
  console.log('Eight sensor backup:',formatted.length,'formatted bytes,',bytes.length,'downloaded bytes');
  sensorExport=virtualBackup;
  assert.deepEqual(await showGraph([zone(3,2),zone(1),zone(2,1)]),[false,false]);
  const linkedLeaf={...zone(2),leaf_vpd:{mode:'estimated_named_air',offset_k:-2,
   vapor_pressure_source_id:1,vapor_pressure_signal:'climate.vapor_pressure_kpa'}};
  assert.deepEqual(await showGraph([zone(1),linkedLeaf,zone(3,2)],7),[false,false]);
  assert.deepEqual(await showGraph([zone(1),linkedLeaf],6),[true,true]);
  assert.deepEqual(await showGraph([zone(1,2),linkedLeaf],7),[true,true]);
  assert.deepEqual(await showGraph([zone(1),linkedLeaf,zone(3,2),zone(4,3)],7),[true,true]);
  for(const entries of [[zone(1,2),zone(2,3),zone(3,4),zone(4)],[zone(1,2),zone(2,1)],
      [zone(1,1)],[zone(1,2)],[zone(1),zone(1)],[zone(1,'2'),zone(2)]]){
   assert.deepEqual(await showGraph(entries),[true,true]);
   assert.match(await page.locator('#virtualBackupStatus').innerText(),/drei Ebenen/);
   await page.evaluate(()=>importVirtualSensors());
  }
  assert.equal(packets.length,priorCommands);
  await page.selectOption('#uiLanguage','en');
  assert.match(await page.locator('#virtualBackupStatus').innerText(),/three levels/);
  await page.selectOption('#uiLanguage','de');
  assert.deepEqual(await showGraph([{...zone(1),comparison_reference_id:2},
   {...zone(2),comparison_reference_id:1}]),[false,false]);
  await chooseVirtual(virtualBackup);
  await page.locator('#checkVirtualBackup').click();
  await page.waitForFunction(()=>el('virtualBackupCheck').textContent.includes('geprüft.'));
  const beforeVirtualCheck=packets.length;
  await page.selectOption('#uiLanguage','en');
  assert.match(await page.locator('#virtualBackupCheck').innerText(),/Checked against revision/);
  assert.match(await page.locator('#virtualBackupStatus').innerText(),/Climate sensors.*Restoring pauses operation/);
  assert.equal(await page.locator('#virtualBackupFile').evaluate(input=>input.files[0].name),'klima.json');
  await page.selectOption('#uiLanguage','de');
  d.equipment_revision++;
  await refreshFixture();
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  assert(await page.locator('#restoreVirtualBackup').isDisabled());
  await page.evaluate(()=>importVirtualSensors());
  await chooseVirtual(virtualBackup);
  await page.locator('#checkVirtualBackup').click();
  await page.waitForFunction(()=>el('virtualBackupCheck').textContent.includes('geprüft.'));
  assert.equal(packets.length,beforeVirtualCheck);
  statusUnavailable=true;
  await refreshFixture();
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  statusUnavailable=false;
  await refreshFixture();
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  await page.waitForFunction(()=>!el('restoreVirtualBackup').disabled);
  d.virtual_sensors.revision++;
  await refreshFixture();
  assert(await page.locator('#restoreVirtualBackup').isDisabled());
  await chooseVirtual(virtualBackup);
  await page.waitForFunction(()=>!el('restoreVirtualBackup').disabled);
  await page.locator('#restoreVirtualBackup').click();
  await idle();
  assert.equal(packets.at(-1).cmd,'restore_virtual_sensors');
  assert.equal(packets.at(-1).boot_session_id,d.boot_session_id);
  assert.equal(packets.at(-1).expected_dependency_revision,d.equipment_revision);
  assert.equal(d.virtual_sensors.items[0].name,'Nord');
  assert.equal(d.rest_mode.enabled,true);
  assert((await page.locator('#virtualBackupStatus').innerText()).includes('pausiert'));
  const stepFile=page.locator('#settingFile'),applySetting=page.locator('#applySetting');
  const setting={format:'grova-restore-setting',version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,
   expected_revision:d.equipment_revision,expected_dependency_revision:d.virtual_sensors.revision,
   scope:'history_limit',expected:'monthly',value:'weekly'};
  await page.locator('#nav-settings').click();
  await page.locator('#settingReview summary').click();
  const chooseSetting=async change=>{
   await stepFile.setInputFiles({name:'step.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify({...setting,...change}))});
   await page.waitForFunction(()=>!!el('settingReviewText').textContent);
  };
  const beforeSteps=packets.length;
  for(const [scope,expected,value] of [
   ['climate_targets',d.targets,{temperature_c:24,humidity_pct:67}],
   ['climate_inputs',{mode:'auto'},{mode:'fixed',temperature_source:'SHT4x@ch0/0x44',humidity_source:'SHT4x@ch1/0x44'}],
   ['display_geometry',d.display,{controller:'SH1107',offset:127,rotation:3}],
   ['saved_ota_hostname_prefix',d.ota_hostname_prefix,'pending'],
   ['schedule_timezone',d.schedule_timezone,'UTC'],
   ['rtc_enabled',d.rtc.enabled,!d.rtc.enabled]]){
   await chooseSetting({scope,expected,value});
   assert(await applySetting.isEnabled(),scope);
  }
  for(const change of [{scope:'set_rest_mode'},{expected:'daily'},{value:'unknown'},{cmd:'set_targets'},
   {cube_id:'different'},{boot_session_id:'other'},{expected_dependency_revision:0},{expected_revision:null},
   {scope:'rtc_enabled',expected:1,value:false},{scope:'history_limit',value:'monthly'}]){
   await chooseSetting(change);
   assert(await applySetting.isDisabled());
  }
  await chooseSetting({});
  assert(await applySetting.isEnabled());
  assert.match(await page.locator('#settingReviewText').innerText(),/monthly.*weekly.*verloren/);
  await page.selectOption('#uiLanguage','en');
  assert.match(await page.locator('#settingReviewText').innerText(),/Retention period.*monthly.*weekly.*will be lost/);
  assert.equal(await stepFile.evaluate(input=>input.files[0].name),'step.json');
  let stepPrompt='';
  page.once('dialog',dialog=>{stepPrompt=dialog.message();return dialog.dismiss();});
  await applySetting.click();
  assert.match(stepPrompt,/will be lost.*\nSave only this setting/);
  assert.equal(packets.length,beforeSteps);
  d.history_retention.limit='daily';
  await refreshFixture();
  assert(await applySetting.isDisabled());
  assert.match(await page.locator('#settingReviewText').innerText(),/State changed/);
  await page.selectOption('#uiLanguage','de');
  assert.match(await page.locator('#settingReviewText').innerText(),/Stand geändert/);
  d.history_retention.limit='monthly';
  await refreshFixture();
  assert(await applySetting.isDisabled());
  await chooseSetting({});
  page.once('dialog',dialog=>dialog.dismiss());
  await applySetting.click();
  assert.equal(packets.length,beforeSteps);
  page.once('dialog',dialog=>dialog.accept());
  await applySetting.click();
  await idle();
  assert.equal(packets.length,beforeSteps+1);
  assert.deepEqual(packets.at(-1),{cmd:'restore_setting',confirm:true,scope:setting.scope,
   expected:setting.expected,value:setting.value,expected_revision:d.equipment_revision,
   expected_dependency_revision:d.virtual_sensors.revision,boot_session_id:d.boot_session_id});
  assert(await applySetting.isDisabled());
  await page.locator('#settingReview summary').click();
  d.rest_mode.enabled=false;
  await refreshFixture();
  assert(await stepFile.isDisabled());
  const selectProfile=async()=>{
   await profileFile.setInputFiles([]);
   const configured=structuredClone(profileFixture);
   configured.automation.exhaust_fan.rules[0].target=profileTarget;
   await profileFile.setInputFiles(profileInput('trial.json',Buffer.from(JSON.stringify(configured))));
   await page.locator('#profile-role-air_temperature').selectOption('SHT4x@ch0/0x44');
   await page.locator('#profile-role-exhaust_fan').selectOption('5');
  };
  for(const fault of [
   r=>delete r.sensor_roles.air_temperature,
   r=>r.sensor_roles.air_temperature.quantity='light.lux',
   r=>r.device_roles.exhaust_fan.required=false,
   r=>r.device_roles.exhaust_fan.candidates[0].slot=7,
   r=>r.device_roles.exhaust_fan.candidates.push(r.device_roles.exhaust_fan.candidates[0])]){
   alterRoles=fault;
   await profileFile.setInputFiles([]);
   await profileFile.setInputFiles(profilePath);
   await page.waitForFunction(()=>el('applicationProfileStatus').textContent.includes('Rollen konnten nicht geprüft'));
   assert(await page.locator('#applicationProfileBindings').isHidden());
  }
  alterRoles=null;
  const priorItems=d.virtual_sensors.items;
  profileSource='virtual/1312111017161514/2';
  profileSignal='climate.humidity_difference_pp';
  d.virtual_sensors.items=[{...zone(2),source:profileSource,signals:[
   {id:'climate.dew_point_c',unit:'C',quality:'OK',value:10},
   {id:profileSignal,unit:'pp',quality:'OK',value:-3}]}];
  await refreshFixture();
  const climateProfile=structuredClone(profileFixture);
  climateProfile.sensor_roles.air_temperature={label:'Differenz',quantity:profileSignal,required:true};
  await profileFile.setInputFiles(profileInput('climate.json',Buffer.from(JSON.stringify(climateProfile))));
  await page.locator('#profile-role-air_temperature').selectOption(profileSource);
  await page.locator('#profile-role-exhaust_fan').selectOption('5');
  await page.locator('#applicationProfileValidate').click();
  await page.getByText('Geplante Änderungen',{exact:true}).waitFor();
  assert.match(await profilePanel.innerText(),/Zone 2.*Sollwert 25 Prozentpunkte/s);
  await page.selectOption('#uiLanguage','en');
  assert.match(await profilePanel.innerText(),/Zone 2.*Target 25 percentage points/s);
  await page.selectOption('#uiLanguage','de');
  profileSource='SHT4x@ch0/0x44';
  profileSignal='climate.temperature_c';
  d.virtual_sensors.items=priorItems;
  await refreshFixture();
  await selectProfile();
  const applyProfile=page.getByRole('button',{name:'Pausiert übernehmen',exact:true});
  const reviewProfile=async()=>{
   await page.locator('#applicationProfileValidate').click();
   await applyProfile.waitFor();
  };
  const beforeApply=packets.length;
  for(const fault of [
   p=>p.changes.length=0,p=>p.changes.push(p.changes[0]),(p,c)=>c.role='other',(p,c)=>c.slot=6,
   (p,c)=>c.rule_count=2,(p,c)=>c.name='Other',(p,c)=>c.zone='unexpected',
   p=>p.configuration.fan_ports[0].mode='manual',p=>p.configuration.fan_ports[0].automation.fallback_percent=100,
   (p,c,r)=>r.source='SHT4x@ch1/0x44',(p,c,r)=>r.signal='light.lux',(p,c,r)=>r.target++,
   (p,c,r)=>r.direction='raise',(p,c,r)=>r.band++,(p,c,r)=>r.hysteresis++,(p,c,r)=>r.delay_s++,
   (p,c,r)=>r.unreviewed=true]){
   alterReview=fault;
   await page.locator('#applicationProfileValidate').click();
   await page.getByText('Änderungen konnten nicht geprüft werden.',{exact:true}).waitFor();
   assert.equal(await applyProfile.count(),0);
   assert.equal(packets.length,beforeApply);
  }
  alterReview=null;
  await reviewProfile();
  profileTarget=26;
  await applyProfile.click();
  await page.getByText('Die Vorschau ist nicht mehr aktuell.',{exact:false}).waitFor();
  await page.selectOption('#uiLanguage','en');
  assert.match(await profilePanel.innerText(),/Preview is out of date/);
  await page.selectOption('#uiLanguage','de');
  assert.equal(packets.length,beforeApply);
  assert.equal(d.rest_mode.enabled,false);
  await selectProfile();
  await reviewProfile();
  backupUnavailable=true;
  await applyProfile.click();
  await page.getByText('Die aktuelle Gerätekonfiguration konnte nicht gesichert werden.').waitFor();
  assert.equal(packets.length,beforeApply);
  assert.equal(d.rest_mode.enabled,false);
  backupUnavailable=false;
  const revision=d.equipment_revision;
  const replacement={...profileFixture,id:'replacement-profile',name:'Ersatzprofil'};
  const replacementFile=profileInput('replacement.json',Buffer.from(JSON.stringify(replacement)));
  const importDownloads=[];
  page.on('download',download=>importDownloads.push(download.suggestedFilename()));
  const backupUrl='http://grova.test/api/v1/configuration';
  for(const file of [replacementFile,[]]){
   await selectProfile();
   await reviewProfile();
   const {promise:backupPending,resolve:releaseBackup}=Promise.withResolvers();
   await page.route(backupUrl,async route=>{
    await backupPending;
    await route.fallback();
   },{times:1});
   const backupRequested=page.waitForRequest(backupUrl);
   // Retain the handler promise to observe completion after its button is removed.
   const attempt=await applyProfile.evaluateHandle(button=>({finished:button.onclick()}));
   try{
    await backupRequested;
    await profileFile.setInputFiles(file);
    if(file===replacementFile)await page.getByRole('heading',{name:'Ersatzprofil',exact:true}).waitFor();
    else await page.waitForFunction(()=>el('applicationProfileStatus').textContent==='Noch kein Profil ausgewählt.');
   }finally{releaseBackup();}
   await attempt.evaluate(({finished})=>finished);
   await attempt.dispose();
   assert.equal(packets.length,beforeApply,'A canceled profile import must not send a control command');
   assert.equal(d.equipment_revision,revision);
   assert.equal(d.rest_mode.enabled,false);
   assert.equal(await applyProfile.count(),0);
   if(file===replacementFile)assert(await page.getByRole('heading',{name:'Ersatzprofil',exact:true}).isVisible());
   else assert.equal(await page.locator('#applicationProfileStatus').innerText(),'Noch kein Profil ausgewählt.');
   assert.deepEqual(importDownloads,[]);
  }
  await selectProfile();
  await reviewProfile();
  const importBackupName='grova-geraete-vor-profilimport.json';
  await page.evaluate(()=>{window.suppressStatusPoll=true;});
  await idle();
  writeMode='reject';
  const [beforeRejectedImport]=await Promise.all([page.waitForEvent('download'),applyProfile.click()]);
  assert.equal(beforeRejectedImport.suggestedFilename(),importBackupName);
  await page.locator('#applicationProfileBindings').getByText('Profil konnte nicht gespeichert werden.',{exact:true}).waitFor();
  await idle();
  assert.equal(packets.length,beforeApply+1);
  assert.equal(packets.at(-1).cmd,'configure_equipment');
  assert.equal(d.equipment_revision,revision);
  assert.equal(await page.locator('#operationState').getAttribute('data-paused'),'true');
  assert.equal(await applyProfile.count(),0);
  await page.evaluate(()=>{window.suppressStatusPoll=false;});
  writeMode='';
  await reviewProfile();
  const [beforeProfileImport]=await Promise.all([page.waitForEvent('download'),applyProfile.click()]);
  assert.equal(beforeProfileImport.suggestedFilename(),importBackupName);
  assert.deepEqual(importDownloads,[importBackupName,importBackupName]);
  const preImportBackup=JSON.parse(fs.readFileSync(await beforeProfileImport.path(),'utf8'));
  assert.equal(preImportBackup.configuration.revision,revision);
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.startsWith('Profil übernommen.'));
  await idle();
  assert.equal(packets.length,beforeApply+2);
  assert.equal(packets.at(-1).cmd,'configure_equipment');
  assert.equal(packets.at(-1).pause_before_save,true);
  assert.equal(d.fan_ports[0].automation.rules[0].target,26);
  assert.equal(d.rest_mode.enabled,true);
  assert.equal(d.equipment_revision,revision+1);
  for(const mode of ['drop-ack','drop-before-save']){
   profileTarget++;
   await selectProfile();
   await page.evaluate(()=>{window.suppressStatusPoll=true;});
   await idle();
   const previousRevision=d.equipment_revision,previousWrites=packets.length;
   await reviewProfile();
   const changed=mode==='drop-ack';
   const {promise:staleStatusReady,resolve:markStaleStatusReady}=Promise.withResolvers();
   const {promise:holdStaleStatus,resolve:releaseStaleStatus}=Promise.withResolvers();
   let staleRefresh;
   if(changed){
    await page.route(url=>url.pathname==='/api/v1/status',async route=>{
     const snapshot=structuredClone(d);
     markStaleStatusReady();
     await holdStaleStatus;
     await route.fulfill({json:snapshot});
    },{times:1});
    staleRefresh=await page.evaluateHandle(()=>({finished:refresh()}));
    await staleStatusReady;
   }
   writeMode=mode;
   statusUnavailable=true;
   const status=page.locator('#applicationProfileStatus');
   try{
    const [backupBeforeLostReply]=await Promise.all([page.waitForEvent('download'),applyProfile.click()]);
    assert.equal(backupBeforeLostReply.suggestedFilename(),importBackupName);
    await page.waitForFunction(()=>el('applicationProfileStatus').textContent==='Antwort fehlt. Gerätestand wird neu abgefragt.',null,{timeout:7000});
   }finally{
    releaseStaleStatus();
   }
   if(staleRefresh){
    await staleRefresh.evaluate(({finished})=>finished);
    await staleRefresh.dispose();
    assert.equal(await page.evaluate(()=>state.equipment_revision),previousRevision);
    assert.equal(await status.innerText(),'Antwort fehlt. Gerätestand wird neu abgefragt.');
   }
   await refreshFixture();
   assert.equal(await status.innerText(),'Antwort fehlt. Gerätestand wird neu abgefragt.');
   assert.equal(await applyProfile.count(),0);
   assert.equal(packets.length,previousWrites+1);
   assert.equal(packets.at(-1).expected_revision,previousRevision);
   assert.equal(packets.at(-1).pause_before_save,true);
   assert.equal(packets.at(-1).start_plans,false);
   assert.equal(d.equipment_revision,previousRevision+Number(changed));
   if(changed)assert.equal(d.fan_ports[0].automation.rules[0].target,profileTarget);
   writeMode='';
   statusUnavailable=false;
   await page.evaluate(()=>{window.suppressStatusPoll=false;});
   await page.waitForFunction(({revision,changed})=>{
    const text=el('applicationProfileStatus').textContent;
    return text.includes((changed?'Neue Geräterevision ':'Unveränderte Geräterevision ')+revision+'.');
   },{revision:d.equipment_revision,changed});
   assert.equal(await page.locator('#operationState').getAttribute('data-paused'),'true');
   assert.equal(await applyProfile.count(),0);
   assert.equal(packets.length,previousWrites+1);
  }
  await page.setViewportSize({width:390,height:900});
  const beforeOnboarding=packets.length, onboardingRevision=d.equipment_revision;
  await page.goto('http://grova.test/#onboarding');
  await page.locator('#onboardingProfile').click();
  profileTarget=25;
  await profileFile.setInputFiles(profilePath);
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.includes('2 Pflichtrollen warten'));
  assert.equal(await applyProfile.count(),0);
  assert.equal(packets.length,beforeOnboarding);
  await page.locator('#profile-role-air_temperature').selectOption('SHT4x@ch0/0x44');
  await page.locator('#profile-role-exhaust_fan').selectOption('5');
  await reviewProfile();
  const [onboardingBackup]=await Promise.all([page.waitForEvent('download'),applyProfile.click()]);
  const previous=JSON.parse(fs.readFileSync(await onboardingBackup.path(),'utf8'));
  assert.equal(previous.configuration.revision,onboardingRevision);
  await page.waitForFunction(()=>el('applicationProfileStatus').textContent.startsWith('Profil übernommen.'));
  await idle();
  assert.deepEqual(packets.slice(beforeOnboarding).map(packet=>packet.cmd),['configure_equipment']);
  assert.equal(packets.at(-1).start_plans,false);
  assert.equal(d.rest_mode.enabled,true);
  await page.evaluate(()=>showView('overview'));
  await page.locator('#onboardingReview').click();
  await page.locator('#resumeDialog button[value="cancel"]').click();
  assert.equal(packets.length,beforeOnboarding+1);
  await page.locator('#onboardingReview').click();
  await page.locator('#confirmResume').click();
  await page.waitForFunction(()=>state?.rest_mode?.enabled===false);
  assert.equal(packets.length,beforeOnboarding+2);
  assert.equal(packets.at(-1).cmd,'set_rest_mode');
  assert.equal(packets.at(-1).enabled,false);
  await page.evaluate(()=>showView('settings'));
  const panel=page.locator('#resetPanel'),scope=panel.getByRole('combobox',{name:'Bereich auswählen'});
  const beforeSelection=packets.length;
  await panel.locator('summary').click();
  assert.equal(await scope.inputValue(),'');
  assert.equal(await panel.locator('button:visible').count(),0);
  async function selectScope(value,button){
   await scope.selectOption(value);
   assert.equal(await panel.locator('button:visible').count(),1);
   assert(await panel.locator('#'+button).isVisible());
  }
  await selectScope('equipment','resetEquipment');
  assert(await panel.locator('#resetEquipment').isDisabled());
  await selectScope('targets','resetTargets');
  assert(await panel.locator('#resetTargets').isDisabled());
  await selectScope('layout','resetSystemDashboard');
  const resetLayout=panel.locator('#resetSystemDashboard');
  assert(await resetLayout.isEnabled());
  page.once('dialog',dialog=>dialog.dismiss());
  await resetLayout.click();
  assert.equal(packets.length,beforeSelection);
  page.once('dialog',dialog=>dialog.accept());
  await resetLayout.click();
  await page.waitForFunction(()=>el('resetLayoutStatus').textContent.includes('zurückgesetzt'));
  await idle();
  assert.deepEqual(packets.slice(beforeSelection),[{cmd:'reset_dashboard_layout',boot_session_id:d.boot_session_id,
   expected_layout_revision:7,confirm:true}]);
  assert.equal(d.rest_mode.enabled,false);
  await selectScope('sensors','resetVirtualSensors');
  const resetVirtual=page.locator('#resetVirtualSensors');
  assert(await resetVirtual.isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  await resetVirtual.waitFor();
  d.virtual_sensors.reset_available=false;
  await refreshFixture();
  assert(await resetVirtual.isDisabled());
  d.virtual_sensors.reset_available=true;
  d.virtual_sensors.items[0].rule_input_locks={margin:false};
  await refreshFixture();
  assert(await resetVirtual.isDisabled());
  delete d.virtual_sensors.items[0].rule_input_locks;
  await refreshFixture();
  d.targets={temperature_c:25,humidity_pct:61};
  await refreshFixture();
  await selectScope('targets','resetTargets');
  const resetTargetsButton=page.locator('#resetTargets'), beforeTargets=packets.length;
  await page.selectOption('#uiLanguage','en');
  assert.equal(await page.locator('#resetScope').inputValue(),'targets');
  assert.equal(await resetTargetsButton.innerText(),'Reset climate targets');
  let resetPrompt='';
  page.once('dialog',dialog=>{resetPrompt=dialog.message();return dialog.dismiss();});
  await resetTargetsButton.click();
  assert.match(resetPrompt,/Reset only the climate targets.*23 °C.*65 %/);
  await page.selectOption('#uiLanguage','de');
  assert.equal(packets.length,beforeTargets);
  page.once('dialog',dialog=>dialog.accept());
  await resetTargetsButton.click();
  await idle();
  assert.deepEqual(packets.slice(beforeTargets),[{cmd:'reset_climate_targets',confirm:true,boot_session_id:d.boot_session_id,
   expected_targets:{temperature_c:25,humidity_pct:61}}]);
  await selectScope('sensors','resetVirtualSensors');
  const beforeReset=packets.length, resetRevision=d.virtual_sensors.revision;
  page.once('dialog',dialog=>dialog.dismiss());
  await resetVirtual.click();
  assert.equal(packets.length,beforeReset);
  page.once('dialog',dialog=>dialog.accept());
  await resetVirtual.click();
  await page.waitForFunction(()=>el('virtualBackupStatus').textContent.includes('zurückgesetzt'));
  await idle();
  assert.deepEqual(packets.slice(beforeReset),[{cmd:'reset_virtual_sensors',confirm:true,boot_session_id:d.boot_session_id,expected_revision:resetRevision}]);
  assert(await resetVirtual.isDisabled());
  d.virtual_sensors.settings_ok=false;
  await refreshFixture();
  assert(await page.locator('#downloadVirtualBackup').isDisabled());
  d.virtual_sensors.write_unverified=true;
  await refreshFixture();
  assert(await page.locator('#virtualWriteHint').isVisible());
  assert(await page.locator('#downloadVirtualBackup').isEnabled());
  assert(await page.locator('#addNamedClimate').isEnabled());
  assert(await resetVirtual.isEnabled());
  page.once('dialog',dialog=>dialog.accept());
  await resetVirtual.click();
  await idle();
  assert.deepEqual(packets.at(-1),{cmd:'reset_virtual_sensors',confirm:true,boot_session_id:d.boot_session_id,expected_revision:resetRevision+1});
  assert(await resetVirtual.isDisabled()&&await page.locator('#virtualWriteHint').isHidden());
  const clear=page.locator('#resetEquipment'),beforeClear=packets.length;
  const assignments=structuredClone(d.fan_ports);
  const clearRevision=d.equipment_revision;
  await selectScope('equipment','resetEquipment');
  assert(await clear.isEnabled());
  for(const field of ['pause_save_failed','schedule_resume_pending','schedule_run_enabled']){
   d[field]=true;await refreshFixture();assert(await clear.isDisabled());d[field]=false;
  }
  d.rest_mode.enabled=false;await refreshFixture();assert(await clear.isDisabled());
  d.rest_mode.enabled=true;await refreshFixture();
  await page.evaluate(()=>markEquipmentDirty());assert(await clear.isDisabled());
  await page.evaluate(()=>buildEquipmentEditor(state));
  page.once('dialog',dialog=>dialog.dismiss());
  await clear.click();
  assert.equal(packets.length,beforeClear);
  writeMode='reject';
  page.once('dialog',dialog=>dialog.accept());
  await clear.click();await idle();
  assert.deepEqual(d.fan_ports,assignments);
  assert.equal(d.equipment_revision,clearRevision);
  writeMode='drop-ack';
  page.once('dialog',dialog=>dialog.accept());
  await clear.click();await page.waitForFunction(()=>!busy);writeMode='';
  await refreshFixture();await idle();
  assert.equal(d.equipment_revision,clearRevision+1);
  assert.equal(packets.length,beforeClear+2);
  assert(d.rest_mode.enabled&&await clear.isDisabled());
  // Hold both the old poll and the automatic readback. Only a GET started
  // after the reset acknowledgement can confirm the resulting revision.
  await page.evaluate(()=>{window.suppressStatusPoll=true;});
  await idle();
  d.fan_ports=assignments;d.equipment_revision++;
  await refreshFixture();await idle();
  const beforeOverlap=d.equipment_revision;
  const stale=Promise.withResolvers(),fresh=Promise.withResolvers();
  const replies=[stale,fresh];
  const isStatus=request=>new URL(request.url()).pathname==='/api/v1/status';
  await page.route(url=>url.pathname==='/api/v1/status',async route=>{
   const snapshot=structuredClone(d);
   await replies.shift().promise;
   await route.fulfill({json:snapshot});
  },{times:2});
  const pollStarted=page.waitForRequest(isStatus);
  const oldPoll=await page.evaluateHandle(()=>({finished:refresh()}));
  try{
   await pollStarted;
   page.once('dialog',dialog=>dialog.accept());
   await clear.click();
   await page.waitForFunction(()=>busy&&el('message').textContent===uiText('cmdSaved'));
   assert.equal(d.equipment_revision,beforeOverlap+1);
   assert.equal(packets.length,beforeClear+3);
   const readback=page.waitForRequest(isStatus);
   stale.resolve();
   await oldPoll.evaluate(({finished})=>finished);
   await readback;
   assert.equal(await page.evaluate(()=>state.equipment_revision),beforeOverlap);
   assert.doesNotMatch(await page.locator('#message').textContent(),/Gerätebelegung zurückgesetzt/);
  }finally{
   stale.resolve();
   fresh.resolve();
   await oldPoll.dispose();
  }
  await idle();
  assert.equal(await page.evaluate(()=>state.equipment_revision),beforeOverlap+1);
  assert.match(await page.locator('#message').textContent(),/Gerätebelegung zurückgesetzt/);
  assert(await clear.isDisabled()&&d.rest_mode.enabled);
  d.fan_ports=assignments;d.equipment_revision++;
  await refreshFixture();await idle();
  page.once('dialog',dialog=>dialog.accept());
  await clear.click();await idle();
  assert.equal(packets.length,beforeClear+4);
  assert(await clear.isDisabled()&&d.rest_mode.enabled);
  assert.match(await page.locator('#message').textContent(),/Gerätebelegung zurückgesetzt/);
  await page.evaluate(()=>{window.suppressStatusPoll=false;});
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  const afterResets=packets.length;
  d.boot_session_id='0011223344556677';
  await refreshFixture();await idle();
  assert.equal(await scope.inputValue(),'');
  assert.equal(await panel.locator('button:visible').count(),0);
  assert.equal(packets.length,afterResets);
  assert.deepEqual(errors,[]);console.log('Backup UI passed: secret-free JSON download, validated preview, canceled and backed-up paused profile import, explicit paused restore, live revision guard, failed write, lost ACK without replay, four separate reset scopes and mobile');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
