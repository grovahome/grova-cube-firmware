// The proposal only changes the local dashboard. Recheck source identities at
// confirmation so a hot replacement, reboot or expired sample cannot be accepted.
let sensorPlan=null,quickPlan=null;
const sensorProfiles={all:'planEverything',climate:'planClimate',light:'planLight',distance:'planTank'};
function sensorPlanData(){
 if(!freshSetupStatus()||!state.cube_id||!state.boot_session_id)return null;
 const groups=[],keys=[],seen=new Set();
 for(const device of state.devices){
  const {source,channel}=device;
  if(!sensorIdentityMatches(device))continue;
  if(seen.has(source))return null;
  seen.add(source);
  const readings=[];
  for(const sample of device.ready&&device.signals||[]){
   const id=sample.id;
   if(!Object.hasOwn(physicalSignals,id)||!usablePhysicalReading(device,sample))continue;
   const key=seriesKey({source,signal:id});
   if(seen.has(key))return null;
   seen.add(key);
   readings.push({id,key,profile:id.split('.')[0]});
  }
  const status=sensorStatus(device);
  groups.push({source,channel,title:physicalSourceLabel(source),label:sourceWithName(source,device.type+' · '+sensorPort(device)),status,readings,
   advice:sensorAdvice(device,status)});
 }
 // Stable selection and layout independent of the order of bus replies.
 const order=Object.keys(physicalSignals);
 const priority=group=>group.readings.length?order.indexOf(group.readings[0].id):order.length;
 for(const group of groups)group.readings.sort((a,b)=>order.indexOf(a.id)-order.indexOf(b.id));
 groups.sort((a,b)=>priority(a)-priority(b)||a.channel-b.channel||a.source.localeCompare(b.source,'en'));
 for(const group of groups)for(const item of group.readings)keys.push(item.key);
 const signature=JSON.stringify([state.cube_id,state.boot_session_id,dashboardRole,uiLanguage,groups]);
 return {groups,keys,signature};
}
function updateSensorPlan(fresh,intro){
 const available=fresh&&state.devices.some(sensor=>sensor.source);
 el('openSensorPlan').hidden=!available;
 el('planPartial').hidden=!(available&&!intro&&currentView==='overview'&&emptyCoreSetup(state)&&
  !isMonitor()&&el('onboarding').hidden&&!wizard&&state.devices.some(s=>sensorStatus(s)!=='sensorReady'));
 const show=intro&&currentView==='overview'&&state.devices.length>1;
 const editing=el('sensorPlan').open&&sensorPlan&&!sensorPlan.saved;
 const data=(show&&state.devices.length<=4||editing)?sensorPlanData():null;
 if(editing)reviewSensorPlan(data);
 const panel=el('quickPlan');
 el('setupStart').classList.toggle('primary',!show);
 panel.hidden=!show;
 if(panel.hidden){quickPlan=null;return;}
 if(!data?.keys.length||state.devices.length>4){
  quickPlan=null;
  el('quickSensors').replaceChildren();
  el('quickHint').textContent='';
  el('quickApply').hidden=true;
  return;
 }
 const {groups,keys,signature}=data;
 const complete=keys.every(key=>visibleSourceCards.has(key)&&!hiddenOverviewSignals.has(key));
 const hidden=hiddenOverviewSignals.has('widget.metrics');
 const quick=groups.length===state.devices.length&&groups.every(g=>g.readings.length)&&
  !hidden&&!complete&&!keys.some(key=>hiddenOverviewSignals.has(key)||hiddenOverviewSignals.has(signalOf(key)));
 el('quickApply').hidden=!quick;
 el('quickSensors').hidden=complete&&!hidden;
 const hint=quick?uiText('planSummary'):complete&&!hidden?uiText('planReady'):'';
 if(el('quickHint').textContent!==hint)el('quickHint').textContent=hint;
 if(quickPlan?.signature!==signature){
  const list=el('quickSensors');
  list.replaceChildren();
  for(const group of groups)
   row(list,group.readings.map(item=>uiSignal(item.id)).join(' · ')||uiText(group.status),group.label);
 }
 quickPlan={signature,quick};
}
function openSensorPlan(quick=false){
 const data=sensorPlanData();
 if(!data||wizard)return;
 const dialog=el('sensorPlan'),list=el('planRows'),profiles=el('planProfile');
 const choices=new Map(),available=new Set(['all']);
 list.replaceChildren();
 for(const group of data.groups){
  const box=document.createElement('fieldset'),legend=document.createElement('legend');
  legend.textContent=group.title;
  box.append(legend);
  if(!group.readings.length){
   const note=document.createElement('small');
   note.textContent=[uiText(group.status),group.advice].filter(Boolean).join(' · ');
   box.append(note);
  }
  for(const item of group.readings){
   const label=document.createElement('label'),check=document.createElement('input');
   label.className='plan-option';
   check.type='checkbox';check.value=item.key;check.checked=true;
   label.append(check,uiSignal(item.id));
   box.append(label);
   choices.set(item.key,{check,profile:item.profile});
   available.add(item.profile);
  }
  list.append(box);
 }
 profiles.replaceChildren(...Object.entries(sensorProfiles).filter(([id])=>available.has(id))
  .map(([id,label])=>new Option(uiText(label),id)));
 profiles.parentElement.hidden=profiles.length<2;
 el('planFirst').checked=!dashboardCardOrder.length;
 el('planWidget').hidden=!hiddenOverviewSignals.has('widget.metrics');
 el('planEdit').hidden=el('planApply').hidden=false;
 el('planDone').hidden=el('planTanks').hidden=true;
 el('planClose').setAttribute('aria-label',uiText('editCancel'));
 sensorPlan={signature:data.signature,choices};
 dialog.lang=uiLanguage;
 if(!dialog.open)dialog.showModal();
 dialog.scrollTop=0;
 reviewSensorPlan(data);
 if(quick&&quickPlan?.quick&&quickPlan.signature===data.signature&&!el('quickApply').hidden)applySensorPlan();
}
function chooseSensorProfile(profile){
 for(const {check,profile:id} of sensorPlan.choices.values())check.checked=profile==='all'||id===profile;
 reviewSensorPlan();
}
function reviewSensorPlan(data=sensorPlanData()){
 const draft=sensorPlan;
 if(!draft||draft.saved)return;
 if(!data||draft.signature!==data.signature)draft.changed=true;
 const conflict=dashboardLayoutChanged(),changed=draft.changed||conflict;
 const keys=[];
 for(const [key,{check}] of draft.choices)if(check.checked)keys.push(key);
 el('planRows').inert=!!changed;
 el('planFirst').disabled=el('planProfile').disabled=!!changed;
 el('planRefresh').hidden=!draft.changed||!data||conflict;
 el('planApply').disabled=!!changed||!keys.length||dashboardLayoutBusy;
 const message=conflict?uiText('planStorageChanged'):!data?uiText('redOffline'):
  draft.changed?uiText('assistantChanged'):keys.length?uiFormat('planReview',{n:keys.length}):uiText('planEmpty');
 const note=el('planNotice');
 if(note.textContent!==message)note.textContent=message;
 if(!el('planApply').disabled)return keys;
}
function applySensorPlan(){
 const keys=reviewSensorPlan();
 if(!keys)return;
 const issue=setSourceCards(keys,true,{first:el('planFirst').checked});
 if(issue&&issue!=='noStorage'){
  el('planNotice').textContent=uiText(issue);
  return;
 }
 sensorPlan.saved=true;
 el('planNotice').textContent=issue?uiText(issue):uiFormat('planAdded',{n:keys.length});
 el('planEdit').hidden=el('planApply').hidden=true;
 el('planDone').hidden=false;
 el('planClose').setAttribute('aria-label',uiText('assistantDone'));
 const tanks=el('planTanks'),actions=tanks.querySelector('.actions');
 actions.replaceChildren();
 for(const key of keys){
  if(signalOf(key)!==distanceSignal)continue;
  const source=key.split('|')[0];
  const link=button(actions,uiText('distanceTitle')+' · '+physicalSourceLabel(source),()=>{
   if(sensorPlan?.signature!==sensorPlanData()?.signature){
    el('planNotice').textContent=uiText('assistantChanged');return;
   }
   openDistanceMonitor(source);
  });
  link.type='button';
 }
 tanks.hidden=!actions.childElementCount;
 updateOnboarding();
 el('planDone').focus();
}
function finishSensorPlan(){
 el('sensorPlan').close();
 showView('overview');
 el('editLayout').focus({preventScroll:true});
}
