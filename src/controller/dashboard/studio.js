// Goal setup only prepares a local watch list and an unsaved equipment draft.
// The normal equipment editor owns saving, pausing and later activation.
const studioText=(de,en)=>uiLanguage==='en'?en:de;
function studioItem(parent,tag,text='',style=''){
 const node=document.createElement(tag);
 node.textContent=text;node.className=style;parent.append(node);return node;
}
function studioButton(parent,id,text,action,style=''){
 const b=studioItem(parent,'button',text,style);
 b.type='button';b.id=id;b.onclick=action;return b;
}
function studioSelect(parent,id,label,options,selected){
 const field=studioItem(parent,'label',label);
 const input=studioItem(field,'select');input.id=id;
 for(const [key,text] of options)input.add(new Option(text,key));
 if(options.some(([key])=>key===selected))input.value=selected;
 return input;
}
function studioPanel(id,title){
 const dialog=studioItem(document.body,'dialog','','studio');dialog.id=id;
 dialog.setAttribute('aria-labelledby',id+'Title');
 const top=studioItem(dialog,'div','','studio-head');
 studioItem(top,'h2',title).id=id+'Title';
 studioButton(top,id+'Close',studioText('Schließen','Close'),()=>dialog.close());
 dialog.addEventListener('close',()=>dialog.remove(),{once:true});
 return dialog;
}
const goalSignals={temp:'climate.temperature_c',humidity:'climate.humidity_pct',tank:'distance.mm'};
const goalDefaults={temp:[22,26],humidity:[45,65]};
function goalLabel(id){
 return id==='tank'?studioText('Wassertank','Water tank'):uiSignal(goalSignals[id]);
}
function goalUnit(id){return id==='temp'?'°C':'%';}
function parseStudioGoal(text){
 // Keep units attached to their numbers. Never derive output ports from text.
 const result={},s=text.toLowerCase().replace(/(\d),(\d)/g,'$1.$2')
  .replace(/(\d\s*(?:°\s*c|grad|degrees?|%|prozent|percent|c\b)?\s*)-(?=\s*-?\d)/g,'$1–');
 if(/°\s*f|fahrenheit|\d\s*f\b/.test(s))return {};
 const tank=/tank|füllstand|wasserstand|reservoir|water level|pumpe|pump/;
 const humidity=/feucht|humid/;
 const actuator=/lüft|fan|abluft|leistung|power|licht|light|pwm|dimmer/;
 const climate=/klima|climate/.test(s);
 const quantity=/(-?\d+(?:\.\d+)?)\s*(°\s*c|grad|degrees?|%|prozent|percent|c\b)?/g;
 let previous=null,end=0;
 for(const m of s.matchAll(quantity)){
  const context=s.slice(end,m.index).trim(),n=Number(m[1]);
  end=m.index+m[0].length;
  const unit=m[2],id=unit?/^(%|prozent|percent)/.test(unit)?'humidity':'temp':null;
  const pair=previous&&/^(bis|to|und|and|[-–—])$/.test(context)&&
   (!previous.id||!id||id===previous.id)&&
   (!previous.id||!/^(und|and)$/.test(context)||/zwischen|between/.test(previous.context));
  const split=/\b(?:und|and)\b|[,;]|\d/;
  const label=pair?previous.context:context.split(split).at(-1).trim();
  const after=s.slice(end).split(split)[0];
  const kind=id||(pair&&previous.id)||(humidity.test(label)?'humidity':/temperatur/.test(label)?'temp':null);
  const output=kind==='humidity'&&!humidity.test(label+after)&&
   (actuator.test(label+after)||(!humidity.test(s)&&actuator.test(s)&&!tank.test(label+after)));
  if(kind&&!output){
   const delta=kind==='temp'?2:10;
   if(kind==='humidity'&&!humidity.test(label)&&!humidity.test(after)&&
     (tank.test(label)||tank.test(after)||(!humidity.test(s)&&tank.test(s))))result.tank=[n];
   else result[kind]=pair?[previous.n,n]:/(unter|max\.?|bis|below|under|höchstens|<)$/.test(label)?
    [n-2*delta,n]:/(über|mindestens|above|>)$/.test(label)?[n,n+2*delta]:[n-delta,n+delta];
  }
  previous=pair?null:{id,n,context:label};
 }
 if(climate||/temperatur|lüft|ventilat|fan/.test(s))result.temp??=goalDefaults.temp;
 if(climate||humidity.test(s))result.humidity??=goalDefaults.humidity;
 if(tank.test(s))result.tank??=[];
 return result;
}
function goalStorageKey(){return 'grova.goal-watch.v1:'+state.cube_id;}
function readGoalWatch(){
 try{
  const list=JSON.parse(localStorage.getItem(goalStorageKey()));
  if(Array.isArray(list)&&list.length<=3&&list.every(row=>row&&Object.hasOwn(goalSignals,row.id)&&
   typeof row.source==='string'&&row.source.length<=128&&(row.id==='tank'||
   Number.isFinite(row.min)&&Number.isFinite(row.max)&&row.max>row.min)))return list;
 }catch{}
 return [];
}
function goalWatchStatus(row){
 const {id,source,min,max}=row,t=studioText;
 const sample=assistantReading(source,goalSignals[id]);
 let issue=true,message=t('Messwert fehlt','No recent reading');
 if(sample&&id==='tank'){
  const config=currentDistanceSettings(source);
  const reading=tankReading(config,sample.value);
  if(config?.empty==null)message=t('Tank einmessen','Calibrate tank');
  else if(!reading)message=t('Außerhalb des Messbereichs','Outside calibration range');
  else{
   issue=reading.percent<=config.lowPercent;
   message=Math.round(reading.percent)+' %'+(issue?t(' · nachfüllen',' · refill'):
    config.lowPercent==null?t(' · Warngrenze fehlt',' · set a low level'):'');
   issue||=config.lowPercent==null;
  }
 }else if(sample){
  issue=sample.value<min||sample.value>max;
  message=uiMeasure(sample.value,goalUnit(id))+' · '+min+'–'+max+' '+goalUnit(id);
  if(issue)message+=sample.value<min?t(' · zu niedrig',' · too low'):t(' · zu hoch',' · too high');
 }
 return {issue,text:goalLabel(id)+' · '+message};
}
function refreshStudio(){
 const area=el('goalWatch'),t=studioText;
 const rows=state?.cube_id&&!coreChanged?readGoalWatch():[];
 area.hidden=!rows.length;
 if(!rows.length)return;
 const items=rows.map(goalWatchStatus);
 const content=items.map(x=>x.text).join('  /  ');
 if(el('goalStatus').textContent!==content)el('goalStatus').textContent=content;
 area.classList.toggle('notice',items.some(x=>x.issue));
 const tank=rows.find(x=>x.id==='tank');
 el('goalCalibrate').hidden=!tank;
 el('goalCalibrate').disabled=!tank||!assistantReading(tank.source,goalSignals.tank);
 el('goalCalibrate').onclick=()=>openDistanceMonitor(tank.source);
 el('goalClear').onclick=()=>{
  if(!confirm(t('Lokale Zielhinweise entfernen? Karten, Kalibrierung und Geräte bleiben erhalten.',
    'Remove local alerts? Cards, calibration and equipment will be kept.')))return;
  try{localStorage.removeItem(goalStorageKey());refreshStudio();}catch{alert(uiText('noStorage'));}
 };
}
function renderStudioLanguage(){
 const t=studioText;
 for(const b of document.querySelectorAll('[data-goal]'))b.textContent=t('Nach Ziel einrichten','Set up by goal');
 for(const b of document.querySelectorAll('[data-twin]'))b.textContent=t('24 h simulieren','Simulate 24 h');
 el('goalCalibrate').textContent=t('Tank einmessen','Calibrate tank');
 el('goalClear').textContent=t('Hinweise entfernen','Remove alerts');
 refreshStudio();
}
function studioOutputs(){
 if(!canConfigure||!state?.settings_ok||!state.equipment_settings_ok||!state.outputs_ready||!isUint32(state.equipment_revision))return {fans:[],pumps:[]};
 const pump=setupProfile('pump'),free=new Set(availablePorts());
 return {
  fans:['FAN1','FAN2'].filter((id,i)=>state.fan_ports?.[i]?.enabled===false&&free.has(id)),
  pumps:orderedPorts(state).filter(c=>pump&&supportsProfile(pump,c)&&free.has(c.id)&&
   state.outputs.some(out=>out.id===c.id&&out.ready===true&&out.assigned===false)).map(c=>c.id)
 };
}
function studioDraft(rows,fan,pump){
 const t=studioText,plan={enabled:false,slots:[]};
 const data={...state,fan_ports:[...state.fan_ports],equipment:[...state.equipment]};
 if(fan){
  const rules=rows.filter(x=>x.id!=='tank').map(({id,source,min,max})=>{
   const target=(max+min)/2,band=max-target;
   return {source,signal:goalSignals[id],direction:'lower',target,minimum:min,maximum:max,band,
    hysteresis:Math.min(band/2,id==='temp'?0.3:1),delay_s:5};
  });
  data.fan_ports[Number(fan.at(-1))-1]={enabled:true,name:t('Abluft','Exhaust'),fan_role:'exhaust',mode:'automatic',
   plan,automation:{fallback_percent:0,rules}};
 }
 if(pump){
  const port=orderedPorts(state).find(c=>c.id===pump);
  data.equipment.push({output:pump,name:t('Wasserpumpe','Water pump'),profile:'pump',mode:'manual',
   voltage:port.supply_voltage,plan,max_runtime_ms:1000,max_daily_runtime_ms:10000});
 }
 return data;
}
function saveGoalSetup(rows){
 const before=dashboardCardLayout(),key=goalStorageKey();
 let previous;
 try{
  previous=localStorage.getItem(key);
  localStorage.setItem(key,JSON.stringify(rows));
 }catch{return 'noStorage';}
 const keys=rows.map(r=>seriesKey({source:r.source,signal:goalSignals[r.id]}));
 const issue=setSourceCards(keys,true,{first:true});
 if(!issue)return '';
 // Keep a newer layout from another tab. Otherwise roll the UI back too.
 if(issue!=='layoutUpdated'){applyDashboardCards(before);redrawDashboardLayout(true);}
 try{
  if(previous===null)localStorage.removeItem(key);
  else localStorage.setItem(key,previous);
 }catch{return 'noStorage';}
 return issue;
}
function openGoalSetup(){
 if(el('goalSetup'))return;
 const t=studioText,dialog=studioPanel('goalSetup',t('Nach Ziel einrichten','Set up by goal'));
 const stage=studioItem(dialog,'div'),note=studioItem(dialog,'p','','notice');
 note.setAttribute('role','alert');note.hidden=true;
 const warn=text=>{note.hidden=!text;note.textContent=text;if(text)note.scrollIntoView({block:'nearest'});};
 const step=(index,title)=>{
  stage.replaceChildren();warn('');
  const heading=studioItem(stage,'h3',index+' / 3 · '+title);
  heading.tabIndex=-1;heading.focus();dialog.scrollTop=0;
 };
 const examples=[
  t('Ich möchte die Temperatur zwischen 22 und 26 °C halten und meinen Wassertank überwachen.',
    'Keep the temperature between 22 and 26 °C and monitor my water tank.'),
  t('Klima bei 21–25 °C und 45–65 % Luftfeuchte','Climate at 21–25 °C and 45–65 % humidity'),
  t('Wassertank und Pumpe einrichten','Set up water tank and pump')];
 let goal='',requested={},rows=[],fan='',pump='',binding,watchBefore;
 const stale=t('Core, Messwerte oder Belegung haben sich geändert. Bitte neu zuordnen.',
  'Core, readings or assignments changed. Match again.');
 const snapshot=()=>freshSetupStatus()&&state.cube_id&&state.boot_session_id&&
   JSON.stringify([state.cube_id,state.boot_session_id,state.equipment_revision]);
 function intro(){
  step(1,t('Was möchtest du erreichen?','What would you like to achieve?'));
  const input=studioItem(stage,'textarea');
  input.id='goalText';input.rows=3;input.maxLength=400;input.value=goal;input.placeholder=examples[0];
  input.setAttribute('aria-label',t('Mein Ziel','My goal'));
  studioItem(stage,'p',t('Erkennt hier im Browser Temperatur in °C, Luftfeuchte in % und Tank. Prüfe die Vorschläge im nächsten Schritt.',
   'Recognizes temperature in °C, humidity in % and tank in this browser. Check suggestions in the next step.'),'sub');
  const go=()=>{
   goal=input.value.trim();requested=parseStudioGoal(goal);
   if(/°\s*f|fahrenheit|\d\s*f\b/i.test(goal))return warn(t('Bitte in °C eingeben.','Please enter °C.'));
   if(!Object.keys(requested).length)return warn(t('Nenne Temperatur, Luftfeuchte oder Tank. Du kannst auch ein Beispiel wählen.',
    'Enter temperature, humidity or tank, or choose an example.'));
   rows=[];fan=pump='';match();
  };
  studioButton(stage,'goalNext',t('Vorschläge anzeigen','Show suggestions'),go,'primary');
  studioItem(stage,'h3',t('Mit einem Beispiel starten','Start with an example'));
  for(const [i,text] of examples.entries())studioButton(stage,'goalSample'+i,text,()=>{input.value=text;go();},'goal-example');
 }
 function match(){
  step(2,t('Sensoren und Anschlüsse','Sensors and ports'));
  studioItem(stage,'p',goal,'studio-tag');
  const options=sensorOptions(false).filter(([key,,valid])=>{
   const [source,signal]=key.split('|');
   return valid&&assistantReading(source,signal)&&
    (source.startsWith('mqtt/')||state.devices.some(d=>d.source===source&&sensorIdentityMatches(d)));
  });
  binding=snapshot();watchBefore=JSON.stringify(readGoalWatch());
  const fields=[],grid=studioItem(stage,'div','','studio-grid');
  const missing=[];
  for(const [id,range] of Object.entries(requested)){
   const signal=goalSignals[id],saved=rows.find(row=>row.id===id);
   const sources=options.filter(([key])=>signalOf(key)===signal).map(([key])=>{
    const source=key.split('|')[0];
    return [source,sourceWithName(source,source,signal)];
   });
   const panel=studioItem(grid,'section','','studio-box');
   studioItem(panel,'strong',goalLabel(id));
   if(!sources.length){
    missing.push(id);
    studioItem(panel,'p',t('Kein aktueller Messwert. Passend wäre z. B. ','No current reading. Suggested model · ')+
     (id==='tank'?'VL53L0X':'SHT4x'),'notice');
    continue;
   }
   if(sources.length>1||saved&&!sources.some(([key])=>key===saved.source))
    sources.unshift(['',t('Quelle wählen','Choose a source')]);
   const source=studioSelect(panel,'goalSource_'+id,t('Messquelle','Source'),sources,saved?.source);
   const entry={id,source};fields.push(entry);
   if(id==='tank'){
    studioItem(panel,'p',t('Leer und voll in mm messen. Untergrenze z. B. 20 % einstellen.','Measure empty and full in mm. Set a low level, e.g. 20 %.'),'sub');
    const threshold=range[0];
    if(threshold>=0&&threshold<=100)studioItem(panel,'p',t('Vorschlag für Warnung · ','Suggested low level · ')+threshold+' %');
    const calibrate=studioButton(panel,'goalTank',t('Tank einmessen','Calibrate tank'),()=>openDistanceMonitor(source.value,threshold));
    source.onchange=()=>{calibrate.disabled=!source.value;};source.onchange();
   }else{
    const pair=studioItem(panel,'div','','studio-pair');
    for(const [i,key,label] of [[0,'min',t('Von','From')],[1,'max',t('Bis','To')]])
     entry[key]=numberField(pair,'goal_'+id+'_'+key,label+' · '+goalUnit(id),saved?.[key]??range[i],-80,150,'any');
   }
  }
  if(missing.length){
   studioButton(stage,'goalRetry',t('Erneut prüfen','Check again'),match);
   studioButton(stage,'goalSensors',t('Zu den Sensoren','Go to sensors'),()=>{dialog.close();showView('sensors');});
  }
  const ports=studioOutputs(),skip=[['',t('Nur beobachten','Monitor only')]];
  let vent,motor;
  if(fields.length){
   studioItem(stage,'h3',t('Optional ein Gerät zuordnen','Optionally assign equipment'));
   if(fields.some(x=>x.id!=='tank')){
    vent=studioSelect(stage,'goalFan',t('Abluft · freier PWM-Anschluss','Exhaust · free PWM port'),
     skip.concat(ports.fans.map(id=>[id,id+' · PWM'])),fan);
    studioItem(stage,'p',t('Abluft kann nur bei passender Zuluft kühlen oder entfeuchten. Sie heizt nicht.',
     'Exhaust only cools or dries with suitable intake air. It cannot heat.'),'sub');
   }
   if(fields.some(x=>x.id==='tank')){
    motor=studioSelect(stage,'goalPump',t('Pumpe · freier Gleichstromanschluss','Pump · free DC port'),
     skip.concat(ports.pumps.map(id=>[id,id+' · '+orderedPorts(state).find(c=>c.id===id).supply_voltage+' V'])),pump);
    studioItem(stage,'p',t('Nur manuell. Der Abstandssensor ist kein Trockenlaufschutz.',
     'Manual only. Distance measurement does not protect against dry running.'),'sub');
   }
  }
  const actions=studioItem(stage,'div','','studio-actions');
  studioButton(actions,'goalBack',t('Zurück','Back'),intro);
  if(fields.length)studioButton(actions,'goalReview',missing.length?t('Ohne fehlende Sensoren prüfen','Review available sensors'):t('Entwurf prüfen','Review draft'),()=>{
   const selection=[];
   for(const f of fields){
    if(!f.source.value){
     f.source.focus();
     return warn(goalLabel(f.id)+' · '+t('Bitte die Messquelle wählen.','Select the reading source.'));
    }
    const row={id:f.id,source:f.source.value};
    if(f.min){
     const signal=goalSignals[f.id],bounds=ruleInputLimits(row.source,signal)||physicalSignals[signal];
     row.min=f.min.valueAsNumber;row.max=f.max.valueAsNumber;
     if(!(row.min>=bounds.min&&row.max<=bounds.max&&row.max-row.min>=0.099999&&Math.fround(row.min)<Math.fround(row.max)))
      return warn(goalLabel(f.id)+' · '+t('Aufsteigenden Bereich wählen','Choose an increasing range')+' ('+bounds.min+'–'+bounds.max+' '+goalUnit(f.id)+')');
    }
    selection.push(row);
   }
   rows=selection;fan=vent?.value||'';pump=motor?.value||'';
   if(!matches())return warn(stale);
   review();
  },'primary');
 }
 function matches(){
  if(!binding||snapshot()!==binding||!rows.every(r=>assistantReading(r.source,goalSignals[r.id])))return false;
  const ports=studioOutputs();
  return (!fan||ports.fans.includes(fan))&&(!pump||ports.pumps.includes(pump));
 }
 function review(){
  step(3,t('Vor dem Übernehmen','Before applying'));
  const plan=studioDraft(rows,fan,pump);
  const panel=studioItem(stage,'div','','studio-box');
  studioItem(panel,'strong',t('Auf der Übersicht','On the dashboard'));
  for(const row of rows){
   const item=goalWatchStatus(row);
   studioItem(panel,'p',item.text+' · '+row.source,item.issue?'notice':'');
  }
  studioItem(panel,'small',t('Karten nach vorn holen und bisherige Zielhinweise in diesem Browser ersetzen. Hinweise erscheinen nur bei geöffneter Übersicht.',
   'Move cards to the front and replace local goal alerts in this browser. Alerts appear on the open dashboard only.'));
  if(fan)studioItem(stage,'p',fan+t(' · Abluft ab Bereichsmitte, bis 100 % am oberen Wert. Höchster Bedarf gewinnt. Grenzen mit 5 s Verzögerung, bei Sensorausfall 0 %.',
   ' · Exhaust from midpoint to 100 % at upper bound. Highest demand wins. Limits with 5 s delay, 0 % on sensor failure.'));
  if(pump)studioItem(stage,'p',pump+' · '+plan.equipment.at(-1).voltage+' V · '+t('Pumpe manuell, max. 1 s pro Start und 10 s pro Tag. Kein automatischer Start.',
   'Manual pump, max. 1 s per start and 10 s per day. No automatic start.'));
  let check;
  if(fan||pump){
   const label=studioItem(stage,'label','','studio-check');
   check=studioItem(label,'input');check.type='checkbox';check.id='goalWiring';
   label.append(t('Ich habe Anschluss, Spannung und Schutz geprüft. Die Belegung wird erst im Geräteeditor gespeichert.',
    'I have checked the wiring, voltage and protection. Save the assignment separately in the equipment editor.'));
  }
  const actions=studioItem(stage,'div','','studio-actions');
  studioButton(actions,'goalBack',t('Zurück','Back'),match);
  studioButton(actions,'goalSimulate',t('Entwurf simulieren','Simulate draft'),()=>openTwin(plan,rows));
  studioButton(actions,'goalApply',check?t('Karten übernehmen und Belegung öffnen','Apply cards and open editor'):t('Übersicht übernehmen','Apply dashboard'),()=>{
   if(check&&!check.checked)return warn(t('Bitte zuerst die Anschlüsse prüfen.','Check the wiring first.'));
   if(!matches()||busy||dashboardLayoutBusy||watchBefore!==JSON.stringify(readGoalWatch()))return warn(stale);
   if(wizard||equipmentSaving||pendingEquipment||(check&&(equipmentDirty||equipmentConflict(state))))
    return warn(t('Bitte den offenen Geräteentwurf zuerst abschließen.','Finish the open equipment draft first.'));
   if(check){
    try{buildEquipmentEditor(studioDraft(rows,fan,pump));equipmentPayload();}
    catch(error){buildEquipmentEditor(state);return warn(error.message);}
   }
   const issue=saveGoalSetup(rows);
   if(issue){if(check)buildEquipmentEditor(state);return warn(uiText(issue));}
   dialog.close();refreshStudio();
   if(!check){showView('overview');return;}
   showView('manage');markEquipmentDirty();
   if(!bulkOpen)openBulk();
   selectConnector('all');el('assignment').open=true;
   el('port_'+(fan||pump)+'_active').focus();
  },'primary');
 }
 dialog.showModal();intro();
}
