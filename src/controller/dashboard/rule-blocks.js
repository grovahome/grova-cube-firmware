// One output per draft. Test readings only live in the editor and never enter the payload.
const blockLabels={
 title:['Regel aus Bausteinen','Build a rule with blocks'],
 classic:['Einzelregeln und Kennlinien','Individual rules and curves'],
 hint:['Ziehe die Bausteine am Griff oder nutze die Pfeile. Änderungen wirken erst nach Prüfen, Speichern und Freigabe.',
  'Drag the handles or use the arrows. Changes take effect only after review, save and release.'],
 replace:['Beim Speichern ersetzt du die bisherigen Sensorregeln dieses Geräts. Abbrechen behält die bisherige Konfiguration.',
  'Saving replaces this device’s previous sensor rules. Cancel to keep the existing configuration.'],
 change:['Die bisherige Regel für dieses Gerät beim Speichern ersetzen?',
  'Replace the existing rule for this device on save?'],
 if:['Wenn','If'],and:['UND','AND'],or:['ODER','OR'],
 then:['Dann','Then'],otherwise:['Sonst','Else'],fallback:['Bei Sensorausfall','Sensor unavailable'],
 add:['+ Bedingung','+ Condition'],move:['Verschieben','Move'],up:['Nach oben','Move up'],down:['Nach unten','Move down'],
 remove:['Entfernen','Remove'],threshold:['Schwelle','Threshold'],source:['Messwert','Reading'],op:['Vergleich','Compare'],
 live:['Live-Simulation','Live simulation'],test:['Testwert','Test value'],reset:['Live-Werte verwenden','Use live readings'],
 preview:['Simulation mit Testwerten','Simulation with test readings'],
 help:['Ein Testwert ersetzt hier den Live-Wert desselben Sensors. Zum Zurücksetzen Feld leeren. Kein Ausgang wird geschaltet.',
  'A test value replaces the live reading for the same sensor here. Clear the field to reset it. No output is switched.'],
 missing:['Messwert fehlt','Reading missing'],unavailable:['Keine aktuellen Daten vom Controller.','No fresh data from the controller.'],
 yes:['Erfüllt','True'],no:['Nicht erfüllt','False'],
 impossible:['Widerspruch. Bei diesen Schwellen kann „Dann“ nie eintreten.','Conflict. These thresholds can never trigger “Then”.'],
 always:['Widerspruch. Bei diesen Schwellen kann „Sonst“ nie eintreten.','Conflict. These thresholds can never trigger “Else”.'],
 duplicate:['Doppelte Bedingung. Entferne einen Baustein oder ändere die Schwelle.','Duplicate condition. Remove a block or change its threshold.'],
 same:['„Dann“ und „Sonst“ sind gleich. Wähle unterschiedliche Aktionen.','“Then” and “Else” match. Choose different actions.'],
 invalid:['Prüfe Messwert, Schwelle und Leistungsbereich.','Check reading, threshold and output range.'],
 testInvalid:['Testwert außerhalb des Messbereichs.','Test value outside the measurement range.']
};
function blockText(key){return localizedCaption(blockLabels,key,uiLanguage);}
const blockOperators={gt:'>',ge:'≥',lt:'<',le:'≤'};
function blockRange(source,signal){
 const physical=ruleInputLimits(source,signal)||physicalSignals[signal];
 if(physical)return physical;
 // Same limits as validClimateLimits() on the controller.
 const limits={
  'climate.dew_point_c':[-40,60],'climate.wet_bulb_estimated_c':[-40,60],
  'climate.dew_point_margin_k':[-100,100],'climate.temperature_difference_k':[-100,100],
  'climate.humidity_difference_pp':[-100,100],'climate.co2_difference_ppm':[-40000,40000],
  'climate.absolute_humidity_g_m3':[0,131],'climate.drying_potential_g_kg':[-2000,2000],
  'climate.drying_potential_estimated_g_kg':[-2000,2000]
 };
 const [min,max]=vaporPressureQuantities.includes(signal)?[0,21]:leafVpdQuantities.includes(signal)?[-21,21]:
  limits[signal]||[-1e9,1e9];
 return {min,max,unit:profileRuleUnit({source,signal})};
}
function liveBlockValue(key){
 const [source,signal]=key.split('|');
 if(!freshSetupStatus()||!source)return;
 if(Object.hasOwn(physicalSignals,signal))return assistantReading(source,signal)?.value;
 const sensor=state.devices.find(item=>item.source===source);
 if(sensor&&signal===airVpdQuantity&&deviceAvailable(sensor))return sensor.air_vpd_kpa;
 const virtual=state.virtual_sensors?.items?.find(item=>item.source===source);
 const reading=virtual?.signals?.find(item=>item.id===signal);
 if(reading?.quality==='OK'&&measurementCurrent(reading.age_ms))return reading.value;
 if(!virtual?.signals&&signal===airVpdQuantity)return virtual?.air_vpd_kpa;
}
// For AND, intersect all accepted intervals per source. For OR, do the same
// with their complements: an empty intersection makes ELSE unreachable.
function blockConflict(blocks,join){
 const bounds=new Map(),seen=new Set();
 let variable=false;
 for(const {source,signal,op,value} of blocks){
  const key=source+'|'+signal,signature=key+'|'+op+'|'+Math.fround(value);
  if(seen.has(signature))return 'duplicate';
  seen.add(signature);
  const {min,max}=blockRange(source,signal);
  const range=bounds.get(key)||{min,max};
  const lower=(op==='gt'||op==='ge')===(join==='and');
  const exclusive=(op==='gt'||op==='lt')===(join==='and');
  const target=Math.fround(value);
  // Compare intervals at the controller's relative tolerance.
  const tolerance=1e-6*Math.max(1,Math.abs(target));
  const threshold=target+(op==='gt'||op==='le'?tolerance:-tolerance);
  variable||=lower?threshold>min||threshold===min&&exclusive:threshold<max||threshold===max&&exclusive;
  if(lower&&threshold>=range.min){
   range.openMin=exclusive||threshold===range.min&&range.openMin;
   range.min=threshold;
  }
  if(!lower&&threshold<=range.max){
   range.openMax=exclusive||threshold===range.max&&range.openMax;
   range.max=threshold;
  }
  if(range.min>range.max||range.min===range.max&&(range.openMin||range.openMax))return join==='and'?'impossible':'always';
  bounds.set(key,range);
 }
 if(!variable)return join==='and'?'always':'impossible';
}
function blockConfiguration({blocks,join,thenPercent,elsePercent,fallbackPercent}){
 const rules=blocks.map(({source,signal,op,value})=>({source,signal,target:value,
  direction:op==='gt'||op==='ge'?'lower':'raise',band:1,hysteresis:0,delay_s:0}));
 const args=blocks.map(({op},rule)=>({op,rule,right_target_rule:rule}));
 return {rules,demand_policy:'branches',then_percent:thenPercent,else_percent:elsePercent,
  fallback_percent:fallbackPercent,condition:args.length===1?args[0]:{op:join,args}};
}
function storedBlockDraft(config){
 const group=config.condition;
 const clauses=config.rules.length===1?[group]:group.args;
 const blocks=clauses.map(({op,rule})=>{
  const {source,signal,target}=config.rules[rule];
  return {source,signal,op,value:target};
 });
 return {blocks,join:group.op==='or'?'or':'and',thenPercent:config.then_percent,
  elsePercent:config.else_percent,fallbackPercent:config.fallback_percent};
}
function blockStatement(config,index){
 const {blocks}=storedBlockDraft(config),block=blocks[index];
 const unit=blockRange(block.source,block.signal).unit;
 const text=block.value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:15});
 return uiSignal(block.signal)+' '+blockOperators[block.op]+' '+text+(unit?' '+uiUnit(unit):'');
}
function blockSummary(device,profile){
 const config=device.automation;
 const level=percent=>demandText(percent,device,profile);
 return [blockText('then')+' '+level(config.then_percent),blockText('otherwise')+' '+level(config.else_percent)].join(' · ');
}
function openRuleBlocks(port,suggestion){
 if(!canConfigure||!state)return false;
 const previous=wizard;
 if(!/^FAN[12]$/.test(port)){
  const device=portDevice(port);
  if(!device||device.output!==port||device.profile==='light_pwm_12v'||setupProfile(device.profile)?.timed)return false;
 }
 startWizard(port);
 if(!wizard||wizard===previous||wizard.id!==port)return false;
 const id='port_'+port,editor=operationEditors[id];
 if(!editor.blocks)return false;
 const mode=el(id+'_mode');
 mode.value='automatic';
 mode.onchange();
 if(!editor.blocks.open(suggestion))return false;
 wizard.step='details';
 renderWizard();
 return true;
}
function refreshRuleBlocks(){
 for(const panel of document.querySelectorAll('.rule-blocks:not([hidden])'))panel.refreshBlocks();
}
function makeRuleBlocks(box,id,profile,initial){
 if(!profile||profile.timed||profile.connection==='led_pwm_12v')return;
 const analog=['0_10v','pwm'].includes(profile.connection);
 const climate=profile.connection==='pwm'||profile.id==='fan_0_10v';
 const classic=document.createElement('div');
 classic.append(...[...box.children].slice(1));
 const switcher=button(box,'',()=>{if(panel.hidden){if(open())markEquipmentDirty();}else close();});
 switcher.className='block-switch';
 const panel=document.createElement('div');
 panel.className='rule-blocks';panel.hidden=true;panel.id=id+'_blocks';
 box.append(classic,panel);
 const stored=initial.demand_policy==='branches';
 let read,refresh;
 function show(active){
  panel.hidden=!active;classic.hidden=active;
  switcher.setAttribute('aria-expanded',String(active));
  switcher.setAttribute('aria-controls',panel.id);
  translatedNote(switcher,()=>blockText(active?'classic':'title'));
 }
 function open(suggestion){
  if(wizard&&'port_'+wizard.id===id&&wizard.conditionDraft?.value&&!discardDraftCondition())return false;
  const replace=!!(initial.rules?.length&&(!stored||suggestion));
  if(!read||suggestion){
   panel.replaceChildren();
   ({read,refresh}=buildRuleBlocks(panel,analog,climate,suggestion||(stored?storedBlockDraft(initial):{}),replace));
  }
  show(true);
  refresh();
  return true;
 }
 function close(){
  if(stored&&!confirm(blockText('change')))return;
  show(false);
  markEquipmentDirty();
 }
 panel.refreshBlocks=()=>{if(!panel.hidden)refresh();};
 if(stored)open();else show(false);
 return {open,read:()=>panel.hidden?null:read()};
}
function buildRuleBlocks(panel,analog,climate,draft,replace){
 function element(parent,tag,cls,key){
  const node=document.createElement(tag);
  node.className=cls;
  if(key)translatedNote(node,()=>blockText(key));
  parent.append(node);
  return node;
 }
 function action(parent,key,handler){
  const node=button(parent,'',handler);
  translatedNote(node,()=>blockText(key));
  return node;
 }
 function caption(control,key,suffix=''){
  const label=document.createElement('span');
  translatedNote(label,()=>blockText(key)+suffix);
  control.before(label);
 }
 const heading=element(panel,'div','block-heading');
 element(heading,'strong','','title');
 const join=selectField(heading,'','',[['and',''],['or','']],draft.join||'and');
 join.className='block-join';
 join.dataset.uiNote='';
 join.translateNote=()=>{
  join.setAttribute('aria-label',blockText('and')+' / '+blockText('or'));
  for(const item of join.options)item.textContent=blockText(item.value);
 };
 join.translateNote();
 join.onchange=changed;
 if(replace)element(panel,'p','notice','replace');
 element(panel,'p','sub','hint');
 const list=element(panel,'div','block-stack');
 const add=action(panel,'add',()=>{
  if(list.children.length>=6)return;
  addRow();changed();
  list.lastElementChild.source.focus();
 });
 add.className='block-add';
 const output=element(panel,'div','block-output');
 const levels=[['then',draft.thenPercent??(analog?80:100)],['otherwise',draft.elsePercent??0],['fallback',draft.fallbackPercent??0]]
  .map(([key,percent])=>{
   const field=analog?numberField(output,'','',percent,0,100):
    selectField(output,'','',[['0',''],['100','']],String(percent));
   if(!analog){
    editorCaption(field.options[0],'simOff');
    editorCaption(field.options[1],'simOn');
   }
   caption(field,key,analog?' (%)':'');
   field.className='block-'+key;
   field.required=true;
   if(analog)field.oninput=changed;else field.onchange=changed;
   return field;
  });
 const stale=element(panel,'p','notice','unavailable');
 const conflict=element(panel,'p','block-conflict');
 conflict.setAttribute('role','alert');
 const preview=element(panel,'div','block-result');
 preview.setAttribute('role','status');
 const description=element(preview,'strong','');
 const result=element(preview,'output','');
 const meter=element(preview,'meter','');
 meter.min=0;meter.max=100;
 meter.setAttribute('aria-hidden','true');
 element(panel,'p','sub','help');
 const reset=action(panel,'reset',()=>{
  for(const row of list.children)row.test.value='';
  refresh();
 });
 reset.className='block-reset';
 function changed(){
  const error=el('wizardError');
  if(wizard?.step==='details'&&conflict.textContent&&error.textContent===conflict.textContent)error.textContent='';
  markEquipmentDirty();
  refresh();
 }
 function move(row,other){
  if(!other||row===other)return;
  if(row.compareDocumentPosition(other)&Node.DOCUMENT_POSITION_FOLLOWING)other.after(row);
  else other.before(row);
  changed();
  row.grip.focus();
 }
 function addRow(block={}){
  const row=element(list,'section','block-input');
  const top=element(row,'div','block-tools');
  const grip=button(top,'⠿',()=>{});
  grip.className='block-grip';row.grip=grip;
  const number=element(top,'strong','');
  const reading=element(top,'small','block-reading');
  const up=button(top,'↑',()=>move(row,row.previousElementSibling));
  const down=button(top,'↓',()=>move(row,row.nextElementSibling));
  const remove=button(top,'×',()=>{
   const next=row.nextElementSibling||row.previousElementSibling;
   if(next){row.remove();changed();next.grip.focus();}
  });
  row.buttons={move:grip,up,down,remove};
  grip.onkeydown=e=>{
   if(e.key==='ArrowDown'||e.key==='ArrowUp'){
    e.preventDefault();
    move(row,e.key==='ArrowDown'?row.nextElementSibling:row.previousElementSibling);
   }
  };
  // Pointer capture works with mouse, pen and touch. Only the handle intercepts scrolling.
  grip.onpointerdown=e=>{
   if(!e.isPrimary||e.button!==0)return;
   grip.setPointerCapture(e.pointerId);
   row.classList.add('block-dragging');
  };
  function destination(e){
   return [...list.children].find(item=>{
    const rect=item.getBoundingClientRect();
    return e.clientY>=rect.top&&e.clientY<=rect.bottom;
   });
  }
  grip.onpointermove=e=>{
   if(!grip.hasPointerCapture(e.pointerId))return;
   const target=destination(e);
   for(const item of list.children)item.classList.toggle('block-drop',item===target&&item!==row);
  };
  grip.onlostpointercapture=grip.onpointercancel=()=>{
   row.classList.remove('block-dragging');
   for(const item of list.children)item.classList.remove('block-drop');
  };
  grip.onpointerup=e=>{
   if(!grip.hasPointerCapture(e.pointerId))return;
   grip.onlostpointercapture();
   move(row,destination(e));
  };
  const existing=[...list.children].map(node=>node.source?.value);
  const preferred=block.source?block.source+'|'+block.signal:
   sensorOptions(climate).find(([key,,available])=>available&&!existing.includes(key))?.[0];
  const {options,selected}=ruleSourceOptions(climate,preferred);
  const source=selectField(row,'','',options,selected);
  row.source=source;
  source.className='rule-source block-source';source.dataset.climateSignals=climate?'1':'0';
  caption(source,'source');
  row.binding=element(row,'small','block-binding');
  const inputs=element(row,'div','block-fields');
  const operator=selectField(inputs,'','',Object.entries(blockOperators),block.op||'gt');
  operator.className='block-op';
  caption(operator,'op');
  const threshold=numberField(inputs,'','',block.value??ruleDefaults(selected)[0],-1e9,1e9,'any');
  threshold.className='block-value';threshold.required=true;
  const test=numberField(inputs,'','','',-1e9,1e9,'any');
  test.className='block-test';
  row.threshold=threshold;row.operator=operator;row.test=test;
  for(const field of [threshold,test])field.before(document.createElement('span'));
  const hint=element(row,'small','block-verdict');
  operator.onchange=threshold.oninput=changed;
  source.onchange=()=>{
   threshold.value=ruleDefaults(source.value)[0];
   test.value=[...list.children].find(item=>item!==row&&item.source.value===source.value)?.test.value||'';
   changed();
  };
  test.oninput=()=>{
   for(const other of list.children)if(other!==row&&other.source.value===source.value)other.test.value=test.value;
   refresh();
  };
  if(!block.source)test.value=[...list.children].find(item=>item!==row&&item.source.value===source.value)?.test.value||'';
  row.update=(index,total)=>{
   const [key,signal]=source.value.split('|');
   const {min,max,unit}=blockRange(key,signal);
   number.textContent=index?blockText(join.value):blockText('if');
   for(const [name,node] of Object.entries(row.buttons)){
    node.title=blockText(name)+' · '+(index+1);
    node.setAttribute('aria-label',node.title);
   }
   up.disabled=index===0;down.disabled=index===total-1;remove.disabled=total===1;
   for(const [field,label] of [[threshold,'threshold'],[test,'test']]){
    field.min=min;field.max=max;
    const text=blockText(label)+(unit?' ('+uiUnit(unit)+')':'');
    field.previousElementSibling.textContent=text;
   }
   row.binding.textContent=source.selectedOptions[0]?.textContent||'';
   const live=liveBlockValue(source.value);
   reading.textContent=Number.isFinite(live)?uiMeasure(live,unit):blockText('missing');
   test.placeholder=Number.isFinite(live)?String(live):'—';
   const value=test.value?test.valueAsNumber:live;
   const ok=Number.isFinite(value)&&threshold.validity.valid&&test.validity.valid?
    twinCondition({op:operator.value,rule:0,right_target_rule:0},[{target:threshold.valueAsNumber}],[value]):null;
   row.value=Number.isFinite(value)?Math.fround(value):null;
   row.dataset.result=ok===null?'unknown':ok?'yes':'no';
   hint.textContent=!test.validity.valid?blockText('testInvalid'):!threshold.validity.valid?blockText('invalid'):
    ok===null?blockText('missing'):blockText(ok?'yes':'no');
   if(source.value&&(!test.validity.valid||!threshold.validity.valid)&&max<1e9){
    hint.textContent+=' '+deviceNumber(min)+' – '+deviceNumber(max)+(unit?' '+uiUnit(unit):'');
   }
  };
 }
 function read(){
  const blocks=[...list.children].map(row=>{
   const [source,signal]=row.source.value.split('|');
   if(!source||!signal||!row.threshold.validity.valid||!row.operator.value||
      !Object.hasOwn(physicalSignals,signal)&&(!climate||!namedRuleQuantities.includes(signal)))throw Error(blockText('invalid'));
   return {source,signal,value:row.threshold.valueAsNumber,op:row.operator.value};
  });
  if(levels.some(field=>!field.validity.valid)||!join.value||!blocks.length||blocks.length>6)throw Error(blockText('invalid'));
  const [thenPercent,elsePercent,fallbackPercent]=levels.map(field=>Number(field.value));
  if(thenPercent===elsePercent)throw Error(blockText('same'));
  const issue=blockConflict(blocks,join.value);
  if(issue)throw Error(blockText(issue));
  return blockConfiguration({join:join.value,blocks,thenPercent,elsePercent,fallbackPercent});
 }
 function refresh(){
  stale.hidden=freshSetupStatus();
  const rows=[...list.children];
  rows.forEach((row,index)=>row.update(index,rows.length));
  join.parentElement.hidden=rows.length===1;
  add.disabled=rows.length>=6;
  reset.hidden=rows.every(row=>!row.test.value&&!row.test.validity.badInput);
  const testError=rows.some(row=>!row.test.validity.valid);
  let config;
  try{config=read();conflict.textContent='';}catch(error){conflict.textContent=error.message;}
  conflict.hidden=!!config;
  preview.hidden=!config||testError;
  for(const field of levels)field.parentElement.classList.remove('block-selected');
  if(preview.hidden)return;
  const values=rows.map(row=>row.value);
  const success=values.includes(null)?null:twinCondition(config.condition,config.rules,values);
  const index=success===null?2:success?0:1;
  const selected=levels[index];
  selected.parentElement.classList.add('block-selected');
  description.textContent=blockText(reset.hidden?'live':'preview');
  const percent=Number(selected.value);
  result.textContent=blockText(['then','otherwise','fallback'][index])+' · '+(analog?percent+' %':uiText(percent?'simOn':'simOff'));
  meter.value=percent;
 }
 for(const block of draft.blocks?.length?draft.blocks:[{}])addRow(block);
 return {read,refresh};
}
