// Browser-local observations from the existing status poll. Each sample
// carries its actual clock, targets, meter revisions and tank calibration.
const reportStep=300,reportLimit=900;
let reportBook=null,reportYesterday=false,reportRendered='',reportZone='';
function reportClimate(id,field,goals){
 const signal='climate.'+id,reading=state.signals?.find(r=>r.id===signal);
 const {unit,min,max,band}=physicalSignals[signal],source=reading?.source;
 if(typeof source!=='string'||!source||source==='NONE'||!isUint32(reading.age_ms)||
    reading.unit!==unit||reading.quality!=='OK'||state.environment?.[field]!==source||
    !usablePhysicalReading(state.devices?.find(d=>d.source===source)||{source},reading))return null;
 const series={kind:'sensor',signal,source};
 const manual=historyTargets.get(seriesKey(series));
 const value=reading.value;
 if(manual)return [source,value,Number(manual.lower),Number(manual.upper),'history'];
 const goal=goals.find(g=>g.source===source&&goalSignals[g.id]===signal);
 const bounds=ruleInputLimits(source,signal)||physicalSignals[signal];
 if(goal&&goal.min>=bounds.min&&goal.max<=bounds.max&&goal.max-goal.min>=0.099999)
  return [source,value,goal.min,goal.max,'goal'];
 const {range,conflict}=configuredHistoryRange(series);
 if(conflict)return null;
 if(range)return [source,value,range.lower,range.upper,'rule'];
 const target=state.targets?.[id];
 if(state.optional_settings_checks?.targets!==true||!Number.isFinite(target)||target<min||target>max)return null;
 return [source,value,Math.max(min,target-band/2),Math.min(max,target+band/2),'core'];
}
function reportEnergy(){
 const meter=state.usage_meters;
 if(meter?.settings_ok!==true||!isUint32(meter.revision)||!isUint32(state.equipment_revision)||
    state.equipment_settings_ok!==true||!Array.isArray(state.equipment)||!Array.isArray(meter.items)||meter.items.length>3)return [];
 const items=meter.items.filter(m=>m?.unit==='Wh'&&m.state==='counting');
 const counters=items.map(m=>{
  if(!validMeterEstimate(m,state.equipment.find(d=>d.output===m.output)))return null;
  return [m.output,meter.revision,state.equipment_revision,m.rate_milli,m.on_ms,m.starts];
 });
 return counters.includes(null)?[]:counters;
}
function validReportRow(row){
 const source=s=>typeof s==='string'&&s.length>0&&s.length<=96;
 function climate(item,id){
  const {min,max}=physicalSignals[id];
  return item===null||Array.isArray(item)&&item.length===5&&source(item[0])&&
   item.slice(1,4).every(Number.isFinite)&&item[1]>=min&&item[1]<=max&&item[2]<=item[3]&&
   ['history','goal','rule','core'].includes(item[4]);
 }
 return isUint32(row?.at)&&row.at>=1577836800&&isUint32(row.up)&&source(row.boot)&&
  climate(row.temp,'climate.temperature_c')&&climate(row.rh,'climate.humidity_pct')&&
  Array.isArray(row.tanks)&&row.tanks.length<=32&&row.tanks.every((s,i,list)=>
   Array.isArray(s)&&s.length===6&&source(s[0])&&list.findIndex(x=>x[0]===s[0])===i&&
   (s[5]===null||inDistanceRange(s[5],distanceBounds(s[0])))&&
   validDistanceSettings({empty:s[1],full:s[2],shape:s[3]??undefined,capacityLitres:s[4]??undefined,minimum:null},distanceBounds(s[0])))&&
  Array.isArray(row.power)&&row.power.length<=3&&row.power.every((m,i,list)=>
   Array.isArray(m)&&m.length===6&&['OUT5_1','OUT12_1','OUT12_2'].includes(m[0])&&list.findIndex(x=>x[0]===m[0])===i&&
   m.slice(1,4).every(isUint32)&&m[3]>0&&validCommandUsage({on_ms:m[4],starts:m[5]}));
}
function loadReportRows(book){
 try{
  const rows=JSON.parse(localStorage.getItem(book.key)??'[]');
  if(Array.isArray(rows)&&rows.length<=reportLimit&&rows.every((r,i)=>validReportRow(r)&&
     (!i||Math.floor(r.at/reportStep)>Math.floor(rows[i-1].at/reportStep)))){
   book.rows=rows;return;
  }
 }catch{}
 book.localOnly=true;
}
function collectReport(){
 const key='grova.daily-report.v1:'+state.cube_id;
 if(reportBook?.key!==key){
  reportBook={key,rows:[]};
  loadReportRows(reportBook);
  reportYesterday=false;
 }
 const book=reportBook,at=state.epoch_s;
 if(document.hidden||Math.floor(book.at/reportStep)===Math.floor(at/reportStep))return;
 book.at=at;
 if(!book.localOnly)loadReportRows(book);
 const last=book.rows.at(-1);
 book.clockError=last?.at>at;
 if(last&&Math.floor(last.at/reportStep)>=Math.floor(at/reportStep))return;
 const goals=readGoalWatch();
 const row={at,boot:state.boot_session_id,up:state.uptime_s,
  temp:reportClimate('temperature_c','temperature_source',goals),rh:reportClimate('humidity_pct','humidity_source',goals),
  tanks:reportTankSamples(),power:reportEnergy()};
 if(!validReportRow(row)||!last&&!row.temp&&!row.rh&&!row.tanks.length&&!row.power.length)return;
 book.rows=book.rows.filter(r=>r.at>=at-3*86400).slice(1-reportLimit);
 book.rows.push(row);
 if(!book.localOnly){
  try{localStorage.setItem(key,JSON.stringify(book.rows));}
  catch{book.localOnly=true;}
 }
}
window.addEventListener('storage',event=>{
 if(!reportBook||!isLocalStorageEvent(event)||event.key!==null&&event.key!==reportBook.key)return;
 if(event.newValue===null)reportBook.rows=[];
 if(!reportBook.localOnly)loadReportRows(reportBook);
 reportRendered='';
 if(el('dailyReport').open)renderDailyReport();
});
function reportInterval(a,b,start,end){
 if(!a||!b||a.boot!==b.boot)return 0;
 const delta=b.at-a.at;
 if(delta<=0||delta>reportStep+60||Math.abs(b.up-a.up-delta)>2)return 0;
 return Math.max(0,Math.min(end,b.at)-Math.max(start,a.at));
}
function reportWindow(at,zone,yesterday){
 // Local midnight can be 23 or 25 hours away on daylight-saving days.
 const date=new Intl.DateTimeFormat('sv-SE',{timeZone:zone,year:'numeric',month:'2-digit',day:'2-digit'});
 function midnight(time){
  const day=date.format(time*1000);
  let lo=time-26*3600,hi=time;
  while(hi-lo>1){
   const mid=Math.floor((lo+hi)/2);
   if(date.format(mid*1000)===day)hi=mid;
   else lo=mid;
  }
  return hi;
 }
 const today=midnight(at),start=yesterday?midnight(today-1):today,end=yesterday?today:at;
 const stop=yesterday?today:midnight(today+26*3600);
 const hour=new Intl.DateTimeFormat('en-GB',{timeZone:zone,hourCycle:'h23',hour:'2-digit'});
 const hours=[];
 for(let time=start;time<stop;time+=3600){
  const label=hour.format(time*1000);
  hours.push({label,night:Number(label)>=22||Number(label)<6,start:time});
 }
 return {start,end,zone,hours};
}
function powerDelta(a,b,seconds){
 if(!a.length||a.length!==b.length)return null;
 let wh=0;
 for(const [port,revision,equipment,rate,on,starts] of a){
  const m=b.find(item=>item[0]===port);
  if(!m||m[1]!==revision||m[2]!==equipment||m[3]!==rate||m[4]<on||m[5]<starts||m[4]-on>(seconds+2)*1000)return null;
  wh+=(m[4]-on)*rate/36e8;
 }
 return wh;
}
function analyseDay(rows,{start,end,hours}){
 const hourly=hours.map(hour=>({...hour,observed:0,inside:0}));
 let observed=0,inside=0,hot=0,cold=0,dry=0,wet=0,nightTime=0,nightWet=0,nightPeak=null,wh=0,powered=0;
 const sources=new Set(),ranges=new Map(),outputs=new Set();
 const same=(a,b)=>a&&b&&a[0]===b[0]&&a[2]===b[2]&&a[3]===b[3]&&a[4]===b[4];
 for(let i=0;i<rows.length;i++){
  const a=rows[i-1],b=rows[i];
  if(b.at>=start&&b.at<=end)for(const [source] of b.tanks)sources.add(source);
  const seconds=reportInterval(a,b,start,end);
  if(!seconds)continue;
  const energy=powerDelta(a.power,b.power,b.at-a.at);
  if(energy!==null){
   wh+=energy*seconds/(b.at-a.at);
   powered+=seconds;
   for(const [port] of a.power)outputs.add(port);
  }
  // Sample-and-hold: a missing, replaced or retargeted sensor breaks the interval.
  if(!same(a.rh,b.rh))continue;
  const [,rh,min,max]=a.rh;
  const paired=same(a.temp,b.temp);
  const target=paired&&rh>=min&&rh<=max&&a.temp[1]>=a.temp[2]&&a.temp[1]<=a.temp[3];
  // Split boundary intervals exactly, including both repeated hours on
  // a 25-hour day. A humidity-only observation still counts at night.
  let time=Math.max(start,a.at);
  while(time<Math.min(end,b.at)){
   const h=hourly[Math.floor((time-start)/3600)];
   const part=Math.min(end,b.at,h.start+3600)-time;
   if(h.night){
    nightTime+=part;
    if(rh>max)nightWet+=part;
    nightPeak=Math.max(nightPeak??0,rh);
   }
   if(paired)h.observed+=part;
   if(target)h.inside+=part;
   time+=part;
  }
  if(!paired)continue;
  const [,temp,low,high]=a.temp;
  observed+=seconds;
  if(temp<low)cold+=seconds;
  if(temp>high)hot+=seconds;
  if(rh<min)dry+=seconds;
  if(rh>max)wet+=seconds;
  if(target)inside+=seconds;
  const range=[low,high,min,max,a.temp[4],a.rh[4]];
  ranges.set(JSON.stringify(range),range);
 }
 const score=observed>=1800&&observed>=0.75*(end-start)?Math.round(inside*100/observed):null;
 const tanks=[...sources].map(source=>({source,...analyseTank(rows,source,start,end)}));
 return {observed,inside,hot,cold,dry,wet,nightTime,nightWet,nightPeak,wh,powered,outputs,score,tanks,ranges,hourly};
}
// The offline preview feeds labelled synthetic readings through exactly the
// same functions. It never loads or writes the Core's local observation book.
function exampleReport(){
 const midnight=Date.UTC(2026,5,10,22)/1000,rows=[];
 for(let step=-288;step<=240;step++){
  if(step>=97&&step<=102)continue;
  const n=(step+288)%288;
  const phase=n/288*2*Math.PI;
  const temperature=23-2.1*Math.cos(phase);
  const humidity=n>=36&&n<60?76:65+3*Math.sin(phase);
  let mm=290+n*0.25-(n>=120?120:0)-(step<0?48:0);
  if(n===144)mm+=80;
  rows.push({at:midnight+step*reportStep,boot:'example',up:(step+288)*reportStep,
   temp:['example',temperature,21,25,'core'],rh:['example',humidity,60,70,'core'],
   tanks:[['VL53L0X@ch6/0x29',500,100,null,20,mm]],
   power:[['OUT12_1',1,1,12000,(step+288)*150000,step+288]]});
 }
 return {rows,at:rows.at(-1).at,zone:'Europe/Berlin'};
}
function reportDuration(seconds){
 if(seconds>0&&seconds<60)return '< 1 min';
 const minutes=Math.round(seconds/60),h=Math.floor(minutes/60);
 return (h?h+' h':'')+(minutes%60||!h?(h?' ':'')+minutes%60+' min':'');
}
function renderReportHours(parent,hours,end){
 const add=studioItem,t=studioText,fmt=reportDuration;
 const box=add(parent,'div','','report-hours'),chart=add(box,'div','','report-hour-bars');
 chart.setAttribute('role','group');
 chart.setAttribute('aria-label',t('Zielzeit je Stunde','Time on target per hour'));
 for(const h of hours){
  const future=h.start>=end;
  const bar=add(chart,'div',Number(h.label)%6===0?h.label:'',future?'future':'');
  bar.style.setProperty('--inside',(h.inside/36)+'%');
  bar.style.setProperty('--seen',(h.observed/36)+'%');
  bar.style.setProperty('--elapsed',Math.max(0,Math.min(100,(end-h.start)/36))+'%');
  const label=h.label+t(' Uhr · ',':00 · ')+(future?t('später','later'):
   fmt(h.observed)+t(' erfasst · ',' observed · ')+fmt(h.inside)+t(' im Ziel',' on target'));
  bar.title=label;bar.setAttribute('role','img');bar.setAttribute('aria-label',label);
 }
 const legend=add(box,'div','','report-legend');
 add(legend,'span',t('Im Ziel','On target'));add(legend,'span',t('Außerhalb','Outside'));add(legend,'span',t('Lücke','Gap'));
}
function reportContext(){
 if(el('previewData'))return 'demo';
 if(!freshSetupStatus()||!state?.cube_id||!state.boot_session_id)return 'offline';
 if(state.time_synced!==true||!isUint32(state.epoch_s)||state.epoch_s<1577836800||state.settings_checks?.clock!==true||
    !state.schedule_timezone||!Array.isArray(state.schedule_timezones)||!state.schedule_timezones.includes(state.schedule_timezone))return 'clock';
 if(reportZone!==state.schedule_timezone){
  try{Intl.DateTimeFormat('en-GB',{timeZone:state.schedule_timezone});reportZone=state.schedule_timezone;}
  catch{return 'clock';}
 }
 return 'live';
}
function dailyTankTrend(source,mm,config){
 if(reportContext()!=='live'||!reportBook||reportBook.clockError||!tankReading(config,mm))return '';
 const at=state.epoch_s,rows=reportBook.rows;
 const latest=rows.at(-1),key=tankSample(latest,source)?.key;
 if(key!==JSON.stringify([source,config.empty,config.full,config.shape||null,config.capacityLitres])||
    latest.boot!==state.boot_session_id||at-latest.at>reportStep+60)
  return studioText('Messreihe startet im Verlauf unter Tagesbericht.','Observation starts under History → Daily report.');
 const result=analyseTank(rows,source,at-86400,at);
 const lines=tankReportLines(result);
 return studioText('Letzte 24 h · ','Last 24 h · ')+(lines.length?lines.join(' · '):
  studioText('Prognose nach 6 h Messzeit im geöffneten Dashboard.','Forecast after 6 h of readings with the dashboard open.'));
}
function updateDailyReport(){
 const title=el('dailyReportTitle');
 const label=studioText('GROVA Tagesbericht','GROVA daily report');
 if(title.textContent!==label)title.textContent=label;
 const mode=reportContext();
 if(mode==='live')collectReport();
 if(el('dailyReport').open){
  const key=JSON.stringify([mode,uiLanguage,reportBook?.key,reportBook?.at,reportBook?.rows.length,state?.schedule_timezone]);
  if(key!==reportRendered){renderDailyReport();reportRendered=key;}
 }
}
function clearReport(){
 if(!reportBook||reportContext()!=='live'||!confirm(studioText('Lokale Berichte für diesen Core löschen?','Clear local reports for this Core?')))return;
 try{
  localStorage.removeItem(reportBook.key);
  reportBook={key:reportBook.key,rows:[],at:state.epoch_s};
 }catch{reportBook.clearFailed=true;}
 renderDailyReport();
}
function renderDailyReport(){
 const root=el('dailyReportBody'),mode=reportContext(),t=studioText,m=uiMeasure,fmt=reportDuration;
 const focus=root.contains(document.activeElement)?document.activeElement?.dataset.day:null;
 const explanationOpen=root.querySelector('details')?.open;
 root.replaceChildren();
 const add=studioItem;
 if(mode==='clock'||mode==='offline'){
  add(root,'p',mode==='clock'?t('Bitte Uhrzeit und Zeitzone des Core prüfen.','Check the Core clock and time zone.'):
   t('Warte auf einen aktuellen Core-Status.','Waiting for fresh Core status.'));
  return;
 }
 const demo=mode==='demo';
 if(!demo&&!reportBook)collectReport();
 const {rows,at,zone}=demo?exampleReport():{rows:reportBook.rows,at:reportBook.at??state.epoch_s,zone:state.schedule_timezone};
 if(demo)add(root,'p',t('Beispieltag · Simulierte Messwerte, keine Speicherung.','Example day · Simulated readings, no data saved.'),'report-notice');
 else{
  if(reportBook.localOnly)add(root,'p',t('Speicher nicht verfügbar oder ungültig. Neue Werte bleiben nur in diesem Tab.',
   'Storage unavailable or invalid. New observations stay in this tab only.'),'report-notice');
  if(reportBook.clearFailed)add(root,'p',t('Löschen fehlgeschlagen. Browserspeicher prüfen.','Could not clear reports. Check browser storage.'),'report-notice');
  if(reportBook.clockError){
   add(root,'p',t('Gespeicherte Messwerte liegen in der Zukunft. Core-Uhr prüfen.','Stored readings are in the future. Check the Core clock.'),'report-notice');
   button(root,t('Lokale Berichte löschen','Clear local reports'),clearReport);return;
  }
 }
 const period=reportWindow(at,zone,reportYesterday);
 const {start,end}=period,span=end-start;
 const data=analyseDay(rows,period);
 const bar=add(root,'div','','report-header'),days=add(bar,'div','','report-days');
 for(const [index,text] of [t('Heute','Today'),t('Gestern','Yesterday')].entries()){
  const b=button(days,text,()=>{reportYesterday=!!index;renderDailyReport();});
  b.dataset.day=String(index);b.setAttribute('aria-pressed',String(!!index===reportYesterday));
  if(focus===String(index))b.focus({preventScroll:true});
 }
 add(bar,'small',new Date((reportYesterday?start:at)*1000).toLocaleString(eventLanguages[uiLanguage].locale,
  {timeZone:zone,dateStyle:'medium',timeStyle:reportYesterday?undefined:'short'})+' · '+zone);
 const hero=add(root,'div','','report-hero');
 const ring=add(hero,'strong',data.score===null?'—':m(data.score,'%'),'report-ring');
 ring.style.setProperty('--score',(data.score??0)+'%');
 const label=add(hero,'div');
 add(label,'h3',t('Klima im Zielbereich','Climate on target'));
 add(label,'strong',data.observed?fmt(data.inside)+t(' von ',' of ')+fmt(data.observed):
  t('Noch keine Messzeit','No observed time yet'));
 const gap=Math.max(0,span-data.observed);
 const coverage=gap?t('Datenlücke · ','Data gap · ')+fmt(gap):
  data.observed?t('Lückenlos erfasst','Full coverage'):t('Erste Messung abwarten','Waiting for first reading');
 add(label,'small',coverage+
  (data.score===null?t(' · Bewertung ab 30 min und 75 % Abdeckung',' · Score from 30 min and 75% coverage'):''));
 renderReportHours(hero,data.hourly,end);
 const grid=add(root,'div','','report-grid');
 function tile(name,value,description){
  const item=add(grid,'div','','report-tile');
  add(item,'h4',name);add(item,'strong',value);add(item,'small',description);return item;
 }
 tile(t('Nachts zu feucht','High night humidity'),data.nightTime?fmt(data.nightWet):'—',
  data.nightTime?t('Spitze ','Peak ')+m(data.nightPeak,'%')+' · '+fmt(data.nightTime)+t(' erfasst',' observed'):
   t('Keine Messzeit von 22 bis 6 Uhr','No readings from 22:00 to 06:00'));
 const water=t('Wasserentnahme','Water drawn');
 if(!data.tanks.length)tile(water,'—',reportYesterday?t('Kein Tankverlauf','No tank history'):
  !demo&&reportTankSamples().length?t('Erste Messung abwarten','Waiting for first reading'):
  t('Im Sensorassistenten Leerwert, Vollwert und Liter eintragen.','Set empty, full and litres in the sensor assistant.'));
 for(const tank of data.tanks){
  const card=tile(water,tank.observed?'≈ '+m(tank.used,'L'):'—',
   (demo?tank.source:displaySignalSource(tank.source,distanceSignal))+' · '+fmt(tank.observed)+t(' erfasst',' observed'));
  if(tank.latest?.litres!=null&&!tank.pending)add(card,'small',t('Letzter Stand ','Last level ')+m(tank.latest.litres,'L'));
  for(const line of tankReportLines(tank))add(card,'small',line);
  if(!tank.observed)add(card,'small',t('Auf gültige Messpaare mit Tankvolumen warten.','Waiting for valid reading pairs with tank capacity.'));
 }
 tile(t('Stromverbrauch','Energy used'),data.powered?'≈ '+m(data.wh,'Wh'):'—',
  data.powered?[...data.outputs].join(', ')+' · '+fmt(data.powered)+t(' erfasst',' observed'):
   reportYesterday?t('Keine Zählerdaten','No counter data'):!demo&&reportEnergy().length?
   t('Zwei gültige Zählerstände abwarten.','Waiting for two valid counter readings.'):
   t('Für die Schätzung einen Wh-Zähler starten.','Start a Wh counter for an estimate.'));
 const advice=add(root,'div','','report-advice');
 add(advice,'h4',t('Was du prüfen kannst','What to check'));
 const list=add(advice,'ul');
 const tip=(de,en)=>add(list,'li',t(de,en));
 if(data.tanks.some(r=>r.losses))tip('Ungewöhnlicher Wasserverlust. Tank, Schläuche und Pumpenlauf prüfen.',
  'Unusual water loss. Check the tank, hoses and pump runtime.');
 if(data.tanks.some(r=>r.spikes||r.pending))tip('Bei Sprüngen den Sensor auf Tropfen und freie Sicht prüfen.',
  'Check for droplets or obstructions at the distance sensor.');
 if(!reportYesterday&&data.tanks.some(r=>r.days!==null&&r.days<2))tip('Der Vorrat reicht voraussichtlich weniger als zwei Tage. Nachfüllen einplanen.',
  'The supply may last less than two days. Plan a refill.');
 if(data.nightWet>=900)tip('Nachts steigt die Feuchte über das Ziel. Luftaustausch und Kondenswasser vor dem Morgen prüfen.',
  'Night humidity exceeds the target. Check ventilation and condensation before morning.');
 else if(data.wet>=900)tip('Feuchte über dem Ziel. Luftaustausch und Bewässerungszeiten prüfen.',
  'Humidity above target. Check ventilation and watering times.');
 if(data.dry>=900)tip('Feuchte unter dem Ziel. Sensorposition und Wasservorrat prüfen.',
  'Humidity below target. Check sensor placement and water supply.');
 if(data.hot>=900)tip(fmt(data.hot)+' zu warm. Wärmeeintrag durch Licht und Abluft prüfen.',
  'Too warm for '+fmt(data.hot)+'. Check heat from lights and exhaust airflow.');
 if(data.cold>=900)tip(fmt(data.cold)+' zu kühl. Zugluft und Nachtabsenkung prüfen.',
  'Too cold for '+fmt(data.cold)+'. Check for draughts and night setback.');
 if(data.score===null)tip('Dashboard sichtbar lassen und Temperatur- sowie Feuchtesensor prüfen.',
  'Keep the dashboard visible and check both temperature and humidity sensors.');
 if(!list.children.length)tip('Kein akuter Hinweis in der beobachteten Zeit. Zielbereiche regelmäßig prüfen.',
  'No urgent indication during observed time. Review target ranges regularly.');
 const method=add(root,'details');method.open=!!explanationOpen;
 add(method,'summary',t('Daten und Berechnung','Data and method'));
 if(data.ranges.size===1){
  const [lo,hi,min,max,temp,rh]=data.ranges.values().next().value;
  const names={history:t('Verlauf','History'),goal:t('Zielassistent','Goal setup'),rule:t('Regel','Rule'),core:'Core'};
  add(method,'p',m(lo)+'–'+m(hi,'C')+' ('+names[temp]+') · '+m(min)+'–'+m(max,'%')+' ('+names[rh]+')');
 }else if(data.ranges.size>1)add(method,'p',t('Zielbereiche haben sich geändert.','Target ranges changed.'));
 add(method,'p',t('Bewertung = gemeinsame Zielzeit für Temperatur und Feuchte geteilt durch beobachtete Zeit. Es gelten Verlauf, Zielassistent, eindeutige Regeln und zuletzt Core-Ziele ±2 °C und ±5 Prozentpunkte. Nacht von 22 bis 6 Uhr.',
  'Score = time both temperature and humidity were in range divided by observed time. Uses History ranges, then goal setup, unambiguous rules and finally Core targets ±2 °C and ±5 percentage points. Night runs from 22:00 to 06:00.'));
 add(method,'p',t('Wasser aus Tankstand geschätzt. Sprünge und Nachfüllungen zählen getrennt. Prognose ab 6 h Messzeit. Strom aus Leistung und Laufzeit aktiver Wh-Zähler.',
  'Water estimated from tank level. Jumps and refills are counted separately. Forecast from 6 h of readings. Energy based on power and runtime of active Wh counters.'));
 if(!demo){
  add(method,'p',t('Alle 5 min bei sichtbarem Dashboard, bis zu 3 Tage lokal im Browser. Lücken über 6 min und Neustarts zählen nicht mit.',
   'Every 5 min while the dashboard is visible, up to 3 days in this browser. Gaps over 6 min and restarts are excluded.'));
  button(method,t('Lokale Berichte löschen','Clear local reports'),clearReport);
 }
}
