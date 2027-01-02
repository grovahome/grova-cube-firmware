let referenceRequest=0,referenceSnapshot=null,referenceCandidate=null;
function selectedReferenceKey(){
 const selection=el('sensorReferenceChannel').value;
 if(!selection||!referenceSnapshot||referenceSnapshot.cube_id!==state?.cube_id)return '';
 return 'grova.sensor-reference.v1:'+JSON.stringify([referenceSnapshot.cube_id,...JSON.parse(selection)]);
}
function referenceRange(unit){return unit==='ppm'?[0,65535]:unit==='°C'?[-40,85]:[0,100];}
function validReferencePair(pair,unit){
 const [low,high]=referenceRange(unit);
 return !!unit&&pair?.version===1&&[pair.raw,pair.reference].every(v=>Number.isFinite(v)&&v>=low&&v<=high)&&
  isUint32(pair.sampled_at_ms)&&typeof pair.boot==='string'&&/^[0-9a-f]{16}$/i.test(pair.boot);
}
function recordedReference(){
 const key=selectedReferenceKey();
 if(!key)return null;
 try{
  const saved=JSON.parse(localStorage.getItem(key));
  const unit=referenceUnit(JSON.parse(el('sensorReferenceChannel').value)[2]);
  if(!validReferencePair(saved,unit))return null;
  const {version,raw,reference,sampled_at_ms,boot}=saved;
  return {version,raw,reference,sampled_at_ms,boot};
 }catch(e){return null;}
}
function gateSensorReferences(){
 const saved=!!recordedReference(),key=selectedReferenceKey();
 el('compareSensorReference').disabled=!connected||!key;
 el('rememberSensorReference').disabled=!connected||!key||referenceCandidate?.key!==key;
 el('readCorrectedSensor').disabled=!connected||!saved;
 el('forgetSensorReference').disabled=!saved;
 el('exportSensorReference').disabled=!saved;
 el('importSensorReference').disabled=!connected||!key;
 const offsets=referenceSnapshot?.display_offsets;
 el('displayOffsets').hidden=!offsets;
 el('reloadOffsets').disabled=!connected||busy;
 const enabled=canChangeOffset();
 el('saveSensorOffset').disabled=!enabled||!offsets.settings_ok||!savedOffset();
 el('resetSensorOffsets').hidden=offsets?.settings_ok!==false;
 el('resetSensorOffsets').disabled=!enabled;
 for(const button of el('offsetList').querySelectorAll('button'))button.disabled=!enabled;
 const replacements=el('sensorReplacements');
 for(const button of replacements.querySelectorAll('button'))button.disabled=!canConfirmSensor();
 for(const label of replacements.querySelectorAll('[data-affected-source]')){
  const text=replacementImpacts(label.dataset.affectedSource).join(' · ');
  if(label.textContent!==text)label.textContent=text;
 }
}
function canConfirmSensor(snapshot=referenceSnapshot){
 return freshSetupStatus()&&canConfigure&&!busy&&confirmedPause(state)&&!!state?.boot_session_id&&
  snapshot?.cube_id===state.cube_id&&snapshot.boot_session_id===state.boot_session_id;
}
function validReplacement(item){
 const {serial_hex:current,previous_serial_hex:previous,replacements_since_boot:count}=item;
 return item.binding_error===undefined&&validReferenceSerial(previous)&&validReferenceSerial(current)&&
  previous.length===current.length&&previous.toUpperCase()!==current.toUpperCase()&&
  isUint32(count)&&count!==4294967295;
}
function replaceChip(snapshot,{source,serial_hex,previous_serial_hex,replacements_since_boot}){
 return send({cmd:'confirm_sensor_replacement',boot_session_id:snapshot.boot_session_id,confirm:true,
  source,serial_hex,previous_serial_hex,replacements_since_boot},{requireReadback:true});
}
function replacementImpacts(source){
 const impacts=[];
 for(const [label,uses] of sensorUses(state)){
  const names=new Set();
  for(const [key,items] of uses)if(key.startsWith(source+'|'))for(const name of items)names.add(name);
  if(names.size)impacts.push(uiText(label)+' · '+[...names].join(', '));
 }
 return impacts;
}
function renderSensorReplacements(){
 const list=el('sensorReplacements'),snapshot=referenceSnapshot;
 list.replaceChildren();
 for(const item of snapshot?.items||[]){
  const {source,serial_hex,previous_serial_hex,replacements_since_boot}=item;
  if(item.binding_error===undefined&&previous_serial_hex===undefined)continue;
  const line=document.createElement('p');
  list.append(line);
  if(!validReplacement(item)){
   line.textContent=source+' · '+uiText('bindingError');
   continue;
  }
  const identity=source+' · '+previous_serial_hex+' → '+serial_hex;
  const impacts=document.createElement('span');
  impacts.dataset.affectedSource=source;
  impacts.textContent=replacementImpacts(source).join(' · ');
  line.append(identity+' · '+uiText('bindingHeld')+' '+uiText('assistantReplace')+' ',impacts,' ');
  const button=document.createElement('button');
  button.type='button';
  button.textContent=uiText('bindingApprove');
  button.disabled=!canConfirmSensor();
  button.onclick=async()=>{
   if(referenceSnapshot!==snapshot||!canConfirmSensor())return;
   if(!confirm([identity,...replacementImpacts(source),uiText('bindingQuestion')].join('\n'))||!canConfirmSensor())return;
   await replaceChip(snapshot,item);
   if(connected&&el('sensorReference').open)await loadSensorReferences();
  };
  line.append(button);
 }
}
function canChangeOffset(){
 return connected&&!busy&&!coreChanged&&confirmedPause(state)&&state?.boot_session_id&&
  referenceSnapshot?.cube_id===state.cube_id&&referenceSnapshot.boot_session_id===state.boot_session_id&&
  isUint32(referenceSnapshot.display_offsets?.revision);
}
function savedOffset(){
 const pair=recordedReference();
 if(!pair)return null;
 const [source,serial_hex,signal]=JSON.parse(el('sensorReferenceChannel').value);
 const offset_milli=Math.round((pair.reference-pair.raw)*1000);
 if(!offset_milli||!['climate.temperature_c','climate.humidity_pct'].includes(signal))return null;
 return {source,serial_hex,signal,offset_milli};
}
function validReferenceSerial(value){
 return typeof value==='string'&&/^(?:[0-9a-f]{8}|[0-9a-f]{12})$/i.test(value);
}
function referenceError(target,error,fallback='refMissing'){
 const key=error?.message;
 uiNote(target,['refMissing','refNoOffsets','refChanged','refExpired','refFileSize','refFileFields',
  'refOther','redOffline','refRawLimits'].includes(key)?key:fallback);
}
function referenceMeasure(value,unit,difference=false){
 const locale=eventLanguages[uiLanguage];
 const label=difference&&unit==='%'?locale.percentagePoints:unit;
 return value.toLocaleString(locale.locale,{maximumFractionDigits:6})+' '+label;
}
function offsetText(row){
 return row.source+' · '+row.serial_hex+' · '+referenceMeasure(row.offset_milli/1000,referenceUnit(row.signal),true);
}
function renderSensorOffsets(){
 const offsets=referenceSnapshot?.display_offsets,list=el('offsetList'),status=el('offsetStatus');
 list.replaceChildren();status.textContent='';
 if(!offsets)return;
 if(!offsets.settings_ok){status.textContent=uiText('refUnconfirmed');return;}
 status.textContent=uiFormat('refSavedCount',{n:offsets.items.length});
 for(const row of offsets.items){
  const item=document.createElement('li'),remove=document.createElement('button');
  const device=referenceSnapshot.items.find(d=>d.source===row.source&&d.serial_hex===row.serial_hex);
  const reading=device?.reference_readings?.find(r=>r.signal===row.signal);
  const unit=referenceUnit(row.signal);
  item.textContent=offsetText(row)+' · '+(Number.isFinite(reading?.raw_value)?
   uiText('refRaw')+referenceMeasure(reading.raw_value,unit)+' · '+(Number.isFinite(reading.corrected_value)?
    uiText('refCorrected')+referenceMeasure(reading.corrected_value,unit):uiText('refRange')):uiText('refNone'));
  remove.type='button';remove.textContent=uiText('refDrop');
  remove.setAttribute('aria-label',uiText('refDrop')+' · '+offsetText(row));
  remove.onclick=()=>changeSensorOffset({...row,offset_milli:0});
  item.append(' ',remove);list.append(item);
 }
}
function saveSensorOffset(){
 const row=savedOffset();
 if(row&&referenceSnapshot?.display_offsets?.settings_ok)changeSensorOffset(row);
}
async function changeSensorOffset(row){
 if(!canChangeOffset())return;
 const offsets=referenceSnapshot.display_offsets;
 if(!!row!==offsets.settings_ok)return;
 const command={cmd:row?'set_sensor_offset':'reset_sensor_offsets',boot_session_id:referenceSnapshot.boot_session_id,
  expected_revision:offsets.revision,confirm:true};
 if(row){
  const {source,serial_hex,signal,offset_milli}=row;
  Object.assign(command,{source,serial_hex,signal,offset_milli});
 }
 const question=row?uiText(row.offset_milli?'refSavePrompt':'refDropPrompt')+offsetText(row):uiText('refResetPrompt');
 if(!confirm(question))return;
 await send(command);
 if(connected&&el('sensorReference').open)await loadSensorReferences();
}
function invalidateSensorComparison(){
 if(referenceSnapshot)++referenceRequest;
 referenceCandidate=null;
 el('sensorReferenceResult').textContent='';
 gateSensorReferences();
}
function storeSensorReference(){
 const candidate=referenceCandidate,key=selectedReferenceKey();
 if(!connected||!key||candidate?.key!==key)return;
 const unit=referenceUnit(JSON.parse(el('sensorReferenceChannel').value)[2]);
 if(!validReferencePair(candidate.pair,unit)){
  invalidateSensorComparison();
  return uiNote('sensorReferenceResult','refFileFields');
 }
 try{
  localStorage.setItem(key,JSON.stringify(candidate.pair));
  referenceCandidate=null;
  uiNote('sensorReferenceResult','refSaved');
 }catch{uiNote('sensorReferenceResult','refFailed');}
 gateSensorReferences();
}
function downloadSelectedReference(){
 const pair=recordedReference();
 if(!pair)return;
 const [source,serial_hex,signal]=JSON.parse(el('sensorReferenceChannel').value);
 downloadJson({format:'grova-sensor-reference',version:1,cube_id:referenceSnapshot.cube_id,source,serial_hex,signal,pair},
  'grova-sensorreferenz.json',2048);
}
async function previewReferenceFile(file){
 invalidateSensorComparison();
 const key=selectedReferenceKey(),request=++referenceRequest;
 if(!file||!key||!connected)return;
 const [source,serial,signal]=JSON.parse(el('sensorReferenceChannel').value),unit=referenceUnit(signal);
 const current=()=>request===referenceRequest&&key===selectedReferenceKey()&&connected;
 const result=el('sensorReferenceResult');
 try{
  if(!file.size||file.size>2048)throw Error('refFileSize');
  const data=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(!current())return;
  const exact=(obj,keys)=>obj&&typeof obj==='object'&&!Array.isArray(obj)&&
   Object.keys(obj).length===keys.length&&keys.every(key=>Object.hasOwn(obj,key));
  if(!exact(data,['format','version','cube_id','source','serial_hex','signal','pair'])||
     data.format!=='grova-sensor-reference'||data.version!==1||
     !exact(data.pair,['version','raw','reference','sampled_at_ms','boot'])||!validReferencePair(data.pair,unit))
   throw Error('refFileFields');
  if(data.cube_id!==state.cube_id||data.source!==source||data.serial_hex!==serial||data.signal!==signal)
   throw Error('refOther');
  const snapshot=await readSensorReferences(request);
  if(!snapshot||!current())return;
  if(!snapshot.data.items.some(device=>device.source===source&&device.serial_hex===serial&&
      device.reference_readings?.some(reading=>reading.signal===signal)))
   throw Error('refChanged');
  referenceCandidate={key,pair:data.pair};
  translatedNote(result,()=>uiFormat('refFileOk',{raw:referenceMeasure(data.pair.raw,unit),
   reading:referenceMeasure(data.pair.reference,unit)}));
  gateSensorReferences();
 }catch(error){
  if(current())referenceError(result,error,'refFileBad');
 }
}
function removeSensorReference(){
 const key=selectedReferenceKey();
 if(!key)return;
 invalidateSensorComparison();
 try{localStorage.removeItem(key);uiNote('sensorReferenceResult','refRemoved');}
 catch{uiNote('sensorReferenceResult','refRemoveFailed');}
 gateSensorReferences();
}
function clearSensorReferences(){
 ++referenceRequest;referenceSnapshot=null;referenceCandidate=null;
 renderSensorReplacements();
 renderSensorOffsets();
 el('sensorReferenceChannel').replaceChildren();
 el('sensorReferenceResult').textContent='';
 gateSensorReferences();
}
function toggleSensorReference(){
 if(el('sensorReference').open)loadSensorReferences();else clearSensorReferences();
}
function referenceUnit(signal){
 return signal==='climate.co2_ppm'?'ppm':signal==='climate.temperature_c'?'°C':signal==='climate.humidity_pct'?'%':null;
}
async function readSensorReferences(request){
 const board=state?.cube_id,boot=state?.boot_session_id,started=performance.now();
 if(!connected||!board||!boot)throw Error('redOffline');
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 if(request!==referenceRequest)return null;
 if(!connected||state?.cube_id!==board||state?.boot_session_id!==boot||
    !response.ok||data?.cube_id!==board||data.boot_session_id!==boot||data.version!==1||
    !Array.isArray(data.items)||!isUint32(data.max_sample_age_ms)||!data.max_sample_age_ms||
    data.max_sample_age_ms>10000)throw Error('refMissing');
 const sources=new Set();
 for(const item of data.items){
  if(typeof item?.source!=='string'||!item.source||sources.has(item.source))throw Error('refMissing');
  sources.add(item.source);
  if(item.reference_readings===undefined)continue;
  if(!Array.isArray(item.reference_readings)||!validReferenceSerial(item.serial_hex))throw Error('refMissing');
  const seen=new Set();
  for(const row of item.reference_readings){
   if(!referenceUnit(row?.signal)||seen.has(row.signal))throw Error('refMissing');
   seen.add(row.signal);
  }
 }
 const offsets=data.display_offsets;
 if(offsets!==undefined){
  if(!isUint32(offsets?.revision)||typeof offsets.settings_ok!=='boolean'||!Array.isArray(offsets.items)||
     offsets.items.length>8||(!offsets.settings_ok&&offsets.items.length))throw Error('refNoOffsets');
  const seen=new Set();
  for(const row of offsets.items){
   const temperature=row?.signal==='climate.temperature_c';
   if(typeof row?.source!=='string'||!row.source||!validReferenceSerial(row.serial_hex)||
      (!temperature&&row.signal!=='climate.humidity_pct')||!Number.isInteger(row.offset_milli)||
      !row.offset_milli||Math.abs(row.offset_milli)>(temperature?125000:100000))throw Error('refNoOffsets');
   const key=JSON.stringify([row.source,row.serial_hex,row.signal]);
   if(seen.has(key))throw Error('refNoOffsets');
   seen.add(key);
   const device=data.items.find(d=>d.source===row.source&&d.serial_hex===row.serial_hex);
   const reading=device?.reference_readings?.find(r=>r.signal===row.signal);
   if(!reading)continue;
   const [low,high]=referenceRange(referenceUnit(row.signal));
   if(reading.offset_milli!==row.offset_milli||reading.corrected_value!==null&&(
      reading.quality!=='OK'||!Number.isFinite(reading.raw_value)||!Number.isFinite(reading.corrected_value)||
      [reading.raw_value,reading.corrected_value].some(v=>v<low||v>high)||
      Math.abs(reading.corrected_value-reading.raw_value-row.offset_milli/1000)>0.00101))
    throw Error('refNoOffsets');
  }
 }
 return {data,elapsed:performance.now()-started};
}
async function loadSensorReferences(){
 clearSensorReferences();
 const request=referenceRequest;
 try{
  const snapshot=await readSensorReferences(request);
  if(!snapshot)return;
  referenceSnapshot=snapshot.data;
  renderSensorReplacements();
  renderSensorOffsets();
  const select=el('sensorReferenceChannel');
  for(const device of referenceSnapshot.items){
   if(device.previous_serial_hex!==undefined||device.binding_error!==undefined)continue;
   for(const reading of device.reference_readings||[]){
    const unit=referenceUnit(reading.signal);
    if(!unit)continue;
    const option=new Option(device.source+' · '+device.serial_hex+' · '+unit);
    option.value=JSON.stringify([device.source,device.serial_hex,reading.signal]);
    select.add(option);
   }
  }
  gateSensorReferences();
  if(!select.length)uiNote('sensorReferenceResult','refEmpty');
 }catch(error){if(request===referenceRequest)referenceError('sensorReferenceResult',error);}
}
async function compareSelectedSensorReference(){await assessSensorReference(false);}
async function previewCorrectedSensor(){await assessSensorReference(true);}
async function assessSensorReference(useSaved){
 const select=el('sensorReferenceChannel'),original=select.value,input=el('sensorReferenceValue');
 if(!original||!referenceSnapshot)return;
 const [source,serial,signal]=JSON.parse(original),unit=referenceUnit(signal);
 const entered=input.value,reference=Number(entered),limits=referenceRange(unit);
 const saved=useSaved?recordedReference():null;
 if(useSaved&&!saved)return;
 invalidateSensorComparison();
 const result=el('sensorReferenceResult');
 if(!useSaved&&(!entered||!Number.isFinite(reference)||reference<limits[0]||reference>limits[1])){
  uiNote(result,'refLimits');return;
 }
 const request=++referenceRequest,prior=referenceSnapshot;
 try{
  const snapshot=await readSensorReferences(request);
  if(!snapshot||original!==select.value||entered!==input.value)return;
  const data=snapshot.data,device=data.items.find(item=>item.source===source&&item.serial_hex===serial);
  const r=device?.reference_readings?.find(item=>item.signal===signal);
  if(data.boot_session_id!==prior.boot_session_id||data.cube_id!==prior.cube_id||!device)
   throw Error('refChanged');
  if(r?.quality!=='OK'||!Number.isFinite(r.raw_value)||!isUint32(r.sampled_at_ms)||!isUint32(r.age_ms)||
     r.age_ms+snapshot.elapsed>=data.max_sample_age_ms)throw Error('refExpired');
  if(r.raw_value<limits[0]||r.raw_value>limits[1])throw Error('refRawLimits');
  if(useSaved){
   const offset=saved.reference-saved.raw,corrected=r.raw_value+offset;
   translatedNote(result,()=>uiText('refRaw')+referenceMeasure(r.raw_value,unit)+' · '+
    (corrected<limits[0]||corrected>limits[1]?uiText('refOutside'):uiText('refPreview')+referenceMeasure(corrected,unit))+
    uiText('refOffset')+referenceMeasure(offset,unit,true));
   return;
  }
  referenceCandidate={key:selectedReferenceKey(),pair:{version:1,raw:r.raw_value,reference,
   boot:data.boot_session_id,sampled_at_ms:r.sampled_at_ms}};
  gateSensorReferences();
  translatedNote(result,()=>uiFormat('refSuggestion',{raw:referenceMeasure(r.raw_value,unit),
   reading:referenceMeasure(reference,unit),offset:referenceMeasure(reference-r.raw_value,unit,true),tick:r.sampled_at_ms}));
 }catch(error){if(request===referenceRequest&&original===select.value&&entered===input.value)referenceError(result,error);}
}
