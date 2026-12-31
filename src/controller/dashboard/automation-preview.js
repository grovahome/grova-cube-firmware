function automationPreviewPanel(parent,slot,device,profile,configuration,conditionDraft){
 const result=document.createElement('p');
 result.className='sub rule-preview';
 result.setAttribute('role','status');
 const inputs=new Map();
 const replay=document.createElement('div');
 const mode=configuration?editorSelect(parent,'draftReplayMinutes','simReadings',[
  ['0','simNow'],['5','sim5'],['15','sim15'],
  ['30','sim30'],['60','sim60']
 ],'0'):null;
 const rules=device.automation?.rules||[];
 const policies=rules.flatMap((rule,n)=>rule.source_policy?[[String(n+1),'']]:[]);
 const replayRule=mode&&policies.length?selectField(parent,'draftReplayRule','',[
  ['0',''],...policies
 ],policies[0][0]):null;
 if(replayRule){
  replayRule.before(uiFragment('simSources'));
  replayRule.dataset.uiNote='';
  replayRule.translateNote=()=>{
   for(const option of replayRule.options){
    const n=Number(option.value);
    option.textContent=n?uiText('wRule')+' '+n+' · '+displaySignalSource(rules[n-1].source,rules[n-1].signal):uiText('simNoDetails');
   }
  };
  replayRule.translateNote();
  replayRule.parentElement.hidden=true;
  replayRule.onchange=()=>{result.textContent='';replay.replaceChildren();};
 }
 const branches=device.automation?.demand_policy==='branches';
 const condition=!branches&&configuration&&rules.length?simulationConditionEditor(parent,rules,()=>{result.textContent='';replay.replaceChildren();},device.automation.condition,conditionDraft):null;
 let forecast=null;
 if(condition&&mode&&slot>=5&&slot<=6&&rules.length===1&&rules[0].signal==='climate.temperature_c'&&
    !rules[0].curve&&!rules[0].source_policy){
  const label=document.createElement('label');
  forecast=document.createElement('input');forecast.type='checkbox';forecast.style.width='auto';
  label.append(forecast,' ',uiFragment('simCompare'));
  parent.append(label);
  const sync=()=>{
   label.hidden=!Number(mode.value)||condition.mode()!=='off';
   forecast.checked=false;result.textContent='';replay.replaceChildren();
  };
  mode.addEventListener('change',sync);
  condition.panel.addEventListener('change',sync);
  forecast.onchange=()=>{result.textContent='';replay.replaceChildren();};
  sync();
 }
 if(configuration&&rules.length){
  const details=document.createElement('details'),summary=document.createElement('summary'),hint=document.createElement('p');
  editorCaption(summary,'simValues');
  hint.className='sub';
  editorCaption(hint,'simHint');
  details.append(summary,hint);
  for(const rule of rules){
   const key=rule.source+'|'+rule.signal;
   if(inputs.has(key))continue;
   const input=numberField(details,'draftReading'+inputs.size,'','',-1e9,1e9,'any');
   const caption=document.createElement('span');
   input.before(caption);
   translatedNote(caption,()=>new Map(sensorOptions(true)).get(key)||uiSignal(rule.signal)+' · '+displaySignalSource(rule.source,rule.signal));
   input.addEventListener('input',()=>{result.textContent='';condition?.showVerdicts();});
   inputs.set(key,input);
  }
  parent.append(details);
  mode.onchange=()=>{
   details.hidden=Number(mode.value)>0;
   if(replayRule)replayRule.parentElement.hidden=!details.hidden;
   condition?.showVerdicts();
   result.textContent='';
   replay.replaceChildren();
  };
 }
 function applyCondition(payload){
  if(!condition)return;
  const target=slot>=5?payload.fan_ports[slot-5]:payload.equipment.find(item=>item.id===device.id);
  if(condition.mode()==='save')target.automation.condition=condition.read();
  else delete target.automation.condition;
 }
 const run=editorButton(parent,configuration?'simRun':'simSaved',async()=>{
  if(!freshSetupStatus()){uiNote(result,'simOffline');return;}
  const before=state,epoch=warningEpoch;
  const minutes=Number(mode?.value)||0,draft={slot,configuration};
  if(minutes){
   draft.replay_minutes=minutes;
   if(forecast?.checked&&condition.mode()==='off')draft.temperature_preview=true;
   if(Number(replayRule?.value))draft.replay_rule_priority=Number(replayRule.value);
  }else{
   const testReadings=rules.map(rule=>inputs.get(rule.source+'|'+rule.signal));
   if(testReadings.some(input=>input&&!input.reportValidity()))return;
   const values=testReadings.map(input=>input?.value?input.valueAsNumber:null);
   if(values.some(value=>value!==null))draft.test_readings=values;
  }
  try{
   if(condition){
    draft.configuration=JSON.parse(JSON.stringify(configuration));
    applyCondition(draft.configuration);
    if(condition.mode()==='preview')draft.condition=condition.read();
   }
  }catch(e){
   if(e.uiKey)uiNote(result,e.uiKey,e.values);else uiNote(result,'simBad');
   return;
  }
  replay.replaceChildren();
  condition?.showVerdicts();
  if(mode)mode.disabled=true;
  if(forecast)forecast.disabled=true;
  if(replayRule)replayRule.disabled=true;
  if(condition)condition.panel.inert=true;
  run.disabled=true;
  for(const input of inputs.values())input.disabled=true;
  uiNote(result,'simBusy');
  try{
   const path='/api/v1/automation/preview';
   const {response,data}=await (configuration
    ?apiRequest(path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(draft)})
    :apiRequest(path+'?slot='+slot,{cache:'no-store'}));
   if(!response.ok&&configuration&&response.status===400&&typeof data.message==='string'){
    uiNote(result,'simBad');
    return;
   }
   if(!response.ok||data.simulation!==true||data.slot!==slot){
    throw Error('Preview unavailable');
   }
   if(!freshSetupStatus()||epoch!==warningEpoch){uiNote(result,'simOffline');return;}
   if(state?.cube_id!==before?.cube_id||state?.boot_session_id!==before?.boot_session_id||state?.uptime_s<before?.uptime_s||
      data.equipment_revision!==before?.equipment_revision||data.equipment_revision!==state?.equipment_revision){
    uiNote(result,'simStale');
    return;
   }
   if(minutes){
    const report=data.history_replay;
    if(!validAutomationReplay(report,draft,rules))throw Error('Invalid replay');
    translatedNote(result,()=>renderAutomationReplay(replay,report,profile,Boolean(draft.condition)));
    return;
   }
   const status=data.automation_status;
   if(!isUint32(status?.demand_percent)||status.demand_percent>100)throw Error('Preview unavailable');
   const zone=state?.schedule_timezone||'UTC',at=new Date();
   translatedNote(result,()=>previewDescription(data,status,zone,at));
   const nodes=draft.condition?data.condition?.nodes:data.configured_condition_nodes;
   if(Array.isArray(nodes))condition?.showVerdicts(nodes);
  }catch{
   replay.replaceChildren();
   uiNote(result,'simError');
  }finally{
   run.disabled=false;
   for(const input of inputs.values())input.disabled=false;
   if(mode)mode.disabled=false;
   if(replayRule)replayRule.disabled=false;
   if(forecast)forecast.disabled=false;
   if(condition)condition.panel.inert=false;
  }
  function previewDescription(data,status,zone,at){
   if(status.reason==='SENSOR_MISSING'||status.rules?.some(r=>r.input_state&&r.input_state!=='OK'))
    return uiText('simMissing');
   if(status.execution_block&&status.execution_block!=='NONE')
    return uiText('simUnavailable')+' '+deviceReason(status.execution_block,diagnosticLabels);
   // The preview endpoint omits execution_block. It only simulates demand.
   const selected=selectedContribution(device,status,true);
   if(status.winning_rule>=0&&!selected&&Array.isArray(status.rules))return uiText('simNoRule');
   const winner=Number.isInteger(status.winning_rule)&&status.winning_rule>=0?' · '+uiFormat('rPriority',{n:status.winning_rule+1}):'';
   const pending=(status.rules||[]).flatMap((rule,index)=>Number.isFinite(rule.pending_ms)&&rule.pending_ms>0
    ?[uiFormat('simPending',{n:index+1,time:uiMeasure(rule.pending_ms/1000,'s')})]
    :[]);
   const reason=pending.length&&status.reason==='TARGET_REACHED'
    ?pending.join(' · ')
    :[automationText({...device,automation_status:status}),...pending].join(' · ');
   let text=selected?uiFormat('ruleSimulation',{n:status.winning_rule+1,signal:uiSignal(selected.signal),
    value:uiMeasure(selected.value,selected.unit),level:demandText(selected.requested_percent,device,profile)}):
    uiText('simDemand')+': '+demandText(status.demand_percent,device,profile)+winner+' · '+reason;
   if(!selected&&Number.isInteger(status.winning_rule)&&status.winning_rule>=0)text+='. '+uiText('simNoRule');
   text+=' · '+at.toLocaleTimeString(eventLanguages[uiLanguage].locale)+'. '+
    uiText(data.has_test_readings?'simTest':'simLive')+' '+uiText('simNoChange');
   const labels=conditionLabels();
   const timing=draft.condition?data.condition?.calendar_preview:data.calendar_preview;
   if(timing?.inputs==='fixed'&&isUint32(timing.until_epoch_s)){
    if(timing.next_epoch_s===null)text+=' '+uiText('simSame');
    else if(isUint32(timing.next_epoch_s)&&timing.next_epoch_s<=timing.until_epoch_s&&labels[timing.result]){
     const date=new Date(timing.next_epoch_s*1000);
     const formatted=date.toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:zone,day:'2-digit',month:'2-digit',hour:'2-digit',minute:'2-digit'});
     text+=' '+uiFormat('simNext',{date:formatted,zone,result:labels[timing.result]});
    }
   }
   const pastInputs=(draft.condition?data.condition:data)?.historical_operands;
   const historyReasons={no_capture:'simNoCapture',source_missing:'simNoHistory',sample_missing:'simNoSample',
    time_unknown:'simNoTime',too_old:'simOld',left_unavailable:'simLeft',window_incomplete:'simIncomplete',sample_gap:'simGap'};
   const reasonText=code=>Object.hasOwn(historyReasons,code)?uiText(historyReasons[code]):'';
   for(const entry of Array.isArray(pastInputs)?pastInputs:[]){
    if(!Number.isInteger(entry?.node)||typeof entry.source!=='string')continue;
    let reading=reasonText(entry.reason);
    if(entry.reason==='available'&&Number.isFinite(entry.value)&&isUint32(entry.target_uptime_ms)&&isUint32(entry.sampled_at_ms)){
     const earlier=(entry.target_uptime_ms-entry.sampled_at_ms)>>>0;
     reading=uiFormat('simEarlier',{value:uiMeasure(entry.value),time:uiMeasure(earlier/1000,'s')});
    }
    if(reading)text+=' '+uiText('simPast')+' '+(entry.node+1)+' · '+entry.source+' · '+reading+'.';
   }
   const targetInputs=(draft.condition?data.condition:data)?.target_operands;
   for(const entry of Array.isArray(targetInputs)?targetInputs:[]){
    if(Number.isInteger(entry?.right_target_rule)&&Number.isFinite(entry.target)&&Number.isFinite(entry.comparison_value))
     text+=' '+uiText('simRef')+' '+(entry.right_target_rule+1)+' · '+uiMeasure(entry.target)+
      ' · '+uiText('simOffset')+' '+uiMeasure(entry.comparison_value)+'.';
   }
   const medians=(draft.condition?data.condition:data)?.medians;
   for(const entry of Array.isArray(medians)?medians:[]){
    const reading=entry.reason==='available'&&Number.isFinite(entry.value)?uiMeasure(entry.value):reasonText(entry.reason);
    if(reading)text+=' Median ('+entry.samples_required+') · '+entry.source+' · '+reading+
     (Number.isFinite(entry.raw_value)?' · '+uiText('simRaw')+' '+uiMeasure(entry.raw_value):'')+'.';
   }
   const evidence=draft.condition?data.condition:data;
   for(const [series,mean] of [[evidence?.trends,false],[evidence?.window_means,true]]){
    for(const entry of Array.isArray(series)?series:[]){
     const value=mean?entry?.value:entry?.per_minute;
     const reading=entry?.reason==='available'&&Number.isFinite(value)
      ?uiMeasure(value)+(mean?'':' '+uiText('simPer')):reasonText(entry?.reason);
     if(reading&&Number.isInteger(entry?.samples))text+=' '+(mean?uiText('simMean'):'Trend')+' · '+entry.source+' · '+reading+
      ' ('+entry.samples+' '+uiText('simSamples')+').';
    }
   }
   if(Object.hasOwn(labels,status.condition_result))text+=' '+uiText(configuration?'simDraftResult':'simSavedResult')+': '+labels[status.condition_result]+'.';
   if(draft.condition){
    const group=data.condition;
    if(!Object.hasOwn(labels,group?.result))throw Error('Condition unavailable');
    text+=' '+uiText('condOne')+': '+labels[group.result]+'.';
    if(Number.isFinite(group.gated_demand_percent)){
     text+=' '+uiText('simGated')+': '+demandText(group.gated_demand_percent,device,profile)+'.';
    }
   }
   return text;
  }
 });
 parent.append(result);
 if(configuration)parent.append(replay);
 return {applyCondition,condition};
}
const forecastReasons={
 no_history:'fcNoHistory',no_source:'fcNoSource',
 warmup:'fcWarmup',
 input_quality:'fcInputQuality',
 spacing:'fcSpacing',
 horizon:'fcHorizon',
 prior_fit:'fcPriorFit',
 prior_error:'fcPriorError',
 current_fit:'fcCurrentFit',
 range:'fcRange'
};
function validTemperaturePreview(report){
 const trial=report.temperature_preview,values=trial?.percent,reset=trial?.rollback_index;
 if(trial?.ahead_s!==300||report.interval_s!==30||!Array.isArray(values)||values.length!==report.frames.length||
    values.length>120)return false;
 let qualified=false,firstLoss=null,span=0;
 for(const [i,value] of values.entries()){
  const frame=report.frames[i],normal=frame?.demand_percent;
  if(!Number.isInteger(normal)||normal<0||normal>100||![0,1].includes(frame.missing_mask)||
     !isUint32(frame.uptime_ms))return false;
  if(i){
   const elapsed=(frame.uptime_ms-report.frames[i-1].uptime_ms)>>>0;
   span+=elapsed;
   if(elapsed<30000||span>report.minutes*60000)return false;
  }
  if(value===null){
   if(qualified&&firstLoss===null)firstLoss=i;
   continue;
  }
  if(firstLoss!==null||frame.missing_mask||!Number.isInteger(value)||value<normal||
     value>Math.min(100,normal?normal+5:0))return false;
  qualified=true;
 }
 if(reset!==firstLoss)return false;
 return !Object.hasOwn(trial,'reason')||((!qualified||firstLoss!==null)&&
  typeof trial.reason==='string'&&Object.hasOwn(forecastReasons,trial.reason));
}
function validAutomationReplay(report,draft,rules){
 const minutes=draft.replay_minutes,priority=draft.replay_rule_priority;
 if(![5,15,30,60].includes(minutes)||report?.minutes!==minutes||report.interval_s!==30||
    !Array.isArray(report.frames)||report.frames.length>120||!rules.length||rules.length>6)return false;
 const policy=report.source_policy;
 if(priority){
  const expected=rules[priority-1]?.source_policy;
  if(!expected||policy?.priority!==priority||policy.signal!==rules[priority-1].signal||
     policy.quorum!==expected.quorum||policy.max_spread!==expected.max_spread||
     !Array.isArray(policy.sources)||JSON.stringify(policy.sources)!==JSON.stringify(expected.sources))return false;
 }else if(Object.hasOwn(report,'source_policy'))return false;
 let previous,span=0;
 for(const frame of report.frames){
  if(!isUint32(frame?.uptime_ms)||frame.epoch_s!=null&&!isUint32(frame.epoch_s)||
     !isUint32(frame.demand_percent)||frame.demand_percent>100||
     !Number.isInteger(frame.winning_rule)||frame.winning_rule< -1||frame.winning_rule>=rules.length||
     !isUint32(frame.missing_mask)||frame.missing_mask>=(1<<rules.length))return false;
  if(previous!==undefined){
   const elapsed=(frame.uptime_ms-previous)>>>0;
   span+=elapsed;
   if(elapsed<30000||span>minutes*60000)return false;
  }
  previous=frame.uptime_ms;
  if(draft.condition){
   const truth=frame.condition_result;
   if(!['TRUE','FALSE','UNKNOWN'].includes(truth)||
      frame.gated_demand_percent!==(truth==='TRUE'?frame.demand_percent:truth==='FALSE'?0:null))return false;
  }else if(Object.hasOwn(frame,'condition_result')||Object.hasOwn(frame,'gated_demand_percent'))return false;
  if(priority){
   const tuple=frame.source_selection;
   if(!Array.isArray(tuple)||tuple.length!==3||typeof tuple[1]!=='string'||typeof tuple[2]!=='string'||
      tuple[0]!==null&&(!isUint32(tuple[0])||tuple[0]>=policy.sources.length))return false;
  }else if(Object.hasOwn(frame,'source_selection'))return false;
 }
 return draft.temperature_preview?validTemperaturePreview(report):!Object.hasOwn(report,'temperature_preview');
}
function renderAutomationReplay(container,report,profile,condition){
 const frames=report.frames,open=container.querySelector('details')?.open;
 container.replaceChildren();
 if(!frames.length)return uiText('simEmpty');
 const missing=frames.filter(frame=>frame.missing_mask).length;
 const demandOf=frame=>condition?frame.gated_demand_percent:frame.demand_percent;
 const calls=frames.filter(frame=>demandOf(frame)>0).length;
 const unknown=condition?frames.filter(frame=>frame.condition_result==='UNKNOWN').length:0;
 const labels=conditionLabels(),trial=report.temperature_preview;
 const details=document.createElement('details'),summary=document.createElement('summary'),list=document.createElement('ol');
 summary.textContent=uiText('simResults');
 details.open=!!open;
 for(const frame of frames){
  const row=document.createElement('li');
  const time=frame.epoch_s?new Date(frame.epoch_s*1000).toLocaleTimeString(eventLanguages[uiLanguage].locale,{
   timeZone:state?.schedule_timezone||'Europe/Berlin'
  }):uiMeasure(frame.uptime_ms/1000,'s')+' '+uiText('simSince');
  const reason=frame.missing_mask?' · '+uiText('simFallback'):
   frame.winning_rule>=0?' · '+uiText('wRule')+' '+(frame.winning_rule+1):'';
  const value=demandOf(frame);
  const demand=profile?.timed&&Number.isFinite(value)?uiText(value>0?'simRequested':'simSkipped'):demandText(value,null,profile);
  const verdict=condition?' · '+uiText('condOne')+': '+labels[frame.condition_result]:'';
  row.textContent=time+' · '+demand+reason+verdict;
  if(trial){
   const alternate=trial.percent[list.childElementCount];
   row.textContent+=' · '+(alternate===null?uiText('simWithout'):uiText('simWith')+' '+uiMeasure(alternate,'%'));
  }
  const selection=frame.source_selection,policy=report.source_policy;
  if(selection){
   const [index,reason,quality]=selection;
   const source=index===null?uiText('simNoSource'):displaySignalSource(policy.sources[index],policy.signal);
   row.textContent+=' · '+uiText('wRule')+' '+policy.priority+': '+source+' · '+
    sourceSelectionText({selection_reason:reason,primary_quality:quality},eventLanguages[uiLanguage]);
  }
  list.append(row);
 }
 details.append(summary,list);
 container.append(details);
 const covered=trial?.percent.filter(value=>value!==null).length;
 const comparison=trial?' '+uiFormat(covered===1?'simOne':'simMany',{n:covered})+
  (trial.rollback_index===null?'':' '+uiFormat('simReset',{n:trial.rollback_index+1}))+
  (trial.reason?' '+uiText(forecastReasons[trial.reason]):'')+' '+uiText('simNoControl'):'';
 return uiFormat('simCounts',{n:frames.length,calls,missing})+(condition?' · '+uiFormat('simUnknown',{n:unknown}):'')+
  '. '+uiFormat('simInterval',{s:report.interval_s})+comparison;
}
const openDiagnoses=new Set();
function diagnosticShell(parent,id){
 const details=document.createElement('details'),summary=document.createElement('summary'),content=document.createElement('div');
 details.id='diagnosis_'+id;editorCaption(summary,'dxTitle');content.id='diagnosisContent_'+id;
 details.open=openDiagnoses.has(id);
 details.ontoggle=()=>{
  if(!details.isConnected)return;
  if(details.open){
   openDiagnoses.add(id);
   if(content.latestReading)drawDiagnostics(content,...content.latestReading);
  }else openDiagnoses.delete(id);
 };
 details.append(summary,content);parent.append(details);
}
function renderDiagnostics(e,id,p,applied){
 const content=el('diagnosisContent_'+id);
 if(!content)return;
 content.latestReading=[e,p,applied];
 if(content.parentElement.open)drawDiagnostics(content,e,p,applied);
}
function drawDiagnostics(content,e,p,applied){
 content.replaceChildren();
 const status=e.automation_status||{},headline=document.createElement('p');
 const block=state.rest_mode.enabled?'REST':e.override_remaining_s?'MANUAL_OVERRIDE':status.execution_block||'NONE';
 const selected=block==='NONE'&&isUint32(status.evaluated_age_ms)&&selectedContribution(e,status);
 const reason=key=>deviceReason(key,diagnosticLabels)||uiText('condUnknown');
 const reading=(value,unit)=>Number.isFinite(value)?uiMeasure(value,unit):uiText('invalidValue');
 headline.className='notice';
 headline.textContent=(block!=='NONE'?reason(block):uiText(status.continuing_without_clock===true?'dxClock':'dxChoice'))+
  ' · '+uiText('dxDrive')+': '+demandText(applied,e,p);
 content.append(headline);
 const evaluated=isUint32(status.evaluated_age_ms);
 row(content,uiText('dxDevice'),!evaluated?uiText('dxWait'):demandText(status.demand_percent,e,p)+
  (block!=='NONE'?' ('+uiText('dxLast')+')':''));
 if(evaluated){
  const age=status.evaluated_age_ms;
  const relative=age<1000?uiMeasure(age,'ms'):uiMeasure(age/1000,'s');
  const tick=isUint32(status.evaluated_at_ms)?' · '+uiText('dxTick')+' '+uiMeasure(status.evaluated_at_ms,'ms'):'';
  row(content,uiText('dxWhen'),uiFormat('dxAgo',{age:relative})+tick);
 }
 if(block!=='PUMP_CLOCK_REVERSED'&&status.cooldown_remaining_s&&!e.remaining_ms)
  row(content,uiText('dxDelay'),uiFormat('dxRemaining',{n:deviceNumber(status.cooldown_remaining_s)}));
 if(!status.rules?.length){
  const hint=document.createElement('p');hint.className='sub';
  hint.textContent=uiText(e.automation?.rules?.length?'dxLoading':'dxEmpty');content.append(hint);return;
 }
 const contributions=[...status.rules.entries()];
 if(selected)contributions.unshift(...contributions.splice(status.winning_rule,1));
 for(const [n,d] of contributions){
  const r=e.automation?.rules?.[n]||{},box=document.createElement('section'),title=document.createElement('h4');
  title.textContent=uiFormat('rPriority',{n:n+1})+' · '+uiSignal(d.signal)+
   (d===selected?' · '+uiText('dxWinner'):'');
  box.append(title);
  row(box,'Sensor',d.selection_reason&&!d.selected_source?uiText('simNoSource'):displaySignalSource(d.selected_source||d.source,d.signal));
  if(d.selection_reason)row(box,uiText('dxSource'),sourceSelectionText(d,eventLanguages[uiLanguage]));
  row(box,uiText('rReading'),reading(d.input_state==='OK'?d.value:null,d.unit));
  row(box,uiText('dxAge'),isUint32(d.age_ms)?uiMeasure(d.age_ms/1000,'s'):uiText('condUnknown'));
  row(box,uiText('dxState'),reason(d.input_state));
  if(e.automation?.demand_policy==='branches'){
   row(box,uiText('wRule'),blockStatement(e.automation,n));
   content.append(box);
   continue;
  }
  row(box,uiText('rTarget'),reading(r.target,d.unit)+' · '+uiText(r.direction==='raise'?'pfRaise':'pfLower'));
  row(box,uiText('dxLimits'),(r.minimum!==undefined?'Min '+reading(r.minimum,d.unit):uiText('dxNoMin'))+
   ' / '+(r.maximum!==undefined?'Max '+reading(r.maximum,d.unit):uiText('dxNoMax')));
  row(box,uiText('dxNormal'),demandText(d.normal_demand_percent,e,p));
  const limit=d.observed_limit&&d.observed_limit!=='NONE'?d.observed_limit:d.active_limit;
  const action=limit==='BELOW_MINIMUM'?r.below_percent:limit==='ABOVE_MAXIMUM'?r.above_percent:undefined;
  row(box,uiText('dxAction'),!limit||limit==='NONE'?uiText('dxInactive'):action===undefined?uiText('dxWarn'):demandText(action,e,p));
  row(box,uiText('dxRule'),demandText(d.requested_percent,e,p));
  row(box,uiText('dxDecision'),reason(d.decision)+(d.pending_ms?' · '+uiFormat('dxPending',{n:Math.ceil(d.pending_ms/1000)}):''));
  content.append(box);
 }
}
