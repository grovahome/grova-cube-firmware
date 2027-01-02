const deviceCaptions={
 region:['Gerätezustände','Device status'],viewAll:['Alle ansehen ›','View all ›'],
 repairInfo:['Das Laufzeitkonto der Pumpen ist nicht verfügbar. Für die Reparatur den Betrieb pausieren und die Uhrzeit prüfen.',
  'The pump runtime ledger is unavailable. Pause operation and check the clock before repairing it.'],
 repair:['Laufzeitkonto reparieren','Repair runtime ledger'],
 empty:['Keine Geräte eingerichtet. Wähle „Gerät hinzufügen“ oder einen freien Anschluss im Plan.',
  'No devices configured. Choose “Add device” or a free port on the diagram.'],
 none:['Noch keine Geräte eingerichtet.','No devices configured yet.'],
 manual:['Manuell','Manual'],automatic:['Sensorgesteuert','Sensor control'],scheduled:['Zeitgesteuert','Scheduled'],
 occupied:['Belegt','In use'],free:['Frei · Gerät hinzufügen','Free · Add device'],
 port:['Ausgang','Output'],pwmFan:['PWM-Lüfter ','PWM fan '],sensors:['I²C-Sensoren','I²C sensors'],
 channel:['Kanal ','Channel '],noSensors:['Keine Sensoren erkannt','No sensors detected'],
 editMode:['Betriebsart bearbeiten','Edit mode'],editPlan:['Zeitplan bearbeiten','Edit schedule'],
 editFan:['Betriebsart / Zeitplan bearbeiten','Edit mode or schedule'],
 outputCommand:['Ausgangsbefehl','Output command'],operate:['Bedienen','Controls'],
 power:['Leistung / %','Power / %'],brightness:['Helligkeit / %','Brightness / %'],
 ledBrightness:['Helligkeits-Sollwert (0–100 %, 0 = Aus)','Brightness setpoint (0–100%, 0 = off)'],
 duration:['Laufzeit / Sekunden','Runtime / seconds'],run:['Für diese Zeit starten','Run for this duration'],
 max:['maximal ','maximum '],apply:['Übernehmen','Apply'],stop:['Stopp','Stop'],start:['Einschalten','Switch on'],
 fan:['Lüfter','Fan'],circulation:['Umluft','Circulation'],intake:['Zuluft','Intake'],exhaust:['Abluft','Exhaust'],
 drive:['{n} % Ansteuerung','{n}% command'],
 paused:['Controller pausiert','Controller paused'],off:['Aus','Off'],on:['Ein','On'],unknown:['Unbekannt','Unknown'],
 disconnected:['Verbindung unterbrochen','Connection lost'],
 changed:['Gerätezuordnung nicht bestätigt. Status aktualisieren und Zuordnung prüfen.','Device assignment unconfirmed. Refresh the status and check the assignment.'],
 noSource:['Keine Quelle','No source'],noRules:['Noch keine Sensorregel eingerichtet. Gerät bleibt aus.','No sensor rule configured. The device stays off.'],
 target:['Ziel ','Target '],warning:['Grenzwertwarnung','Limit warning'],
 cooldown:['Mindestpause · noch {n} s','Cooldown · {n} s left'],
 startup:['Startsperre · noch {n} s','Startup lock · {n} s left'],remaining:['Noch {n} s','{n} s left'],
 override:['Manuell übersteuert · noch {n} min','Manual override · {n} min left'],
 daily:['Täglich','Daily'],every:['Alle ','Every '],from:[' ab ',' from '],durationFor:[' für ',' for '],
 clockWait:['Warte auf gültige Uhrzeit.','Waiting for a valid clock.'],pulse:['Impuls','Pulse'],
 afterTomorrow:['übermorgen','day after tomorrow'],
 next:['Nächster regulärer Termin: ','Next scheduled change: '],today:['heute','today'],tomorrow:['morgen','tomorrow'],
 scheduledOn:['Zeitplan · aktiv','Schedule active'],scheduledWait:['Zeitplan · warte auf Uhrzeit','Schedule waiting for the clock'],
 fanUsage:['PWM seit Neustart','PWM since restart'],active:['aktiv','active'],oneStart:['Start','start'],starts:['Starts','starts'],
 pwmUnknown:['PWM unbekannt','PWM unknown'],rpm:['U/min','rpm'],tach:['Drehzahlfehler – Anschluss prüfen','Fan speed fault. Check the connection.'],
 fanTest:['Ausgangstest aktiv','Output test active'],
 storage:['Tageslimit: Speicher nicht verfügbar','Daily limit unavailable. Check storage.'],
 clock:['Tageslimit: gültige Uhrzeit erforderlich','Daily limit requires a valid clock.'],
 budget:['Heute verfügbar (UTC): ','Available today (UTC): '],of:[' von ',' of '],
 noPulse:['Noch kein automatischer Lauf erfasst.','No automatic run recorded yet.'],
 lastPulse:['Letzter automatischer Impuls','Last automatic pulse'],
 unconfirmed:['Speicherfehler: Abschluss unklar','Storage fault. Completion unknown'],
 unclear:['Status unklar','Status unknown'],flow:['Wasserfluss wird nicht gemessen.','Water flow is not measured.'],
 RESERVED:['Start gespeichert, Ausführung noch nicht bestätigt','Start recorded, operation unconfirmed'],
 STARTED:['Ausgang angesteuert','Output commanded'],COMPLETED:['Ansteuerung regulär beendet','Output command completed'],
 INTERRUPTED:['Ansteuerung unterbrochen','Output command interrupted'],
 INTERRUPTED_UNKNOWN:['Neustart: Abschluss unklar; wird nicht wiederholt','After restart, completion unknown. Pulse will not repeat'],
 START_FAILED:['Start abgelehnt','Start rejected'],SKIPPED:['Nicht gestartet: Termin außerhalb der Nachholfrist','Skipped after the catch-up window'],
 LEGACY_UNKNOWN:['Alter Lauf: Ausführung nicht nachgewiesen','Legacy run without confirmation'],
 NOT_CONFIGURED:['Keine Sensorregel eingerichtet','No sensor rule configured'],
 SENSOR_MISSING:['Messwert fehlt / veraltet · Ersatzverhalten','Reading missing or stale · Fallback active'],
 NORMAL_CONFLICT:['Mehrere Regeln fordern gleichzeitig Leistung','Multiple rules request power at once'],
 TARGET_REACHED:['Zielbereich erreicht','Target reached'],TARGET_CONTROL:['Zielregelung','Target control'],
 BRANCH_THEN:['Bedingung erfüllt · Dann','Condition met · Then'],
 BRANCH_ELSE:['Bedingung nicht erfüllt · Sonst','Condition not met · Else'],
 CONDITION_FALSE:['Gespeicherte Bedingung nicht erfüllt','Stored condition is false'],
 CONDITION_UNKNOWN:['Gespeicherte Bedingung unbekannt','Stored condition is unknown'],
 BELOW_MINIMUM:['Warnung: unter Minimum','Warning below minimum'],ABOVE_MAXIMUM:['Warnung: über Maximum','Warning above maximum']
};
function deviceText(key,n){
 const text=localizedCaption(deviceCaptions,key,uiLanguage);
 return n===undefined?text:text.replace('{n}',deviceNumber(n));
}
function deviceNumber(n){return Number(n).toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:3});}
function deviceLabel(node,key){
 node.dataset.deviceCaption=key;
 node.textContent=deviceText(key);
 return node;
}
function deviceButton(parent,key,handler,energize=false){
 return deviceLabel(button(parent,'',handler,energize),key);
}
function deviceInput(parent,id,key,...args){
 const input=numberField(parent,id,'',...args);
 input.before(deviceLabel(document.createElement('span'),key));
 return input;
}
function disconnectedDevices(){
 refreshRuleBlocks();
 for(const content of document.querySelectorAll('[id^="diagnosisContent_"]')){
  content.latestReading=null;
  content.textContent=deviceText('disconnected');
 }
 for(const note of document.querySelectorAll('.device-status + .sub'))note.decision=null;
 for(const result of document.querySelectorAll('.rule-preview:not(:empty)'))uiNote(result,'simOffline');
 for(const badge of document.querySelectorAll('#deviceLinks b,.device-status'))badge.textContent=deviceText('unknown');
 for(const note of document.querySelectorAll('#deviceLinks .device-note,.device-status + .sub'))note.textContent=deviceText('disconnected');
 for(const info of document.querySelectorAll('#deviceState [id$="_budget"],#deviceState [id$="_next"],#deviceState [id$="_override"]'))
  info.textContent='';
 for(const usage of document.querySelectorAll('#fans [id^="fanUsage"]'))usage.hidden=true;
}
function fanRoleKey(e){
 return ['circulation','intake','exhaust'].includes(e.fan_role)?e.fan_role:'fan';
}
function deviceInfo(node,render){
 node.classList.add('device-info');
 node.renderCaption=render;
 node.textContent=render();
}
function renderDeviceLanguage(){
 for(const id of openDiagnoses){
  const content=el('diagnosisContent_'+id);
  if(content?.latestReading&&content.parentElement.open)drawDiagnostics(content,...content.latestReading);
 }
 refreshSensorOptions();
 for(const select of document.querySelectorAll('.rule-source-policy'))refreshSourcePolicy(select);
 el('deviceState').setAttribute('aria-label',deviceText('region'));
 el('deviceState').lang=el('deviceLinks').lang=uiLanguage;
 for(const node of document.querySelectorAll('[data-device-caption]'))
  node.textContent=deviceText(node.dataset.deviceCaption);
 for(const node of document.querySelectorAll('.device-info'))node.textContent=node.renderCaption();
 if(!state)return;
 updateControllerMap();
 if(!freshReadingStatus()){disconnectedDevices();return;}
 renderFanStates(state);
 renderEquipmentStates(state);
 updateDeviceSummaries(state);
}
function renderFanStates(d){
 for(let n=1;n<=2;n++){
  const config=d.fan_ports?.[n-1],f=d['fan'+n];
  if(!config?.enabled)continue;
  const role=el('fanCard'+n).querySelector('[data-device-caption="'+fanRoleKey(config)+'"]');
  if(role)role.hidden=role.textContent===config.name;
  const usage=f.commanded_usage_since_boot,usageText=el('fanUsage'+n);
  usageText.hidden=!Number.isSafeInteger(usage?.on_ms)||usage.on_ms<0||!Number.isSafeInteger(usage.starts)||usage.starts<0;
  if(!usageText.hidden){
   const seconds=Math.floor(usage.on_ms/1000);
   usageText.textContent=deviceText('fanUsage')+' · '+(seconds>=60?deviceNumber(Math.floor(seconds/60))+' min ':'')+
    seconds%60+' s '+deviceText('active')+' · '+deviceNumber(usage.starts)+' '+deviceText(usage.starts===1?'oneStart':'starts');
  }
  el('fan'+n).textContent=(Number.isFinite(f.current_pct)?deviceLevel(f.current_pct,true):deviceText('pwmUnknown'))+
   (Number.isFinite(f.rpm)?' · '+deviceNumber(f.rpm)+' '+deviceText('rpm'):'');
  const note=el('fanReason'+n);
  note.textContent=f.tacho_fault?deviceText('tach'):f.reason==='OUTPUT TEST'?deviceText('fanTest'):
   d.rest_mode.enabled?deviceReason('REST',diagnosticLabels):
   config.override_remaining_s?overrideText(config.override_remaining_s):
   config.mode==='automatic'?controllerReason(config,{connection:'pwm'},note):config.plan?.enabled?
   deviceText(d.time_synced?'scheduledOn':'scheduledWait'):deviceReason('MANUAL');
  if(config.mode!=='automatic'&&config.plan?.enabled)el('fan'+n+'_next').textContent=nextPlanAction(d,'FAN'+n,{connection:'pwm',timed:false});
 }
}
function renderEquipmentStates(d){
 for(const e of d.equipment){
  const p=d.device_catalog.find(p=>p.id===e.profile);
  const budget=el(e.id+'_budget');
  if(budget)budget.textContent=!e.runtime_budget_ready?deviceText('storage'):
   !Number.isFinite(e.runtime_budget_remaining_ms)?deviceText('clock'):
   deviceText('budget')+deviceNumber(e.runtime_budget_remaining_ms/1000)+' s'+deviceText('of')+deviceNumber(e.max_daily_runtime_ms/1000)+' s';
  const override=el(e.id+'_override');
  override.hidden=!e.override_remaining_s;
  override.textContent=e.override_remaining_s?overrideText(e.override_remaining_s):'';
  if(p.timed&&(e.plan?.enabled||e.mode==='automatic')){
   const r=e.last_run;
   let text=deviceText('noPulse');
   if(r&&r.state!=='NONE'){
    const year=Math.floor(r.scheduled_date_key/1000),day=r.scheduled_date_key%1000;
    const date=new Date(Date.UTC(year,0,day+1)).toLocaleDateString(eventLanguages[uiLanguage].locale,{timeZone:'UTC'});
    const status=r.durable===false?'unconfirmed':Object.hasOwn(deviceCaptions,r.state)?r.state:'unclear';
    text=deviceText('lastPulse')+' · '+date+' '+timeText(r.scheduled_minute)+' · '+deviceText(status)+'.';
   }
   el(e.id+'_history').textContent=text+' '+deviceText('flow');
  }
  if(e.plan?.enabled)el(e.id+'_next').textContent=nextPlanAction(d,e.output,p);
  if(p.connection==='led_pwm_12v'){
   const slider=el(e.id+'_percent');
   const target=d.rest_mode.enabled||!d.healthy||e.reason==='OUTPUT_INIT'?0:e.requested_percent;
   if(slider&&(slider.dataset.target!==String(target)||d.rest_mode.enabled||!d.healthy)){
    slider.value=String(target);
    slider.dataset.target=String(target);
    slider.oninput();
   }
  }
  el(e.id+'_live').textContent=deviceLevel(e.applied_percent,['0_10v','led_pwm_12v'].includes(p.connection));
  const note=el(e.id+'_reason');
  note.textContent=equipmentReason(d,e,note);
 }
}
// A missing input can have a winning_rule index too. Only report a rule
// contribution explicitly selected by the controller for this configuration.
function selectedContribution(e,status,preview=false){
 const i=status?.winning_rule,rule=e.automation?.rules?.[i],reading=status?.rules?.[i];
 if(!Number.isInteger(i)||!rule||reading?.selected!==true||(!preview&&status.execution_block!=='NONE')||
    status.reason==='SENSOR_MISSING'||reading.input_state!=='OK'||reading.valid===false||
    reading.signal!==rule.signal||reading.source!==rule.source||!reading.unit||
    !Number.isFinite(reading.value)||!isUint32(reading.requested_percent)||reading.requested_percent>100||
    status.demand_percent!==reading.requested_percent)return null;
 return reading;
}
function contributionText(e,status,p,reading){
 return uiFormat('ruleContribution',{n:status.winning_rule+1,signal:uiSignal(reading.signal),
  value:uiMeasure(reading.value,reading.unit),level:demandText(reading.requested_percent,e,p)});
}
function controllerReason(e,p,note){
 const a=e.automation_status;
 if(a?.execution_block&&a.execution_block!=='NONE')return deviceReason(a.execution_block,diagnosticLabels);
 const selected=isUint32(a?.evaluated_age_ms)&&selectedContribution(e,a);
 if(!selected){
  note.decision=null;
  if(a?.reason==='TARGET_CONTROL')return deviceText(a.reason)+' · '+uiText('ruleUnknown');
  return Object.hasOwn(deviceCaptions,a?.reason)?deviceText(a.reason):uiText('ruleUnknown');
 }
 const previous=note.decision;
 if(!previous||previous.core!==state.cube_id||previous.boot!==state.boot_session_id||previous.revision!==state.equipment_revision)
  note.decision={core:state.cube_id,boot:state.boot_session_id,revision:state.equipment_revision,index:a.winning_rule};
 else if(previous.index!==a.winning_rule){
  previous.from=previous.index;
  previous.index=a.winning_rule;
 }
 const from=note.decision.from;
 return contributionText(e,a,p,selected)+(from===undefined?'':' · '+uiFormat('rulePrevious',{n:from+1}));
}
function automationText(e){
 const a=e.automation_status||{},rule=e.automation?.rules?.[a.winning_rule],selected=a.rules?.[a.winning_rule];
 const name=rule?uiSignal(rule.signal)+' · '+(selected?.selection_reason&&!selected.selected_source
  ?deviceText('noSource'):displaySignalSource(selected?.selected_source||rule.source,rule.signal)):'';
 const label=Object.hasOwn(deviceCaptions,a.reason)?deviceText(a.reason):a.reason||'';
 return (a.cooldown_remaining_s&&a.demand_percent&&!e.remaining_ms?deviceText('cooldown',a.cooldown_remaining_s)+' · ':'')+
  label+(name?' · '+name:'')+(a.warning_mask&&!['BELOW_MINIMUM','ABOVE_MAXIMUM'].includes(a.reason)?' · '+deviceText('warning'):'');
}
function policySummary(automation){
 const policies={highest:'wHigh',lowest:'wLow',priority:'wPriority',exclusive:'wExclusive'};
 const policy=automation.demand_policy||'highest';
 return Object.hasOwn(policies,policy)?uiText(policies[policy]):uiText('condUnknown');
}
function ruleUnit(rule,reading){
 return (reading?.signal===rule.signal&&reading.source===rule.source&&reading.unit)||
  (rule.source&&profileRuleUnit(rule))||referenceUnit(rule.signal)||'';
}
// Describe stored parameters only. In particular, the target is not the
// switching threshold and a limit action does not represent applied power.
function ruleDescription(rule,device,profile,index){
 if(device.automation?.demand_policy==='branches'){
  const config=device.automation;
  const prefix=blockText(index?config.condition.op:'if');
  return {statement:prefix+' '+blockStatement(config,index),parameters:displaySignalSource(rule.source,rule.signal)};
 }
 const unit=ruleUnit(rule,device.automation_status?.rules?.[index]);
 const value=n=>n.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:15})+
  (unit?' '+uiUnit(unit):'');
 const policy=rule.source_policy;
 const source=policy?policy.sources.map(sensorName).join(' → ')+' · Quorum '+policy.quorum+
  (Number.isFinite(policy.max_spread)?' · '+uiText('ruleSpread')+' '+value(policy.max_spread):''):sensorName(rule.source);
 const label=uiSignal(rule.signal);
 const signal=uiLanguage==='en'&&/^[A-Z][a-z]/.test(label)?label[0].toLowerCase()+label.slice(1):label;
 const lines=[],parts=[source];
 const request=percent=>{
  const level=profile?.timed?uiText(percent?'rulePulse':'ruleNoPulse'):demandText(percent,device,profile);
  return uiFormat('ruleRequest',{level});
 };
 if(Number.isFinite(rule.target))parts.push(deviceText('target')+value(rule.target));
 for(const [bound,action,word] of [['minimum','below_percent','ruleBelow'],['maximum','above_percent','ruleAbove']]){
  if(!Number.isFinite(rule[bound]))continue;
  const outcome=Number.isFinite(rule[action])?request(rule[action]):uiText('ruleWarning');
  const key=rule.signal==='climate.humidity_pct'?word:word+'Value';
  lines.push(uiFormat(key,{value:value(rule[bound]),signal,outcome}));
 }
 if(rule.curve?.length){
  lines.push(uiFormat('ruleCurveDemand',{signal}));
  parts.push(uiText('rCurve')+' · '+rule.curve.map(p=>value(p.input)+' → '+uiMeasure(p.percent,'%')).join(', '));
  if(rule.curve_hysteresis)parts.push(uiText('rHys')+' · '+value(rule.curve_hysteresis));
  if(rule.curve_slew_pct_s)parts.push(uiMeasure(rule.curve_slew_pct_s,'%/s'));
 }else if(Number.isFinite(rule.target)){
  const variable=['pwm','0_10v'].includes(profile?.connection);
  if(['raise','lower'].includes(rule.direction)){
   const effect=variable?uiText('ruleVariable'):request(100);
   lines.push(uiFormat(rule.direction==='raise'?'ruleLowerTarget':'ruleHigherTarget',{signal,effect}));
  }
  if(Number.isFinite(rule.band)&&variable)
   parts.push(uiText('rBand')+' '+value(rule.band));
 }
 if(rule.hysteresis)parts.push(uiText('rHys')+' '+value(rule.hysteresis));
 if(rule.delay_s)parts.push(uiFormat('ruleDelay',{time:uiMeasure(rule.delay_s,'s')}));
 if(!lines.length)lines.push(signal);
 return {statement:lines.join('\n'),parameters:parts.join(' · ')};
}
function describeRule(...args){
 const {statement,parameters}=ruleDescription(...args);
 return statement+'\n'+parameters;
}
function automationNotes(e,profile){
 const config=e.automation,rows=[];
 if(config.demand_policy==='branches')return [blockSummary(e,profile),blockText('fallback')+' · '+demandText(config.fallback_percent,e,profile)];
 if(config.rules.length>1)rows.push(uiText('wDemand')+' · '+policySummary(config));
 if(config.condition)rows.push(uiText('condOne')+' · '+conditionSummary(config.condition,config.rules),uiText('condHint'));
 if(Number.isFinite(config.fallback_percent))rows.push(uiText('wMissing')+' · '+demandText(config.fallback_percent,e,profile));
 return rows;
}
function automationInfo(e){
 if(!e.automation?.rules?.length)return deviceText('noRules');
 const profile=e.profile?setupProfile(e.profile):{connection:'pwm'};
 const rows=e.automation.rules.map((rule,i)=>uiText('wRule')+' '+(i+1)+' · '+describeRule(rule,e,profile,i));
 return rows.concat(automationNotes(e,profile)).join('\n\n');
}
function savedRuleDetails(parent,device){
 const details=document.createElement('details'),label=document.createElement('summary'),text=document.createElement('div');
 details.className='saved-rules';
 editorCaption(label,'savedRules');
 text.className='rule-summary';
 const profile=device.profile?setupProfile(device.profile):{connection:'pwm'};
 const rules=device.automation?.rules||[];
 for(const [i,rule] of rules.entries()){
  const row=document.createElement('p'),number=document.createElement('strong'),statement=document.createElement('span'),parameters=document.createElement('small');
  const describe=()=>ruleDescription(rule,device,profile,i);
  deviceInfo(number,()=>uiText('wRule')+' '+(i+1));
  deviceInfo(statement,()=>describe().statement);
  deviceInfo(parameters,()=>describe().parameters);
  row.append(number,statement,parameters);text.append(row);
 }
 const notes=document.createElement('p');
 notes.className='sub';
 deviceInfo(notes,()=>rules.length?automationNotes(device,profile).join('\n'):deviceText('noRules'));
 text.append(notes);
 details.append(label,text);parent.append(details);
}
function planText(e,p){
 const level=s=>['0_10v','pwm'].includes(p.connection)||p.id==='light_switch'?' · '+deviceNumber(s.percent)+' %':'';
 const i=e.plan?.interval;
 if(i)return deviceText('every')+i.every_minutes+' min'+deviceText('from')+timeText(i.anchor_minute)+' · '+
  (p.timed?deviceNumber(i.runtime_ms/1000)+' s':i.duration_minutes+' min'+level(i));
 return deviceText('daily')+' · '+(e.plan?.slots||[]).map(s=>timeText(s.start_minute)+
  (p.timed?deviceText('durationFor')+deviceNumber(s.runtime_ms/1000)+' s':'–'+timeText(s.end_minute)+level(s))).join(' / ');
}
function percentSlider(parent,id,initial=0,key='power'){const input=deviceInput(parent,id,key,initial,0,100),value=document.createElement('output');input.type='range';input.step='1';value.textContent=initial+' %';input.oninput=()=>value.textContent=input.value+' %';input.parentElement.append(value);return input;}
function appendDeviceRow(parent,box,output){
 const details=document.createElement('details'),summary=document.createElement('summary');
 details.className='device-row';
 details.classList.toggle('automatic',!!box.querySelector('.rule-summary'));
 const title=box.querySelector('h3'),status=box.querySelector('.device-status');
 const note=status.nextElementSibling;
 summary.append(title,status,note);
 const link=document.createElement('a');
 link.href='#trendSeries';
 link.dataset.series=output+'|actuation.percent';
 link.hidden=!historyData?.series.some(s=>seriesKey(s)===link.dataset.series);
 link.onclick=event=>{event.preventDefault();openHistorySeries(link.dataset.series);};
 deviceInfo(link,()=>uiText('history')+' · '+mapPortName(output));
 details.append(summary,link,...box.childNodes);
 const controls=details.querySelector('details');
 if(controls?.firstElementChild?.dataset.deviceCaption==='operate'){
  controls.open=true;
  controls.classList.add('inline-controls');
 }
 // Device cards can be rebuilt after a role has already been received.
 for(const action of details.querySelectorAll('button[data-device-caption^="edit"],button[data-ui="simSaved"]')){
  const group=document.createElement('fieldset');
  group.dataset.admin='';
  group.disabled=!canConfigure;
  action.replaceWith(group);
  group.append(action);
 }
 box.append(details);
 parent.append(box);
 return details;
}
function assignmentContext(d){
 return {boot_session_id:d.boot_session_id,expected_revision:d.equipment_revision};
}
function sendAssigned(context,payload){
 if(!context.boot_session_id||!isUint32(context.expected_revision)||
    state?.boot_session_id!==context.boot_session_id||state.equipment_revision!==context.expected_revision){
  el('message').textContent=deviceText('changed');
  return;
 }
 return send({...payload,...context});
}
function renderFans(d){
 const context=assignmentContext(d);
 const signature=JSON.stringify([context,d.fan_ports?.map(({automation_status,override_remaining_s,...config})=>config)]);
 const fans=el('fans');
 if(fans.dataset.signature!==signature){
  const open=new Set([...fans.querySelectorAll('.device-row[open]')].map(row=>row.parentElement.id));
  fans.dataset.signature=signature;
  fans.replaceChildren();
  for(let n=1;n<=2;n++){
   const f=d.fan_ports?.[n-1];
   if(!f?.enabled)continue;
   const box=document.createElement('article');
   box.className='card';box.id='fanCard'+n;
   const title=document.createElement('h3');title.textContent=f.name;
   const role=document.createElement('p');role.className='sub';deviceLabel(role,fanRoleKey(f));
   const live=document.createElement('p'),note=document.createElement('p');
   live.id='fan'+n;live.className='device-status';note.id='fanReason'+n;note.className='sub';
   const usage=document.createElement('p');usage.id='fanUsage'+n;usage.className='sub';usage.hidden=true;
   box.append(role,title,live,note,usage);
   if(f.mode==='automatic'){
    savedRuleDetails(box,f);diagnosticShell(box,'FAN'+n);
    automationPreviewPanel(box,4+n,f,{connection:'pwm'});
   }else if(f.plan?.enabled){
    const summary=document.createElement('p');
    deviceInfo(summary,()=>planText(f,{connection:'pwm',timed:false}));
    const next=document.createElement('p');next.id='fan'+n+'_next';next.className='notice';
    box.append(summary,next);
   }else{
    const panel=operatingPanel(box),input=percentSlider(panel,'fanvalue'+n,d['fan'+n]?.target_pct||0);
    panel.open=true;
    const setFan=percent=>{
     const request={cmd:'set_fan_manual',fan:n,percent};
     return percent===0?send(request):sendAssigned(context,request);
    };
    deviceButton(panel,'apply',()=>setFan(Number(input.value)),true).dataset.fan=n;
    deviceButton(panel,'stop',()=>setFan(0));
   }
   deviceButton(box,'editFan',()=>startWizard('FAN'+n));
   appendDeviceRow(fans,box,'FAN'+n).open=open.has(box.id);
  }
 }
 renderFanStates(d);
 for(const [i,f] of (d.fan_ports||[]).entries()){
  if(f.enabled&&f.mode==='automatic')renderDiagnostics(f,'FAN'+(i+1),{connection:'pwm'},d['fan'+(i+1)].current_pct);
 }
}
function renderEquipment(d){if(equipmentRevision<0||(!equipmentDirty&&equipmentConflict(d)))buildEquipmentEditor(d);
 const context=assignmentContext(d);
 const setAssigned=payload=>sendAssigned(context,payload);
 const signature=JSON.stringify([context,d.equipment.map(e=>[e.id,e.name,e.profile,e.output,e.max_runtime_ms,e.max_daily_runtime_ms,e.plan,e.mode,e.automation,e.fan_role])]);if(el('equipment').dataset.signature!==signature){el('equipment').replaceChildren();el('equipment').dataset.signature=signature;
 for(const e of d.equipment){const p=d.device_catalog.find(p=>p.id===e.profile),box=document.createElement('article'),label=document.createElement('h3'),live=document.createElement('p'),reason=document.createElement('p');box.className='card';label.textContent=e.name;live.id=e.id+'_live';live.className='device-status';reason.id=e.id+'_reason';reason.className='sub';const commandLabel=document.createElement('span');commandLabel.className='sub';deviceLabel(commandLabel,'outputCommand');box.append(label,commandLabel,live,reason);if(e.max_daily_runtime_ms){const budget=document.createElement('p');budget.className='sub';budget.id=e.id+'_budget';box.append(budget);}const override=document.createElement('p');override.id=e.id+'_override';override.className='sub';override.hidden=true;box.append(override);if(e.fan_role){const role=document.createElement('p');role.className='sub';deviceLabel(role,fanRoleKey(e));box.append(role);}if(p.timed&&(e.plan?.enabled||e.mode==='automatic')){const history=document.createElement('p');history.id=e.id+'_history';history.className='notice';box.append(history);}const panel=operatingPanel(box),actions=document.createElement('div');if(p.id.startsWith('fan_'))panel.open=true;actions.className='actions';let start;
 if(e.mode==='automatic'){panel.remove();savedRuleDetails(box,e);diagnosticShell(box,e.id);automationPreviewPanel(box,Number(e.id.slice(3))-1,e,p);deviceButton(actions,'editMode',()=>{startWizard(e.output);});box.append(actions);appendDeviceRow(el('equipment'),box,e.output);continue;}
 if(e.plan?.enabled){const summary=document.createElement('p');summary.className='sub';deviceInfo(summary,()=>planText(e,p));box.append(summary);const next=document.createElement('p');next.id=e.id+'_next';next.className='notice';box.append(next);deviceButton(actions,'editPlan',()=>{startWizard(e.output);});panel.remove();box.append(actions);appendDeviceRow(el('equipment'),box,e.output);continue;}
 if(p.timed){const input=deviceInput(panel,e.id+'_duration','duration',Math.min(1000,e.max_runtime_ms)/1000,.001,e.max_runtime_ms/1000,.001);start=deviceButton(actions,'run',()=>setAssigned({cmd:'run_device',id:e.id,runtime_ms:Math.round(Number(input.value)*1000),event_id:eventId()}),true);}
 else if(p.connection==='led_pwm_12v'){
  panel.open=true;
  const input=percentSlider(panel,e.id+'_percent',e.requested_percent||0,'ledBrightness');
  start=deviceButton(actions,'apply',()=>setAssigned({cmd:'set_device',id:e.id,percent:Number(input.value)}),true);
 }
 else if(p.connection==='0_10v'){const input=p.id==='fan_0_10v'?percentSlider(panel,e.id+'_percent',e.requested_percent||0):deviceInput(panel,e.id+'_percent',p.id==='light_0_10v'?'brightness':'power',0,0,100);start=deviceButton(actions,'apply',()=>setAssigned({cmd:'set_device',id:e.id,percent:Number(input.value)}),true);}
 else start=deviceButton(actions,'start',()=>setAssigned({cmd:'set_device',id:e.id,state:true}),true);
 start.dataset.device=e.id;deviceButton(actions,'stop',()=>send({cmd:'stop_device',id:e.id}));panel.append(actions);const info=document.createElement('p');info.className='sub';deviceInfo(info,()=>e.output+(p.timed?' · '+deviceText('max')+deviceNumber(e.max_runtime_ms/1000)+' s':''));panel.append(info);appendDeviceRow(el('equipment'),box,e.output);}}
 renderEquipmentStates(d);
 for(const e of d.equipment)if(e.mode==='automatic')renderDiagnostics(e,e.id,d.device_catalog.find(p=>p.id===e.profile),e.applied_percent);
}
function renderConnectionSettings(d){
 el('wifiStatus').textContent=d.wifi_direct?uiText('directMode')+' · '+d.ip:
  d.wifi_connected?uiText('linked')+' · '+d.ip:uiText('unlinked');
 el('displayStatus').textContent=uiText(d.oled_present?'oledConnected':'oledUnavailable')+' · '+(d.display.controller||'SSD1317');
 el('clock').replaceChildren();
 row(el('clock'),uiText('timeLabel'),d.time_synced?
  new Date(d.epoch_s*1000).toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:d.schedule_timezone||'Europe/Berlin'}):uiText('unsynced'));
 row(el('clock'),uiText('rtcLabel'),uiText(!d.rtc.enabled?'disabledClock':d.rtc.present?(d.rtc.valid?'clockReady':'checkClock'):'noClock'));
 const boot=d.rtc.boot_sample;
 if(boot===null){
  row(el('clock'),uiText('rtcAtBoot'),uiText('rtcNotUsed'));
 }else if(Number.isInteger(boot?.epoch_s)&&boot.epoch_s>=1704067200&&boot.epoch_s<=4102444799){
  row(el('clock'),uiText('rtcAtBoot'),new Date(boot.epoch_s*1000).toISOString().slice(0,19).replace('T',' ')+' UTC');
 }
 el('rtcToggle').textContent=uiText(d.rtc.enabled?'rtcOff':'rtcOn');
 if(d.time_source==='manual')row(el('clock'),systemText('timeSource',uiLanguage),uiText('manualTime'));
}
function renderSettingsLanguage(){
 gatePhaseClock();
 el('mqttHost').placeholder=uiText('brokerAddress');
 if(el('mqttInputs').open)renderMqttInputs();
 for(const id of ['wifiStatus','clock','rtcToggle','displayStatus'])el(id).lang=uiLanguage;
 if(state)renderConnectionSettings(state);
 else el('rtcToggle').textContent=uiText('rtcToggle');
 for(const note of document.querySelectorAll('[data-ui-note]'))note.translateNote();
 const layoutStatus=el('resetLayoutStatus');
 if(layoutStatus.dataset.layoutNote)layoutNote(layoutStatus.dataset.layoutNote,layoutStatus);
 if(backupDraft)renderBackupItems();
 for(const [id,key] of [['applicationProfileStatus','noProfile'],['backupPreview','noBackup'],['virtualBackupStatus','noBackup']]){
  const node=el(id);
  if(uiCaptions[key].includes(node.textContent))node.textContent=uiText(key);
 }
}
