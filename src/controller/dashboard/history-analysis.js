// Track the values that were shown when editing started. An incoming change
// updates the analysis immediately, but must not overwrite a draft.
function analysisFields(first,second,note){
 const fields=[el(first),el(second)],result=el(note);
 let baseline=[];
 const changed=pair=>fields.some((field,i)=>baseline[i]!==String(pair?.[i]??''));
 return {
  sync(pair,force=false){
   if(!force){
    if(!changed(pair))return;
    if(fields.some((field,i)=>field.validity.badInput||field.value!==baseline[i])){
     analysisNote(result,'analysisConflict');
     return;
    }
   }
   baseline=fields.map((_,i)=>String(pair?.[i]??''));
   fields.forEach((field,i)=>field.value=baseline[i]);
   analysisNote(result);
  },
  // Read again before writing, even when a storage event is still queued.
  canWrite(read){
   const pair=read();
   if(!changed(pair))return true;
   analysisNote(result,'analysisConflict');
   return confirm(chartText('analysisOverwrite'))&&JSON.stringify(pair)===JSON.stringify(read());
  }
 };
}
const rangeFields=analysisFields('trendTargetLower','trendTargetUpper','trendTargetError');
const photonFields=analysisFields('photonLux','photonPpfd','photonCalibrationResult');
let historySummaryRequest=0, historyTargetKey='', historyTargets=new Map();
const temporaryTargets=new Map(),maxHistoryTargets=64;
function historyTargetsStorageKey(cubeId){return 'grova.history.analysis-ranges.v1:'+cubeId;}
function loadHistoryTargets(cubeId){
 historyTargetKey='';
 temporaryTargets.clear();
 historyTargets=readHistoryTargets(cubeId)||new Map();
}
function readHistoryTargets(cubeId){
 if(!cubeId)return null;
 const targets=new Map();
 let raw;
 try{raw=localStorage.getItem(historyTargetsStorageKey(cubeId));}catch{return null;}
 try{
  const ranges=JSON.parse(raw);
  if(!Array.isArray(ranges))return targets;
  for(const entry of ranges.slice(-maxHistoryTargets)){
   if(!Array.isArray(entry))continue;
   const [key,target]=entry;
   if(typeof key==='string'&&key.length<=160&&typeof target?.lower==='string'&&target.lower.trim()&&
      typeof target.upper==='string'&&target.upper.trim()&&Number.isFinite(Number(target.lower))&&
      Number.isFinite(Number(target.upper))&&Number(target.lower)<=Number(target.upper)){
    targets.set(key,{lower:target.lower,upper:target.upper});
   }
  }
 }catch(e){/* Ignore malformed data. */}
 return targets;
}
function setHistoryRange(targets,key,target){
 targets.delete(key);
 if(target)targets.set(key,target);
 if(targets.size>maxHistoryTargets)targets.delete(targets.keys().next().value);
}
function syncHistoryTargets(){
 const stored=readHistoryTargets(state?.cube_id);
 if(stored){
  historyTargets=new Map(stored);
  // Session-only edits survive unrelated changes and never leak into other saves.
  for(const [key,{base,value}] of temporaryTargets){
   if(JSON.stringify(stored.get(key))!==base)temporaryTargets.delete(key);
   else setHistoryRange(historyTargets,key,value);
  }
 }
 return stored;
}
function rangePair(){
 const target=historyTargets.get(historyTargetKey);
 return target?[target.lower,target.upper]:null;
}
function configuredHistoryRange(series){
 if(!connected||state?.equipment_settings_ok!==true||series?.kind!=='sensor')return {};
 const devices=[...(state.equipment||[]),...(state.fan_ports||[]).filter(fan=>fan.enabled)];
 let range=null;
 for(const device of devices){
  if(device.mode!=='automatic')continue;
  for(const rule of device.automation?.rules||[]){
   const {source,signal,minimum,maximum}=rule;
   if(source!==series.source||signal!==series.signal||!Number.isFinite(minimum)||
      !Number.isFinite(maximum)||minimum>=maximum)continue;
   if(range&&(range.lower!==minimum||range.upper!==maximum))return {conflict:true};
   range={lower:minimum,upper:maximum};
  }
 }
 return {range};
}
function updateCardTargets(){
 for(const label of el('signals').querySelectorAll('[data-target]')){
  const target=historyTargets.get(label.dataset.target);
  label.hidden=!target;
  if(!target)continue;
  const {lower,upper}=target,value=Number(label.dataset.value);
  const position=value<Number(lower)?uiText('below'):value>Number(upper)?uiText('above'):uiText('within');
  label.textContent=position+uiText('analysisRange')+uiMeasure(lower)+'–'+uiMeasure(upper,label.dataset.unit);
 }
}
let lightThreshold=null,historySpikeDelta=null;
function clearHistoryTarget(){
 applyHistoryTarget(true);
}
function applyHistoryTarget(clear=false){
 const lower=el('trendTargetLower').value,upper=el('trendTargetUpper').value,error=el('trendTargetError');
 const key=historyTargetKey,cube=state?.cube_id;
 if(!key||key!==el('trendSeries').value||!cube)return;
 const target=clear||(!lower&&!upper)?null:{lower,upper};
 if(target&&(!lower||!upper||!Number.isFinite(Number(lower))||!Number.isFinite(Number(upper))||Number(lower)>Number(upper))){
  analysisNote(error,'badLimits');
  return;
 }
 let stored;
 if(rangeFields.canWrite(()=>{stored=syncHistoryTargets();return rangePair();})){
  const base=JSON.stringify(stored?.get(key));
  setHistoryRange(historyTargets,key,target);
  rangeFields.sync(rangePair(),true);
  if(stored){
   setHistoryRange(stored,key,target);
   try{
    localStorage.setItem(historyTargetsStorageKey(cube),JSON.stringify([...stored]));
    temporaryTargets.delete(key);
   }catch{stored=null;}
  }
  if(!stored){
   temporaryTargets.set(key,{base,value:target});
   analysisNote(error,'referenceTemporary');
  }
 }
 updateCardTargets();
 drawHistory();
 refreshHistorySummary();
}
let activePhotonKey='';
const temporaryPhotonReferences=new Map();
function photonKey(source){
 return source&&state?.cube_id?'grova.photon-reference.v1:'+state.cube_id+':'+source:'';
}
function validPhotonPair(pair){
 return Array.isArray(pair)&&pair.length===2&&pair.every(x=>Number.isFinite(x)&&x>0)&&
  Number.isFinite(pair[1]/pair[0])&&pair[1]/pair[0]>0;
}
function photonReference(source){
 const key=photonKey(source);
 if(!key)return null;
 let raw;
 try{raw=localStorage.getItem(key);}catch{}
 const temp=temporaryPhotonReferences.get(key);
 if(temp&&(raw===undefined||temp.base===raw))return temp.value;
 temporaryPhotonReferences.delete(key);
 try{const pair=JSON.parse(raw);return validPhotonPair(pair)?pair:null;}catch(e){return null;}
}
function showPhotonCalibration(series){
 const source=series?.signal==='light.lux'?series.source:null,key=photonKey(source);
 el('photonCalibrationForm').hidden=!key;
 const pair=photonReference(source);
 photonFields.sync(pair,activePhotonKey!==key);
 activePhotonKey=key;
 el('removePhotonCalibration').disabled=!pair;
}
function savePhotonCalibration(clear){
 const key=activePhotonKey,source=historyData?.series.find(s=>seriesKey(s)===el('trendSeries').value&&s.signal==='light.lux')?.source;
 if(!key||key!==photonKey(source))return;
 const pair=clear?null:[Number(el('photonLux').value),Number(el('photonPpfd').value)];
 const result=el('photonCalibrationResult');
 if(!clear&&!validPhotonPair(pair)){analysisNote(result,'badReference');return;}
 if(!photonFields.canWrite(()=>photonReference(source))){renderHistoryAnalysis();return;}
 photonFields.sync(pair,true);
 let base;
 try{
  base=localStorage.getItem(key);
  if(clear)localStorage.removeItem(key);else localStorage.setItem(key,JSON.stringify(pair));
  temporaryPhotonReferences.delete(key);
  analysisNote(result,clear?'referenceRemoved':'referenceSaved');
 }catch(e){
  temporaryPhotonReferences.set(key,{base,value:pair});
  analysisNote(result,'referenceTemporary');
 }
 el('removePhotonCalibration').disabled=clear;
 renderHistoryAnalysis();
}
window.addEventListener('storage',event=>{
 if(!state?.cube_id||!isLocalStorageEvent(event))return;
 const key=event.key;
 if(key===null||key===historyTargetsStorageKey(state.cube_id)){
  const before=rangePair();
  syncHistoryTargets();
  updateCardTargets();
  drawHistory();
  if(JSON.stringify(before)!==JSON.stringify(rangePair()))refreshHistorySummary();
 }
 if(activePhotonKey&&(key===null||key===activePhotonKey)){
  showPhotonCalibration(historyAnalysis?.series);
  renderHistoryAnalysis();
 }
 if(periodResult?.series.signal==='light.lux'&&(key===null||key===photonKey(periodResult.series.source)))
  renderPeriodHistory(periodResult.series,periodResult.data);
});
function calibratedPpfd(source,lux){
 const pair=photonReference(source);
 if(!pair||!Number.isFinite(lux)||lux<0)return null;
 const ppfd=lux*(pair[1]/pair[0]);
 return Number.isFinite(ppfd)?ppfd:null;
}
function photonIntegral(source,luxHours){
 const pair=photonReference(source);
 if(!pair||!Number.isFinite(luxHours)||luxHours<0)return null;
 const dose=luxHours*(pair[1]/pair[0])*0.0036;
 return Number.isFinite(dose)?dose:null;
}
function applyLightThreshold(){
 const value=el('lightThreshold').value;
 lightThreshold=value===''?null:value;
 refreshHistorySummary();
}
function applyHistorySpikeDelta(){
 const value=el('trendSpikeDelta').value;
 if(value&&(!Number.isFinite(Number(value))||Number(value)<=0)){
  historySpikeDelta=null;++historySummaryRequest;clearSpikeReview();
  analysisNote(el('trendSpikeResult'),'badSpike');
  return;
 }
 historySpikeDelta=value||null;
 refreshHistorySummary();
}
function historyDuration(seconds){
 if(seconds<60)return measure(seconds,'s');
 const minutes=Math.floor(seconds/60);
 return minutes+' min '+measure(seconds-minutes*60,'s');
}
let activeSpikeReview='',acknowledgedSpikeReview='',spikeReviewTimer=0;
let lastSpikeKey='',spikeExpiresAt=0;
function clearSpikeReview(){
 clearTimeout(spikeReviewTimer);activeSpikeReview='';
 el('spikeReview').hidden=true;
}
function acknowledgeSpikeReview(){
 acknowledgedSpikeReview=activeSpikeReview;
 clearSpikeReview();
}
function showSpikeReview(series,data){
 const latest=data.spikes.latest;
 if(!latest||!state?.cube_id||!state.boot_session_id)return;
 const age=(data.latest_uptime_ms-latest.uptime_ms)>>>0;
 if(age>=300000)return;
 const key=JSON.stringify([state.cube_id,state.boot_session_id,seriesKey(series),latest.uptime_ms,latest.value,latest.baseline]);
 const now=performance.now(),expiresAt=now+300000-age;
 spikeExpiresAt=key===lastSpikeKey?Math.min(spikeExpiresAt,expiresAt):expiresAt;
 lastSpikeKey=key;
 if(key===acknowledgedSpikeReview||now>=spikeExpiresAt)return;
 activeSpikeReview=key;
 el('spikeReview').hidden=false;
 spikeReviewTimer=setTimeout(clearSpikeReview,spikeExpiresAt-now);
}
let historyAnalysis=null;
function analysisNote(node,key=''){
 node.dataset.analysisNote=key;
 node.textContent=key?chartText(key):'';
}
function renderHistoryAnalysis(){
 const view=historyAnalysis;
 if(!view||trendHistoryTier())return;
 const {series,target,range,conflict,query,data}=view;
 const t=chartText,m=periodMeasure,locale=eventLanguages[periodLanguage];
 const summary=el('trendWindowSummary'),targetSummary=el('trendTargetSummary');
 const spikeResult=el('trendSpikeResult'),thresholdResult=el('lightThresholdResult');
 const source=el('trendTargetSource');
 source.textContent=view.custom?t('customRange'):conflict?t('conflictRange'):range
  ?t('ruleRange')+m(range.lower,series.unit)+t('analysisTo')+m(range.upper,series.unit)+'.':'';
 source.hidden=!source.textContent;
 if(!query)return;
 const unit=u=>u==='pp'?locale.percentagePoints:unitLabel(u);
 const changeUnit=series.unit==='%'?'pp':series.unit;
 el('trendTargetUnit').textContent='('+unit(series.unit)+')';
 el('trendSpikeUnit').textContent='('+unit(changeUnit)+')';
 const spikesRequested=query.has('spike_delta');
 if(!data){
  summary.textContent=t(view.failed?'analysisFailed':'analysisLoading');
  targetSummary.textContent=target&&!view.failed?t('targetLoading'):'';
  if(view.failed&&spikesRequested)spikeResult.textContent=t('spikeFailed');
  return;
 }
 const duration=s=>s<60?m(s,'s'):Math.floor(s/60)+' min '+m(s%60,'s');
 const since=tick=>t('ago').replace('{time}',duration(((data.latest_uptime_ms-tick)>>>0)/1000));
 const signed=v=>(v>0?'+':'')+m(v,changeUnit);
 if(data.target){
  const r=data.target;
  targetSummary.textContent=t('inRange')+duration(r.inside_s)+' · '+t('outRange')+duration(r.outside_s)+
   ' · '+t('timeUnknown')+duration(r.unknown_s);
 }
 if(spikesRequested&&historySpikeDelta!==null){
  const spikes=data.spikes;
  if(!data.current||!spikes?.checked)spikeResult.textContent=t('needSpikes');
  else{
   const latest=spikes.latest;
   spikeResult.textContent=spikes.count+t('outliers')+' · '+spikes.checked+t('checked');
   if(latest){
    // Keep close readings and their review threshold distinguishable.
    const pair=(a,b,u,digits)=>{
     while(digits<17&&a.toPrecision(digits)===b.toPrecision(digits))digits++;
     return [a,b].map(v=>v.toLocaleString(locale.locale,{maximumSignificantDigits:digits})+' '+unit(u));
    };
    const [value,baseline]=pair(latest.value,latest.baseline,data.unit,6);
    spikeResult.textContent+=' · '+t('lastSeen')+since(latest.uptime_ms)+
     ' · '+value+t('expectedValue')+baseline;
    if(activeSpikeReview){
     const [delta,threshold]=pair(Math.abs(latest.value-latest.baseline),Number(query.get('spike_delta')),changeUnit,4);
     el('spikeReviewText').textContent=series.source+' · '+t('spikeReview')+delta+t('spikeThreshold')+threshold+'.';
    }
   }
  }
 }
 const coverage=[data.samples_valid+t('ofTotal')+data.samples_expected+t('validReadings')];
 const filter=data.trailing_filter;
 if(filter&&Number(query.get('filter_samples'))===filter.samples){
  coverage.push(t('rawValue')+m(filter.raw,data.unit),t('medianLast')+filter.samples+
   (Number.isFinite(filter.median)?t('pointCount')+m(filter.median,data.unit):t('readingsMissing')));
 }
 const exposure=data.light_exposure;
 if(data.current&&series.signal==='light.lux'&&exposure){
  const precise=v=>v.toLocaleString(locale.locale,{maximumSignificantDigits:4});
  const ppfd=calibratedPpfd(series.source,exposure.latest_lux);
  if(ppfd!==null)coverage.push(t('lightLast')+m(exposure.latest_lux,'lx'),t('lightPpfd')+precise(ppfd)+' µmol/m²/s');
  if(Number.isFinite(exposure.threshold_lux)){
   const parts=[t('atLeast')+m(exposure.threshold_lux,'lx')+' '+duration(exposure.at_or_above_s),
    t('underLux')+duration(exposure.below_s),t('timeUnknown')+duration(exposure.unknown_s)];
   const transitions=exposure.transitions,latest=transitions?.latest;
   if(latest&&['rising','falling'].includes(latest.direction)){
    parts.push(t('lastLight')+t(latest.direction==='rising'?'lightUp':'lightDown'),since(latest.uptime_ms),
     m(latest.before_lux,'lx')+' → '+m(latest.after_lux,'lx'));
   }else if(transitions?.checked>0)parts.push(t('noLightChange'));
   thresholdResult.textContent=parts.join(' · ');
  }
  coverage.push(Number.isFinite(exposure.lux_hours)?m(exposure.lux_hours,'lx·h'):t('needLight'));
  const photons=photonIntegral(series.source,exposure.lux_hours);
  if(photons!==null)coverage.push(t('photonAmount')+precise(photons)+' mol/m²');
  coverage.push(t('observedTime')+duration(exposure.observed_s),t('timeUnknown')+duration(exposure.unknown_s));
 }
 const stats=[];
 if(!data.current)stats.push(t('oldReadings'));
 else if(data.mean===null)stats.push(t('needReadings'));
 else{
  stats.push(t('analysisMean')+m(data.mean,data.unit),'Min '+m(data.minimum,data.unit),'Max '+m(data.maximum,data.unit));
  if(Number.isFinite(data.median))stats.push('Median '+m(data.median,data.unit));
  if(Number.isFinite(data.standard_deviation))stats.push(t('deviation')+m(data.standard_deviation,changeUnit));
  stats.push(data.change===null?t('noChangeValue'):t('changeValue')+signed(data.change));
  if(Number.isFinite(data.rate_per_minute))stats.push(signed(data.rate_per_minute)+t('overSpan')+duration(data.change_span_s));
 }
 stats.push(data.current&&Number.isFinite(data.trend_per_minute)?t('linearTrend')+signed(data.trend_per_minute)+'/min':t('noTrend'));
 const estimate=data.temperature_estimate;
 if(estimate)stats.push(data.current&&Number.isFinite(estimate.value)
  ?t('forecast')+m(estimate.ahead_s/60,'min')+t('ahead')+m(estimate.value,data.unit):t('noForecast'));
 summary.textContent=[...stats,...coverage].join(' · ');
}
function validAnalysisResponse(data,series,query){
 const minutes=Number(query.get('minutes')),seconds=minutes*60;
 if(data?.capture!==undefined&&(!state?.cube_id||!state.boot_session_id||
    data.capture?.cube_id!==state.cube_id||data.capture.boot_session_id!==state.boot_session_id))return false;
 if(data?.source!==series.source||data.signal!==series.signal||data.unit!==series.unit||
    data.window_min!==minutes||typeof data.current!=='boolean'||!isUint32(data.latest_uptime_ms)||
    data.samples_expected!==minutes*2||!isUint32(data.samples_valid)||data.samples_valid>data.samples_expected)return false;
 // The response echoes decimal bounds through ArduinoJson. Time totals
 // have millisecond resolution and must account for the entire window.
 const matches=(key,value)=>query.has(key)&&Number.isFinite(value)&&
  Math.abs(Number(query.get(key))-value)<=Math.abs(value)*1e-8;
 const covers=(duration,...parts)=>parts.every(v=>Number.isFinite(v)&&v>=0)&&
  Math.abs(parts.reduce((a,b)=>a+b,0)-duration)<0.0005;
 const target=data.target;
 if(query.has('lower')||target!==undefined){
  if(!matches('lower',target?.lower)||!matches('upper',target?.upper)||
     !covers(seconds,target.inside_s,target.outside_s,target.unknown_s))return false;
 }
 const light=data.light_exposure;
 if(series.signal==='light.lux'){
  if(!light||!covers(seconds,light.observed_s,light.unknown_s))return false;
  if(query.has('light_threshold_lux')||light.threshold_lux!==undefined){
   if(!matches('light_threshold_lux',light.threshold_lux)||
      !covers(light.observed_s,light.at_or_above_s,light.below_s))return false;
  }
 }else if(light!==undefined)return false;
 const estimate=data.temperature_estimate;
 if(estimate!==undefined&&(series.signal!=='climate.temperature_c'||minutes!==5||estimate?.ahead_s!==300||
    (estimate.value!==null&&(!data.current||data.samples_valid!==10||!Number.isFinite(estimate.value)))))return false;
 const spikes=data.spikes;
 if(query.has('spike_delta')||spikes!==undefined){
  if(!matches('spike_delta',spikes?.minimum_delta)||spikes.minimum_delta<=0||
     !isUint32(spikes.checked)||spikes.checked>Math.max(0,data.samples_valid-4)||
     (!data.current&&spikes.checked)||!isUint32(spikes.count)||spikes.count>spikes.checked)return false;
  const latest=spikes.latest;
  if(!spikes.count){
   if(latest!==null)return false;
  }else{
   // The centre needs two 30 s captures on each side inside the window.
   if(!isUint32(latest?.uptime_ms)||!Number.isFinite(latest.value)||!Number.isFinite(latest.baseline))return false;
   const age=(data.latest_uptime_ms-latest.uptime_ms)>>>0;
   const delta=Math.abs(latest.value-latest.baseline);
   const rounding=Number.EPSILON*Math.max(Math.abs(latest.value),Math.abs(latest.baseline),delta);
   if(age<60000||age+60000>=seconds*1000||!Number.isFinite(delta)||
      delta-Number(query.get('spike_delta'))<=rounding)return false;
   if(data.minimum!=null||data.maximum!=null){
    if(![data.minimum,data.maximum].every(Number.isFinite)||
       [latest.value,latest.baseline].some(n=>n<data.minimum||n>data.maximum))return false;
   }
  }
 }
 return !query.has('filter_samples')||data.trailing_filter?.samples===Number(query.get('filter_samples'));
}
async function refreshHistorySummary(){
 if(document.hidden)return;
 clearSpikeReview();
 historyAnalysis=null;
 const serial=++historySummaryRequest;
 if(trendHistoryTier())return;
 const selected=el('trendSeries').value;
 const series=historyData?.series.find(item=>seriesKey(item)===selected);
 analysisNote(el('trendSpikeResult'));
 el('lightThresholdResult').textContent='';
 const changed=selected!==historyTargetKey;
 if(changed){
  historyTargetKey=selected;
  lightThreshold=null;
  historySpikeDelta=null;
  el('lightThreshold').value='';
  el('trendSpikeDelta').value='';
 }
 const historyTarget=historyTargets.get(selected);
 rangeFields.sync(rangePair(),changed);
 el('trendTargetForm').hidden=!series;
 el('clearTrendTarget').disabled=!historyTarget;
 el('lightThresholdForm').hidden=series?.signal!=='light.lux';
 showPhotonCalibration(series);
 el('trendSpikes').hidden=series?.kind!=='sensor';
 const {range,conflict}=configuredHistoryRange(series);
 const target=historyTarget||range;
 const view=historyAnalysis={series,target,range,conflict,custom:!!historyTarget};
 if(!series||!connected||!['overview','history'].includes(currentView)){
  el('trendWindowSummary').textContent=el('trendTargetSummary').textContent='';
  renderHistoryAnalysis();
  return;
 }
 const query=new URLSearchParams({source:series.source,signal:series.signal,minutes:el('trendWindow').value,
  ...(target||{}),
  ...(el('trendFilter').value!=='0'?{filter_samples:el('trendFilter').value}:{}),
  ...(series.kind==='sensor'&&historySpikeDelta!==null?{spike_delta:historySpikeDelta}:{}),
  ...(series.signal==='light.lux'&&lightThreshold!==null?{light_threshold_lux:lightThreshold}:{})});
 view.query=query;
 renderHistoryAnalysis();
 try{
  const result=await readHistory('summary','/api/v1/history/summary?'+query,()=>serial===historySummaryRequest);
  if(!result)return;
  const {response,data}=result;
  if(serial!==historySummaryRequest||!connected)return;
  if(!response.ok||!validAnalysisResponse(data,series,query))throw Error();
  view.data=data;
  if(query.has('spike_delta'))showSpikeReview(series,data);
  renderHistoryAnalysis();
 }catch(error){
  if(serial!==historySummaryRequest)return;
  clearSpikeReview();
  view.data=null;view.failed=true;
  renderHistoryAnalysis();
 }
}
