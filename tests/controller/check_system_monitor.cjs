// Feed the real status path. Extra redraws, duplicate replies and missing
// windows must never turn a single CPU spike into sustained load.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();

async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[];
 const de=lang==='de',title=de?'Systemmonitor':'System monitor';
 const m={cpu_pct:[25,70],sample_id:1,sample_ms:3000,sample_age_ms:80,chip_c:43.2,
  slot_bytes:6553600,app_bytes:2949120,heap_bytes:307200,loop_peak_us:18250};
 Object.assign(d,{system_monitor:m,uptime_s:20,free_heap:153600,flash_bytes:16777216,psram_bytes:8388608,free_psram:6291456});
 Object.assign(d.loop_timing,{last_us:3500,max_us:900000});
 d.minimum_free_heap=1024;
 const page=await browser.newPage({viewport:{width,height:820}});
 page.setDefaultTimeout(7500);
 let offline=false,requests=0;
 page.on('pageerror',err=>errors.push(err.message));
 await page.addInitScript(lang=>{
  localStorage.setItem('grova.uiLanguage',lang);
  window.setInterval=()=>0;
 },lang);
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status'){
   ++requests;
   return offline?route.abort():route.fulfill({json:d,headers:{'X-GROVA-Role':de?'viewer':'admin'}});
  }
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const panel=page.locator('#systemMonitor'),body=page.locator('#systemMonitorBody');
 const alert=page.locator('#systemMonitorAlert'),notices=body.locator('.monitor-notices li');
 const history=()=>page.evaluate(()=>monitorHistory.length);
 const values=()=>body.locator('.monitor-tile strong').allTextContents();
 const checkLayout=async()=>{
  assert.equal(await panel.evaluate(n=>n.scrollWidth<=n.clientWidth+1&&
   document.documentElement.scrollWidth<=innerWidth+1),true);
 };
 async function next(step=1){
  m.sample_id=(m.sample_id+step)>>>0;d.uptime_s+=3*step;
  await refresh(page);
 }
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 assert.equal(await body.textContent(),'');
 await page.click('#nav-settings');
 await page.fill('#settingSearch','CPU PSRAM');
 await page.press('#settingSearch','Enter');
 await body.locator('.monitor-tiles').first().waitFor();
 assert.equal(await page.locator('#systemMonitorTitle').innerText(),title);
 assert.equal(requests,1);
 assert.equal(await history(),1);
 assert.equal(await notices.count(),0);
 assert.deepEqual((await values()).slice(0,5),['25 %','70 %',de?'43,2 °C':'43.2 °C',de?'3,5 ms':'3.5 ms',de?'18,25 ms':'18.25 ms']);
 assert.match((await values())[5],/^[\d,.]+ ms$/);
 assert.match(await body.innerText(),/16 MiB/);
 assert.deepEqual(await body.locator('.monitor-bar>div').evaluateAll(nodes=>nodes.map(n=>n.style.width)),['50%','25%','45%']);
 await checkLayout();
 // CPU/chip/loop need three successive complete measurement windows.
 m.cpu_pct=[90,100];m.chip_c=75;m.loop_peak_us=750000;
 await next();await next(0);await next(0);
 assert.equal(await history(),2);
 assert.equal(await notices.count(),0);
 await next();assert.equal(await notices.count(),0);
 await next();assert.equal(await notices.count(),4);
 assert.equal(await body.locator('svg path').count(),3);
 await checkLayout();
 await page.click('#nav-overview');
 assert.equal(await alert.isVisible(),true);
 await alert.click();
 assert.equal(await panel.evaluate(n=>n.open),true);
 await next(2); // A missed sample ends the trend and any sustained warnings.
 assert.equal(await history(),1);assert.equal(await notices.count(),0);
 // Memory and slot pressure are current values, independent of boot minima.
 d.free_heap=131072;d.free_psram=524288;m.app_bytes=5898239;m.cpu_pct=[0,0];m.chip_c=40;m.loop_peak_us=100;
 await next();assert.equal(await notices.count(),0);
 d.free_heap--;d.free_psram--;m.app_bytes++;
 await next();assert.equal(await notices.count(),3);
 await page.selectOption('#uiLanguage',de?'en':'de');
 assert.match(await notices.first().innerText(),de?/Under 128/:/Unter 128/);
 assert.equal(await history(),3);
 await page.selectOption('#uiLanguage',lang);
 assert.equal(await page.evaluate(()=>state.healthy&&state.active_faults.length===0),true);
 d.free_heap=153600;d.free_psram=6291456;m.app_bytes=2949120;
 await next();assert.equal(await notices.count(),0);
 assert.equal(await alert.getAttribute('hidden')!==null,true);
 // Do not display bogus percentages, legacy data as zero, or stale samples.
 Object.assign(m,{cpu_pct:[101,null],chip_c:126,app_bytes:m.slot_bytes+1,heap_bytes:d.free_heap-1});
 d.psram_bytes=0;
 await next();
 assert.deepEqual((await values()).slice(0,3),['—','—','—']);
 assert.equal(await body.locator('.monitor-bar').count(),0);
 assert.match(await body.innerText(),de?/Nicht erkannt/:/Not detected/);
 m.cpu_pct=[42,80];m.sample_age_ms=6001;
 await next();
 assert.equal(await history(),0);
 assert.equal((await values())[0],'—');assert.equal((await values())[4],'—');
 delete d.system_monitor;await next();
 assert.equal((await values())[1],'—');
 d.system_monitor=m;m.sample_age_ms=10;m.sample_id=0xfffffffe;
 await next();await next();
 assert.equal(await history(),2);
 await page.evaluate(()=>{setupReceivedAt=performance.now()-9001;updateOnboarding();});
 assert.equal(await history(),0);
 assert.match(await body.innerText(),de?/Keine aktuellen/:/No current/);
 await next();await next();
 assert.equal(await history(),2);
 d.boot_session_id='0000000000000002';
 await next();assert.equal(await history(),1);
 offline=true;await refresh(page);
 assert.equal(await history(),0);assert.equal(await body.locator('svg').count(),0);
 offline=false;await next();
 assert.equal(await history(),1);
 // Exercise the HTTP threshold independently of real network latency.
 assert.deepEqual(await page.evaluate(()=>{
  const counts=[];
  for(const ms of [1000,1001,1050,999]){
   recordSystemMonitor(state,ms,false);
   counts.push(monitorWarnings(monitorReading).has('elapsed'));
  }
  for(let i=0;i<34;i++){
   state.system_monitor.sample_id++;recordSystemMonitor(state,50,false);
  }
  return [...counts,monitorHistory.length];
 }),[false,false,true,false,30]);
 await exerciseHistory({page,d,m,next,checkLayout,de,width});
 await exerciseRecorder({page,d,m,next,checkLayout,de,width});
 d.cube_id='changed-core';
 await next();
 assert.equal(await history(),0);assert.equal(await body.locator('svg').count(),0);
 assert.equal(await page.locator('#monitorExport').count(),0);
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}

