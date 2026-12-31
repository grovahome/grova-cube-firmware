// Keep only observed, committed revisions in this page. Never turn an
// unconfirmed command or file selection into a restorable configuration.
const equipmentHistory=(()=>{
 const t=studioText,rows=[],maxRows=8;
 let session='',rendered='',lastRevision=null,checking=false;
 const sourceVersion=d=>JSON.stringify([d.virtual_sensors?.revision,d.local_records?.sensor_profiles,d.local_records?.sensor_offsets]);
 function portable(row){
  const {name,enabled,id,profile,output,zone,mode,fan_role,voltage,power_output,power_voltage,
   max_runtime_ms,max_daily_runtime_ms,continue_on_clock_loss,automation}=row;
  const {since_token,...plan}=row.plan||{enabled:false,slots:[]};
  return {name,enabled,id,profile,output,zone,mode,fan_role,voltage,power_output,power_voltage,
   max_runtime_ms:max_runtime_ms||undefined,max_daily_runtime_ms:max_daily_runtime_ms||undefined,
   continue_on_clock_loss,automation,plan};
 }
 function observe(before,d){
  const key=JSON.stringify([d.cube_id,d.boot_session_id,d.hardware_profile,dashboardRole]);
  if(!canConfigure||coreChanged||!d.boot_session_id||key!==session||d.equipment_revision<lastRevision){
   rows.length=0;session=key;rendered='';lastRevision=null;
  }
  const revision=lastRevision;
  lastRevision=d.equipment_revision;
  if(!canConfigure||coreChanged||!before||!isUint32(revision)||before.equipment_revision!==revision||
    !isUint32(lastRevision)||lastRevision<=revision||!before.settings_ok||!before.equipment_settings_ok||
    !d.settings_ok||!d.equipment_settings_ok||!currentRestoreContext(restoreContext()))return;
  const backup={format:'grova-core-equipment',version:1,hardware_profile:d.hardware_profile,
   configuration:{schema:10,revision,equipment:before.equipment.map(portable),fan_ports:before.fan_ports.map(portable)}};
  const raw=JSON.stringify(backup);
  if(raw.length>16384)return;
  const copy=JSON.parse(raw);
  if(equipmentBackupIssue(copy)||!fitsRestoreRequest(copy,restoreContext(),false))return;
  rows.unshift({backup:copy,sources:sourceVersion(before),at:Date.now()});
  if(rows.length>maxRows)rows.pop();
  rendered='';
 }
 function available(entry){
  return canConfigure&&freshSetupStatus()&&confirmedEquipmentPause(state)&&!busy&&!equipmentSaving&&
   !pendingEquipment&&!equipmentDirty&&!wizard&&!checking&&rows.includes(entry)&&entry.sources===sourceVersion(state);
 }
 function differences(b){
  const toMap=c=>new Map([...c.equipment.map(e=>[e.output,e]),...c.fan_ports.map((f,i)=>['FAN'+(i+1),f])]);
  const current=toMap(state),past=toMap(b.configuration),changes=[];
  const show=r=>!r||r.enabled===false?'—':r.name+' · '+deviceText(r.mode==='automatic'?'automatic':r.plan?.enabled?'scheduled':'manual');
  for(const key of new Set([...current.keys(),...past.keys()])){
   const a=current.get(key),z=past.get(key);
   if(a&&z&&sameConfiguration(savedDevice(a),savedDevice(z)))continue;
   const details=[];
   if(a&&z){
    const from=savedDevice(a),to=savedDevice(z);
    if(!sameConfiguration(from.automation,to.automation))details.push(t('Regeln','Rules'));
    if(!sameConfiguration(from.plan,to.plan))details.push(t('Zeitplan','Schedule'));
    if(!details.length&&show(a)===show(z))details.push(t('Geräteeinstellungen','Device settings'));
   }
   changes.push([key,show(a)+' → '+show(z),...details].join(' · '));
  }
  return changes;
 }
 async function undo(entry){
  if(!available(entry))return;
  const ctx=restoreContext(),backup=entry.backup,feedback=el('undoNote');
  const changes=differences(backup);
  if(!changes.length||!currentRestoreContext(ctx))return;
  checking=true;render();
  uiNote(feedback,'restoreBusy');
  try{
   const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
    headers:{'Content-Type':'application/json'},body:JSON.stringify({expected_revision:ctx.equipment,backup})});
   if(!response.ok||data?.valid!==true||data.scope!=='equipment'||data.expected_revision!==ctx.equipment||
      data.boot_session_id!==ctx.boot){uiNote(feedback,'restoreFailed');return;}
   if(restoreSpaceProblem(data,feedback,backup))return;
  }catch{uiNote(feedback,'restoreFailed');return;}
  finally{checking=false;render();}
  if(!available(entry)||!currentRestoreContext(ctx)){uiNote(feedback,'restoreStale');return;}
  feedback.textContent='';
  if(!confirm(t('Diesen Stand wiederherstellen?','Restore this revision?')+'\n'+changes.join('\n')+'\n'+
    t('Die Ausgänge bleiben in Pause.','Outputs will stay paused.')))return;
  if(!available(entry)||!currentRestoreContext(ctx)){uiNote(feedback,'restoreStale');return;}
  const request=restoreCommand(backup,ctx,false);
  await submitEquipment(request,{...ctx,undo:true});
  if(equipmentReadback(state,{cube:ctx.cube,boot:ctx.boot,expected:ctx.equipment,restore:true,
    dependency:ctx.sensors,payload:backup.configuration}))uiNote(feedback,'restoreDevicesDone');
  else if(lastCommandUncertain||pendingEquipment)uiNote(feedback,'edUnknown');
  else uiNote(feedback,'edUnconfirmed');
  render();
 }
 function render(){
  const panel=el('changeHistory'),list=el('changeRows');
  panel.hidden=!canConfigure||coreChanged||!rows.length;
  if(panel.hidden){panel.open=false;list.replaceChildren();el('undoNote').textContent='';rendered='';return;}
  el('changeTitle').textContent=t('Änderungsverlauf und Rückgängig','Change history and undo')+' · '+rows.length;
  const key=JSON.stringify([uiLanguage,session,lastRevision,sourceVersion(state)]);
  if(rendered!==key){
   rendered=key;list.replaceChildren();el('undoNote').textContent='';
   for(const [i,entry] of rows.entries()){
    const block=studioItem(list,'section'),changes=differences(entry.backup);
    studioItem(block,'strong',t('Stand ','Revision ')+entry.backup.configuration.revision+' · '+
     new Date(entry.at).toLocaleTimeString(uiLanguage));
    for(const line of changes)studioItem(block,'p',line,'sub');
    if(entry.sources!==sourceVersion(state))studioItem(block,'p',t('Sensorzuordnung oder Korrekturen geändert.','Sensor bindings or offsets changed.'),'sub');
    else if(!changes.length)studioItem(block,'p',t('Entspricht dem aktuellen Stand.','Already current.'),'sub');
    else studioButton(block,'undoRevision'+i,t('Prüfen und wiederherstellen','Check and restore'),()=>undo(entry)).dataset.row=String(i);
   }
  }
  el('changeHelp').textContent=t('Bis zu acht frühere Gerätekonfigurationen seit dem Öffnen dieses Tabs. Zum Wiederherstellen in Pause wechseln und offene Entwürfe abschließen.',
   'Up to eight previous device configurations since opening this tab. Pause operation and finish any drafts to restore.');
  for(const b of list.querySelectorAll('button'))b.disabled=!available(rows[Number(b.dataset.row)]);
 }
 return {observe,render};
})();
