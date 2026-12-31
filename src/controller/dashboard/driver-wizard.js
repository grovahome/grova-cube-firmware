// Known chips open their assistant. Runtime profiles are handled separately.
// The advanced driver path builds the same local patch as tools/new_sensor.py.
let driverDraft=null;
const driverPages=['driverChip','driverBus','driverSignals','driverDuration','driverReview'];
const driverTitles=['driverChipTitle','driverBusTitle','driverSignalTitle','driverTimeTitle','driverCheckTitle'];
function openDriverWizard(model='',mode=''){
 const dialog=el('driverWizard');
 if(dialog.open)return;
 el('driverForm').reset();
 el('driverModel').value=model;
 el('driverClose').setAttribute('aria-label',uiText('driverClose'));
 el('driverExample').hidden=true;
 el('driverSignals').replaceChildren();
 for(const [id,{unit}] of Object.entries(physicalSignals)){
  const label=document.createElement('label'),radio=document.createElement('input'),suffix=document.createElement('small');
  Object.assign(radio,{type:'radio',name:'quantity',value:id});
  suffix.textContent=unit==='index'?'':uiUnit(unit);
  label.append(radio,uiSignal(id),suffix);
  el('driverSignals').append(label);
 }
 dialog.lang=uiLanguage;
 dialog.showModal();
 loadDriverModels(mode);
}
async function loadDriverModels(mode=driverDraft?.mode){
 const request={mode,cube:state?.cube_id,boot:state?.boot_session_id,role:dashboardRole,step:0};
 driverDraft=request;
 gateDriverWizard();
 if(request.stale)return;
 const guide=sensorGuideRequest;
 try{
  request.models=guide?.cube===request.cube&&guide.boot===request.boot&&guide.models||
   await fetchSensorModels(request);
 }catch{request.failed=true;}
 if(driverDraft!==request||!gateDriverWizard())return;
 showDriverStep(0);
 if(mode==='manage'||mode==='library')await openSensorProfiles(mode);
}
function gateDriverWizard(){
 const draft=driverDraft;
 if(!draft||!el('driverWizard').open)return false;
 const fresh=freshSetupStatus()&&state.cube_id&&state.boot_session_id;
 if(!fresh||draft.cube!==state.cube_id||draft.boot!==state.boot_session_id||draft.role!==dashboardRole)draft.stale=true;
 const ready=!!draft.models&&!draft.stale;
 el('driverWait').hidden=ready;
 el('driverForm').hidden=!ready||!!draft.runtime;
 el('profilePanel').hidden=!ready||!draft.runtime;
 if(!ready){
  sensorLibrary.dismiss();
  const message=uiText(!fresh?'redOffline':draft.stale?'driverStale':draft.failed?'driverLoadError':'guideLoading');
  const note=el('driverStatusNote');
  if(note.textContent!==message)note.textContent=message;
  el('driverReload').hidden=!fresh||!(draft.failed||draft.stale);
 }else if(draft.runtime)gateSensorProfiles(draft.runtime);
 else if(!draft.step)showKnownDriver(el('driverModel').value.trim());
 return ready;
}
function matchingDriver(model){
 const lower=model.toLowerCase();
 return driverDraft.models.find(item=>item.model.toLowerCase()===lower||
  (item.model==='SHT4x'&&lower==='sht41'));
}
function driverModelKey(event){
 if(event.key!=='Enter'||event.isComposing)return;
 event.preventDefault();
 if(event.repeat||!gateDriverWizard()||driverDraft.runtime||driverDraft.step)return;
 const links=el('driverLinks');
 if(links.childElementCount===1)return links.firstElementChild.click();
 if(links.childElementCount)return links.firstElementChild.focus();
 if(!el('profileDirect').hidden)el('profileDirect').click();
 else if(!el('profileCreate').hidden&&!el('driverError').textContent)el('profileCreate').click();
}
function showKnownDriver(model){
 const known=matchingDriver(model),summary=el('driverRecognition'),links=el('driverLinks');
 const preset=!known&&sensorProfilePreset(model);
 const sources=model?sensorGuideSources():new Map();
 const active=!known&&[...sources.keys()].find(type=>type.toLowerCase()===model.toLowerCase());
 const devices=known?(sources.get(known.model)||[]).filter(d=>known.addresses.includes(d.address)):
  active?sources.get(active).filter(d=>liveProfileSource(active,d)):[];
 const installed=!known&&devices.length>0;
 el('profileHome').hidden=!!model;
 el('driverModelHint').hidden=!!model;
 const direct=el('profileDirect');
 const copy=installed&&devices.length===1;
 direct.hidden=!preset&&!copy;
 el('profileCreate').hidden=!model||!!known||!direct.hidden;
 if(preset)direct.dataset.profileModel=preset.model;
 else delete direct.dataset.profileModel;
 if(copy)direct.dataset.profileSource=devices[0].source;
 else delete direct.dataset.profileSource;
 if(!direct.hidden)direct.textContent=installed?uiText('spAnother'):uiFormat('spUse',{model:preset.model});
 direct.classList.toggle('primary',!installed);
 el('profileCreate').classList.toggle('primary',!installed);
 el('driverNew').hidden=!!known||!!preset||installed||!model;
 el('driverSample').hidden=!!model;
 el('driverNext').hidden=!model||!!known||!!preset||installed;
 const focused=links.contains(document.activeElement)?document.activeElement.dataset.driverSource:null;
 if(!known&&!installed){
  if(summary.childElementCount){summary.replaceChildren();links.replaceChildren();}
  if(focused)el('driverModel').focus({preventScroll:true});
  driverDraft.known=null;
  return;
 }
 const signature=JSON.stringify([known,devices]);
 if(driverDraft.known===signature)return;
 driverDraft.known=signature;
 const title=document.createElement('strong'),caption=document.createElement('p');
 title.textContent=known?uiFormat('driverKnown',{name:sensorModelTitle(known.model)}):uiFormat('spConnected',{name:active});
 caption.textContent=known?[known.addresses.join(' / '),...known.signals.map(uiSignal)].join(' · '):
  [...new Set(devices.flatMap(d=>d.signals))].map(uiSignal).join(' · ');
 let restore;
 summary.replaceChildren(title,caption);
 links.replaceChildren();
 if(!devices.length)summary.append(uiText('driverConnect'));
 for(const {source,label} of devices){
  const link=button(links,uiFormat('driverUse',{name:label}),()=>{
   if(!gateDriverWizard()||driverDraft.runtime||driverDraft.step!==0||!link.isConnected)return;
   el('driverWizard').close();
   openSensorAssistant(source);
  });
  link.dataset.driverSource=source;
  link.type='button';link.className='primary';
  if(source===focused)restore=link;
 }
 if(focused)(restore||el('driverModel')).focus({preventScroll:true});
}
function driverAddressIssue(address){
 if(!Number.isInteger(address)||address<8||address>119)return uiText('driverAddressError');
 const hex=sensorAddress(address),reserved=driverKit.reserved[address];
 if(reserved)return uiFormat('driverReserved',{address:hex,
  owner:reserved==='I²C multiplexer'?uiText('driverMultiplexer'):reserved});
 const owners=new Set(driverDraft.models.filter(d=>d.addresses.includes(hex)).map(d=>d.model));
 for(const [name,addresses] of Object.entries(driverKit.models))if(addresses.includes(address))owners.add(name);
 return owners.size?uiFormat('driverOccupied',{address:hex,owner:[...owners].join(', ')}):'';
}
function driverNameTaken(name){
 const lower=name.toLowerCase();
 return driverKit.blocked.includes(lower)||Object.keys(driverKit.models).some(model=>model.toLowerCase()===lower);
}
function driverInputs(){
 const model=el('driverModel').value.trim(),raw=el('driverAddress').value.trim(),duration=el('driverTime').value.trim();
 const signal=el('driverForm').elements.quantity.value;
 const address=/^(?:0x[0-9a-f]{1,2}|[0-9]+)$/i.test(raw)?Number(raw):NaN;
 const ms=/^[0-9]+$/.test(duration)?Number(duration):NaN;
 const known=matchingDriver(model),occupied=driverNameTaken(model);
 const validModel=/^[A-Za-z][A-Za-z0-9]{0,27}$/.test(model);
 const errors=[known||!model?'':!validModel?uiText('driverModelError'):occupied?uiText('driverTaken'):'',
  raw?driverAddressIssue(address):'','',duration&&!(ms>=0&&ms<=9999)?uiText('driverTimeError'):''];
 const valid=[validModel&&!known&&!occupied,!!raw&&!errors[1],Object.hasOwn(physicalSignals,signal),!!duration&&!errors[3]];
 return {model,address,signal,ms,errors,valid,known};
}
function showDriverStep(step,editing=false){
 if(!gateDriverWizard()||driverDraft.runtime)return;
 const data=driverInputs();
 if(step===4&&!data.valid.every(Boolean))step=data.valid.indexOf(false);
 driverDraft.step=step;
 driverDraft.editing=editing;
 const dialog=el('driverWizard'),heading=el('driverHeading');
 const bars=el('driverProgress').children;
 for(const [i,id] of driverPages.entries()){
  el(id).hidden=step!==i;
  bars[i].classList.toggle('done',i<=step);
 }
 el('driverProgress').hidden=el('driverStep').hidden=step===0;
 el('driverStep').textContent=uiFormat('driverStep',{n:step+1});
 heading.textContent=uiText(driverTitles[step]);
 el('driverNext').textContent=uiText(editing||step===3?'driverReviewAction':'wNext');
 el('driverBack').hidden=!step;
 el('driverDownload').hidden=step!==4;
 el('driverReceipt').textContent='';
 if(!step)showKnownDriver(data.model);
 if(step===4)renderDriverReview(data);
 updateDriverFields(data);
 dialog.scrollTop=0;
 heading.focus({preventScroll:true});
}
function reviewDriver(){
 if(!gateDriverWizard())return;
 updateDriverFields(driverInputs());
}
function updateDriverFields({address,errors,valid}){
 const {step}=driverDraft;
 const message=errors[step]||'';
 el('driverError').textContent=message;
 const input=el(driverPages[step]).querySelector('input[type=text]');
 if(input)input.setAttribute('aria-invalid',String(!!message));
 if(step===1)el('driverDecoded').textContent=valid[1]?sensorAddress(address)+' = '+address:'';
 if(step)el('driverNext').hidden=step===4;
 el('driverNext').classList.toggle('primary',step!==0);
 if(!step)el('driverNext').textContent=uiText('spAdvanced');
 el('driverNext').disabled=!valid[step];
 el('driverDownload').disabled=step!==4||!valid.every(Boolean);
}
function advanceDriver(){
 if(!gateDriverWizard()||driverDraft.runtime||driverDraft.step===4)return;
 if(!driverDraft.step&&!el('profileDirect').hidden)return el('profileDirect').click();
 const data=driverInputs();
 if(!data.valid[driverDraft.step])return updateDriverFields(data);
 showDriverStep(driverDraft.editing?4:driverDraft.step+1);
}
function tryDriverExample(){
 if(!gateDriverWizard())return;
 let model='RoomLux',n=1;
 while(matchingDriver(model)||driverNameTaken(model))model='RoomLux'+(++n);
 let address=0x23;
 if(driverAddressIssue(address)){
  address=8;
  while(address<=119&&driverAddressIssue(address))address++;
  if(address>119)return;
 }
 el('driverModel').value=model;
 el('driverAddress').value=sensorAddress(address);
 el('driverForm').elements.quantity.value='light.lux';
 el('driverTime').value='25';
 el('driverExample').hidden=false;
 showDriverStep(4);
}
function renderDriverReview({model,address,signal,ms}){
 const fields=el('driverFields'),file=model.toLowerCase()+'.patch';
 fields.replaceChildren();
 const labels=['driverModelLabel','driverBusLabel','bindingSignal','driverDurationLabel'];
 const unit=physicalSignals[signal].unit;
 const values=[model,sensorAddress(address)+' ('+address+')',uiSignal(signal)+(unit==='index'?'':' · '+uiUnit(unit)),ms+' ms'];
 for(const [index,value] of values.entries()){
  const edit=button(fields,'',()=>showDriverStep(index,true));
  edit.type='button';
  const label=document.createElement('small'),text=document.createElement('strong');
  label.textContent=uiText(labels[index]);text.textContent=value;
  edit.append(label,text);
 }
 const code=document.createElement('code');
 code.textContent='git apply --check '+file+'\ngit apply '+file;
 el('driverCheck').replaceChildren(uiText('driverCheck'),code);
 el('driverReview').querySelector('details').open=false;
 driverDraft.reviewed={model,address,signal,ms};
}
function downloadDriver(){
 if(!gateDriverWizard()||driverDraft.step!==4)return;
 const data=driverInputs(),{model,address,signal,ms}=data;
 if(!data.valid.every(Boolean))return showDriverStep(data.valid.indexOf(false));
 if(Object.entries(driverDraft.reviewed).some(([key,value])=>data[key]!==value)){
  showDriverStep(4);
  el('driverError').textContent=uiText('driverChanged');
  return;
 }
 const file=model.toLowerCase()+'.patch';
 downloadFile(new Blob([driverPatch(model,address,signal,ms)],{type:'text/plain;charset=utf-8'}),file);
 el('driverReceipt').textContent=uiFormat('driverSaved',{file});
 el('driverReceipt').scrollIntoView({block:'nearest'});
}
