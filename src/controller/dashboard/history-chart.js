const trendTiers={
 daily:{capacity:288,seconds:300},
 weekly:{capacity:336,seconds:1800},
 monthly:{capacity:720,seconds:3600}
};
function validBucketReport(data,series,tier){
 const spec=trendTiers[tier];
 if(!spec||!data||data.available===false||data.source!==series.source||data.signal!==series.signal||
    data.unit!==series.unit||('kind' in data&&data.kind!==series.kind)||
    ('interval_s' in data&&data.interval_s!==spec.seconds)||('capacity' in data&&data.capacity!==spec.capacity)||
    !Array.isArray(data.buckets)||data.buckets.length>spec.capacity)return false;
 const first=data.buckets[0]?.uptime_ms,step=spec.seconds*1000;
 let previous=-1;
 for(const b of data.buckets){
  if(!isUint32(b?.uptime_ms)||!isUint32(b.captures)||b.captures>spec.seconds/30||
     !isUint32(b.valid)||b.valid>b.captures)return false;
  // The retained range is shorter than one full uptime wrap.
  const offset=(b.uptime_ms-first)>>>0;
  if(offset<=previous||offset%step||offset>=step*spec.capacity)return false;
  previous=offset;
  if(b.epoch_s!=null&&(!isUint32(b.epoch_s)||!b.epoch_s))return false;
  if('time_consistent' in b&&typeof b.time_consistent!=='boolean')return false;
  const stats=[b.minimum,b.mean,b.maximum];
  if(b.valid===0?stats.some(v=>v!==null):!stats.every(Number.isFinite)||b.minimum>b.mean||b.mean>b.maximum)return false;
 }
 return true;
}
let trendAggregate=null,trendAggregateCatalog=null,trendAggregateRequest=0;
let trendAggregateAt=-Infinity,trendAggregateBusy=false;
function trendHistoryTier(){
 const range=el('trendRange').value;
 return Object.hasOwn(trendTiers,range)?range:null;
}
el('trendPeriods').addEventListener('click',event=>{
 const range=event.target.dataset.range;
 if(!range)return;
 if(el('trendRange').value===range){
  if(trendHistoryTier())loadTrendAggregate();
  else refreshHistory();
  return;
 }
 el('trendRange').value=range;
 changeTrendRange();
});
function changeTrendRange(){
 clearPidPreview();syncPidPreview();
 clearSpikeReview();
 const tier=trendHistoryTier();
 ++trendAggregateRequest;++historySummaryRequest;
 trendAggregate=null;trendAggregateCatalog=null;trendAggregateBusy=false;
 trendAggregateAt=-Infinity;historyPointUptime=null;
 clearPeriodHistory('');
 chartRangeText();
 el('trendAnalysis').hidden=!!tier;
 if(tier){
  el('trendSpikes').hidden=true;
  el('lightThresholdForm').hidden=true;
  showPhotonCalibration(null);
  drawHistory();
  loadTrendAggregate();
 }else{
  showLiveHistory();
  if(!historyData)refreshHistory();
 }
}
function changeTrendSeries(comparisonOnly=false){
 historyPointUptime=null;
 if(!comparisonOnly){clearPidPreview();syncPidPreview();}
 if(!comparisonOnly)refreshHistoryComparison();
 if(trendHistoryTier()){
  trendAggregate=null;clearPeriodHistory(connected?'loading':'offline');
  drawHistory();
  loadTrendAggregate(false);
 }else{
  if(connected&&historyFetchedAt!==null)chartStatusText(el('trendSeries').selectedOptions[0]?.disabled?'missingSeries':'live');
  drawHistory();
  if(!comparisonOnly)refreshHistorySummary();
 }
}
function refreshHistoryClock(){
 const tier=trendHistoryTier();
 // The Core computes yesterday, last week and last month using its local calendar.
 // Live and 24-hour timestamps can be redrawn from the saved epochs.
 if(tier==='weekly'||tier==='monthly'){
  if(!document.hidden&&['overview','history'].includes(currentView))return loadTrendAggregate(false);
  // A timezone change in Settings invalidates pending reads even if we return before they finish.
  ++trendAggregateRequest;
  trendAggregateBusy=false;
  trendAggregateAt=-Infinity;
  clearPeriodHistory('loading');
 }else if(periodResult&&el('trendDetails').open)renderPeriodHistory(periodResult.series,periodResult.data);
}
async function loadTrendAggregate(reloadCatalog=true){
 if(document.hidden)return;
 const tier=trendHistoryTier();
 if(!tier||!connected){chartStatusText('offline');return;}
 const serial=++trendAggregateRequest,path=bucketHistoryPath(tier);
 clearPeriodHistory('loading');
 const visibility=statusVisibilityEpoch;
 const current=()=>serial===trendAggregateRequest&&tier===trendHistoryTier()&&connected&&!document.hidden&&
  visibility===statusVisibilityEpoch&&['overview','history'].includes(currentView);
 let failure='missingTier';
 trendAggregateBusy=true;trendAggregateAt=performance.now();
 chartStatusText('loadingTier');
 try{
  if(reloadCatalog||!trendAggregateCatalog){
   const result=await readHistory('aggregate',path,current);
   if(!result||!current())return;
   const {response,data}=result;
   if(!response.ok||data.available===false||!Array.isArray(data.series))throw Error('Zeitraum nicht verfügbar.');
   trendAggregateCatalog=data.series;
   renderTrendSeries(trendAggregateCatalog);
  }
  const choices=chosenTrendSeries();
  if(!choices.length){
   trendAggregate=null;
   chartStatusText(trendAggregateCatalog.length?'missingSeries':'emptyTier');
   setPeriodStatus(trendAggregateCatalog.length?'failed':'empty');
   drawHistory();
   return;
  }
  const reports=[];
  for(const series of choices){
   const query=new URLSearchParams({source:series.source,signal:series.signal});
   try{
    const result=await readHistory('aggregate',path+'?'+query,current);
    if(!result||!current())return;
    const {response,data}=result;
    if(!response.ok||!validBucketReport(data,series,tier))throw Error();
    reports.push({series,data});
   }catch(error){
    if(!current())return;
    if(series===choices[0]){failure='missingSeries';throw error;}
    // A missing optional track must not replace or discard the primary series.
   }
  }
  periodResult=reports[0];
  const samples=periodResult.data.buckets.map(bucket=>bucket.time_consistent===true?bucket:{...bucket,epoch_s:null});
  trendAggregate={samples,series:reports.map(({series,data})=>{
   const byUptime=new Map(data.buckets.map(bucket=>[bucket.uptime_ms,bucket]));
   return {...series,values:samples.map(({uptime_ms})=>{
    const bucket=byUptime.get(uptime_ms);
    return bucket?.valid>0?bucket.mean:null;
   })};
  })};
  chartStatusText(samples.length?'aggregate':'emptyTier');
  if(el('trendDetails').open)renderPeriodHistory(periodResult.series,periodResult.data);
  drawHistory();
 }catch(error){
  if(!current())return;
  if(failure==='missingSeries')trendAggregate=null;
  chartStatusText(trendAggregate?'stale':failure);
  clearPeriodHistory(failure==='missingSeries'?'failed':'unavailable');
  drawHistory();
 }finally{
  if(serial===trendAggregateRequest){
   trendAggregateBusy=false;
   if(!current())trendAggregateAt=-Infinity;
  }
 }
}
function refreshHistoryComparison(){
 const catalog=trendCatalog(),key=el('trendSeries').value;
 for(const [picker,kind] of [['trendCompare','sensor'],['trendOutput','output']]){
  const select=el(picker),matches=catalog.filter(s=>s.kind===kind&&seriesKey(s)!==key);
  if(select.value===key)select.value='';
  fillTrendPicker(select,matches,chartText(picker==='trendCompare'?'noCompare':'noOutput'));
  select.disabled=!matches.length&&!select.value;
 }
}
function chosenTrendSeries(){
 const catalog=trendCatalog();
 const [main,compare,output]=['trendSeries','trendCompare','trendOutput'].map(id=>
  catalog.find(s=>seriesKey(s)===el(id).value));
 return main?[main,compare,output].filter(Boolean):[];
}
for(const name of ['compare','output']){
 const trigger=el(name+'Button'),picker=el(name+'Picker');
 trigger.onclick=()=>{
  picker.hidden=!picker.hidden;
  trigger.setAttribute('aria-expanded',String(!picker.hidden));
  if(!picker.hidden)picker.querySelector('select').focus();
 };
}
function drawHistoryEvents(ctx,origin,duration,left,top,w,h){
 const details=el('trendEvents'),list=el('trendEventList'),note=el('trendEventNote');
 if(!el('eventHistory').open)return;
 const language=eventLanguages[eventLanguage],t=eventChartText;
 list.replaceChildren();
 const log=state?.event_log,events=(log?.events||[]).filter(e=>Number.isInteger(e.uptime_ms)&&
  ((e.uptime_ms-origin)>>>0)<=duration).reverse();
 note.textContent=t(events.length?'markers':'empty');
 if(log?.overwritten)note.textContent+=' '+t('replaced');
 ctx.save();
 ctx.strokeStyle=getComputedStyle(details).color;
 ctx.globalAlpha=.55;
 ctx.lineWidth=1;
 ctx.setLineDash([2,3]);
 for(const e of events){
  const x=left+(duration?(((e.uptime_ms-origin)>>>0)/duration)*w:w/2);
  ctx.beginPath();ctx.moveTo(x,top);ctx.lineTo(x,top+h);ctx.stroke();
  const item=document.createElement('li');
  const time=e.epoch_s?new Date(e.epoch_s*1000).toLocaleString(language.locale,{
   ...(trendHistoryTier()?{day:'2-digit',month:'2-digit'}:{}),hour:'2-digit',minute:'2-digit',second:'2-digit',timeZone:state.schedule_timezone||'Europe/Berlin'
  }):'+'+eventMeasure(((e.uptime_ms-origin)>>>0)/1000,'s',language)+' '+t('elapsed');
  item.textContent=(Number.isInteger(e.sequence)?'#'+e.sequence+' · ':'')+time+' · '+eventText(e,language);
  list.append(item);
 }
 ctx.restore();
}
function liveHistoryWindow(filter=0){
 const samples=historyData?.samples||[],series=chosenTrendSeries();
 const end=samples[samples.length-1]?.uptime_ms;
 const limit=Number(el('trendRange').value)*60000;
 const first=samples.findIndex(sample=>((end-sample.uptime_ms)>>>0)<=limit);
 return {
  samples:samples.slice(first),
  filtered:series[0]&&(filter===3||filter===5)?historyMedian(series[0].values,samples,filter).slice(first):null,
  series:series.map(item=>({...item,values:item.values.slice(first)}))
 };
}
function trendWindowData(filter=0){
 return trendHistoryTier()?(trendAggregate||{samples:[],series:[]}):liveHistoryWindow(filter);
}
let historyDownloadRequest=0;
async function downloadLiveHistoryJson(single=false){
 if(!historyData?.samples.length||!historyData.series.length)return;
 const key=el('trendSeries').value,identified=el('trendIncludeIdentity').checked;
 const sensor=single&&historyData.series.find(s=>s.kind==='sensor'&&seriesKey(s)===key);
 if(single&&(!sensor||trendHistoryTier()))return;
 const serial=++historyDownloadRequest;
 let snapshot=historyData;
 if(single||identified){
  const session=historySession,cube=state?.cube_id,boot=state?.boot_session_id;
  try{
   if(!connected||!cube||!boot)throw Error();
   const query=new URLSearchParams({identity:'1'});
   if(single){query.set('sample_ages','1');query.set('source',sensor.source);query.set('signal',sensor.signal);}
   const result=await readHistory('download','/api/v1/history?'+query,
    ()=>serial===historyDownloadRequest&&!trendHistoryTier()&&identified===el('trendIncludeIdentity').checked&&
     (!single||key===el('trendSeries').value));
   if(!result)return;
   const {response,data}=result;
   if(session!==historySession||!connected||cube!==state?.cube_id||boot!==state?.boot_session_id)return;
   if(!response.ok||!validLiveHistory(data,true,single)||
      data.capture.cube_id!==cube||data.capture.boot_session_id!==boot)throw Error();
   if(single){
    if(key!==el('trendSeries').value||trendHistoryTier())return;
    const item=data.series[0];
    if(seriesKey(item)!==key||item.unit!==sensor.unit)throw Error();
   }
   if(!identified)delete data.capture;
   snapshot=data;
  }catch(error){if(session===historySession)chartStatusText(single?'ageError':'identityError');return;}
 }
 if(!downloadJson(snapshot,single?'grova-sensorverlauf.json':'grova-verlauf-live.json',single?24*1024:384*1024,0)){
  chartStatusText('sizeError');
 }
}
function downloadTrendHistoryCsv(){
 const {samples,series}=trendWindowData(),tier=trendHistoryTier();
 if(!series.length||!samples.length)return;
 const valueColumn=tier?'mean:':'value:';
 const headers=['uptime_ms','epoch_s',...series.map(s=>valueColumn+seriesKey(s)+' ['+s.unit+']')];
 const number=value=>Number.isFinite(value)?value:'';
 const rows=[headers,...samples.map((sample,n)=>[
  number(sample.uptime_ms),sample.time_consistent===false?'':number(sample.epoch_s),
  ...series.map(s=>number(s.values[n]))
 ])];
 downloadCsv(rows,tier?'grova-diagramm-'+tier+'.csv':'grova-verlauf-live.csv');
}
let historyPointUptime=null;
function selectHistoryPoint(){
 const {samples}=trendWindowData();
 historyPointUptime=samples[Number(el('trendPoint').value)]?.uptime_ms??null;
 drawHistory();
}
function updateHistoryPoint(samples,series,filtered,filter){
 const language=eventLanguages[periodLanguage];
 const control=el('trendPoint'),output=el('trendPointValue');
 control.disabled=!samples.length||!series.length;
 control.max=Math.max(0,samples.length-1);
 if(control.disabled){output.textContent=chartText('noPoint');control.removeAttribute('aria-valuetext');return null;}
 const selected=samples.findIndex(sample=>sample.uptime_ms===historyPointUptime);
 const index=selected<0?samples.length-1:selected;
 control.value=index;
 const sample=samples[index];
 const time=sample.epoch_s&&sample.time_consistent!==false?new Date(sample.epoch_s*1000).toLocaleString(eventLanguages[periodLanguage].locale,{
  timeZone:state?.schedule_timezone||'Europe/Berlin'
 }):periodMeasure(sample.uptime_ms/1000,'s')+' '+language.sinceStart+' · '+language.unknownTime;
 control.setAttribute('aria-valuetext',chartText(trendHistoryTier()?'bucket':'point')+(index+1)+language.of+samples.length+' · '+time);
 const detail=[time,...series.map(item=>periodLabel(item)+' · '+periodMeasure(item.values[index],item.unit))];
 if(filtered)detail.push(chartText('median')+filter+chartText('readings')+': '+periodMeasure(filtered[index],series[0].unit));
 output.textContent=detail.join(' | ');
 return sample;
}
function drawHistoryTarget(ctx,series,min,max,left,top,w,h){
 const manual=series&&historyTargets.get(seriesKey(series)),note=el('trendBand');
 const target=manual||configuredHistoryRange(series).range;
 note.hidden=!target||min===undefined;
 if(note.hidden){note.textContent='';return;}
 const lower=Number(target.lower),upper=Number(target.upper);
 note.textContent=chartText(manual?'target':'limits')+': '+periodMeasure(lower,series.unit)+periodText('until')+periodMeasure(upper,series.unit);
 if(upper<min||lower>max){
  note.textContent+=' · '+chartText(upper<min?'below':'above');
  return;
 }
 const y=top+(max-Math.min(max,upper))*h/(max-min);
 const bottom=top+(max-Math.max(min,lower))*h/(max-min);
 ctx.save();
 ctx.fillStyle='#75c69a';
 ctx.globalAlpha=.28;
 ctx.fillRect(left,Math.min(y,top+h-2),w,Math.max(2,bottom-y));
 ctx.restore();
}
function historyMedian(values,samples,count){
 const maximumGap=(historyData?.interval_s??30)*1500;
 return samples.map((_,index)=>{
  if(index+1<count)return null;
  const first=index+1-count,window=values.slice(first,index+1);
  if(window.length!==count||!window.every(Number.isFinite))return null;
  for(let n=first+1;n<=index;n++){
   const gap=(samples[n].uptime_ms-samples[n-1].uptime_ms)>>>0;
   if(!gap||gap>maximumGap)return null;
  }
  return window.sort((a,b)=>a-b)[Math.floor(count/2)];
 });
}
const comparisonPorts=['OUT12_1','OUT12_2','OUT5_1','0_10V_OUT_1','0_10V_OUT_2','FAN1','FAN2'];
function actuationComparisonText(h,sensor,port,samples){
 const t=chartText,missing=t('missingRows');
 if(h?.volatile!==true||h.interval_s!==30||!samples.length)return missing;
 const first=h.samples.length-samples.length, rows=new Map();
 for(const id of comparisonPorts){
  const matches=h.series.filter(r=>r.source===id&&r.signal==='actuation.percent'&&r.kind==='output'&&r.unit==='%');
  if(matches.length!==1||matches[0].values?.length!==h.samples.length)return missing;
  rows.set(id,matches[0].values.slice(first));
 }
 const values=rows.get(port),time=[0];
 if(!values||sensor.values?.length!==h.samples.length||!samples.every(s=>isUint32(s.uptime_ms)))return missing;
 let change=-1;
 for(let i=1;i<samples.length;i++){
  const dt=(samples[i].uptime_ms-samples[i-1].uptime_ms)>>>0;
  if(!dt||dt>=0x80000000)return missing;
  time.push(time[i-1]+dt);
  if(dt<=60000&&Number.isFinite(values[i])&&Number.isFinite(values[i-1])&&Math.abs(values[i]-values[i-1])>=10)change=i;
 }
 if(change<0)return t('noChange');
 const center=time[change],low=center-120000,high=center+120000;
 if(low<0||time[time.length-1]<high)return t('short');
 const indexes=time.map((_,i)=>i).filter(i=>time[i]>=low&&time[i]<=high);
 let previous=low;
 for(const i of indexes){
  if(time[i]-previous>60000)return t('gap');
  previous=time[i];
 }
 if(high-previous>60000)return t('gap');
 for(const duty of rows.values()){
  if(indexes.some(i=>!Number.isFinite(duty[i])||duty[i]<0||duty[i]>100))return missing;
 }
 const overlaps=[];
 for(const [id,duty] of rows){
  if(id===port){
   if(indexes.some(i=>duty[i]!==values[i<change?change-1:change]))return t('extra');
  }else if(indexes.some(i=>duty[i]!==duty[indexes[0]]))overlaps.push(id);
 }
 if(overlaps.length)return t('overlap')+': '+overlaps.join(', ')+'.';
 const before=[],after=[];
 for(const i of indexes){
  const v=sensor.values[first+i];
  if(time[i]<high&&Number.isFinite(v))(i<change?before:after).push(v);
 }
 if(Math.min(before.length,after.length)<3)return t('tooFewRows');
 function median(list){
  list.sort((a,b)=>a-b);
  return (list[Math.floor((list.length-1)/2)]+list[Math.floor(list.length/2)])/2;
 }
 const a=median(before),b=median(after);
 return port+' '+periodMeasure(values[change-1],'%')+' → '+periodMeasure(values[change],'%')+
  ' · '+t('before')+' '+periodMeasure(a,sensor.unit)+' ('+before.length+') · '+t('after')+' '+periodMeasure(b,sensor.unit)+
  ' ('+after.length+') · '+t('difference')+' '+periodMeasure(b-a,sensor.unit==='%'?'pp':sensor.unit)+'. '+t('causality');
}
function renderActuationComparison(){
 const panel=el('actuationComparison');
 const sensor=historyData?.series.find(s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 panel.hidden=!!trendHistoryTier()||!sensor;
 if(panel.hidden||!panel.open)return;
 const select=el('actuationComparisonPort');
 if(!select.options.length)for(const id of comparisonPorts)select.add(new Option(id,id));
 el('actuationComparisonResult').textContent=actuationComparisonText(historyData,sensor,select.value,liveHistoryWindow().samples);
}
function sampleTime(sample,compact=false){
 if(!sample)return '';
 if(!sample.epoch_s||sample.time_consistent===false){
  return '+'+periodMeasure(sample.uptime_ms/1000,'s');
 }
 const tier=trendHistoryTier();
 const date=tier||!compact?{day:'2-digit',month:'2-digit'}:{};
 return new Date(sample.epoch_s*1000).toLocaleString(eventLanguages[periodLanguage].locale,{
  ...date,hour:'2-digit',minute:'2-digit',...(!tier&&!compact?{second:'2-digit'}:{}),
  timeZone:state?.schedule_timezone||'Europe/Berlin'});
}
function trendInterval(){
 return trendTiers[trendHistoryTier()]?.seconds||30;
}
function chartGap(samples,index){
 if(!index)return false;
 const elapsed=(samples[index].uptime_ms-samples[index-1].uptime_ms)>>>0;
 return elapsed>trendInterval()*(trendHistoryTier()?1000:1500);
}
function renderTrendStats(samples,s){
 const t=chartText,tier=trendHistoryTier(),values=s?.values||[];
 const index=values.findLastIndex(Number.isFinite);
 el('trendStats').hidden=index<0;
 const source=el('trendSource'),select=el('trendSeries');
 const caption=select.selectedOptions[0]?.textContent||'';
 const context=el('trendCanvas').getContext('2d');
 context.font=getComputedStyle(select).font;
 source.hidden=!caption||context.measureText(caption).width<select.clientWidth-48;
 source.textContent=caption;
 const resolution=t(({daily:'resolutionDay',weekly:'resolutionWeek',monthly:'resolutionMonth'})[tier]||'resolutionLive');
 const range=el('trendRange').value;
 const parts=[];
 let gapNote='';
 if(!tier&&range!=='60')parts.push(t('shortWindow')+' '+range+' min');
 if(s&&samples.length){
  const elapsed=((samples.at(-1).uptime_ms-samples[0].uptime_ms)>>>0)/1000;
  const valid=tier?samples.reduce((n,b)=>n+b.valid,0):values.filter(Number.isFinite).length;
  const total=tier?samples.reduce((n,b)=>n+b.captures,0):samples.length;
  // Live points have exact uptimes. Buckets report the number of 30 s captures.
  const span=tier?total*30:elapsed;
  const hours=Math.floor(span/3600),minutes=Math.floor(span%3600/60),seconds=Math.floor(span%60);
  if(span)parts.push([hours&&hours+' h',minutes&&minutes+' min',seconds&&seconds+' s'].filter(Boolean).join(' '));
  const gaps=valid<total||samples.some((_,i)=>chartGap(samples,i));
  if(gaps)gapNote='\n'+t('gapNotice')+' · '+valid+' / '+total+t('validCount');
 }
 parts.push(resolution,t('fromBoot'));
 el('trendResolution').textContent=parts.join(' · ')+gapNote;
 if(index<0)return;
 const valid=samples.filter((sample,n)=>Number.isFinite(values[n]));
 const low=tier?valid.map(sample=>sample.minimum):values.filter(Number.isFinite);
 const high=tier?valid.map(sample=>sample.maximum):low;
 el('latestCaption').textContent=t(tier?'avg':'recorded')+' · '+sampleTime(samples[index]);
 el('trendLatest').textContent=periodMeasure(values[index],s.unit);
 el('trendMin').textContent=periodMeasure(Math.min(...low),s.unit);
 el('trendMax').textContent=periodMeasure(Math.max(...high),s.unit);
}
function renderLiveTable(samples,s){
 const table=el('liveTable');
 el('liveTableWrap').hidden=!!trendHistoryTier()||!s||!samples.length;
 if(el('liveTableWrap').hidden||!el('trendDetails').open)return;
 table.caption.textContent=periodLabel(s);
 const head=table.tHead;
 head.replaceChildren();
 const header=head.insertRow();
 for(const label of [chartText('time'),chartText('reading')]){
  const cell=document.createElement('th');cell.textContent=label;header.append(cell);
 }
 const body=table.tBodies[0];
 body.replaceChildren();
 for(let i=samples.length-1;i>=0;i--){
  const row=body.insertRow();
  row.insertCell().textContent=sampleTime(samples[i]);
  row.insertCell().textContent=periodMeasure(s.values[i],s.unit);
 }
}
el('trendDetails').addEventListener('toggle',()=>{
 if(el('trendDetails').open&&periodResult)renderPeriodHistory(periodResult.series,periodResult.data);
});
function renderTrendTrack(name,select,samples,item,overlay){
 const track=el(name+'Track'),canvas=track.querySelector('canvas'),output=name==='output';
 track.hidden=!select.value;
 canvas.hidden=true;
 if(track.hidden)return;
 const label=track.querySelector('p');
 const values=item?.values.filter(Number.isFinite)||[];
 const title=select.selectedOptions[0].textContent;
 label.textContent=title+' · '+(values.length?unitLabel(item.unit):chartText('noMatch'));
 if(!values.length)return;
 if(trendHistoryTier())label.textContent+=' · '+chartText('averages')+chartText(trendHistoryTier());
 if(overlay){
  label.textContent+=chartText('dashed');
  return;
 }
 canvas.hidden=false;
 canvas.setAttribute('aria-label',label.textContent);
 const width=canvas.clientWidth,height=canvas.clientHeight;
 if(!width||!height)return;
 const scale=Math.min(devicePixelRatio||1,2),left=60,right=width-12;
 canvas.width=width*scale;canvas.height=height*scale;
 const ctx=canvas.getContext('2d');ctx.scale(scale,scale);
 const low=output?0:Math.min(...values),high=output?100:Math.max(...values);
 ctx.font='11px system-ui';ctx.fillStyle=getComputedStyle(track).color;
 for(const [value,y] of [[high,14],[low,height-12]]){
  ctx.fillText(periodMeasure(value),2,y+3);
  ctx.strokeStyle=getComputedStyle(el('trendHistory')).getPropertyValue('--line');
  ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(right,y);ctx.stroke();
 }
 const origin=samples[0].uptime_ms,span=(samples.at(-1).uptime_ms-origin)>>>0;
 ctx.fillStyle=ctx.strokeStyle=output?'#f2c780':'#62baff';ctx.lineWidth=2;
 let previous;
 for(const [i,value] of item.values.entries()){
  if(!Number.isFinite(value)){previous=null;continue;}
  const x=left+(span?((samples[i].uptime_ms-origin)>>>0)/span:.5)*(right-left);
  const y=low===high?height/2:14+(high-value)/(high-low)*(height-26);
  // Output setpoints are samples. A connecting line would imply activity between them.
  if(!output&&previous&&!chartGap(samples,i)){
   ctx.beginPath();ctx.moveTo(...previous);ctx.lineTo(x,y);ctx.stroke();
  }
  ctx.fillRect(x-1.5,y-1.5,3,3);previous=[x,y];
 }
}
function drawHistory(){
 renderActuationComparison();
 el('trendSensorJson').disabled=!!trendHistoryTier()||!historyData?.series.some(s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 const canvas=el('trendCanvas'),ctx=canvas.getContext('2d'),width=Math.max(240,canvas.clientWidth),height=canvas.clientHeight||220,scale=Math.min(devicePixelRatio||1,2);canvas.width=width*scale;canvas.height=height*scale;ctx.scale(scale,scale);ctx.clearRect(0,0,width,height);const palette=getComputedStyle(el('trendHistory'));const aggregate=!!trendHistoryTier();el('trendFilterLabel').hidden=aggregate;const filter=Number(el('trendFilter').value);
 const {series:all,samples,filtered}=trendWindowData(filter),s=all[0];
 const comparison=all.find(item=>seriesKey(item)===el('trendCompare').value);
 const output=all.find(item=>seriesKey(item)===el('trendOutput').value);
 const overlay=s&&comparison&&s.unit===comparison.unit&&s.signal===comparison.signal;
 const series=overlay?[s,comparison]:s?[s]:[];
 el('trendCsv').disabled=!s||!samples.length;
 const point=updateHistoryPoint(samples,all,filtered,filter);
 renderTrendStats(samples,s);
 renderLiveTable(samples,s);
 renderTrendTrack('compare',el('trendCompare'),samples,comparison,overlay);
 renderTrendTrack('output',el('trendOutput'),samples,output,false);
 const finite=series.flatMap(item=>item.values.filter(Number.isFinite));
 if(filtered)finite.push(...filtered.filter(Number.isFinite));
 if(!s||!finite.length){drawHistoryTarget(ctx,null);el('trendEventList').replaceChildren();el('trendEventNote').textContent=eventChartText('invalid');el('trendSummary').textContent=chartText(aggregate?'emptyMeans':'empty');canvas.setAttribute('aria-label',el('trendSummary').textContent);ctx.fillStyle=palette.color;ctx.font='13px system-ui';ctx.fillText(chartText('canvas'),12,40,width-24);return;}
 const low=Math.min(...finite),high=Math.max(...finite),pad=low===high?Math.max(1,Math.abs(low)*.05):(high-low)*.1,min=s.unit==='%'&&low>=0&&high<=100?Math.max(0,low-pad):low-pad,max=s.unit==='%'&&low>=0&&high<=100?Math.min(100,high+pad):high+pad,left=60,right=12,top=16,bottom=30,w=width-left-right,h=height-top-bottom;drawHistoryTarget(ctx,s,min,max,left,top,w,h);ctx.font='11px system-ui';ctx.strokeStyle=palette.getPropertyValue('--line');ctx.fillStyle=palette.color;for(let n=0;n<=4;n++){const y=top+n*h/4;ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(width-right,y);ctx.stroke();ctx.fillText(periodMeasure(max-(max-min)*n/4),2,y+4,left-8);}
 const origin=samples[0]?.uptime_ms||0,last=samples[samples.length-1],duration=last?((last.uptime_ms-origin)>>>0):0; drawHistoryEvents(ctx,origin,duration,left,top,w,h);
 if(point&&el('trendDetails').open&&el('trendPointDetails').open){
  const x=left+(duration?(((point.uptime_ms-origin)>>>0)/duration)*w:w/2);
  ctx.strokeStyle=palette.color;ctx.lineWidth=1;
  ctx.beginPath();ctx.moveTo(x,top);ctx.lineTo(x,top+h);ctx.stroke();
 }
 for(const [index,item] of series.entries()){
  const color=index?'#62baff':getComputedStyle(el('boardHealth')).color;
  const points=samples.map((sample,n)=>{
   const value=item.values[n];
   if(!Number.isFinite(value))return null;
   return [left+(duration?(((sample.uptime_ms-origin)>>>0)/duration)*w:w/2),top+(max-value)/(max-min)*h];
  });
  ctx.strokeStyle=color;ctx.fillStyle=color;ctx.lineWidth=2;ctx.setLineDash(index?[5,4]:[]);ctx.beginPath();
  let down=false;
  for(const [i,point] of points.entries()){
   if(!point){down=false;continue;}
   if(down&&!chartGap(samples,i)&&item.kind!=='output')ctx.lineTo(...point);else ctx.moveTo(...point);
   down=true;
  }
  ctx.stroke();ctx.setLineDash([]);
  for(const point of points){if(!point)continue;ctx.beginPath();ctx.arc(...point,aggregate&&samples.length>120?1:2,0,Math.PI*2);ctx.fill();}
 }
 let filterSummary='';
 if(filtered){
  let continuous=false;
  ctx.strokeStyle='#ad7b26';ctx.lineWidth=2;ctx.setLineDash([2,3]);ctx.beginPath();
  for(const [index,value] of filtered.entries()){
   if(!Number.isFinite(value)){continuous=false;continue;}
   const x=left+(duration?(((samples[index].uptime_ms-origin)>>>0)/duration)*w:w/2);
   const y=top+(max-value)/(max-min)*h;
   if(continuous&&!chartGap(samples,index))ctx.lineTo(x,y);else ctx.moveTo(x,y);
   continuous=true;
  }
  ctx.stroke();ctx.setLineDash([]);
  const recent=filtered.at(-1);
  filterSummary=' · '+chartText('median')+filter+chartText('readings')+chartText('dotted')+': '+periodMeasure(recent,s.unit);
 }
 ctx.fillStyle=palette.color;
 ctx.fillText(sampleTime(samples[0],true),left,height-8,w/2-4);
 if(duration){ctx.textAlign='right';ctx.fillText(sampleTime(last,true),width-right,height-8,w/2-4);}
 ctx.textAlign='left';
 const summaries=all.map((item,index)=>{
 const valid=item.values.filter(Number.isFinite),label=periodLabel(item)+(overlay&&index<2?chartText(index?'dashed':'solid'):'');
 if(!valid.length)return label+' · '+chartText('none');
 return label+' · '+chartText(aggregate?'lastMean':'last')+': '+periodMeasure(valid.at(-1),item.unit)+' ('+sampleTime(samples[item.values.findLastIndex(Number.isFinite)])+') · Min '+periodMeasure(Math.min(...valid),item.unit)+' / Max '+periodMeasure(Math.max(...valid),item.unit)+(aggregate?chartText('means'):'');
 });el('trendSummary').textContent=summaries.join(' | ')+filterSummary+'. '+chartText('gaps');canvas.setAttribute('aria-label',el('trendSummary').textContent);}
