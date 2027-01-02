// The Core binds the physical chip. Main readings are a separate, browser-local layout choice.
let bindingReview=null;
function mainSignals(sensor){
 return (sensor.signals||[]).filter(r=>state.signals.some(a=>a.id===r.id)&&Object.hasOwn(physicalSignals,r.id));
}
function reviewDetectedSensor(){
 if(sensorChanges.length===1)openBindingReview(sensorChanges[0].source);
}
function mainOptions(review,sensor){
 const prior=sensorChanges.find(change=>change.source===review.source)?.prior;
 const options=el('bindingOptions');
 options.replaceChildren();
 review.layout=loadedLayout;
 review.choices=mainSignals(sensor).map(({id})=>{
  const pinned=dashboardCardSources.get(id);
  const previous=prior?.find(r=>r.id===id&&r.valid)?.source;
  const current=state.signals.find(r=>r.id===id&&r.valid)?.source;
  const main=pinned||previous||current;
  const hidden=hiddenOverviewSignals.has(id);
  const other=!hidden&&main!==sensor.source&&parseSensorSource(main)?main:null;
  const input=document.createElement('input'),label=document.createElement('label');
  input.type='checkbox';input.value=id;
  input.checked=!hidden&&!other;
  const name=document.createElement('span'),hint=document.createElement('small');
  name.textContent=uiSignal(id);
  hint.textContent=other?uiFormat('mainOther',{source:sensorName(other)}):uiText('mainOff');
  name.append(hint);label.append(input,name);options.append(label);
  return {id,input,other};
 });
}
function applyMainOptions(review){
 if(!review.choices.length)return '';
 if(review.layout!==loadedLayout||dashboardLayoutChanged())return 'layoutUpdated';
 const layout=dashboardCardLayout(),sources=new Map(layout.sources),hidden=new Set(layout.hidden);
 for(const {id,input,other} of review.choices){
  if(input.checked){
   sources.set(id,review.source);
   hidden.delete('widget.metrics');hidden.delete(id);
  }else if(other)sources.set(id,other);
  else hidden.add(id);
 }
 layout.sources=[...sources];layout.hidden=[...hidden];
 if(!validDashboardLayout(layout))return 'layoutBackupLarge';
 return replaceDashboardLayout(layout);
}
function bindingDevice(review){
 if(!freshSetupStatus()||review.cube!==state.cube_id||review.boot!==state.boot_session_id||
    review.held&&!canConfigure)return;
 return state.devices.find(d=>d.source===review.source&&d.ready&&sensorIdentityMatches(d));
}
async function openBindingReview(source){
 if(!freshSetupStatus()||busy)return;
 const sensor=state.devices.find(s=>s.source===source&&s.ready&&sensorIdentityMatches(s));
 if(!sensor||sensor.binding_required&&!canConfigure)return;
 const dialog=el('bindingDialog');
 if(dialog.open&&bindingReview?.source!==source)return;
 const review=bindingReview={source,cube:state.cube_id,boot:state.boot_session_id,
  held:!!sensor.binding_required,loading:!!sensor.binding_required};
 mainOptions(review,sensor);
 el('bindingLocation').textContent=physicalSourceLabel(source);
 el('bindingCancel').onclick=()=>dialog.close();
 el('bindingRetry').onclick=()=>openBindingReview(source);
 el('bindingPause').onclick=()=>submitBinding(review,true);
 el('bindingAccept').onclick=()=>submitBinding(review,false);
 dialog.onclose=()=>{if(!dialog.open)bindingReview=null;};
 if(!dialog.open)dialog.showModal();
 updateBindingReview();
 if(!review.held)return;
 try{
  const result=await readSensorReferences(referenceRequest);
  if(bindingReview!==review)return;
  const data=result?.data,item=data?.items.find(i=>i.source===source);
  if(!item||!validReplacement(item)||item.serial_hex.length!==(sensor.type==='SHT4x'?8:12)){
   review.error=item?.binding_error?'bindingError':'bindingAgain';
  }else{
   review.snapshot=data;review.item=item;
  }
 }catch{review.error='refMissing';}
 finally{review.loading=false;updateBindingReview();}
}
function updateBindingReview(){
 const r=bindingReview;
 if(!r||!el('bindingDialog').open)return;
 const sensor=bindingDevice(r),paused=confirmedPause(state);
 if(!sensor||!r.pending&&!r.saved&&!!sensor.binding_required!==r.held||
    r.saved&&sensor.binding_required)r.invalid=true;
 const needsPause=r.held&&!paused;
 const ready=!r.invalid&&!r.loading&&!r.error&&!r.saved;
 const enabled=ready&&!busy&&!r.pending&&!pendingEquipment&&!equipmentSaving&&!dashboardLayoutBusy;
 const deviceReview=r.held&&ready;
 const text=(id,value)=>{const n=el(id);if(n.textContent!==value)n.textContent=value;};
 text('bindingTitle',uiText(r.saved?(r.held?'bindingSaved':'mainSaved'):r.held?'bindingTitle':'mainChoose'));
 el('bindingChoices').hidden=!ready||!r.choices.length;
 el('bindingChoices').disabled=!enabled;
 const accept=el('bindingAccept'),pause=el('bindingPause'),retry=el('bindingRetry');
 accept.hidden=!ready||needsPause;
 accept.disabled=accept.hidden||!enabled||r.held&&(!r.item||!canConfirmSensor(r.snapshot));
 text('bindingAccept',uiText(r.held?'bindingAccept':'mainSave'));
 pause.hidden=!ready||!needsPause;
 pause.disabled=pause.hidden||!enabled||!canOperate||!r.item;
 retry.hidden=r.invalid||!r.error;
 retry.disabled=busy||!!r.pending;
 text('bindingCancel',uiText(r.saved?'assistantDone':'healthClose'));
 text('bindingNumbers',deviceReview&&r.item?uiFormat('bindingSerial',{old:r.item.previous_serial_hex,next:r.item.serial_hex}):'');
 text('bindingImpact',deviceReview?replacementImpacts(r.source).join(' · '):'');
 const values=el('bindingValues');
 values.replaceChildren();
 if(!r.invalid&&(r.saved||!r.held)){
  for(const reading of sensor.signals||[]){
   if(usablePhysicalReading(sensor,reading))row(values,uiSignal(reading.id),uiMeasure(reading.value,reading.unit));
  }
 }
 const message=r.invalid?'bindingChanged':r.error||r.issue||(r.pending||r.loading?'bindingChecking':
  r.saved?!values.childElementCount?'bindingFirstReading':'':r.held?needsPause?'bindingPauseHint':'bindingPrompt':'');
 text('bindingMessage',message?uiText(message):'');
}
async function submitBinding(r,pause){
 if(bindingReview!==r||!el('bindingDialog').open||r.pending||r.saved)return;
 updateBindingReview();
 if(el(pause?'bindingPause':'bindingAccept').disabled)return;
 r.pending=true;
 updateBindingReview();
 const ok=!r.held||await (pause?send({cmd:'set_rest_mode',enabled:true},{requireReadback:true}):replaceChip(r.snapshot,r.item));
 if(bindingReview!==r)return;
 r.pending=false;
 if(!ok||pause&&!confirmedPause(state)){
  r.error=lastCommandUncertain?'cmdUncertain':'bindingAgain';
 }else if(!pause){
  const sensor=bindingDevice(r);
  if(!sensor||sensor.binding_required||r.invalid)r.invalid=true;
  else{
   r.saved=true;
   if(sensorChanges.length===1&&sensorChanges[0].source===r.source)sensorChanges=[];
   r.issue=applyMainOptions(r);
   if(r.held&&el('sensorReference').open)loadSensorReferences();
   updateOnboarding();
  }
 }
 updateBindingReview();
}
