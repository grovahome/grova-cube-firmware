// Advisory history must be exact for source, quantity, Core and boot.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip={source:'SHT4x@ch1/0x44',type:'SHT4x',address:68,channel:1,ready:true,valid:true,
 signals:[{id:'climate.temperature_c',valid:true,quality:'OK',unit:'C',value:22,age_ms:45}]};
const input={id:'garden',source:'mqtt/garden',signal:'climate.humidity_pct',quality:'OK',unit:'%',value:0,age_upper_bound_ms:1234};
async function exercise(browser,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],queries=[];
 d.devices=[chip];d.time_synced=true;
 d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[input]};
 const capture={cube_id:d.cube_id,boot_session_id:d.boot_session_id};
 const spikes={minimum_delta:4,checked:26,count:0,latest:null};
 const flat={capture,source:chip.source,signal:chip.signals[0].id,unit:'C',window_min:15,
  current:true,complete_window:true,samples_expected:30,samples_valid:30,latest_uptime_ms:900000,
  minimum:22,maximum:22,standard_deviation:0,spikes};
 let report=flat,hold;
 const page=await browser.newPage({viewport:{width:320,height:560}});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',async route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  if(url.pathname==='/api/v1/history/summary'){
   const reply=report;
   queries.push(Object.fromEntries(url.searchParams));
   if(hold)await hold;
   return reply?route.fulfill({json:reply}):route.fulfill({status:404,json:{error:'HISTORY_SERIES_NOT_FOUND'}});
  }
  return route.fulfill({status:404,json:{}});
 });
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
 // Wait for onclose to release the old sensor before opening the next one.
 const dialog=page.locator('dialog.sensor-health'),result=dialog.getByRole('status');
 const button=dialog.getByRole('button').first();
 const open=({source,signal}=flat)=>page.evaluate(([s,id])=>openSensorHealth(s,id),[source,signal]);
 const ready=async()=>{
  await dialog.locator('[role=status]:not([aria-busy])').waitFor();
  return result.innerText();
 };
 const reload=async changes=>{report={...flat,...changes};await button.click();return ready();};
 const stable=lang==='de'?/stabilen Bedingungen/:/stable conditions/;
 const gaps=lang==='de'?/Messreihe hat Lücken/:/gaps in the readings/;
 const missing=lang==='de'?/Kein aktueller Verlauf/:/No recent history/;
 await open();
 const initial=await ready();
 assert.match(initial,stable);assert.match(initial,/30 (von|of) 30/);assert.match(initial,/22 °C/);
 assert.equal(queries.length,1);
 assert.deepEqual(queries[0],{source:flat.source,signal:flat.signal,minutes:'15',identity:'1',spike_delta:'4'});
 assert.ok(await dialog.evaluate(node=>node.contains(document.activeElement)&&node.scrollWidth<=node.clientWidth));
 assert.ok(await dialog.getAttribute('aria-labelledby'));
 await page.keyboard.press('Escape');
 await dialog.waitFor({state:'detached'});
 await page.locator('#nav-sensors').click();
 await page.locator('#sensorList article[data-sensor-source="'+chip.source+'"] .sensor-settings-toggle').click();
 await page.locator('#sensorCard [data-setup-source="'+chip.source+'"]').click();
 await page.locator('#assistantHealth').click();
 await ready();
 const latest={value:31,baseline:22,uptime_ms:810000};
 const jump=await reload({maximum:31,standard_deviation:1.6,spikes:{...spikes,count:1,latest}});
 assert.match(jump,/31 °C/);assert.match(jump,/22 °C/);assert.doesNotMatch(jump,stable);
 assert.match(await reload({maximum:23,standard_deviation:0.1}),lang==='de'?/Keine auffälligen/:/No unusual/);
 // Incomplete or non-contiguous history never supports a flat-reading hint.
 for(const change of [{samples_valid:29,spikes:{...spikes,checked:25}},{spikes:{...spikes,checked:22}}]){
  const text=await reload(change);
  assert.match(text,gaps);assert.doesNotMatch(text,stable);
 }
 const few=await reload({samples_valid:4,complete_window:false,minimum:null,maximum:null,
  standard_deviation:null,spikes:{...spikes,checked:0}});
 assert.match(few,/4 (von|of) 30/);assert.match(few,/fünf|five/);assert.doesNotMatch(few,gaps);
 for(const change of [{capture:null},{capture:{...capture,cube_id:'wrong'}},{capture:{...capture,boot_session_id:'wrong'}},
  {source:'SHT4x@ch2/0x44'},{signal:'climate.humidity_pct'},{unit:'mm'},{current:false,spikes:{...spikes,checked:0}},
  {samples_expected:29},{spikes:{...spikes,minimum_delta:1}},{spikes:{...spikes,checked:27}},
  {spikes:{...spikes,count:1,latest:{...latest,uptime_ms:890000}}}]){
  assert.match(await reload(change),missing,JSON.stringify(change));
 }
 report=null;await button.click();assert.match(await ready(),missing);
 // A late response cannot revive an expired dialog or displace another sensor.
 let release;
 hold=new Promise(done=>{release=done;});
 report=flat;
 const started=page.waitForRequest(req=>req.url().includes('/history/summary?'));
 await button.click();await started;
 d.devices=[];await refresh(page);await dialog.waitFor({state:'detached'});
 await open();assert.equal(await dialog.count(),0);
 report={...flat,source:input.source,signal:input.signal,unit:input.unit,minimum:0,maximum:0,spikes:{...spikes,minimum_delta:10}};
 await open(input);hold=null;release();
 const mqtt=await ready();
 assert.match(mqtt,/0 %/);assert.doesNotMatch(mqtt,/°C/);
 assert.deepEqual(queries.at(-1),{source:input.source,signal:input.signal,minutes:'15',identity:'1',spike_delta:'10'});
 d.mqtt.connected=false;await refresh(page);await dialog.waitFor({state:'detached'});
 d.devices=[chip];await refresh(page);report=flat;await open();await ready();
 d.boot_session_id='0001020304050608';await refresh(page);await dialog.waitFor({state:'detached'});
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const lang of ['de','en']){
   await exercise(browser,lang);
   console.log('Sensor health dialog passed',lang);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
