function selectField(parent,id,label,options,value){const l=document.createElement('label');l.textContent=label;const input=document.createElement('select');input.id=id;for(const [v,text] of options){const o=document.createElement('option');o.value=v;o.textContent=text;input.append(o);}input.value=value??'';input.onchange=()=>{equipmentDirty=true;};l.append(input);parent.append(l);return input;}
function inputField(parent,id,label,value,type='text'){const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');input.id=id;input.type=type;input.value=value;input.oninput=()=>{equipmentDirty=true;};l.append(input);parent.append(l);return input;}

const futureConnectors={
 adc1:['ADC 1','Analoger Eingang – noch nicht in der Firmware verfügbar.','Analogue input unavailable in this firmware.'],
 adc2:['ADC 2','Analoger Eingang – noch nicht in der Firmware verfügbar.','Analogue input unavailable in this firmware.'],
 onewire:['1-Wire','Vorbereitet für eine spätere Firmwareversion.','Reserved for a later firmware version.'],
 safety:['Safety','Schutzkontakt – Auswertung noch nicht implementiert.','The safety contact is not monitored yet.'],
 water:['Wasser-Schutzkontakt','Auswertung und Schutzlogik noch nicht implementiert.','Monitoring and protection are not implemented yet.','Water safety contact'],
 rs485:['RS485','Schnittstelle noch nicht in der Firmware verfügbar.','Interface unavailable in this firmware.'],
 uart:['UART','Schnittstelle noch nicht zur Gerätezuordnung verfügbar.','Interface unavailable for device assignment.'],
 encoder:['Drehgeber','Lokale Bedienung am Gehäuse. Keine frei zuweisbare Geräteschnittstelle.','Local control on the enclosure. Cannot be assigned to a device.','Encoder']
};
function mapNote(id){
 const info=el('mapInfo'),[title,de,en,english]=futureConnectors[id];
 info.dataset.connectorNote=id;
 info.textContent=uiLanguage==='en'?(english||title)+' · '+en:title+' · '+de;
}
function renderMapLanguage(){
 const panel=el('portMap');
 for(const option of el('connectorSelect').options)if(/^FAN[12]$/.test(option.value))option.textContent=mapPortName(option.value);
 panel.lang=uiLanguage;
 panel.querySelector('section').setAttribute('aria-label',uiText('controllerPorts'));
 el('mapPorts').setAttribute('aria-label',uiText('portAssignments'));
 for(const node of panel.querySelectorAll('#controllerMap [data-connector]')){
  const id=node.dataset.connector;
  if(id==='sensors')node.setAttribute('aria-label',uiText('sensorPorts'));
  else if(id==='display')node.setAttribute('aria-label',uiText('displaySetup'));
  else if(id==='encoder')node.setAttribute('aria-label',uiText('encoderInput'));
  else if(Object.hasOwn(futureConnectors,id))node.setAttribute('aria-label',node.querySelector('text').textContent+' – '+uiText('notAvailable'));
  else if(/^FAN[12]$/.test(id)&&!state)node.setAttribute('aria-label',mapPortName(id));
 }
 const note=el('mapInfo').dataset.connectorNote;
 if(note)mapNote(note);
}
function portDevice(id){
 if(/^FAN[12]$/.test(id)){
  const fan=state?.fan_ports?.[Number(id.slice(-1))-1];
  return fan?.enabled?fan:null;
 }
 return state?.equipment.find(e=>e.output===id||e.power_output===id)||null;
}
function mapPortName(id){
 const capability=state?.output_capabilities.find(c=>c.id===id);
 return capability?portLabel(capability,deviceText('port')):deviceText('pwmFan')+id.slice(-1);
}
function outputIds(){return [...orderedPorts(state).map(c=>c.id),'FAN1','FAN2'];}
function availablePorts(){return state?outputIds().filter(id=>!portDevice(id)&&!state.outputs.some(o=>o.id===id&&o.assigned)):[];}
function selectConnector(id){
 selectedConnector=id;
 el('connectorSelect').value=id;
 filterConnectorEditor();
 updateControllerMap();
}
function filterConnectorEditor(){
 for(const card of document.querySelectorAll('#equipmentEditor .port')){
  const id=card.dataset.port;
  card.hidden=selectedConnector!=='all'&&id!==selectedConnector;
 }
}
function mapAction(id){
 if(id==='display'){showView('settings');el('displayController').closest('details').open=true;el('displayController').focus();return;}
 if(id==='sensors'){showView('sensors');el('view-sensors').focus();return;}
 if(Object.hasOwn(futureConnectors,id)){mapNote(id);return;}
 if(!connected||!state)return;
 const existing=portDevice(id);
 startWizard(existing?.output||id);
}
function addPortLink(parent,id,name,description,occupied,action){
 const control=document.createElement('button'),title=document.createElement('strong'),status=document.createElement('small');
 title.textContent=name;status.textContent=description;
 control.append(title,status);control.dataset.occupied=String(occupied);control.dataset.connector=id;control.onclick=action;
 parent.append(control);
}
const deviceReasonsEn={
 PUMP_CLOCK_REVERSED:'Clock earlier than the last pump entry',
 PUMP_INPUT_CHANGED:'Reading stale or changed at startup. Pump pulse skipped.',
 PUMP_TIME_CHANGED:'Clock or budget date changed at startup. Pump pulse skipped.',
 PUMP_COOLDOWN:'Pump cooldown active',PUMP_MINUTE_USED:'This local minute or a later one is already recorded',
 PUMP_DAILY_LIMIT:'Daily limit too low for this pump pulse',PUMP_BUDGET_STORAGE:'Daily limit unavailable. Check storage.',
 PUMP_BUDGET_CLOCK:'Daily limit requires valid UTC time',MANUAL_OVERRIDE:'Local manual control takes priority',
 REST:'Operation paused',OTA:'Firmware update',STORAGE:'Check storage',OUTPUT_INIT:'Output not ready',
 MANUAL:'Manual control',RUNTIME_COMPLETE:'Runtime complete',SCHEDULE:'Schedule active',
 WAIT_TIME:'Waiting for a valid clock',OFF:'Off',FAULT:'Fault',AUTO:'Configured rule active',
 SETUP:'Wi-Fi setup active',STARTUP_LOCK:'Locked after restart',DISABLED:'Port disabled',
 TACHO_FAULT:'Fan speed fault',WAIT_EVALUATION:'Not evaluated yet',MISSING:'Sensor unreachable',
 STALE:'Reading stale',INVALID:'Invalid reading',FALLBACK:'Fallback due to another missing reading',
 OK:'Valid',unknown_sample_time:'Measurement time unknown',NONE:'No interlock',DELAY:'Change delayed',
 SAME_DEMAND:'Equal demand, order decides',SELECTED:'Determines device demand',LOWER_PRIORITY:'Higher priority limit action takes precedence',
 LOWER_DEMAND:'Another rule requests more output',HIGHER_DEMAND:'Another rule requests less output',
 NORMAL_PRIORITY:'An earlier active rule takes precedence',CONDITION_FALSE:'Additional condition not met',
 CONDITION_UNKNOWN:'Additional condition unknown',NORMAL_CONFLICT:'Multiple rules demand output',TARGET_REACHED:'Target range reached'
};
function deviceReason(key,labels=reasons){
 const entries=uiLanguage==='en'?deviceReasonsEn:labels;
 return Object.hasOwn(entries,key)?entries[key]:key||'';
}
function equipmentReason(d,device,note){
 const block=device.automation_status?.execution_block;
 if(device.reason==='OTA')return deviceReason('OTA');
 if(d.rest_mode.enabled)return deviceText('paused');
 if(block==='PUMP_COOLDOWN'&&device.automation_status.cooldown_remaining_s>0)
  return deviceText('cooldown',device.automation_status.cooldown_remaining_s);
 if(block&&block!=='NONE')return deviceReason(block,diagnosticLabels);
 if(Object.hasOwn(pumpBlockReasons,device.reason)||['STORAGE','OUTPUT_INIT','WAIT_TIME'].includes(device.reason))
  return deviceReason(device.reason);
 if(device.startup_remaining_ms>0)return deviceText('startup',Math.ceil(device.startup_remaining_ms/1000));
 if(device.remaining_ms>0)return deviceText('remaining',device.remaining_ms/1000);
 if(device.override_remaining_s)return overrideText(device.override_remaining_s);
 if(device.mode==='automatic')return controllerReason(device,setupProfile(device.profile),note);
 return device.reason==='OFF'?'':deviceReason(device.reason);
}
function deviceLevel(percent,variable){
 return !Number.isFinite(percent)?deviceText('unknown'):percent===0?deviceText('off'):
  variable?deviceText('drive',percent):deviceText('on');
}
function updateDeviceSummaries(d){
 for(const card of el('deviceLinks').querySelectorAll('button')){
  const port=card.dataset.connector,device=portDevice(port),fan=/^FAN[12]$/.test(port);
  const percent=fan?d['fan'+port.slice(-1)]?.current_pct:device.applied_percent;
  const live=deviceLevel(percent,fan||['0_10v','led_pwm_12v'].includes(d.device_catalog.find(p=>p.id===device.profile)?.connection));
  const reason=el(fan?'fanReason'+port.slice(-1):device.id+'_reason')?.textContent;
  let badge=card.querySelector('b'),note=card.querySelector('.device-note');
  if(!badge){badge=document.createElement('b');note=document.createElement('span');note.className='device-note';card.append(badge,note);}
  badge.textContent=live;note.textContent=reason||'';
 }
}
function updateControllerMap(){
 if(!state)return;
 const ids=outputIds(),available=new Set(availablePorts());
 const signature=JSON.stringify([uiLanguage,ids.map(id=>[id,available.has(id),portDevice(id)?.name,portDevice(id)?.output,portDevice(id)?.mode,portDevice(id)?.plan?.enabled]),state.devices.map(d=>[d.type,d.channel])]);
 const mapPorts=el('mapPorts'),deviceLinks=el('deviceLinks');
 if(mapPorts.dataset.signature===signature)return;
 const active=document.activeElement,focusedPort=active?.dataset?.connector;
 const focusedList=mapPorts.contains(active)?mapPorts:deviceLinks.contains(active)?deviceLinks:null;
 mapPorts.dataset.signature=signature;
 mapPorts.replaceChildren();deviceLinks.replaceChildren();
 for(const id of ids){
  const device=portDevice(id),occupied=!available.has(id);
  const description=device?deviceText('occupied')+' · '+device.name:deviceText(occupied?'occupied':'free');
  const node=document.querySelector('#controllerMap [data-connector="'+id+'"]');
  node?.classList.toggle('is-occupied',occupied);
  node?.setAttribute('aria-label',mapPortName(id)+' · '+description);
  addPortLink(mapPorts,id,mapPortName(id),description,occupied,()=>mapAction(id));
  if(device&&(!device.output||device.output===id)){
   const mode=deviceText(device.mode==='automatic'?'automatic':device.plan?.enabled?'scheduled':'manual');
   addPortLink(deviceLinks,id,device.name,mode,true,()=>mapAction(id));
  }
 }
 const sensorText=state.devices.length?state.devices.map(d=>d.type+' · '+(d.channel<0?uiText('bus'):deviceText('channel')+d.channel)).join(', '):deviceText('noSensors');
 document.querySelector('#controllerMap [data-connector="sensors"]').classList.toggle('is-occupied',state.devices.length>0);
 addPortLink(mapPorts,'sensors',deviceText('sensors'),sensorText,false,()=>mapAction('sensors'));
 if(!deviceLinks.childElementCount){const empty=document.createElement('p');empty.className='sub';empty.textContent=deviceText('none');deviceLinks.append(empty);}
 if(focusedList&&focusedPort&&document.activeElement===document.body){
  const replacement=focusedList.querySelector('[data-connector="'+CSS.escape(focusedPort)+'"]');
  const fallback=focusedList===deviceLinks?el('bulkEquipment'):mapPorts.querySelector('button');
  (replacement||fallback)?.focus({preventScroll:!!replacement});
 }
}
for(const node of document.querySelectorAll('#controllerMap [data-connector]')){
 const id=node.dataset.connector;
 if(/^(OUT|0_10V|FAN)/.test(id)){const option=document.createElement('option');option.value=id;option.textContent=node.getAttribute('aria-label');el('connectorSelect').append(option);}
 node.onclick=()=>mapAction(id);
 node.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();mapAction(id);}};
}

const protectionNames={current_monitoring:'edCurrent',overtemperature_monitoring:'edHeat',dry_run_detection:'edDry',flow_monitoring:'edFlow',water_level_detection:'edLevel',tacho_feedback:'edRpm'};
function protectionSummary(p){
 if(!p)return uiText('edProtect');
 const text=[uiText('edHas')];
 if(p.timed)text.push(uiFormat('edCutoff',{max:uiMeasure(p.max_runtime_ms/1000)}));
 if(p.startup_lock_ms)text.push(uiFormat('edBoot',{time:uiMeasure(p.startup_lock_ms/60000)}));
 const items=(p.missing_protections||['current_monitoring','overtemperature_monitoring'])
  .map(v=>Object.hasOwn(protectionNames,v)?uiText(protectionNames[v]):v).join(', ');
 return [...text,uiFormat('edAbsent',{items})].join(' ');
}
