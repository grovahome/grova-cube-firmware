function downloadJson(payload,name,maxBytes=Infinity,indent=2){
 const file=new Blob([JSON.stringify(payload,null,indent)],{type:'application/json'});
 if(file.size>maxBytes)return false;
 downloadFile(file,name);
 return true;
}
function downloadFile(file,name){
 const url=URL.createObjectURL(file),a=document.createElement('a');
 a.href=url;a.download=name;document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);
}
let virtualBackupDraft=null,virtualBackupRequest=0;
function restoreContext(){
 return {cube:state?.cube_id,boot:state?.boot_session_id,equipment:state?.equipment_revision,
  sensors:state?.virtual_sensors?.revision};
}
function currentRestoreContext(context){
 return connected&&context?.cube&&context.cube===state?.cube_id&&/^[0-9a-f]{16}$/.test(context.boot)&&
  context.boot===state.boot_session_id&&isUint32(context.equipment)&&context.equipment===state.equipment_revision&&
  isUint32(context.sensors)&&context.sensors===state.virtual_sensors?.revision;
}
function restoreFields(context,virtual){
 return {boot_session_id:context.boot,expected_revision:virtual?context.sensors:context.equipment,
  expected_dependency_revision:virtual?context.equipment:context.sensors};
}
// Older browser downloads include indentation. Bound the file separately
// from the actual UTF-8 control request, including both revision guards.
const restoreFileKiB=64,restoreRequestKiB=16;
function restoreCommand(backup,context,virtual){
 return {cmd:virtual?'restore_virtual_sensors':'restore_equipment',...restoreFields(context,virtual),backup};
}
function fitsRestoreRequest(backup,context,virtual){
 const body=JSON.stringify(restoreCommand(backup,context,virtual));
 return new TextEncoder().encode(body).byteLength<=restoreRequestKiB*1024;
}
function downloadRestoreFile(backup,filename){
 if(!downloadJson(backup,filename,restoreRequestKiB*1024,0))throw Error('restoreUnavailable');
}
function gateVirtualBackup(){
 const registry=state?.virtual_sensors;
 const panel=el('virtualBackupPanel');
 panel.hidden=!registry?.backup_restore_available;
 const editable=connected&&!busy&&!panel.hidden;
 el('downloadVirtualBackup').disabled=!editable||!registryUsable(registry);
 el('virtualWriteHint').hidden=registry?.write_unverified!==true;
 el('virtualBackupFile').disabled=!editable;
 el('resetVirtualSensors').disabled=!editable||!state?.boot_session_id||registry?.reset_available!==true||(!registry.items?.length&&!registry.write_unverified)||
  registry.items.some(item=>item.rule_input_locks)||!confirmedPause(state);
 const current=currentRestoreContext(virtualBackupDraft?.context);
 if(connected&&virtualBackupDraft&&!current)uiNote('virtualBackupStatus','restoreStale');
 invalidateRestoreCheck('virtual');
 el('checkVirtualBackup').disabled=!editable||!current||restoreCheckPending.virtual;
 el('restoreVirtualBackup').disabled=el('checkVirtualBackup').disabled||blockedRestores.has(virtualBackupDraft?.backup);
}
async function exportVirtualSensors(){
 if(el('downloadVirtualBackup').disabled)return;
 try{
  const {response,data}=await apiRequest('/api/v1/virtual-sensors/configuration',{cache:'no-store'});
  if(!response.ok||data.format!=='grova-virtual-climate')throw Error();
  downloadRestoreFile(data,'grova-klimasensoren.json');
 }catch{uiNote('virtualBackupStatus','restoreUnavailable');}
}
let settingDraft=null,settingRead=0;
const settingNames={
 climate_targets:'stepTargets',climate_inputs:'stepSources',schedule_timezone:'stepZone',
 rtc_enabled:'stepRtc',saved_ota_hostname_prefix:'stepPrefix',
 display_geometry:'stepDisplay',history_limit:'stepHistory'
};
function onlyFields(obj,...keys){
 return obj&&typeof obj==='object'&&!Array.isArray(obj)&&Object.keys(obj).length===keys.length&&
  keys.every(key=>Object.hasOwn(obj,key));
}
function validSetting(scope,v){
 const within=(x,lo,hi)=>Number.isFinite(x)&&x>=lo&&x<=hi;
 switch(scope){
  case 'climate_targets':return onlyFields(v,'temperature_c','humidity_pct')&&
   within(v.temperature_c,-20,60)&&within(v.humidity_pct,0,100);
  case 'climate_inputs':return (onlyFields(v,'mode')&&v.mode==='auto')||
   (onlyFields(v,'mode','temperature_source','humidity_source')&&v.mode==='fixed'&&
    [v.temperature_source,v.humidity_source].every(s=>typeof s==='string'&&/^[A-Za-z0-9@/]{1,39}$/.test(s)));
  case 'schedule_timezone':return typeof v==='string'&&state?.schedule_timezones?.includes(v);
  case 'rtc_enabled':return typeof v==='boolean';
  case 'saved_ota_hostname_prefix':return typeof v==='string'&&/^(?:[a-z0-9](?:[a-z0-9-]{0,22}[a-z0-9])?)?$/.test(v);
  case 'history_limit':return ['live','daily','weekly','monthly'].includes(v);
  case 'display_geometry':{
   const maxima={SSD1317:95,SSD1306:63,SSD1312:63,SH1107:127};
   return onlyFields(v,'controller','rotation','offset')&&typeof v.controller==='string'&&Object.hasOwn(maxima,v.controller)&&
    isUint32(v.rotation)&&v.rotation<=3&&isUint32(v.offset)&&v.offset<=maxima[v.controller];
  }
 }
 return false;
}
function currentSetting(scope){
 const d=state,c=d.virtual_climate;
 switch(scope){
  case 'climate_targets':return d.optional_settings_checks?.targets===true?d.targets:null;
  case 'climate_inputs':return d.optional_settings_checks?.climate_inputs!==true?null:c?.input_mode==='auto'?
   {mode:'auto'}:{mode:c?.input_mode,temperature_source:c?.temperature_source,humidity_source:c?.humidity_source};
  case 'rtc_enabled':return d.settings_checks?.clock===true?d.rtc?.enabled:null;
  case 'schedule_timezone':return d.settings_checks?.clock===true?d.schedule_timezone:null;
  case 'saved_ota_hostname_prefix':return d.ota_hostname_settings_ok===true?d.ota_hostname_prefix:null;
  case 'history_limit':return d.history_retention?.settings_ok===true?d.history_retention.limit:null;
  case 'display_geometry':return {controller:d.display?.controller,rotation:d.display?.rotation,offset:d.display?.offset};
 }
}
function sameSetting(a,b){
 return a===b||!!(a&&b&&typeof a==='object'&&onlyFields(b,...Object.keys(a))&&Object.keys(a).every(k=>a[k]===b[k]));
}
function currentStep(step){
 return connected&&!coreChanged&&confirmedPause(state)&&state?.equipment_settings_ok===true&&
  state.virtual_sensors?.settings_ok===true&&step.cube_id===state.cube_id&&step.boot_session_id===state.boot_session_id&&
  isUint32(step.expected_revision)&&step.expected_revision===state.equipment_revision&&
  isUint32(step.expected_dependency_revision)&&step.expected_dependency_revision===state.virtual_sensors.revision&&
  validSetting(step.scope,step.value)&&sameSetting(step.expected,currentSetting(step.scope));
}
function gateSettingReview(){
 const file=el('settingFile');
 file.disabled=busy||!connected||coreChanged||!confirmedPause(state);
 if(settingDraft&&!currentStep(settingDraft)){
  settingDraft=null;file.value='';
  uiNote('settingReviewText','stepChanged');
 }
 el('applySetting').disabled=busy||!settingDraft;
}
async function previewSetting(file){
 const generation=++settingRead,label=el('settingReviewText');
 settingDraft=null;label.textContent='';gateSettingReview();
 if(!file)return;
 try{
  if(file.size>2048)throw Error();
  const step=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(generation!==settingRead)return;
  if(!onlyFields(step,'format','version','scope','cube_id','boot_session_id','expected_revision',
    'expected_dependency_revision','expected','value')||step.format!=='grova-restore-setting'||step.version!==1||
    typeof step.scope!=='string'||!Object.hasOwn(settingNames,step.scope)||!validSetting(step.scope,step.expected)||
    sameSetting(step.expected,step.value)||!currentStep(step))throw Error();
  settingDraft=step;
  translatedNote(label,()=>uiFormat('stepReview',{name:uiText(settingNames[step.scope]),
   current:JSON.stringify(step.expected),next:JSON.stringify(step.value)})+
   (step.scope==='history_limit'?' · '+uiText('stepLoss'):''));
 }catch{
  if(generation===settingRead)uiNote(label,'stepInvalid');
 }
 gateSettingReview();
}
async function applyReviewedSetting(){
 gateSettingReview();
 if(!settingDraft||busy||!confirm(el('settingReviewText').textContent+'\n'+uiText('stepConfirm')))return;
 const {scope,expected,value,boot_session_id,expected_revision,expected_dependency_revision}=settingDraft;
 settingDraft=null;++settingRead;el('settingFile').value='';
 uiNote('settingReviewText','stepNext');
 await send({cmd:'restore_setting',scope,expected,value,boot_session_id,expected_revision,
  expected_dependency_revision,confirm:true});
}
const restoreCheckPending={equipment:false,virtual:false};
const restoreChecks={equipment:null,virtual:null};
// A failed optional preview stays blocked for that file, including after a retry
// or a temporary disconnect. A newly selected file has its own review.
const blockedRestores=new WeakSet(),storageEvidence=new WeakSet();
function restoreSpaceProblem(data,label,backup){
 if(!Object.hasOwn(data,'nvs')&&!storageEvidence.has(backup))return false;
 storageEvidence.add(backup);
 const n=data.nvs,initial=n&&Object.hasOwn(n,'initial_budget_entries');
 if(!n||Object.keys(n).length!==(initial?4:3)||!isUint32(n.record_bytes)||!n.record_bytes||n.record_bytes>16384||
    initial&&(data.scope!=='equipment'||n.initial_budget_entries!==6)||
    n.minimum_entries!==2+Math.ceil(n.record_bytes/32)+(initial?6:0)||!isUint32(n.free_entries)){
  uiNote(label,'restoreSpaceUnknown');
  return true;
 }
 if(n.free_entries>=n.minimum_entries)return false;
 uiNote(label,'restoreSpaceLow',{required:n.minimum_entries,free:n.free_entries});
 return true;
}
function invalidateRestoreCheck(key){
 const check=restoreChecks[key];
 if(!check)return;
 const virtual=key==='virtual',backup=virtual?virtualBackupDraft?.backup:backupDraft;
 if(connected&&backup===check.backup&&state?.cube_id===check.cube&&state?.boot_session_id===check.boot&&
    state?.equipment_revision===check.equipment&&state?.virtual_sensors?.revision===check.sensors)return;
 restoreChecks[key]=null;
 el(virtual?'virtualBackupCheck':'equipmentBackupCheck').textContent='';
}
async function checkRestoreBackup(virtual){
 const key=virtual?'virtual':'equipment',scope=virtual?'virtual_sensors':'equipment';
 if(el(virtual?'checkVirtualBackup':'checkEquipmentBackup').disabled)return;
 const backup=virtual?virtualBackupDraft.backup:backupDraft;
 const context=virtual?virtualBackupDraft.context:equipmentBackupContext;
 if(!currentRestoreContext(context))return;
 const check={backup,...context},boot=check.boot;
 const expected=virtual?check.sensors:check.equipment;
 const label=el(virtual?'virtualBackupCheck':'equipmentBackupCheck');
 restoreChecks[key]=check;
 blockedRestores.add(backup);
 restoreCheckPending[key]=true;gateControls();
 uiNote(label,'restoreBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify({expected_revision:expected,backup})});
  invalidateRestoreCheck(key);
  if(restoreChecks[key]!==check)return;
  if(!response.ok||data?.valid!==true||data.scope!==scope||data.expected_revision!==expected||data.boot_session_id!==boot){
   const reason=typeof data?.message==='string'?data.message:'';
   const issue=data?.missing_virtual_reference;
   const namedSource=/^virtual\/(?:[0-9a-f]{12}|[0-9a-f]{16})\/[1-9]\d{0,9}$/i;
   const known=!virtual&&data?.scope===scope&&typeof issue?.source==='string'&&namedSource.test(issue.source);
   // Older Cores report a missing source only in the German message.
   const legacy=/^Virtueller Sensor fehlt: ([^.\s]+)\./.exec(reason)?.[1];
   if(known&&issue.kind==='signal'&&namedRuleQuantities.includes(issue.signal)){
    translatedNote(label,()=>uiFormat('restoreSignal',{source:issue.source,signal:uiSignal(issue.signal)}));
   }else if(known&&issue.kind==='sensor')uiNote(label,'restoreMissing',{source:issue.source});
   else if(!virtual&&legacy&&namedSource.test(legacy))uiNote(label,'restoreMissing',{source:legacy});
   else uiNote(label,reason?'restoreReason':'restoreFailed',{reason});
   return;
  }
  if(restoreSpaceProblem(data,label,backup))return;
  blockedRestores.delete(backup);
  uiNote(label,'restoreOk',{revision:expected});
 }catch{if(restoreChecks[key]===check)uiNote(label,'restoreFailed');}
 finally{restoreCheckPending[key]=false;gateControls();}
}
async function previewVirtualBackup(file){
 el('virtualBackupCheck').textContent='';
 const serial=++virtualBackupRequest,context=restoreContext();
 const status=el('virtualBackupStatus');
 virtualBackupDraft=null;
 gateVirtualBackup();
 if(!file)return uiNote(status,'noBackup');
 if(file.size>restoreFileKiB*1024)return uiNote(status,'restoreLarge',{size:restoreFileKiB});
 uiNote(status,'restoreRead');
 try{
  const backup=JSON.parse(await file.text());
  if(serial!==virtualBackupRequest)return;
  if(backup.format!=='grova-virtual-climate'||![1,2,3,4,5,6,7].includes(backup.version)||
     'grova-core-'+backup.controller!==state?.cube_id||!Array.isArray(backup.items)||
     backup.items.length>state.virtual_sensors.capacity||
     !backup.items.every(item=>item&&typeof item.name==='string')){
   return uiNote(status,'restoreWrongCore');
  }
  if(!validClimateGraph(backup.items,undefined,undefined,backup.version))return uiNote(status,'restoreDewGraph');
  if(!fitsRestoreRequest(backup,context,true))return uiNote(status,'restoreRequestLarge',{size:restoreRequestKiB});
  if(!currentRestoreContext(context))return uiNote(status,'restoreStale');
  virtualBackupDraft={backup,context};
  uiNote(status,'restoreSensorInfo',{count:backup.items.length,
   names:backup.items.length?' · '+backup.items.map(item=>item.name).join(', '):''});
 }catch{if(serial===virtualBackupRequest)uiNote(status,'restoreBadFile');}
 gateVirtualBackup();
}
async function resetVirtualSensors(){
 if(el('resetVirtualSensors').disabled)return;
 const revision=state.virtual_sensors.revision;
 if(!confirm(uiText('resetNamedConfirm')))return;
 const saved=await send({cmd:'reset_virtual_sensors',confirm:true,boot_session_id:state.boot_session_id,expected_revision:revision});
 if(saved||lastCommandUncertain){
  virtualBackupDraft=null;
  el('virtualBackupFile').value='';
  const key=saved?'resetNamedDone':'resetNamedUnknown';
  uiNote('message',key);
  uiNote('virtualBackupStatus',key);
 }
 gateVirtualBackup();
}
async function importVirtualSensors(){
 if(el('restoreVirtualBackup').disabled||!currentRestoreContext(virtualBackupDraft?.context))return;
 const {backup,context}=virtualBackupDraft;
 const saved=await send(restoreCommand(backup,context,true));
 if(saved||lastCommandUncertain){
  virtualBackupDraft=null;
  el('virtualBackupFile').value='';
  uiNote('virtualBackupStatus',saved?'restoreNamedDone':'restoreNamedUnknown');
 }
 gateVirtualBackup();
}
