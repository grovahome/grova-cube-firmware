// A .grovasensor file contains only chip data. A port and a successful, fresh
// test always belong to the current Core and are never imported from a file.
const sensorProfileLibrary=[
 {model:'BH1750',signal:'light.lux',addresses:[0x23,0x5C]},
 {model:'TMP102',signal:'climate.temperature_c',addresses:[0x48,0x49,0x4A,0x4B]},
 {model:'MCP9808',signal:'climate.temperature_c',addresses:[0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F]}
];
function sensorProfilePreset(model){
 return sensorProfileLibrary.find(p=>p.model.toLowerCase()===model.toLowerCase());
}
function profileTemplate(p,address){
 return p?{version:1,model:p.model,protocol:p.model.toLowerCase(),signal:p.signal,address:address??p.addresses[0]}:
  {version:1,model:el('driverModel').value.trim(),protocol:'register',signal:'climate.temperature_c',
   address,register:0,bytes:2,signed:false,endian:'be',shift:0,scale:1,offset:0};
}
function profileAddresses(p){
 return p.addresses.length>2?sensorAddress(p.addresses[0])+'–'+sensorAddress(p.addresses.at(-1)):
  p.addresses.map(sensorAddress).join(' / ');
}
function sensorProfileIssue(p){
 const bad=uiText('spFileError');
 if(!p||p.version!==1||typeof p.model!=='string'||typeof p.signal!=='string'||
    !Object.hasOwn(physicalSignals,p.signal))return bad;
 if(!/^[A-Za-z][A-Za-z0-9]{0,27}$/.test(p.model))return uiText('driverModelError');
 const preset=sensorProfilePreset(p.model);
 if(p.protocol!=='register'){
  if(Object.keys(p).length!==5||preset?.model!==p.model||p.protocol!==p.model.toLowerCase()||
    p.signal!==preset.signal)return bad;
  if(!preset.addresses.includes(p.address))
   return uiFormat('spAddressError',{model:p.model,addresses:profileAddresses(preset)});
 }else{
  if(preset||matchingDriver(p.model))return uiText('driverTaken');
  if(Object.keys(p).length!==12||typeof p.signed!=='boolean'||!['le','be'].includes(p.endian))return bad;
  if(![1,2].includes(p.bytes)||!Number.isInteger(p.register)||p.register<0||p.register>255||
    !Number.isInteger(p.shift)||p.shift<0||p.shift>=8*p.bytes)return uiText('spRegisterError');
  if(!Number.isFinite(p.scale)||!Number.isFinite(p.offset)||!Math.fround(p.scale)||
    (p.offset!==0&&!Math.fround(p.offset))||
    Math.abs(p.scale)>1e6||Math.abs(p.offset)>1e6)return uiText('spNumberError');
 }
 return driverAddressIssue(p.address);
}
function profilePort(channel){return Number.isInteger(channel)&&channel>=0&&channel<8;}
function profileSource(channel,p){return p.model+'@ch'+channel+'/'+sensorAddress(p.address);}
function profileActive(r){
 return r&&driverDraft?.runtime===r&&gateDriverWizard();
}
async function readSensorProfiles(r,allowRecovery=false){
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 const db=data?.sensor_profiles;
 if(!profileActive(r)||!response.ok||data.version!==1||data.cube_id!==driverDraft.cube||
    data.boot_session_id!==driverDraft.boot||!isUint32(db?.revision)||
    !(db.ready===true||allowRecovery&&db.ready===false&&db.job?.state==='idle')||
    !Number.isInteger(db.capacity)||db.capacity<1||!Array.isArray(db.items)||db.items.length>db.capacity||
    db.items.some(i=>!profilePort(i?.channel)||sensorProfileIssue(i.profile)||i.source!==profileSource(i.channel,i.profile)||
     assignedProfile(db,i.channel,i.profile.address)!==i))
  throw Error();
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
  if(mode==='file'&&!current.pending&&(current.page==='manage'||current.page==='edit'&&current.selection))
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
 showProfileEditor(r,profileTemplate(mode==='model'&&sensorProfilePreset(option)));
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
function showScannedSensors(r,{found,truncated}){
 r.scan={found,truncated};
 const free=found.filter(({channel,address})=>!assignedProfile(r.db,channel,address));
 profilePage(r,'scan',uiText('spScan'),uiText(free.length?'spSelect':'spEmpty'));
 if(truncated)el('profileFeedback').textContent=uiText('spTruncated');
 const suggest=sensorLibrary.suggestions(r);
 for(const {channel,address} of free){
  const preset=sensorProfileLibrary.find(p=>p.addresses.includes(address));
  const b=profileChoice(sensorPort({channel})+' · '+sensorAddress(address),
   preset?uiFormat('spMaybe',{model:preset.model})+' · '+uiSignal(preset.signal):uiText('spUnknown'),
   ()=>{
    r.selection={channel,address};
    showProfileEditor(r,profileTemplate(preset,address),channel);
   });
  b.dataset.profileChannel=channel;
  b.dataset.profileAddress=address;
  suggest(channel,address);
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
 el('profileOther').hidden=custom;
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
 profilePage(r,'edit',custom?uiText('spUnknown'):p.model,custom?uiText('spRegisterHint'):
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
   const {channel,profile}=payload,{value}=job,{min,max,unit}=physicalSignals[profile.signal];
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
