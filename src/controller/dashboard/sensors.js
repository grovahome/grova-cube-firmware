// A name belongs to a port and chip on one Core. For an MQTT input the
// quantity is also part of the identity, since an ID can be reused.
const sensorNames=new Map();
function sensorNamePrefix(){return 'grova.sensor-name.v1:'+state.cube_id+':';}
function sensorNameKey(source,signal){
 if(!state?.cube_id||coreChanged||typeof source!=='string'||!source||source.startsWith('virtual/'))return '';
 const mqtt=source.startsWith('mqtt/');
 if(mqtt&&!signal)return '';
 return sensorNamePrefix()+(mqtt?seriesKey({source,signal}):source);
}
function validSensorName(name){
 return name.length<=32&&!/[\x00-\x1f\x7f\u202a-\u202e\u2066-\u2069]/.test(name);
}
function storedSensorName(key){
 const name=localStorage.getItem(key)||'';
 return validSensorName(name)?name.trim():'';
}
function localSensorName(source,signal){
 const key=sensorNameKey(source,signal);
 if(!key)return '';
 if(!sensorNames.has(key)){
  let name='';
  try{name=storedSensorName(key);}catch{}
  sensorNames.set(key,name);
 }
 return sensorNames.get(key);
}
function sourceWithName(source,label,signal){
 const name=localSensorName(source,signal);
 return name?name+' · '+label:label;
}
function sensorNameButton(parent,source,signal){
 const name=localSensorName(source,signal);
 const edit=button(parent,uiText(name?'sensorRename':'sensorNameAdd'),()=>editSensorName(source,signal));
 edit.type='button';edit.className='sensor-name';
 edit.disabled=!sensorNameKey(source,signal);
 edit.dataset.nameSource=signal?seriesKey({source,signal}):source;
 edit.setAttribute('aria-label',edit.textContent+' · '+sourceWithName(source,source,signal));
}
function focusSensorName(key){
 if(!key)return;
 const edit=[...el('sensorCard').querySelectorAll('[data-name-source]')].find(node=>node.dataset.nameSource===key);
 (edit||el('view-sensors')).focus({preventScroll:true});
}
function refreshSensorNames(){
 renderSensors(state);
 updateSensorAssistant();
 refreshSensorOptions();
 renderVirtualClimate(state.virtual_climate);
 const catalog=trendCatalog();
 if(catalog.length)renderTrendSeries(catalog);
 gateSensorNameBackup();
}
let reviewSensorName=null,sensorNameRefresh=null;
window.addEventListener('storage',event=>{
 if(!state?.cube_id||coreChanged||event.storageArea!==localStorage)return;
 if(event.key===null)sensorNames.clear();
 else if(event.key.startsWith(sensorNamePrefix()))sensorNames.delete(event.key);
 else return;
 // Recheck the open draft immediately. Batch rendering when a file changes many names.
 reviewSensorName?.();
 if(sensorNameRefresh===null)sensorNameRefresh=setTimeout(()=>{
  sensorNameRefresh=null;
  if(state?.cube_id&&!coreChanged)refreshSensorNames();
 },0);
});
function editSensorName(source,signal,opener){
 const key=sensorNameKey(source,signal);
 if(!key)return;
 // Live updates rebuild the sensor cards. Keep the editor and draft separate.
 const dialog=document.createElement('dialog'),form=document.createElement('form');
 const label=document.createElement('label'),input=document.createElement('input');
 const help=document.createElement('p'),error=document.createElement('p'),actions=document.createElement('div');
 dialog.lang=uiLanguage;dialog.className='sensor-name-editor';
 dialog.setAttribute('aria-label',uiText('sensorNameTitle'));
 const original=localSensorName(source,signal);
 let reviewed=original;
 input.value=original;
 input.maxLength=32;input.autocomplete='off';input.autofocus=true;
 label.textContent=uiText('sensorNameTitle')+' · '+source+(signal?' · '+uiSignal(signal):'');
 label.append(input);
 help.id='sensorNameHelp';help.className='sub';help.textContent=uiText(signal?'sensorInputNameHint':'sensorPortNameHint');
 input.setAttribute('aria-describedby',help.id);
 error.setAttribute('role','alert');error.hidden=true;
 actions.className='actions';
 const save=button(actions,uiText('vSave'),null);
 save.className='primary';
 const replace=button(actions,uiText('sensorNameOverwrite'),()=>saveName(reviewed));
 replace.type='button';replace.hidden=true;
 button(actions,uiText('editCancel'),()=>dialog.close()).type='button';
 form.append(label,help,error,actions);
 const fail=message=>{error.textContent=uiText(message);error.hidden=false;};
 reviewSensorName=()=>{
  const current=localSensorName(source,signal);
  if(current===reviewed)return;
  reviewed=current;
  save.disabled=save.hidden=current!==original;
  replace.hidden=error.hidden=current===original;
  error.textContent=current?uiFormat('sensorNameConflict',{name:current}):uiText('sensorNameCleared');
 };
 form.onsubmit=event=>{event.preventDefault();saveName(original);};
 function saveName(expected){
  const name=input.value.trim();
  if(!validSensorName(name))return fail('sensorNameInvalid');
  if(key!==sensorNameKey(source,signal)||(signal&&!mqttSensorSignals(state).some(s=>s.source===source&&s.quantity===signal)))
   return fail('sensorNameChanged');
  try{
   // The storage event might still be queued when the user confirms.
   const current=storedSensorName(key);
   if(current!==expected){
    sensorNames.set(key,current);
    reviewSensorName();
    refreshSensorNames();
    return;
   }
   if(name)localStorage.setItem(key,name);
   else localStorage.removeItem(key);
  }catch{return fail('sensorNameStorage');}
  sensorNames.set(key,name);
  dialog.close();
  refreshSensorNames();
 }
 dialog.onclose=()=>{
  reviewSensorName=null;
  dialog.remove();
  if(opener?.getClientRects().length)opener.focus({preventScroll:true});
  else focusSensorName(signal?seriesKey({source,signal}):source);
 };
 dialog.append(form);
 document.body.append(dialog);
 dialog.showModal();
 input.select();
}
function sensorHistoryLink(key,title){
 const link=document.createElement('a');
 link.href='#trendSeries';link.textContent=uiText('history');
 link.setAttribute('aria-label',uiText('history')+': '+title);
 link.dataset.series=key;
 link.hidden=!historyData?.series.some(series=>seriesKey(series)===key);
 link.onclick=event=>{event.preventDefault();openHistorySeries(key);};
 return link;
}
// Only exact MQTT bindings are card candidates. They never supply physical aliases.
function mqttSensorSignals(d){
 const mqtt=d.mqtt;
 if(dashboardRole||!freshSetupStatus()||!mqtt?.inputs?.length||!liveMqttBindings(false))return [];
 return mqtt.inputs.map(input=>{
  const {signal,unit,age_upper_bound_ms:age}=input,source='mqtt/'+input.id;
  const status=mqttReadingStatus(d,input),valid=status==='bindingReceived';
  return {id:seriesKey({source,signal}),source,quantity:signal,exact:true,unit,age,status,valid,
   value:valid?input.value:null,quality:status==='bindingStale'?'STALE':input.quality,label:physicalCardLabel(signal,source)};
 });
}
function renderReadingCards(d){
 const cards=el('signals');
 const focusedSeries=cards.contains(document.activeElement)?document.activeElement.dataset.series:undefined;
 let focusTarget;
 cards.replaceChildren();
 const positions=new Map((dashboardCardOrder.length?dashboardCardOrder:['climate.temperature_c','climate.humidity_pct','climate.co2_ppm','light.lux']).map((id,index)=>[id,index]));
 const virtualSignals=(d.virtual_sensors?.items||[]).flatMap(item=>
  (item.signals||[]).map(reading=>({...reading,source:item.source,quantity:reading.id,
   id:seriesKey({source:item.source,signal:reading.id}),exact:true,valid:reading.quality==='OK',
   label:item.name+' · '+uiSignal(reading.id)})));
 const physicalSignals=d.devices.flatMap(device=>(device.source?device.signals||[]:[]).map(reading=>({
  ...reading,source:device.source,quantity:reading.id,id:seriesKey({source:device.source,signal:reading.id}),exact:true,
  label:physicalCardLabel(reading.id,device.source)
 })));
 const externalSignals=mqttSensorSignals(d);
 const detectedKeys=new Set([...physicalSignals,...externalSignals].map(signal=>signal.id));
 const sourceCounts=new Map();
 for(const {quantity} of physicalSignals)sourceCounts.set(quantity,(sourceCounts.get(quantity)||0)+1);
 for(const key of visibleSourceCards){
  if(detectedKeys.has(key)||key.startsWith('virtual/'))continue;
  const [source,quantity]=key.split('|');
  if(!source||!quantity)continue;
  const signals=source.startsWith('mqtt/')?externalSignals:physicalSignals;
  signals.push({id:key,source,quantity,exact:true,valid:false,label:physicalCardLabel(quantity,source)});
 }
 const signals=[...d.signals,...physicalSignals,...externalSignals,...virtualSignals].sort((a,b)=>(positions.get(a.id)??Infinity)-(positions.get(b.id)??Infinity));
 for(const alias of signals){
  if(alias.exact&&!visibleSourceCards.has(alias.id))continue;
  const pinned=alias.exact?null:dashboardCardSources.get(alias.id);
  const device=pinned&&d.devices.find(candidate=>candidate.source===pinned);
  const sample=device?.signals?.find(reading=>reading.id===alias.id);
  const signal=pinned?{...alias,...sample,source:pinned,valid:sample?.valid===true}:alias;
  const valid=signal.quality!=='STALE'&&signal.valid&&Number.isFinite(signal.value);
  if(valid||signal.quality==='STALE'||pinned||alias.exact||dashboardCardOrder.includes(signal.id)||physicalSignals.some(item=>item.quantity===alias.id))seenOverviewSignals.add(signal.id);
  if(!seenOverviewSignals.has(signal.id)||hiddenOverviewSignals.has(signal.id))continue;
  const box=document.createElement('article'),title=document.createElement('h3'),value=document.createElement('p');
  box.className=wideOverviewSignals.has(signal.id)?'card card-wide':'card';title.textContent=signal.label||uiSignal(signal.id);value.className='metric';
  value.textContent=valid?signal.value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:1}):'—';
  if(valid){const unit=document.createElement('small');unit.textContent=' '+uiUnit(signal.unit);value.append(unit);}
  box.append(title,value);
  if(!valid){
   const note=document.createElement('small');note.className='metric-age';
   note.textContent=signal.quality==='STALE'?uiText('stale'):uiText('missing');
   box.append(note);
  }
  if(signal.source){
   const bound=signal.id==='climate.humidity_pct'?d.virtual_climate?.humidity_source:
    signal.id==='climate.temperature_c'?d.virtual_climate?.temperature_source:null;
   if((bound&&bound!==signal.source)||(valid&&!signal.exact&&(sourceCounts.get(signal.id)>1||localSensorName(signal.source)))){
    const origin=document.createElement('small');
    origin.className='metric-age';origin.textContent=sensorName(signal.source);box.append(origin);
   }
   const key=seriesKey({source:signal.source,signal:signal.quantity||signal.id});
   if((signal.quantity||signal.id)==='distance.mm')appendDistanceMonitor(box,signal.source);
   const link=sensorHistoryLink(key,title.textContent);
   box.append(link);
   const trend=document.createElement('small');
   trend.className='metric-age metric-trend';trend.dataset.trend=key;trend.hidden=true;
   if(valid){
    const target=document.createElement('small');
    target.className='metric-age';target.dataset.target=key;
    target.dataset.value=signal.value;target.dataset.unit=signal.unit;
    target.hidden=true;
    box.append(target);
    if(!hiddenOverviewSignals.has('widget.metrics')&&!hiddenOverviewSignals.has('widget.trends')){
     const caption=document.createElement('span'),curve=document.createElement('canvas');
     curve.width=144;curve.height=22;
     curve.setAttribute('aria-hidden','true');
     trend.append(caption,curve);
     box.append(trend);
    }
   }
   if(!link.hidden&&key===focusedSeries)focusTarget=link;
  }
  cards.append(box);
 }
 updateCardTrends();
 el('moreSignals').hidden=cards.childElementCount<=4;
 updateCardTargets();
 focusTarget?.focus({preventScroll:true});
 renderDashboardChoices(signals,d.devices);
 if(!cards.childElementCount)cards.textContent=(seenOverviewSignals.size||physicalSignals.length||externalSignals.length||virtualSignals.length)?
  uiText('noCards'):
  uiText('noReadings');
}
function sensorQuality(key){
 const labels=eventLanguages[uiLanguage].quality;
 return Object.hasOwn(labels,key)?labels[key]:uiText('invalidValue');
}
function sensorPort(sensor){return sensor.channel<0?uiText('bus'):uiText('channel')+sensor.channel;}
function sensorQuantities(sensor){return [...new Set((sensor.signals||[]).map(r=>uiSignal(r.id)))];}
function sensorStatus(sensor){
 if(sensor.binding_required)return 'sensorBindingHeld';
 if(!sensor.source)return 'sensorIdentifying';
 if(!sensor.ready)return 'sensorUnavailable';
 if(sensor.valid&&sensor.signals?.some(r=>r.valid&&r.quality!=='STALE'&&Number.isFinite(r.value)))return 'sensorReady';
 if(sensor.reading_issue==='out_of_range')return 'rangeOutside';
 if(sensor.reading_issue==='invalid_range')return 'rangeRejected';
 return sensor.signals?.some(r=>r.quality==='STALE')?'stale':'waitReading';
}
// Compare two received inventories, never a language change or a layout redraw.
// Only keep the last group of changes. Resolve its readings from the current status.
let sensorChanges=[];
function trackSensorChanges(previous,next){
 if(coreChanged){sensorChanges=[];return;}
 if(!previous){
  // A fresh tab has no baseline for arrival or loss, but a pending review still matters.
  sensorChanges=next.devices.filter(s=>s.source&&s.binding_required).map(({source})=>({source,label:'sensorBindingReview'}));
  return;
 }
 const sources=d=>new Map(d.devices.filter(s=>s.source).map(s=>[s.source,s]));
 const before=sources(previous),after=sources(next),changes=[];
 for(const [source,sensor] of after){
  if(!before.has(source)){
   changes.push({source,label:rememberedPhysicalSensors.has(source)?'sensorBack':'sensorAdded'});
  }else if(!!sensor.binding_required!==!!before.get(source).binding_required){
   changes.push({source,label:sensor.binding_required?'sensorBindingReview':'sensorBack'});
  }
 }
 for(const source of before.keys())if(!after.has(source))changes.push({source,label:'removedSensor'});
 if(changes.length)sensorChanges=changes;
}
function renderSensorCount(fresh){
 const tab=el('nav-sensors'),count=fresh?state.devices.filter(s=>s.source).length:0;
 if(count){
  tab.dataset.count=count;
  tab.setAttribute('aria-label',uiText('sensors'));
  tab.setAttribute('aria-description',count+' '+uiText(count===1?'sensorFound':'sensorsFound'));
 }else{
  delete tab.dataset.count;
  tab.removeAttribute('aria-label');
  tab.removeAttribute('aria-description');
 }
}
function renderSensorChange(fresh,introVisible){
 const panel=el('sensorChange'),button=el('openSensorChange');
 if(introVisible&&state.devices.length)sensorChanges=[];
 panel.hidden=!fresh||!sensorChanges.length;
 if(panel.hidden)return;
 const {source,label}=sensorChanges[0],single=sensorChanges.length===1;
 const current=state.devices.find(s=>s.source===source);
 const sensor=current||rememberedPhysicalSensors.get(source);
 if(!sensor){panel.hidden=true;return;}
 el('setupDetected').hidden=!single||!current||current.binding_required||!current.signals?.length;
 const heading=single?uiText(label)+' · '+sourceWithName(source,sensorPort(sensor)):uiFormat('sensorChanges',{n:sensorChanges.length});
 const details=single?sensorQuantities(sensor):[uiText('sensorTitle')];
 if(single&&current)details.push(uiText(sensorStatus(current)));
 panel.lang=uiLanguage;
 el('dismissSensorChange').setAttribute('aria-label',uiText('dismissSensor'));
 // Leave the live region alone when only the sample age changed.
 const update=(node,text)=>{if(node.textContent!==text)node.textContent=text;};
 update(button.firstElementChild,heading+' ›');
 update(button.lastElementChild,details.join(' · '));
}
function dismissSensorChange(){
 sensorChanges=[];
 el('sensorChange').hidden=true;
 el('view-overview').focus({preventScroll:true});
}
function openChangedSensor(){
 if(!freshSetupStatus()||!sensorChanges.length)return;
 const source=sensorChanges.length===1?sensorChanges[0].source:null;
 dismissSensorChange();
 if(hasSensorCard(source))openSensor(source);
 else{showView('sensors');el('view-sensors').focus({preventScroll:true});}
}
function sensorOfflineText(){
 return uiText(state?.devices?.length||sensorInventory?.missing.size?'lastSensors':'unknownSensors');
}
function sensorValue(value,unit){return Number.isFinite(value)?uiMeasure(value,unit):uiText('invalidValue');}
function renderSensorLanguage(){
 for(const id of ['sensorReference','sensorRedundancy','sensorCard','namedClimateStatus','namedClimateList','namedClimateForm'])el(id).lang=uiLanguage;
 if(referenceSnapshot){renderSensorReplacements();renderSensorOffsets();gateSensorReferences();}
 el('redundancyChanges').setAttribute('aria-label',uiText('redChangeList'));
 if(state){
  updateSensorInventory(state);
  if(namedClimateDraft)el('namedClimateEditorTitle').textContent=uiText(namedClimateDraft.id?'vEdit':'vNew');
  renderNamedClimate(state.virtual_sensors);
  gateNamedClimate();
 }
 if(!el('sensorConnectionNotice').hidden)el('sensorConnectionNotice').textContent=sensorOfflineText();
}
function renderSensors(d){
 renderReadingCards(d);
 updateSensorInventory(d);
}
// Trace the inputs of the selected result only. Other signals on the same
// named sensor can use entirely different physical probes.
function namedRuleInputs(item,signal,byId){
 const temperature=air=>[air?.temperature_source,'climate.temperature_c'];
 const humidity=air=>[air?.humidity_source,'climate.humidity_pct'];
 const pair=air=>[temperature(air),humidity(air)];
 const reference=byId.get(item.comparison_reference_id);
 const leaf=item.leaf_vpd,margin=item.margin,co2=item.co2_comparison,drying=item.drying_potential;
 switch(signal){
  case 'climate.dew_point_margin_k':
   return margin?[[margin.surface_temperature_source,'climate.temperature_c'],...pair(byId.get(margin.dew_point_source_id))]:[];
  case 'climate.leaf_vpd_kpa':case 'climate.leaf_vpd_estimated_kpa':{
   if(!leaf||leafSignal(leaf)!==signal)return [];
   const air=leaf.vapor_pressure_source_id?byId.get(leaf.vapor_pressure_source_id):item;
   return [temperature(leafModeOf(leaf)==='measured'?leaf:item),...pair(air)];
  }
  case 'climate.temperature_difference_k':return reference?[temperature(item),temperature(reference)]:[];
  case 'climate.humidity_difference_pp':return reference?[humidity(item),humidity(reference)]:[];
  case 'climate.co2_difference_ppm':
   return co2?[[co2.source,'climate.co2_ppm'],[co2.reference_source,'climate.co2_ppm']]:[];
  case 'climate.drying_potential_g_kg':case 'climate.drying_potential_estimated_g_kg':{
   if(!drying||!reference)return [];
   const inputs=[...pair(item),...pair(reference)];
   if(signal==='climate.drying_potential_estimated_g_kg')return drying.pressure_mode==='standard'?inputs:[];
   return drying.pressure_mode==='measured'?[...inputs,[drying.pressure_source,'climate.pressure_hpa'],
    [drying.reference_pressure_source,'climate.pressure_hpa']]:[];
  }
  default:return namedRuleQuantities.includes(signal)?pair(item):[];
 }
}
function sensorUses(d){
 const directRules=new Map(),reserveRules=new Map(),virtualInputs=new Map(),indirectRules=new Map();
 const named=d.virtual_sensors?.items||[];
 const byId=new Map(named.map(item=>[item.id,item]));
 const bySource=new Map(named.filter(item=>item.source).map(item=>[item.source,item]));
 const addUse=(map,source,signal,name)=>{
  if(!source)return;
  const key=seriesKey({source,signal});
  if(!map.has(key))map.set(key,new Set());
  map.get(key).add(name);
 };
 for(const device of [...d.equipment,...(d.fan_ports||[]).filter(fan=>fan.enabled)]){
  if(device.mode!=='automatic')continue;
  for(const [index,rule] of (device.automation?.rules||[]).entries()){
   const item=bySource.get(rule.source);
   if(item){
    const label=device.name+' · '+uiText('vRule')+' '+(index+1)+' ('+item.name+' · '+uiSignal(rule.signal)+')';
    for(const [source,id] of namedRuleInputs(item,rule.signal,byId))addUse(indirectRules,source,id,label);
    continue;
   }
   const quantities=rule.signal===airVpdQuantity?
    ['climate.temperature_c','climate.humidity_pct']:[rule.signal];
   for(const quantity of quantities){
    addUse(directRules,rule.source,quantity,device.name);
    for(const reserve of rule.source_policy?.sources.slice(1)||[])addUse(reserveRules,reserve,quantity,device.name);
   }
  }
 }
 for(const item of named){
  const inputs=[
   [item.temperature_source,'climate.temperature_c'],
   [item.humidity_source,'climate.humidity_pct'],
   [item.margin?.surface_temperature_source,'climate.temperature_c'],
   [item.leaf_vpd?.temperature_source,'climate.temperature_c'],
   [item.co2_comparison?.source,'climate.co2_ppm'],
   [item.co2_comparison?.reference_source,'climate.co2_ppm'],
   [item.drying_potential?.pressure_source,'climate.pressure_hpa'],
   [item.drying_potential?.reference_pressure_source,'climate.pressure_hpa']
  ];
  for(const [source,quantity] of inputs)addUse(virtualInputs,source,quantity,item.name);
 }
 if(d.virtual_climate?.input_mode==='fixed'){
  addUse(virtualInputs,d.virtual_climate.temperature_source,'climate.temperature_c',uiText('bindingFixed'));
  addUse(virtualInputs,d.virtual_climate.humidity_source,'climate.humidity_pct',uiText('bindingFixed'));
 }
 return [['usedBy',directRules],['backupFor',reserveRules],['virtualInput',virtualInputs],['indirectRules',indirectRules]];
}
function mqttExample(input){
 const details=document.createElement('details'),summary=document.createElement('summary');
 summary.textContent=uiText('bindingExample')+' · '+input.id;
 const topic=document.createElement('pre'),sample=document.createElement('pre'),help=document.createElement('small');
 topic.textContent=mqttInputTopic(input.id);
 sample.textContent=mqttInputSample(input.signal);
 help.textContent=uiText('bindingExampleHelp');
 details.append(summary,'Topic',topic,'JSON',sample,help);
 return details;
}
function renderMqttSensors(d,uses){
 const panel=el('mqttSensorPanel'),list=el('mqttSensorList');
 const focus=list.contains(document.activeElement)?document.activeElement.dataset:null;
 const inputs=mqttSensorSignals(d);
 panel.hidden=!inputs.length;
 const notes=inputs.length?mqttInputNotes(d.mqtt.inputs,uses):[];
 // Leave the example in place while the user selects its text across polls.
 const reviewable=d.mqtt?.inputs_ok!==false;
 const signature=JSON.stringify([d.cube_id,d.boot_session_id,uiLanguage,reviewable,inputs.map(input=>input.id)]);
 if(list.dataset.signature!==signature){
  list.dataset.signature=signature;
  list.replaceChildren();
  for(let i=0;i<inputs.length;i++){
   const card=document.createElement('article');
   card.append(document.createElement('div'));
   if(reviewable)card.append(mqttExample(d.mqtt.inputs[i]));
   list.append(card);
  }
 }
 for(const [index,{id,label,value,unit,valid,quality,source,quantity,status,age}] of inputs.entries()){
  const live=list.children[index].firstElementChild;
  live.replaceChildren();
  const text=valid?uiMeasure(value,unit):uiText(quality==='STALE'?'stale':'bindingUnavailable');
  const measurement=row(live,label,text),link=sensorHistoryLink(id,label);
  measurement.classList.add('sensor-reading');
  measurement.lastElementChild.append(link);
  const guidance=document.createElement('p');
  guidance.className='sub';
  guidance.textContent=uiText(status);
  if(valid&&Number.isSafeInteger(age)){
   guidance.textContent+=' '+uiFormat('bindingAge',{age:uiMeasure(Math.ceil(age/10)/100,'s')});
  }
  live.append(guidance);
  if(quantity==='distance.mm')appendDistanceMonitor(live,source);
  if(notes[index]){
   const note=document.createElement('p');
   note.className='sub sensor-uses';note.textContent=notes[index];live.append(note);
  }
  const actions=document.createElement('div');
  actions.className='actions';live.append(actions);
  const toggle=dashboardCardToggle(actions,id,label);
  sensorNameButton(actions,source,quantity);
  sensorSetupButton(actions,source,quantity);
  if(!link.hidden&&link.dataset.series===focus?.series)link.focus({preventScroll:true});
  if(toggle.dataset.cardKey===focus?.cardKey)toggle.focus({preventScroll:true});
 }
}
// Keep link targets available to warnings and climate diagnostics without
// depending on whether the user has visited the Sensors tab.
let sensorInventory=null;
function hasSensorCard(source){
 return !!source&&!!sensorInventory&&(sensorInventory.presentSources.has(source)||sensorInventory.missing.has(source));
}
function collectSensorInventory(d){
 const usesByType=sensorUses(d);
 const presentSources=new Set();
 for(const sensor of d.devices){
  if(!sensor.source)continue;
  presentSources.add(sensor.source);
  rememberedPhysicalSensors.delete(sensor.source);
  const {source,type,channel,address}=sensor;
  const signals=(sensor.signals||[]).map(({id,unit})=>({id,unit}));
  rememberedPhysicalSensors.set(source,{source,type,channel,address,signals});
 }
 while(rememberedPhysicalSensors.size>96){
  rememberedPhysicalSensors.delete(rememberedPhysicalSensors.keys().next().value);
 }
 const missing=new Map([...rememberedPhysicalSensors].filter(([source])=>!presentSources.has(source)));
 for(const key of new Set(usesByType.flatMap(([,map])=>[...map.keys()]))){
  const [source,id]=key.split('|');
  if(presentSources.has(source))continue;
  let sensor=missing.get(source);
  if(!sensor){
   const match=/^([A-Za-z0-9]+)@(root0|ch[0-7])\/0x([0-9A-F]{2})$/.exec(source);
   if(!match)continue;
   sensor={source,type:match[1],channel:match[2]==='root0'?-1:Number(match[2][2]),address:parseInt(match[3],16),signals:[]};
   missing.set(source,sensor);
  }
  if(!sensor.signals.some(signal=>signal.id===id)){
   missing.set(source,{...sensor,signals:[...sensor.signals,{id}]});
  }
 }
 return {presentSources,missing,usesByType};
}
function updateSensorInventory(d){
 sensorInventory=collectSensorInventory(d);
 if(currentView==='sensors')renderSensorList(d,sensorInventory);
}
function measurementText(sensor,reading,absent,status){
 const valid=!absent&&!sensor.binding_required&&reading.quality!=='STALE'&&reading.valid&&Number.isFinite(reading.value);
 const age=valid&&Number.isFinite(reading.age_ms)?' · '+uiText('sensorAge').replace('{age}',uiMeasure(reading.age_ms/1000,'s')):'';
 if(absent)return uiText('missing');
 if(sensor.binding_required)return uiText('sensorBindingHeld');
 if(valid)return uiMeasure(reading.value,reading.unit)+age;
 if(status==='rangeOutside'||status==='rangeRejected')return '—';
 return reading.quality==='MISSING'&&sensor.ready?uiText('waitReading'):sensorQuality(reading.quality);
}
function renderSensorList(d,inventory=collectSensorInventory(d)){
 const {presentSources,missing,usesByType}=inventory;
 const setupFocus=document.activeElement?.dataset.setupSource;
 const focusedName=document.activeElement?.dataset.nameSource;
 renderMqttSensors(d,usesByType);
 const list=el('sensorList');
 const focusedSource=list.contains(document.activeElement)?document.activeElement.dataset.sensorSource:undefined;
 const focusedSensorSeries=list.contains(document.activeElement)?document.activeElement.dataset.series:undefined;
 const focusedSensorCard=list.contains(document.activeElement)?document.activeElement.dataset.cardKey:undefined;
 let sensorFocusTarget;
 // Only a change to the card structure needs new controls. Preserve focus
 // and update the value text nodes directly for ordinary sensor polls.
 const cards=[...d.devices,...missing.values()].map(sensor=>{
  const absent=!!sensor.source&&!presentSources.has(sensor.source);
  const status=absent?(rememberedPhysicalSensors.has(sensor.source)?'removedSensor':'configuredOnly'):sensorStatus(sensor);
  return {sensor,absent,status};
 });
 const shape=JSON.stringify([d.cube_id,d.boot_session_id,coreChanged,uiLanguage,
  cards.map(({sensor:s,status})=>[s.source,s.type,s.channel,s.address,status,!!s.binding_required,
   localSensorName(s.source),(s.signals||[]).map(r=>[r.id,r.unit])]),
  usesByType.map(([,map])=>[...map].map(([key,names])=>[key,[...names]])),[...visibleSourceCards]]);
 if(cards.length&&shape===list.cardShape){
  let index=0;
  for(const {sensor,absent,status} of cards){
   if(!sensor.source)continue;
   for(const reading of sensor.signals||[]){
    const text=measurementText(sensor,reading,absent,status),node=list.valueNodes[index++];
    if(node.data!==text)node.data=text;
   }
  }
  renderSensorPorts(d,missing);
  if(setupFocus)focusSensorSetup(setupFocus);
  focusSensorName(focusedName);
  return;
 }
 list.cardShape=null;
 list.valueNodes=[];
 list.replaceChildren();
 if(!d.devices.length&&!missing.size){
  const mux=d.i2c_root_scan?.mux_state;
  list.textContent=(el('mqttSensorPanel').hidden?'':'I²C · ')+uiText(mux==='unknown'||mux==='isolation_required'||mux==='absent'?'sensorPortsUnavailable':'noneDetected');
 }
 for(const {sensor,absent,status} of cards){
  const box=document.createElement('article');
  box.dataset.sensorSource=sensor.source||'';
  box.tabIndex=-1;
  if(sensor.source&&sensor.source===focusedSource)sensorFocusTarget=box;
  if(!sensor.source){
   // An address response alone cannot identify a chip or its measurements.
   row(box,sensorPort(sensor),uiText('sensorIdentifying'));
   list.append(box);
   continue;
  }
  const quantities=sensorQuantities(sensor),name=localSensorName(sensor.source);
  row(box,name||quantities.slice(0,3).join(' · ')||sensor.type,uiText(status));
  if(!absent&&sensor.binding_required){
   const review=document.createElement('button');
   review.type='button';
   review.textContent=uiText('sensorBindingReview');
   review.onclick=()=>{
    const panel=el('sensorReference');
    if(panel.open)loadSensorReferences();else panel.open=true;
    panel.scrollIntoView({block:'start'});
   };
   box.append(review);
  }
  const location=document.createElement('p');
  location.className='sub';
  location.textContent=(name||quantities.length?sensor.type+' · ':'')+sensorPort(sensor)+' · '+uiText('address')+' 0x'+sensor.address.toString(16).toUpperCase();
  const details=document.createElement('div');
  details.className='actions sensor-location';details.append(location);
  sensorNameButton(details,sensor.source);
  if(!absent&&!sensor.binding_required&&sensor.signals?.length)sensorSetupButton(details,sensor.source);
  box.append(details);
  const rejected=status==='rangeOutside'||status==='rangeRejected';
  if(rejected||status==='sensorUnavailable'||status==='removedSensor'||status==='configuredOnly'){
   const note=document.createElement('p');
   note.className='sub';note.textContent=uiText(status==='rangeOutside'?'rangeCheckTarget':
    status==='rangeRejected'?'rangeCheckView':'sensorRetry');box.append(note);
  }
  for(const reading of sensor.signals||[]){
   const value=measurementText(sensor,reading,absent,status);
   const title=uiSignal(reading.id);
   const group=document.createElement('div');
   group.className='sensor-measurement';
   const measurement=row(group,title,value);
   list.valueNodes.push(measurement.lastElementChild.firstChild);
   measurement.classList.add('sensor-reading');
   box.append(group);
   if(reading.id==='distance.mm'&&sensor.source)appendDistanceMonitor(group,sensor.source);
   if(sensor.source){
    const key=seriesKey({source:sensor.source,signal:reading.id});
    for(const [label,uses] of usesByType){
     const names=uses.get(key);
     if(!names)continue;
     const note=document.createElement('p');
     note.className='sub sensor-uses';
     note.textContent=uiText(label)+' · '+[...names].join(', ');
     group.append(note);
    }
    const link=sensorHistoryLink(key,title);
    measurement.lastElementChild.append(link);
    if(!link.hidden&&key===focusedSensorSeries)sensorFocusTarget=link;
    if(!absent||visibleSourceCards.has(key)){
     const toggle=dashboardCardToggle(group,key,title);
     if(key===focusedSensorCard)sensorFocusTarget=toggle;
    }
   }
  }
  list.append(box);
 }
 list.cardShape=shape;
 sensorFocusTarget?.focus({preventScroll:true});
 focusSensorName(focusedName);
 renderSensorPorts(d,missing);
 if(setupFocus)focusSensorSetup(setupFocus);
}
