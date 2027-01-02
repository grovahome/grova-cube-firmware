// Match browser settings against live sources. Never use a file value as a storage key.
let sensorSettingsDraft=null;
const sensorSettingsFileKiB=32;
function currentSensorSettings(){
 const names=new Map(),monitors=new Map();
 function add(source,signal,hasDistance){
  const key=sensorNameKey(source,signal);
  if(!key)return;
  const value=localStorage.getItem(key)||'';
  if(validSensorName(value))names.set(signal?seriesKey({source,signal}):source,{key,value});
  if(hasDistance&&distanceReading(source)!==null){
   const key=distanceKey(source),value=localStorage.getItem(key);
   const config=readDistanceSettings(value,distanceBounds(source));
   monitors.set(source,{key,value,config});
  }
 }
 for(const sensor of state.devices){
  if(sensor.source&&sensor.ready&&!sensor.binding_required)
   add(sensor.source,null,sensor.signals?.some(s=>s.id===distanceSignal));
 }
 if(!dashboardRole)for(const {id,signal} of liveMqttBindings()||[])add('mqtt/'+id,signal,signal===distanceSignal);
 return {names,monitors};
}
function clearSensorSettingsDraft(message,values={}){
 sensorSettingsDraft=null;
 el('sensorNameReview').hidden=true;
 el('sensorNameChoices').replaceChildren();
 el('applySensorNames').disabled=true;
 if(message)uiNote('sensorNameNotice',message,values);
 else el('sensorNameNotice').textContent='';
}
function gateSensorSettingsBackup(){
 const panel=el('sensorNameBackup');
 if(!panel.open&&!sensorSettingsDraft)return;
 let live=null,reason='restoreStale';
 if(panel.open&&freshSetupStatus()&&state.cube_id&&state.boot_session_id){
  try{live=currentSensorSettings();}catch{reason='redStorage';}
 }
 el('openSensorNames').disabled=!live;
 el('downloadSensorNames').disabled=!live||![...live.names.values()].some(entry=>entry.value);
 const monitorButton=el('downloadDistanceSettings');
 monitorButton.disabled=!live||![...live.monitors.values()].some(entry=>entry.config);
 const hint=!live?uiText(reason==='redStorage'?'redStorage':'redOffline'):
  el('downloadSensorNames').disabled&&monitorButton.disabled?uiText('sensorNamesEmpty'):'';
 if(el('sensorNameAvailability').textContent!==hint)el('sensorNameAvailability').textContent=hint;
 const draft=sensorSettingsDraft;
 if(draft){
  const rows=live?.[draft.kind];
  const changed=draft.changes.find(change=>rows?.get(change.id)?.value!==change.value);
  if(!live||draft.cube!==state.cube_id||draft.boot!==state.boot_session_id||changed){
   if(changed&&rows?.has(changed.id))reason=draft.kind==='monitors'?'tankReviewChanged':'sensorNamesReviewChanged';
   clearSensorSettingsDraft(panel.open?reason:null);
  }else el('applySensorNames').disabled=!draft.changes.some(change=>change.check.checked);
 }
 return live;
}
function downloadSensorSettings(kind='names'){
 const live=gateSensorSettingsBackup();
 if(!live)return;
 const distances=kind==='monitors',format=distances?'grova-distance-monitors':'grova-sensor-names';
 const entries={};
 for(const [id,entry] of live[kind]){
  const value=distances?entry.config:entry.value;
  if(value)entries[id]=value;
 }
 if(Object.keys(entries).length&&!downloadJson({format,version:1,cube_id:state.cube_id,[kind]:entries},
    format+'.json',sensorSettingsFileKiB*1024))clearSensorSettingsDraft('restoreLarge',{size:sensorSettingsFileKiB});
}
function parseSensorSettings(text){
 const data=JSON.parse(text);
 const distances=data?.format==='grova-distance-monitors',kind=distances?'monitors':'names';
 if((!distances&&data?.format!=='grova-sensor-names')||data.version!==1||typeof data.cube_id!=='string'||
    Object.keys(data).length!==4||!data[kind]||Array.isArray(data[kind])||typeof data[kind]!=='object')throw Error();
 const rows=Object.entries(data[kind]);
 if(!rows.length||rows.length>96)throw Error();
 let fields=4+rows.length;
 for(const [id,value] of rows){
  if(distances){
   if((!parseSensorSource(id)&&!/^mqtt\/[a-z0-9]{1,18}$/.test(id))||
      !validDistanceSettings(value,distanceBounds(id)))throw Error();
   fields+=Object.keys(value).length;
  }else if((!parseSensorSource(id)&&!/^mqtt\/[a-z0-9]{1,18}\|[a-z0-9._]{1,48}$/.test(id))||
     typeof value!=='string'||!value||value!==value.trim()||!validSensorName(value))throw Error();
 }
 // Count separators outside quoted strings to catch duplicate JSON keys.
 if(text.replace(/"(?:\\.|[^"\\])*"/g,'').split(':').length-1!==fields)throw Error();
 return {kind,rows,cube:data.cube_id};
}
function distanceSummary(config){
 const parts=config.shape?[tankShapeTitle()]:[];
 for(const [key,label,unit] of [['empty','tankEmpty','mm'],['full','tankFull','mm'],['minimum','distanceThreshold','mm'],
   ['lowPercent','distanceLowLimit','%'],['capacityLitres','tankVolume','L']]){
  if(config[key]==null)continue;
  const limit=config[key].toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:17})+' '+unit;
  parts.push(uiFormat(label,{limit}));
 }
 return parts.join(' · ');
}
async function previewSensorSettings(file){
 if(!file||!gateSensorSettingsBackup())return;
 clearSensorSettingsDraft('restoreRead');
 if(file.size>sensorSettingsFileKiB*1024)return clearSensorSettingsDraft('restoreLarge',{size:sensorSettingsFileKiB});
 const draft={cube:state.cube_id,boot:state.boot_session_id,changes:[]};
 sensorSettingsDraft=draft;
 try{
  const bytes=await file.arrayBuffer();
  if(draft!==sensorSettingsDraft)return;
  const live=gateSensorSettingsBackup();
  if(draft!==sensorSettingsDraft)return;
  const {kind,rows,cube}=parseSensorSettings(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
  if(cube!==draft.cube)return clearSensorSettingsDraft('bindingNodeWrong');
  draft.kind=kind;
  const distances=kind==='monitors';
  let skipped=0;
  for(const [id,value] of rows){
   const current=live[kind].get(id);
   if(!current){skipped++;continue;}
   if(distances){
    const old=current.config;
    if(old&&Object.keys({...old,...value}).every(key=>old[key]===value[key]))continue;
   }else if(current.value===value)continue;
   const label=document.createElement('label'),check=document.createElement('input');
   label.className='row port-toggle';
   // Installation height and tank shape may have changed, even on the same port.
   check.type='checkbox';check.checked=!distances&&!current.value;
   const text=document.createElement('span'),origin=document.createElement('small');
   origin.textContent=id;
   const before=distances?current.config&&distanceSummary(current.config):current.value;
   const after=distances?distanceSummary(value):value;
   text.append(origin,document.createElement('br'),before?before+' → '+after:after);
   label.append(check,text);
   el('sensorNameChoices').append(label);
   draft.changes.push({...current,id,next:distances?JSON.stringify(value):value,check});
  }
  if(!draft.changes.length)return clearSensorSettingsDraft(skipped?'sensorNamesSkipped':'sensorNamesSame',{n:skipped});
  if(skipped)uiNote('sensorNameNotice','sensorNamesSkipped',{n:skipped});
  else el('sensorNameNotice').textContent='';
  el('sensorNameReview').hidden=false;
  gateSensorSettingsBackup();
 }catch{if(draft===sensorSettingsDraft)clearSensorSettingsDraft('sensorNamesInvalid');}
}
function applySensorSettings(){
 gateSensorSettingsBackup();
 if(!sensorSettingsDraft||el('applySensorNames').disabled)return;
 const n=saveSensorSettings(sensorSettingsDraft.kind,sensorSettingsDraft.changes);
 if(n===null)clearSensorSettingsDraft('sensorSettingsStorage');
 else clearSensorSettingsDraft('sensorNamesDone',{n});
}
function saveSensorSettings(kind,changes){
 const saved=[],distances=kind==='monitors';
 try{
  for(const change of changes){
   if(!change.check.checked)continue;
   localStorage.setItem(change.key,change.next);
   saved.push(change);
  }
 }catch{
  // Undo the preceding choices in reverse order when storage runs out.
  for(const {key,value} of saved.reverse()){
   try{if(value!==null&&value!=='')localStorage.setItem(key,value);else localStorage.removeItem(key);}catch{}
   if(!distances)sensorNames.delete(key);
  }
  if(distances)distanceSettingsChanged();else refreshSensorNames();
  return null;
 }
 if(!distances)for(const {key,next} of saved)sensorNames.set(key,next);
 if(distances)distanceSettingsChanged();else refreshSensorNames();
 return saved.length;
}
