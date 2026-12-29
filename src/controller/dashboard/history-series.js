function seriesLabel(s){if(s.kind==='sensor')return (signalNames[s.signal]||s.signal)+' · '+displaySignalSource(s.source,s.signal);const port=state?.output_capabilities?.find(c=>c.id===s.source);return (port?portLabel(port):s.source==='FAN1'?'PWM-Lüfter 1':s.source==='FAN2'?'PWM-Lüfter 2':s.source)+' · Ansteuerung';}
function seriesKey(s){return s.source+'|'+s.signal;}
function openHistorySeries(key){
 if(trendHistoryTier()&&trendAggregateCatalog?.some(series=>seriesKey(series)===key)){
  el('trendSeries').value=key;
  if(currentView!=='history')showView('history');
  changeTrendSeries();
  el('trendSeries').focus();
  return;
 }
 if(trendHistoryTier()){el('trendRange').value='60';changeTrendRange();}
 const select=el('trendSeries');
 select.value=key;
 refreshHistoryComparison();
 if(currentView!=='history')showView('history');
 drawHistory();
 refreshHistorySummary();
 select.focus();
}
function liveHistoryByKey(){
 const series=new Map();
 for(const item of historyData?.series||[])series.set(seriesKey(item),item);
 return series;
}
function updateCardTrends(byKey=liveHistoryByKey()){
 const samples=historyData?.samples.slice(-11);
 const fresh=historyFetchedAt!==null&&performance.now()-historyFetchedAt<=60000;
 const collecting=fresh&&samples?.length<11;
 const span=samples?.length===11?(samples[10].uptime_ms-samples[0].uptime_ms)>>>0:0;
 const continuous=span>=300000&&span<=315000&&samples.slice(1).every((sample,i)=>{
  const gap=(sample.uptime_ms-samples[i].uptime_ms)>>>0;
  return gap>=30000&&gap<=45000;
 });
 for(const label of el('signals').querySelectorAll('[data-trend]')){
  const series=byKey.get(label.dataset.trend);
  const values=series?.values?.slice(-11);
  const ready=fresh&&continuous&&values?.length===11&&values.every(Number.isFinite);
  label.hidden=!collecting&&!ready;
  if(label.hidden)continue;
  const curve=label.lastElementChild;
  curve.hidden=!ready;
  const caption=label.firstElementChild;
  if(!ready){
   const count=samples.reduce((sum,_,i)=>sum+Number(Number.isFinite(values?.[i])),0);
   const text=uiText('collecting')+count+' / 11';
   if(caption.textContent!==text)caption.textContent=text;
   continue;
  }
  const change=Number((values[10]-values[0]).toFixed(1));
  const text=uiText('approx')+(change>0?'+':'')+uiMeasure(change,series.unit==='%'?'pp':series.unit);
  if(caption.textContent!==text)caption.textContent=text;
  // Live status arrives more often than the 30-second history samples.
  const color=getComputedStyle(label).color;
  const drawing=JSON.stringify([color,values,samples.map(s=>s.uptime_ms)]);
  if(curve.drawing===drawing)continue;
  const ctx=curve.getContext('2d');
  if(!ctx)continue;
  curve.drawing=drawing;
  const low=Math.min(...values),range=Math.max(...values)-low;
  const width=curve.width,height=curve.height;
  ctx.clearRect(0,0,width,height);
  ctx.beginPath();
  values.forEach((value,i)=>{
   const elapsed=(samples[i].uptime_ms-samples[0].uptime_ms)>>>0;
   const x=1+elapsed*(width-2)/span;
   const y=range?height-2-(value-low)*(height-4)/range:height/2;
   if(i===0)ctx.moveTo(x,y);
   else ctx.lineTo(x,y);
  });
  ctx.strokeStyle=color;
  ctx.lineWidth=1.5;
  ctx.stroke();
  ctx.lineTo(width-1,height);ctx.lineTo(1,height);ctx.closePath();
  ctx.globalAlpha=.09;ctx.fillStyle=ctx.strokeStyle;ctx.fill();ctx.globalAlpha=1;
 }
 el('trendPeriod').hidden=!el('signals').querySelector('[data-trend]:not([hidden]) canvas:not([hidden])');
}
function trendCatalog(){
 return (trendHistoryTier()?trendAggregateCatalog:historyData?.series)||[];
}
function fillTrendPicker(select,choices,emptyLabel){
 const previous=select.value,caption=select.selectedOptions[0]?.textContent;
 const options=choices.map(series=>new Option(periodLabel(series),seriesKey(series)));
 if(emptyLabel)options.unshift(new Option(emptyLabel,''));
 if(previous&&!choices.some(s=>seriesKey(s)===previous)){
  // Keep the source visible and selectable again if the next catalog contains it.
  const unavailable=new Option(caption,previous);
  unavailable.disabled=true;
  options.push(unavailable);
 }
 select.replaceChildren(...options);
 if(previous)select.value=previous;
}
function renderTrendSeries(catalog){
 const sorted=[...catalog].sort((a,b)=>(a.kind==='sensor'?0:1)-(b.kind==='sensor'?0:1));
 fillTrendPicker(el('trendSeries'),sorted);
 refreshHistoryComparison();
}
function showLiveHistory(){
 if(historyData){
  renderTrendSeries(historyData.series);
  const missing=el('trendSeries').selectedOptions[0]?.disabled;
  chartStatusText(!connected?'offline':historyFetchedAt===null?'stale':
   !historyData.samples.length?'emptyTier':missing?'missingSeries':'live');
 }else chartStatusText(connected?'loading':'offline');
 syncPidPreview();
 drawHistory();
 refreshHistorySummary();
}
function validLiveHistory(h,identified=false,single=false){
 if(!onlyFields(h,'volatile','capacity','interval_s','max_series','omitted','samples','series',...(identified?['capture']:[]))||
    h.volatile!==true||h.capacity!==120||h.interval_s!==30||h.max_series!==64||!isUint32(h.omitted)||
    !Array.isArray(h.samples)||h.samples.length>h.capacity||!Array.isArray(h.series)||h.series.length>h.max_series||
    (identified&&!onlyFields(h.capture,'cube_id','boot_session_id'))||(single&&h.series.length!==1))return false;
 const seen=new Set();
 let previous;
 for(const sample of h.samples){
  if(!onlyFields(sample,'uptime_ms','epoch_s')||!isUint32(sample.uptime_ms)||
     (sample.epoch_s!==null&&(!isUint32(sample.epoch_s)||!sample.epoch_s)))return false;
  const elapsed=(sample.uptime_ms-previous)>>>0;
  if(previous!==undefined&&(!elapsed||elapsed>=0x80000000))return false;
  previous=sample.uptime_ms;
 }
 const label=v=>typeof v==='string'&&v.trim().length>0&&!/[|\x00-\x1f\x7f]/.test(v);
 for(const s of h.series){
  if(!onlyFields(s,'kind','source','signal','unit','values',...(single?['sample_age_ms']:[]))||
     ![s.source,s.signal,s.unit].every(label)||seen.has(seriesKey(s))||
     !Array.isArray(s.values)||s.values.length!==h.samples.length||
     !s.values.every(v=>v===null||(Number.isFinite(v)&&Math.abs(v)<=3.4028235e38)))return false;
  seen.add(seriesKey(s));
  if(s.kind==='output'){
   if(single||!comparisonPorts.includes(s.source)||s.signal!=='actuation.percent'||s.unit!=='%'||
      !s.values.every(v=>v===null||(v>=0&&v<=100)))return false;
  }else if(s.kind!=='sensor'||s.signal==='actuation.percent')return false;
  if(single&&(!Array.isArray(s.sample_age_ms)||s.sample_age_ms.length!==h.samples.length||
     !s.sample_age_ms.every((age,i)=>age===null||(isUint32(age)&&age<10000&&s.values[i]!==null))))return false;
 }
 return true;
}
// The Core retains one history response at a time. Only keep the newest
// waiting read for each type of history request. Status
// and control never pass through this queue.
const historyReads=new Map();
let historyReading=false;
function readHistory(kind,url,selected=()=>true){
 const session=historySession,visibility=statusVisibilityEpoch;
 const current=()=>session===historySession&&visibility===statusVisibilityEpoch&&connected&&!document.hidden&&
  (kind==='sensorHealth'?['overview','sensors']:['overview','history']).includes(currentView)&&selected();
 return new Promise((resolve,reject)=>{
  historyReads.get(kind)?.resolve(null);
  historyReads.set(kind,{url,current,resolve,reject});
  if(!historyReading)drainHistoryReads();
 });
}
async function drainHistoryReads(){
 historyReading=true;
 while(historyReads.size){
  const [kind,{url,current,resolve,reject}]=historyReads.entries().next().value;
  historyReads.delete(kind);
  try{
   if(!current()){resolve(null);continue;}
   let result=await apiRequest(url,{cache:'no-store'});
   // Another client can hold the Core's slot. Retry only its explicit
   // one-second busy response and only while this selection is current.
   if(result.response.status===503&&result.data?.error==='HISTORY_BUSY'&&
      result.response.headers.get('Retry-After')==='1'&&current()){
    await new Promise(done=>setTimeout(done,1000));
    if(!current()){resolve(null);continue;}
    result=await apiRequest(url,{cache:'no-store'});
   }
   resolve(current()?result:null);
  }catch(error){
   if(current())reject(error);else resolve(null);
  }
 }
 historyReading=false;
}
async function refreshHistory(){
 if(document.hidden||!['overview','history'].includes(currentView))return;
 if(!connected){chartStatusText('offline');return;}
 if(trendHistoryTier()&&!trendAggregateBusy&&performance.now()-trendAggregateAt>=60000)loadTrendAggregate();
 if(historyBusy)return;
 historyBusy=true;
 const session=historySession,visibility=statusVisibilityEpoch;
 try{
  const result=await readHistory('live','/api/v1/history');
  if(!result)return;
  const {response,data:h}=result;
  if(session!==historySession||visibility!==statusVisibilityEpoch||!connected)return;
  if(!response.ok||!validLiveHistory(h))throw Error('Verlauf momentan nicht verfügbar.');
  historyData=h;historyReceivedAt=new Date();historyFetchedAt=performance.now();
  el('trendLiveJson').disabled=!h.samples.length||!h.series.length;
  syncClimateScore();
  updateCardTrends();
  const keys=new Set(h.series.map(seriesKey));
  for(const link of document.querySelectorAll('#signals [data-series],#sensorCard [data-series],#deviceState [data-series]')){
   link.hidden=!keys.has(link.dataset.series);
  }
  if(!trendHistoryTier())showLiveHistory();
 }catch(e){
  if(session!==historySession)return;
  historyFetchedAt=null;updateCardTrends();
  if(!trendHistoryTier())chartStatusText(connected?(historyData?'stale':'unavailable'):'offline');
 }finally{
  historyBusy=false;
  if(session!==historySession||visibility!==statusVisibilityEpoch)refreshHistory();
 }
}
let recipeReport=null,pidReport=null,scoreReport=null;
function renderRecipe(){
 if(!recipeReport)return;
 const r=recipeReport,t=chartText,m=periodMeasure,result=el('historyRecipeResult');
 if(r.error){
  result.textContent=t(r.error)+(isUint32(r.tick)?t('atTick').replace('{tick}',r.tick):'')+'.';
  return;
 }
 result.textContent=r.signal+' · '+t('recipeLast')+(Number.isFinite(r.last)?m(r.last,r.unit):t('recipeUnknown'))+
  ' · '+t('recipeValid')+r.count+t('ofTotal')+r.total+
  (r.count?' · Minimum: '+m(r.min,r.unit)+' · Maximum: '+m(r.max,r.unit):'');
}
function renderPidReport(){
 if(!pidReport)return;
 const {percent:values,uptimes_ms:ticks,gaps,tracked,limited}=pidReport,t=chartText;
 const list=el('pidSamples').querySelector('ol');
 list.replaceChildren();
 for(const [i,value] of values.entries()){
  const item=document.createElement('li');
  item.textContent=Math.round(((ticks.at(-1)-ticks[i])>>>0)/1000)+t('pidAgo')+' · '+
   (value===null?t('pidGap'):periodMeasure(value,'%'));
  list.append(item);
 }
 el('pidSamples').hidden=false;
 el('pidResult').textContent=(gaps===values.length?t('pidEmpty'):values.length-gaps+t('pidValues'))+
  ' · '+gaps+t('pidGaps')+' · '+tracked+t('pidStarts')+' · '+limited+t('pidLimits');
}
function chartCaption(node,key){
 node.dataset.chartKey=key;
 node.textContent=chartText(key);
 return node;
}
function scoreInput(parent,key,value,min,max,step){
 const input=numberField(parent,'','',value,min,max,step);
 input.before(chartCaption(document.createElement('span'),key));
 return input;
}
function validAnalysisTicks(ticks,count,span=0x7fffffff){
 if(!Array.isArray(ticks)||ticks.length!==count||!ticks.every(isUint32))return false;
 let elapsed=0;
 for(let i=1;i<count;i++){
  const gap=(ticks[i]-ticks[i-1])>>>0;
  elapsed+=gap;
  if(!gap||elapsed>span)return false;
 }
 return true;
}
function validClimateScore(data,minutes,components,selected){
 if(data?.window_min!==minutes||data.minimum_coverage_percent!==75||!isUint32(data.latest_uptime_ms)||
    typeof data.current!=='boolean'||!Array.isArray(data.components)||data.components.length!==components.length)return false;
 // ArduinoJson rounds decimals. Preserve the sign and scale of small bounds.
 const same=(n,target)=>Number.isFinite(n)&&Math.abs(n-target)<=1e-8*Math.abs(target);
 const percentMatches=(n,target)=>Number.isFinite(n)&&n>=0&&n<=100&&Math.abs(n-target)<=1e-6;
 const total=components.reduce((sum,c)=>sum+c.weight,0),seconds=minutes*60;
 let points=0,complete=true;
 for(const [i,c] of components.entries()){
  const r=data.components[i],fraction=c.weight/total;
  if(r?.source!==c.source||r.signal!==c.signal||r.weight!==c.weight||
     !same(r.lower,c.lower)||!same(r.upper,c.upper)||!percentMatches(r.weight_percent,100*fraction)||
     !Number.isFinite(r.observed_s)||r.observed_s<0||r.observed_s>seconds||
     !Number.isFinite(r.inside_s)||r.inside_s<0||r.inside_s>r.observed_s||
     !percentMatches(r.coverage_percent,100*r.observed_s/seconds))return false;
  if(r.reason==='SERIES_MISSING'){
   if(r.unit!==null||r.observed_s!==0)return false;
  }else{
   const reason=!data.current?'STALE':r.observed_s*100<seconds*75?'INSUFFICIENT_COVERAGE':'OK';
   if(r.reason!==reason||r.unit!==selected[i].unit||(!data.current&&r.observed_s!==0))return false;
  }
  if(r.reason==='OK'){
   const percent=100*r.inside_s/r.observed_s;
   if(!percentMatches(r.in_range_percent,percent)||!percentMatches(r.points,percent*fraction))return false;
   points+=percent*fraction;
  }else{
   if(r.in_range_percent!==null||r.points!==null)return false;
   complete=false;
  }
 }
 return complete?percentMatches(data.score_percent,Math.min(100,points)):data.score_percent===null;
}
function renderClimateScore(){
 if(!scoreReport)return;
 const {data,selected}=scoreReport,m=periodMeasure,t=chartText;
 el('climateScoreResult').textContent=(Number.isFinite(data.score_percent)?t('scoreLabel')+m(data.score_percent,'%'):
  t('scoreIncomplete')+m(data.minimum_coverage_percent,'%')+'.')+' · '+m(data.window_min,'min');
 const reasons={SERIES_MISSING:'scoreAbsent',STALE:'scoreStale',INSUFFICIENT_COVERAGE:'scoreInsufficient'};
 const breakdown=el('climateScoreBreakdown');
 breakdown.replaceChildren();
 data.components.forEach((item,index)=>{
  const li=document.createElement('li');
  li.textContent=periodLabel(selected[index])+' · '+t('scoreWeight')+' '+m(item.weight_percent,'%')+
   ' · '+t('scoreCoverage')+m(item.coverage_percent,'%')+
   (Number.isFinite(item.points)?' · '+m(item.in_range_percent,'%')+t('scoreRange')+' · '+m(item.points)+t('scorePoints'):
    ' · '+t(reasons[item.reason]));
  breakdown.append(li);
 });
 breakdown.hidden=false;
}
let climateScoreGeneration=0,climateScoreBusy=false;
function climateScoreSeries(){return (historyData?.series||[]).filter(s=>s.kind==='sensor'&&s.signal.startsWith('climate.'));}
function clearClimateScore(message=''){
 ++climateScoreGeneration;
 scoreReport=null;
 analysisNote(el('climateScoreResult'),message);
 const breakdown=el('climateScoreBreakdown');breakdown.replaceChildren();breakdown.hidden=true;
}
function syncClimateScore(){
 if(!el('climateScore').open)return;
 const series=climateScoreSeries(),inputs=el('climateScoreInputs');
 const choices=series.map(s=>[seriesKey(s),periodLabel(s)+' ('+unitLabel(s.unit)+')']);
 const signature=JSON.stringify([periodLanguage,choices]);
 for(const select of inputs.querySelectorAll('select')){
  if(select.dataset.choices===signature)continue;
  const current=select.value;
  select.replaceChildren(new Option(chartText('scoreChoose'),''),...choices.map(([key,label])=>new Option(label,key)));
  if(choices.some(([key])=>key===current))select.value=current;
  else if(current)clearClimateScore();
  select.dataset.choices=signature;
 }
 for(const remove of inputs.querySelectorAll('button'))remove.disabled=inputs.childElementCount<2;
 el('climateScoreAdd').disabled=!connected||inputs.childElementCount>=Math.min(3,series.length);
 el('climateScoreSubmit').disabled=!connected||!series.length||climateScoreBusy;
}
function addClimateScoreComponent(focus=false){
 const inputs=el('climateScoreInputs');
 if(inputs.childElementCount>=3)return;
 const component=document.createElement('fieldset'),legend=document.createElement('legend');
 chartCaption(legend,'scoreTitle');
 const label=document.createElement('label'),select=document.createElement('select');
 label.append(chartCaption(document.createElement('span'),'scoreSeries'));select.required=true;label.append(select);component.append(legend,label);
 const fields=document.createElement('div');fields.className='grid';component.append(fields);
 const lower=scoreInput(fields,'scoreLower','','','','any'),upper=scoreInput(fields,'scoreUpper','','','','any');
 const weight=scoreInput(fields,'scoreWeight',1,1,100);
 [lower,upper,weight].forEach(input=>{input.required=true;});
 const remove=button(component,'',()=>{
  component.remove();clearClimateScore();syncClimateScore();inputs.querySelector('select')?.focus();
 });remove.type='button';chartCaption(remove,'scoreRemove');
 inputs.append(component);clearClimateScore();syncClimateScore();
 if(focus)select.focus();
}
let recipeGeneration=0;
function clearHistoryRecipe(message=''){
 recipeGeneration++;
 recipeReport=null;
 analysisNote(el('historyRecipeResult'),message);
}
function openHistoryRecipe(){
 const input=el('historyRecipeInput'),series=historyData?.series.find(s=>seriesKey(s)===el('trendSeries').value)||historyData?.series?.find(s=>s.kind==='sensor');
 if(!input.value&&series){
  const {source,signal}=series;
  const result=periodLanguage==='en'?'reading':'messwert';
  input.value=JSON.stringify({schema:1,definitions:{[result]:{source,signal}},result},null,2);
 }
}
async function calculateHistoryRecipe(){
 const input=el('historyRecipeInput'),result=el('historyRecipeResult'),body=input.value;
 clearHistoryRecipe();
 if(!connected){analysisNote(result,'toolOffline');return;}
 if(new TextEncoder().encode(body).length>8192){analysisNote(result,'recipeLength');return;}
 const generation=recipeGeneration,session=historySession,cube=state?.cube_id,boot=state?.boot_session_id;
 analysisNote(result,'recipeLoading');
 try{
  const {response,data}=await apiRequest('/api/v1/history/recipe',{method:'POST',headers:{'Content-Type':'application/json'},body});
  if(generation!==recipeGeneration||session!==historySession||!connected)return;
  analysisNote(result);
  if(!response.ok){
   const reasons={DIVISION_BY_ZERO:'divisionZero',NUMERIC_RANGE:'numberRange',INVALID_RECIPE:'invalidRecipe'};
   recipeReport={error:Object.hasOwn(reasons,data?.error)?reasons[data.error]:'recipeFailed',tick:data?.uptime_ms};
   renderRecipe();return;
  }
  if(!cube||!boot||cube!==data?.capture?.cube_id||boot!==data?.capture?.boot_session_id||
     data.schema!==1||typeof data.signal!=='string'||data.signal!==JSON.parse(body).result||typeof data.unit!=='string'||
     !Array.isArray(data.values)||data.values.length>120||!validAnalysisTicks(data.uptimes_ms,data.values.length)||
     !data.values.every(v=>v===null||Number.isFinite(v)))throw Error();
  const valid=data.values.filter(Number.isFinite);
  recipeReport={signal:data.signal,unit:data.unit,last:data.values.at(-1),total:data.values.length,
   count:valid.length,min:Math.min(...valid),max:Math.max(...valid)};
  renderRecipe();
 }catch(error){if(generation===recipeGeneration)analysisNote(result,'analysisFailed');}
}
let pidGeneration=0,pidBusy=false,pidContext='';
function clearPidPreview(){
 ++pidGeneration;
 pidReport=null;
 analysisNote(el('pidResult'));
 el('pidSamples').hidden=true;
 el('pidSamples').querySelector('ol').replaceChildren();
}
function syncPidPreview(){
 const source=connected&&state?.boot_session_id&&!trendHistoryTier()&&historyData?.series.find(
  s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 const context=source?JSON.stringify([state.cube_id,state.boot_session_id,state.equipment_revision,
  state.virtual_sensors?.revision,seriesKey(source),el('trendRange').value,historyData.samples.at(-1)?.uptime_ms]):'';
 if(context!==pidContext){pidContext=context;clearPidPreview();}
 el('pidSource').textContent=source?periodLabel(source)+' · '+el('trendRange').selectedOptions[0].textContent:
  chartText('pidSelect');
 el('pidSubmit').disabled=!source||pidBusy;
 return source;
}
async function calculatePidPreview(){
 const source=syncPidPreview();
 if(!source||pidBusy)return;
 clearPidPreview();
 const result=el('pidResult'),generation=pidGeneration;
 const q={source:source.source,signal:source.signal,minutes:Number(el('trendRange').value)};
 for(const [key,value] of new FormData(el('pidForm')))q[key]=key==='direction'?value:Number(value);
 if(!(q.min_percent<q.max_percent&&q.initial_percent>=q.min_percent&&q.initial_percent<=q.max_percent&&
      q.rate_pct_s>0&&(q.kp>0||q.ki>0))){
  analysisNote(result,'pidInvalid');return;
 }
 pidBusy=true;syncPidPreview();
 analysisNote(result,'pidBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/history/pid',{
   method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(q)
  });
  if(!syncPidPreview()||generation!==pidGeneration)return;
  const values=data?.percent,ticks=data?.uptimes_ms;
  if(!response.ok||data?.simulation!==true||data.cube_id!==state.cube_id||data.boot_session_id!==state.boot_session_id||
     data.source!==q.source||data.signal!==q.signal||!Array.isArray(values)||!values.length||values.length>120||
     !validAnalysisTicks(ticks,values.length,q.minutes*60000)||
     values.some(v=>v!==null&&(!Number.isFinite(v)||v<q.min_percent-1e-5||v>q.max_percent+1e-5))||
     values.filter(v=>v===null).length!==data.gaps||!isUint32(data.tracked)||!isUint32(data.limited)||
     data.tracked+data.gaps+data.limited>values.length)throw Error();
  pidReport=data;
  analysisNote(result);
  renderPidReport();
 }catch(e){
  if(generation===pidGeneration)analysisNote(result,'pidFailed');
 }finally{pidBusy=false;syncPidPreview();}
}
function openClimateScore(){
 if(!el('climateScoreInputs').childElementCount)addClimateScoreComponent();
 syncClimateScore();
}
async function calculateClimateScore(){
 if(!connected||climateScoreBusy)return;
 clearClimateScore();
 const series=climateScoreSeries(),fields=[...el('climateScoreInputs').children];
 const selected=fields.map(field=>series.find(s=>seriesKey(s)===field.querySelector('select').value));
 if(selected.some(s=>!s)||new Set(selected.map(seriesKey)).size!==selected.length){
  clearClimateScore('scoreDistinct');return;
 }
 const components=fields.map((field,index)=>{
  const [lower,upper,weight]=[...field.querySelectorAll('input')].map(input=>input.valueAsNumber);
  const {source,signal}=selected[index];return {source,signal,lower,upper,weight};
 });
 if(components.some(({lower,upper,weight})=>!Number.isFinite(lower)||!Number.isFinite(upper)||
    lower>upper||!Number.isInteger(weight)||weight<1||weight>100)){
  clearClimateScore('scoreInvalid');return;
 }
 const window_min=Number(el('climateScoreWindow').value),generation=climateScoreGeneration;
 climateScoreBusy=true;syncClimateScore();
 const result=el('climateScoreResult');analysisNote(result,'scoreBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/history/climate-score',{
   method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({window_min,components})
  });
  if(generation!==climateScoreGeneration||!connected)return;
  if(!response.ok||!validClimateScore(data,window_min,components,selected))throw Error();
  scoreReport={data,selected};
  analysisNote(result);
  renderClimateScore();
 }catch{
  if(generation===climateScoreGeneration)clearClimateScore('scoreFailed');
 }finally{climateScoreBusy=false;syncClimateScore();}
}
