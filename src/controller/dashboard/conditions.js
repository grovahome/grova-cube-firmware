const diagnosticLabels={...pumpBlockReasons,OK:'Gültig',unknown_sample_time:'Messzeitpunkt unbekannt',MANUAL_OVERRIDE:'Lokaler Handbetrieb hat Vorrang',NONE:'Keine Sperre',REST:'Betrieb pausiert',SETUP:'WLAN-Einrichtung aktiv',OTA:'Firmwareupdate aktiv',STORAGE:'Speicher prüfen',OUTPUT_INIT:'Ausgangstreiber nicht bereit',WAIT_TIME:'Uhrzeit fehlt',STARTUP_LOCK:'Startsperre nach Neustart',DISABLED:'Anschluss deaktiviert',TACHO_FAULT:'Drehzahlfehler',WAIT_EVALUATION:'Noch nicht ausgewertet',MISSING:'Sensor nicht erreichbar',STALE:'Messwert veraltet',INVALID:'Messwert ungültig',FALLBACK:'Anderer Messwert fehlt – Ersatzverhalten',DELAY:'Zustandswechsel verzögert',SAME_DEMAND:'Gleiche Anforderung – Reihenfolge entscheidet',SELECTED:'Bestimmt die Geräteanforderung',LOWER_PRIORITY:'Grenzwertaktion mit höherer Priorität hat Vorrang',LOWER_DEMAND:'Eine andere Regel fordert mehr Leistung',HIGHER_DEMAND:'Eine andere Regel fordert weniger Leistung',NORMAL_PRIORITY:'Eine frühere aktive Regel hat Vorrang',CONDITION_FALSE:'Zusätzliche Bedingung nicht erfüllt',CONDITION_UNKNOWN:'Zusätzliche Bedingung unbekannt',NORMAL_CONFLICT:'Mehrere Regeln fordern gleichzeitig Leistung',TARGET_REACHED:'Zielbereich erreicht'};
const loopStages=['wifi_ota','sensors','clock','display_input','web','serial','mqtt','control'];
function loopStagePeaks(timing){
 return loopStages.flatMap(stage=>{
  const us=timing?.max_stage_us?.[stage];
  return Number.isFinite(us)&&us>=0?[[stage,us]]:[];
 });
}
function unitLabel(unit){return unit==='C'?'°C':unit==='pp'?'Prozentpunkte':unit;}
function measure(value,unit=''){return value===null||value===undefined?'Kein gültiger Messwert':Number(value).toLocaleString('de-DE',{maximumFractionDigits:2})+(unit?' '+unitLabel(unit):'');}
function demandText(value,e,p){
 if(value==null)return uiText('simWaiting');
 if(p?.timed)return uiText(value?'simPulse':'wNoPulse');
 return ['pwm','0_10v'].includes(p?.connection)?uiMeasure(value,'%'):uiText(value?'simOn':'simOff');
}
function conditionLabels(){
 return {TRUE:uiText('condTrue').toLowerCase(),FALSE:uiText('condFalse').toLowerCase(),UNKNOWN:uiText('condUnknown').toLowerCase()};
}
const conditionOptions=(()=>{
 const daysOfWeek=['condMon','condTue','condWed','condThu','condFri','condSat','condSun'];
 const maxNodes=15;
 const groups=[['and','condAnd'],['or','condOr'],['not','condNot']];
 const comparisons=[['gt','condGt'],['ge','condGe'],['lt','condLt'],
  ['le','condLe'],['eq','condEq'],['ne','condNe']];
 const leaves=[['above_target','condAbove'],['below_target','condBelow'],['time_window','condTime'],['date_range','condDate'],
  ['is_valid','condValid'],['is_invalid','condInvalid'],['trend_above','condTrendGt'],['trend_below','condTrendLt'],
  ['mean_above','condMeanGt'],['mean_below','condMeanLt'],...comparisons,
  ['within','condWithin'],['outside','condOutside']];
 return {daysOfWeek,maxNodes,groups,leaves,comparisons};
})();
function conditionSummary(condition,rules){
 const {daysOfWeek,groups,leaves}=conditionOptions;
 const operatorLabels=new Map([...leaves,...groups]);
 function ruleLabel(index){
  const rule=rules[index];
  return uiText('wRule')+' '+(index+1)+' ('+uiSignal(rule.signal)+' · '+displaySignalSource(rule.source,rule.signal)+')';
 }
 function describe(node){
  if(node.op==='and'||node.op==='or')return '('+node.args.map(describe).join(' '+uiText(operatorLabels.get(node.op))+' ')+')';
  if(node.op==='not')return uiText('condNot')+' ('+describe(node.args[0])+')';
  if(node.op==='time_window'){
   const days=daysOfWeek.filter((day,index)=>(node.weekdays??127)&(1<<index));
   return (days.length===7?uiText('condDaily'):days.map(uiText).join(', '))+' '+timeText(node.start_minute)+'–'+timeText(node.end_minute)+
    (node.end_minute<node.start_minute?' '+uiText('condNext'):'');
  }
  if(node.op==='date_range'){
   const dateText=value=>String(value).replace(/^(\d{4})(\d{2})(\d{2})$/,uiLanguage==='de'?'$3.$2.$1':'$1-$2-$3');
   return uiFormat('condDates',{from:dateText(node.start_date),to:dateText(node.end_date)});
  }
  const subject=node.median_samples?uiFormat('condMedian',{n:node.median_samples,rule:ruleLabel(node.rule)}):ruleLabel(node.rule);
  const label=subject+' '+uiText(operatorLabels.get(node.op)).toLocaleLowerCase(eventLanguages[uiLanguage].locale);
  const number=value=>value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:15});
  if(node.op==='mean_above'||node.op==='mean_below')return label+' '+uiFormat('condMean',{value:number(node.value),n:node.minutes});
  if(node.op==='trend_above'||node.op==='trend_below')return label+' '+uiFormat('condTrend',{value:number(node.per_minute),n:node.minutes});
  if(node.op==='within'||node.op==='outside')return label+' '+uiFormat('condBounds',{lo:number(node.lower),hi:number(node.upper)});
  if(node.right_rule!==undefined||node.right_target_rule!==undefined)return label+' '+
   (node.right_target_rule===undefined?ruleLabel(node.right_rule):uiFormat('condRuleTarget',{rule:ruleLabel(node.right_target_rule)}))+
   (node.lookback_minutes?' '+uiFormat('condAgo',{n:node.lookback_minutes}):'')+
   (node.offset?' '+(node.offset>0?'+':'−')+' '+number(Math.abs(node.offset)):'');
  return node.value===undefined?label:label+' '+number(node.value);
 }
 return describe(condition);
}
function simulationConditionEditor(parent,rules,clear,initial,draft){
 const panel=document.createElement('details'),title=document.createElement('summary');
 panel.id='draftConditions';
 editorCaption(title,'condTitle');
 panel.append(title);
 parent.append(panel);
 const enabled=editorSelect(panel,'draftConditionEnabled','condEnabled',[
  ['off','condOff'],['preview','condPreview'],['save','condSave']
 ],draft?.mode??(initial?'save':'off'));
 panel.open=!!draft?.open;
 const hint=document.createElement('p');
 hint.className='sub';
 editorCaption(hint,'condHint');
 panel.append(hint);
 const tree=document.createElement('div'),description=document.createElement('p');
 description.id='draftConditionText';
 description.className='notice';
 tree.hidden=description.hidden=enabled.value==='off';
 panel.append(tree,description);
 const options=rules.map((rule,i)=>[String(i),'']);
 function ruleOptions(host,key,candidates,selected){
  if(selected==='-1'){
   candidates=[['',''],...candidates];
   selected='';
  }
  const select=selectField(host,'','',candidates,selected);
  select.before(uiFragment(key));
  select.dataset.uiNote='';
  select.translateNote=()=>{
   const names=new Map(sensorOptions(true));
   for(const option of select.options){
    if(!option.value){option.textContent=uiText('condRebind');continue;}
    const rule=rules[Number(option.value)];
    option.textContent=uiText('wRule')+' '+(Number(option.value)+1)+' · '+
     (names.get(rule.source+'|'+rule.signal)||uiSignal(rule.signal)+' · '+displaySignalSource(rule.source,rule.signal));
   }
  };
  select.translateNote();
  return select;
 }
 const {daysOfWeek,maxNodes,groups,leaves,comparisons}=conditionOptions;
 function buildNode(parent,depth,saved={}){
  const box=document.createElement('fieldset'),legend=document.createElement('legend'),args=document.createElement('div');
  if(depth===1)editorCaption(legend,'condOne');
  box.className='simulation-condition';
  const verdict=document.createElement('p');
  verdict.className='sub condition-verdict';
  verdict.hidden=true;
  box.append(legend,verdict);
  parent.append(box);
  const operator=editorSelect(box,'','condOp',depth<4?[...leaves,...groups]:leaves,saved.op||'above_target');
  operator.className='simulation-condition-op';
  box.append(args);
  let read;
  function update(original={}){
   args.replaceChildren();
   const op=operator.value;
   if(groups.some(([value])=>value===op)){
    const initialChildren=original.args||Array.from({length:op==='not'?1:2},()=>({}));
    const list=document.createElement('div'),children=[];
    args.append(list);
    function renumber(){
     children.forEach((child,index)=>{
      uiNote(child.legend,'condChild',{n:index+1});
      if(child.remove)child.remove.hidden=children.length<=2;
     });
    }
    function addChild(initial={}){
     const child=buildNode(list,depth+1,initial);
     if(op!=='not'){
      child.remove=editorButton(child.box,'condRemove',()=>{
       if(children.length<=2)return;
       const index=children.indexOf(child);
       children.splice(index,1);
       child.box.remove();
       renumber();
       changed();
       children[Math.min(index,children.length-1)].operator.focus();
      });
     }
     children.push(child);
     return child;
    }
    for(const child of initialChildren)addChild(child);
    renumber();
    if(op!=='not'){
     const add=editorButton(args,'condAdd',()=>{
      if(tree.querySelectorAll('.simulation-condition').length>=maxNodes)return;
      const child=addChild();
      renumber();
      changed();
      child.operator.focus();
     });
     add.className='condition-add';
    }
    read=()=>({op,args:children.map(child=>child.read())});
    return;
   }
   if(op==='date_range'){
    const formatted=date=>date?String(date).replace(/^(\d{4})(\d{2})(\d{2})$/,'$1-$2-$3'):'';
    const start=editorInput(args,'','condStart',formatted(original.start_date),'date');
    const end=editorInput(args,'','condEnd',formatted(original.end_date),'date');
    for(const input of [start,end]){input.min='2000-01-01';input.max='9999-12-31';input.required=true;}
    read=()=>{
     if(!start.validity.valid||!end.validity.valid||start.value>end.value)throw editorError('condBadDate');
     return {op,start_date:Number(start.value.replaceAll('-','')),end_date:Number(end.value.replaceAll('-',''))};
    };
    return;
   }
   if(op==='time_window'){
    const start=editorInput(args,'','schedStart',timeText(original.start_minute??480),'time');
    const end=editorInput(args,'','schedEnd',timeText((original.end_minute??1200)%1440),'time');
    const weekdays=document.createElement('fieldset'),dayLegend=document.createElement('legend');
    editorCaption(dayLegend,'condDays');
    weekdays.append(dayLegend);
    args.append(weekdays);
    const days=daysOfWeek.map((name,index)=>{
     const label=document.createElement('label'),input=document.createElement('input');
     input.type='checkbox';
     input.checked=Boolean((original.weekdays??127)&(1<<index));
     label.append(input,' ',uiFragment(name));
     weekdays.append(label);
     return input;
    });
    read=()=>{
     const from=minuteValue(start.value),to=minuteValue(end.value,true);
     if(from===to)throw editorError('condEqual');
     const mask=days.reduce((total,day,index)=>total|(day.checked?1<<index:0),0);
     if(!mask)throw editorError('condNoDay');
     const condition={op,start_minute:from,end_minute:to};
     if(mask!==127)condition.weekdays=mask;
     return condition;
    };
    return;
   }
   const input=ruleOptions(args,'rReading',options,String(original.rule??0));
   input.onchange=changed;
   const operand=()=>{
    if(!input.value)throw editorError('condRebind');
    return {op,rule:Number(input.value)};
   };
   read=operand;
   const numeric=(host,label,initial='')=>editorNumber(host,'',label,initial,-1e9,1e9,'any');
   const valueOf=field=>{
    if(!field.value||!field.validity.valid)throw editorError('condBadNumber');
    return field.valueAsNumber;
   };
   if(['trend_above','trend_below','mean_above','mean_below'].includes(op)){
    const mean=op.startsWith('mean_'),field=mean?'value':'per_minute';
    const window=editorSelect(args,'',mean?'condMeanWindow':'condTrendWindow',[[1,'condMinute'],[5,'condFive'],[15,'condQuarter']],String(original.minutes??5));
    const limit=numeric(args,mean?'condMeanLimit':'condTrendLimit',original[field]??0);
    read=()=>({...operand(),minutes:Number(window.value),[field]:valueOf(limit)});
   }else if(op==='within'||op==='outside'){
    const lower=numeric(args,'condLower',original.lower??''),upper=numeric(args,'condUpper',original.upper??'');
    read=()=>{
     const low=valueOf(lower),high=valueOf(upper);
     if(low>high)throw editorError('condOrder');
     return {...operand(),lower:low,upper:high};
    };
   }else if(comparisons.some(([value])=>value===op)){
    const mode=editorSelect(args,'','condCompare',[['constant','condNumber'],['signal','condSignal'],['history','condHistoric'],['target','condTarget']],
     original.right_target_rule!==undefined?'target':original.lookback_minutes?'history':original.right_rule===undefined?'constant':'signal');
    const right=document.createElement('div');
    args.append(right);
    function updateRight(operandValue={}){
     input.onchange=()=>{updateRight();changed();};
     right.replaceChildren();
     if(mode.value==='constant'){
      if(!input.value)input.onchange=changed;
      const value=numeric(right,'condValue',operandValue.value??'');
      const filter=editorSelect(right,'','condFilter',[[0,'condRaw'],[3,'condThree'],
       [5,'condFivePoints']],String(operandValue.median_samples??0));
      filter.onchange=changed;
      read=()=>({...operand(),value:valueOf(value),...(Number(filter.value)?{median_samples:Number(filter.value)}:{})});
     }else{
      const field=mode.value==='target'?'right_target_rule':'right_rule',initial=operandValue[field];
      const candidates=options.filter(([i])=>!input.value||(
       (mode.value!=='signal'||i!==input.value||i===String(initial))&&rules[i].signal===rules[input.value].signal));
      const selected=initial===undefined?candidates[0]?.[0]:
       candidates.some(([i])=>i===String(initial))?String(initial):'-1';
      const other=ruleOptions(right,mode.value==='target'?'condRule':'condOther',candidates,selected);
      other.onchange=changed;
      const lag=mode.value==='history'?editorNumber(right,'','condLag',operandValue.lookback_minutes??1,1,59,1):null;
      const offset=numeric(right,mode.value==='target'?'condTargetOffset':'condSignalOffset',operandValue.offset??'0');
      // Re-selecting the left rule must preserve a compatible comparison.
      if(!input.value)input.onchange=()=>{
       updateRight({[field]:other.value||-1,offset:offset.value,lookback_minutes:lag?.value});
       changed();
      };
      read=()=>{
       if(!other.value)throw editorError('condMissing');
       const result={...operand(),[field]:Number(other.value),offset:valueOf(offset)};
       if(lag)result.lookback_minutes=valueOf(lag);
       return result;
      };
     }
    }
    mode.onchange=()=>{updateRight();changed();};
    updateRight(original);
   }
  }
  let current=operator.value;
  operator.onchange=()=>{
   const children=operator.value==='not'?1:groups.some(([op])=>op===operator.value)?2:0;
   const otherNodes=tree.querySelectorAll('.simulation-condition').length-args.querySelectorAll('.simulation-condition').length;
   if(otherNodes+children>maxNodes){
    operator.value=current;
    uiNote(description,'condLimit',{n:maxNodes});
    return;
   }
   current=operator.value;
   update();
   changed();
  };
  update(saved);
  return {box,legend,operator,read:()=>read()};
 }
 const root=buildNode(tree,1,draft?.value??initial);
 const read=root.read;
 function showVerdicts(values=[]){
  const labels={TRUE:'condTrue',FALSE:'condFalse',UNKNOWN:'condUnknown'};
  tree.querySelectorAll('.condition-verdict').forEach((node,index)=>{
   const label=Object.hasOwn(labels,values[index])?labels[values[index]]:null;
   node.hidden=!label;
   if(label)uiNote(node,label);else node.replaceChildren();
  });
 }
 function changed(){
  showVerdicts();
  const full=tree.querySelectorAll('.simulation-condition').length>=maxNodes;
  for(const add of tree.querySelectorAll('.condition-add'))add.disabled=full;
  tree.hidden=description.hidden=enabled.value==='off';
  if(!description.hidden){
   try{const value=read();translatedNote(description,()=>uiText('condOne')+': '+conditionSummary(value,rules));}
   catch(e){showEditorError('draftConditionText',e);}
  }
  clear();
 }
 enabled.onchange=changed;
 tree.addEventListener('input',changed);
 changed();
 return {panel,mode:()=>enabled.value,read,showVerdicts};
}
