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
 gateSensorGuide(freshSetupStatus());
 updateSensorAssistant();
 refreshSensorOptions();
 renderVirtualClimate(state.virtual_climate);
 const catalog=trendCatalog();
 if(catalog.length)renderTrendSeries(catalog);
 gateSensorSettingsBackup();
}
let reviewSensorName=null,sensorNameRefresh=null;
window.addEventListener('storage',event=>{
 if(!state?.cube_id||coreChanged||!isLocalStorageEvent(event))return;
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
function sensorQuality(key){
 const labels=eventLanguages[uiLanguage].quality;
 return Object.hasOwn(labels,key)?labels[key]:uiText('invalidValue');
}
function sensorAddress(address){return '0x'+address.toString(16).toUpperCase().padStart(2,'0');}
function parseSensorSource(source){
 const match=/^([A-Za-z0-9]{1,28})@(root0|ch[0-7])[/]0x([0-9A-F]{2})$/.exec(source);
 if(!match)return null;
 return {type:match[1],channel:match[2]==='root0'?-1:Number(match[2][2]),address:parseInt(match[3],16)};
}
function sensorIdentityMatches({source,type,channel,address}){
 const ref=parseSensorSource(source);
 return !!ref&&ref.type===type&&ref.channel===channel&&ref.address===address;
}
function sensorPort(sensor){return sensor.channel<0?uiText('bus'):uiText('channel')+sensor.channel;}
function sensorQuantities(sensor){return [...new Set((sensor.signals||[]).map(r=>uiSignal(r.id)))];}
// Samples can reach their age limit between two status responses. Use the
// same clock as setup and rules, including the older of the two reported ages.
function physicalReadingExpired(sensor,reading){
 return reading.quality==='STALE'||(reading.valid&&(!measurementCurrent(sensor.age_ms)||!measurementCurrent(reading.age_ms)));
}
function sensorStatus(sensor){
 if(sensor.binding_required)return 'sensorBindingHeld';
 if(!sensor.source)return 'sensorIdentifying';
 if(!sensor.ready)return 'sensorUnavailable';
 if(sensor.signals?.some(r=>usablePhysicalReading(sensor,r)))return 'sensorReady';
 if(sensor.reading_issue==='out_of_range')return 'rangeOutside';
 if(sensor.reading_issue==='invalid_range')return 'rangeRejected';
 if(sensor.signals?.some(r=>physicalReadingExpired(sensor,r)))return 'stale';
 return sensor.signals?.some(r=>r.quality==='INVALID'||r.valid)?'invalidValue':'waitReading';
}
// Only suggest checking the wiring. A matching model and address on another
// port cannot prove identity, and existing rules must stay on their sources.
function sensorAdvice(sensor,status=sensorStatus(sensor)){
 switch(status){
  case 'configuredOnly':
  case 'removedSensor':{
   const other=sensor.channel>=0&&state?.devices.some(device=>{
    if(!device.ready||device.channel<0||device.channel===sensor.channel||
       device.type!==sensor.type||device.address!==sensor.address)return false;
    return sensorIdentityMatches(device);
   });
   return uiText(other?'sensorCheckPort':'sensorReconnect');
  }
  case 'sensorBindingHeld':return uiText(canConfigure?'sensorCheckBinding':'sensorAskAdmin');
  case 'sensorIdentifying':return uiText('sensorWaitModel');
  case 'sensorUnavailable':return uiText('sensorRetry')+' '+uiText('sensorCheckCable');
  case 'stale':return uiText('sensorWaitFresh')+' '+uiText('sensorCheckCable');
  case 'invalidValue':return uiText('sensorCheckRange');
  case 'rangeOutside':return uiText('rangeCheckTarget');
  case 'rangeRejected':return uiText('rangeCheckView');
  case 'waitReading':return uiText('distanceUnavailable');
  default:return '';
 }
}
// Compare two received inventories, never a language change or a layout redraw.
// Only keep the last group of changes. Resolve its readings from the current status.
let sensorChanges=[];
function soilDevices(d){
 return Array.isArray(d?.soil)?d.soil.filter(s=>isUint32(s?.channel)&&s.channel<8&&Array.isArray(s.zones)):[];
}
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
   changes.push({source,label:rememberedPhysicalSensors.has(source)?'sensorBack':'sensorAdded',prior:previous.signals});
  }else if(!!sensor.binding_required!==!!before.get(source).binding_required){
   changes.push({source,label:sensor.binding_required?'sensorBindingReview':'sensorBack'});
  }
 }
 for(const source of before.keys())if(!after.has(source))changes.push({source,label:'removedSensor'});
 const ports=d=>new Set(soilDevices(d).map(s=>s.channel));
 const oldPorts=ports(previous),newPorts=ports(next);
 for(const channel of newPorts)if(!oldPorts.has(channel))changes.push({channel,label:'bindingFound'});
 for(const channel of oldPorts)if(!newPorts.has(channel))changes.push({channel,label:'removedSensor'});
 if(changes.length)sensorChanges=changes;
}
function renderSensorCount(fresh){
 const tab=el('nav-sensors'),count=fresh?state.devices.filter(s=>s.source).length+soilDevices(state).length:0;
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
 panel.hidden=!fresh||!sensorChanges.length||currentView!=='overview'&&
  !sensorChanges.some(c=>state.devices.some(s=>s.source===c.source&&s.binding_required));
 if(!fresh||!sensorChanges.length)return;
 const {source,label,channel}=sensorChanges[0],single=sensorChanges.length===1;
 const soil=channel!==undefined;
 const current=!soil&&state.devices.find(s=>s.source===source);
 const sensor=current||rememberedPhysicalSensors.get(source);
 if(!sensor&&!soil){panel.hidden=true;return;}
 el('setupDetected').hidden=!single||!current||current.binding_required||!current.signals?.length;
 const held=single&&current?.binding_required;
 const adopt=el('adoptDetected');
 adopt.hidden=!single||!current?.ready||!sensorIdentityMatches(current)||
  (held?!canConfigure:!mainSignals(current).length);
 adopt.textContent=uiText(held?'bindingUse':'mainChoose');
 const heading=!single?uiFormat('sensorChanges',{n:sensorChanges.length}):held?uiText('bindingFound'):
  uiText(label)+' · '+(soil?'Soil':physicalSourceLabel(source));
 const details=!single?[uiText('sensorTitle')]:soil?[sensorPort({channel})]:
  held?[sensor.type,sensorPort(sensor)]:sensorQuantities(sensor);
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
 const channel=sensorChanges.length===1?sensorChanges[0].channel:undefined;
 const source=sensorChanges.length===1?sensorChanges[0].source:null;
 if(source&&canConfigure&&state.devices.some(s=>s.source===source&&s.binding_required))return reviewDetectedSensor();
 dismissSensorChange();
 if(source&&hasSensorCard(source))openSensor(source);
 else{
  showView('sensors');
  const card=el('soilList').querySelector('[data-channel="'+channel+'"]');
  if(card)card.focus();
  else el('view-sensors').focus({preventScroll:true});
 }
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
// Inventory, removal and replacement must cover the same saved bindings,
// including reserve probes and rules retained while a device is manual.
function* savedSensorRules(d){
 for(const device of [...d.equipment,...(d.fan_ports||[])]){
  const active=device.mode==='automatic'&&device.enabled!==false;
  const name=device.name+(active?'':studioText(' (inaktiv)',' (inactive)'));
  for(const [index,rule] of (device.automation?.rules||[]).entries())yield {name,index,rule,active};
 }
}
function climateSourceBindings(d){
 const temp='climate.temperature_c',rh='climate.humidity_pct',c=d.virtual_climate;
 const groups=[];
 if(c?.input_mode==='fixed')groups.push({kind:'fixed',title:uiText('bindingFixed'),fields:[
  [temp,c.temperature_source,'climateTemperatureSource'],[rh,c.humidity_source,'climateHumiditySource']]});
 for(const item of d.virtual_sensors?.items||[])groups.push({kind:'named',id:item.id,title:item.name,fields:[
  [temp,item.temperature_source,'namedClimateTemperature'],[rh,item.humidity_source,'namedClimateHumidity'],
  [temp,item.margin?.surface_temperature_source,'namedMarginSurface'],
  [temp,item.leaf_vpd?.temperature_source,'namedLeafSource'],
  ['climate.co2_ppm',item.co2_comparison?.source,'namedCo2Source'],
  ['climate.co2_ppm',item.co2_comparison?.reference_source,'namedCo2Reference'],
  ['climate.pressure_hpa',item.drying_potential?.pressure_source,'namedDryingLocal'],
  ['climate.pressure_hpa',item.drying_potential?.reference_pressure_source,'namedDryingReference']]});
 return groups;
}
function sensorUses(d,includeInactive=false){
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
 for(const {name,index,rule,active} of savedSensorRules(d)){
  if(!active&&!includeInactive)continue;
  const item=bySource.get(rule.source);
  if(item){
   const label=name+' · '+uiText('vRule')+' '+(index+1)+' ('+item.name+' · '+uiSignal(rule.signal)+')';
   for(const [source,id] of namedRuleInputs(item,rule.signal,byId))addUse(indirectRules,source,id,label);
   continue;
  }
  const quantities=rule.signal===airVpdQuantity?['climate.temperature_c','climate.humidity_pct']:[rule.signal];
  for(const quantity of quantities){
   addUse(directRules,rule.source,quantity,name);
   for(const reserve of rule.source_policy?.sources.slice(1)||[])addUse(reserveRules,reserve,quantity,name);
  }
 }
 for(const {title,fields} of climateSourceBindings(d)){
  for(const [quantity,source] of fields)addUse(virtualInputs,source,quantity,title);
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
 const usedSources=new Set();
 const missing=new Map([...rememberedPhysicalSensors].filter(([source])=>!presentSources.has(source)));
 const keys=new Set(usesByType.flatMap(([,map])=>[...map.keys()]));
 // Keep a disconnected probe reachable for replacement, even if its only
 // consumer is now manual. The active-use labels above stay unchanged.
 if(canConfigure&&!coreChanged)for(const {rule,active} of savedSensorRules(d)){
  if(active)continue;
  for(const source of rule.source_policy?.sources||[rule.source]){
   if(source)keys.add(seriesKey({source,signal:rule.signal}));
  }
 }
 for(const key of keys){
  const [source,id]=key.split('|');
  usedSources.add(source);
  if(presentSources.has(source))continue;
  let sensor=missing.get(source);
  if(!sensor){
   const location=parseSensorSource(source);
   if(!location)continue;
   sensor={source,...location,signals:[]};
   missing.set(source,sensor);
  }
  if(!sensor.signals.some(signal=>signal.id===id)){
   missing.set(source,{...sensor,signals:[...sensor.signals,{id}]});
  }
 }
 return {presentSources,missing,usesByType,usedSources};
}
function updateSensorInventory(d){
 sensorInventory=collectSensorInventory(d);
 if(currentView==='sensors')renderSensorList(d,sensorInventory);
}
function sensorHeading(box,sensor,title,status,ok,named=false){
 box.style.order=Number.isInteger(sensor.channel)?sensor.channel:9;
 box.setAttribute('aria-label',sensor.source?title+' · '+sensorPort(sensor):title);
 const header=row(box,title,status);
 header.className='sensor-head';
 header.lastChild.className=ok?'ready':'';
 if(sensor.source){
  const port=document.createElement('small');
  port.textContent=(named?sensor.type+' · ':'')+sensorPort(sensor)+' · '+sensorAddress(sensor.address);
  header.firstChild.append(port);
 }
}
function measurementText(sensor,reading,absent,status){
 if(absent)return uiText('missing');
 if(sensor.binding_required)return uiText('sensorBindingHeld');
 if(physicalReadingExpired(sensor,reading))return sensorQuality('STALE');
 if(usablePhysicalReading(sensor,reading)){
  return uiMeasure(reading.value,reading.unit);
 }
 if(status==='rangeOutside'||status==='rangeRejected')return '—';
 if(reading.valid||reading.quality==='OK')return uiText('invalidValue');
 return reading.quality==='MISSING'&&sensor.ready?uiText('waitReading'):sensorQuality(reading.quality);
}
function measurementAge(sensor,reading,absent){
 return !absent&&Number.isFinite(reading.age_ms)&&usablePhysicalReading(sensor,reading)?
  ' · '+uiText('sensorAge').replace('{age}',uiMeasure(reading.age_ms/1000,'s')):'';
}
function renderSensorList(d,inventory=collectSensorInventory(d)){
 const {presentSources,missing,usesByType}=inventory;
 const setupFocus=document.activeElement?.dataset.setupSource;
 const focusedName=document.activeElement?.dataset.nameSource;
 renderMqttSensors(d,usesByType);
 const list=el('sensorList');
 const focus=list.contains(document.activeElement)?document.activeElement.dataset:{};
 const focusedSource=focus.sensorSource||focus.reviewSource||focus.settingsSource;
 let sensorFocusTarget;
 // Only a change to the card structure needs new controls. Preserve focus
 // and update the value text nodes directly for ordinary sensor polls.
 const cards=[...d.devices,...missing.values()].map(sensor=>{
  const absent=!!sensor.source&&!presentSources.has(sensor.source);
  const status=absent?(rememberedPhysicalSensors.has(sensor.source)?'removedSensor':'configuredOnly'):sensorStatus(sensor);
  return {sensor,absent,status};
 });
 const session=d.cube_id+'|'+d.boot_session_id;
 const shape=JSON.stringify([session,d.equipment_revision,coreChanged,uiLanguage,canConfigure,
  !!soilDevices(d).length,[...dashboardCardSources],[...hiddenOverviewSignals],
  cards.map(({sensor:s,status})=>[s.source,s.type,s.channel,s.address,status,!!s.ready,
   localSensorName(s.source),(s.signals||[]).map(r=>[r.id,r.unit])]),
  usesByType.map(([,map])=>[...map].map(([key,names])=>[key,[...names]])),[...visibleSourceCards]]);
 if(cards.length&&shape===list.cardShape){
  let index=0;
  for(const {sensor,absent,status} of cards){
   if(!sensor.source||sensor.binding_required&&!absent)continue;
   for(const reading of sensor.signals||[]){
    const text=measurementText(sensor,reading,absent,status),[node,age]=list.valueNodes[index++];
    if(node.data!==text)node.data=text;
    const elapsed=measurementAge(sensor,reading,absent);
    if(age.textContent!==elapsed)age.textContent=elapsed;
   }
  }
  renderSensorPorts(d,missing);
  if(setupFocus)focusSensorSetup(setupFocus);
  focusSensorName(focusedName);
  return;
 }
 const expanded=list.session===session?[...list.querySelectorAll('.expanded')].map(n=>n.dataset.sensorSource):[];
 list.session=session;
 list.cardShape=null;
 list.valueNodes=[];
 list.replaceChildren();
 if(!d.devices.length&&!missing.size&&!soilDevices(d).length){
  const mux=d.i2c_root_scan?.mux_state;
  list.textContent=(el('mqttSensorPanel').hidden?'':'I²C · ')+uiText(mux==='unknown'||mux==='isolation_required'||mux==='absent'?'sensorPortsUnavailable':'noneDetected');
 }
 for(const {sensor,absent,status} of cards){
  const box=document.createElement('article');
  box.dataset.sensorSource=sensor.source||'';
  box.tabIndex=-1;
  if(sensor.source&&sensor.source===focusedSource)sensorFocusTarget=box;
  const name=localSensorName(sensor.source)||(sensor.type==='SHT4x'?uiText('climateSensorName'):
   sensor.type==='SCD41'?'CO₂ & '+uiText('climateSensorName'):'');
  const title=sensor.source?name||sensor.type:sensorPort(sensor);
  sensorHeading(box,sensor,title,uiText(status),status==='sensorReady',!!name);
  const advice=sensorAdvice(sensor,status);
  if(advice){
   const note=document.createElement('p');
   note.className='sub sensor-advice';note.textContent=advice;box.append(note);
  }
  if(!sensor.source){
   // An address response alone cannot identify a chip or its measurements.
   list.append(box);
   continue;
  }
  const actions=document.createElement('div');
  actions.className='sensor-actions';
  if(!absent&&sensor.ready&&sensorIdentityMatches(sensor)&&(sensor.binding_required?canConfigure:mainSignals(sensor).length)){
   const review=document.createElement('button');
   review.type='button';
   review.textContent=uiText(sensor.binding_required?'sensorBindingReview':'mainReadings');
   if(sensor.binding_required)review.className='primary';
   review.setAttribute('aria-haspopup','dialog');
   review.dataset.reviewSource=sensor.source;
   if(sensor.source===focus.reviewSource)sensorFocusTarget=review;
   review.onclick=()=>openBindingReview(sensor.source);
   actions.append(review);
  }
  const details=document.createElement('div');
  details.className='actions sensor-location';
  sensorNameButton(details,sensor.source);
  if(!absent&&!sensor.binding_required&&sensor.signals?.length)sensorSetupButton(details,sensor.source);
  if(canConfigure&&!coreChanged&&!sensor.binding_required&&inventory.usedSources.has(sensor.source))sensorReplacement.addButton(details,sensor.source);
  const toggle=button(actions,uiText('sensorOptions'),()=>{
   toggle.setAttribute('aria-expanded',String(box.classList.toggle('expanded')));
  });
  toggle.type='button';toggle.className='sensor-settings-toggle';
  toggle.dataset.settingsSource=sensor.source;
  box.classList.toggle('expanded',expanded.includes(sensor.source));
  toggle.setAttribute('aria-expanded',String(box.classList.contains('expanded')));
  if(sensor.source===focus.settingsSource)sensorFocusTarget=toggle;
  for(const reading of sensor.signals||[]){
   if(sensor.binding_required&&!absent)continue;
   const value=measurementText(sensor,reading,absent,status);
   const title=uiSignal(reading.id);
   const group=document.createElement('div');
   group.className='sensor-measurement';
   const measurement=row(group,title,value);
   const age=document.createElement('small');
   age.className='sensor-age';
   age.textContent=measurementAge(sensor,reading,absent);
   list.valueNodes.push([measurement.lastElementChild.firstChild,age]);
   measurement.lastElementChild.append(age);
   measurement.classList.add('sensor-reading');
   if(dashboardCardSources.get(reading.id)===sensor.source&&!hiddenOverviewSignals.has(reading.id))
    measurement.firstChild.title=uiText('mainReadings');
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
    if(!link.hidden&&key===focus.series)sensorFocusTarget=link;
    if(!absent||visibleSourceCards.has(key)){
     const toggle=dashboardCardToggle(group,key,title);
     if(key===focus.cardKey)sensorFocusTarget=toggle;
    }
   }
  }
  box.append(actions,details);
  list.append(box);
 }
 list.cardShape=shape;
 sensorFocusTarget?.focus({preventScroll:true});
 focusSensorName(focusedName);
 renderSensorPorts(d,missing);
 if(setupFocus)focusSensorSetup(setupFocus);
}