async function openHistory(page){
 await page.click('#monitorLongTitle');
 // Native details exposes the controls before its toggle handler renders the charts.
 await page.locator('#monitorLong[open] .monitor-charts').waitFor();
}

async function exerciseRecorder({page,d,m,next,checkLayout,de,width}){
 // Begin after a whole day of Core uptime, with no browser observations from this boot.
 await page.click('#nav-overview');
 d.boot_session_id='0000000000000005';d.uptime_s=86103;
 d.free_heap=175000;
 Object.assign(m,{cpu_pct:[20,30],log_revision:289,log_up:d.uptime_s,log_warnings:64,incident_up:86100});
 const rows=Array.from({length:288},(_,i)=>[3+i*300,i%101,32,i===1?null:427,200000-Math.max(i-281,0)*4200,6291456]);
 const data={version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,revision:m.log_revision,rows,
  incident:{flags:68,sample:[86100,99,31,-150,175000,6291456],before:rows.slice(-8,-1),peak_us:234500}};
 let reads=0,serve=route=>route.fulfill({json:data});
 await page.route('**/api/v1/history/system',route=>{++reads;assert.equal(route.request().method(),'GET');return serve(route);});
 await next(0);
 assert.equal(reads,0); // Unrelated views get only status flags, never the full log.
 assert.equal(await page.evaluate(()=>monitorWarnings(monitorReading).has('heapTrend')),true);
 await page.evaluate(()=>openSetting('systemMonitorTitle'));
 await page.waitForFunction(()=>monitorBook?.synced===289);
 await openHistory(page);
 const detail=page.locator('#monitorLongBody');
 assert.match(await detail.innerText(),de?/Letzte Auffälligkeit/:/Latest incident/);
 assert.match(await detail.innerText(),/288/);
 await next(0);
 assert.equal(reads,1);
 await checkLayout();
 const [file]=await Promise.all([page.waitForEvent('download'),page.click('#monitorExport')]);
 const raw=fs.readFileSync(await file.path(),'utf8');
 assert(!raw.includes(d.boot_session_id)&&!raw.includes(d.cube_id)&&!raw.includes('do-not-export'));
 const report=JSON.parse(raw);
 assert.equal(report.history.length,288);
 assert.equal(report.history[0].chip_c,42.7);
 assert.equal(report.history[1].chip_c,null);
 assert.equal(report.history[0].request_ms,null);
 assert(Number.isFinite(report.history.at(-1).request_ms));
 assert.equal(report.incident.before.length,7);
 assert.equal(report.incident.sample.chip_c,-15);
 assert.deepEqual(report.incident.warnings,['cpu0','heapTrend']);
 assert.equal(report.incident.loop_peak_ms,234.5);
 // A full browser day should not need a full rescan for each Core sample.
 // Count time lookups rather than benchmarking the speed of the CI runner.
 const match=await page.evaluate(data=>{
  let probes=0;
  const rows=monitorBook.rows.map((row,i)=>({
   get up(){probes++;return row.up;},request_ms:i+1
  }));
  const log=decodeMonitorLog({...monitorBook,rows},data);
  const boundary=[-13,-12,12,13].map(offset=>{
   const rows=[{up:data.rows[1][0]+offset,request_ms:0}];
   return decodeMonitorLog({...monitorBook,rows},data).rows[1].request_ms;
  });
  return {probes,all:log.rows.every((row,i)=>row.request_ms===i+1),boundary,
   sample:log.incident.sample.request_ms,before:log.incident.before[0].request_ms};
 },data);
 assert.deepEqual(match.boundary,[null,0,0,null]);
 assert(match.all&&match.sample===288&&match.before===281);
 assert(match.probes<=3000,`Too many history time lookups: ${match.probes}`);
 // A different boot, invalid row or an unrelated field must never enter a report.
 assert(await page.evaluate(data=>{
  for(const changed of [{boot_session_id:'0000000000000006'},{revision:15},{cube_id:'other'},
    {rows:[...data.rows,data.rows.at(-1)]},{rows:[data.rows.at(-1),data.rows.at(-1)]},
    {rows:[[86103,110,1,350,150000,5000000]]},{incident:{...data.incident,secret:'do-not-export'}}]){
   try{decodeMonitorLog(monitorBook,{...data,...changed});return false;}catch{}
  }
  return true;
 },data));
 m.log_revision=data.revision=290;
 m.log_warnings=0;
 d.free_heap=210000;
 serve=route=>route.fulfill({json:{...data,boot_session_id:'0000000000000001'}});
 await next(0);
 await page.waitForSelector('#monitorRetry');
 assert.equal(await page.evaluate(()=>monitorBook.synced),289);
 assert.match(await detail.innerText(),de?/Browserkopie/:/browser copy/);
 serve=route=>route.fulfill({json:data});
 await page.click('#monitorRetry');
 await page.waitForFunction(()=>monitorBook.synced===290);
 assert.equal(reads,3);
 if(width===1280){
  m.log_revision=data.revision=291;
  let release;
  const pending=new Promise(resolve=>{release=resolve;});
  serve=async route=>{await pending;await route.fulfill({json:data});};
  await next(0);
  await page.waitForFunction(()=>monitorBook.loading);
  d.boot_session_id='0000000000000006';d.uptime_s=5;
  delete m.incident_up;delete m.log_up;m.log_revision=null;
  await next(0);
  release();
  await page.waitForFunction(()=>!historyReading);
  assert.equal(await page.evaluate(()=>monitorBook.rows.length),1);
  assert.equal(await page.evaluate(()=>!!monitorBook.incident),false);
  assert.match(await detail.innerText(),/PSRAM/);
 }
}

