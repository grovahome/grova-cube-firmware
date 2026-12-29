// Keep the exact source even if the order of the devices changes during setup.
let sensorAssistant=null,lastSensorOffer=null;
function sensorSetupButton(parent,source,signal){
 const setup=button(parent,uiText('assistantSetup'),()=>openSensorAssistant(source,signal));
 setup.type='button';
 setup.dataset.setupSource=signal?seriesKey({source,signal}):source;
 setup.setAttribute('aria-label',setup.textContent+' · '+sourceWithName(source,source,signal));
}
function focusSensorSetup(key){
 const target=[...el('sensorCard').querySelectorAll('[data-setup-source]')].find(node=>node.dataset.setupSource===key);
 (target||el('view-sensors')).focus({preventScroll:true});
}
function setupFirstSensor(){
 const sensor=freshSetupStatus()&&state.devices.length===1&&state.devices[0];
 if(sensor?.source&&sensor.signals?.length&&!sensor.binding_required)openSensorAssistant(sensor.source);
 else showView('sensors');
}
function setupDetectedSensor(){
 if(sensorChanges.length===1)openSensorAssistant(sensorChanges[0].source);
}
function openSensorAssistant(source,signal){
 if(!freshSetupStatus())return;
 showView('sensors');
 if(currentView!=='sensors')return;
 sensorAssistant={source,signal,cube:state.cube_id,boot:state.boot_session_id};
 el('assistantDevice').value='';
 updateSensorAssistant();
 el('assistantTitle').focus();
 el('sensorAssistant').scrollIntoView({block:'start'});
}
function closeSensorAssistant(){
 const {source,signal}=sensorAssistant;
 sensorAssistant=null;
 el('sensorAssistant').hidden=true;
 if(sensorChanges.length===1&&sensorChanges[0].source===source)sensorChanges=[];
 el('sensorChange').hidden=!sensorChanges.length;
 focusSensorSetup(signal?seriesKey({source,signal}):source);
}
function assistantOptions(id,options,preferred){
 const select=el(id),signature=JSON.stringify(options);
 if(select.dataset.options!==signature){
  select.replaceChildren(...options.map(([value,label])=>new Option(label,value)));
  select.dataset.options=signature;
 }
 select.value=options.some(([value])=>value===preferred)?preferred:options[0][0];
 return select.value;
}
function assistantAppendBlock(device){
 const automation=device?.automation;
 if(automation?.condition)return 'assistantHasCondition';
 if(automation?.rules?.length>=6)return 'assistantFull';
 return '';
}
function assistantDevices(){
 const options=[['',uiText('assistantChoose')]];
 for(const id of outputIds()){
  const device=portDevice(id);
  if(!device||device.output&&device.output!==id||device.profile==='light_pwm_12v'||
     (device.mode==='automatic'&&assistantAppendBlock(device)))continue;
  options.push([id,device.name+' · '+mapPortName(id)]);
 }
 if(availablePorts().length)options.push(['new',uiText('assistantNew')]);
 return options;
}
function missingRuleReadings(rules){
 const available=new Set(sensorOptions(true).filter(([,,valid])=>valid).map(([key])=>key));
 const missing=new Set();
 for(const rule of rules){
  for(const source of rule.source_policy?.sources||[rule.source]){
   if(!available.has(seriesKey({source,signal:rule.signal})))
    missing.add(displaySignalSource(source,rule.signal)+' · '+uiSignal(rule.signal));
  }
 }
 return missing.size?uiFormat('assistantUnavailable',{names:[...missing].join(', ')}):'';
}
function assistantBackups(source,signal){
 return state.devices.filter(other=>other.source&&other.source!==source&&livePhysicalReading(other,signal));
}
function assistantFeedback(key,values){
 const note=el('assistantFeedback');
 note.hidden=!key;
 if(key)uiNote(note,key,values);
}
function recommendAssistant(tool,text){
 const advice=el('assistantAdvice');
 if(advice.textContent!==text)advice.textContent=text;
 const old=el('assistantTools').querySelector('.primary');
 if(old===tool)return;
 if(old){old.classList.remove('primary');old.removeAttribute('aria-describedby');}
 if(tool){tool.classList.add('primary');tool.setAttribute('aria-describedby','assistantAdvice');}
}
// Recommendations only highlight a local tool. Never choose a device or create a rule.
function updateAssistantTools(device,reading,live){
 const {source,signal,selected}=sensorAssistant;
 const pinned=visibleSourceCards.has(seriesKey({source,signal:selected}));
 const pin=el('assistantPin'),all=el('assistantPinAll'),distance=el('assistantDistance');
 const reserve=el('assistantReserve'),health=el('assistantHealth'),status=el('assistantDistanceStatus');
 const backups=reading&&canConfigure&&!signal?assistantBackups(source,selected):[];
 pin.textContent=uiText(pinned?'removeCard':'addCard');
 pin.disabled=!reading&&!pinned;
 health.disabled=distance.disabled=!reading;
 distance.hidden=selected!==distanceSignal;
 reserve.hidden=!backups.length;
 const keys=live.map(id=>seriesKey({source,signal:id}));
 all.hidden=!reading||keys.length<2||keys.every(key=>visibleSourceCards.has(key));
 if(!all.hidden)all.textContent=uiFormat('assistantPinAll',{n:keys.length});
 sensorAssistant.batch=all.hidden?[]:keys;
 const settings=!distance.hidden&&reading?currentDistanceSettings(source):null;
 showDistanceStatus(status,settings,reading?.value??null);
 if(!reading){
  const issue=device?.reading_issue;
  const hint=issue==='out_of_range'?'rangeCheckTarget':issue==='invalid_range'?'rangeCheckView':
   device?.ready===false?'sensorRetry':live.length?'assistantWaiting':'distanceUnavailable';
  return recommendAssistant(null,uiText(hint));
 }
 if(!distance.hidden&&(!settings||status.classList.contains('notice')))
  return recommendAssistant(distance,uiText('assistantDistance'));
 if(backups.length){
  if(backups.length>1)return recommendAssistant(reserve,uiText('assistantChooseBackup'));
  const other=physicalSourceLabel(backups[0].source,selected);
  return recommendAssistant(reserve,uiFormat('assistantCompare',{other}));
 }
 if(!all.hidden)return recommendAssistant(all,uiText('assistantTogether'));
 if(!pinned)return recommendAssistant(pin,uiText('assistantPinTip'));
 recommendAssistant(health,uiText('assistantPinned'));
}
function updateSensorAssistant(){
 const panel=el('sensorAssistant'),fresh=freshSetupStatus();
 const change=sensorChanges.length===1?sensorChanges[0]:null;
 if(fresh&&!sensorAssistant&&currentView==='sensors'&&change?.label==='sensorAdded'&&change!==lastSensorOffer&&
    !el('setupDetected').hidden){
  lastSensorOffer=change;
  sensorAssistant={source:change.source,cube:state.cube_id,boot:state.boot_session_id};
  el('assistantDevice').value='';
 }
 panel.hidden=!sensorAssistant;
 if(!sensorAssistant)return;
 const {source,signal,cube,boot}=sensorAssistant;
 const current=fresh&&cube===state.cube_id&&boot===state.boot_session_id;
 const device=current&&!signal&&state.devices.find(item=>item.source===source&&!item.binding_required);
 const signals=signal?(current&&mqttSensorSignals(state).some(s=>s.source===source&&s.quantity===signal)?[signal]:[]):
  (device?.signals||[]).map(s=>s.id).filter(id=>Object.hasOwn(physicalSignals,id));
 const lost=!signals.length||sensorAssistant.selected&&!signals.includes(sensorAssistant.selected);
 el('assistantSource').title=source;
 el('assistantSource').textContent=current?physicalSourceLabel(source,signal):source;
 el('assistantSignal').parentElement.hidden=lost||signals.length===1;
 el('assistantValue').hidden=lost;
 el('assistantTools').hidden=lost;
 el('assistantRules').hidden=lost||!canConfigure;
 if(lost){
  sensorAssistant.batch=[];
  recommendAssistant(null,uiText('assistantLost'));
  assistantFeedback('');
  el('assistantDistanceStatus').hidden=true;
  el('assistantValue').textContent='';
  return;
 }
 // Start on a usable signal, then respect the choice even if that sample expires.
 const live=signals.filter(id=>livePhysicalReading(device,id));
 const selected=assistantOptions('assistantSignal',signals.map(id=>[id,uiSignal(id)+
  (!signal&&!live.includes(id)?' · '+uiText('rNoValue'):'')]),sensorAssistant.selected||live[0]);
 if(sensorAssistant.previous!==selected)assistantFeedback('');
 sensorAssistant.previous=sensorAssistant.selected=selected;
 const reading=assistantReading(source,selected);
 const value=reading?uiMeasure(reading.value,physicalSignals[selected].unit):uiText('rNoValue');
 el('assistantValue').textContent=signals.length===1?uiSignal(selected)+' · '+value:value;
 updateAssistantTools(device,reading,live);
 if(!canConfigure)return;
 const devices=assistantDevices();
 const target=assistantOptions('assistantDevice',devices,el('assistantDevice').value);
 const editing=!!(wizard||equipmentSaving||pendingEquipment||equipmentDirty);
 const recipient=target&&target!=='new'?portDevice(target):null;
 const changeMode=recipient&&recipient.mode!=='automatic';
 const inactive=changeMode&&recipient.automation?.rules?.length;
 const prior=el('assistantPrior');
 const choiceFor=inactive?JSON.stringify([target,selected,state.equipment_revision]):'';
 if(sensorAssistant.choiceFor!==choiceFor)prior.value='';
 sensorAssistant.choiceFor=choiceFor;
 prior.parentElement.hidden=!inactive;
 const appendBlock=inactive&&assistantAppendBlock(recipient);
 prior.querySelector('option[value="keep"]').disabled=!!appendBlock;
 if(appendBlock&&prior.value==='keep')prior.value='';
 el('assistantRule').disabled=editing||!target||!reading||busy||!state.settings_ok||!state.equipment_settings_ok||
  (!!inactive&&!prior.value);
 const notes=changeMode?[uiText('assistantChange')]:[];
 if(inactive){
  const profile=recipient.profile?setupProfile(recipient.profile):{connection:'pwm'};
  const value=demandText(recipient.automation.fallback_percent,recipient,profile);
  notes.push(uiFormat('assistantFallback',{n:inactive,value}),missingRuleReadings(recipient.automation.rules));
  if(appendBlock)notes.push(uiText(appendBlock));
  if(prior.value==='only')notes.push(uiText('assistantReplaceRules'));
 }
 el('assistantNote').textContent=editing?uiText('assistantExisting'):notes.filter(Boolean).join(' ');
 el('assistantRule').classList.toggle('primary',!el('assistantRule').disabled);
}
function assistantAction(action){
 const selected=el('assistantSignal').value,target=el('assistantDevice').value;
 const batch=sensorAssistant?.batch;
 updateSensorAssistant();
 if(!sensorAssistant||el('assistantTools').hidden||selected!==el('assistantSignal').value)return;
 const {source,signal}=sensorAssistant;
 if(action==='name')editSensorName(source,signal,el('assistantName'));
 if(action==='pin'&&!el('assistantPin').disabled)
  assistantFeedback(toggleDashboardCard(seriesKey({source,signal:selected})));
 if(action==='pinAll'){
  const current=sensorAssistant.batch;
  if(!batch?.length||batch.length!==current.length||batch.some(key=>!current.includes(key))){
   assistantFeedback('assistantChanged');return;
  }
  const issue=setSourceCards(current,true);
  assistantFeedback(issue||'assistantCardsAdded',{names:current.map(key=>uiSignal(signalOf(key))).join(', ')});
  if(el('assistantPinAll').hidden)el('assistantPin').focus({preventScroll:true});
 }
 if(action==='health')openSensorHealth(source,selected);
 if(action==='distance'&&!el('assistantDistance').hidden&&!el('assistantDistance').disabled)openDistanceMonitor(source);
 if(!canConfigure)return;
 if(action==='reserve'&&!el('assistantReserve').hidden)prepareBackup(source,selected);
 if(action==='rule'&&target===el('assistantDevice').value&&!el('assistantRule').disabled){
  const replace=!!sensorAssistant.choiceFor&&el('assistantPrior').value==='only';
  startWizard(target==='new'?undefined:target,replace);
  if(!wizard)return;
  wizard.sensorDraft={source,signal:selected};
  if(wizard.editing){
   prepareSensorRule();
   wizard.step='details';
  }
  renderWizard();
 }
}
function prepareBackup(source,signal){
 const primary=el('redundancyPrimary'),fallback=el('redundancyFallback');
 if((primary.value||fallback.value||el('redundancySpread').value||el('redundancyQuorum').value!=='1')&&
    !confirm(uiText('assistantDiscardBackup')))return;
 if(!assistantReading(source,signal))return;
 const backups=assistantBackups(source,signal);
 if(!backups.length)return;
 clearRedundancyResult();
 el('redundancySignal').value=signal;
 refreshRedundancySources();
 primary.value=source;
 fallback.value=backups.length===1?backups[0].source:'';
 el('redundancySpread').value=physicalSignals[signal].band;
 el('redundancyQuorum').value='1';
 el('sensorRedundancy').open=true;
 fallback.focus();
 el('sensorRedundancy').scrollIntoView({block:'start'});
}
