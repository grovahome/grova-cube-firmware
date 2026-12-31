// Rebuild the localized selectors without changing a selection or a pending draft.
function renderMeasurementOptions(){
 for(const id of ['mqttInputSignal','redundancySignal']){
  const select=el(id),current=select.value;
  select.replaceChildren(...Object.entries(physicalSignals).map(([signal,{unit}])=>
   new Option(uiSignal(signal)+(unit==='index'?'':' ('+uiUnit(unit)+')'),signal)));
  if(current)select.value=current;
 }
}
function ruleLimits(source,signal){
 if(source.startsWith('mqtt/'))return physicalSignals[signal];
 const limits=sensorBounds[source.split('@')[0]];
 return limits?.signal===signal?limits:null;
}
// MQTT v1 has an upper age bound, not the exact sample time used by a quorum.
function achievableQuorum(policy){
 return policy.quorum<=policy.sources.filter(source=>!source.startsWith('mqtt/')).length;
}
function ruleInputLimits(source,signal,policy){
 const sources=policy&&policy.signal===signal&&policy.sources[0]===source?policy.sources:[source];
 let result=null;
 for(const id of sources){
  const bounds=ruleLimits(id,signal);
  if(bounds)result=result?{unit:bounds.unit,min:Math.max(result.min,bounds.min),max:Math.min(result.max,bounds.max)}:bounds;
 }
 return result;
}
const signalOf=key=>key.split('|')[1];
const isPressureRule=key=>[airVpdQuantity,...vaporPressureQuantities,...leafVpdQuantities].includes(signalOf(key));
function ruleDefaults(key){
 const id=signalOf(key),physical=physicalSignals[id];
 if(physical)return [physical.target,physical.band,physical.hysteresis];
 if(isPressureRule(key))return ['',.5,.05];
 if(id==='climate.humidity_difference_pp')return ['',10,2];
 if(id==='climate.co2_difference_ppm')return ['',400,50];
 if(['climate.absolute_humidity_g_m3','climate.drying_potential_g_kg','climate.drying_potential_estimated_g_kg'].includes(id))
  return ['',2,.2];
 return ['',4,.5];
}
// A reading can expire before the next status response. Recheck all open
// displays at the earliest deadline, sharing one timer across the page.
let measurementExpiry=Infinity,measurementTimer;
function measurementCurrent(age){
 if(age===undefined)return true;
 if(!isUint32(age))return false;
 const expiry=setupReceivedAt+10000-age;
 const remaining=expiry-performance.now();
 if(remaining<=0)return false;
 if(expiry<setupReceivedAt+setupFreshMs&&expiry<measurementExpiry){
  clearTimeout(measurementTimer);
  measurementExpiry=expiry;
  measurementTimer=setTimeout(()=>{
   measurementExpiry=Infinity;
   if(!freshReadingStatus())return; // The status timeout handles a disconnected Core.
   renderReadingCards(state);
   if(currentView==='sensors')renderSensorList(state,sensorInventory);
   if(el('mqttInputs').open)renderMqttInputs();
   updateOnboarding();
   refreshSensorOptions();
  },Math.ceil(remaining));
 }
 return true;
}
function assistantReading(source,signal){
 if(!freshSetupStatus()||!source||!Object.hasOwn(physicalSignals,signal))return null;
 if(source.startsWith('mqtt/')){
  const entry=mqttSensorSignals(state).find(item=>item.source===source&&item.quantity===signal);
  return entry?.valid&&measurementCurrent(entry.age)?entry:null;
 }
 return livePhysicalReading(state.devices.find(item=>item.source===source),signal);
}
function livePhysicalReading(device,signal){
 const reading=device?.signals?.find(item=>item.id===signal);
 return reading&&usablePhysicalReading(device,reading)?reading:null;
}
function deviceAvailable(sensor){
 return (sensor.ready===undefined||sensor.ready===true)&&(sensor.valid===undefined||sensor.valid===true)&&
  !sensor.binding_required&&measurementCurrent(sensor.age_ms);
}
function usablePhysicalReading(sensor,reading){
 const limits=ruleLimits(sensor.source,reading.id)||physicalSignals[reading.id];
 return deviceAvailable(sensor)&&reading.valid===true&&Number.isFinite(reading.value)&&
  !!limits&&reading.value>=limits.min&&reading.value<=limits.max&&
  (reading.unit===undefined||reading.unit===physicalSignals[reading.id]?.unit)&&
  (reading.quality===undefined||reading.quality==='OK')&&measurementCurrent(reading.age_ms);
}
function sensorOptions(allowClimateSignals=false){
 const options=new Map(),fresh=freshSetupStatus();
 function add(source,id,unit,location,valid){
  const key=seriesKey({source,signal:id}),available=!!(fresh&&valid);
  const label=uiSignal(id)+' ['+uiUnit(unit)+'] · '+location+(available?'':' · '+uiText('rNoValue'));
  options.set(key,[key,label,available]);
 }
 // Prefer a live local reading. Keep offline choices visible for deliberate configuration.
 for(const sensor of state?.devices||[]){
  if(typeof sensor?.source!=='string'||!sensor.source||!Number.isInteger(sensor.address)||!Number.isInteger(sensor.channel))continue;
  const location=physicalSourceLabel(sensor.source);
  const ready=deviceAvailable(sensor);
  for(const reading of sensor.signals||[]){
   if(!reading?.id||!Object.hasOwn(physicalSignals,reading.id))continue;
   const unit=physicalSignals[reading.id].unit;
   add(sensor.source,reading.id,unit,location,usablePhysicalReading(sensor,reading));
  }
  if(allowClimateSignals&&sensor.air_vpd_kpa!==undefined)
   add(sensor.source,airVpdQuantity,'kPa',location,ready&&Number.isFinite(sensor.air_vpd_kpa));
 }
 // Share the Sensors page's checks for pairing, input identity, clock and broker.
 for(const input of state?mqttSensorSignals(state):[]){
  const {source,quantity,unit,valid}=input;
  add(source,quantity,physicalSignals[quantity]?.unit||unit,sourceWithName(source,'MQTT '+source.slice('mqtt/'.length),quantity),
   valid&&measurementCurrent(input.age));
 }
 if(allowClimateSignals){
  for(const item of state?.virtual_sensors?.items||[]){
   if(!item.source)continue;
   const signals=item.signals||[{id:airVpdQuantity,unit:'kPa',quality:'OK',value:item.air_vpd_kpa}];
   for(const signal of signals){
    if(!namedRuleQuantities.includes(signal.id))continue;
    add(item.source,signal.id,signal.unit,item.name+' ('+uiText('rVirtual')+')',
     signal.quality==='OK'&&Number.isFinite(signal.value)&&measurementCurrent(signal.age_ms));
   }
  }
 }
 return [...options.values()];
}
function ruleSourceOptions(allowClimateSignals,selected){
 const options=sensorOptions(allowClimateSignals);
 // Only a new rule can get a default. Refresh must preserve even an explicit blank.
 if(selected===undefined)selected=options.find(([,,available])=>available)?.[0]||'';
 if(!selected)options.unshift(['',uiText(options.length?'rSelect':'rNone')]);
 else if(!options.some(([key])=>key===selected)){
  const [source,signal]=selected.split('|');
  options.push([selected,uiText('rDisconnected')+' · '+displaySignalSource(source,signal)+' · '+uiSignal(signal)]);
 }
 return {options,selected};
}
function refreshSensorOptions(){
 for(const select of document.querySelectorAll('.rule-source')){
  const {options,selected}=ruleSourceOptions(select.dataset.climateSignals==='1',select.value);
  const signature=JSON.stringify(options);
  if(select.dataset.options===signature)continue;
  select.dataset.options=signature;
  select.replaceChildren(...options.map(([value,label])=>new Option(label,value)));
  select.value=selected;
 }
 refreshRuleBlocks();
}
