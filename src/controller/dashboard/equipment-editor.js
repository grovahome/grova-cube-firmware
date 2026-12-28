function portLabel(c,output='Ausgang'){
 return (c.kind==='dc_switch'?c.supply_voltage:'0–10')+' V · '+output+' '+(c.id.endsWith('_2')?'2':'1');
}
function orderedPorts(d){return ['OUT12_1','OUT12_2','OUT5_1','0_10V_OUT_1','0_10V_OUT_2'].map(id=>d.output_capabilities.find(c=>c.id===id)).filter(Boolean);}
function markEquipmentDirty(){equipmentDirty=true;el('resetEquipment').disabled=true;uiNote('assignmentHelp',equipmentStale?'edOther':'edDraft');}
function portShell(id,title,subtitle,active){const card=document.createElement('article');card.className='port';card.dataset.port=id;const heading=document.createElement('label');heading.className='port-toggle';const toggle=document.createElement('input');toggle.id='port_'+id+'_active';toggle.type='checkbox';toggle.checked=active;const text=document.createElement('span');translatedNote(text,title);heading.append(toggle,text);const info=document.createElement('p');info.className='sub';translatedNote(info,subtitle);const linked=document.createElement('p');linked.id='port_'+id+'_linked';linked.className='sub';linked.hidden=true;const fields=document.createElement('div');fields.id='port_'+id+'_fields';fields.hidden=!active;card.append(heading,info,linked,fields);el('equipmentEditor').append(card);return {toggle,fields};}
function timeText(minute){return String(Math.floor(minute/60)).padStart(2,'0')+':'+String(minute%60).padStart(2,'0');}
function editorCaption(node,key){
 node.dataset.ui=key;
 node.textContent=uiText(key);
 return node;
}
function editorInput(parent,id,key,...args){
 const field=inputField(parent,id,'',...args);
 field.before(uiFragment(key));
 return field;
}
function editorSelect(parent,id,key,options,value){
 const field=selectField(parent,id,'',options,value);
 field.before(uiFragment(key));
 options.forEach(([,label],i)=>editorCaption(field.options[i],label));
 return field;
}
function editorError(key,values={}){
 return Object.assign(Error(uiFormat(key,values)),{uiKey:key,values});
}
function showEditorError(target,error){
 if(error.uiKey)uiNote(target,error.uiKey,error.values);
 else el(target).textContent=error.message;
}
function pulseMilliseconds(field,max,key='schedBadPulse'){
 const ms=field.valueAsNumber*1000,rounded=Math.round(ms);
 if(!Number.isFinite(ms)||Math.abs(ms-rounded)>1e-7||rounded<1||rounded>max)throw editorError(key);
 return rounded;
}
function minuteValue(value,end=false){
 if(!/^\d{2}:\d{2}$/.test(value))throw editorError('schedInvalidTime');
 const [h,m]=value.split(':').map(Number);
 if(h>23||m>59)throw editorError('schedInvalidTime');
 const n=h*60+m;
 return end&&n===0?1440:n;
}
function makePlanEditor(parent,id,profile,initial){
 const box=document.createElement('fieldset'),legend=document.createElement('legend');editorCaption(legend,'schedTitle');box.append(legend);parent.append(box);
 const label=document.createElement('label'),enabled=document.createElement('input');enabled.type='checkbox';enabled.id=id+'_plan_enabled';enabled.style.width='auto';label.append(enabled,' ',uiFragment('schedUse'));box.append(label);
 const content=document.createElement('div'),rows=document.createElement('div'),hint=document.createElement('p');content.id=id+'_plan_fields';rows.id=id+'_plan_slots';hint.className='sub';content.append(hint,rows);box.append(content);
 let activeProfile=profile;
 const pattern=editorSelect(content,id+'_pattern','schedPattern',[['windows','schedWindows'],['interval','schedInterval']],initial?.interval?'interval':'windows');
 const interval=document.createElement('div');content.insertBefore(pattern.parentElement,rows);content.insertBefore(interval,rows);
 const every=editorInput(interval,id+'_every','schedEvery',initial?.interval?.every_minutes??180,'number');every.min='1';every.max='1440';
 const anchor=editorInput(interval,id+'_anchor','schedAnchor',timeText(initial?.interval?.anchor_minute??0),'time');
 const duration=editorInput(interval,id+'_interval_duration','schedMinutes',initial?.interval?(profile?.timed?initial.interval.runtime_ms/1000:initial.interval.duration_minutes):profile?.timed?1:10,'number');
 const percent=editorInput(interval,id+'_interval_percent','schedPower',initial?.interval?.percent??100,'number');percent.min='1';percent.max='100';
 for(const input of [every,anchor,duration,percent])input.oninput=markEquipmentDirty;
 function patternView(){const pulse=!!activeProfile?.timed;interval.hidden=pattern.value!=='interval';rows.hidden=pattern.value==='interval';add.hidden=pattern.value==='interval';editorCaption(duration.previousElementSibling,pulse?'schedSeconds':'schedMinutes');duration.min=pulse?'.001':'1';duration.max=pulse?activeProfile.max_runtime_ms/1000:1440;duration.step=pulse?'.001':'1';percent.parentElement.hidden=pulse||!['pwm','0_10v'].includes(activeProfile?.connection);}
 pattern.onchange=()=>{patternView();markEquipmentDirty();};
 const catchUp=selectField(content,id+'_catchup','',[],0);
 catchUp.before(uiFragment('schedCatch'));
 catchUp.onchange=markEquipmentDirty;
 function catchUpOptions(minutes){
  const presets=[0,5,15,30,60];
  if(isUint32(minutes)&&minutes<=60&&!presets.includes(minutes))presets.push(minutes);
  catchUp.replaceChildren(...presets.sort((a,b)=>a-b).map(value=>new Option('',String(value))));
  catchUp.value=String(minutes);
  catchUp.translateNote();
 }
 catchUp.dataset.uiNote='';
 catchUp.translateNote=()=>{
  for(const option of catchUp.options){
   const minutes=Number(option.value);
   option.textContent=minutes>1?uiFormat('schedDelay',{minutes}):uiText(minutes?'schedOne':'schedSkip');
  }
 };
 const add=button(content,'',()=>{addSlot({});markEquipmentDirty();});
 add.id=id+'_plan_add';
 function addSlot(slot){if(rows.children.length>=8)return;const pulse=!!activeProfile?.timed,row=document.createElement('div');row.className='plan-slot';row.style.cssText='display:flex;gap:10px;flex-wrap:wrap;align-items:end;margin:12px 0';
  const previous=rows.lastElementChild?.querySelector('.plan-end')?.value;const begin=slot.start_minute??(previous?(minuteValue(previous,true)+60)%1440:480);
  const start=editorInput(row,'','schedStart',timeText(begin),'time');start.className='plan-start';start.oninput=markEquipmentDirty;
  if(pulse){const duration=editorInput(row,'','schedDuration',(slot.runtime_ms??Math.min(1000,activeProfile.max_runtime_ms))/1000,'number');duration.className='plan-duration';duration.min='.001';duration.max=activeProfile.max_runtime_ms/1000;duration.step='.001';duration.oninput=markEquipmentDirty;}
  else {const end=editorInput(row,'','schedEnd',timeText((slot.end_minute??Math.min(begin+120,1440))%1440),'time');end.className='plan-end';end.oninput=markEquipmentDirty;if((activeProfile?.connection==='0_10v'||activeProfile?.connection==='pwm')){const value=editorInput(row,'','schedPower',slot.percent??100,'number');value.className='plan-percent';value.min='1';value.max='100';value.oninput=markEquipmentDirty;}}
  editorCaption(button(row,'',()=>{row.remove();add.disabled=rows.children.length>=8;markEquipmentDirty();}),'vRemove');rows.append(row);add.disabled=rows.children.length>=8;
 }
 function render(p,plan={}){
  activeProfile=p;box.hidden=!p;catchUp.parentElement.hidden=!p?.timed;
  catchUpOptions(plan.catch_up_minutes??0);
  enabled.checked=!!plan.enabled;content.hidden=!enabled.checked;
  rows.replaceChildren();
  for(const slot of plan.slots||[])addSlot(slot);
  editorCaption(hint,p?.timed?'schedPulseHint':'schedHint');
  editorCaption(add,p?.timed?'schedAddPulse':'schedAdd');
  add.disabled=rows.children.length>=8;patternView();
 }
 enabled.onchange=()=>{content.hidden=!enabled.checked;if(enabled.checked&&!rows.children.length)addSlot(activeProfile?.id.startsWith('light_')?{start_minute:480,end_minute:1200,percent:100}:{});markEquipmentDirty();};
 render(profile,initial);box.renderPlan=render;return box;
}
function readPlan(id,p){const enabled=el(id+'_plan_enabled').checked,slots=[];
 const delay=el(id+'_catchup').value;
 if(p.timed&&(!delay||!isUint32(Number(delay))||Number(delay)>60))throw editorError('schedBadDelay');
 const catchUp=p.timed?{catch_up_minutes:Number(delay)}:{};
 if(el(id+'_pattern')?.value==='interval'){
  const interval={every_minutes:Number(el(id+'_every').value),anchor_minute:minuteValue(el(id+'_anchor').value)};
  if(!Number.isInteger(interval.every_minutes)||interval.every_minutes<1||interval.every_minutes>1440)throw editorError('schedBadEvery');
  if(p.timed)interval.runtime_ms=pulseMilliseconds(el(id+'_interval_duration'),p.max_runtime_ms);
  else{interval.duration_minutes=Number(el(id+'_interval_duration').value);interval.percent=['pwm','0_10v'].includes(p.connection)?Number(el(id+'_interval_percent').value):100;if(!Number.isInteger(interval.duration_minutes)||interval.duration_minutes<1||interval.duration_minutes>interval.every_minutes||!Number.isInteger(interval.percent)||interval.percent<1||interval.percent>100)throw editorError('schedBadDuration');}
  return {enabled,slots:[],interval,...catchUp};
 }
 for(const row of el(id+'_plan_slots').children){const start=minuteValue(row.querySelector('.plan-start').value);const item={start_minute:start};if(p.timed)item.runtime_ms=pulseMilliseconds(row.querySelector('.plan-duration'),p.max_runtime_ms);else{item.end_minute=minuteValue(row.querySelector('.plan-end').value,true);item.percent=Number(row.querySelector('.plan-percent')?.value??100);}slots.push(item);}
 if(enabled&&!slots.length)throw editorError('schedEmpty');
 for(let i=0;i<slots.length;i++){const a=slots[i];if(p.timed){if(slots.slice(0,i).some(b=>a.start_minute===b.start_minute))throw editorError('schedDuplicate');}
 else{if(a.start_minute===a.end_minute||!Number.isInteger(a.percent)||a.percent<1||a.percent>100)throw editorError('schedBadWindow');const inside=(s,m)=>s.start_minute<s.end_minute?m>=s.start_minute&&m<s.end_minute:m>=s.start_minute||m<s.end_minute;for(const b of slots.slice(0,i))for(let m=0;m<1440;m++)if(inside(a,m)&&inside(b,m))throw editorError('schedOverlap');}}
 return {enabled,slots,...catchUp};
}
let operationEditors={};
function displaySignalSource(source,signal){
 if(!source)return source;
 return state?.virtual_sensors?.items?.find(item=>item.source===source)?.name||sourceWithName(source,source,signal);
}
const physicalSignals=Object.fromEntries(Array.from(el('mqttInputSignal').options,o=>[o.value,o.dataset]));
function ruleLimits(source,signal){
 if(signal==='distance.mm'&&source.startsWith('VL53L0X@'))return {min:30,max:2000,unit:'mm'};
 if(source.startsWith('mqtt/'))return physicalSignals[signal];
 return null;
}
const vaporPressureQuantities=['climate.saturation_vapor_pressure_kpa','climate.vapor_pressure_kpa'];
const leafVpdQuantities=['climate.leaf_vpd_kpa','climate.leaf_vpd_estimated_kpa'];
const namedRuleQuantities=[airVpdQuantity,'climate.dew_point_c','climate.wet_bulb_estimated_c',
 'climate.absolute_humidity_g_m3','climate.dew_point_margin_k','climate.co2_difference_ppm',
 'climate.temperature_difference_k','climate.humidity_difference_pp','climate.drying_potential_g_kg',
 'climate.drying_potential_estimated_g_kg',...vaporPressureQuantities,...leafVpdQuantities];
