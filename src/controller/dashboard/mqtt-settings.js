function mqttTlsChanged(changePort){
 const secure=el('mqttTls').checked,port=el('mqttPort');
 el('mqttCaField').hidden=!secure;
 if(changePort&&port.value===(secure?'1883':'8883'))port.value=secure?'8883':'1883';
}
function liveMqttBindings(forBackup=true){
 const mqtt=state?.mqtt;
 if(!connected||coreChanged||!mqtt)return null;
 if(forBackup&&(mqtt.inputs_ok!==true||!state.boot_session_id||!state.cube_id))return null;
 // Local status omits the list when the input bank is empty.
 const rows=Object.hasOwn(mqtt,'inputs')?mqtt.inputs:[];
 if(!Array.isArray(rows))return null;
 try{
  const bindings=rows.map(({id,signal})=>({id,signal}));
  canonicalMqttBindings(bindings);
  return bindings;
 }catch{return null;}
}
let mqttRestoreDraft=null,mqttBackupRead=0;
function canonicalMqttBindings(rows){
 const signals=Array.from(el('mqttInputSignal').options,option=>option.value);
 if(!Array.isArray(rows)||rows.length>4||rows.some(row=>!row||Object.keys(row).length!==2||
  typeof row.id!=='string'||!/^[a-z0-9]{1,18}$/.test(row.id)||!signals.includes(row.signal))||
  new Set(rows.map(row=>row.id)).size!==rows.length)throw Error();
 return rows.map(({id,signal})=>({id,signal})).sort((a,b)=>a.id<b.id?-1:a.id>b.id?1:0);
}
function gateMqttRestore(){
 const live=liveMqttBindings();
 el('downloadMqttInputs').disabled=!live||busy;
 const draft=mqttRestoreDraft;
 let matches=false;
 if(draft&&live&&draft.boot===state.boot_session_id&&draft.backup.cube_id===state.cube_id){
  matches=JSON.stringify(canonicalMqttBindings(live))===JSON.stringify(draft.expected);
 }
 if(draft&&!matches){
  mqttRestoreDraft=null;
  uiNote('mqttInputRestoreReview','bindingChanged');
 }
 el('restoreMqttInputs').disabled=!!dashboardRole||!mqttRestoreDraft||busy||!confirmedPause(state);
}
function downloadMqttInputs(){
 const live=liveMqttBindings();
 if(!live||busy)return;
 downloadJson({format:'grova-mqtt-inputs',version:1,cube_id:state.cube_id,inputs:canonicalMqttBindings(live)},
  'grova-mqtt-inputs.json',2048);
}
function mqttInputNotes(inputs){
 if(!inputs.length)return [];
 const uses=sensorUses(state);
 return inputs.map(input=>{
  const key=seriesKey({source:'mqtt/'+input.id,signal:input.signal}),parts=[];
  for(const [label,map] of uses){
   const names=map.get(key);
   if(names)parts.push(uiText(label)+' · '+[...names].join(', '));
  }
  if(uses.some(([label,map])=>label==='virtualInput'&&map.has(key)))parts.push(uiText('bindingTiming'));
  return parts.join(' · ');
 });
}
async function previewMqttInputs(file){
 const generation=++mqttBackupRead,review=el('mqttInputRestoreReview');
 mqttRestoreDraft=null;review.textContent='';gateMqttRestore();
 if(!file)return;
 try{
  const live=liveMqttBindings();
  if(!live)return uiNote(review,'bindingMissing');
  const cube=state.cube_id,boot=state.boot_session_id,expected=canonicalMqttBindings(live);
  if(file.size>2048)return uiNote(review,'bindingSize');
  const backup=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(generation!==mqttBackupRead)return;
  if(!connected||cube!==state?.cube_id||boot!==state?.boot_session_id)return uiNote(review,'bindingChanged');
  if(!backup||Object.keys(backup).length!==4||backup.format!=='grova-mqtt-inputs'||backup.version!==1||
   backup.cube_id!==cube)return uiNote(review,'bindingFormat');
  backup.inputs=canonicalMqttBindings(backup.inputs);
  const describe=rows=>rows.map(row=>row.id+' ('+uiSignal(row.signal)+')').join(', ')||uiText('bindingNone');
  if(JSON.stringify(backup.inputs)===JSON.stringify(expected))uiNote(review,'bindingSame');
  else{
   mqttRestoreDraft={backup,expected,boot};
   const removed=expected.filter(old=>!backup.inputs.some(next=>old.id===next.id&&old.signal===next.signal));
   translatedNote(review,()=>{
    const changes=uiFormat('bindingReview',{current:describe(expected),next:describe(backup.inputs)});
    const notes=mqttInputNotes(removed).map((note,i)=>note?removed[i].id+' · '+note:'').filter(Boolean);
    return notes.length?changes+' '+uiText('bindingAffected')+' · '+notes.join(' / '):changes;
   });
  }
 }catch{if(generation===mqttBackupRead)uiNote(review,'bindingInvalid');}
 gateMqttRestore();
}
async function restoreMqttInputs(){
 gateMqttRestore();
 if(el('restoreMqttInputs').disabled)return;
 const {backup,expected,boot}=mqttRestoreDraft;
 mqttRestoreDraft=null;el('restoreMqttInputs').disabled=true;
 el('mqttInputRestoreReview').textContent='';
 await send({cmd:'restore_mqtt_inputs',boot_session_id:boot,expected_inputs:expected,backup});
}
function previewMqttInput(){
 const mqtt=state?.mqtt,id=el('mqttInputId'),example=el('mqttInputExample');
 const live=!dashboardRole&&freshSetupStatus()&&mqtt&&mqtt.inputs_ok!==false&&!!liveMqttBindings(false);
 const broker=live&&(mqtt.connected??state.mqtt_connected);
 const status=el('mqttInputStatus'),text=uiText(dashboardRole?'bindingPaired':!live?'bindingMissing':!broker?'bindingConnect':
  !state.time_synced?'bindingClock':'bindingReady');
 if(status.textContent!==text)status.textContent=text;
 el('mqttInputBroker').hidden=!live||broker;
 example.hidden=!live||!id.validity.valid;
 if(example.hidden)return;
 const option=el('mqttInputSignal').selectedOptions[0];
 const signature=JSON.stringify([state.cube_id,id.value,option.value]);
 if(example.dataset.signature===signature)return;
 example.dataset.signature=signature;
 const {unit,example:value}=option.dataset;
 // An example timestamp stays in the past so a copied sample cannot look fresh.
 const payload={v:1,epoch_s:1704067200,unit,value:Number(value)};
 el('mqttInputSource').textContent='mqtt/'+id.value;
 el('mqttInputTopic').textContent='grova/v1/cubes/'+state.cube_id+'/input/'+id.value;
 el('mqttInputPayload').textContent=JSON.stringify(payload);
}
function renderMqttInputs(){
 previewMqttInput();
 const list=el('mqttInputList'),inputs=liveMqttBindings(false)?(state.mqtt.inputs||[]):null;
 const notes=inputs?mqttInputNotes(inputs):[];
 const signature=JSON.stringify([uiLanguage,!!dashboardRole,inputs?.map(({id,signal,unit,value})=>[id,signal,unit,value]),notes]);
 if(list.dataset.signature===signature)return;
 list.dataset.signature=signature;
 if(mqttRestoreDraft)el('mqttInputRestoreReview').querySelector('[data-ui-note]')?.translateNote();
 list.replaceChildren();
 if(!inputs){
  const item=document.createElement('li');
  item.textContent=uiText('bindingMissing');list.append(item);return;
 }
 for(const [index,input] of inputs.entries()){
  const item=document.createElement('li'),name=document.createElement('span');
  name.textContent=input.id+' · '+uiSignal(input.signal)+' · '+
   (!dashboardRole&&Number.isFinite(input.value)?uiMeasure(input.value,input.unit):uiText('bindingUnavailable'));
  item.append(name);
  if(notes[index]){
   const hint=document.createElement('p');
   hint.className='sub';
   hint.textContent=notes[index];
   item.append(hint);
  }
  // Paired firmware can only clear the entire inherited bank.
  if(!dashboardRole||inputs.length===1)button(item,uiText('vRemove'),()=>{
   const expected=liveMqttBindings(false);
   if(!expected)return uiNote('message','bindingMissing');
   send({cmd:'set_mqtt_inputs',expected_inputs:expected,inputs:expected.filter(row=>row.id!==input.id)});
  });
  list.append(item);
 }
}
function saveMqttInput(){
 if(dashboardRole)return;
 const id=el('mqttInputId').value,signal=el('mqttInputSignal').value,expected=liveMqttBindings(false);
 if(!expected)return uiNote('message','bindingMissing');
 if(expected.length>=4||expected.some(row=>row.id===id)){
  return uiNote('message','bindingLimit');
 }
 send({cmd:'set_mqtt_inputs',expected_inputs:expected,inputs:[...expected,{id,signal}]});
}
async function saveMqtt(){
 const tls=el('mqttTls').checked,ca=el('mqttCa').value.trim();
 if(tls&&((!ca&&!state?.mqtt?.tls)||(ca&&!/^-----BEGIN CERTIFICATE-----\s+[A-Za-z0-9+/=\s]+-----END CERTIFICATE-----$/.test(ca)))){
  uiNote('message','brokerInvalidCa');
  return;
 }
 const result=send({cmd:'set_mqtt_config',host:el('mqttHost').value,port:Number(el('mqttPort').value),user:el('mqttUser').value,
  password:el('mqttPassword').value,tls,...(tls&&ca?{tls_ca:ca}:{})});
 el('mqttPassword').value='';
 if(await result)el('mqttCa').value='';
}
