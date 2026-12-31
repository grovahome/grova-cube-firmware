// For live tiles use only the normal status GET. Keep a short, volatile history of
// distinct measurement windows; a command can trigger another GET in the same one.
const monitorHistory=[];
let monitorReading=null,slowStatusCount=0;
function monitorMemory(total,free){
 if(!isUint32(total)||!total||!isUint32(free)||free>total)return null;
 return {total,free,used:100*(total-free)/total};
}
function monitorSnapshot(d,elapsed){
 const m=d.system_monitor||{};
 const windowOk=isUint32(m.sample_id)&&isUint32(m.sample_ms)&&m.sample_ms>=3000&&m.sample_ms<=6000&&
  isUint32(m.sample_age_ms)&&m.sample_age_ms<=6000;
 const cpu=index=>{
  const n=Array.isArray(m.cpu_pct)?m.cpu_pct[index]:null;
  return windowOk&&isUint32(n)&&n<=100?n:null;
 };
 const flash=isUint32(d.flash_bytes)&&d.flash_bytes?d.flash_bytes:null;
 const loop=d.loop_timing?.last_us;
 return {id:windowOk?m.sample_id:null,ms:windowOk?m.sample_ms:null,
  cpu0:cpu(0),cpu1:cpu(1),chip:Number.isFinite(m.chip_c)&&m.chip_c>=-40&&m.chip_c<=125?m.chip_c:null,
  heap:monitorMemory(m.heap_bytes,d.free_heap),psram:monitorMemory(d.psram_bytes,d.free_psram),
  noPsram:d.psram_bytes===0,flash,slot:isUint32(m.app_bytes)&&m.app_bytes&&isUint32(m.slot_bytes)&&m.slot_bytes<=flash?
   monitorMemory(m.slot_bytes,m.slot_bytes-m.app_bytes):null,
  loop:isUint32(loop)?loop/1000:null,peak:windowOk&&isUint32(m.loop_peak_us)?m.loop_peak_us/1000:null,
  elapsed:Number.isFinite(elapsed)&&elapsed>=0?Math.round(elapsed):null};
}
function resetSystemMonitor(){
 monitorReading=null;monitorHistory.length=0;slowStatusCount=0;
}
function recordSystemMonitor(d,elapsed,reset){
 if(!freshSetupStatus()){
  resetSystemMonitor();
  renderSystemMonitor();
  return;
 }
 if(reset)resetSystemMonitor();
 const row=monitorSnapshot(d,elapsed),prev=monitorHistory.at(-1);
 slowStatusCount=row.elapsed>=1000?Math.min(3,slowStatusCount+1):0;
 if(row.id===null)monitorHistory.length=0;
 else if(prev?.id===row.id)monitorHistory[monitorHistory.length-1]=row;
 else{
  // Never connect a graph or accumulate high readings across missing windows.
  if(prev&&((row.id-prev.id)>>>0)!==1)monitorHistory.length=0;
  monitorHistory.push(row);
  if(monitorHistory.length>30)monitorHistory.shift();
 }
 monitorReading=row;
 collectMonitorHistory(d,row);
 renderSystemMonitor();
}
function gateSystemMonitor(){
 if(monitorReading&&!freshSetupStatus()){
  resetSystemMonitor();
  renderSystemMonitor();
 }else if(currentView==='settings'&&el('systemMonitor').open&&!el('systemMonitorBody').hasChildNodes()){
  renderSystemMonitor();
 }
}
function monitorWarnings(r){
 const t=studioText,warnings=new Map();
 const flags=r.id!==null?monitorFlagNames(state.system_monitor?.log_warnings):[];
 const high=(key,limit)=>flags.includes(key)||monitorHistory.length>=3&&monitorHistory.slice(-3).every(row=>row[key]>=limit);
 if(r.heap?.free<128*1024)warnings.set('heap',t('Unter 128 KiB interner RAM frei. Prüfe laufende Dienste.','Under 128 KiB internal RAM free. Check running services.'));
 if(r.psram?.free<512*1024)warnings.set('psram',t('Unter 512 KiB PSRAM frei. Prüfe die Speicherdauer der Verläufe.','Under 512 KiB PSRAM free. Check history retention.'));
 if(r.slot?.used>=90)warnings.set('slot',t('Firmware belegt mindestens 90 % des Slots. Prüfe vor dem Update die Größe.','Firmware occupies at least 90% of the slot. Check the size before updating.'));
 for(const i of [0,1])if(high('cpu'+i,90))warnings.set('cpu'+i,t('Kern ','Core ')+i+t(' liegt bei mindestens 90 % Last.',' has at least 90% load.'));
 if(high('chip',75))warnings.set('chip',t('Chip ab 75 °C. Prüfe die Belüftung.','Chip at or above 75 °C. Check ventilation.'));
 if(high('peak',750))warnings.set('peak',t('Steuerschleife ab 750 ms. Prüfe die Laufzeiten in der Diagnose.','Control loop at or above 750 ms. Check timings in diagnostics.'));
 if(slowStatusCount>=3)warnings.set('elapsed',t('Statusabruf dauert mindestens eine Sekunde. Prüfe die WLAN-Verbindung.','Status takes at least one second. Check Wi-Fi.'));
 if(monitorBook&&r.id!==null){
  const rows=monitorBook.rows;
  if(flags.includes('heapTrend')||monitorDecline(rows,'free_heap',16384,r.heap?.free))
   warnings.set('heapTrend',t('Freier RAM sinkt seit mindestens 30 Minuten. Prüfe den Verlauf bei gleichbleibender Last.',
    'Free RAM has fallen for at least 30 minutes. Review history under a steady load.'));
  if(flags.includes('psramTrend')||monitorDecline(rows,'free_psram',131072,r.psram?.free))
   warnings.set('psramTrend',t('Freier PSRAM sinkt seit mindestens 30 Minuten. Prüfe laufende Aufzeichnungen.',
    'Free PSRAM has fallen for at least 30 minutes. Check active recordings.'));
 }
 return warnings;
}
function monitorChart(parent,key){
 const ns='http://www.w3.org/2000/svg',svg=document.createElementNS(ns,'svg');
 svg.setAttribute('viewBox','0 0 174 44');svg.setAttribute('preserveAspectRatio','none');
 svg.setAttribute('aria-hidden','true');
 const path=document.createElementNS(ns,'path');
 let d='',move=true;
 monitorHistory.forEach((r,i)=>{
  if(r[key]===null){move=true;return;}
  const fraction=key==='chip'?(r[key]+40)/165:r[key]/100;
  const x=174-6*(monitorHistory.length-1-i),y=42-40*fraction;
  d+=(move?'M':'L')+x+' '+y.toFixed(1)+(move?'h0':'');
  move=false;
 });
 path.setAttribute('d',d);svg.append(path);parent.append(svg);
}
function renderSystemMonitor(){
 const t=studioText,r=monitorReading,monitor=el('systemMonitor'),container=el('systemMonitorBody');
 const alert=el('systemMonitorAlert'),title=el('systemMonitorTitle'),warnings=r?monitorWarnings(r):new Map();
 const count=warnings.size,summary=t('Systemmonitor','System monitor')+
  (count?' · '+count+(count===1?t(' Hinweis',' notice'):t(' Hinweise',' notices')):'');
 monitor.lang=alert.lang=el('systemMonitorLink').lang=uiLanguage;
 el('systemMonitorLink').textContent=t('Systemmonitor öffnen','Open system monitor');
 if(title.textContent!==summary)title.textContent=summary;
 const notice=count?summary+' · '+warnings.values().next().value+' →':'';
 if(alert.textContent!==notice)alert.textContent=notice;
 alert.hidden=!count;
 monitor.classList.toggle('monitor-warn',!!count);
 if(!monitor.open||currentView!=='settings'){container.replaceChildren();return;}
 const add=studioItem;
 // Retain focus and expanded state while live readings refresh.
 const body=el('monitorLive')||add(container,'div');body.id='monitorLive';
 body.replaceChildren();
 if(!r){
  el('monitorLong')?.remove();
  add(body,'p',t('Keine aktuellen Systemdaten. Warte auf die nächste Statusmeldung.','No current system data. Waiting for the next status.'),'sub');
  return;
 }
 if(count){
  const list=add(body,'ul','','monitor-notices');
  for(const text of warnings.values())add(list,'li',text);
  for(const hint of monitorHints(state,warnings))add(body,'p',hint,'sub');
 }
 const value=(n,unit)=>n===null?'—':uiMeasure(n,unit);
 const tiles=add(body,'div','','monitor-tiles');
 function tile(parent,key,label,unit){
  const item=add(parent,'div','','monitor-tile');
  item.classList.toggle('monitor-warn',warnings.has(key));
  add(item,'span',label);
  add(item,'strong',value(r[key],unit));
  return item;
 }
 for(const i of [0,1]){
  const key='cpu'+i;
  monitorChart(tile(tiles,key,t('CPU · Kern ','CPU · Core ')+i,'%'),key);
 }
 monitorChart(tile(tiles,'chip',t('Chiptemperatur','Chip temperature'),'C'),'chip');
 const subtitle=r.ms!==null?t('CPU geschätzt über ','CPU estimated over ')+uiMeasure(r.ms/1000,'s')+
  ' · '+monitorHistory.length+t(' Messfenster im Verlauf',' windows in history'):
  t('CPU-Messfenster noch nicht verfügbar','CPU sample window unavailable');
 add(body,'p',subtitle,'sub');
 add(body,'h3',t('Speicher','Memory'));
 const bytes=n=>n<1048576?uiMeasure(n/1024,'KiB'):uiMeasure(n/1048576,'MiB');
 function memory(key,label){
  const m=r[key],line=add(body,'div','','monitor-memory');
  line.classList.toggle('monitor-warn',warnings.has(key)||warnings.has(key+'Trend'));
  add(line,'strong',label);
  if(!m){
   add(line,'span',key==='psram'&&r.noPsram?t('Nicht erkannt','Not detected'):'—');
   return;
  }
  add(line,'span',bytes(m.free)+t(' frei von ',' free of ')+bytes(m.total));
  const bar=add(line,'div','','monitor-bar');
  bar.setAttribute('aria-hidden','true');
  add(bar,'div').style.width=m.used+'%';
  add(line,'b',uiMeasure(Math.round(m.used*10)/10,'%')+t(' belegt',' used'));
 }
 memory('heap',t('Interner RAM · Heap','Internal RAM · Heap'));
 memory('psram','PSRAM');
 memory('slot',t('Firmware · aktiver Slot','Firmware · active slot'));
 if(r.flash)add(body,'p',t('Flash insgesamt ','Total flash ')+bytes(r.flash),'sub');
 add(body,'h3',t('Reaktionszeiten','Response times'));
 const times=add(body,'div','','monitor-tiles monitor-times');
 tile(times,'loop',t('Letzte Schleife','Last loop'),'ms');
 tile(times,'peak',t('Spitze im Fenster','Window peak'),'ms');
 tile(times,'elapsed',t('Statusabruf','Status request'),'ms');
 add(body,'p',t('Der Statusabruf enthält die Netzwerkzeit. Ein Strich bedeutet, dass ein Wert fehlt.',
  'The status request includes network time. A dash means a reading is unavailable.'),'sub');
 add(body,'p',t('Hinweise auf knappen Speicher erscheinen sofort, auf sinkende Reserven nach 30 Minuten. Sie ändern keine Ausgänge.',
  'Low memory notices appear immediately, falling reserves after 30 minutes. They never change outputs.'),'sub');
 renderMonitorHistory(container);
}
el('systemMonitor').addEventListener('toggle',renderSystemMonitor);
