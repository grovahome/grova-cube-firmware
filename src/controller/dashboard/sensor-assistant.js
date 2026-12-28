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
 const device=current&&state.devices.find(item=>item.source===source&&!item.binding_required);
 const signals=signal?(current&&mqttSensorSignals(state).some(s=>s.source===source&&s.quantity===signal)?[signal]:[]):
  (device?.signals||[]).map(s=>s.id).filter(id=>Object.hasOwn(physicalSignals,id));
 const lost=!signals.length||sensorAssistant.selected&&!signals.includes(sensorAssistant.selected);
 el('assistantSource').textContent=current?sourceWithName(source,source,signal):source;
 el('assistantSignal').parentElement.hidden=lost;
 el('assistantValue').hidden=lost;
 el('assistantName').parentElement.hidden=lost;
 el('assistantRules').hidden=lost||!canConfigure;
 if(lost){
  el('assistantAdvice').textContent=uiText('assistantLost');
  el('assistantValue').textContent='';
  return;
 }
 const selected=assistantOptions('assistantSignal',signals.map(id=>[id,uiSignal(id)]),sensorAssistant.selected);
 sensorAssistant.selected=selected;
 const reading=assistantReading(source,selected),distance=selected==='distance.mm';
 el('assistantValue').textContent=reading?uiMeasure(reading.value,physicalSignals[selected].unit):uiText('rNoValue');
 el('assistantAdvice').textContent=uiText(distance?'assistantDistance':selected==='light.lux'?'assistantLight':
  selected.startsWith('climate.')?'assistantClimate':'assistantReading');
 el('assistantPin').textContent=uiText(visibleSourceCards.has(seriesKey({source,signal:selected}))?'removeCard':'addCard');
 el('assistantDistance').hidden=!distance;
 el('assistantHealth').disabled=!reading;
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
 el('assistantReserve').hidden=!!signal||!reading||!state.devices.some(other=>
  other.source!==source&&assistantReading(other.source,selected));
}
function assistantAction(action){
 const selected=el('assistantSignal').value,target=el('assistantDevice').value;
 updateSensorAssistant();
 if(!sensorAssistant||el('assistantSignal').parentElement.hidden||selected!==el('assistantSignal').value)return;
 const {source,signal}=sensorAssistant;
 if(action==='name')editSensorName(source,signal,el('assistantName'));
 if(action==='pin')toggleDashboardCard(seriesKey({source,signal:selected}));
 if(action==='health')openSensorHealth(source,selected);
 if(action==='distance'&&!el('assistantDistance').hidden)openDistanceMonitor(source);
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
 clearRedundancyResult();
 el('redundancySignal').value=signal;
 refreshRedundancySources();
 primary.value=source;
 const backups=state.devices.filter(s=>s.source!==source&&assistantReading(s.source,signal));
 fallback.value=backups.length===1?backups[0].source:'';
 el('redundancySpread').value=physicalSignals[signal].band;
 el('redundancyQuorum').value='1';
 el('sensorRedundancy').open=true;
 fallback.focus();
 el('sensorRedundancy').scrollIntoView({block:'start'});
}
