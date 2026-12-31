// Portable profiles omit the port. A backup remembers ports only as suggestions.
// Neither format can authorize a measurement or restore a successful test.
const sensorBackupFormat='grova.i2c-profiles',sensorBackupBytes=8192;
async function downloadProfileBackup(){
 const r=driverDraft?.runtime;
 if(!profileActive(r)||r.page!=='manage'||r.pending||!r.db.items.length)return;
 r.pending=true;
 gateSensorProfiles(r);
 const error=el('profileError'),feedback=el('profileFeedback');
 error.textContent=feedback.textContent='';
 try{
  // Do not export the cached list after another tab has edited the Core.
  const db=await readSensorProfiles(r);
  if(!profileActive(r))return;
  if(db.revision!==r.db.revision){
   r.db=db;
   showInstalledSensors(r);
   error.textContent=uiText('spChanged');
   return;
  }
  const items=db.items.map(({channel,profile})=>({channel,profile}));
  const file='GROVA-Sensorprofile.json';
  if(!downloadJson({format:sensorBackupFormat,version:1,items},file,sensorBackupBytes))throw Error();
  feedback.textContent=uiFormat('spBackupDownloaded',{file});
 }catch{
  if(profileActive(r))error.textContent=uiText('spUnavailable');
 }finally{
  r.pending=false;
  if(profileActive(r))gateSensorProfiles(r);
 }
}
function validProfileBackup(data,keys){
 if(data.format!==sensorBackupFormat||data.version!==1||Object.keys(data).length!==3||
    !Array.isArray(data.items)||!data.items.length||data.items.length>4)return false;
 const seen=new Set();
 let expected=3;
 for(const entry of data.items){
  if(!profilePort(entry?.channel)||Object.keys(entry).length!==2||sensorProfileIssue(entry.profile))return false;
  const slot=entry.channel+'/'+entry.profile.address;
  if(seen.has(slot))return false;
  seen.add(slot);
  expected+=2+Object.keys(entry.profile).length;
 }
 return keys===expected;
}
async function importSensorProfile(r,file){
 r.pending=true;
 r.test=null;
 gateSensorProfiles(r);
 let reason=r.page==='manage'?'spBackupInvalid':'spFileError';
 try{
  if(file.size>sensorBackupBytes)throw Error();
  if(r.page==='manage'){
   reason='spUnavailable';
   const db=await readSensorProfiles(r);
   if(!profileActive(r))return;
   r.db=db;
   showInstalledSensors(r);
   reason='spBackupInvalid';
  }
  const text=new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer());
  if(!profileActive(r))return;
  const p=JSON.parse(text);
  // All allowed string values and keys in both v1 schemas exclude colons.
  // An extra separator therefore indicates a duplicate or unexpected field.
  const keys=text.split(':').length-1;
  r.pending=false;
  if(p?.format!==undefined||p?.items!==undefined){
   reason=r.selection?'spBackupSingle':'spBackupInvalid';
   if(r.selection||!validProfileBackup(p,keys))throw Error();
   r.backup=p.items;
   r.restored=new Map();
   return showBackupProfiles(r);
  }
  if(file.size>2048||sensorProfileIssue(p)||keys!==Object.keys(p).length)throw Error();
  const original=p.address;
  if(r.selection)p.address=r.selection.address;
  const issue=sensorProfileIssue(p);
  if(issue){
   profilePage(r,'error',uiText('spOpen'));
   el('profileError').textContent=issue;
   return;
  }
  showProfileEditor(r,p,r.selection?.channel,true);
  if(original!==p.address)el('profileHint').textContent+=' '+uiFormat('spFoundAddress',{
   file:sensorAddress(original),found:sensorAddress(p.address)});
 }catch{
  if(!profileActive(r))return;
  r.pending=false;
  if(r.page==='manage')gateSensorProfiles(r);
  else profilePage(r,'error',uiText('spOpen'));
  el('profileFeedback').textContent='';
  el('profileError').textContent=uiText(reason);
 }
}
function installedProfile(r,entry){
 const prior=assignedProfile(r.db,entry.channel,entry.profile.address);
 return r.restored.get(entry)||(prior&&sameSensorProfile(entry.profile,prior.profile)?prior:null);
}
function showBackupProfiles(r){
 profilePage(r,'backup',uiText('spBackupTitle'),uiText('spBackupHelp'));
 const full=r.db.items.length>=r.db.capacity;
 for(const entry of r.backup){
  const {channel,profile}=entry;
  const installed=installedProfile(r,entry);
  const taken=assignedProfile(r.db,channel,profile.address);
  const label=installed||entry;
  const details=installed?uiText('spInstalled'):full?uiText('spFull'):taken?uiText('spChoosePort'):uiSignal(profile.signal);
  const b=profileChoice(label.profile.model+' · '+sensorPort(label)+' · '+sensorAddress(label.profile.address),
   details,()=>{
    r.entry=entry;
    showProfileEditor(r,profile,taken?undefined:channel,true);
    if(taken)el('profileHint').textContent=uiFormat('spBackupPort',{port:sensorPort(entry)});
   });
  b.dataset.backupSource=profileSource(channel,profile);
  b.disabled=!!installed||full;
 }
}
