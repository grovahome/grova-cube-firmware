// One local envelope for portable configuration. No live status dump or
// replayable commands. Revalidate the target and confirm every write in Pause.
const systemBackup=(()=>{
 const t=studioText,add=studioItem,json=JSON.stringify,same=sameConfiguration;
 const format='grova.system-backup',max=192*1024,fileName='GROVA-System.json';
 const steps=el('systemSteps'),review=el('systemReview'),note=el('systemNote');
 const scopes=['climate_targets','climate_inputs','schedule_timezone','rtc_enabled','display_geometry','history_limit'];
 let plan=null,locked=false;
 const ready=()=>freshSetupStatus()&&canConfigure&&currentRestoreContext(restoreContext());
 const pending=()=>busy||equipmentSaving||pendingEquipment||wizard||equipmentDirty||namedClimateDraft||climateSourcesEdited||dashboardLayoutBusy;
 const stamp=()=>json([restoreContext(),dashboardRole,state.hardware_profile,state.local_records?.sensor_profiles,state.local_records?.sensor_offsets,
  state.virtual_sensors.write_unverified,scopes.map(currentSetting)]);
 const current=p=>p===plan&&!p.stale&&ready()&&p.stamp===stamp();
 const writable=p=>current(p)&&!pending()&&confirmedEquipmentPause(state);
 const size=x=>new TextEncoder().encode(json(x)).length;
 const fail=reason=>{throw Error(reason||uiText('restoreBadFile'));};
 const requireOk=(ok,message)=>{if(!ok)fail(message);};
 function close(){
  plan=null;steps.replaceChildren();review.hidden=true;note.textContent='';el('systemFile').value='';
 }
 function gate(){
  const panel=el('systemBackup');
  if(panel.lang!==uiLanguage){
   panel.lang=uiLanguage;
   el('systemBackupTitle').textContent=t('System sichern und wiederherstellen','Back up and restore system');
   el('systemBackupHint').textContent=t(
    'Geräte, Regeln, Zeiten, Sensoren, Vorlagen und Dashboard in einer Datei. Enthält Namen, Seriennummern und Notizen. Keine Zugangsdaten oder Messverläufe.',
    'Devices, rules, schedules, sensors, templates and dashboard in one file. Includes names, serial numbers and notes. Excludes credentials and history.');
   el('systemExport').textContent=t('System sichern','Back up system');
   el('systemOpen').textContent=t('Sicherung öffnen','Open backup');
   el('systemRefresh').textContent=t('Erneut prüfen','Check again');
   el('systemClose').textContent=t('Vorschau schließen','Close preview');
   if(plan)close();
  }
  const disabled=locked||!ready()||!!pending();
  el('systemExport').disabled=el('systemOpen').disabled=el('systemRefresh').disabled=disabled;
  el('systemClose').disabled=locked;
  if(!plan)return;
  if(!canConfigure||coreChanged||state?.cube_id!==plan.ctx.cube){close();return;}
  if(!current(plan))plan.stale=true;
  const paused=confirmedEquipmentPause(state);
  const hint=plan.stale?uiText('restoreStale')+' '+el('systemRefresh').textContent+'.':
   !paused?uiText('setupPause'):
   t('Zuerst die Sensoren prüfen, dann Geräte und Regeln übernehmen. Jeder Schritt wird einzeln bestätigt. Der Core bleibt in Pause.',
    'Check sensors before restoring devices and rules. Confirm each step separately. The Core stays paused.');
  if(el('systemGuide').textContent!==hint)el('systemGuide').textContent=hint;
  for(const action of steps.querySelectorAll('button'))action.disabled=disabled||plan.stale||!paused;
 }
 function settings(){
  const values={};
  for(const key of scopes){
   const value=currentSetting(key);
   if(validSetting(key,value))values[key]=value;
  }
  return values;
 }
 function offsetKey(row){return row.source+'|'+row.signal;}
 function offsetsValid(rows){
  return Array.isArray(rows)&&rows.length<=8&&new Set(rows.map(offsetKey)).size===rows.length&&
   rows.every(r=>onlyFields(r,'source','signal','serial_hex','offset_milli')&&typeof r.source==='string'&&
    parseSensorSource(r.source)&&validReferenceSerial(r.serial_hex)&&['climate.temperature_c','climate.humidity_pct'].includes(r.signal)&&
    Number.isInteger(r.offset_milli)&&r.offset_milli&&Math.abs(r.offset_milli)<=(r.signal==='climate.temperature_c'?125000:100000));
 }
 const namePrefix=()=>sensorNamePrefix();
 const tankPrefix=()=>'grova.distance-monitor.v1:'+state.cube_id+':';
 const lightPrefix=()=>'grova.photon-reference.v1:'+state.cube_id+':';
 const sourceOk=id=>parseSensorSource(id)||!dashboardRole&&/^mqtt\/[a-z0-9]{1,18}$/.test(id);
 function localParts(){
  // Include unplugged, previously configured sensors. A later import still
  // requires a live match and never takes a storage key from a file.
  const names={},monitors={},lights={};
  const a=namePrefix(),b=tankPrefix(),c=lightPrefix(),end='|'+distanceSignal;
  for(let i=0;i<localStorage.length;i++){
   const key=localStorage.key(i);
   if(key?.startsWith(a)){
    const id=key.slice(a.length),name=storedSensorName(key);
    if(name&&(parseSensorSource(id)||!dashboardRole&&/^mqtt\/[a-z0-9]{1,18}\|[a-z0-9._]{1,48}$/.test(id)))names[id]=name;
   }else if(key?.startsWith(b)&&key.endsWith(end)){
    const id=key.slice(b.length,-end.length);
    if(sourceOk(id)){
     const config=readDistanceSettings(localStorage.getItem(key),distanceBounds(id));
     if(config)monitors[id]=config;
    }
   }else if(key?.startsWith(c)){
    const id=key.slice(c.length);
    if(sourceOk(id)&&photonReference(id))lights[id]=photonReference(id);
   }
  }
  return {names,monitors,lights};
 }
 const profileData=items=>({format:sensorBackupFormat,version:1,items});
 const localData=(kind,rows,cube)=>({format:kind==='names'?'grova-sensor-names':'grova-distance-monitors',version:1,cube_id:cube,[kind]:rows});
 // Count fields outside strings to catch duplicate keys before inspecting a
 // saved backup. Reject credential fields and object-prototype names at any level.
 function fieldCount(obj,depth=0){
  requireOk(depth<24);
  if(!obj||typeof obj!=='object')return 0;
  let n=0;
  for(const [k,v] of Object.entries(obj)){
   requireOk(!/^(?:__proto__|constructor|prototype)$|password|passwd|secret|credential|private_key|api_key|ssid|username|^token$/i.test(k));
   if(!Array.isArray(obj))n++;
   n+=fieldCount(v,depth+1);
  }
  return n;
 }
 function validate(b,ctx){
  requireOk(onlyFields(b,'format','version','cube_id','hardware_profile','equipment','virtual','settings',
   'profiles','offsets','names','monitors','lights','templates','layout','shared')&&b.format===format&&b.version===1&&
   typeof b.cube_id==='string'&&/^grova-core-[a-f0-9]{12}(?:[a-f0-9]{4})?$/i.test(b.cube_id)&&
   b.hardware_profile===state.hardware_profile,uiText('restoreHardware'));
  const v=b.virtual,e=b.equipment,issue=equipmentBackupIssue(e);
  if(issue)fail(uiText(issue));
  requireOk(isUint32(e.configuration.revision)&&fitsRestoreRequest(e,ctx,false)&&
   onlyFields(v,'format','version','controller','next_id','items')&&v.format==='grova-virtual-climate'&&
   'grova-core-'+v.controller===b.cube_id&&isUint32(v.next_id)&&[1,2,3,4,5,6,7].includes(v.version)&&
   Array.isArray(v.items)&&v.items.length<=state.virtual_sensors.capacity&&v.items.every(i=>
    typeof i?.name==='string'&&typeof i.temperature_source==='string'&&typeof i.humidity_source==='string'&&
    i.id<v.next_id&&isUint32(i.token_high)&&isUint32(i.token_low)&&typeof i.source==='string'&&
    /^virtual\/(?:[0-9a-f]{12}|[0-9a-f]{16})\/[1-9]\d{0,9}$/i.test(i.source))&&
   validClimateGraph(v.items,undefined,undefined,v.version)&&fitsRestoreRequest(v,ctx,true));
  requireOk(b.settings&&typeof b.settings==='object'&&!Array.isArray(b.settings)&&
   Object.entries(b.settings).every(([key,value])=>scopes.includes(key)&&validSetting(key,value)));
  requireOk(validDashboardLayout(b.layout)&&size(b.layout)<=dashboardBackupLimit&&
   (b.shared===null||validDashboardLayout(b.shared)&&size(b.shared)<=dashboardBackupLimit));
  const data=profileData(b.profiles);
  requireOk(Array.isArray(b.profiles)&&(!b.profiles.length||validProfileBackup(data,fieldCount(data)))&&
   size(data)<=sensorBackupBytes&&offsetsValid(b.offsets)&&sensorLibrary.validList(b.templates)&&size(b.templates)<=65536);
  requireOk(b.lights&&typeof b.lights==='object'&&!Array.isArray(b.lights)&&Object.keys(b.lights).length<=96&&
   Object.entries(b.lights).every(([id,value])=>(parseSensorSource(id)||/^mqtt\/[a-z0-9]{1,18}$/.test(id))&&validPhotonPair(value)));
  for(const kind of ['names','monitors']){
   const rows=b[kind],part=localData(kind,rows,b.cube_id);
   requireOk(rows&&typeof rows==='object'&&!Array.isArray(rows)&&size(part)<=sensorSettingsFileKiB*1024);
   if(Object.keys(rows).length)parseSensorSettings(json(part));
  }
  requireOk(size(b)<=max);
  return b;
 }
 async function read(path){
  const {data,response}=await apiRequest('/api/v1/'+path,{cache:'no-store'});
  requireOk(response.ok,uiText('restoreUnavailable'));
  return data;
 }
 async function capture(){
  requireOk(ready()&&!pending(),uiText('restoreStale'));
  const ctx=restoreContext(),before=stamp();
  const check=()=>requireOk(ready()&&!pending()&&stamp()===before&&state.equipment_settings_ok&&
   state.virtual_sensors.settings_ok&&!state.virtual_sensors.write_unverified,uiText('restoreStale'));
  check();
  const equipment=await read('configuration');
  check();
  const virtual=await read('virtual-sensors/configuration');
  check();
  const layout=await read('dashboard/layout');
  check();
  const ref=(await readSensorReferences(referenceRequest))?.data;
  const db=ref?.sensor_profiles,offsets=ref?.display_offsets;
  requireOk(equipment?.configuration?.revision===ctx.equipment&&layout?.version===1&&isUint32(layout.revision)&&
   validProfileDb(db)&&offsets?.settings_ok===true,uiText('restoreUnavailable'));
  requireOk(await refreshAfterCommand(),uiText('restoreStale'));
  check();
  let live,templates;
  try{live=currentSensorSettings();templates=sensorLibrary.read();}
  catch{fail(uiText('redStorage'));}
  requireOk(!dashboardLayoutChanged(),uiText('layoutUpdated'));
  const profiles=db.items.map(({channel,profile})=>({channel,profile}));
  const saved={format,version:1,cube_id:ctx.cube,hardware_profile:state.hardware_profile,equipment,virtual,
   settings:settings(),profiles,offsets:offsets.items,templates,...localParts(),layout:dashboardCardLayout(),shared:layout.layout};
  fieldCount(saved);
  return {ctx,stamp:before,ref,live,db,revision:layout.revision,saved:validate(saved,ctx)};
 }
 function renderPlan(p){
  plan=p;review.hidden=false;steps.replaceChildren();
  const b=p.backup,live=p.saved,other=b.cube_id!==p.ctx.cube;
  add(steps,'p',b.cube_id+' → '+p.ctx.cube,'sub');
  if(other)add(steps,'p',t('Anderer Core. Anschlüsse und Seriennummern prüfen. Virtuelle Sensoren sind an den ursprünglichen Core gebunden.',
   'Different Core. Check ports and serial numbers. Virtual sensors are bound to their original Core.'),'notice');
  const done=t('Bereits vorhanden','Already present'),accept=t('Übernehmen','Apply');
  const box=(label,summary)=>{
   const area=add(steps,'div','','studio-box');
   add(area,'strong',label);add(area,'div',summary,'sub');return area;
  };
  // Never obtain storage keys from the backup. Only existing sources and
  // checked entries may change. A second browser tab can invalidate a choice.
  const choice=(parent,text,checked=false)=>{
   const label=add(parent,'label','','studio-check');
   const check=add(label,'input');check.type='checkbox';check.checked=checked;
   add(label,'span',text);return check;
  };
  const action=(parent,id,label,fn)=>{
   const feedback=add(parent,'div','','sub');feedback.setAttribute('role','status');
   const button=studioButton(parent,'systemApply'+id,label,async()=>{
    if(locked||!button.isConnected||!writable(p))return;
    locked=true;gate();
    try{
     feedback.textContent=uiText('restoreBusy');
     const verify=await fn(feedback);
     if(!verify){feedback.textContent='';return;}
     requireOk(plan===p&&ready()&&state.cube_id===p.ctx.cube&&state.boot_session_id===p.ctx.boot&&
      confirmedEquipmentPause(state),uiText('restoreStale'));
     const next=await capture();
     requireOk(plan===p&&verify(next)&&confirmedEquipmentPause(state),uiText('edUnconfirmed'));
     renderPlan({...next,backup:b});
     note.textContent=parent.querySelector('strong').textContent+' · '+t('Gespeichert und geprüft.','Saved and verified.');
     note.scrollIntoView({block:'center'});
    }catch(error){
     p.stale=true;
     feedback.textContent=error.message;
     note.textContent=t('Angehalten. Bereits bestätigte Schritte bleiben erhalten. Vor Änderungen erneut prüfen.',
      'Stopped. Confirmed steps are retained. Check again before making changes.');
    }finally{locked=false;gate();}
   });
   parent.append(feedback);
  };
  function confirmStep(title){
   if(!confirm(title+'\n'+t('Diese Auswahl übernehmen? Der Core bleibt in Pause.',
     'Apply this selection? The Core stays paused.')))return false;
   requireOk(writable(p),uiText('restoreStale'));
   return true;
  }
  // Use the Core's parser, dependency checks and space estimate before
  // committing. The control command still carries its own revision guards.
  async function preflight(backup,scope,revision,feedback){
   const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
    headers:{'Content-Type':'application/json'},body:json({expected_revision:revision,backup})});
   requireOk(writable(p),uiText('restoreStale'));
   requireOk(response.ok&&data?.valid===true&&data.scope===scope&&data.expected_revision===revision&&
    data.boot_session_id===p.ctx.boot,typeof data?.message==='string'?data.message.slice(0,220):uiText('restoreFailed'));
   if(restoreSpaceProblem(data,feedback,backup))fail(feedback.textContent);
  }
  const write=async payload=>requireOk(await send(payload,{requireReadback:true}),
   lastCommandUncertain?uiText('cmdUncertain'):el('message').textContent||uiText('restoreFailed'));
  if(b.templates.length){
   const list=sensorLibrary.planImport(live.templates,b.templates).filter(i=>!i.duplicate);
   const space=sensorLibrary.limit-live.templates.length;
   const area=box(t('Persönliche Vorlagen','Personal templates'),list.length?
    t('Freie Plätze · ','Free slots · ')+space:done);
   for(const row of list){
    row.check=choice(area,row.entry.name+' · '+row.entry.profile.model+
     (row.copy?t(' · Als Kopie',' · As a copy'):''),!row.copy&&list.length<=space);
   }
   if(list.length&&space)action(area,'Templates',t('Vorlagen hinzufügen','Add templates'),()=>{
    const added=list.filter(i=>i.check.checked).map(i=>i.entry);
    requireOk(added.length&&added.length<=space,t('Auswahl und freie Plätze prüfen.','Check selection and free slots.'));
    if(!confirmStep(added.map(i=>i.name).join(', ')))return;
    try{sensorLibrary.merge(live.templates,added);}catch{fail(uiText('sensorNamesReviewChanged'));}
    return next=>same(next.saved.templates,[...added,...live.templates]);
   });
  }
  if(b.profiles.length){
   const area=box(t('Eigene Sensorprofile','Custom sensor profiles'),
    t('Jeden neuen Sensor im Assistenten testen. Danach hier erneut prüfen.','Test each new sensor in the wizard. Check here again afterwards.'));
   let missing=0;
   for(const item of b.profiles){
    const {channel,profile}=item;
    const prior=assignedProfile(p.db,channel,profile.address);
    const installed=prior&&sameSensorProfile(profile,prior.profile);
    if(!installed)missing++;
    add(area,'p',profile.model+' · '+sensorPort(item)+' · '+sensorAddress(profile.address)+' · '+
     (installed?done:prior?uiText('spChoosePort'):uiText('spTest')));
   }
   if(missing&&p.db.items.length>=p.db.capacity)add(area,'p',uiText('spFull'),'notice');
   else if(missing)action(area,'Profiles',t('Im Sensorassistenten prüfen','Review in sensor wizard'),async()=>{
    await openDriverWizard('','manage');
    const r=driverDraft?.runtime;
    requireOk(writable(p)&&profileActive(r)&&r.page==='manage',uiText('restoreStale'));
    await importSensorProfile(r,new Blob([json(profileData(b.profiles))]));
   });
  }
  for(const kind of ['names','monitors']){
   const entries=Object.entries(b[kind]);
   if(!entries.length)continue;
   const tanks=kind==='monitors',label=tanks?t('Tank und Füllstände','Tank and fill levels'):t('Sensornamen','Sensor names');
   const area=box(label,t('Zuordnung anhand des Anschlusses prüfen.','Verify the source at each port.'));
   const changes=[];
   for(const [id,value] of entries){
    const old=p.live[kind].get(id),before=tanks?old?.config:old?.value;
    if(!old||same(before,value)){
     add(area,'p',id+' · '+(old?done:t('Quelle nicht bereit','Source not ready')),'sub');continue;
    }
    const display=x=>tanks?distanceSummary(x):x;
    const check=choice(area,id+' · '+(before?display(before)+' → ':'')+display(value),!tanks&&!other&&!before);
    changes.push({...old,id,check,next:tanks?json(value):value});
   }
   if(changes.length)action(area,tanks?'Tanks':'Names',accept,()=>{
    const selected=changes.filter(c=>c.check.checked);
    requireOk(selected.length,t('Zuerst Einträge auswählen.','Choose entries first.'));
    if(!confirmStep(label+' · '+selected.length))return;
    const current=currentSensorSettings()[kind];
    requireOk(selected.every(c=>current.get(c.id)?.value===c.value),uiText('sensorNamesReviewChanged'));
    requireOk(saveSensorSettings(kind,selected)===selected.length,uiText('sensorSettingsStorage'));
    return next=>selected.every(c=>same(next.saved[kind][c.id],b[kind][c.id]));
   });
  }
  for(const [index,[id,pair]] of Object.entries(b.lights).entries()){
   const label=t('Lichtreferenz','Light reference')+' · '+id;
   const area=box(label,pair[0]+' lx → '+pair[1]+' µmol/m²/s');
   const available=()=>state.devices.some(d=>d.source===id&&d.ready&&!d.binding_required&&d.signals?.some(s=>s.id==='light.lux'))||
    !dashboardRole&&liveMqttBindings()?.some(m=>m.signal==='light.lux'&&'mqtt/'+m.id===id);
   if(same(pair,live.lights[id]))add(area,'p',done);
   else if(!available())add(area,'p',t('Lichtsensor nicht bereit','Light sensor not ready'));
   else action(area,'Light'+index,accept,()=>{
    if(!confirmStep(label+' · '+t('Referenz ersetzen','Replace reference')))return;
    requireOk(available()&&same(photonReference(id),live.lights[id]||null),uiText('restoreStale'));
    localStorage.setItem(photonKey(id),json(pair));temporaryPhotonReferences.delete(photonKey(id));
    showPhotonCalibration(historyAnalysis?.series);renderHistoryAnalysis();
    return next=>same(next.saved.lights[id],pair);
   });
  }
  for(const [index,row] of b.offsets.entries()){
   const area=box(t('Anzeigekorrektur','Display offset'),offsetText(row));
   const prior=live.offsets.find(o=>offsetKey(o)===offsetKey(row));
   if(same(prior,row)){add(area,'p',done);continue;}
   const valid=ref=>{
    const d=ref.items.find(i=>i.source===row.source&&i.serial_hex===row.serial_hex&&!i.previous_serial_hex&&!i.binding_error);
    const sample=d?.reference_readings?.find(s=>s.signal===row.signal);
    const [low,high]=referenceRange(referenceUnit(row.signal));
    const value=sample?.raw_value+row.offset_milli/1000;
    return sample?.quality==='OK'&&Number.isFinite(sample.raw_value)&&isUint32(sample.age_ms)&&
     sample.age_ms<=ref.max_sample_age_ms&&value>=low&&value<=high;
   };
   if(!valid(p.ref)||prior&&prior.serial_hex!==row.serial_hex){
    add(area,'p',t('Seriennummer oder Messwert prüfen.','Check serial number or reading.'));continue;
   }
   if(prior)add(area,'p',t('Bisher · ','Current · ')+offsetText(prior),'sub');
   action(area,'Offset'+index,accept,async()=>{
    if(!confirmStep(offsetText(row)))return;
    const ref=(await readSensorReferences(referenceRequest))?.data;
    const rev=p.ref.display_offsets.revision;
    requireOk(writable(p)&&ref?.display_offsets?.revision===rev&&valid(ref),uiText('restoreStale'));
    await write({cmd:'set_sensor_offset',boot_session_id:p.ctx.boot,expected_revision:rev,confirm:true,...row});
    return next=>next.ref.display_offsets.revision===rev+1&&next.saved.offsets.some(o=>same(o,row));
   });
  }
  const identityOnly=t('An den ursprünglichen Core gebunden. Auf dem neuen Core separat einrichten.',
   'Bound to the original Core. Set this up separately on the new Core.');
  // Restores preserve the high-water mark so previously deleted sensor
  // identities can never be reused by an older backup.
  const restoredVirtual=v=>v.next_id>=b.virtual.next_id&&same(v.items,b.virtual.items);
  if(b.virtual.items.length||live.virtual.items.length){
   const area=box(t('Virtuelle Klimasensoren','Virtual climate sensors'),
    b.virtual.items.map(i=>i.name).join(', ')||t('Leere Liste','Empty list'));
   if(other)add(area,'p',identityOnly,'sub');
   else if(restoredVirtual(live.virtual))add(area,'p',done,'sub');
   else action(area,'Virtual',uiText('checkNamed'),async feedback=>{
    await preflight(b.virtual,'virtual_sensors',p.ctx.sensors,feedback);
    if(!confirmStep(t('Virtuelle Klimasensoren ersetzen','Replace virtual sensors')+
      ' · '+live.virtual.items.length+' → '+b.virtual.items.length))return;
    await write(restoreCommand(b.virtual,p.ctx,true));
    return next=>next.ctx.sensors===p.ctx.sensors+1&&restoredVirtual(next.saved.virtual);
   });
  }
  for(const scope of scopes){
   const value=b.settings[scope],expected=live.settings[scope];
   if(value===undefined||same(expected,value))continue;
   const label=uiText(settingNames[scope]);
   const warning=scope==='history_limit'?' · '+uiText('stepLoss'):'';
   const info=json(expected??null)+' → '+json(value)+warning;
   const area=box(label,info);
   if(expected===undefined){add(area,'p',uiText('restoreUnavailable'),'sub');continue;}
   action(area,scope,accept,async()=>{
    const step={cmd:'restore_setting',scope,expected,value,confirm:true,...restoreFields(p.ctx,false)};
    if(!confirmStep(label+'\n'+info))return;
    requireOk(currentStep({...step,cube_id:p.ctx.cube}),uiText('restoreStale'));
    await write(step);
    return next=>same(next.saved.settings[scope],value);
   });
  }
  const c=b.equipment.configuration,actual=live.equipment.configuration;
  const rows=d=>[...d.equipment,...d.fan_ports.filter(f=>f.enabled)];
  const summarize=d=>uiFormat('restoreEquipmentInfo',{name:t('Umfang','Contents'),devices:d.equipment.length,
   fans:d.fan_ports.filter(f=>f.enabled).length,rules:rows(d).reduce((n,i)=>n+(i.automation?.rules?.length||0),0)});
  const matches=candidate=>same(candidate.equipment,c.equipment)&&same(candidate.fan_ports,c.fan_ports);
  const equipment=box(uiText('equipmentBackup'),summarize(c));
  if(matches(actual))add(equipment,'p',done);
  else{
   for(const item of rows(c))add(equipment,'p',[item.name,item.output||'PWM',
    deviceText(item.mode==='automatic'?'automatic':item.plan?.enabled?'scheduled':'manual'),
    item.plan?.enabled?t('Zeitfenster · ','Time slots · ')+item.plan.slots.length:''].filter(Boolean).join(' · '),'sub');
   const sources=new Set();
   for(const row of [...c.equipment,...c.fan_ports])for(const rule of row.automation?.rules||[]){
    sources.add(rule.source);
    for(const s of rule.source_policy?.sources||[])sources.add(s);
   }
   const missing=[...sources].filter(s=>parseSensorSource(s)&&
    !state.devices.some(d=>d.source===s&&d.ready&&!d.binding_required));
   const wrong=b.profiles.some(i=>sources.has(profileSource(i.channel,i.profile))&&
    !sameSensorProfile(i.profile,assignedProfile(p.db,i.channel,i.profile.address)?.profile||{}));
   if(other&&[...sources].some(s=>String(s).startsWith('virtual/')))add(equipment,'p',identityOnly);
   else if(missing.length||wrong)add(equipment,'p',t('Fehlende Sensoren oder abweichende Profile zuerst prüfen. ',
    'Review missing sensors or different profiles first. ')+missing.join(', '),'notice');
   else action(equipment,'Equipment',uiText('checkBackup'),async feedback=>{
    await preflight(b.equipment,'equipment',p.ctx.equipment,feedback);
    if(!confirmStep(t('Geräte, Zeitpläne und Regeln ersetzen','Replace devices, schedules and rules')+
      '\n'+summarize(actual)+'\n→ '+summarize(c)))return;
    await submitEquipment(restoreCommand(b.equipment,p.ctx,false),p.ctx);
    requireOk(!pendingEquipment&&state.equipment_revision===p.ctx.equipment+1,
     lastCommandUncertain?uiText('cmdUncertain'):el('message').textContent||uiText('edUnconfirmed'));
    return next=>next.ctx.equipment===p.ctx.equipment+1&&matches(next.saved.equipment.configuration);
   });
  }
  for(const kind of ['layout','shared']){
   const layout=b[kind],local=kind==='layout';
   if(layout===null)continue;
   const title=local?t('Dashboard in diesem Browser','Dashboard in this browser'):t('Dashboard auf dem Core','Dashboard on the Core');
   const area=box(title,uiFormat('layoutBackupInfo',{cards:layout.sourceCards.length,hidden:layout.hidden.length,sources:layout.sources.length}));
   if(same(layout,live[kind]))add(area,'p',done,'sub');
   else if(other&&json(layout).includes('virtual/'))add(area,'p',identityOnly);
   else action(area,local?'Layout':'Shared',accept,async feedback=>{
    if(!local)await preflight({format:'grova-dashboard-layout',version:1,layout},'dashboard_layout',p.revision,feedback);
    if(!confirmStep(title+' · '+t('Layout ersetzen','Replace layout')))return;
    if(local){
     requireOk(!dashboardLayoutChanged()&&same(dashboardCardLayout(),live.layout),uiText('layoutUpdated'));
     requireOk(!replaceDashboardLayout(layout),uiText('layoutBackupUnsaved'));
     if(el('dashboardCardChoices').childElementCount)refreshDashboardEditor();
    }else await write({cmd:'set_dashboard_layout',expected_layout_revision:p.revision,boot_session_id:p.ctx.boot,layout});
    return next=>(local||next.revision===p.revision+1)&&same(next.saved[kind],layout);
   });
  }
 }
 async function run(file,again=false){
  if(!ready()||locked||pending())return;
  const prior=again?plan:null;
  close();locked=true;gate();
  note.textContent=uiText('restoreBusy');
  const ctx=restoreContext();
  try{
   let backup=prior?.backup;
   if(file){
    requireOk(file.size<=max,uiFormat('restoreLarge',{size:max/1024}));
    try{
     const text=new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer());
     backup=JSON.parse(text);
     const keys=text.replace(/"(?:\\.|[^"\\])*"/g,'').split(':').length-1;
     requireOk(fieldCount(backup)===keys);
    }catch{fail(uiText('restoreBadFile'));}
    requireOk(backup);
   }
   if(backup)validate(backup,ctx);
   requireOk(currentRestoreContext(ctx),uiText('restoreStale'));
   const fresh=await capture();
   if(backup){
    renderPlan({...fresh,backup});
    note.textContent=t('Vorschau. Bisher wurde nichts geändert.','Preview. No changes made.');
   }else{
    requireOk(downloadJson(fresh.saved,fileName,max,0),uiText('restoreUnavailable'));
    note.textContent=t('Download gestartet · ','Download started · ')+fileName;
   }
  }catch(e){
   close();note.textContent=e instanceof SyntaxError||e instanceof TypeError?uiText('restoreBadFile'):e.message;
  }finally{locked=false;gate();}
 }
 el('systemExport').onclick=()=>run();
 el('systemOpen').onclick=()=>el('systemFile').click();
 el('systemFile').onchange=event=>{
  const input=event.target,file=input.files[0];input.value='';
  if(file)run(file);
 };
 el('systemRefresh').onclick=()=>{if(plan)run(null,true);};
 el('systemClose').onclick=()=>{if(!locked)close();};
 window.addEventListener('storage',event=>{
  const key=event.key;
  if(plan&&isLocalStorageEvent(event)&&(!key||key===dashboardCardsStorageKey(plan.ctx.cube)||key==='grova.sensor-library.v1'||
   [namePrefix(),tankPrefix(),lightPrefix()].some(prefix=>key.startsWith(prefix)))){
   plan.stale=true;gate();
  }
 });
 return {gate};
})();