function editorNumber(parent,id,key,...args){
 const input=numberField(parent,id,'',...args);
 input.before(uiFragment(key));
 return input;
}
function editorButton(parent,key,handler){
 return editorCaption(button(parent,'',handler),key);
}
function cooldownSeconds(minutes){
 const seconds=minutes*60,whole=Math.round(seconds);
 if(!Number.isFinite(seconds)||Math.abs(whole-seconds)>1e-9||whole<60||whole>86400)throw editorError('schedPulseError');
 return whole;
}
function refreshSourcePolicy(select){
 for(const option of select.options){
  if(!option.value){option.textContent=uiText('rPrimary');continue;}
  const policy=JSON.parse(option.value);
  option.textContent=policy.sources.join(' / ')+' ('+uiFormat('rQuorum',{n:policy.quorum,diff:deviceNumber(policy.max_spread)})+')';
 }
}
function sensorOptions(allowClimateSignals=false){
 const options=new Map(),fresh=freshSetupStatus();
 const recent=age=>age===undefined||isUint32(age)&&age<10000;
 function add(source,id,unit,location,valid){
  const key=seriesKey({source,signal:id}),available=!!(fresh&&valid);
  const label=uiSignal(id)+' ['+uiUnit(unit)+'] · '+location+(available?'':' · '+uiText('rNoValue'));
  options.set(key,[key,label,available]);
 }
 // Prefer a live local reading. Keep offline choices visible for deliberate configuration.
 for(const sensor of state?.devices||[]){
  if(typeof sensor?.source!=='string'||!sensor.source||!Number.isInteger(sensor.address)||!Number.isInteger(sensor.channel))continue;
  const location=sourceWithName(sensor.source,sensor.type+' · '+(sensor.channel<0?uiText('bus'):'I²C '+sensor.channel)+' · 0x'+sensor.address.toString(16));
  const ready=(sensor.ready===undefined||sensor.ready===true)&&(sensor.valid===undefined||sensor.valid===true)&&
   !sensor.binding_required&&recent(sensor.age_ms);
  for(const reading of sensor.signals||[]){
   if(!reading?.id||!Object.hasOwn(physicalSignals,reading.id))continue;
   const unit=physicalSignals[reading.id].unit;
   add(sensor.source,reading.id,unit,location,ready&&reading.valid===true&&Number.isFinite(reading.value)&&
    (reading.unit===undefined||reading.unit===unit)&&(reading.quality===undefined||reading.quality==='OK')&&recent(reading.age_ms));
  }
  if(allowClimateSignals&&sensor.air_vpd_kpa!==undefined)
   add(sensor.source,airVpdQuantity,'kPa',location,ready&&Number.isFinite(sensor.air_vpd_kpa));
 }
 // Share the Sensors page's checks for pairing, input identity, clock and broker.
 for(const input of state?mqttSensorSignals(state):[]){
  const {source,quantity,unit,valid}=input;
  add(source,quantity,physicalSignals[quantity]?.unit||unit,sourceWithName(source,'MQTT '+source.slice('mqtt/'.length),quantity),valid);
 }
 if(allowClimateSignals){
  for(const item of state?.virtual_sensors?.items||[]){
   if(!item.source)continue;
   const signals=item.signals||[{id:airVpdQuantity,unit:'kPa',quality:'OK',value:item.air_vpd_kpa}];
   for(const signal of signals){
    if(!namedRuleQuantities.includes(signal.id))continue;
    add(item.source,signal.id,signal.unit,item.name+' ('+uiText('rVirtual')+')',
     signal.quality==='OK'&&Number.isFinite(signal.value)&&recent(signal.age_ms));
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
}
function makeSensorEditor(parent,id,p,initial={}){
 const box=document.createElement('fieldset');box.id=id+'_sensor_fields';parent.append(box);const legend=document.createElement('legend');editorCaption(legend,'rTitle');box.append(legend);
 const hint=document.createElement('p');hint.className='sub';editorCaption(hint,'rHint');box.append(hint);
 const analog=['0_10v','pwm'].includes(p?.connection),pulse=!!p?.timed;
 const strategy=editorSelect(box,id+'_demand_policy','rPolicy',[
  ['highest','wHigh'],['lowest','rLow'],['priority','rFirst'],['exclusive','rOnly']
 ],initial.demand_policy||'highest');
 strategy.onchange=markEquipmentDirty;
 const fallback=editorNumber(box,id+'_fallback','rFallback',initial.fallback_percent||0,0,pulse?0:100,analog?1:100);if(pulse){fallback.parentElement.hidden=true;const note=document.createElement('p');note.className='notice';editorCaption(note,'rSafety');box.append(note);}
 const pulseDuration=editorNumber(box,id+'_sensor_pulse','rPulse',(initial.pulse_ms||Math.min(p?.max_runtime_ms||1000,1000))/1000,.001,(p?.max_runtime_ms||10000)/1000,.001);pulseDuration.parentElement.hidden=!pulse;
 const cooldown=editorNumber(box,id+'_sensor_cooldown','rWait',(initial.cooldown_s||3600)/60,1,1440,'any');cooldown.parentElement.hidden=!pulse;
 const rows=document.createElement('div');rows.id=id+'_sensor_rules';box.append(rows);
 function addRule(rule={},originalIndex){if(rows.children.length>=6)return;const row=document.createElement('fieldset');row.className='sensor-rule';if(originalIndex!==undefined)row.dataset.originalRuleIndex=originalIndex;const order=document.createElement('legend');row.append(order);
  const allowClimateSignals=p?.connection==='pwm'||p?.id==='fan_0_10v';
  const {options,selected}=ruleSourceOptions(allowClimateSignals,rule.source?rule.source+'|'+rule.signal:undefined);
  const source=selectField(row,'','',options,selected);source.className='rule-source';source.dataset.climateSignals=allowClimateSignals?'1':'0';
  source.before(uiFragment('rSource'));
  const preview=confirmedRedundancy?.board===state?.cube_id?confirmedRedundancy?.policy:null;
  const policies=[rule.source_policy,preview].filter(Boolean);
  if(policies.length){
   const choices=[['','']];
   for(const policy of policies){
    const key=JSON.stringify(policy);
    if(!choices.some(([value])=>value===key))choices.push([key,'']);
   }
   const selector=selectField(row,'','',choices,rule.source_policy?JSON.stringify(rule.source_policy):'');
  selector.before(uiFragment('rSources'));refreshSourcePolicy(selector);
   selector.className='rule-source-policy';selector.onchange=markEquipmentDirty;
   selector.dataset.board=state.cube_id;
  }
  const direction=editorSelect(row,'','rDirection',[['lower','rDown'],['raise','rUp']],rule.direction||'lower');direction.className='rule-direction';
  const isPressureRule=key=>[airVpdQuantity,...vaporPressureQuantities,...leafVpdQuantities].includes(key.split('|')[1]);
  const signalOf=key=>key.split('|')[1];
  const defaultsFor=key=>isPressureRule(key)?['',.5,.05]:['climate.dew_point_c','climate.wet_bulb_estimated_c','climate.dew_point_margin_k','climate.temperature_difference_k'].includes(signalOf(key))?['',4,.5]:
   signalOf(key)==='climate.humidity_difference_pp'?['',10,2]:
   signalOf(key)==='climate.co2_difference_ppm'?['',400,50]:
   ['climate.absolute_humidity_g_m3','climate.drying_potential_g_kg','climate.drying_potential_estimated_g_kg'].includes(signalOf(key))?['',2,.2]:
   signalOf(key)==='distance.mm'?[300,50,5]:signalOf(key)==='light.uv_index'?['',1,.1]:
   signalOf(key)==='climate.pressure_hpa'?['',10,1]:signalOf(key)==='climate.temperature_c'?[24,4,.5]:
   key.endsWith('humidity_pct')?[65,10,2]:key.endsWith('co2_ppm')?[800,400,50]:key.endsWith('lux')?[10000,5000,500]:['',4,.5];
  const defaults=defaultsFor(selected);
  function field(cls,label,value,step=isPressureRule(selected)?'.01':'.1'){const i=editorInput(row,'',label,value,'number');i.className=cls;i.step=step;i.oninput=markEquipmentDirty;return i;}
  const target=field('rule-target','rTarget',rule.target??defaults[0]);
  const rangeHint=document.createElement('small');
  target.after(rangeHint);
  const limits=document.createElement('details'),limitsTitle=document.createElement('summary');
  editorCaption(limitsTitle,'rLimits');limits.className='rule-limits';limits.open=!wizard;
  limits.append(limitsTitle);row.append(limits);
  const minimum=field('rule-min','rMinimum',rule.minimum??'');
  const maximum=field('rule-max','rMaximum',rule.maximum??'');
  const low=field('rule-below','rBelow',rule.below_percent??'',analog?'1':'100');const high=field('rule-above','rAbove',rule.above_percent??'',analog?'1':'100');low.min=high.min='0';low.max=high.max='100';limits.append(minimum.parentElement,maximum.parentElement,low.parentElement,high.parentElement);
  const more=document.createElement('details'),summary=document.createElement('summary');editorCaption(summary,'rBehavior');more.append(summary);row.append(more);
  const band=field('rule-band','rBand',rule.band??defaults[1]);const hys=field('rule-hysteresis','rHys',rule.hysteresis??defaults[2]);const delay=field('rule-delay','rDelay',rule.delay_s??5,'1');more.append(band.parentElement,hys.parentElement,delay.parentElement);
  let curveFields;
  if(analog&&!pulse){
   const model=editorSelect(row,'','rModel',[
    ['proportional','rProportion'],['curve','rCustom']
   ],rule.curve?'curve':'proportional');
   model.className='rule-demand-model';
   const curve=document.createElement('fieldset'),legend=document.createElement('legend'),help=document.createElement('p');
   editorCaption(legend,'rCurve');
   help.className='sub';
   editorCaption(help,'rCurveHelp');
   curve.append(legend,help);
   row.append(curve);
   curveFields=document.createElement('div');
   curveFields.className='curve-points';
   curve.append(curveFields);
   const deadband=editorNumber(curve,'','rDead',rule.curve_hysteresis??0,0,2e9,'any');
   const slew=editorNumber(curve,'','rSlew',rule.curve_slew_pct_s??0,0,100,'any');
   deadband.className='curve-hysteresis';
   slew.className='curve-slew';
   deadband.oninput=slew.oninput=markEquipmentDirty;
   const optional=document.createElement('p');optional.className='sub';
   editorCaption(optional,'rOff');
   curve.append(optional);
   function renumberPoints(){
    const points=[...curveFields.children];
    points.forEach((point,index)=>{
     uiNote(point.querySelector('legend'),'rPoint',{n:index+1});
     point.querySelector('button').hidden=points.length<=2;
    });
    addPoint.disabled=points.length>=6;
   }
   function pointRow(initial={}){
    const point=document.createElement('fieldset'),name=document.createElement('legend');
    point.className='curve-point';
    point.append(name);
    const input=editorNumber(point,'','rReading',initial.input??'',-1e9,1e9,'any');
    const percent=editorNumber(point,'','schedPower',initial.percent??'',0,100,1);
    input.className='curve-input';
    percent.className='curve-percent';
    input.oninput=percent.oninput=markEquipmentDirty;
    editorButton(point,'rRemovePoint',()=>{
     if(curveFields.children.length>2){point.remove();renumberPoints();markEquipmentDirty();}
    });
    curveFields.append(point);
    renumberPoints();
   }
   const addPoint=editorButton(curve,'rAddPoint',()=>{
    if(curveFields.children.length<6){pointRow();markEquipmentDirty();}
   });
   for(const point of rule.curve||[{},{}])pointRow(point);
   function demandModel(){
    const custom=model.value==='curve';
    curve.hidden=custom?false:true;
    direction.parentElement.hidden=custom;
    band.parentElement.hidden=custom;
   }
   model.onchange=()=>{demandModel();markEquipmentDirty();};
   demandModel();
  }
  function updateLimits(){
   const limits=ruleLimits(...source.value.split('|'));
   for(const input of [target,minimum,maximum]){
    if(limits){input.min=limits.min;input.max=limits.max;}
    else{input.removeAttribute('min');input.removeAttribute('max');}
   }
   rangeHint.hidden=!limits;
   if(limits)uiNote(rangeHint,'rSensorBounds',{min:limits.min,max:limits.max,unit:uiUnit(limits.unit)});
  }
  updateLimits();
  let previousQuantity=signalOf(selected);
  source.onchange=()=>{
   const nextQuantity=signalOf(source.value);
   if(nextQuantity!==previousQuantity){
    const [,defaultBand,defaultHysteresis]=defaultsFor(source.value);
    for(const input of [target,minimum,maximum,band,hys])input.step=isPressureRule(source.value)?'.01':'.1';
    for(const input of [target,minimum,maximum,low,high])input.value='';
    band.value=defaultBand;
    hys.value=defaultHysteresis;
    const policy=row.querySelector('.rule-source-policy');
    if(policy)policy.value='';
    if(curveFields){
     for(const input of curveFields.querySelectorAll('.curve-input'))input.value='';
     row.querySelector('.curve-hysteresis').value='0';
    }
   }
   updateLimits();
   previousQuantity=nextQuantity;
   markEquipmentDirty();
  };
  direction.onchange=markEquipmentDirty;
  const actions=document.createElement('div');actions.className='actions';editorButton(actions,'rRaise',()=>{if(row.previousElementSibling)rows.insertBefore(row,row.previousElementSibling);renumber();markEquipmentDirty();});editorButton(actions,'rLower',()=>{if(row.nextElementSibling)rows.insertBefore(row.nextElementSibling,row);renumber();markEquipmentDirty();});editorButton(actions,'rRemove',()=>{row.remove();renumber();markEquipmentDirty();});row.append(actions);rows.append(row);renumber();
 }
 function renumber(){[...rows.children].forEach((r,i)=>uiNote(r.querySelector('legend'),'rPriority',{n:i+1}));add.disabled=rows.children.length>=6;}
 const add=editorButton(box,'rAdd',()=>{addRule();markEquipmentDirty();});add.id=id+'_sensor_add';for(const [index,rule] of (initial.rules||[]).entries())addRule(rule,index);
 for(const input of [fallback,pulseDuration,cooldown])input.oninput=markEquipmentDirty;
 return {box,read(){const config={fallback_percent:pulse?0:Number(fallback.value),rules:[]};if(strategy.value!=='highest')config.demand_policy=strategy.value;if((!pulse&&!fallback.value)||!Number.isInteger(config.fallback_percent)||config.fallback_percent<0||config.fallback_percent>100||(!analog&&![0,100].includes(config.fallback_percent)))throw editorError('rInvalidFallback');
  if(pulse){config.pulse_ms=pulseMilliseconds(pulseDuration,p.max_runtime_ms,'schedPulseError');config.cooldown_s=cooldownSeconds(cooldown.valueAsNumber);}
  for(const row of rows.children){const get=c=>row.querySelector('.rule-'+c).value,key=get('source').split('|');if(key.length!==2||!key[0])throw editorError('rInvalidReading');const r={source:key[0],signal:key[1],direction:get('direction'),target:Number(get('target')),band:Number(get('band')),hysteresis:Number(get('hysteresis')),delay_s:Number(get('delay'))};
   if(['target','band','hysteresis','delay'].some(k=>get(k)==='')||!Number.isFinite(r.target)||!Number.isFinite(r.band)||r.band<=0||!Number.isFinite(r.hysteresis)||r.hysteresis<0||r.hysteresis>r.band||!Number.isInteger(r.delay_s)||r.delay_s<0||r.delay_s>300)throw editorError('rInvalidTarget');
   for(const [field,key] of [['min','minimum'],['max','maximum'],['below','below_percent'],['above','above_percent']])if(get(field)!==''){r[key]=Number(get(field));if(!Number.isFinite(r[key]))throw editorError('rInvalidLimit');}
   if((r.minimum!==undefined&&r.minimum>=r.target)||(r.maximum!==undefined&&r.maximum<=r.target)||(r.minimum!==undefined&&r.maximum!==undefined&&r.hysteresis>=r.maximum-r.minimum))throw editorError('rInvalidRange');
   for(const [action,limit] of [['below_percent','minimum'],['above_percent','maximum']])if(r[action]!==undefined&&(r[limit]===undefined||!Number.isInteger(r[action])||r[action]<0||r[action]>100||(!analog&&![0,100].includes(r[action]))))throw editorError('rInvalidAction');
   if(row.querySelector('.rule-demand-model')?.value==='curve'){
    r.curve=[...row.querySelectorAll('.curve-point')].map(point=>{
     const input=point.querySelector('.curve-input'),percent=point.querySelector('.curve-percent');
     if(!input.value||!percent.value||!input.validity.valid||!percent.validity.valid){
      throw editorError('rInvalidPoint');
     }
     return {input:input.valueAsNumber,percent:percent.valueAsNumber};
    });
    const rising=r.curve[0].percent<=r.curve.at(-1).percent;
    if(r.curve.some((point,index)=>{
     if(index===0)return false;
     const previous=r.curve[index-1];
     return point.input<=previous.input||(rising?point.percent<previous.percent:point.percent>previous.percent);
    }))throw editorError('rInvalidCurve');
    const deadband=row.querySelector('.curve-hysteresis'),slew=row.querySelector('.curve-slew');
    const span=r.curve.at(-1).input-r.curve[0].input;
    if(!deadband.validity.valid||deadband.valueAsNumber>span||!slew.validity.valid){
     throw editorError('rInvalidCurveLimits');
    }
    if(deadband.valueAsNumber>0)r.curve_hysteresis=deadband.valueAsNumber;
    if(slew.valueAsNumber>0)r.curve_slew_pct_s=slew.valueAsNumber;
   }
   const bounds=ruleLimits(r.source,r.signal);
   if(bounds&&[r.target,r.minimum,r.maximum,...(r.curve||[]).map(point=>point.input)]
     .some(value=>value!==undefined&&(value<bounds.min||value>bounds.max))){
    throw editorError('rSensorBounds',{min:bounds.min,max:bounds.max,unit:uiUnit(bounds.unit)});
   }
   const selection=row.querySelector('.rule-source-policy');
   if(selection?.value){
    const assigned=JSON.parse(selection.value);
    if(selection.dataset.board!==state?.cube_id)throw editorError('rInvalidSource');
    if(assigned.sources[0]!==r.source||assigned.signal!==r.signal)throw editorError('rInvalidPolicy');
    r.source_policy=assigned;
   }
   config.rules.push(r);
  }
  if(!config.rules.length)throw editorError('rInvalidEmpty');
  if(initial.condition){
   if(config.rules.length!==initial.rules.length||config.rules.some((rule,index)=>
     Number(rows.children[index].dataset.originalRuleIndex)!==index||
     rule.source!==initial.rules[index].source||rule.signal!==initial.rules[index].signal)){
    throw editorError('rInvalidOrder');
   }
   config.condition=initial.condition;
  }
  return config;
 }};
}
function makeOperationEditor(parent,id,p,old={}){
 const fan=p?.id?.startsWith('fan_')||p?.connection==='pwm';
 const initial=old.mode==='automatic'?'automatic':old.plan?.enabled?'scheduled':'manual';
 const role=editorSelect(parent,id+'_role','edFanRole',[['circulation','edCirculation'],['intake','edIntake'],['exhaust','edExhaust']],old.fan_role||'circulation');role.parentElement.hidden=!fan;role.onchange=markEquipmentDirty;
 const led=p?.connection==='led_pwm_12v';
 const newLight=!old.profile&&p?.id?.startsWith('light_')&&!led;
 const modes=[['manual','edManual']];
 if(!led)modes.push(['scheduled',newLight?'wSchedule':'edScheduled'],['automatic','edAutomatic']);
 if(newLight)modes.unshift(['','wPickMode']);
 const mode=editorSelect(parent,id+'_mode','edMode',modes,newLight?'':initial);
 mode.parentElement.classList.add('mode-field');role.parentElement.classList.add('operation-details');
 const modeHint=document.createElement('p');modeHint.className='sub mode-hint';mode.parentElement.after(modeHint);
 const modeHelp={'':'wModePrompt',manual:led?'edLedHelp':'edManualHelp',scheduled:'edScheduledHelp',automatic:'edAutomaticHelp'};
 const plan=makePlanEditor(parent,id,p,old.plan||{});plan.classList.add('operation-details');el(id+'_plan_enabled').parentElement.hidden=true;
 const sensors=makeSensorEditor(parent,id,p,old.automation||{});sensors.box.classList.add('operation-details');
 let clockLoss;
 if(p&&!p.timed){
  const label=document.createElement('label'),hint=document.createElement('small');
  clockLoss=document.createElement('input');
  clockLoss.type='checkbox';clockLoss.id=id+'_continue_on_clock_loss';clockLoss.style.width='auto';
  clockLoss.checked=old.continue_on_clock_loss===true;clockLoss.onchange=markEquipmentDirty;
  hint.id=clockLoss.id+'_hint';
  editorCaption(hint,'edClockHelp');
  clockLoss.setAttribute('aria-describedby',hint.id);
  label.append(clockLoss,' ',uiFragment('edClock'));sensors.box.append(label,hint);
 }
 function update(){editorCaption(modeHint,modeHelp[mode.value]);plan.hidden=mode.value!=='scheduled'||!p;sensors.box.hidden=mode.value!=='automatic'||!p;const enabled=el(id+'_plan_enabled');if(mode.value==='scheduled'&&!enabled.checked){enabled.checked=true;enabled.onchange();}else if(mode.value!=='scheduled')enabled.checked=false;}
 mode.onchange=()=>{update();markEquipmentDirty();};update();
 return {read(){
  const selected=mode.value;
  if(!selected)throw editorError('wPickMode');
  const row={mode:selected,...(fan?{fan_role:role.value}:{}),plan:selected==='scheduled'?readPlan(id,p):{...(old.plan||{slots:[]}),enabled:false},...(selected==='automatic'?{automation:sensors.read()}:old.automation?{automation:old.automation}:{})};
  if(selected==='automatic'&&clockLoss?.checked)row.continue_on_clock_loss=true;
  return row;
 }};
}
function buildEquipmentEditor(d){if(!d)return;operationEditors={};el('equipmentEditor').replaceChildren();const group=document.createElement('fieldset');group.id='portEditorFields';el('equipmentEditor').append(group);
 for(const c of orderedPorts(d)){
  const old=d.equipment.find(v=>v.output===c.id)||{},id='port_'+c.id;
  const {toggle,fields}=portShell(c.id,()=>portLabel(c,uiText('edOutput')),
   ()=>c.id+' · '+uiText(c.kind==='dc_switch'?'edFixed':'edControl'),!!old.profile);
  group.append(fields.parentElement);
  const labels={light_switch:'edLight',light_pwm_12v:'edLedPwm',light_0_10v:'edDim',pump:'edPump',valve_pulse:'edValve',
   fan_switch:'edFan',fan_0_10v:'edAnalogFan',switch:'edSwitch'};
  const compatible=d.device_catalog.filter(p=>supportsProfile(p,c));
  const profile=selectField(fields,id+'_profile','',[['',''],...compatible.map(p=>[p.id,p.label])],old.profile||'');
  profile.before(uiFragment('edType'));
  editorCaption(profile.options[0],'edChoose');
  for(const option of profile.options)if(Object.hasOwn(labels,option.value))editorCaption(option,labels[option.value]);
  const name=editorInput(fields,id+'_name','edName',old.name||'');name.maxLength=39;
  profile.parentElement.classList.add('identity-field');name.parentElement.classList.add('identity-field');
  if(old.power_output)profile.disabled=true;
  const runtime=editorInput(fields,id+'_runtime','schedMax',(old.max_runtime_ms||10000)/1000,'number');runtime.min='.001';runtime.max='10';runtime.step='.001';runtime.parentElement.classList.add('identity-field');
  const daily=editorInput(fields,id+'_daily_runtime','schedBudget',old.max_daily_runtime_ms==null?'':old.max_daily_runtime_ms/1000,'number');daily.min='.001';daily.max='86400';daily.step='.001';daily.parentElement.classList.add('identity-field');
  const operation=document.createElement('div');operation.className='operation';fields.append(operation);const protection=document.createElement('p');protection.id=id+'_protection';protection.className='notice protection';fields.append(protection);
  function selected(){return compatible.find(p=>p.id===profile.value);}
  function controls(value){operation.replaceChildren();operationEditors[id]=makeOperationEditor(operation,id,selected(),value);}
  controls(old);
  function update(){const p=selected();fields.hidden=!toggle.checked;daily.parentElement.hidden=runtime.parentElement.hidden=!p?.timed;runtime.max=(p?.max_runtime_ms||10000)/1000;translatedNote(protection,()=>protectionSummary(p));refreshPortUse();}
  toggle.onchange=()=>{if(toggle.checked&&!name.value)name.value=selected()?.label||'';update();markEquipmentDirty();};
  profile.onchange=()=>{if(!name.value)name.value=profile.selectedOptions[0]?.textContent||'';controls({});update();markEquipmentDirty();};
  name.oninput=runtime.oninput=daily.oninput=markEquipmentDirty;update();
 }
 for(let n=1;n<=2;n++){const old=d.fan_ports?.[n-1]||{enabled:false,name:'Lüfter '+n},id='port_FAN'+n,{toggle,fields}=portShell('FAN'+n,()=>uiFormat('edPwm',{n}),()=>uiText('edTacho'),old.enabled);group.append(fields.parentElement);const name=inputField(fields,id+'_name','Name',old.name);name.maxLength=39;name.parentElement.classList.add('identity-field');name.oninput=markEquipmentDirty;const operation=document.createElement('div');operation.className='operation';fields.append(operation);operationEditors[id]=makeOperationEditor(operation,id,{id:'fan_pwm',connection:'pwm',timed:false},old);toggle.onchange=()=>{fields.hidden=!toggle.checked;markEquipmentDirty();};}
 equipmentBoot=d.boot_session_id;equipmentStale=false;equipmentRevision=d.equipment_revision;equipmentDirty=false;
 uiNote('assignmentHelp','edPause');refreshPortUse();gateControls();filterConnectorEditor();}
function refreshPortUse(){
 if(!state)return;
 const claims=new Map();
 for(const e of state.equipment){
  if(e.power_output&&el('port_'+e.output+'_active')?.checked)claims.set(e.power_output,e);
 }
 for(const c of orderedPorts(state).filter(c=>c.kind==='dc_switch')){
  const id='port_'+c.id,active=el(id+'_active');
  if(!active)continue;
  const owner=claims.get(c.id),info=el(id+'_linked');
  active.disabled=!!owner;
  if(owner)uiNote(info,'edOwner',{name:owner.name});
  info.hidden=!owner;
  el(id+'_fields').hidden=!!owner||!active.checked;
 }
}
function conditionUsesCalendar(condition){
 return condition?.op==='time_window'||condition?.op==='date_range'||
  (Array.isArray(condition?.args)&&condition.args.some(conditionUsesCalendar));
}
function equipmentPayload(){
 const active=orderedPorts(state).filter(c=>el('port_'+c.id+'_active').checked&&!el('port_'+c.id+'_active').disabled),kept=state.equipment.filter(e=>active.some(c=>c.id===e.output)),used=new Set(kept.map(e=>e.id)),free=['dev1','dev2','dev3','dev4','dev5'].filter(id=>!used.has(id)),equipment=[],fan_ports=[];
 for(const c of active){const id='port_'+c.id,profile=state.device_catalog.find(p=>p.id===el(id+'_profile').value);if(!profile)throw editorError('edMissing',{port:mapPortName(c.id)});const name=el(id+'_name').value;if(!name.trim()||new TextEncoder().encode(name).length>39)throw editorError('edInvalid');
   const row={id:kept.find(e=>e.output===c.id)?.id||free.shift(),name,profile:profile.id,output:c.id,...operationEditors[id].read()};if(c.kind==='dc_switch')row.voltage=c.supply_voltage;
   if(profile.timed){
    row.max_runtime_ms=pulseMilliseconds(el(id+'_runtime'),profile.max_runtime_ms,'schedMaxError');
    if(!row.plan.enabled){
     row.plan=JSON.parse(JSON.stringify(row.plan));
     for(const slot of row.plan.slots)slot.runtime_ms=Math.min(slot.runtime_ms,row.max_runtime_ms);
     if(row.plan.interval)row.plan.interval.runtime_ms=Math.min(row.plan.interval.runtime_ms,row.max_runtime_ms);
    }
    if(row.mode!=='automatic'&&row.automation?.pulse_ms>row.max_runtime_ms)row.automation={...row.automation,pulse_ms:row.max_runtime_ms};
    if(row.plan.slots.some(s=>s.runtime_ms>row.max_runtime_ms)||row.plan.interval?.runtime_ms>row.max_runtime_ms||
       row.automation?.pulse_ms>row.max_runtime_ms)throw editorError('schedExcess');
    const daily=el(id+'_daily_runtime');
    if(daily.value!==''||daily.validity.badInput)row.max_daily_runtime_ms=pulseMilliseconds(daily,86400000,'schedDailyLimit');
   }
   const existing=kept.find(e=>e.output===c.id);
   if(row.mode==='automatic'&&existing?.profile===row.profile&&validEquipmentZone(existing))row.zone=existing.zone;
   if(existing?.power_output){row.power_output=existing.power_output;row.power_voltage=existing.power_voltage;}
   equipment.push(row);
  }
  for(let n=1;n<=2;n++){const id='port_FAN'+n,enabled=el(id+'_active').checked,name=el(id+'_name').value||'Lüfter '+n;if(new TextEncoder().encode(name).length>39||!name.trim())throw editorError('edInvalidFan');fan_ports.push({enabled,name,...(enabled?operationEditors[id].read():{mode:'manual',fan_role:el(id+'_role').value,plan:{enabled:false,slots:[]}})});}
 for(const [i,fan] of fan_ports.entries()){
  const current=state.fan_ports[i];
  if(fan.enabled&&fan.mode==='automatic'&&validEquipmentZone(current,true))fan.zone=current.zone;
 }
 const payload={cmd:'configure_equipment',expected_revision:equipmentRevision,equipment,fan_ports,start_plans:false};
 if(wizard?.step==='review'&&!wizard.removing)wizard.applyCondition?.(payload);
 if([...equipment,...fan_ports].some(row=>row.continue_on_clock_loss&&conditionUsesCalendar(row.automation?.condition))){
   throw editorError('edCalendar');
 }
 if(new TextEncoder().encode(JSON.stringify(payload)).length>12288)throw editorError('edSize');
 return payload;
}
async function submitEquipment(request,context){
 const restore=request.cmd==='restore_equipment';
 pendingEquipment={request,restore,cube:context.cube,boot:context.boot,expected:request.expected_revision,
  dependency:request.expected_dependency_revision,wizard:!restore&&!!wizard,
  payload:restore?request.backup.configuration:request};
 if(await send(request))return;
 if(lastCommandUncertain)pendingEquipment.uncertain=true;
 else{pendingEquipment=null;await refresh();}
}
async function saveEquipment(){
 if(!connected||!state?.settings_ok||busy||pendingEquipment||equipmentSaving||equipmentConflict(state))return;
 if(wizard?.entry==='choose'&&!matchingPorts().includes(wizard.id)){
  uiNote('wizardError','wNoMatch');return;
 }
 let payload;
 try{payload=equipmentPayload();}catch(e){showEditorError(wizard?'wizardError':'message',e);return;}
 equipmentSaving=true;gateControls();
 try{
  if(!confirmedPause(state)&&!await send({cmd:'set_rest_mode',enabled:true}))return;
  if(!connected||equipmentConflict(state)||state.equipment_revision!==payload.expected_revision)return;
  if(wizard?.entry==='choose'&&!matchingPorts().includes(wizard.id)){
   uiNote('wizardError','wNoMatch');return;
  }
  if(!confirmedPause(state))return uiNote('message','edPauseFailed');
  await submitEquipment(payload,{cube:controlCore,boot:equipmentBoot});
 }finally{equipmentSaving=false;gateControls();}
}
