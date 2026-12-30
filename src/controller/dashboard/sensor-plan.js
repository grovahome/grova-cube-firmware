// The proposal only changes the local dashboard. Recheck source identities at
// confirmation so a hot replacement, reboot or expired sample cannot be accepted.
let sensorPlan=null,quickPlan=null;
const sensorProfiles={all:'planEverything',climate:'planClimate',light:'planLight',distance:'planTank'};
function sensorPlanData(){
 if(!freshSetupStatus()||!state.cube_id||!state.boot_session_id)return null;
 const groups=[],keys=[],seen=new Set(),values=new Map();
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
   values.set(key,sample.value);
   readings.push({id,key,profile:id.split('.')[0]});
  }
  const status=sensorStatus(device);
  groups.push({source,channel,model:device.type,address:sensorAddress(device.address),title:physicalSourceLabel(source),label:sourceWithName(source,device.type+' · '+sensorPort(device)),status,readings,
   advice:sensorAdvice(device,status)});
 }
 // Stable selection and layout independent of the order of bus replies.
 const order=Object.keys(physicalSignals);
 const priority=group=>group.readings.length?order.indexOf(group.readings[0].id):order.length;
 for(const group of groups)group.readings.sort((a,b)=>order.indexOf(a.id)-order.indexOf(b.id));
 groups.sort((a,b)=>priority(a)-priority(b)||a.channel-b.channel||a.source.localeCompare(b.source,'en'));
 for(const group of groups)for(const item of group.readings)keys.push(item.key);
 const signature=JSON.stringify([state.cube_id,state.boot_session_id,dashboardRole,uiLanguage,groups]);
 return {groups,keys,signature,values};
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
  const location=guideIndex(group.label+' '+sensorModelTitle(group.model));
  for(const item of group.readings){
   const label=document.createElement('label'),check=document.createElement('input');
   label.className='plan-option';
   check.type='checkbox';check.value=item.key;check.checked=true;
   const value=document.createElement('span'),unit=physicalSignals[item.id].unit;
   value.className='plan-value';
   label.append(check,uiSignal(item.id),value);
   box.append(label);
   const text=guideIndex([uiSignal(item.id),item.id,uiUnit(unit)].join(' '));
   choices.set(item.key,{check,profile:item.profile,value,unit,text,location,group});
   available.add(item.profile);
  }
  list.append(box);
 }
 profiles.replaceChildren(...Object.entries(sensorProfiles).filter(([id])=>available.has(id))
  .map(([id,label])=>new Option(uiText(label),id)));
 profiles.parentElement.hidden=profiles.length<2;
 const custom=new Option(uiText('planCustom'),'custom');
 custom.disabled=custom.hidden=true;
 profiles.add(custom);
 el('planSearch').value='';
 el('planFilter').hidden=choices.size<2;
 el('planMatches').hidden=true;
 el('planFirst').checked=!dashboardCardOrder.length;
 el('planWidget').hidden=!hiddenOverviewSignals.has('widget.metrics');
 el('planEdit').hidden=el('planApply').hidden=false;
 el('planUndo').hidden=el('planDone').hidden=el('planTanks').hidden=true;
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
 clearPlanFilter();
}
function clearPlanFilter(){
 el('planSearch').value='';
 filterSensorPlan();
}
function filterSensorPlan(){
 const query=sensorSearchQuery(el('planSearch').value),words=query.split(/\s+/);
 let count=0;
 for(const {check,text,location,group} of sensorPlan.choices.values()){
  const match=!query||sensorMatches(words,text,group.address,{channel:group.channel,location});
  check.parentElement.hidden=!match;
  if(match)count++;
 }
 for(const box of el('planRows').children)box.hidden=!!query&&!box.querySelector('label:not([hidden])');
 el('planMatches').hidden=!query;
 el('planOnly').disabled=!count;
 el('planMatchCount').textContent=count?uiFormat('settingCount',{n:count}):uiText('dashboardCardSearchEmpty');
 reviewSensorPlan();
}
function planSelectionChanged(){
 el('planProfile').value='custom';
 reviewSensorPlan();
}
function selectPlanMatches(){
 for(const {check} of sensorPlan.choices.values())check.checked=!check.parentElement.hidden;
 el('planProfile').value='custom';
 clearPlanFilter();
 el('planSearch').focus({preventScroll:true});
}
function reviewSensorPlan(data=sensorPlanData()){
 const draft=sensorPlan;
 if(!draft||draft.saved)return;
 if(!data||draft.signature!==data.signature)draft.changed=true;
 const conflict=dashboardLayoutChanged(),changed=draft.changed||conflict;
 const keys=[];
 let filtered=0;
 for(const [key,choice] of draft.choices){
  const {check,value,unit}=choice;
  // Sample changes are independent of the source signature. Keep focused
  // controls in place and never show an expired value during review.
  const sample=changed?null:data.values.get(key);
  if(choice.sample!==sample){
   choice.sample=sample;
   value.textContent=sample===null?'—':uiMeasure(sample,unit==='index'?'':unit);
  }
  if(!check.checked)continue;
  keys.push(key);
  if(check.parentElement.hidden)filtered++;
 }
 el('planFilter').inert=el('planRows').inert=!!changed;
 el('planFirst').disabled=el('planProfile').disabled=!!changed;
 el('planRefresh').hidden=!draft.changed||!data||conflict;
 el('planApply').disabled=!!changed||!!filtered||!keys.length||dashboardLayoutBusy;
 const message=conflict?uiText('planStorageChanged'):!data?uiText('redOffline'):
  draft.changed?uiText('assistantChanged'):filtered?uiFormat('planFiltered',{n:filtered}):
  keys.length?uiFormat('planReview',{n:keys.length}):uiText('planEmpty');
 const note=el('planNotice');
 if(note.textContent!==message)note.textContent=message;
 if(!el('planApply').disabled)return keys;
}
function applySensorPlan(){
 const keys=reviewSensorPlan();
 if(!keys)return;
 const previous=dashboardCardLayout();
 const issue=setSourceCards(keys,true,{first:el('planFirst').checked});
 if(issue&&issue!=='noStorage'){
  el('planNotice').textContent=uiText(issue);
  return;
 }
 sensorPlan.saved=true;
 const current=JSON.stringify(dashboardCardLayout());
 if(JSON.stringify(previous)!==current){
  sensorPlan.undo={previous,current,cube:state.cube_id,boot:state.boot_session_id};
  el('planUndo').hidden=false;
 }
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
// Keep a single local snapshot only until the receipt closes. Undo never
// changes tank settings, user names or equipment on the controller.
function undoSensorPlan(){
 const undo=sensorPlan?.undo;
 if(!undo)return;
 const note=el('planNotice');
 if(!freshSetupStatus()||dashboardLayoutBusy){
  note.textContent=uiText(dashboardLayoutBusy?'updating':'redOffline');
  return;
 }
 sensorPlan.undo=null;
 el('planUndo').hidden=true;
 if(dashboardLayoutChanged()){
  note.textContent=uiText('planStorageChanged');
 }else if(undo.cube!==state.cube_id||undo.boot!==state.boot_session_id||
    undo.current!==JSON.stringify(dashboardCardLayout())){
  note.textContent=uiText('planKeep');
 }else{
  const issue=replaceDashboardLayout(undo.previous);
  note.textContent=uiText(issue||'planUndone');
  el('planTanks').hidden=true;
  updateOnboarding();
 }
 el('planDone').focus();
}
function finishSensorPlan(){
 el('sensorPlan').close();
 showView('overview');
 el('editLayout').focus({preventScroll:true});
}
