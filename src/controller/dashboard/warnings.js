const warningCaptions={
 title:['Warnungen','Warnings'],status:['Aktueller Boardstand','Latest board status'],
 unknown:['Warnstatus unbekannt','Warning status unknown'],
 caution:['Achtung: ','Caution: '],one:[' aktive Warnung',' active warning'],many:[' aktive Warnungen',' active warnings'],
 protection:['Schutzmeldungen','Protection messages'],
 profiles:['Meine Sensoren prüfen','Check my sensors'],
 system:['Zur Systemdiagnose','Open system diagnostics'],rule:['Zur Regeldiagnose','Open rule diagnostics'],
 check:['Board prüfen','Check board'],settings:['Einstellungen oder Speicher prüfen','Check settings or storage'],
 OUTPUT_INIT:['Ausgangstreiber nicht bereit','Output driver unavailable'],FAN_FAULT:['Drehzahlfehler','Fan speed fault'],
 RESUME_FAILED:['Automatischer Wiederanlauf fehlgeschlagen','Automatic resume failed'],
 PAUSE_SAVE_FAILED:['Pause konnte nicht vollständig gespeichert werden','Pause was not fully saved'],
 OTA_BOOT:['Firmware-Start konnte nicht bestätigt werden','Firmware startup could not be confirmed'],
 storage:['Speicher nicht verfügbar. Pause beibehalten und Speicher prüfen lassen.',
          'Storage unavailable. Keep the controller paused and have storage checked.'],
 mapping:['Zuordnung ungültig. In Pause die Gerätesicherung prüfen und wiederherstellen.',
          'Invalid assignment. Check and restore the equipment backup while paused.'],
 manual:['manuelle Pumpenstarts','manual pump starts'],scheduled:['geplante Pumpenläufe','scheduled pump runs'],
 journal:['Pause beibehalten. Laufjournale für ','Keep the controller paused. Check the journals for '],
 journalNote:[' prüfen lassen. Eine Gerätesicherung ersetzt sie nicht.','. An equipment backup cannot restore these records.'],
 and:[' und ',' and '],
 budget:['Pumpenbudget prüfen. Die Reparatur kann Schaltausgänge für den gesamten UTC-Tag reservieren.',
         'Check the pump budget. Repair may reserve the switched outputs for the entire UTC day.'],
 virtualWrite:['Virtuelle Sensoren erneut speichern, bevor der Betrieb freigegeben wird.',
               'Save virtual sensors again before resuming operation.'],
 virtualMissing:['Konfiguration virtueller Sensoren nicht verfügbar.','Virtual sensor configuration unavailable.'],
 optional:['Optionale Einstellungen verwenden Standardwerte','Optional settings use defaults'],
 references:['Regelquellen prüfen','Check rule sources'],virtual:[' fehlende virtuelle',' missing virtual'],
 physical:[' nicht unterstützte physische',' unsupported physical'],
 missing:['Messwert fehlt','Reading missing'],fallback:['Ersatzverhalten','Fallback'],
 pulse:['Begrenzter Impuls','Timed pulse'],noPulse:['Kein Impuls','No pulse'],
 below:['unter Minimum','below minimum'],above:['über Maximum','above maximum'],
 latched:['Grenzwertwarnung bleibt durch Hysterese aktiv','Hysteresis keeps the limit warning active'],
 unknownLimit:['Grenzwertstatus unbekannt','Unknown limit status'],
 only:['Nur Warnung.','Warning only.'],action:['Grenzwertaktion','Limit action'],
 precedence:['Ersatzverhalten wegen eines fehlenden Messwerts hat Vorrang.','Fallback for a missing reading takes priority.'],
 pending:['Grenzwertaktion noch nicht aktiv','Limit action pending'],delay:['Verzögerung','Delay'],
 priority:['Höhere Priorität oder Ersatzverhalten hat Vorrang.','A higher priority action or fallback takes precedence.']
};
const warningBlocksEn={
 MANUAL_OVERRIDE:'Local manual override takes priority',REST:'Operation paused',SETUP:'Wi-Fi setup active',
 OTA:'Firmware update active',STORAGE:'Check storage',OUTPUT_INIT:'Output driver unavailable',
 WAIT_TIME:'Clock unavailable',STARTUP_LOCK:'Startup lock active',DISABLED:'Port disabled',
 TACHO_FAULT:'Fan speed fault',WAIT_EVALUATION:'Awaiting evaluation',NORMAL_CONFLICT:'Conflicting rule demands',
 PUMP_CLOCK_REVERSED:'Clock precedes the last pump record',PUMP_INPUT_CHANGED:'Reading stale or changed at startup. Pulse skipped',
 PUMP_TIME_CHANGED:'Clock or budget day changed at startup. Pulse skipped',PUMP_COOLDOWN:'Pump cooldown active',
 PUMP_MINUTE_USED:'This or a later local minute was already used',PUMP_DAILY_LIMIT:'Daily budget insufficient for this pulse',
 PUMP_BUDGET_STORAGE:'Daily budget storage unavailable',PUMP_BUDGET_CLOCK:'Daily budget requires a valid UTC clock'
};
function warningText(key,lang=eventLanguage){
 if(!Object.hasOwn(warningCaptions,key))return eventLanguages[lang].unknown+' ('+key+')';
 return warningCaptions[key][lang==='en'?1:0];
}
function equipmentStorageHints(d,lang='de'){
 const checks=d.equipment_storage_checks,t=key=>warningText(key,lang);
 if(!checks)return [];
 if(checks.storage===false)return [t('storage')];
 const hints=[];
 if(checks.configuration===false)hints.push(t('mapping'));
 const journals=[];
 if(checks.manual_events===false)journals.push(t('manual'));
 if(checks.scheduled_runs===false)journals.push(t('scheduled'));
 if(journals.length)hints.push(t('journal')+journals.join(t('and'))+t('journalNote'));
 if(checks.pump_budget===false)hints.push(t('budget'));
 return hints;
}
function failedSettingsLabels(d,lang='de'){
 const labels=lang==='en'?{application:'Application',equipment:'Equipment',pause:'Pause',clock:'Clock',fan:'Fan',wifi:'Wi-Fi',sensor_profiles:'I²C sensor profiles'}:settingsCheckLabels;
 return Object.entries(labels).filter(([key])=>d.settings_checks?.[key]===false).map(([,label])=>label);
}
function failedOptionalSettingsLabels(d,lang='de'){
 const labels=lang==='en'?{climate_inputs:'Climate sources',targets:'Displayed targets'}:optionalSettingsCheckLabels;
 return Object.entries(labels).filter(([key])=>d.optional_settings_checks?.[key]===false).map(([,label])=>label);
}
function warningEntries(d){
 const entries=[],language=eventLanguages[eventLanguage],t=warningText;
 const blocks=eventLanguage==='en'?warningBlocksEn:diagnosticLabels;
 const measured=(value,unit)=>Number.isFinite(value)?eventMeasure(value,unit,language):t('missing');
 const devices=[...d.equipment.map(e=>({e,id:e.id,p:d.device_catalog.find(p=>p.id===e.profile)})),
  ...(d.fan_ports||[]).map((e,i)=>({e,id:'FAN'+(i+1),p:{connection:'pwm'}})).filter(x=>x.e.enabled)];
 for(const {e,id,p} of devices){
  if(e.mode!=='automatic')continue;
  const status=e.automation_status||{},code=status.execution_block;
  const blocked=code&&code!=='NONE'?(Object.hasOwn(blocks,code)?blocks[code]:code):'';
  const demand=value=>p?.timed?t(value?'pulse':'noPulse'):['pwm','0_10v'].includes(p?.connection)
   ?measured(value,'%'):value?language.on:language.off;
  for(const [n,r] of (status.rules||[]).entries()){
   const rule=e.automation?.rules?.[n]||{};
   const signal=Object.hasOwn(language.signals,r.signal)?language.signals[r.signal]:r.signal;
   const label=signal+' · '+(r.selected_source||r.source);
   if(r.input_state!=='OK'){
    const reason=Object.hasOwn(language.quality,r.input_state)?language.quality[r.input_state]:t('missing');
    entries.push({id,name:e.name,source:r.selected_source||(!r.selection_reason&&r.source),text:label+': '+reason+'. '+t('fallback')+': '+demand(e.automation?.fallback_percent??0)+
     (blocked?' · '+blocked:'')+'.'});
    continue;
   }
   const observed=r.observed_limit&&r.observed_limit!=='NONE'?r.observed_limit:null;
   const active=r.active_limit&&r.active_limit!=='NONE'?r.active_limit:null,limit=observed||active;
   if(!limit)continue;
   if(!['BELOW_MINIMUM','ABOVE_MAXIMUM'].includes(limit)){
    entries.push({id,name:e.name,text:label+' · '+t('unknownLimit')+' ('+limit+')'});
    continue;
   }
   const low=limit==='BELOW_MINIMUM',action=low?rule.below_percent:rule.above_percent;
   const state=t(observed?(low?'below':'above'):'latched');
   let text=label+': '+measured(r.value,r.unit)+' · '+state+' ('+measured(low?rule.minimum:rule.maximum,r.unit)+'). '+
    (action===undefined?t('only'):t('action')+': '+demand(action)+'.');
   if(blocked)text+=' '+blocked+'.';
   else if(status.reason==='SENSOR_MISSING')text+=' '+t('precedence');
   else if(!active)text+=' '+t('pending')+(r.pending_ms?' · '+t('delay')+' '+Math.ceil(r.pending_ms/1000)+' s':'')+'.';
   else if(action!==undefined&&!r.selected)text+=' '+t('priority');
   entries.push({id,name:e.name,text});
  }
 }
 const references=[];
 if(d.missing_virtual_rule_references>0)references.push(d.missing_virtual_rule_references+t('virtual'));
 if(d.unsupported_physical_rule_references>0)references.push(d.unsupported_physical_rule_references+t('physical'));
 if(references.length)entries.push({text:t('references')+' · '+references.join(', ')});
 const optionalFailures=failedOptionalSettingsLabels(d,eventLanguage);
 if(optionalFailures.length)entries.push({text:t('optional')+' · '+optionalFailures.join(', ')});
 return entries;
}
// Keep board faults and interlocks visible even when no rule is warning.
function protectionMessages(d){
 const t=warningText,messages=equipmentStorageHints(d,eventLanguage);
 if(d.virtual_sensors?.settings_ok===false)messages.push(t(d.virtual_sensors.write_unverified?'virtualWrite':'virtualMissing'));
 const faults=new Set([...(d.active_faults||[]),d.warning]);
 if(d.pause_save_failed)faults.add('PAUSE_SAVE_FAILED');
 if(d.outputs_ready===false)faults.add('OUTPUT_INIT');
 for(const code of faults){
  if(!code||code==='OK')continue;
  if(code==='SETTINGS'){
   const failed=failedSettingsLabels(d,eventLanguage);
   messages.push(t('check')+' · '+t('settings')+(failed.length?' · '+failed.join(', '):''));
  }else if(code==='PAUSE_SAVE_FAILED'){
   const reason=pauseSaveReasonLabel(d);
   messages.push(t('check')+' · '+t(code)+(reason?' · '+reason:''));
  }else{
   const known=['OUTPUT_INIT','FAN_FAULT','RESUME_FAILED','OTA_BOOT'];
   messages.push(t('check')+' · '+(known.includes(code)?t(code):code));
  }
 }
 const blocker=scheduleResumeBlockerLabel(d,eventLanguage);
 if(blocker)messages.push(blocker);
 const blocks=eventLanguage==='en'?warningBlocksEn:diagnosticLabels;
 for(const device of [...d.equipment,...(d.fan_ports||[])]){
  if(device.enabled===false)continue;
  const block=device.mode==='automatic'?device.automation_status?.execution_block:null;
  const reason=device.reason;
  const interlock=Object.hasOwn(pumpBlockReasons,reason)||['STORAGE','OUTPUT_INIT','WAIT_TIME','OTA'].includes(reason);
  const code=block&&block!=='NONE'?block:interlock?reason:null;
  // Pause is already displayed in the header. Manual and idle states are not faults.
  if(!code||['DISABLED','WAIT_EVALUATION','MANUAL_OVERRIDE'].includes(code)||
     (code==='REST'&&d.rest_mode.enabled))continue;
  messages.push(device.name+' · '+(Object.hasOwn(blocks,code)?blocks[code]:code));
 }
 return messages;
}
function openWarningSystem(){
 showView('settings');
 const system=el('system');
 for(let parent=system.parentElement;parent;parent=parent.parentElement){
  if(parent.tagName==='DETAILS')parent.open=true;
 }
 renderSystemDiagnostics();system.focus();
}
function openWarningRule(id){
 showView('overview');
 const target=el('diagnosis_'+id);
 if(!target)return;
 const device=target.closest('.device-row');
 if(device)device.open=true;
 target.open=true;
 target.querySelector('summary')?.focus({preventScroll:true});
 target.scrollIntoView({behavior:'smooth'});
}
function warningParagraphs(parent,lines){
 const content=JSON.stringify(lines);
 if(parent.dataset.content===content)return;
 parent.dataset.content=content;
 parent.replaceChildren(...lines.map(line=>{
  const p=document.createElement('p');p.textContent=line;return p;
 }));
}
function renderWarningGroups(entries){
 const list=el('warningList'),groups=new Map();
 for(const {id,name,text,source} of entries){
  if(!groups.has(id))groups.set(id,{name,lines:[],sources:new Set()});
  if(hasSensorCard(source))groups.get(id).sources.add(source);
  groups.get(id).lines.push(text);
 }
 // Update the readings separately so a focused diagnosis button stays in place.
 const boxes=new Map([...list.children].map(box=>[box.dataset.device,box]));
 for(const [id,{name,lines,sources}] of groups){
  let box=boxes.get(id);
  if(!box){
   box=document.createElement('div');
   if(id){box.dataset.device=id;box.append(document.createElement('h3'));}
   box.append(document.createElement('div'));
   button(box,'',id?()=>openWarningRule(id):openWarningSystem);
   list.append(box);
  }
  if(id)box.querySelector('h3').textContent=name;
  warningParagraphs(box.querySelector('div'),lines);
  box.querySelector('button').textContent=warningText(id?'rule':'system');
  const links=new Map([...box.querySelectorAll('button[data-source]')].map(link=>[link.dataset.source,link]));
  for(const source of sources){
   const link=links.get(source)||button(box,'',()=>openSensor(source));
   link.dataset.source=source;
   link.textContent=uiText('seeSensor')+' · '+sensorName(source);
   links.delete(source);
  }
  for(const link of links.values()){
   if(link===document.activeElement)box.querySelector('button').focus({preventScroll:true});
   link.remove();
  }
  boxes.delete(id);
 }
 for(const box of boxes.values()){
  if(box.contains(document.activeElement))el('warningDetails').querySelector('summary').focus({preventScroll:true});
  box.remove();
 }
}
let warningReceivedAt,warningEpoch=0;
function invalidateWarnings(){
 ++warningEpoch;
 warningReceivedAt=undefined;
 renderWarnings();
}
window.addEventListener('offline',invalidateWarnings);
window.addEventListener('online',invalidateWarnings);
function renderWarnings(d,received=false){
 if(received)warningReceivedAt=new Date();
 const panel=el('warningPanel'),details=el('warningDetails'),protection=el('warningProtection'),t=warningText;
 panel.lang=eventLanguage;
 panel.setAttribute('aria-label',t('title'));
 const fresh=!!(connected&&warningReceivedAt&&d);
 el('warningUnknown').hidden=fresh;
 el('warningUnknown').textContent=t('unknown');
 if(!fresh){
  panel.hidden=false;
  details.hidden=protection.hidden=true;
  el('warningCount').textContent='';
  return;
 }
 const entries=warningEntries(d),count=entries.length,messages=protectionMessages(d);
 panel.hidden=!count&&!messages.length;
 protection.hidden=!messages.length;
 protection.querySelector('h2').textContent=t('protection');
 warningParagraphs(protection.querySelector('div'),messages);
 el('warningSystem').textContent=t('system');
 el('warningProfiles').hidden=d.settings_checks?.sensor_profiles!==false;
 el('warningProfiles').textContent=t('profiles');
 details.hidden=!count;
 if(!count)details.open=false;
 const label=count?t('caution')+count+t(count===1?'one':'many'):'';
 if(el('warningCount').textContent!==label)el('warningCount').textContent=label;
 el('warningStatus').textContent=t('status')+' · '+warningReceivedAt.toLocaleTimeString(eventLanguages[eventLanguage].locale);
 renderWarningGroups(entries);
}