async function exerciseHistory({page,d,m,next,checkLayout,de,width}){
 const key='grova.monitor.v1:'+d.cube_id;
 await page.evaluate(key=>{localStorage.removeItem(key);monitorBook=null;},key);
 const report=async()=>{
  const event=page.waitForEvent('download');
  await page.click('#monitorExport');
  const file=await event;
  assert.equal(file.suggestedFilename(),'grova-system-monitor.json');
  const raw=fs.readFileSync(await file.path(),'utf8');
  assert(!raw.includes('do-not-export')&&!raw.includes(d.cube_id)&&!raw.includes(d.boot_session_id)&&!raw.includes(d.firmware_image_sha256));
  assert(Buffer.byteLength(raw)<96*1024);
  return JSON.parse(raw);
 };
 Object.assign(d,{boot_session_id:'0000000000000003',firmware_version:'founder-dev.20261231.592',
  firmware_image_sha256:'a'.repeat(64),psram_bytes:8388608,secret:'do-not-export'});
 Object.assign(m,{cpu_pct:[12,23],chip_c:44,heap_bytes:307200,app_bytes:2949120,loop_peak_us:500});
 for(let i=0;i<7;i++){
  d.free_heap=200000-i*3200;d.free_psram=6291456-i*32000;
  await next(100);
  if(!i){
   await openHistory(page);
   await page.focus('#monitorRange');
   await next(0);
  }
 }
 const stats=page.locator('#monitorLongBody');
 assert.equal(await stats.locator('.monitor-charts path').count(),6);
 assert.equal(await page.evaluate(()=>document.activeElement.id),'monitorRange');
 assert.deepEqual(await page.evaluate(()=>[...monitorWarnings(monitorReading).keys()]),['heapTrend','psramTrend']);
 const first=await report();
 assert.equal(first.history.length,7);assert.equal(first.previous,null);
 assert.deepEqual(first.warnings,['heapTrend','psramTrend']);
 assert.equal(first.current.free_heap,d.free_heap);
 assert.equal(first.current.cpu1_pct,23);
 assert.match(await stats.innerText(),de?/Firmwarevergleich/:/Firmware comparison/);
 await checkLayout();
 d.free_heap=200000;d.free_psram=6291456;await next();
 assert.equal(await page.locator('.monitor-notices li').count(),0);
 // The next observed point has a time gap. Do not draw a connecting line.
 await next(300);
 assert.equal(((await stats.locator('svg path').first().getAttribute('d')).match(/M/g)||[]).length,2);
 await page.selectOption('#monitorRange','3600');
 assert.equal(await page.evaluate(()=>monitorBook.rows.length),8);
 // Record a fresh version after boot, then reload to check the persisted comparison.
 d.boot_session_id='0000000000000004';d.firmware_version='founder-dev.20261231.593';
 d.firmware_image_sha256='b'.repeat(64);d.uptime_s=8;m.app_bytes=2000000;m.cpu_pct=[42,30];
 await next();
 assert.match(await stats.innerText(),/592 → founder-dev.*593/);
 assert.match(await stats.locator('tbody tr').first().innerText(),/12 %.*42 %/);
 await checkLayout();
 await page.reload();
 await page.waitForFunction(()=>connected&&!statusBusy);
 await page.evaluate(()=>openSetting('systemMonitorTitle'));
 await openHistory(page);
 const updated=await report();
 assert.equal(updated.history.length,1);
 assert.equal(updated.previous.history.length,1);
 assert.equal(updated.previous.history[0].app_bytes,2949120);
 assert.equal(updated.current.app_bytes,2000000);
 // Distinguish simultaneous load signals from historical peaks.
 m.cpu_pct=[96,39];d.dashboard_http_timing.active=1;d.mqtt.tcp_connect_pending=true;
 await next();await next();await next();
 const hints=await page.locator('#monitorLive').innerText();
 assert.match(hints,/MQTT/);assert.match(hints,/Dashboard|dashboard/);
 if(width!==1280)return;
 const result=await page.evaluate(key=>{
  const raw=localStorage.getItem(key),saved=Storage.prototype.setItem;
  let writes=0,blocked=false;
  Storage.prototype.setItem=function(name,data){
   if(name===key){writes++;if(blocked)throw Error('storage blocked');}
   return saved.call(this,name,data);
  };
  try{
   const d=structuredClone(state),r=monitorSnapshot(d,48);
   for(let i=0;i<325;i++){
    d.uptime_s+=300;r.id+=100;
    collectMonitorHistory(d,r);
    collectMonitorHistory(d,r);
   }
   const retained=monitorBook.rows.length,count=writes;
   const trail=monitorBook.rows.slice(-7).map((row,i)=>({...row,free_heap:200000-i*3200}));
   const loss=rows=>monitorDecline(rows,'free_heap',16384,180000);
   const decline=loss(trail);
   const allocation=loss(trail.map((row,i)=>({...row,free_heap:i<3?200000:180000})));
   trail[6].up+=20;
   const gap=loss(trail);
   blocked=true;
   d.uptime_s+=300;collectMonitorHistory(d,r);
   const temporary=monitorBook.temporary;
   blocked=false;
   const bad=JSON.parse(raw);
   bad.rows[0].address='do-not-export';
   localStorage.setItem(key,JSON.stringify(bad));monitorBook=null;
   collectMonitorHistory(d,r);
   const rejected=monitorBook.temporary&&monitorBook.rows.length===1&&monitorBook.previous===null;
   localStorage.setItem(key,raw);
   const fake=studioItem(document.body,'div');fake.id='previewData';
   monitorBook=null;
   collectMonitorHistory(d,r);
   const isolated=monitorBook.temporary&&monitorBook.previous===null&&localStorage.getItem(key)===raw;
   fake.remove();
   return {retained,count,decline,allocation,gap,temporary,rejected,isolated};
  }finally{Storage.prototype.setItem=saved;localStorage.setItem(key,raw);monitorBook=null;}
 },key);
 assert.deepEqual(result,{retained:288,count:325,decline:true,allocation:false,gap:false,temporary:true,rejected:true,isolated:true});
}

(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']])await exercise(browser,width,lang);
  console.log('System monitor: DE/EN, roles, timing, notices, PSRAM log, incident reports, safe export and firmware comparison passed');
 }finally{await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
