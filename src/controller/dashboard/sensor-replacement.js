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
 function measurements(source,group){
  const matches=state.devices.filter(d=>d.source===source);
  const d=matches[0];
  if(matches.length!==1||!sensorIdentityMatches(d)||d.ready!==true||d.valid!==true||!isUint32(d.age_ms))return null;
  const values=[];
  for(const signal of group.signals){
   const samples=d.signals?.filter(r=>r.id===signal)||[],sample=samples[0];
   if(samples.length!==1||sample.quality!=='OK'||!isUint32(sample.age_ms)||
      sample.unit!==physicalSignals[signal]?.unit||!usablePhysicalReading(d,sample))return null;
   values.push(uiMeasure(sample.value,sample.unit));
  }
  if(group.rules?.some(rule=>rule.signal===airVpdQuantity)&&!Number.isFinite(d.air_vpd_kpa))return null;
  return values;
 }
 function compatible(group,source){
  if(!measurements(source,group))return false;
  // Do not let one probe occupy two places in a voting group, or compare
  // a physical pressure or CO₂ probe against itself.
  if(group.rules?.some(rule=>uses(rule,source)))return false;
  if(group.kind==='named'){
   const item=state.virtual_sensors.items.find(i=>i.id===group.id);
   if(!item)return false;
   if(group.signals.includes('climate.co2_ppm')&&
      [item.co2_comparison.source,item.co2_comparison.reference_source].includes(source))return false;
   if(group.signals.includes('climate.pressure_hpa')&&
      [item.drying_potential.pressure_source,item.drying_potential.reference_pressure_source].includes(source))return false;
  }
  return true;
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
   const choices=view.stale?[]:state.devices.map(d=>d.source)
    .filter(s=>s&&s!==view.source&&compatible(g,s));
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
    t('Schließe einen passenden Sensor an und warte auf einen gültigen Messwert.',
     'Connect a compatible sensor and wait for a valid reading.'):'';continue;}
   const old=measurements(view.source,g),next=measurements(selected,g);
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
