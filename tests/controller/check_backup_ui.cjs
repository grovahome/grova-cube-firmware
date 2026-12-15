// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 let profileRequests=0,compatibleProfile=false,profileTarget=25,backupUnavailable=false,statusUnavailable=false;
 const profilePath='profiles/examples/temperature-ventilation.json';
 const rawProfile=fs.readFileSync(profilePath,'utf8'),profileFixture=JSON.parse(rawProfile);
 const metadata=Object.fromEntries(['id','version','name','category','author','license'].map(key=>[key,profileFixture[key]]));
 let catalogMode='unavailable',catalogPreview=false,catalogRequests=0;
 let writeMode='';const backup={format:'grova-core-equipment',version:1,hardware_profile:d.hardware_profile,firmware_version:'test',configuration:{schema:1,revision:17,equipment:[{id:'dev1',profile:'light_switch',name:'Regallicht',output:'OUT12_1',voltage:12,mode:'scheduled',plan:{enabled:true,slots:[{start_minute:480,end_minute:1200,percent:100}]}}],fan_ports:d.fan_ports}};
 d.virtual_sensors={settings_ok:true,backup_restore_available:true,reset_available:true,revision:2,capacity:8,items:[]};
 const virtualBackup={format:'grova-virtual-climate',version:1,controller:d.cube_id.slice('grova-core-'.length),
  next_id:2,items:[{id:1,name:'Nord',temperature_source:'SHT4x@ch0/0x44',humidity_source:'SHT4x@ch1/0x44'}]};
 const html=fs.readFileSync('src/controller/page.h','utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950}});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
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
     expected_revision:payload.expected_revision,boot_session_id:d.boot_session_id}});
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
     if(catalogMode==='incompatible')return route.fulfill({status:422,json:{message:'Firmware inkompatibel'}});
    }
    return route.fulfill({json:{equipment_revision:d.equipment_revision,sensor_roles:{
     air_temperature:{required:true,candidates:[{source:'SHT4x@ch0/0x44',quality:'OK'}]}
    },device_roles:{exhaust_fan:{required:true,zone:req.postDataJSON().zones?'north':undefined,candidates:compatibleProfile?[{slot:5,name:'Abluft'}]:[]}}}});
   }
   if(req.url().endsWith('/api/v1/profiles/import/preview')){
    assert.equal(req.method(),'POST');
    const payload=req.postDataJSON();
    assert.deepEqual(payload.sensor_bindings,{air_temperature:'SHT4x@ch0/0x44'});
    assert.deepEqual(payload.device_bindings,{exhaust_fan:5});
    assert.equal(payload.expected_revision,d.equipment_revision);
    return route.fulfill({json:{equipment_revision:d.equipment_revision,
     changes:[{role:'exhaust_fan',slot:5,name:'Abluft',rule_count:1}],
     configuration:{equipment:d.equipment,fan_ports:[{
      enabled:true,name:'Abluft',mode:'automatic',plan:{enabled:false,slots:[]},
      automation:{fallback_percent:0,rules:[
       {source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',target:profileTarget,direction:'lower'}
      ]}
     },d.fan_ports[1]]}}});
   }
   if(req.url().endsWith('/api/v1/virtual-sensors/configuration'))return route.fulfill({json:virtualBackup});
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
  const validUtf8=Buffer.from(JSON.stringify({...profileFixture,name:unicodeName,schema_version:2,overview:{"widget.schedule":false},phases:[{id:"observe",minimum_active_s:60}],zones:{north:{devices:["exhaust_fan"],sensors:["air_temperature"]}}}));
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
  const applyView=page.getByRole('button',{name:'Profilansicht in diesem Browser übernehmen'});
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.schedule')),false);
  await applyView.click();
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.schedule')),true);
  assert.equal(await page.evaluate(()=>hiddenOverviewSignals.has('widget.climate')),false);
  assert.equal(await page.evaluate(()=>JSON.parse(localStorage.getItem(dashboardCardsStorageKey(state.cube_id)))
    .hidden.includes('widget.schedule')),true);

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
  assert.match(await page.locator('#applicationProfileBindings').innerText(),/Abluft.*Temperatur.*Sollwert 25/s);
  const [profileBackup]=await Promise.all([page.waitForEvent('download'),
   page.getByRole('button',{name:'Aktuelle Konfiguration sichern',exact:true}).click()]);
  const savedBeforeProfile=JSON.parse(fs.readFileSync(await profileBackup.path(),'utf8'));
  assert.equal(savedBeforeProfile.format,'grova-core-equipment');
  assert.equal(packets.length,0);
  const choose=async value=>{await page.locator('#backupFile').setInputFiles({name:'grova-backup.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(value))});await page.waitForFunction(()=>!el('backupPreview').textContent.startsWith('Sicherung wird geprüft'));};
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
  await choose({...policyBackup,configuration:{...policyBackup.configuration,schema:9}});
  assert.equal(await page.evaluate(()=>backupDraft),null);
  const missing='virtual/000000000000/777';
  const fanWithRule={...backup.configuration.fan_ports[0],enabled:true,mode:'automatic',
   automation:{fallback_percent:25,rules:[{source:missing,signal:'climate.air_vpd_kpa',target:1.5,direction:'lower',band:1}]}};
  await choose({...backup,configuration:{...backup.configuration,fan_ports:[fanWithRule,backup.configuration.fan_ports[1]]}});
  await page.route('**/configuration/restore/preview',route=>route.fulfill({status:400,json:{
   valid:false,scope:'equipment',error:'RESTORE_PREVIEW_INVALID',
   message:'Virtueller Sensor fehlt: virtual/000000000000/777. Zuerst die virtuellen Sensoren wiederherstellen, danach die Geräte und Regeln erneut prüfen.'
  }}),{times:1});
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('virtual/000000000000/777'));
  assert.match(await page.locator('#equipmentBackupCheck').innerText(),/virtuellen Sensoren wiederherstellen.*erneut prüfen/);
  assert.equal(packets.length,0);
  await choose(backup);
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('geprüft.'));
  d.virtual_sensors.revision++;
  await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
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
   await page.evaluate(()=>refresh());
  }finally{release.resolve();}
  await page.waitForFunction(()=>!el('checkEquipmentBackup').disabled);
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
  await page.locator('#checkEquipmentBackup').click();
  await page.waitForFunction(()=>el('equipmentBackupCheck').textContent.includes('geprüft.'));
  d.boot_session_id='fedcba9876543210';
  await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#equipmentBackupCheck').innerText(),'');
  assert.equal(packets.length,0);
  assert((await page.locator('#backupPreview').innerText()).includes('1 Geräte'));await page.locator('#backupDetails summary').click();assert((await page.locator('#backupItems').innerText()).includes('Regallicht'));assert.equal(await page.locator('#restoreConfiguration').isDisabled(),false);
  d.rest_mode.enabled=false;await page.evaluate(()=>refresh());await page.locator('#restoreConfiguration').click();await idle();assert.equal(packets.length,1);assert.equal(packets[0].cmd,'restore_equipment');assert.equal(packets[0].expected_revision,0);assert.equal(d.rest_mode.enabled,true);assert.equal(d.equipment[0].applied_percent,0);assert((await page.locator('#backupPreview').innerText()).includes('Wiederhergestellt'));assert.match(await page.locator('#applicationProfileStatus').innerText(),/Gerätestand hat sich geändert/);assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);
  await choose(backup);d.equipment_revision++;await page.evaluate(()=>refresh());assert.equal(await page.locator('#restoreConfiguration').isDisabled(),true);await page.evaluate(()=>restoreConfiguration());assert.equal(packets.length,1);
  await choose(backup);writeMode='reject';const name=d.equipment[0].name;await page.locator('#restoreConfiguration').click();await idle();assert.equal(d.equipment[0].name,name);assert((await page.locator('#message').innerText()).includes('fehlgeschlagen'));assert.equal(await page.locator('#restoreConfiguration').isDisabled(),false);
  writeMode='drop-ack';await page.locator('#restoreConfiguration').click();await page.waitForFunction(()=>!busy);writeMode='';await page.evaluate(()=>refresh());assert.equal(packets.filter(p=>p.cmd==='restore_equipment').length,3);assert.equal(d.rest_mode.enabled,true);assert.equal(await page.evaluate(()=>pendingEquipment),null);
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
  await chooseVirtual(virtualBackup);
  await page.locator('#checkVirtualBackup').click();
  await page.waitForFunction(()=>el('virtualBackupCheck').textContent.includes('geprüft.'));
  const beforeVirtualCheck=packets.length;
  d.equipment_revision++;
  await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  await page.locator('#checkVirtualBackup').click();
  await page.waitForFunction(()=>el('virtualBackupCheck').textContent.includes('geprüft.'));
  assert.equal(packets.length,beforeVirtualCheck);
  statusUnavailable=true;
  await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  statusUnavailable=false;
  await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#virtualBackupCheck').innerText(),'');
  await page.waitForFunction(()=>!el('restoreVirtualBackup').disabled);
  d.virtual_sensors.revision++;
  await page.evaluate(()=>refresh());
  assert(await page.locator('#restoreVirtualBackup').isDisabled());
  await chooseVirtual(virtualBackup);
  await page.waitForFunction(()=>!el('restoreVirtualBackup').disabled);
  await page.locator('#restoreVirtualBackup').click();
  await idle();
  assert.equal(packets.at(-1).cmd,'restore_virtual_sensors');
  assert.equal(d.virtual_sensors.items[0].name,'Nord');
  assert.equal(d.rest_mode.enabled,true);
  assert((await page.locator('#virtualBackupStatus').innerText()).includes('pausiert'));
  d.rest_mode.enabled=false;
  await page.evaluate(()=>refresh());
  const selectProfile=async()=>{
   await profileFile.setInputFiles([]);
   await profileFile.setInputFiles(profilePath);
   await page.locator('#profile-role-air_temperature').selectOption('SHT4x@ch0/0x44');
   await page.locator('#profile-role-exhaust_fan').selectOption('5');
  };
  await selectProfile();
  const applyProfile=page.getByRole('button',{name:'Pausiert übernehmen',exact:true});
  const reviewProfile=async()=>{
   await page.locator('#applicationProfileValidate').click();
   await applyProfile.waitFor();
  };
  const beforeApply=packets.length;
  await reviewProfile();
  profileTarget=26;
  await applyProfile.click();
  await page.getByText('Die Vorschau ist nicht mehr aktuell.',{exact:false}).waitFor();
  assert.equal(packets.length,beforeApply);
  assert.equal(d.rest_mode.enabled,false);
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
   await selectProfile();
   await page.evaluate(()=>{window.suppressStatusPoll=true;});
   await idle();
   const previousRevision=d.equipment_revision,previousWrites=packets.length;
   profileTarget++;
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
   await page.evaluate(()=>refresh());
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
  await page.evaluate(()=>refresh());
  await resetVirtual.waitFor();
  d.virtual_sensors.reset_available=false;
  await page.evaluate(()=>refresh());
  assert(await resetVirtual.isDisabled());
  d.virtual_sensors.reset_available=true;
  d.virtual_sensors.items[0].rule_input_locks={margin:false};
  await page.evaluate(()=>refresh());
  assert(await resetVirtual.isDisabled());
  delete d.virtual_sensors.items[0].rule_input_locks;
  await page.evaluate(()=>refresh());
  d.targets={temperature_c:25,humidity_pct:61};
  await page.evaluate(()=>refresh());
  await selectScope('targets','resetTargets');
  const resetTargetsButton=page.locator('#resetTargets'), beforeTargets=packets.length;
  page.once('dialog',dialog=>dialog.dismiss());
  await resetTargetsButton.click();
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
  await page.evaluate(()=>refresh());
  assert(await page.locator('#downloadVirtualBackup').isDisabled());
  d.virtual_sensors.write_unverified=true;
  await page.evaluate(()=>refresh());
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
   d[field]=true;await page.evaluate(()=>refresh());assert(await clear.isDisabled());d[field]=false;
  }
  d.rest_mode.enabled=false;await page.evaluate(()=>refresh());assert(await clear.isDisabled());
  d.rest_mode.enabled=true;await page.evaluate(()=>refresh());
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
  await page.evaluate(()=>refresh());await idle();
  assert.equal(d.equipment_revision,clearRevision+1);
  assert.equal(packets.length,beforeClear+2);
  assert(d.rest_mode.enabled&&await clear.isDisabled());
  d.fan_ports=assignments;d.equipment_revision++;
  await page.evaluate(()=>refresh());await idle();
  page.once('dialog',dialog=>dialog.accept());
  await clear.click();await idle();
  assert.equal(packets.length,beforeClear+3);
  assert(await clear.isDisabled()&&d.rest_mode.enabled);
  assert.match(await page.locator('#message').textContent(),/Gerätebelegung zurückgesetzt/);
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  const afterResets=packets.length;
  d.boot_session_id='0011223344556677';
  await page.evaluate(()=>refresh());await idle();
  assert.equal(await scope.inputValue(),'');
  assert.equal(await panel.locator('button:visible').count(),0);
  assert.equal(packets.length,afterResets);
  assert.deepEqual(errors,[]);console.log('Backup UI passed: secret-free JSON download, validated preview, canceled and backed-up paused profile import, explicit paused restore, live revision guard, failed write, lost ACK without replay, four separate reset scopes and mobile');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
