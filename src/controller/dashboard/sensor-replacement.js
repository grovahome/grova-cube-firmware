// Existing serial-number approvals remain separate. A move to another source
// never identifies a new chip or transfers calibration by itself.
const sensorReplacement=(()=>{
 const t=studioText,add=studioItem;
 let current=null;
 const title=()=>t('Sensor wechseln','Replace sensor');
 const temp='climate.temperature_c',rh='climate.humidity_pct';
 const uses=(rule,source)=>rule.source===source||rule.source_policy?.sources.includes(source);
 function dependencies(source){
  const groups=[],rules=[],names=[];
  for(const {name,index,rule} of savedSensorRules(state)){
   if(!uses(rule,source))continue;
   rules.push(rule);
   names.push(name+' · '+uiText('vRule')+' '+(index+1)+' · '+uiSignal(rule.signal)+
    (rule.source===source?'':t(' (Reserve)',' (reserve)')));
  }
  if(rules.length)groups.push({kind:'rules',title:t('Geräteregeln','Equipment rules'),names,rules,
   signals:[...new Set(rules.flatMap(r=>r.signal===airVpdQuantity?[temp,rh]:[r.signal]))]});
  for(const group of climateSourceBindings(state)){
   const fields=group.fields.filter(([,value])=>value===source);
   if(!fields.length)continue;
   const signals=[...new Set(fields.map(([signal])=>signal))];
   groups.push({...group,fields,signals,names:signals.map(uiSignal)});
  }
  return groups;
 }
 function indirect(source){
  const names=new Set();
  for(const [type,uses] of sensorUses(state,true)){
   if(type!=='indirectRules')continue;
   for(const [key,rules] of uses)if(key.startsWith(source+'|'))for(const name of rules)names.add(name);
  }
  return names.size?uiText('indirectRules')+' · '+[...names].join(', '):'';
 }
 function addButton(parent,source){
  const b=button(parent,title(),()=>{if(b.isConnected)open(source);});
  b.type='button';b.dataset.replaceSource=source;
  b.setAttribute('aria-label',title()+' · '+physicalSourceLabel(source));
 }
 function reviewRemoval(source){
  const groups=dependencies(source),list=el('profileChoices');
  const summary=groups.map(g=>g.title+' · '+g.names.join(', '));
  const via=indirect(source);
  if(via)summary.push(via);
  const affected=summary.length>0;
  const remove=el('profileConfirmRemove');
  remove.hidden=affected;
  if(affected)remove.disabled=true;
  const key=JSON.stringify([source,summary]);
  if(key!==list.firstElementChild?.dataset.review){
   list.replaceChildren();
   const box=add(list,'section');
   box.dataset.review=key;
   add(box,'strong',affected?t('Vor dem Entfernen ändern','Change before removal'):
    t('Keine gespeicherten Verknüpfungen','No saved bindings'));
   for(const name of summary)add(box,'p',name);
   if(affected)addButton(box,source);
  }
  return affected;
 }
 function context(){
  const c=state.virtual_climate;
  return JSON.stringify([state.cube_id,state.boot_session_id,dashboardRole,state.equipment_revision,
   state.virtual_sensors?.revision,state.local_records?.sensor_profiles,
   c?.input_mode,c?.input_mode==='fixed'&&[c.temperature_source,c.humidity_source]]);
 }
 // The same check produces the list of choices and explains each omission.
 // A candidate must provide every required quantity at the same time.
 function inspect(source,group){
  const matches=state.devices.filter(d=>d.source===source),d=matches[0];
  if(matches.length!==1||!sensorIdentityMatches(d))return {reason:uiText('sensorWaitModel')};
  if(d.binding_required)return {reason:uiText('sensorCheckBinding')};
  if(d.ready!==true)return {reason:uiText('sensorUnavailable')+'. '+sensorAdvice(d,'sensorUnavailable')};
  const values=[];
  for(const signal of group.signals){
   const samples=d.signals?.filter(r=>r.id===signal)||[],sample=samples[0];
   const label=uiSignal(signal),unit=physicalSignals[signal]?.unit;
   if(!sample){
    const supplied=sensorQuantities(d).join(', ');
    return {reason:(supplied?t('Liefert ','Measures ')+supplied+'. ':'')+
     t('Es fehlt ','Missing ')+label+'. '+t('Wähle einen Sensor mit dieser Messgröße.','Choose a sensor that measures it.')};
   }
   if(samples.length!==1)return {reason:label+' · '+uiText('sensorWaitModel')};
   if(!unit||sample.unit!==unit)return {reason:label+' · '+t('Prüfe die Einheit. Erwartet wird ','Check the unit. Expected ')+uiUnit(unit||'')+'.'};
   if(!isUint32(d.age_ms)||!isUint32(sample.age_ms))
    return {reason:label+' · '+t('Zeitangabe fehlt.','Missing timestamp.')+' '+uiText('sensorWaitFresh')};
   const age=Math.max(d.age_ms,sample.age_ms);
   if(sample.quality==='STALE'||!measurementCurrent(age)){
    const ago=age>=10000?' ('+Math.floor(age/1000)+' s)':'';
    return {reason:label+' · '+uiText('stale')+ago+'. '+uiText('sensorWaitFresh')};
   }
   if(d.valid!==true||sample.quality!=='OK'||!usablePhysicalReading(d,sample)){
    const status=sensorStatus(d);
    const hint=['rangeOutside','rangeRejected'].includes(status)?status:'invalidValue';
    return {reason:label+' · '+uiText(hint)+'. '+sensorAdvice(d,hint)};
   }
   values.push(uiMeasure(sample.value,unit));
  }
  if(group.rules?.some(rule=>rule.signal===airVpdQuantity)&&!Number.isFinite(d.air_vpd_kpa))
   return {reason:t('VPD fehlt. Prüfe Temperatur und Luftfeuchte.','Missing VPD. Check temperature and humidity.')};
  return {values};
 }
 function conflict(group,source){
  // A physical probe cannot occupy two positions in a voting group or
  // serve as its own CO₂ or pressure reference.
  const rule=group.rules?.find(rule=>uses(rule,source));
  if(rule)return (rule.source===source?t('Bereits als Hauptquelle verwendet.','Already the primary source.'):
   t('Bereits als Reserve verwendet.','Already a reserve.'))+' '+t('Wähle einen anderen Sensor für diese Regel.','Choose another sensor for this rule.');
  if(group.kind!=='named')return '';
  const item=state.virtual_sensors.items.find(i=>i.id===group.id);
  if(!item)return uiText('driverStale');
  const co2=item.co2_comparison,pressure=item.drying_potential;
  if(group.signals.includes('climate.co2_ppm')&&[co2?.source,co2?.reference_source].includes(source)||
     group.signals.includes('climate.pressure_hpa')&&[pressure?.pressure_source,pressure?.reference_pressure_source].includes(source))
   return t('Schon Teil des Vergleichs. Wähle eine unabhängige Quelle.','Already part of this comparison. Choose an independent source.');
  return '';
 }
 function explain(view,g,rejected,empty){
  const {help,issues}=g;
  help.hidden=!rejected.length;
  if(help.hidden)help.open=false;
  else if(empty&&!g.empty)help.open=true;
  g.empty=empty;
  // Keep disclosure state and keyboard focus through ordinary status polls.
  const key=JSON.stringify(rejected);
  if(key===g.reasons)return;
  g.reasons=key;
  issues.replaceChildren();
  for(const [source,reason] of rejected){
   const line=add(issues,'li');
   line.dataset.rejectedSource=source;
   add(line,'strong',physicalSourceLabel(source));
   add(line,'div',reason);
   if(hasSensorCard(source)){
    const b=button(line,t('Sensor ansehen','View sensor'),()=>{
     if(current!==view||view.stale||view.checking||!b.isConnected||!hasSensorCard(source))return;
     view.dialog.close();openSensor(source);
    });
    b.type='button';
   }
  }
 }
 function gate(){
  const view=current;
  if(!view?.dialog.open)return;
  if(!freshSetupStatus()||!canConfigure||view.context!==context()||
     state.devices.some(d=>d.source===view.source&&d.binding_required))view.stale=true;
  const paused=!view.stale&&confirmedEquipmentPause(state);
  const blocked=busy||wizard||pendingEquipment||equipmentSaving||equipmentDirty||namedClimateDraft||climateSourcesEdited;
  view.note.textContent=view.stale?uiText('driverStale'):!paused?uiText('setupPause'):
   blocked?t('Beende zuerst offene Änderungen.','Finish pending changes first.'):'';
  for(const g of view.groups){
   const {picker,check,apply,comparison}=g;
   const options=new Map(),rejected=[];
   if(!view.stale)for(const source of new Set(state.devices.map(d=>d.source))){
    if(!source||source===view.source)continue;
    const sample=inspect(source,g),reason=sample.reason||conflict(g,source);
    if(reason)rejected.push([source,reason]);
    else options.set(source,sample.values);
   }
   const choices=[...options.keys()];
   explain(view,g,rejected,!choices.length);
   g.setup.hidden=view.stale||!!choices.length;
   g.setup.disabled=!!(blocked||view.checking);
   const signature=JSON.stringify(choices);
   if(picker.dataset.signature!==signature){
    const before=picker.value;
    picker.dataset.signature=signature;
    picker.replaceChildren(new Option(choices.length?uiText('selectSource'):
     t('Kein passender Messwert','No compatible reading'),''),...choices.map(s=>new Option(physicalSourceLabel(s),s)));
    picker.value=choices.includes(before)?before:choices.length===1?choices[0]:'';
   }
   const selected=picker.value;
   if(!paused||!selected||g.tested!==selected)g.tested=null;
   picker.disabled=view.stale||!choices.length||view.checking;
   check.disabled=!!(blocked||view.checking||!paused||!selected);
   check.hidden=!!g.tested;
   apply.hidden=!g.tested;
   apply.disabled=check.disabled||!g.tested;
   if(view.stale||!selected){comparison.textContent=!view.stale&&!choices.length?
    t('Benötigte Messwerte · ','Required readings · ')+g.signals.map(uiSignal).join(', '):'';continue;}
   const old=inspect(view.source,g).values,next=options.get(selected);
   comparison.textContent=next?g.signals.map((signal,i)=>uiSignal(signal)+' · '+(old?.[i]||'—')+' → '+next[i]).join('\n'):'';
  }
 }
 function open(source){
  if(!freshSetupStatus()||!canConfigure||!state.boot_session_id||current?.dialog.open)return;
  const groups=dependencies(source);
  if(!groups.length)return;
  if(el('driverWizard').open)el('driverWizard').close();
  const dialog=studioPanel('sensorReplacement',title());
  const view=current={source,dialog,groups,context:context(),checking:false};
  dialog.addEventListener('close',()=>{if(current===view)current=null;},{once:true});
  add(dialog,'h3',physicalSourceLabel(source));
  add(dialog,'p',t('Bisher → Ersatz. Nur aktuelle Messwerte gleicher Art und Einheit stehen zur Wahl. Kalibrierung am neuen Sensor separat prüfen.',
   'Current → replacement. Only fresh readings of the same quantity and unit qualify. Check calibration separately on the new sensor.'));
  const via=indirect(source);
  if(via)add(dialog,'p',via,'sub');
  view.note=add(dialog,'p','','replacement-note');view.note.setAttribute('role','status');
  for(const [i,g] of groups.entries()){
   const panel=add(dialog,'section','','studio-box');
   panel.dataset.replaceGroup=g.kind;
   add(panel,'strong',g.title);
   for(const name of g.names)add(panel,'div',name);
   g.picker=studioSelect(panel,'replacementTarget'+i,t('Ersatzsensor','Replacement sensor'),[]);
   g.picker.onchange=()=>{g.tested=null;g.error.textContent='';gate();};
   g.comparison=add(panel,'p','','replacement-comparison');
   const actions=add(panel,'div','','studio-actions');
   g.check=studioButton(actions,'replacementCheck'+i,t('Messung prüfen','Check reading'),async()=>{
    gate();
    if(current!==view||g.check.disabled)return;
    const selected=g.picker.value;
    view.checking=true;gate();
    const ok=await refreshAfterCommand();
    if(current!==view||!dialog.open)return;
    view.checking=false;gate();
    if(ok&&!g.check.disabled&&selected===g.picker.value)g.tested=selected;
    gate();
    if(g.tested)g.apply.focus();
   });
   const save=g.kind==='rules';
   g.apply=studioButton(actions,'replacementApply'+i,save?
    t('Regelwechsel bestätigen und speichern','Confirm and save rule change'):
    t('Im Editor prüfen','Review in editor'),()=>apply(view,g),'primary');
   if(save)add(panel,'small',t('Alle aufgeführten Geräteregeln wechseln gemeinsam. Der Core bleibt in Pause.',
    'All listed equipment rules change together. The Core stays paused.'));
   else add(panel,'small',t('Speichere separat im Editor. Gesperrte Quellen erst aus Regeln und Verknüpfungen lösen.',
    'Save separately in the editor. Unlink locked sources from rules and dependencies first.'));
   g.error=add(panel,'p','','replacement-note');g.error.setAttribute('role','alert');
   g.setup=studioButton(actions,'replacementSetup'+i,t('Neuen Sensor einrichten','Set up a new sensor'),()=>{
    gate();
    if(current!==view||!dialog.open||g.setup.hidden||g.setup.disabled)return;
    dialog.close();
    openDriverWizard();
   });
   g.help=add(panel,'details','','replacement-help');
   add(g.help,'summary',t('Warum fehlt ein Sensor?','Why is a sensor missing?'));
   g.issues=add(g.help,'ul');
  }
  dialog.showModal();gate();
 }
 function ruleRequest(source,target){
  const plan={...state,equipment:structuredClone(state.equipment),fan_ports:structuredClone(state.fan_ports)};
  for(const {rule} of savedSensorRules(plan)){
   if(rule.source===source)rule.source=target;
   if(rule.source_policy)rule.source_policy.sources=rule.source_policy.sources.map(s=>s===source?target:s);
  }
  // Round-trip through the standard editor and reject lossy changes even
  // if the editor could otherwise serialize a valid configuration.
  try{
   buildEquipmentEditor(plan);
   const request=equipmentPayload();
   const matches=(a,b)=>b&&sameConfiguration(savedDevice(a),savedDevice(b));
   if(plan.equipment.length!==request.equipment.length||
      plan.equipment.some(d=>!matches(d,request.equipment.find(row=>row.id===d.id)))||
      plan.fan_ports.some((fan,i)=>!matches(fan,request.fan_ports[i])))throw Error(
       t('Prüfe die vorhandene Belegung im Geräteeditor.','Review existing assignments in the equipment editor.'));
   request.boot_session_id=state.boot_session_id;request.pause_before_save=true;
   if(new TextEncoder().encode(JSON.stringify(request)).length>12288)throw editorError('edSize');
   return request;
  }finally{buildEquipmentEditor(state);}
 }
 async function apply(view,g){
  gate();
  if(current!==view||!view.dialog.open||g.apply.disabled)return;
  const target=g.tested;
  if(g.kind==='rules'){
   if(!state.settings_ok||!state.equipment_settings_ok||equipmentConflict(state)){
    g.error.textContent=uiText('edOther');return;
   }
   let request;
   try{request=ruleRequest(view.source,target);}
   catch(e){g.error.textContent=e.message;return;}
   gate();
   if(g.apply.disabled)return;
   view.dialog.close();
   equipmentSaving=true;
   try{await submitEquipment(request,{cube:state.cube_id,boot:state.boot_session_id});}
   finally{equipmentSaving=false;gateControls();}
   return;
  }
  const named=g.kind==='named';
  if(!named&&hiddenOverviewSignals.has('widget.climate')){
   g.error.textContent=t('Blende Klima in der Übersicht ein.','Show the climate widget in Overview.');return;
  }
  view.dialog.close();
  showView(named?'sensors':'overview');
  if(named)editNamedClimate(g.id);
  else el('climateInputSettings').open=true;
  const fields=g.fields.map(([,,id])=>el(id));
  if(fields.every(field=>!field.matches(':disabled'))){
   for(const field of fields)field.value=target;
   if(named)updateNamedCo2Inputs();else climateSourceEdited();
   fields[0].focus();
  }
  (named?el('namedClimateForm'):el('climateInputSettings')).scrollIntoView({block:'center'});
 }
 return {addButton,gate,reviewRemoval};
})();
