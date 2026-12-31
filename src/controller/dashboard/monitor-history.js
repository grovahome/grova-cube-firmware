// Snapshot the existing status stream once every five minutes of Core uptime.
// Never interpolate outages, mix boards or merge curves across reboots.
const monitorStep=300,monitorGap=monitorStep+12,monitorLimit=288,monitorFileLimit=96*1024;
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
 if(!book.temporary){
  try{
   const raw=JSON.stringify(monitorSession(book));
   if(raw.length>monitorFileLimit)throw Error();
   localStorage.setItem(key,raw);
  }catch{book.temporary=true;}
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
 if(!freshSetupStatus()||!monitorReading||!b?.rows.length||b.boot!==state.boot_session_id)return;
 const warnings=monitorWarnings(monitorReading);
 // Explicit fields only. Exclude board and boot IDs, configured names and network details.
 const report={format:'grova-system-monitor',version:1,firmware:b.version,interval_s:monitorStep,
  current:monitorPoint(state.uptime_s,monitorReading),loop_ms:monitorReading.loop,loop_peak_ms:monitorReading.peak,
  warnings:[...warnings.keys()],history:b.rows,
  previous:b.previous?{version:b.previous.version,history:b.previous.rows}:null};
 try{
  if(downloadJson(report,'grova-system-monitor.json',monitorFileLimit,0))return;
 }catch{}
 el('monitorDownloadNote').textContent=studioText('Download fehlgeschlagen.','Download failed.');
}
function renderMonitorHistory(body){
 const t=studioText,add=studioItem,book=monitorBook;
 let detail=el('monitorLong');
 if(!book?.rows.length){detail?.remove();return;}
 if(!detail){
  detail=add(body,'details');detail.id='monitorLong';
  add(detail,'summary').id='monitorLongTitle';
  const actions=add(detail,'div','','studio-actions');
  const choice=studioSelect(actions,'monitorRange','',[['3600',''],['86400','']],'86400');
  choice.onchange=()=>renderMonitorHistory(body);
  studioButton(actions,'monitorExport','',downloadMonitorReport);
  add(detail,'p','','sub').id='monitorDownloadNote';
  add(detail,'div').id='monitorLongBody';
  detail.ontoggle=()=>{if(detail.isConnected)renderMonitorHistory(body);};
 }
 el('monitorLongTitle').textContent=t('24-Stunden-Verlauf und Firmwarevergleich','24-hour history and firmware comparison');
 if(!detail.open)return;
 const range=el('monitorRange'),span=Number(range.value);
 const last=book.rows.at(-1),end=last.up+Math.floor((state.uptime_s-last.up)/monitorStep)*monitorStep;
 if(detail.rendered===last&&detail.hours===span&&detail.language===uiLanguage&&detail.end===end)return;
 detail.rendered=last;detail.hours=span;detail.language=uiLanguage;detail.end=end;
 range.setAttribute('aria-label',t('Zeitraum','Time span'));
 range.options[0].textContent=t('Letzte Stunde','Last hour');
 range.options[1].textContent=t('Letzte 24 Stunden','Last 24 hours');
 el('monitorExport').textContent=t('Bericht laden · JSON','Download report · JSON');
 el('monitorDownloadNote').textContent=t('Der Bericht enthält alle erfassten Messpunkte ohne Gerätekennung.','The report includes all recorded points without the device ID.');
 const panel=el('monitorLongBody');panel.replaceChildren();
 const rows=book.rows.filter(row=>end-row.up<span);
 add(panel,'p',t('Messpunkte','Data points')+' · '+rows.length+t(' · alle fünf Minuten bei sichtbarem Dashboard. Lücken bleiben offen.',
  ' · every five minutes while the dashboard is visible. Gaps are left blank.'),'sub');
 if(book.temporary)add(panel,'p',t('Verlauf nur in diesem Tab verfügbar.','History available only in this tab.'),'sub');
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
