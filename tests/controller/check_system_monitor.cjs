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
 d.cube_id='changed-core';
 await next();
 assert.equal(await history(),0);assert.equal(await body.locator('svg').count(),0);
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}

(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']])await exercise(browser,width,lang);
  console.log('System monitor: DE/EN, viewer/admin, status timing, warnings, stale data and reconnect passed');
 }finally{await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1;});
