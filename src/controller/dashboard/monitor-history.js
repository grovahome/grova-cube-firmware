// Keep browser observations for firmware comparison and as a fallback. A .593
// recorder can fill gaps, even for times when this dashboard was closed.
// Never interpolate outages, mix boards or merge curves across reboots.
const monitorStep=300,monitorTolerance=12,monitorGap=monitorStep+monitorTolerance,monitorLimit=288,monitorFileLimit=96*1024;
const monitorFields={
 cpu0_pct:['Kern 0','Core 0','%',100],
 cpu1_pct:['Kern 1','Core 1','%',100],
 chip_c:['Chiptemperatur','Chip temperature','C',125],
 free_heap:['RAM frei','Free RAM','KiB',0xffffffff],
 free_psram:['PSRAM frei','Free PSRAM','MiB',0xffffffff],
 request_ms:['Statusabruf','Status request','ms',0xffffffff],
 app_bytes:['Firmwaregröße','Firmware size','KiB',0xffffffff]
};
const monitorKeys=Object.keys(monitorFields);
let monitorBook=null;
function monitorVersion(v){
 return typeof v==='string'&&v===v.trim()&&/^(?:(?:founder-dev|access-lab)\.\d{8}\.\d{1,10}|v\d{1,5}\.\d{1,5}\.\d{1,5})$/.test(v);
}
function monitorPoint(up,r){
 return {up,cpu0_pct:r.cpu0,cpu1_pct:r.cpu1,chip_c:r.chip,
  free_heap:r.heap?.free??null,free_psram:r.psram?.free??null,request_ms:r.elapsed,
  app_bytes:r.slot?r.slot.total-r.slot.free:null};
}
function validMonitorRows(rows,limit){
 return Array.isArray(rows)&&rows.length>0&&rows.length<=limit&&rows.every((row,i)=>
  isUint32(row?.up)&&(!i||row.up-rows[i-1].up>=monitorStep)&&row.up-rows[0].up<86400&&
  Object.keys(row).length===monitorKeys.length+1&&monitorKeys.every(key=>{
   const n=row[key];
   return n===null||(key==='chip_c'?Number.isFinite(n)&&n>=-40:isUint32(n))&&n<=monitorFields[key][3];
  }));
}
function monitorSession(book){
 return {version:book.version,image:book.image,boot:book.boot,rows:book.rows,previous:book.previous};
}
function readMonitorSession(key){
 const raw=localStorage.getItem(key);
 if(!raw)return null;
 if(raw.length>monitorFileLimit)throw Error();
 const data=JSON.parse(raw),p=data?.previous;
 if(!monitorVersion(data?.version)||!imageDigest(data.image)||typeof data.boot!=='string'||!/^[a-f0-9]{16}$/i.test(data.boot)||
    !validMonitorRows(data.rows,monitorLimit)||p!==null&&(!monitorVersion(p?.version)||!validMonitorRows(p.rows,12)))throw Error();
 return {version:data.version,boot:data.boot,image:data.image,rows:data.rows,previous:p?{version:p.version,rows:p.rows}:null};
}
function monitorRecent(rows){
 // Only compare adjacent observations from the last hour of each build.
 let i=rows.length-1;
 while(i>0&&rows.length-i<12&&rows[i].up-rows[i-1].up<=monitorGap)--i;
 return rows.slice(i);
}
function collectMonitorHistory(d,r){
 const version=d.firmware_version,image=imageDigest(d.firmware_image_sha256),boot=d.boot_session_id,up=d.uptime_s;
 if(!monitorVersion(version)||!image||typeof boot!=='string'||!/^[a-f0-9]{16}$/i.test(boot)||
    !isUint32(up)||typeof d.cube_id!=='string'||!/^[a-z0-9_-]{1,64}$/i.test(d.cube_id)||d.hardware_profile!=='grova_founder_s3'){
  monitorBook=null;return;
 }
 const key='grova.monitor.v1:'+d.cube_id;
 if(monitorBook?.key!==key||monitorBook.boot!==boot||monitorBook.image!==image||monitorBook.version!==version){
  let old=monitorBook?.key===key?monitorBook:null;
  let temporary=!!el('previewData')||!!old?.temporary;
  if(!temporary){
   try{old=readMonitorSession(key);}catch{temporary=true;}
  }
  const book=monitorBook={key,version,image,boot,rows:[],previous:null,temporary};
  if(old?.version===version&&old.image===image){
   if(old.boot===boot)book.rows=old.rows;
   book.previous=old.previous;
  }else if(old?.rows.length&&old.boot!==boot){
   book.previous={version:old.version,rows:monitorRecent(old.rows)};
  }
 }
 const book=monitorBook,last=book.rows.at(-1);
 if(last&&up<last.up){monitorBook=null;return;}
 if(book.rows.length&&up-book.rows[0].up>=86400)book.rows=book.rows.filter(row=>up-row.up<86400);
 if(document.hidden||r.id===null||last&&up-last.up<monitorStep)return;
 const point=monitorPoint(up,r);
 if(!validMonitorRows([point],1))return;
 book.rows.push(point);
 persistMonitorHistory(book);
}
function persistMonitorHistory(book){
 if(!book.temporary){
  try{
   const raw=JSON.stringify(monitorSession(book));
   if(raw.length>monitorFileLimit)throw Error();
   localStorage.setItem(book.key,raw);
  }catch{book.temporary=true;}
 }
}
function monitorFlagNames(flags){
 if(!isUint32(flags)||flags>255)return [];
 return ['heap','psram','cpu0','cpu1','chip','peak','heapTrend','psramTrend'].filter((_,i)=>flags&(1<<i));
}
function decodeMonitorLog(book,data){
 const m=state.system_monitor;
 if(!onlyFields(data,'version','cube_id','boot_session_id','revision','rows','incident')||
    data.version!==1||data.cube_id!==state.cube_id||data.boot_session_id!==book.boot||
    data.revision!==m.log_revision||!Array.isArray(data.rows)||!data.rows.length||data.rows.length>monitorLimit)throw Error();
 const slot=monitorReading.slot;
 // Browser rows are sorted and at least 300 s apart. At most one can
 // supply network timing, even for an incident outside the current day.
 function observedRequest(up){
  let lo=0,hi=book.rows.length-1;
  while(lo<=hi){
   const mid=(lo+hi)>>>1,row=book.rows[mid],delta=row.up-up;
   if(Math.abs(delta)<=monitorTolerance)return row.request_ms;
   if(delta<0)lo=mid+1;else hi=mid-1;
  }
  return null;
 }
 function unpack(a){
  if(!Array.isArray(a)||a.length!==6)throw Error();
  const [up,cpu0_pct,cpu1_pct,tenths,free_heap,free_psram]=a;
  if(!isUint32(up)||up>state.uptime_s||!isUint32(free_heap)||!isUint32(free_psram)||
     (tenths!==null&&!Number.isInteger(tenths)))throw Error();
  return {up,cpu0_pct,cpu1_pct,chip_c:tenths===null?null:tenths/10,free_heap,free_psram,
   request_ms:observedRequest(up),app_bytes:slot?slot.total-slot.free:null};
 }
 const rows=data.rows.map(unpack);
 if(!validMonitorRows(rows,monitorLimit)||rows.at(-1).up!==m.log_up)throw Error();
 const alert=data.incident;
 let incident=null;
 if(alert!==null){
  if(!onlyFields(alert,'flags','peak_us','sample','before')||!isUint32(alert.peak_us)||
     !Array.isArray(alert.before)||alert.before.length>7)throw Error();
  const warnings=monitorFlagNames(alert.flags),sample=unpack(alert.sample),before=alert.before.map(unpack);
  if(!warnings.length||sample.up!==m.incident_up||!validMonitorRows([sample],1)||
     before.length&&(!validMonitorRows(before,7)||before.at(-1).up>=sample.up))throw Error();
  incident={warnings,sample,before,loop_peak_ms:alert.peak_us/1000};
 }else if(Object.hasOwn(m,'incident_up'))throw Error();
 return {rows,incident};
}
async function loadMonitorLog(book){
 const revision=state.system_monitor?.log_revision;
 const selected=()=>book===monitorBook&&freshSetupStatus()&&monitorReading&&el('systemMonitor').open&&
  state.boot_session_id===book.boot&&state.system_monitor?.log_revision===revision;
 if(!revision||!isUint32(revision)||book.loading||book.synced===revision||book.failed===revision||
    document.hidden||!selected())return;
 book.loading=true;
 try{
  const result=await readHistory('system','/api/v1/history/system',selected);
  if(!result||!selected())return;
  if(!result.response.ok)throw Error();
  const {rows,incident}=decodeMonitorLog(book,result.data);
  book.rows=rows;book.incident=incident;book.synced=revision;
  persistMonitorHistory(book);
 }catch{if(selected())book.failed=revision;}
 finally{
  book.loading=false;
  if(selected()&&!document.hidden)renderSystemMonitor();
 }
}
window.addEventListener('storage',event=>{
 if(monitorBook&&isLocalStorageEvent(event)&&(event.key===null||event.key===monitorBook.key))monitorBook=null;
});
function monitorDecline(rows,key,threshold,now){
 // Seven observations span at least 30 minutes. Require a decline in both
 // halves, reject a single allocation, and clear the hint after a recovery.
 if(rows.length<7||!isUint32(now))return false;
 const trail=rows.slice(-7);
 let falls=0;
 for(const [i,row] of trail.entries()){
  if(!isUint32(row[key]))return false;
  if(!i)continue;
  const drop=trail[i-1][key]-row[key];
  if(row.up-trail[i-1].up>monitorGap||drop< -threshold/8)return false;
  if(drop>0)falls++;
 }
 const first=trail[0][key],mid=trail[3][key],last=trail[6][key];
 return falls>=5&&first-mid>=threshold/4&&mid-last>=threshold/4&&first-last>=threshold&&now<=last+threshold/4;
}
function monitorHints(d,warnings){
 const t=studioText,hints=[];
 if(warnings.has('elapsed')&&Number.isInteger(d.wifi_rssi_dbm)&&d.wifi_rssi_dbm>=-127&&d.wifi_rssi_dbm<=-75)
  hints.push(t('Schwacher WLAN-Empfang','Weak Wi-Fi signal')+' ('+uiMeasure(d.wifi_rssi_dbm,'dBm')+').');
 if(warnings.has('cpu0')||warnings.has('cpu1')||warnings.has('peak')||warnings.has('elapsed')){
  if(isUint32(d.dashboard_http_timing?.active)&&d.dashboard_http_timing.active>0)
   hints.push(t('Das Dashboard wird gerade übertragen. Vergleiche die Last nach dem Laden.',
    'The dashboard is being transferred. Compare load after it has finished.'));
  if(['broker_lookup_pending','tcp_connect_pending','broker_handshake_pending','tls_handshake_pending'].some(k=>d.mqtt?.[k]===true))
   hints.push(t('Eine MQTT-Verbindung wird aufgebaut. Prüfe bei wiederholter Last die Erreichbarkeit des Brokers.',
    'An MQTT connection is starting. Check broker reachability if the load recurs.'));
  if(!hints.length)hints.push(warnings.has('peak')?
   t('Prüfe unter Diagnose, welcher Abschnitt den längsten Durchlauf seit dem Start hatte.',
    'Check diagnostics for the longest loop stage since startup.'):
   t('Schließe weitere Dashboard-Tabs und beobachte, ob die Last sinkt.',
    'Close other dashboard tabs and check whether load drops.'));
 }
 return hints;
}
function monitorAverage(rows,key){
 const values=rows.map(row=>row[key]).filter(Number.isFinite);
 return values.length?values.reduce((a,b)=>a+b,0)/values.length:null;
}
function monitorMeasure(key,n){
 const unit=monitorFields[key][2];
 return n===null?'—':uiMeasure(n/(unit==='KiB'?1024:unit==='MiB'?1048576:1),unit);
}
function monitorLine(parent,rows,key,span,end){
 const values=rows.map(row=>row[key]).filter(Number.isFinite);
 if(!values.length)return;
 const low=Math.min(...values),high=Math.max(...values);
 const ns='http://www.w3.org/2000/svg',svg=document.createElementNS(ns,'svg'),path=document.createElementNS(ns,'path');
 svg.setAttribute('viewBox','0 0 300 52');svg.setAttribute('preserveAspectRatio','none');svg.setAttribute('aria-hidden','true');
 let d='',prev=null;
 for(const row of rows){
  const n=row[key];
  if(n===null){prev=null;continue;}
  const x=297-(end-row.up)*294/span,y=high===low?26:48-(n-low)*44/(high-low);
  const move=prev===null||row.up-prev>monitorGap;
  d+=(move?'M':'L')+x.toFixed(2)+' '+y.toFixed(2)+(move?'h0':'');
  prev=row.up;
 }
 path.setAttribute('d',d);svg.append(path);parent.append(svg);
 studioItem(parent,'small',monitorMeasure(key,low)+' – '+monitorMeasure(key,high));
}
function monitorComparison(panel,book){
 const t=studioText,add=studioItem,p=book.previous;
 add(panel,'h4',t('Firmwarevergleich','Firmware comparison'));
 if(!p){
  add(panel,'p',book.version+' · '+t('Nach einem Firmwarewechsel erscheint hier der Vergleich mit dem letzten Stand in diesem Browser.',
   'After a firmware change, this browser will compare against the last recorded build.'),'sub');
  return;
 }
 const before=p.rows,after=monitorRecent(book.rows);
 add(panel,'p',p.version===book.version?
  book.version+t(' · anderes Firmware-Abbild',' · different firmware image'):p.version+' → '+book.version);
 add(panel,'p',t('Durchschnitt aus den letzten Messungen je Version','Average of recent readings per version')+
  ' ('+before.length+' → '+after.length+'). '+t('Vergleiche bei ähnlicher Last.','Compare under similar loads.'),'sub');
 const table=add(panel,'table','','monitor-compare'),head=add(table,'thead'),line=add(head,'tr');
 for(const label of [t('Messwert','Metric'),t('Vorher','Before'),t('Jetzt','Now')])add(line,'th',label).scope='col';
 const body=add(table,'tbody');
 for(const key of monitorKeys){
  const row=add(body,'tr');
  const label=key==='chip_c'?'Chip':key==='app_bytes'?'Firmware':t(...monitorFields[key]);
  add(row,'th',label).scope='row';
  for(const rows of [before,after])add(row,'td',monitorMeasure(key,monitorAverage(rows,key)));
 }
}
function downloadMonitorReport(){
 const b=monitorBook;
 if(!freshSetupStatus()||!monitorReading||!b?.rows.length||b.boot!==state.boot_session_id||b.loading)return;
 const warnings=monitorWarnings(monitorReading);
 // Explicit fields only. Exclude board and boot IDs, configured names and network details.
 const report={format:'grova-system-monitor',version:1,firmware:b.version,interval_s:monitorStep,
  current:monitorPoint(state.uptime_s,monitorReading),loop_ms:monitorReading.loop,loop_peak_ms:monitorReading.peak,
  warnings:[...warnings.keys()],history:b.rows,
  previous:b.previous?{version:b.previous.version,history:b.previous.rows}:null};
 if(b.synced&&b.synced===state.system_monitor?.log_revision)report.incident=b.incident;
 try{
  if(downloadJson(report,'grova-system-monitor.json',monitorFileLimit,0))return;
 }catch{}
 el('monitorDownloadNote').textContent=studioText('Download fehlgeschlagen.','Download failed.');
}
function monitorIncidentLabel(alert){
 const t=studioText,labels={cpu0:t('Kern 0','Core 0'),cpu1:t('Kern 1','Core 1'),heap:'RAM',psram:'PSRAM',
  heapTrend:t('RAM sinkt','RAM falling'),psramTrend:t('PSRAM sinkt','PSRAM falling'),
  chip:t('Chiptemperatur','Chip temperature'),peak:t('Steuerschleife','Control loop')};
 return t('Letzte Auffälligkeit nach ','Latest incident at uptime ')+uiMeasure(alert.sample.up,'s')+
  ' · '+alert.warnings.map(key=>labels[key]).join(', ')+'. '+t('Details im JSON-Bericht.','Details in the JSON report.');
}
function renderMonitorHistory(body){
 const t=studioText,add=studioItem,book=monitorBook;
 let detail=el('monitorLong');
 if(!book){detail?.remove();return;}
 loadMonitorLog(book);
 if(!book.rows.length){detail?.remove();return;}
 if(!detail){
  detail=add(body,'details');detail.id='monitorLong';
  add(detail,'summary').id='monitorLongTitle';
  const actions=add(detail,'div','','studio-actions');
  const choice=studioSelect(actions,'monitorRange','',[['3600',''],['86400','']],'86400');
  choice.onchange=()=>renderMonitorHistory(body);
  studioButton(actions,'monitorExport','',downloadMonitorReport);
  studioButton(actions,'monitorRetry','',()=>{
   if(monitorBook)monitorBook.failed=null;
   renderSystemMonitor();
  });
  add(detail,'p','','sub').id='monitorDownloadNote';
  add(detail,'div').id='monitorLongBody';
  detail.ontoggle=()=>{if(detail.isConnected)renderMonitorHistory(body);};
 }
 const revision=state.system_monitor?.log_revision,remote=!!book.synced&&book.synced===revision;
 const failed=!!revision&&book.failed===revision;
 el('monitorLongTitle').textContent=t('24-Stunden-Verlauf und Firmwarevergleich','24-hour history and firmware comparison')+
  (remote&&book.incident?t(' · Vorfall gespeichert',' · Incident saved'):'');
 if(!detail.open)return;
 const range=el('monitorRange'),span=Number(range.value);
 const last=book.rows.at(-1),end=last.up+Math.floor((state.uptime_s-last.up)/monitorStep)*monitorStep;
 el('monitorExport').disabled=!!book.loading;
 el('monitorRetry').hidden=!failed||!!book.loading;
 el('monitorRetry').textContent=t('Erneut laden','Retry');
 const phase=book.loading?'loading':failed?'error':remote?'core':revision===null?'memory':'local';
 if(detail.rendered===last&&detail.hours===span&&detail.language===uiLanguage&&detail.end===end&&detail.phase===phase)return;
 detail.phase=phase;
 detail.rendered=last;detail.hours=span;detail.language=uiLanguage;detail.end=end;
 range.setAttribute('aria-label',t('Zeitraum','Time span'));
 range.options[0].textContent=t('Letzte Stunde','Last hour');
 range.options[1].textContent=t('Letzte 24 Stunden','Last 24 hours');
 el('monitorExport').textContent=t('Bericht laden · JSON','Download report · JSON');
 el('monitorDownloadNote').textContent=t('Der Bericht enthält alle erfassten Messpunkte ohne Gerätekennung.','The report includes all recorded points without the device ID.');
 const panel=el('monitorLongBody');panel.replaceChildren();
 const rows=book.rows.filter(row=>end-row.up<span);
 if(book.loading)add(panel,'p',t('Lade Verlauf vom Core …','Loading history from Core …'),'sub');
 else if(failed)add(panel,'p',t('Core-Verlauf nicht verfügbar. Gezeigt wird die Browserkopie.',
  'Core history unavailable. Showing the browser copy.'),'sub');
 else if(revision===null)add(panel,'p',t('Kein PSRAM für den Core-Verlauf. Nur der Browser zeichnet auf.',
  'No PSRAM for Core history. Only the browser records data.'),'sub');
 if(remote&&book.incident)add(panel,'p',monitorIncidentLabel(book.incident));
 add(panel,'p',t('Messpunkte','Data points')+' · '+rows.length+' · '+(remote?
  t('Der Core zeichnet alle fünf Minuten auf, auch ohne Browser. Statuslaufzeiten gibt es nur bei Abruf.',
    'The Core records every five minutes without a browser. Request times require a browser.'):
  t('Alle fünf Minuten bei sichtbarem Dashboard. Lücken bleiben offen.',
    'Every five minutes while the dashboard is visible. Gaps are left blank.')),'sub');
 if(book.temporary)add(panel,'p',t('Browserkopie nur in diesem Tab verfügbar.','Browser copy available only in this tab.'),'sub');
 const axis=add(panel,'div','','monitor-axis');
 add(axis,'span',span===3600?t('Vor einer Stunde','One hour ago'):t('Vor 24 Stunden','24 hours ago'));
 add(axis,'span',t('Zuletzt','Latest'));
 const grid=add(panel,'div','','monitor-charts');
 for(const key of monitorKeys){
  if(key==='app_bytes')continue;
  const tile=add(grid,'div');
  add(tile,'strong',t(...monitorFields[key]));
  add(tile,'span','Ø '+monitorMeasure(key,monitorAverage(rows,key)));
  monitorLine(tile,rows,key,span,end);
 }
 add(panel,'p',t('Die Kurven zeigen Minimum und Maximum im gewählten Zeitraum. Ø ist der Mittelwert.',
  'The charts show the minimum and maximum for the selected period. Ø is the mean.'),'sub');
 monitorComparison(panel,book);
}
