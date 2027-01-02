// Feed the real dashboard poll, reload the page and check the same local
// observations. No device writes, hidden timers or wall-clock sleeps needed.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();

async function calculations(page){
 const result=await page.evaluate(()=>{
  const tank={empty:500,full:100,minimum:null,capacityLitres:20};
  const horizontal={...tank,shape:'horizontal'};
  const source='VL53L0X@ch6/0x29',midnight=Date.UTC(2026,1,1)/1000;
  const rows=Array.from({length:289},(_,i)=>({at:midnight+i*300,up:i*300,boot:'boot',
   temp:['T',i<12?27:23,21,25,'core'],rh:['H',i<24?75:65,60,70,'core'],
   tanks:[[source,500,100,null,20,200+i*0.25]],power:[['OUT5_1',1,1,10000,i*150000,i]]}));
  const yesterday=reportWindow(midnight+86400,'UTC',true);
  const tankData=data=>analyseTank(data,source,midnight,midnight+86400);
  const event=(mm,next)=>{
   const data=structuredClone(rows.slice(0,next?5:3));
   data[2].tanks[0][5]=mm;
   if(next==='keep')data[3].tanks[0][5]=data[4].tanks[0][5]=mm;
   return tankData(data);
  };
  const slow=structuredClone(rows.slice(0,7));
  slow.forEach((row,i)=>row.tanks[0][5]=300-8*i);
  const broken=structuredClone(rows.slice(0,4));
  broken[1].up+=20;
  broken[2].boot='next';
  const reset=structuredClone(rows.slice(0,3));
  reset[1].power[0][1]++;
  reset[1].rh[0]='other';reset[1].tanks[0][3]='horizontal';
  const dst=date=>{
   const w=reportWindow(Date.parse(date)/1000,'Europe/Berlin',true);
   return [(w.end-w.start)/3600,w.hours.length];
  };
  const transition=structuredClone(rows.slice(0,2));
  transition[0].at=midnight+6*3600-60;transition[1].at=transition[0].at+300;
  const boundary=analyseDay(transition,yesterday);
  const day=analyseDay(rows,yesterday);
  const {observed,inside,score,wh,nightPeak,nightTime,nightWet}=day;
  return {observed,inside,score,wh,nightPeak,nightTime,nightWet,
   boundary:[boundary.nightWet,boundary.hourly[5].observed,boundary.hourly[6].observed],
   dst:[dst('2026-03-30T12:00Z'),dst('2026-10-26T12:00Z')],
   low:tankReading(horizontal,400),quarter:tankReading(tank,400),
   invalid:[tankReading(horizontal,600),tankReading({...tank,shape:'bogus'},220)],
   trend:tankData(rows),slow:tankData(slow),noise:event(400,'return'),loss:event(400,'keep'),refill:event(120,'keep'),pending:event(400),
   broken:analyseDay(broken,yesterday),reset:analyseDay(reset,yesterday)};
 });
 assert.deepEqual(result.dst,[[23,23],[25,25]]);
 assert.deepEqual(result.boundary,[60,60,240]);
 assert.equal(result.quarter.litres,5);
 assert(Math.abs(result.low.percent-19.5501)<0.001);
 assert.deepEqual(result.invalid,[null,null]);
 assert.equal(result.observed,86400);assert.equal(result.inside,22*3600);
 assert.equal(result.score,92);assert(Math.abs(result.wh-120)<1e-6);
 assert.equal(result.nightPeak,75);assert.equal(result.nightTime,8*3600);assert.equal(result.nightWet,2*3600);
 assert(Math.abs(result.trend.rate-3.6)<1e-6);assert(Math.abs(result.trend.days-11.4/3.6)<1e-6);
 assert.equal(result.slow.refills,1);assert(Math.abs(result.slow.added-2.4)<1e-6);
 assert.equal(result.noise.spikes,1);assert.equal(result.noise.losses,0);assert.equal(result.noise.refills,0);
 assert.equal(result.loss.losses,1);assert.equal(result.loss.used,0);assert.equal(result.loss.days,null);
 assert.equal(result.refill.refills,1);assert(result.refill.added>4);
 assert(result.pending.pending);assert.equal(result.pending.used,0);
 for(const data of [result.broken,result.reset]){
  assert.equal(data.observed,0);assert.equal(data.score,null);
  assert.equal(data.powered,0);assert.equal(data.tanks[0].observed,0);
 }
}
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],de=lang==='de';
 const source='VL53L0X@ch6/0x29',chip='SHT4x@ch2/0x44';
 const reading=(source,id,value,unit)=>({source,id,age_ms:80,quality:'OK',valid:true,value,unit});
 const temp=reading(chip,'climate.temperature_c',23,'C');
 const rh=reading(chip,'climate.humidity_pct',73,'%');
 const tank=reading(source,'distance.mm',300,'mm');
 d.signals=[temp,rh,tank];d.time_synced=true;d.schedule_timezone='UTC';
 d.epoch_s=Date.UTC(2026,1,1)/1000;d.uptime_s=10;
 Object.assign(d.environment,{temperature_source:chip,humidity_source:chip,temperature_c:temp.value,humidity_pct:rh.value});
 d.devices=[{source:chip,channel:2,address:68,type:'SHT4x',valid:true,ready:true,age_ms:80,signals:[temp,rh]},
  {source,channel:6,address:41,type:'VL53L0X',valid:true,ready:true,age_ms:80,signals:[tank]}];
 d.equipment=[{id:'dev1',name:'Wasser',profile:'pump',output:'OUT5_1',voltage:5,mode:'manual',max_runtime_ms:1000,
  applied_percent:0,requested_percent:0,startup_remaining_ms:0,remaining_ms:0,reason:'REST'}];
 const meter={output:'OUT5_1',unit:'Wh',rate_milli:12000,threshold_milli:250000,saved_starts:0,saved_on_ms:0,
  state:'counting',starts:1,on_ms:0,estimated:0,threshold_reached:false};
 d.usage_meters={settings_ok:true,revision:1,items:[meter]};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:url.search?
   html.replace('<body>','<body><script id="previewData" type="application/json">{}</script>'):html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const storage='grova.daily-report.v1:'+d.cube_id;
 const config='grova.distance-monitor.v1:'+d.cube_id+':'+source+'|distance.mm';
 await page.addInitScript(({lang,config,chip,cube})=>{
  localStorage.setItem('grova.uiLanguage',lang);
  localStorage.setItem('grova.history.analysis-ranges.v1:'+cube,JSON.stringify([[chip+'|climate.temperature_c',{lower:'20',upper:'24'}]]));
  localStorage.setItem('grova.goal-watch.v1:'+cube,JSON.stringify([
   {id:'temp',source:chip,min:18,max:21},{id:'humidity',source:chip,min:60,max:72}]));
  if(!localStorage.getItem(config))localStorage.setItem(config,JSON.stringify({empty:500,full:100,minimum:null,capacityLitres:20}));
 },{lang,config,chip,cube:d.cube_id});
 const report=page.locator('#dailyReport'),text=()=>report.innerText();
 const rows=()=>page.evaluate(key=>JSON.parse(localStorage.getItem(key)),storage);
 async function go(suffix=''){
  await page.goto('http://grova.test/'+suffix);
  await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
  await page.locator('#nav-history').click();await page.locator('#dailyReportTitle').click();
  await page.locator('#dailyReportBody').waitFor();
 }
 await go();await calculations(page);
 assert.match(await text(),de?/Noch keine Messzeit/:/No observed time/);
 assert.equal((await rows()).length,1);assert.equal((await rows())[0].temp[4],'history');
 assert.deepEqual((await rows())[0].rh,[chip,73,60,72,'goal']);
 assert.deepEqual(await page.evaluate(source=>{
  const goal={source,id:'humidity',min:60,max:72};
  return [{source:'other'},{min:-10},{max:110},{max:60.01},{id:'tank'}].map(changes=>
   reportClimate('humidity_pct','humidity_source',[{...goal,...changes}])[4]);
 },chip),Array(5).fill('core'));
 assert.equal(await page.evaluate(()=>{
  const sensor=state.devices[0];sensor.binding_required=true;
  try{return reportClimate('temperature_c','temperature_source',readGoalWatch());}
  finally{delete sensor.binding_required;}
 }),null);
 async function advance(invalid=false){
  d.epoch_s+=300;d.uptime_s+=300;meter.on_ms+=150000;meter.estimated=invalid?999:meter.on_ms*12/3600000;
  tank.value+=2;await refresh(page);
 }
 for(let n=0;n<6;n++)await advance();
 assert.equal((await rows()).length,7);
 const live=await text();
 assert.match(live,/0 %/);assert.match(live,/30 min/);assert.match(live,/0[,.]6 L/);assert.match(live,/3 Wh/);
 assert.match(live,de?/Kondenswasser/:/condensation/);
 await go();assert.equal((await rows()).length,7);
 assert.match(await text(),/0[,.]6 L/);
 await page.evaluate(source=>openDistanceMonitor(source),source);
 await page.locator('#distance-shape').selectOption('horizontal');
 assert.match(await page.locator('dialog.distance-monitor [role=status]').innerText(),de?/Füllvolumen/:/Volume/);
 await page.locator('dialog.distance-monitor button.primary').click();
 assert.equal(await page.evaluate(key=>JSON.parse(localStorage.getItem(key)).shape,config),'horizontal');
 assert.match(await page.evaluate(source=>{
  const config=currentDistanceSettings(source);
  const text=JSON.stringify({format:'grova-distance-monitors',version:1,cube_id:state.cube_id,monitors:{[source]:config}});
  return distanceSummary(parseSensorSettings(text).rows[0][1]);
 },source),de?/Liegender Zylinder/:/Horizontal cylinder/);
 rh.age_ms=12000;await advance(true);
 assert.deepEqual((await rows()).at(-1).power,[]);
 assert.equal((await rows()).at(-1).rh,null);
 assert.match(await text(),de?/Datenlücke/:/Data gap/);
 d.time_synced=false;await advance();
 assert.match(await text(),de?/Uhrzeit/:/clock/);assert.equal((await rows()).length,8);
 d.time_synced=true;await advance();
 const saved=await rows();
 await go('?demo');
 assert.match(await text(),de?/Simulierte Messwerte/:/Simulated readings/);
 assert.match(await text(),de?/Nachfüllungen/:/Refills/);assert.match(await text(),de?/Unplausible/:/Implausible/);
 assert.match(await text(),de?/L\/Tag/:/L\/day/);
 await report.locator('[data-day="1"]').click();
 assert.match(await text(),/144 Wh/);
 assert.equal(await report.locator('.report-hour-bars [role=img]').count(),24);
 assert(await report.locator('.report-hour-bars').evaluate(node=>node.clientHeight<70));
 assert(await report.evaluate(node=>node.scrollWidth<=node.clientWidth));
 if(args['--screenshots'])await report.screenshot({path:args['--screenshots']+'/report-'+lang+'.png'});
 assert.deepEqual(await rows(),saved);
 d.epoch_s-=300;await go();
 assert.match(await text(),de?/Zukunft/:/future/);
 d.epoch_s+=300;await refresh(page);
 assert.equal(await page.evaluate(()=>{
  const zone=state.schedule_timezone;
  state.schedule_timezone='Invalid/Zone';state.schedule_timezones.push(state.schedule_timezone);
  try{return reportContext();}
  finally{state.schedule_timezone=zone;state.schedule_timezones.pop();}
 }),'clock');
 await report.locator('details summary').click();
 page.once('dialog',dialog=>dialog.accept());
 await report.locator('details button').click();
 assert.equal(await rows(),null);
 await page.evaluate(key=>localStorage.setItem(key,'[{}]'),storage);
 await go();
 assert.match(await text(),de?/Speicher nicht verfügbar/:/Storage unavailable/);
 assert.deepEqual(await rows(),[{}]);
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Daily climate and tank report passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
