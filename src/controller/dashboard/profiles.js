let profilePreviewGeneration=0,refreshProfileBindingStatus=null,pendingProfileSave=null;
let catalogEntries=[];
async function loadProfileCatalog(){
 const button=el('loadProfileCatalog'),choices=el('profileCatalogChoices'),status=el('profileCatalogStatus');
 if(button.disabled)return;
 button.disabled=true;
 choices.hidden=true;
 catalogEntries=[];
 uiNote(status,'catLoading');
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
 try{
  const response=await fetch('/api/v1/profiles/catalog',{
   cache:'no-store',redirect:'error',signal:controller.signal
  });
  if(!response.ok||!response.body)throw Error();
  const reader=response.body.getReader(),decoder=new TextDecoder('utf-8',{fatal:true});
  let raw='',size=0;
  for(;;){
   const {done,value}=await reader.read();
   if(done)break;
   size+=value.byteLength;
   if(size>65536)throw Error();
   raw+=decoder.decode(value,{stream:true});
  }
  const catalog=JSON.parse(raw+decoder.decode());
  if(catalog?.format!=='grova-bundled-profile-catalog'||catalog.schema_version!==1||
     !Array.isArray(catalog.profiles)||!catalog.profiles.length||catalog.profiles.length>24)throw Error();
  const metadata=['id','version','name','category','author','license'],identities=new Set();
  const select=el('profileCatalogEntry');
  const options=catalog.profiles.map((entry,index)=>{
   if(typeof entry?.profile!=='string'||metadata.some(key=>typeof entry[key]!=='string'||!entry[key].trim()))throw Error();
   if(new TextEncoder().encode(entry.profile).byteLength>12288)throw Error();
   const profile=JSON.parse(entry.profile);
   const identity=JSON.stringify([entry.id,entry.version]);
   if(profile?.format!=='grova-application-profile'||![1,2].includes(profile.schema_version)||
      metadata.some(key=>profile[key]!==entry[key])||identities.has(identity))throw Error();
   identities.add(identity);
   return new Option(entry.name+' · '+entry.version+' · '+entry.license,String(index));
  });
  catalogEntries=catalog.profiles;
  select.replaceChildren(...options);
  choices.hidden=false;
  status.textContent='';
 }catch{
  uiNote(status,'catFailed');
 }finally{
  clearTimeout(timer);
  controller.abort();
  button.disabled=false;
 }
}
function previewCatalogEntry(){
 const entry=catalogEntries[el('profileCatalogEntry').value];
 if(!entry)return;
 el('applicationProfileFile').value='';
 previewApplicationProfile(new Blob([entry.profile],{type:'application/json'}));
}
function profileRolesMatch(profile,report){
 for(const kind of ['sensor_roles','device_roles']){
  const declared=profile[kind]||{},roles=report[kind],sensor=kind==='sensor_roles';
  if(!onlyFields(roles,...Object.keys(declared)))return false;
  for(const [id,role] of Object.entries(roles)){
   const field=sensor?'quantity':'capability';
   if(role?.required!==declared[id].required||role[field]!==declared[id][field]||!Array.isArray(role.candidates))return false;
   const seen=new Set();
   for(const row of role.candidates){
    const key=sensor?row?.source:row?.slot;
    if(seen.has(key)||(sensor?typeof key!=='string'||!key||typeof row.quality!=='string':
     !isUint32(key)||key>=7||typeof row.name!=='string'||!row.name))return false;
    seen.add(key);
   }
  }
 }
 return true;
}
function profileDevice(configuration,slot){
 return slot>=5?configuration?.fan_ports?.[slot-5]:configuration?.equipment?.find(row=>row.id==='dev'+(slot+1));
}
function profileChangesMatch(payload,preview,report){
 const {profile,sensor_bindings,device_bindings}=payload;
 const {configuration,changes}=preview;
 const pending=new Set(Object.keys(profile.automation||{}).filter(id=>Object.hasOwn(device_bindings,id)));
 if(!Array.isArray(changes)||!changes.length||changes.length!==pending.size||!Array.isArray(configuration?.equipment)||
    !Array.isArray(configuration.fan_ports)||configuration.fan_ports.length!==2)return false;
 for(const change of changes){
  if(!pending.delete(change?.role)||device_bindings[change.role]!==change.slot)return false;
  const device=profileDevice(configuration,change.slot),expected=profile.automation[change.role];
  const role=report.device_roles[change.role],choice=role.candidates.find(row=>row.slot===change.slot);
  const local=device?.automation;
  if(!choice||choice.name!==change.name||device?.name!==change.name||device.mode!=='automatic'||
     change.zone!==role.zone||change.zone!==undefined&&device.zone!==change.zone||
     !onlyFields(local,...Object.keys(expected))||!Array.isArray(local.rules)||
     local.rules.length!==change.rule_count||change.rule_count!==expected.rules.length)return false;
  for(const key of Object.keys(expected))if(key!=='rules'&&local[key]!==expected[key])return false;
  for(const [index,{sensor_role,...rule}] of expected.rules.entries()){
   const actual=local.rules[index];
   if(!onlyFields(actual,'source','signal',...Object.keys(rule))||!Object.hasOwn(sensor_bindings,sensor_role)||
      actual.source!==sensor_bindings[sensor_role]||actual.signal!==profile.sensor_roles[sensor_role].quantity)return false;
   for(const [key,value] of Object.entries(rule)){
    if(actual[key]===value)continue;
    // Allow the decimal rounding of the JSON writer for continuous values only.
    if(!['target','band','hysteresis'].includes(key)||!Number.isFinite(actual[key])||
       Math.abs(actual[key]-value)>Math.abs(value)*1e-9)return false;
   }
  }
 }
 return true;
}
async function previewApplicationProfile(file){
 const generation=++profilePreviewGeneration,status=el('applicationProfileStatus'),bindings=el('applicationProfileBindings');
 refreshProfileBindingStatus=null;
 clearProfileWidgets();
 bindings.replaceChildren();
 bindings.hidden=true;
 if(!file){status.textContent=uiText('noProfile');return;}
 if(!connected)return uiNote(status,'pfOffline');
 uiNote(status,'pfChecking');
 try{
  if(file.size>12288)throw Error('pfLarge');
  const bytes=await file.arrayBuffer();
  if(generation!==profilePreviewGeneration)return;
  const encodingError='pfEncoding';
  let raw;
  try{
   // Preserve a leading BOM so it can be rejected consistently with the controller.
   raw=new TextDecoder('utf-8',{fatal:true,ignoreBOM:true}).decode(bytes);
  }catch{throw Error(encodingError);}
  if(raw.startsWith('\uFEFF'))throw Error(encodingError);
  const profile=JSON.parse(raw);
  if(profile?.format!=='grova-application-profile'||![1,2].includes(profile.schema_version)){
   throw Error('pfFormat');
  }
  const controller=state.cube_id,boot=state.boot_session_id;
  const {response,data}=await apiRequest('/api/v1/profiles/bindings/preview',{
   method:'POST',headers:{'Content-Type':'application/json'},body:raw
  });
  if(generation!==profilePreviewGeneration)return;
  if(!response.ok||!profileRolesMatch(profile,data))throw Error(data?.error==='PROFILE_FIRMWARE'?'pfFirmware':'pfInvalid');
  if(!connected||controller!==state?.cube_id||boot!==state.boot_session_id||data.equipment_revision!==state.equipment_revision){
   throw Error('pfStale');
  }
  renderProfileBindings(bindings,status,profile,data,controller);
 }catch(e){
  if(generation===profilePreviewGeneration){
   const key=Object.hasOwn(uiCaptions,e.message)?e.message:'pfInvalid';
   translatedNote(status,()=>uiFormat('pfFailed',{reason:uiText(key)}));
  }
 }
}
function validPhase(p){
 if(p?.settings_ok!==true||!isUint32(p.revision)||!isUint32(p.generation)||!isUint32(p.count)||p.count>16)return false;
 if(!p.count)return !['position','id','next_id','profile_id','profile_version','minimum_active_s',
  'active_s','saved_active_s','unsaved','armed','counting'].some(field=>Object.hasOwn(p,field));
 const id=value=>typeof value==='string'&&/^[a-z][a-z0-9-]{0,47}$/.test(value);
 return id(p.profile_id)&&typeof p.profile_version==='string'&&p.profile_version.length<=40&&
  /^\d+\.\d+\.\d+(?:-[A-Za-z0-9.-]+)?$/.test(p.profile_version)&&id(p.id)&&
  isUint32(p.position)&&p.position<p.count&&(p.position+1<p.count?
   id(p.next_id)&&p.next_id!==p.id:!Object.hasOwn(p,'next_id'))&&
  isUint32(p.minimum_active_s)&&p.minimum_active_s<=366*86400&&isUint32(p.active_s)&&
  isUint32(p.saved_active_s)&&p.saved_active_s<=p.active_s&&typeof p.unsaved==='boolean'&&
  (p.unsaved||p.saved_active_s===p.active_s)&&typeof p.armed==='boolean'&&
  typeof p.counting==='boolean'&&(!p.counting||p.armed);
}
function editablePhase(p){
 return connected&&!coreChanged&&!busy&&confirmedPause(state)&&!!state.boot_session_id&&validPhase(p)&&
  !p.counting&&p.revision<0xffffffff&&p.generation<0xffffffff;
}
function canChangePhase(p,action){
 if(!editablePhase(p))return false;
 if(!p.count)return action==='install';
 switch(action){
  case 'arm':return !p.armed;
  case 'save':return p.unsaved;
  case 'next':return p.armed&&!!p.next_id&&p.active_s>=p.minimum_active_s;
  case 'clear':return true;
  default:return false;
 }
}
function gatePhaseClock(){
 const p=state?.profile_phase,valid=validPhase(p);
 el('phaseClock').hidden=!p||valid&&!p.count;
 for(const action of ['Arm','Save','Next','Clear']){
  el('phase'+action).disabled=!canChangePhase(p,action.toLowerCase());
 }
 const status=el('phaseCurrent');
 if(!valid)status.textContent=uiText('phaseInvalid');
 else if(!p.count)status.textContent='';
 else{
  const label=uiText(!p.armed?'phaseDisarmed':p.counting?'phaseCounting':'phaseWaiting');
  const progress=uiFormat('phaseProgress',{active:uiMeasure(p.active_s),
   minimum:uiMeasure(p.minimum_active_s),saved:uiMeasure(p.saved_active_s)});
  status.textContent=p.profile_id+' '+p.profile_version+' · '+(p.position+1)+'/'+p.count+' · '+p.id+
   ' · '+progress+' · '+label+' · '+(p.next_id?uiFormat('phaseFollowing',{next:p.next_id}):uiText('phaseFinal'));
 }
}
function phaseCommand(action,profile){
 const p=state?.profile_phase;
 if(!canChangePhase(p,action))return;
 const prompt={install:'phaseInstallAsk',save:'phaseSaveAsk',arm:'phaseArmAsk',next:'phaseNextAsk',clear:'phaseClearAsk'};
 if(!confirm(uiFormat(prompt[action],{next:p.next_id})+' '+uiText('phasePaused')))return;
 const request={cmd:'profile_phase',action,confirm:true,boot_session_id:state.boot_session_id,
  expected_revision:p.revision,expected_generation:p.generation};
 if(profile)Object.assign(request,{profile_id:profile.id,profile_version:profile.version,phases:profile.phases});
 return send(request);
}
function renderProfileBindings(parent,status,profile,report,controller){
 const boot=state.boot_session_id;
 let stale=false;
 const samePreview=()=>{
  if(!connected||coreChanged||state?.cube_id!==controller||state.boot_session_id!==boot||
     state.equipment_revision!==report.equipment_revision)stale=true;
  return !stale;
 };
 const title=document.createElement('h4'),description=document.createElement('p');
 title.textContent=typeof profile.name==='string'?profile.name:'Anwendungsprofil';
 description.textContent=typeof profile.description==='string'?profile.description:'';
 description.className='sub';
 parent.append(title,description);
 let installPhases;
 const phaseRevision=state.profile_phase?.revision;
 if(profile.phases){
  const heading=document.createElement('h4'),list=document.createElement('ol');
  uiNote(heading,'phasePlan');
  for(const phase of profile.phases){
   const item=document.createElement('li');
   translatedNote(item,()=>uiFormat('phaseEntry',{id:phase.id,min:uiMeasure(phase.minimum_active_s)}));
   list.append(item);
  }
  parent.append(heading,list);
  installPhases=button(parent,'',()=>{
   if(samePreview()&&state.profile_phase?.revision===phaseRevision&&!state.profile_phase?.count)
    phaseCommand('install',profile);
  });
  uiNote(installPhases,'phaseInstall');
  installPhases.disabled=true;
 }
 let applyView;
 if(profile.overview){
  const settings=overviewWidgets.filter(widget=>Object.hasOwn(profile.overview,widget.id));
  const summary=document.createElement('p'),feedback=document.createElement('p');
  feedback.setAttribute('role','status');
  translatedNote(summary,()=>settings.map(({id,label})=>label+' '+
   uiText(profile.overview[id]?'pfShow':'pfHide')).join(' · '));
  parent.append(summary);
  applyView=profileButton(parent,'pfView',()=>{
   if(!samePreview())return;
   const layout=dashboardCardLayout(),hidden=new Set(layout.hidden);
   for(const {id} of settings){
    if(profile.overview[id])hidden.delete(id);else hidden.add(id);
   }
   layout.hidden=[...hidden];
   if(!validDashboardLayout(layout))return uiNote(feedback,'pfTooMany');
   const issue=replaceDashboardLayout(layout);
   uiNote(feedback,issue==='noStorage'?'pfSession':issue||'pfApplied');
  });
  parent.append(feedback);
 }
 const selections=[];
 const groups=[
  ['pfSensors',report.sensor_roles,profile.sensor_roles,true],
  ['pfDevices',report.device_roles,profile.device_roles,false]
 ];
 for(const [heading,roles,declared,isSensor] of groups){
  const section=document.createElement('fieldset'),legend=document.createElement('legend');
  uiNote(legend,heading);
  section.append(legend);
  parent.append(section);
  for(const [id,role] of Object.entries(roles||{})){
   const label=declared?.[id]?.label||id;
   const options=role.candidates.map(row=>isSensor?[row.source,'']:[String(row.slot),row.name]);
   const select=selectField(section,'profile-role-'+id,'',[['',''],...options],'');
   const caption=document.createElement('span');
   select.before(caption);
   translatedNote(caption,()=>label+(role.zone?' · Zone '+role.zone:'')+' · '+(role.required?uiText('pfRequired'):'Optional'));
   const prompt=select.options[0];
   prompt.dataset.ui=options.length?'pfSelect':'pfNone';
   prompt.textContent=uiText(prompt.dataset.ui);
   if(isSensor)role.candidates.forEach((row,index)=>{
    const option=select.options[index+1];
    option.dataset.uiNote='';
    option.translateNote=()=>option.textContent=displaySignalSource(row.source,role.quantity)+' · '+
     (row.quality==='OK'?uiText('pfOk'):sensorQuality(row.quality));
    option.translateNote();
   });
   select.disabled=!options.length;
   select.onchange=()=>{
    selectionGeneration++;
    review.replaceChildren();
    summarize();
   };
   selections.push({id,select,required:role.required,isSensor,hasCandidates:options.length>0});
  }
 }
 const review=document.createElement('div');
 let selectionGeneration=0,requesting=false,applying=false;
 const validate=profileButton(parent,'pfValidate',async()=>{
  const generation=++selectionGeneration;
  requesting=true;
  review.replaceChildren();
  summarize();
  uiNote(status,'pfValidating');
  const payload={profile,expected_revision:report.equipment_revision,sensor_bindings:{},device_bindings:{}};
  for(const {id,select,isSensor} of selections){
   if(select.value==='')continue;
   if(isSensor)payload.sensor_bindings[id]=select.value;
   else payload.device_bindings[id]=Number(select.value);
  }
  try{
   const {response,data}=await apiRequest('/api/v1/profiles/import/preview',{
    method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)
   });
   if(generation!==selectionGeneration||!validate.isConnected||!samePreview())return;
   if(!response.ok||data.equipment_revision!==report.equipment_revision||
      !profileChangesMatch(payload,data,report)){
    throw Error('pfBadReview');
   }
   renderProfileChanges(review,profile,data,async apply=>{
    const isCurrent=()=>generation===selectionGeneration&&validate.isConnected&&samePreview();
    if(!isCurrent()||applying)return;
    if(busy||pendingEquipment||equipmentSaving||equipmentDirty){
     uiNote(status,'pfEditing');
     return;
    }
    apply.disabled=true;
    applying=true;
    summarize();
    uiNote(status,'pfCheckingBackup');
    try{
     const checked=await apiRequest('/api/v1/profiles/import/preview',{
      method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)
     });
     if(!isCurrent()||!checked.response.ok||
        checked.data.equipment_revision!==report.equipment_revision||
        JSON.stringify(checked.data.configuration)!==JSON.stringify(data.configuration)||
        JSON.stringify(checked.data.changes)!==JSON.stringify(data.changes)){
      throw Error('pfReviewChanged');
     }
     const {response, data:backup}=await apiRequest('/api/v1/configuration',{cache:'no-store'});
     if(!response.ok||backup.format!=='grova-core-equipment'||
        backup.hardware_profile!==state?.hardware_profile||
        backup.configuration?.revision!==report.equipment_revision){
      throw Error('pfBackupFailed');
     }
     if(!isCurrent()||busy||pendingEquipment||equipmentSaving||equipmentDirty){
      throw Error('pfStateChanged');
     }
     if(!reviewRules(checked.data.configuration))return;
     downloadRestoreFile(backup,'grova-geraete-vor-profilimport.json');
     const saved=await send({...checked.data.configuration,cmd:'configure_equipment',
      expected_revision:report.equipment_revision,start_plans:false,pause_before_save:true});
     if(!saved&&!lastCommandUncertain){
      await refresh();
      throw Error('pfRejected');
     }
     if(validate.isConnected){
      refreshProfileBindingStatus=null;
      clearProfileWidgets();
      parent.replaceChildren();
      parent.hidden=true;
      el('applicationProfileFile').value='';
      if(saved){
       uiNote(status,'pfSuccess');
      }else{
       const fileGeneration=profilePreviewGeneration,missingReply=el('message').firstChild;
       uiNote(status,'pfReply');
       pendingProfileSave=d=>{
        const revision=d.equipment_revision;
        const key=d.cube_id!==controller?'pfOther':revision===report.equipment_revision?'pfUnchanged':'pfChanged';
        if(fileGeneration===profilePreviewGeneration)uiNote(status,key,{revision});
        if(el('message').firstChild===missingReply)uiNote('message',key,{revision});
       };
      }
     }
    }catch(e){
     if(validate.isConnected){
      const error=document.createElement('p');
      error.className='notice';
      uiNote(error,Object.hasOwn(uiCaptions,e.message)?e.message:'pfRejected');
      review.replaceChildren(error);
     }
    }finally{
     applying=false;
     if(!parent.hidden&&validate.isConnected)summarize();
    }
   });
  }catch(e){
   if(generation===selectionGeneration&&validate.isConnected){
    const error=document.createElement('p');error.className='notice';uiNote(error,'pfBadReview');
    review.replaceChildren(error);
   }
  }finally{
   requesting=false;
   if(validate.isConnected)summarize();
  }
 });
 validate.id='applicationProfileValidate';
 parent.append(review);
 function summarize(){
  validate.disabled=true;
  const current=samePreview();
  if(applyView)applyView.disabled=!current;
  if(installPhases)installPhases.disabled=!current||!editablePhase(state.profile_phase)||
   state.profile_phase.count!==0||state.profile_phase.revision!==phaseRevision;
  if(!current){
   clearProfileWidgets();
   review.replaceChildren();
   for(const item of selections)item.select.disabled=true;
   uiNote(status,'pfStale');
   return;
  }
  if(!el('overviewProfile').hasChildNodes()){
   el('overviewProfile').append(title.textContent+' · '+profile.version,uiFragment('notApplied'));
   for(const [zone,roles] of Object.entries(profile.zones||{})){
    const item=document.createElement('li');
    item.append(uiFragment('draft'),zone+' · '+roles.devices.map(id=>profile.device_roles[id].label||id).join(', '));
    el('overviewZones').append(item);
   }
   updateWidgetVisibility();
  }
  if(applying){
   for(const item of selections)item.select.disabled=true;
   return;
  }
  for(const item of selections)item.select.disabled=!item.hasCandidates;
  const missing=selections.filter(item=>item.required&&item.select.disabled).length;
  const open=selections.filter(item=>item.required&&!item.select.disabled&&!item.select.value).length;
  const devices=selections.filter(item=>!item.isSensor&&item.select.value).map(item=>item.select.value);
  if(missing)uiNote(status,'pfMissing',{count:missing});
  else if(open)uiNote(status,'pfOpen',{count:open});
  else if(new Set(devices).size!==devices.length)uiNote(status,'pfDuplicate');
  else{
   uiNote(status,'pfReady');
   validate.disabled=requesting;
  }
 }
 parent.hidden=false;
 refreshProfileBindingStatus=summarize;
 summarize();
}
function profileButton(parent,key,handler){
 const element=button(parent,'',handler);
 uiNote(element,key);
 return element;
}
function profileRuleUnit({source,signal}){
 if(source.startsWith('mqtt/')){
  const inputs=state?.mqtt?.inputs;
  return Array.isArray(inputs)?inputs.find(i=>i&&'mqtt/'+i.id===source&&i.signal===signal)?.unit:undefined;
 }
 const items=source.startsWith('virtual/')?state?.virtual_sensors?.items:state?.devices;
 const sensor=items?.find(item=>item.source===source);
 const unit=sensor?.signals?.find(item=>item.id===signal)?.unit;
 return unit||(signal===airVpdQuantity&&sensor?.air_vpd_kpa!==undefined?'kPa':'');
}
function renderProfileChanges(parent,profile,preview,approve){
 const title=document.createElement('h4');
 uiNote(title,'pfChanges');
 parent.append(title);
 const changes=document.createElement('ul');
 for(const change of preview.changes){
  const device=profileDevice(preview.configuration,change.slot);
  const item=document.createElement('li'),heading=document.createElement('strong');
  translatedNote(heading,()=>change.name+(change.zone?' · Zone '+change.zone:'')+' · '+uiFormat('pfRules',{count:change.rule_count}));
  item.append(heading);
  const details=document.createElement('ul');
  for(const rule of device?.automation?.rules||[]){
   const row=document.createElement('li');
   const unit=profileRuleUnit(rule);
   const profile=device.profile?setupProfile(device.profile):{connection:'pwm'};
   translatedNote(row,()=>ruleDescription(rule,device,profile).statement+' '+displaySignalSource(rule.source,rule.signal)+
    ' · '+uiText('pfTarget')+' '+uiMeasure(rule.target,unit)+' · '+uiText(rule.direction==='raise'?'pfRaise':'pfLower'));
   details.append(row);
  }
  const fallback=document.createElement('p');
  fallback.className='sub';
  translatedNote(fallback,()=>uiFormat('pfFallback',{value:uiMeasure(device.automation.fallback_percent,'%')}));
  item.append(details,fallback);
  changes.append(item);
 }
 parent.append(changes);
 if(Array.isArray(profile.safety_notes)&&profile.safety_notes.length){
  const notes=document.createElement('ul');
  for(const note of profile.safety_notes){
   if(typeof note!=='string')continue;
   const row=document.createElement('li');row.textContent=note;notes.append(row);
  }
  parent.append(notes);
 }
 const notice=document.createElement('p');
 notice.className='sub';
 uiNote(notice,'pfNotice');
 parent.append(notice);
 profileButton(parent,'pfBackup',downloadConfiguration);
 const apply=profileButton(parent,'pfApply',()=>approve(apply));
}
