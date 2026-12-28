// Display names belong to this browser. Match against the live inventory,
// never enumerate unrelated storage keys or use a file value as a storage key.
let sensorNameDraft=null;
const sensorNameFileKiB=32;
function currentSensorNames(){
 const names=new Map();
 function add(source,signal){
  const key=sensorNameKey(source,signal);
  if(!key)return;
  const name=localStorage.getItem(key)||'';
  if(validSensorName(name))names.set(signal?seriesKey({source,signal}):source,{key,name});
 }
 for(const sensor of state.devices){
  if(sensor.source&&sensor.ready&&!sensor.binding_required)add(sensor.source);
 }
 if(!dashboardRole)for(const {id,signal} of liveMqttBindings()||[])add('mqtt/'+id,signal);
 return names;
}
function clearSensorNameDraft(message,values={}){
 sensorNameDraft=null;
 el('sensorNameReview').hidden=true;
 el('sensorNameChoices').replaceChildren();
 el('applySensorNames').disabled=true;
 if(message)uiNote('sensorNameNotice',message,values);
 else el('sensorNameNotice').textContent='';
}
function gateSensorNameBackup(){
 const panel=el('sensorNameBackup');
 if(!panel.open&&!sensorNameDraft)return;
 let names=null,reason='restoreStale';
 if(panel.open&&freshSetupStatus()&&state.cube_id&&state.boot_session_id){
  try{names=currentSensorNames();}catch{reason='redStorage';}
 }
 el('openSensorNames').disabled=!names;
 el('downloadSensorNames').disabled=!names||![...names.values()].some(entry=>entry.name);
 const hint=!names?uiText(reason==='redStorage'?'redStorage':'redOffline'):
  el('downloadSensorNames').disabled?uiText('sensorNamesEmpty'):'';
 if(el('sensorNameAvailability').textContent!==hint)el('sensorNameAvailability').textContent=hint;
 const draft=sensorNameDraft;
 if(draft){
  const changed=draft.changes.find(change=>names?.get(change.id)?.name!==change.name);
  if(!names||draft.cube!==state.cube_id||draft.boot!==state.boot_session_id||changed){
   if(changed&&names?.has(changed.id))reason='sensorNamesReviewChanged';
   clearSensorNameDraft(panel.open?reason:null);
  }else el('applySensorNames').disabled=!draft.changes.some(change=>change.check.checked);
 }
 return names;
}
function downloadSensorNames(){
 const live=gateSensorNameBackup();
 if(!live||el('downloadSensorNames').disabled)return;
 const names=Object.fromEntries([...live].filter(([,entry])=>entry.name).map(([id,entry])=>[id,entry.name]));
 downloadJson({format:'grova-sensor-names',version:1,cube_id:state.cube_id,names},'grova-sensor-names.json',sensorNameFileKiB*1024);
}
function parseSensorNames(text){
 const data=JSON.parse(text);
 if(data?.format!=='grova-sensor-names'||data.version!==1||typeof data.cube_id!=='string'||
    Object.keys(data).length!==4||!data.names||Array.isArray(data.names)||typeof data.names!=='object')throw Error();
 const rows=Object.entries(data.names);
 // Count separators outside quoted names to detect keys collapsed by JSON.parse.
 const fields=text.replace(/"(?:\\.|[^"\\])*"/g,'').split(':').length-1;
 if(!rows.length||rows.length>96||fields!==4+rows.length)throw Error();
 for(const [id,name] of rows){
  if(!/^(?:[A-Za-z0-9]{1,28}@(?:root0|ch[0-7])\/0x[0-9A-F]{2}|mqtt\/[a-z0-9]{1,18}\|[a-z0-9._]{1,48})$/.test(id)||
     typeof name!=='string'||!name||name!==name.trim()||!validSensorName(name))throw Error();
 }
 return data;
}
async function previewSensorNames(file){
 if(!file||!gateSensorNameBackup())return;
 clearSensorNameDraft('restoreRead');
 if(file.size>sensorNameFileKiB*1024)return clearSensorNameDraft('restoreLarge',{size:sensorNameFileKiB});
 const draft={cube:state.cube_id,boot:state.boot_session_id,changes:[]};
 sensorNameDraft=draft;
 try{
  const bytes=await file.arrayBuffer();
  if(draft!==sensorNameDraft)return;
  const live=gateSensorNameBackup();
  if(draft!==sensorNameDraft)return;
  const data=parseSensorNames(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
  if(data.cube_id!==draft.cube)return clearSensorNameDraft('bindingNodeWrong');
  let skipped=0;
  for(const [id,next] of Object.entries(data.names)){
   const current=live.get(id);
   if(!current){skipped++;continue;}
   if(current.name===next)continue;
   const label=document.createElement('label'),check=document.createElement('input');
   label.className='row port-toggle';
   check.type='checkbox';check.checked=!current.name;
   const text=document.createElement('span'),origin=document.createElement('small');
   origin.textContent=id;
   text.append(origin,document.createElement('br'),current.name?current.name+' → '+next:next);
   label.append(check,text);
   el('sensorNameChoices').append(label);
   draft.changes.push({...current,id,next,check});
  }
  if(!draft.changes.length)return clearSensorNameDraft(skipped?'sensorNamesSkipped':'sensorNamesSame',{n:skipped});
  if(skipped)uiNote('sensorNameNotice','sensorNamesSkipped',{n:skipped});
  else el('sensorNameNotice').textContent='';
  el('sensorNameReview').hidden=false;
  gateSensorNameBackup();
 }catch{if(draft===sensorNameDraft)clearSensorNameDraft('sensorNamesInvalid');}
}
function applySensorNames(){
 gateSensorNameBackup();
 if(!sensorNameDraft||el('applySensorNames').disabled)return;
 const saved=[];
 try{
  for(const change of sensorNameDraft.changes){
   if(!change.check.checked)continue;
   localStorage.setItem(change.key,change.next);
   saved.push(change);
  }
 }catch{
  // Undo the preceding choices in reverse order when storage runs out.
  for(const {key,name} of saved.reverse()){
   try{if(name)localStorage.setItem(key,name);else localStorage.removeItem(key);}catch{}
   sensorNames.delete(key);
  }
  clearSensorNameDraft('sensorNameStorage');
  refreshSensorNames();
  return;
 }
 for(const {key,next} of saved)sensorNames.set(key,next);
 clearSensorNameDraft('sensorNamesDone',{n:saved.length});
 refreshSensorNames();
}
