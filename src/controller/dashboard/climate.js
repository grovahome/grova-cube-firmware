let climateSourcesEdited=false;
function climateSourceEdited(){climateSourcesEdited=true;gateClimateInputs();}
function gateClimateInputs(){
 const editable=connected&&!busy&&!!state?.settings_ok&&!!state?.virtual_climate?.input_mode;
 el('saveClimateSources').disabled=!editable||!el('climateTemperatureSource').value||!el('climateHumiditySource').value;
 el('resetClimateSources').disabled=!editable||state.virtual_climate.input_mode!=='fixed'&&!climateSourcesEdited;
}
function climateSourceOptions(select,id,selected){
 const options=[['',uiText('selectSource')]];
 for(const sensor of state.devices){
  if(sensor.source&&sensor.signals?.some(signal=>signal.id===id)){
   const location=sensor.type+' · '+(sensor.channel<0?uiText('bus'):'I²C '+sensor.channel)+' · 0x'+sensor.address.toString(16);
   options.push([sensor.source,sourceWithName(sensor.source,location)]);
  }
 }
 if(selected&&!options.some(([source])=>source===selected))options.push([selected,uiText('disconnected')+displaySignalSource(selected)]);
 const signature=JSON.stringify(options);
 if(select.dataset.options!==signature){
  select.replaceChildren(...options.map(([value,text])=>new Option(text,value)));
  select.dataset.options=signature;
 }
 select.value=selected||'';
}
async function saveClimateInputs(mode){
 const request={cmd:'set_climate_inputs',mode};
 if(mode==='fixed'){
  request.temperature_source=el('climateTemperatureSource').value;
  request.humidity_source=el('climateHumiditySource').value;
 }
 if(await send(request)){
  climateSourcesEdited=false;
  renderVirtualClimate(state?.virtual_climate);
  gateClimateInputs();
 }
}
function sensorName(source){
 const sensor=state?.devices.find(s=>s.source===source);
 if(sensor?.name)return sourceWithName(source,sensor.name);
 if(sensor?.channel>=0&&!state.devices.some(s=>s!==sensor&&s.channel===sensor.channel))
  return sourceWithName(source,uiText('channel')+sensor.channel);
 return displaySignalSource(source);
}
function sensorCard(source){
 return source&&[...el('sensorList').children].find(card=>card.dataset.sensorSource===source);
}
function openSensor(source){
 const card=sensorCard(source);
 if(!card)return;
 showView('sensors');
 if(currentView!=='sensors')return;
 card.focus({preventScroll:true});
 card.scrollIntoView({block:'center'});
}
// Only the exact climate inputs can explain a missing result. Dashboard aliases
// can come from another sensor, even when the displayed quantity is identical.
function climateIssue(climate){
 // A local Core may reply on Wi-Fi without internet access.
 if(!freshReadingStatus())return {text:uiText(operationPhase==='offline'||!navigator.onLine?'dewOffline':'dewWaiting')};
 if(climate.quality==='OK'&&Number.isFinite(climate.dew_point_c))return null;
 for(const [field,quantity,missing,stale] of [
  ['humidity_source','climate.humidity_pct','dewHumidity','dewOldHumidity'],
  ['temperature_source','climate.temperature_c','dewTemperature','dewOldTemperature']]){
  const source=climate[field]||climate.source;
  if(!source)continue;
  const sensor=state.devices.find(s=>s.source===source);
  const input=sensor?.signals?.find(r=>r.id===quantity);
  const old=input?.quality==='STALE';
  if(old||input?.valid===false||['MISSING','INVALID'].includes(input?.quality)||
     (!sensor&&climate.input_mode==='fixed'&&sensorCard(source))){
   return {text:uiFormat(old?stale:missing,{name:sensorName(source)}),source};
  }
 }
 if(climate.input_mode==='auto'&&!climate.source&&!climate.temperature_source&&!climate.humidity_source&&
    climate.quality==='MISSING'){
  const canChoose=id=>state.devices.some(s=>s.source&&!s.binding_required&&
   s.signals?.some(r=>r.id===id&&r.valid&&r.quality!=='STALE'&&Number.isFinite(r.value)));
  if(!canChoose('climate.temperature_c')||!canChoose('climate.humidity_pct'))
   return {text:uiText('dewAutomatic'),waiting:true};
  return {text:uiText('dewUnbound')};
 }
 const status=climate.quality==='STALE'?uiText('stale'):uiText('noValue');
 return {text:status+'. '+uiText('dewUnknown')};
}
function updateClimateHelp(){
 if(!state)return;
 const climate=state.virtual_climate||{},issue=climateIssue(climate);
 const label=el('climateQuality'),help=el('climateHelp');
 if(label.textContent!==(issue?.text||''))label.textContent=issue?.text||'';
 el('climateNote').hidden=!!issue;
 el('virtualClimateValues').hidden=!freshReadingStatus()||climate.quality!=='OK';
 help.hidden=!issue||issue.waiting||!freshReadingStatus()||(!sensorCard(issue.source)&&!climate.input_mode);
 if(help.hidden)return;
 const target=sensorCard(issue.source);
 help.textContent=uiText(target?'seeSensor':'checkClimate');
 help.onclick=target?()=>openSensor(issue.source):()=>{
  const settings=el('climateInputSettings');
  settings.open=true;
  settings.querySelector('summary').focus({preventScroll:true});
  settings.scrollIntoView({block:'center'});
 };
}
function renderVirtualClimate(climate){
 const source=el('virtualClimateSource'),values=el('virtualClimateValues');
 const settings=el('climateSourceControls');
 climate=climate||{};
 settings.hidden=!climate.input_mode;
 source.textContent=displaySignalSource(climate.source)||(climate.temperature_source&&climate.humidity_source
  ? uiText('temperature')+displaySignalSource(climate.temperature_source)+uiText('humidity')+displaySignalSource(climate.humidity_source)
  : uiText('waitClimate'));
 if(!settings.hidden){
  const temp=el('climateTemperatureSource'),humidity=el('climateHumiditySource');
  climateSourceOptions(temp,'climate.temperature_c',climateSourcesEdited?temp.value:climate.temperature_source);
  climateSourceOptions(humidity,'climate.humidity_pct',climateSourcesEdited?humidity.value:climate.humidity_source);
 }
 const fields=[['air_vpd_kpa','kPa'],['dew_point_c','C'],['absolute_humidity_g_m3','g/m³'],['wet_bulb_estimated_c','C']];
 values.replaceChildren();
 for(const [key,unit] of fields)row(values,uiSignal(key==='air_vpd_kpa'?airVpdQuantity:'climate.'+key),Number.isFinite(climate[key])&&climate.quality==='OK'?uiMeasure(climate[key],unit):'—');
}
let namedClimateDraft=null;
function updateNamedClimateImpact(registry,saved){
 const hint=el('namedClimateRuleHint');
 hint.hidden=!saved?.in_use;
 if(hint.hidden)return;
 const references=new Map(),dependentNames=[];
 for(const item of registry.items){
  const quantities=[];
  if(item.margin?.dew_point_source_id===saved.id)quantities.push('climate.dew_point_margin_k');
  if(item.leaf_vpd?.vapor_pressure_source_id===saved.id)quantities.push(leafSignal(item.leaf_vpd));
  if(item.comparison_reference_id===saved.id){
   quantities.push('climate.temperature_difference_k','climate.humidity_difference_pp',
    'climate.drying_potential_g_kg','climate.drying_potential_estimated_g_kg');
  }
  if(quantities.length){
   dependentNames.push(item.name);
   if(item.source)references.set(item.source,quantities);
  }
 }
 const rules=[];
 for(const device of [...state.equipment,...(state.fan_ports||[])]){
  for(const [index,rule] of (device.automation?.rules||[]).entries()){
   if(!rule.source)continue;
   if(rule.source===saved.source||references.get(rule.source)?.includes(rule.signal)){
    rules.push(device.name+' · '+uiText('vRule')+' '+(index+1)+' ('+uiSignal(rule.signal)+')');
   }
  }
 }
 const uses=[];
 if(dependentNames.length)uses.push(uiText('vDependent')+' · '+dependentNames.join(', ')+'.');
 if(rules.length)uses.push(uiText('vSavedRules')+' · '+rules.join(', ')+'.');
 hint.textContent=[...uses,uiText('vRelease')].join(' ');
}
function registryUsable(registry){
 return registry?.settings_ok===true||registry?.write_unverified===true;
}
function currentNamedDraft(){
 const draft=namedClimateDraft,registry=state?.virtual_sensors;
 if(!draft)return true;
 // A late response from the old boot must not revive a superseded draft.
 if(!registry||state.cube_id!==draft.cube||state.boot_session_id!==draft.boot||
    registry.revision!==draft.revision||(draft.id&&!registry.items.some(item=>item.id===draft.id)))draft.stale=true;
 return !draft.stale;
}
function gateNamedClimate(){
 const registry=state?.virtual_sensors;
 const availableRegistry=connected&&!busy&&!coreChanged&&registryUsable(registry);
 const current=currentNamedDraft(),editable=availableRegistry&&current;
 el('addNamedClimate').disabled=!availableRegistry||registry.items.length>=registry.capacity;
 el('namedClimateStaleHint').hidden=current;
 const blocked=state?.pause_save_failed===true||state?.settings_checks?.application===false||
  state?.settings_checks?.pause===false;
 el('namedClimatePauseHint').hidden=!blocked;
 el('saveNamedClimateButton').disabled=blocked||!editable||!namedClimateDraft;
 const saved=registry?.items.find(item=>item.id===namedClimateDraft?.id);
 const inUse=!!saved?.in_use,locks=saved?.rule_input_locks;
 el('removeNamedClimate').disabled=blocked||!editable||!namedClimateDraft?.id||inUse;
 updateNamedClimateImpact(registry,current?saved:null);
 el('namedClimateTemperature').disabled=!editable||inUse;
 el('namedClimateHumidity').disabled=!editable||inUse;
 const co2=el('namedCo2Enabled');
 const available=state?.devices.filter(sensor=>sensor.signals?.some(signal=>signal.id==='climate.co2_ppm')).length>=2;
 co2.disabled=!editable||!!locks?.co2||(!co2.checked&&!available);
 el('namedCo2Inputs').disabled=!editable||!!locks?.co2||!co2.checked;
 el('namedMarginEnabled').disabled=!editable||!!locks?.margin;
 el('namedMarginInputs').disabled=!editable||!!locks?.margin||!el('namedMarginEnabled').checked;
 el('namedComparisonReference').disabled=!editable||!!locks?.comparison;
 el('namedDryingFields').disabled=!editable||!!locks?.drying||!el('namedComparisonReference').value;
 const leafMode=el('namedLeafMode');
 leafMode.disabled=!editable||!!locks?.leaf_vpd;
 el('namedLeafSource').disabled=leafMode.disabled||leafMode.value!=='measured';
 el('namedLeafOffset').disabled=leafMode.disabled||leafMode.value!=='estimated';
 el('namedLeafAir').disabled=leafMode.disabled||!leafMode.value;
 el('namedCo2Availability').hidden=available||co2.checked;
}
function updateNamedMarginInputs(){
 const enabled=el('namedMarginEnabled').checked,fields=el('namedMarginInputs');
 fields.hidden=!enabled;
 gateNamedClimate();
}
function updateNamedDryingInputs(){
 const reference=el('namedComparisonReference').value,fields=el('namedDryingFields');
 fields.hidden=!reference;
 gateNamedClimate();
 const mode=el('namedDryingMode');
 if(!reference)mode.value='';
 mode.querySelector('[value="measured"]').disabled=mode.value!=='measured'&&el('namedDryingLocal').options.length<2;
 const measured=mode.value==='measured';
 for(const id of ['namedDryingLocal','namedDryingReference']){
  el(id+'Field').hidden=!measured;
  el(id).disabled=!measured;
 }
}
function updateNamedCo2Inputs(){
 const enabled=el('namedCo2Enabled').checked,fields=el('namedCo2Inputs');
 fields.hidden=!enabled;
 gateNamedClimate();
 const source=el('namedCo2Source'),reference=el('namedCo2Reference');
 for(const [picker,other] of [[source,reference],[reference,source]]){
  for(const option of picker.options)option.disabled=!!option.value&&option.value===other.value;
  picker.setCustomValidity(enabled&&picker.value&&picker.value===other.value?uiText('vDifferent'):'');
 }
 gateNamedClimate();
}
function leafModeOf(leaf){
 return leaf?.mode==='estimated_named_air'?'estimated':leaf?.mode==='measured_named_air'?'measured':leaf?.mode||'';
}
function leafSignal(leaf){
 return leafModeOf(leaf)==='estimated'?'climate.leaf_vpd_estimated_kpa':'climate.leaf_vpd_kpa';
}
function updateNamedLeafInputs(){
 const mode=el('namedLeafMode').value;
 el('namedLeafAirField').hidden=!mode;
 for(const [field,match] of [['namedLeafSourceField','measured'],['namedLeafOffsetField','estimated']]){
  el(field).hidden=mode!==match;
 }
 gateNamedClimate();
}
// Only explicit named dependencies add levels. Independent comparisons
// consume base values and can run in both directions.
function validClimateGraph(items,edited,dependency,version=7){
 const edges=new Map();
 for(const item of items){
  if(!isUint32(item.id)||!item.id||edges.has(item.id))return false;
  const dew=item.margin?.dew_point_source_id,leaf=item.leaf_vpd,air=leaf?.vapor_pressure_source_id;
  if(item.margin!==undefined&&(!isUint32(dew)||!dew))return false;
  if(leaf?.mode==='measured_named_air'||leaf?.mode==='estimated_named_air'){
   if(version<7||!isUint32(air)||!air||leaf.vapor_pressure_signal!=='climate.vapor_pressure_kpa')return false;
  }else if(air!==undefined||leaf?.vapor_pressure_signal!==undefined)return false;
  edges.set(item.id,[dew,air].filter(id=>id!==undefined));
 }
 // Each proposed edge must fit every consumer path through the edited node.
 // Its sibling edge was validated separately and cannot extend that path.
 if(dependency!==undefined)edges.set(edited??0,[dependency]);
 const fits=(id,depth)=>depth<=3&&edges.has(id)&&edges.get(id).every(parent=>fits(parent,depth+1));
 return [...edges.keys()].every(id=>fits(id,1));
}
function namedClimateOptions(picker, emptyLabel, selected){
 const options=[['',emptyLabel]];
 const items=state?.virtual_sensors?.items||[],edited=namedClimateDraft?.id;
 for(const item of items){
  if(item.id===edited)continue;
  const blocked=picker.id!=='namedComparisonReference'&&!validClimateGraph(items,edited,item.id);
  options.push([String(item.id),blocked?item.name+' · '+uiText('vDewBlocked'):item.name,blocked]);
 }
 const signature=JSON.stringify(options);
 if(picker.dataset.options!==signature){
  picker.replaceChildren(...options.map(([value,label,blocked])=>{
   const option=new Option(label,value);
   option.disabled=!!blocked;
   return option;
  }));
  picker.dataset.options=signature;
 }
 picker.value=String(selected||'');
}
function editNamedClimate(id){
 const registry=state.virtual_sensors,item=registry.items.find(item=>item.id===id);
 namedClimateDraft={id:item?.id,revision:registry.revision,cube:state.cube_id,boot:state.boot_session_id};
 el('namedClimateEditorTitle').textContent=uiText(item?'vEdit':'vNew');
 el('namedClimateName').value=item?.name||'';
 const temp=el('namedClimateTemperature'),humidity=el('namedClimateHumidity');
 climateSourceOptions(temp,'climate.temperature_c',item?.temperature_source);
 climateSourceOptions(humidity,'climate.humidity_pct',item?.humidity_source);
 el('namedMarginEnabled').checked=!!item?.margin;
 climateSourceOptions(el('namedMarginSurface'),'climate.temperature_c',item?.margin?.surface_temperature_source);
 namedClimateOptions(el('namedMarginDewPoint'),uiText('vDewSource'),item?.margin?.dew_point_source_id);
 namedClimateOptions(el('namedComparisonReference'),uiText('vNone'),item?.comparison_reference_id);
 el('namedDryingMode').value=item?.drying_potential?.pressure_mode||'';
 climateSourceOptions(el('namedDryingLocal'),'climate.pressure_hpa',item?.drying_potential?.pressure_source);
 climateSourceOptions(el('namedDryingReference'),'climate.pressure_hpa',item?.drying_potential?.reference_pressure_source);
 updateNamedDryingInputs();
 updateNamedMarginInputs();
 el('namedCo2Enabled').checked=!!item?.co2_comparison;
 climateSourceOptions(el('namedCo2Source'),'climate.co2_ppm',item?.co2_comparison?.source);
 climateSourceOptions(el('namedCo2Reference'),'climate.co2_ppm',item?.co2_comparison?.reference_source);
 updateNamedCo2Inputs();
 el('namedLeafMode').value=leafModeOf(item?.leaf_vpd);
 namedClimateOptions(el('namedLeafAir'),uiText('vLocalAir'),item?.leaf_vpd?.vapor_pressure_source_id);
 climateSourceOptions(el('namedLeafSource'),'climate.temperature_c',item?.leaf_vpd?.temperature_source);
 el('namedLeafOffset').value=item?.leaf_vpd?.offset_k??'';
 updateNamedLeafInputs();
 el('removeNamedClimate').hidden=!item;
 el('namedClimateForm').hidden=false;
 el('namedClimateName').focus();
 gateNamedClimate();
}
function closeNamedClimate(){
 namedClimateDraft=null;el('namedClimateForm').hidden=true;gateNamedClimate();
}
async function saveNamedClimate(remove){
 gateNamedClimate();
 const draft=namedClimateDraft;
 if(!draft||(!remove&&el('saveNamedClimateButton').disabled))return;
 const request={cmd:remove?'delete_virtual_sensor':'save_virtual_sensor',expected_revision:draft.revision};
 if(draft.id)request.id=draft.id;
 if(remove){
  if(el('removeNamedClimate').disabled||!confirm(uiText('vDelete')))return;
 }else{
  request.name=el('namedClimateName').value.trim();
  request.temperature_source=el('namedClimateTemperature').value;
  request.humidity_source=el('namedClimateHumidity').value;
  if(el('namedMarginEnabled').checked){
   request.margin={surface_temperature_source:el('namedMarginSurface').value,
    surface_signal:'climate.temperature_c',dew_point_source_id:Number(el('namedMarginDewPoint').value),
    dew_point_signal:'climate.dew_point_c'};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.margin)){
   request.margin=null;
  }
  const reference=el('namedComparisonReference').value;
  if(reference||state.virtual_sensors.items.some(item=>item.id===draft.id&&item.comparison_reference_id)){
   request.comparison_reference_id=reference?Number(reference):null;
  }
  const pressureMode=el('namedDryingMode').value;
  if(reference&&pressureMode){
   request.drying_potential={pressure_mode:pressureMode};
   if(pressureMode==='measured'){
    request.drying_potential.pressure_source=el('namedDryingLocal').value;
    request.drying_potential.reference_pressure_source=el('namedDryingReference').value;
   }
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.drying_potential)){
   request.drying_potential=null;
  }
  if(el('namedCo2Enabled').checked){
   request.co2_comparison={source:el('namedCo2Source').value,reference_source:el('namedCo2Reference').value};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.co2_comparison)){
   request.co2_comparison=null;
  }
  const leafMode=el('namedLeafMode').value;
  if(leafMode==='measured'){
   request.leaf_vpd={mode:leafMode,temperature_signal:'climate.temperature_c',
    temperature_source:el('namedLeafSource').value};
  }else if(leafMode==='estimated'){
   request.leaf_vpd={mode:leafMode,offset_k:Number(el('namedLeafOffset').value)};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.leaf_vpd)){
   request.leaf_vpd=null;
  }
  const air=el('namedLeafAir').value;
  if(request.leaf_vpd&&air){
   request.leaf_vpd.mode+='_named_air';
   request.leaf_vpd.vapor_pressure_source_id=Number(air);
   request.leaf_vpd.vapor_pressure_signal='climate.vapor_pressure_kpa';
  }
 }
 if(await send(request)&&namedClimateDraft===draft)closeNamedClimate();
}
function renderClimateBindings(values,item,registry){
 const reference=id=>registry.items.find(other=>other.id===id)?.name||uiText('noReference');
 const leaf=item.leaf_vpd,margin=item.margin,drying=item.drying_potential;
 if(leaf){
  if(leafModeOf(leaf)==='measured')row(values,uiText('vLeafSensor'),leaf.temperature_source);
  else if(leafModeOf(leaf)==='estimated'){
   const offset=Number.isFinite(leaf.offset_k)
    ?leaf.offset_k.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:9})+' K'
    :uiText('invalidValue');
   row(values,uiText('vLeafDelta'),offset);
  }
  row(values,uiText('vLeafAir'),leaf.vapor_pressure_source_id?
   reference(leaf.vapor_pressure_source_id):uiText('vLocalAir'));
 }
 if(margin){
  row(values,uiText('vSurface'),margin.surface_temperature_source);
  row(values,uiText('vDew'),reference(margin.dew_point_source_id));
 }
 if(drying?.pressure_mode==='measured'){
  row(values,uiText('vLocal'),drying.pressure_source);
  row(values,uiText('vRefPressure'),drying.reference_pressure_source);
 }
}
function renderNamedClimateList(registry){
 const panel=el('namedClimatePanel'),list=el('namedClimateList');
 const focusedCard=list.contains(document.activeElement)?document.activeElement.dataset.cardKey:undefined;
 let focusTarget;
 panel.hidden=!registry;
 if(!registry)return;
 el('namedClimateStatus').textContent=registry.write_unverified?uiText('namedUnconfirmed'):
  registry.settings_ok?uiText('namedCount').replace('{count}',registry.items.length).replace('{capacity}',registry.capacity):
  uiText('namedUnavailable');
 const signature=JSON.stringify([uiLanguage,registry.items.map(item=>[item.id,item.name,item.temperature_source,item.humidity_source])]);
 if(list.dataset.signature!==signature){
  list.replaceChildren();
  for(const item of registry.items){
   const card=document.createElement('article'),title=document.createElement('h4'),sources=document.createElement('p'),values=document.createElement('div');
   card.className='card';title.textContent=item.name;
   sources.className='sub';
   sources.textContent=uiText('climateTemp')+' · '+item.temperature_source+' / '+uiText('humidityShort')+' · '+item.humidity_source;
   values.id='namedClimateValues'+item.id;
   card.append(title,sources,values);button(card,uiText('editNamed'),()=>editNamedClimate(item.id)).setAttribute('aria-label',uiText('editName').replace('{name}',()=>item.name));
   list.append(card);
  }
  list.dataset.signature=signature;
 }
 for(const item of registry.items){
  const values=el('namedClimateValues'+item.id);
  values.replaceChildren();
  if(item.comparison_reference_id){
   const reference=registry.items.find(entry=>entry.id===item.comparison_reference_id);
   row(values,uiText('compareWith'),reference?.name||uiText('noReference'));
  }
  if(item.co2_comparison){
   row(values,uiText('co2Location'),item.co2_comparison.source);
   row(values,uiText('co2Reference'),item.co2_comparison.reference_source);
  }
  if(Array.isArray(item.signals)){
   for(const signal of item.signals){
    const title=uiSignal(signal.id);
    row(values,title,signal.quality==='OK'
     ? sensorValue(signal.value,signal.unit)
     : sensorQuality(signal.quality));
    if(item.source){
     const key=seriesKey({source:item.source,signal:signal.id});
     const toggle=dashboardCardToggle(values,key,item.name+' · '+title);
     if(key===focusedCard)focusTarget=toggle;
    }
   }
   renderClimateBindings(values,item,registry);
   continue;
  }
  const value=(field,unit)=>row(values,uiSignal('climate.'+field),sensorValue(item[field],unit));
  value('air_vpd_kpa','kPa');
  value('dew_point_c','C');
  value('absolute_humidity_g_m3','g/m³');
  value('wet_bulb_estimated_c','C');
  value('saturation_vapor_pressure_kpa','kPa');
  value('vapor_pressure_kpa','kPa');
  if(item.margin)value('dew_point_margin_k','K');
  if(item.comparison_reference_id){
   value('temperature_difference_k','K');
   value('humidity_difference_pp','pp');
  }
  if(item.drying_potential){
   const basis=uiText(item.drying_potential.pressure_mode==='standard'?'pressureEstimated':'pressureMeasured');
   row(values,uiSignal('climate.drying_potential_g_kg')+' ('+basis+')',sensorValue(item.drying_potential_g_kg,'g/kg'));
  }
  if(item.co2_comparison)value('co2_difference_ppm','ppm');
  if(item.leaf_vpd)row(values,uiSignal(leafSignal(item.leaf_vpd)),sensorValue(item.leaf_vpd_kpa,'kPa'));
  renderClimateBindings(values,item,registry);
 }
 focusTarget?.focus({preventScroll:true});
}
function renderNamedClimate(registry){
 renderNamedClimateList(registry);
 if(!registry)return;
 if(namedClimateDraft&&currentNamedDraft()){
  const temp=el('namedClimateTemperature'),humidity=el('namedClimateHumidity');
  climateSourceOptions(temp,'climate.temperature_c',temp.value);
  climateSourceOptions(humidity,'climate.humidity_pct',humidity.value);
  const surface=el('namedMarginSurface');
  climateSourceOptions(surface,'climate.temperature_c',surface.value);
  const dewPoint=el('namedMarginDewPoint'),reference=el('namedComparisonReference');
  namedClimateOptions(dewPoint,uiText('vDewSource'),dewPoint.value);
  const leafAir=el('namedLeafAir');
  namedClimateOptions(leafAir,uiText('vLocalAir'),leafAir.value);
  namedClimateOptions(reference,uiText('vNone'),reference.value);
  const dryLocal=el('namedDryingLocal'),dryReference=el('namedDryingReference');
  climateSourceOptions(dryLocal,'climate.pressure_hpa',dryLocal.value);
  climateSourceOptions(dryReference,'climate.pressure_hpa',dryReference.value);
  updateNamedDryingInputs();
  const co2Source=el('namedCo2Source'),co2Reference=el('namedCo2Reference');
  climateSourceOptions(co2Source,'climate.co2_ppm',co2Source.value);
  climateSourceOptions(co2Reference,'climate.co2_ppm',co2Reference.value);
  updateNamedCo2Inputs();
  const leaf=el('namedLeafSource');
  climateSourceOptions(leaf,'climate.temperature_c',leaf.value);
 }
}
