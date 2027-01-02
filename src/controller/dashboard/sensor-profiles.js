// A .grovasensor file contains only chip data. A port and a successful, fresh
// test always belong to the current Core and are never imported from a file.
function profilePort(channel){return Number.isInteger(channel)&&channel>=0&&channel<8;}
function profileSource(channel,p){return p.model+'@ch'+channel+'/'+sensorAddress(p.address);}
function profileActive(r){
 return r&&driverDraft?.runtime===r&&gateDriverWizard();
}
function validProfileDb(db,allowRecovery=false,models=driverDraft?.models||[]){
 return isUint32(db?.revision)&&(db.ready===true||allowRecovery&&db.ready===false&&db.job?.state==='idle')&&
  Number.isInteger(db.capacity)&&db.capacity>0&&Array.isArray(db.items)&&db.items.length<=db.capacity&&
  db.items.every(i=>profilePort(i?.channel)&&!sensorProfileIssue(i.profile,models)&&i.source===profileSource(i.channel,i.profile)&&
   assignedProfile(db,i.channel,i.profile.address)===i);
}
async function readSensorProfiles(r,allowRecovery=false){
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 const db=data?.sensor_profiles;
 if(!profileActive(r)||!response.ok||data.version!==1||data.cube_id!==driverDraft.cube||
    data.boot_session_id!==driverDraft.boot||!validProfileDb(db,allowRecovery))throw Error();
 return db;
}
function profilePage(r,page,title,hint=''){
 r.page=page;
 el('profileHeading').textContent=title;
 el('profileHint').textContent=hint;
 el('profileFeedback').textContent=el('profileError').textContent='';
 el('profileChoices').replaceChildren();
 el('profileEdit').hidden=page!=='edit';
 el('profileConfirmRemove').hidden=page!=='remove';
 el('profileSetup').hidden=page!=='saved';
 el('profileExport').hidden=!['edit','remove','saved'].includes(page);
 el('driverWizard').scrollTop=0;
 el('profileHeading').focus({preventScroll:true});
 gateSensorProfiles(r);
}
function assignedProfile(db,channel,address){
 return db.items.find(item=>item.channel===channel&&item.profile.address===address);
}
function sameSensorProfile(a,b){
 return Object.entries(a).every(([k,v])=>k==='scale'||k==='offset'?Math.fround(v)===Math.fround(b[k]):v===b[k]);
}
function remainingProfiles(r){
 if(r.db.items.length>=r.db.capacity)return false;
 if(r.backup)return r.backup.some(entry=>!installedProfile(r,entry));
 return r.scan?.found.some(({channel,address})=>!assignedProfile(r.db,channel,address));
}
function returnToProfileList(r){
 r.selection=r.entry=r.test=null;
 if(r.backup)showBackupProfiles(r);
 else showScannedSensors(r,r.scan);
}
function continueSensorProfiles(){
 const r=driverDraft?.runtime;
 if(!profileActive(r)||r.pending||r.page!=='saved'||!remainingProfiles(r))return;
 returnToProfileList(r);
}
function closeSensorProfiles(){
 const r=driverDraft?.runtime;
 if(!r)return;
 if((r.selection||r.entry)&&!r.pending&&r.page!=='saved'&&profileActive(r))return returnToProfileList(r);
 delete driverDraft.runtime;
 showDriverStep(0);
}
async function openSensorProfiles(mode,option,source){
 if(!gateDriverWizard()||driverDraft.step||mode==='file'&&!option)return;
 const current=driverDraft.runtime;
 if(current){
  if(mode==='file'&&!current.pending&&(current.page==='manage'||current.selection&&['edit','choose'].includes(current.page)))
   return importSensorProfile(current,option);
  return;
 }
 const r=driverDraft.runtime={pending:true};
 gateDriverWizard();
 profilePage(r,'loading',uiText('guideLoading'));
 try{r.db=await readSensorProfiles(r,mode==='manage');}
 catch{
  if(profileActive(r))profilePage(r,'error',uiText('spUnavailable'));
  return;
 }
 if(!profileActive(r))return;
 r.pending=false;
 if(!r.db.ready)return profilePage(r,'recovery',uiText('spManage'),uiText('spStorage'));
 if(mode==='file')return importSensorProfile(r,option);
 if(mode==='model'&&source){
  const item=r.db.items.find(i=>i.source===source);
  if(!item)return profilePage(r,'error',uiText('spChanged'));
  return showProfileEditor(r,item.profile,undefined,true);
 }
 if(mode==='scan'){
  profilePage(r,'scan',uiText('spScan'));
  return runSensorProfile('scan');
 }
 if(mode==='manage')return showInstalledSensors(r);
 if(mode==='library')return sensorLibrary.show(r);
 const preset=mode==='model'&&sensorProfilePreset(option);
 showProfileEditor(r,profileTemplate(preset),undefined,!!preset);
}
function profileChoice(title,details,action){
 const b=button(el('profileChoices'),'',()=>{if(b.isConnected&&profileActive(driverDraft?.runtime))action();});
 const name=document.createElement('strong'),caption=document.createElement('small');
 name.textContent=title;caption.textContent=details;
 b.type='button';
 b.append(name,caption);
 return b;
}
function otherSensorProfile(){
 const r=driverDraft?.runtime;
 if(!profileActive(r)||r.pending||r.page!=='edit'||!r.selection)return;
 showProfileEditor(r,profileTemplate(null,r.selection.address),r.selection.channel);
}
function chooseScannedProfile(r,slot,candidates){
 const {channel,address}=slot;
 r.selection={channel,address};
 const use=entry=>{
  showProfileEditor(r,entry?.profile||profileTemplate(null,address),channel,!!entry);
  if(entry?.personal)el('profileHint').textContent+=' '+entry.name+' · '+entry.description;
 };
 if(candidates.length<=1)return use(candidates[0]);
 profilePage(r,'choose',sensorPort(slot)+' · '+sensorAddress(address),studioText(
  'Prüfe die Aufschrift auf dem Modul und wähle das passende Profil.',
  'Check the marking on the module and choose its profile.'));
 for(const entry of candidates){
  const {name,description,profile}=entry;
  const b=profileChoice(name,[description,uiSignal(profile.signal)].filter(Boolean).join(' · '),()=>use(entry));
  b.dataset.suggestedTemplate=name;
 }
 profileChoice(uiText('spOther'),uiText('spUnknown'),()=>use()).id='profileChooseOther';
 profileChoice(uiText('spOpen'),'.grovasensor',()=>el('profileImport').click()).id='profileChooseFile';
}
function showScannedSensors(r,{found,truncated}){
 const free=new Map();
 for(const entry of found){
  const {channel,address}=entry;
  if(!assignedProfile(r.db,channel,address))free.set(channel+'/'+address,entry);
 }
 r.scan={found:[...free.values()],truncated};
 profilePage(r,'scan',uiText('spScan'),uiText(free.size?'spSelect':'spEmpty'));
 if(truncated)el('profileFeedback').textContent=uiText('spTruncated');
 const own=sensorLibrary.scanTemplates();
 for(const slot of free.values()){
  const {channel,address}=slot;
  const candidates=profileSuggestions(address,own);
  const models=[...new Set(candidates.map(c=>c.profile.model))];
  const signals=[...new Set(candidates.map(c=>uiSignal(c.profile.signal)))];
  const guess=models.slice(0,3).join(' / ')+(models.length>3?' …':'');
  const ownName=candidates.length===1&&candidates[0].personal?candidates[0].name:'';
  const caption=guess?[uiFormat('spMaybe',{model:guess}),ownName,...signals].filter(Boolean).join(' · '):uiText('spUnknown');
  const b=profileChoice(sensorPort(slot)+' · '+sensorAddress(address),caption,
   ()=>chooseScannedProfile(r,slot,candidates));
  b.dataset.profileChannel=channel;
  b.dataset.profileAddress=address;
 }
}
function showInstalledSensors(r){
 profilePage(r,'manage',uiText('spManage'),r.db.items.length?
  uiFormat('spCount',{n:r.db.items.length,total:r.db.capacity}):uiText('spBackupEmpty'));
 for(const item of r.db.items){
  const {profile:p,source,channel}=item,card=document.createElement('section');
  const caption=document.createElement('strong');
  caption.textContent=sourceWithName(source,p.model)+' · '+sensorPort({channel})+' · '+sensorAddress(p.address);
  card.append(caption);
  el('profileChoices').append(card);
  const setup=button(card,'',()=>{if(setup.isConnected&&r.page==='manage')setupProfileSensor(source);});
  setup.dataset.profileSetup=source;
  button(card,uiText('spExport'),()=>exportSensorProfile(p));
  sensorLibrary.actions(card,r,()=>p);
  const remove=button(card,uiText('vRemove'),()=>{
   if(!profileActive(r)||!remove.isConnected)return;
   r.item=item;
   profilePage(r,'remove',uiFormat('spRemove',{model:p.model}),
    uiFormat('spRemoveHint',{port:sensorPort({channel}),address:sensorAddress(p.address)}));
  });
  remove.dataset.profileRemove=source;
  remove.disabled=!canConfigure;
 }
 gateSensorProfiles(r);
}
function profileReady(source){
 return state.devices.some(d=>d.source===source&&d.ready&&sensorIdentityMatches(d));
}
function setupProfileSensor(source=driverDraft?.runtime?.item?.source){
 if(!profileActive(driverDraft?.runtime)||!profileReady(source))return;
 el('driverWizard').close();
 openSensorAssistant(source);
}
function showProfileEditor(r,p,channel,imported=false){
 const preset=sensorProfilePreset(p.model),custom=p.protocol==='register';
 r.base=p;
 el('profileSwap').hidden=!r.selection;
 el('profileOther').hidden=custom&&!imported;
 el('profileRegisterForm').hidden=!custom;
 el('profileChannel').replaceChildren(new Option(uiText('spPick'),''),...Array.from({length:8},
  (_,i)=>new Option(sensorPort({channel:i}),i)));
 el('profileChannel').value=channel??'';
 el('profileAddress').value=p.address===undefined?'':sensorAddress(p.address);
 if(custom){
  el('profileSignal').replaceChildren(...Object.entries(physicalSignals).map(([signal,{unit}])=>
   new Option(uiSignal(signal)+(unit==='index'?'':' · '+uiUnit(unit)),signal)));
  for(const key of ['Model','Signal','Bytes','Shift','Scale','Offset','Endian'])el('profile'+key).value=p[key.toLowerCase()];
  el('profileRegister').value=sensorAddress(p.register);
  el('profileSigned').checked=p.signed;
  el('profileDecoder').open=!imported;
 }
 profilePage(r,'edit',custom&&!preset?uiText('spUnknown'):p.model,custom?uiText('spRegisterHint'):
  uiFormat('spDetails',{signal:uiSignal(p.signal),addresses:profileAddresses(preset)}));
 editSensorProfile();
}
function profileFields(r){
 const value=key=>el('profile'+key).value.trim();
 const byte=key=>/^(0x[0-9a-f]{1,2}|\d+)$/i.test(value(key))?Number(value(key)):NaN;
 const decimal=key=>{
  const n=value(key).replace(',','.');
  return /^[+-]?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?$/i.test(n)?Number(n):NaN;
 };
 const profile={...r.base,address:byte('Address')};
 if(r.base.protocol==='register')Object.assign(profile,{model:value('Model'),signal:value('Signal'),
  register:byte('Register'),bytes:Number(value('Bytes')),signed:el('profileSigned').checked,endian:value('Endian'),
  shift:byte('Shift'),scale:decimal('Scale'),offset:decimal('Offset')});
 return {profile,channel:value('Channel')===''?null:Number(value('Channel'))};
}
function editSensorProfile(){
 const r=driverDraft?.runtime;
 if(r?.page!=='edit'||r.pending||!profileActive(r))return;
 r.test=null;
 el('profileFeedback').textContent='';
 const {profile:p,channel}=profileFields(r);
 const message=sensorProfileIssue(p);
 el('profileError').textContent=!p.model||!el('profileAddress').value?'':message;
 r.invalid=!!message;
 r.occupied=!!assignedProfile(r.db,channel,p.address);
 gateSensorProfiles(r);
}
function exportSensorProfile(p){
 const r=driverDraft?.runtime;
 if(!profileActive(r))return;
 const profile=p||(r.page==='edit'?profileFields(r).profile:r.item?.profile);
 if(sensorProfileIssue(profile))return;
 const file=profile.model+'.grovasensor';
 if(downloadJson(profile,file,2048)&&!r.test)el('profileFeedback').textContent=uiFormat('spExported',{file});
}
function reviewProfileReset(){
 const r=driverDraft?.runtime;
 if(!profileActive(r)||r.page!=='recovery'||r.db.ready!==false||profileBlock(r))return;
 profilePage(r,'reset',uiText('spManage'),uiText('spResetWarning'));
}
function profileBlock(r){
 if(!canConfigure)return 'spAccess';
 if(!confirmedPause(state))return 'setupPause';
 if(r.page==='edit'){
  if(r.occupied)return 'spOccupied';
  if(r.db.items.length>=r.db.capacity)return 'spFull';
 }
 return '';
}
function gateSensorProfiles(r){
 const editing=r.page==='edit',saved=r.page==='saved';
 const recovery=r.page==='recovery'||r.page==='reset';
 const warning=editing||r.page==='remove'||r.page==='scan'||recovery?profileBlock(r):'';
 el('profileBackupTools').hidden=r.page!=='manage';
 el('profileBackupSave').disabled=!r.db?.items.length;
 el('profileRescan').hidden=r.page!=='scan'||r.pending;
 el('profileRescan').disabled=!!warning||busy;
 el('profileContinue').hidden=!saved||!remainingProfiles(r);
 el('profileRetry').hidden=r.page!=='recovery';
 el('profileReset').hidden=r.page!=='recovery'||!!warning||busy;
 el('profileConfirmReset').hidden=r.page!=='reset'||!!warning||busy;
 el('profileControls').disabled=!!r.pending;
 if(editing&&r.test&&performance.now()-r.test.at>=120000){
  r.test=null;
  el('profileFeedback').textContent='';
  el('profileError').textContent=uiText('spExpired');
 }
 const tested=editing&&!!r.test;
 el('profileLocal').hidden=el('profileSave').hidden=!tested;
 el('profileTest').hidden=!editing||tested;
 el('profileTest').disabled=!!warning||busy||!!r.invalid||!el('profileChannel').value;
 el('profileSave').disabled=el('profileConfirmRemove').disabled=!!warning||busy;
 if(r.page==='remove')sensorReplacement.reviewRemoval(r.item.source);
 el('profileExport').disabled=editing&&!!r.invalid;
 sensorLibrary.gate(r,editing,saved);
 if(r.page==='manage'){
  for(const setup of el('profileChoices').querySelectorAll('[data-profile-setup]')){
   setup.disabled=!profileReady(setup.dataset.profileSetup);
   const label=uiText(setup.disabled?'spNotReady':'assistantSetup');
   if(setup.textContent!==label)setup.textContent=label;
  }
 }
 const waiting=saved&&!profileReady(r.item.source);
 el('profileSetup').disabled=waiting;
 const note=warning||waiting&&'spWaiting';
 el('profileLimit').textContent=note?uiText(note):'';
}
async function waitForProfileJob(r,id,scan){
 const end=performance.now()+(scan?45000:12000);
 while(profileActive(r)&&performance.now()<end){
  const db=await readSensorProfiles(r);
  if(db.revision!==r.db.revision||db.job?.id!==id)throw Error('spChanged');
  if(db.job.state==='done')return db.job;
  if(db.job.state!=='busy')break;
  await new Promise(resolve=>setTimeout(resolve,500));
 }
 throw Error();
}
async function runSensorProfile(action){
 const r=driverDraft?.runtime;
 if(!profileActive(r)||r.pending||busy||profileBlock(r))return;
 const scan=action==='scan',test=action==='test',remove=action==='remove',reset=action==='reset';
 if(r.page!==(scan?'scan':remove?'remove':reset?'reset':'edit'))return;
 const payload={cmd:'sensor_profile',action,boot_session_id:driverDraft.boot,expected_revision:r.db.revision};
 if(!remove&&!reset)payload.id=crypto.getRandomValues(new Uint32Array(1))[0]||1;
 let local;
 if(reset)payload.confirm=true;
 else if(remove){
  if(sensorReplacement.reviewRemoval(r.item.source))return;
  payload.source=r.item.source;
 }
 else if(!scan){
  const fields=profileFields(r);
  if(!profilePort(fields.channel)||sensorProfileIssue(fields.profile))return editSensorProfile();
  Object.assign(payload,fields);
  if(!test){
   if(!r.test)return;
   if(r.test.signature!==JSON.stringify(fields))return editSensorProfile();
   payload.id=r.test.id;
   local={name:el('profileName').value.trim(),pin:el('profilePin').checked};
   if(!validSensorName(local.name)){el('profileError').textContent=uiText('sensorNameInvalid');return;}
  }
 }
 r.pending=true;
 if(scan){
  r.scan=null;
  el('profileChoices').replaceChildren();
  el('profileHint').textContent='';
 }
 el('profileError').textContent='';
 const feedback=el('profileFeedback');
 feedback.textContent=uiText(scan?'spScanning':test?'spTesting':'cmdWait');
 gateSensorProfiles(r);
 try{
  if(reset){
   const latest=await readSensorProfiles(r,true);
   if(!profileActive(r)||profileBlock(r)||r.db.ready||latest.ready||latest.revision!==r.db.revision)throw Error('spChanged');
  }
  // Test and save must send the same float32 calibration, even for short
  // decimals such as 0.15. Keep the form signature bound to the user's input.
  const p=payload.profile;
  const command=p?.protocol==='register'?
   {...payload,profile:{...p,scale:Math.fround(p.scale),offset:Math.fround(p.offset)}}:payload;
  if(!await send(command,{requireReadback:true})||!profileActive(r))throw Error();
  if(scan||test){
   const job=await waitForProfileJob(r,payload.id,scan);
   if(!profileActive(r))return;
   if(scan){
    if(!Array.isArray(job.found)||job.found.some(i=>!profilePort(i?.channel)||driverAddressIssue(i.address)))throw Error();
    return showScannedSensors(r,job);
   }
   const {channel,profile}=payload,{value}=job,{min,max,unit}=sensorLimits(profile.model,profile.signal);
   if(!Number.isFinite(value)||value<min||value>max)throw Error();
   const signature=JSON.stringify({profile,channel});
   if(signature!==JSON.stringify(profileFields(r)))throw Error('spChanged');
   r.test={id:job.id,signature,at:performance.now()};
   el('profileName').value='';
   el('profilePin').checked=false;
   feedback.textContent=uiFormat('spSample',{value:uiMeasure(value,unit==='index'?'':unit)});
  }else{
   const db=await readSensorProfiles(r);
   if(!profileActive(r))return;
   if(db.revision!==r.db.revision+1)throw Error('spChanged');
   if(remove||reset){
    if(reset?db.items.length:db.items.some(item=>item.source===payload.source))throw Error();
    r.db=db;
    showInstalledSensors(r);
    feedback.textContent=uiText(reset?'spResetDone':'spRemoved');
   }else{
    const item=db.items.find(i=>i.source===profileSource(payload.channel,payload.profile));
    if(!item||!sameSensorProfile(payload.profile,item.profile))throw Error();
    r.db=db;
    if(r.entry)r.restored.set(r.entry,item);
    r.item=item;
    r.test=null;
    profilePage(r,'saved',uiFormat('spSaved',{model:item.profile.model,port:sensorPort(item)}),uiText('spSavedHint'));
    applyProfilePreferences(item,local);
   }
  }
 }catch(error){
  if(!profileActive(r))return;
  r.test=null;
  feedback.textContent='';
  el('profileError').textContent=uiText(error.message==='spChanged'?'spChanged':scan?'spScanError':test?'spFailed':'spUnconfirmed');
 }finally{
  r.pending=false;
  if(profileActive(r)){
   gateSensorProfiles(r);
   if(el('profileError').textContent)el('profileError').focus();
   else if(r.test&&r.page==='edit'){
    feedback.focus({preventScroll:true});
    el('profileSave').scrollIntoView({block:'nearest'});
   }
  }
 }
}
function applyProfilePreferences({source,profile},{name,pin}){
 if(name){
  const key=sensorNameKey(source);
  try{
   if(!key||storedSensorName(key))throw Error();
   localStorage.setItem(key,name);
   sensorNames.set(key,name);
   refreshSensorNames();
  }catch{el('profileError').textContent=uiText('sensorNameStorage');}
 }
 if(pin){
  const issue=setSourceCards([seriesKey({source,signal:profile.signal})],true,{first:true});
  if(issue)el('profileError').textContent=uiText(issue);
 }
}
