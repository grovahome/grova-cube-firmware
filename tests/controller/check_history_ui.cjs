// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
async function checkSharedAnalysis(context,page){
 const tab=await context.newPage();
 await tab.goto('http://grova.test/');
 await tab.waitForFunction(()=>historyData&&!historyBusy);
 await tab.click('#nav-history');
 await tab.locator('#historyTools > summary').click();
 await tab.locator('#trendAnalysis > summary').click();
 const light='VEML7700@ch2/0x10|light.lux',temp='SHT4x@ch0/0x44|climate.temperature_c';
 await tab.locator('#trendSeries').selectOption(light);
 const saveLight=async value=>{
  await tab.locator('#photonLux').fill('1000');
  await tab.locator('#photonPpfd').fill(value);
  await tab.locator('#photonCalibrationForm button[type=submit]').click();
 };
 const saveRange=async(lower,upper)=>{
  await tab.locator('#trendTargetLower').fill(lower);
  await tab.locator('#trendTargetUpper').fill(upper);
  await tab.locator('#trendTargetForm button[type=submit]').click();
 };
 const answer=async(tab,selector,accept)=>{
  let question;
  tab.once('dialog',dialog=>{
   question=dialog.message();
   return accept?dialog.accept():dialog.dismiss();
  });
  await tab.locator(selector).click();
  assert.match(question,/anderer Tab/);
 };
 // Recompute from the saved pair while keeping a local draft for review.
 await page.locator('#photonPpfd').fill('40');
 await saveLight('50');
 await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('PPFD 12 '));
 assert.match(await page.locator('#photonCalibrationResult').innerText(),/anderer Tab/);
 assert.equal(await page.locator('#photonPpfd').inputValue(),'40');
 await answer(page,'#removePhotonCalibration',false);
 assert.deepEqual(await tab.evaluate(()=>JSON.parse(localStorage.getItem(activePhotonKey))),[1000,50]);
 await answer(page,'#photonCalibrationForm button[type=submit]',true);
 await tab.waitForFunction(()=>el('photonPpfd').value==='40');
 await tab.evaluate(()=>localStorage.setItem(activePhotonKey,'[1000,45]'));
 await page.waitForFunction(()=>el('photonPpfd').value==='45');
 await answer(tab,'#removePhotonCalibration',true);
 await page.waitForFunction(()=>el('removePhotonCalibration').disabled&&!el('photonPpfd').value);
 assert.doesNotMatch(await page.locator('#trendWindowSummary').innerText(),/PPFD|Photonenmenge/);
 // A session storage event can arrive even when accessing localStorage itself throws.
 await page.evaluate(()=>{
  const descriptor=Object.getOwnPropertyDescriptor(window,'localStorage');
  try{
   Object.defineProperty(window,'localStorage',{configurable:true,get(){throw new DOMException('Blocked','SecurityError');}});
   window.dispatchEvent(new StorageEvent('storage',{storageArea:sessionStorage}));
  }finally{Object.defineProperty(window,'localStorage',descriptor);}
 });
 // An unavailable store keeps both edits local. Other saves must not persist them.
 await page.evaluate(()=>{
  const write=Storage.prototype.setItem;
  try{
   Storage.prototype.setItem=()=>{throw Error('quota');};
   el('photonLux').value=1000;el('photonPpfd').value=30;savePhotonCalibration(false);
   el('trendTargetLower').value=10;el('trendTargetUpper').value=20;applyHistoryTarget();
  }finally{Storage.prototype.setItem=write;}
 });
 await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('PPFD 7,2 '));
 for(const id of ['photonCalibrationResult','trendTargetError'])
  assert.match(await page.locator('#'+id).innerText(),/diese Sitzung/);
 await saveLight('25');
 await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('0,000135 mol/m²'));
 assert.equal(await page.locator('#photonPpfd').inputValue(),'25');
 await tab.locator('#trendSeries').selectOption(temp);
 await saveRange('22','26');
 await page.waitForFunction(key=>historyTargets.has(key),temp);
 assert.equal(await page.locator('#trendTargetLower').inputValue(),'10');
 const ranges=()=>page.evaluate(()=>Object.fromEntries(JSON.parse(localStorage.getItem(historyTargetsStorageKey(state.cube_id)))));
 assert.deepEqual(await ranges(),{[temp]:{lower:'22',upper:'26'}});
 // Simulate a write whose storage event is still queued, first for another
 // series and then for this one. Neither may be overwritten by a stale tab.
 await tab.evaluate(key=>{
  const id=historyTargetsStorageKey(state.cube_id);
  const entries=JSON.parse(localStorage.getItem(id));
  entries.push([key,{lower:'120',upper:'250'}]);
  localStorage.setItem(id,JSON.stringify(entries));
 },light);
 await saveRange('23','27');
 await page.waitForFunction(()=>el('trendTargetLower').value==='120'&&historyAnalysis.data?.target?.upper===250);
 assert.deepEqual(await ranges(),{[light]:{lower:'120',upper:'250'},[temp]:{lower:'23',upper:'27'}});
 await page.locator('#trendTargetUpper').fill('300');
 await tab.locator('#trendSeries').selectOption(light);
 await saveRange('130','260');
 await page.waitForFunction(()=>historyAnalysis.data?.target?.lower===130);
 assert.equal(await page.locator('#trendTargetUpper').inputValue(),'300');
 await answer(page,'#trendTargetForm button[type=submit]',false);
 assert.deepEqual((await ranges())[light],{lower:'130',upper:'260'});
 await answer(page,'#clearTrendTarget',true);
 await tab.waitForFunction(()=>el('clearTrendTarget').disabled);
 await tab.locator('#trendSeries').selectOption(temp);
 await tab.evaluate(()=>localStorage.setItem(historyTargetsStorageKey(state.cube_id),'[]'));
 await answer(tab,'#clearTrendTarget',false);
 assert.deepEqual(await ranges(),{});
 await tab.close();
 await page.bringToFront();
}
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[],summaryRequests=[],scoreRequests=[];
 let scoreCoverage=true,periodReads=0,nextWeeklyReply=null,alterScore=null,recipeRequests=0;
 const pidRequests=[];
 let pidForeign=false,holdPid,alterRecipe=null,alterPid=null;
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 const namedSource='virtual/000000000000/1';
 let calendarReady=true,calendarSamples=1700,previousSamples=1500;
 let calendarWeekReady=true,calendarWeekSamples=11000,monthlyAvailable=true;
 let calendarMonthReady=true,calendarMonthSamples=60000;
 d.virtual_sensors={settings_ok:true,capacity:8,revision:1,items:[{
  id:1,source:namedSource,name:'Nordfenster',temperature_source:'SHT4x@ch0/0x44',
  humidity_source:'SHT4x@ch1/0x44',air_vpd_kpa:1.3,dew_point_c:9.2,absolute_humidity_g_m3:9.1
 }]};
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 let summaryTick=60000,summaryOverride={},offline=false;
 let historyRequests=0,historyError=false,windowReady=false,windowCurrent=true;let history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples:[{uptime_ms:0,epoch_s:null},{uptime_ms:30000,epoch_s:null},{uptime_ms:60000,epoch_s:d.epoch_s}],series:[{source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',kind:'sensor',unit:'C',values:[24,null,26]},{source:'SHT4x@ch1/0x44',signal:'climate.temperature_c',kind:'sensor',unit:'C',values:[30,31,32]},{source:'SHT4x@ch0/0x44',signal:'climate.air_vpd_kpa',kind:'sensor',unit:'kPa',values:[1.15,null,1.25]},{source:'FAN1',signal:'actuation.percent',kind:'output',unit:'%',values:[0,40,70]}]};
 history.series.push({source:namedSource,signal:'climate.air_vpd_kpa',kind:'sensor',unit:'kPa',values:[1.25,null,1.3]},
  {source:namedSource,signal:'climate.dew_point_c',kind:'sensor',unit:'C',values:[9,null,9.2]},
  {source:namedSource,signal:'climate.wet_bulb_estimated_c',kind:'sensor',unit:'C',values:[13.7,null,14.5]});
 history.series.push({source:'VEML7700@ch2/0x10',signal:'light.lux',kind:'sensor',unit:'lx',values:[120,240,null]});
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const context=await browser.newContext({viewport:{width:1100,height:950}});
  context.on('page',tab=>tab.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);}));
  const page=await context.newPage();
  await context.addInitScript(()=>{
   const schedule=window.setInterval.bind(window);
   // Drive the actual history poll at known points. A wall-clock tick can
   // clear an analysis result mid-assertion or replace the rollover fixture.
   window.setInterval=(callback,delay,...args)=>{
    if(delay!==30000)return schedule(callback,delay,...args);
    window.testPollHistory=()=>callback(...args);
   };
  });
  await context.route('http://grova.test/**',async route=>{
   const req=route.request(),url=new URL(req.url());
   if(['/api/v1/history/daily','/api/v1/history/weekly','/api/v1/history/monthly'].includes(url.pathname)){
    const weekly=url.pathname.endsWith('/weekly');
    // Keep one route for both calendar reads. Replacing a one-shot page
    // route while WebKit re-requests the same URL can handle it twice.
    if(weekly&&url.search&&nextWeeklyReply){
     const reply=nextWeeklyReply;
     nextWeeklyReply=null;
     return reply(route);
    }
    ++periodReads;
    const monthly=url.pathname.endsWith('/monthly');
    const light={source:'VEML7700@ch2/0x10',signal:'light.lux',unit:'lx',kind:'sensor'};
    const sensor={source:url.searchParams.get('source')||'SHT4x@ch0/0x44',signal:'climate.temperature_c',unit:'C',kind:'sensor'};
    if(!url.search)return route.fulfill({json:{available:!monthly||monthlyAvailable,
     series:[sensor,{...sensor,source:'SHT4x@ch1/0x44'},...(weekly?[light]:[])]}});
    if(weekly&&url.searchParams.get('signal')===light.signal){
     return route.fulfill({json:{...light,buckets:[],calendar_yesterday:{
      start_epoch_s:d.epoch_s-86400,end_epoch_s:d.epoch_s,samples_valid:2160,samples_expected:2880,
      mean:120,minimum:120,maximum:120,light_sampled_s:64800,light_sampled_lux_hours:2160,
      previous_day:{start_epoch_s:d.epoch_s-172800,samples_valid:1000,samples_expected:2880,
       mean:null,light_sampled_s:30000,light_sampled_lux_hours:null}}}});
    }
    const mean=sensor.source==='SHT4x@ch0/0x44'?22:30;
    const summary=monthly
      ?{window_hours:168,complete_window:true,valid:108,captures:120,samples_required:10080}
      :weekly
      ?{window_hours:24,complete_window:true,valid:54,captures:60,minimum:21,maximum:23,mean:22}
      :{window_hours:6,complete_window:false,buckets_available:1,buckets_expected:72};
    return route.fulfill({json:{...sensor,summary,...(weekly?{temperature_reference:{reference_c:calendarReady?21.5:null,reason:calendarReady?'available':'clock_unavailable',
     qualified_days:calendarReady?3:0,days_expected:6},calendar_yesterday:calendarReady?
      {start_epoch_s:d.epoch_s-86400,samples_valid:calendarSamples,samples_expected:2880,
       minimum:calendarSamples>=1440?20:null,maximum:calendarSamples>=1440?26:null,
       mean:calendarSamples>=1440?23:null,mean_delta:calendarSamples>=1440&&previousSamples>=1500?2:null,
       previous_day:{start_epoch_s:d.epoch_s-176400,samples_valid:previousSamples,samples_expected:3000,
        minimum:previousSamples>=1500?19:null,maximum:previousSamples>=1500?23:null,
        mean:previousSamples>=1500?21:null}}:null}:{}),
     ...(monthly?{calendar_last_week:calendarWeekReady?
      {start_epoch_s:1792965600,end_epoch_s:1793574000,samples_valid:calendarWeekSamples,
       samples_expected:20280,minimum:calendarWeekSamples>=10140?19:null,
       maximum:calendarWeekSamples>=10140?27:null,mean:calendarWeekSamples>=10140?24:null}:null,
      calendar_last_month:calendarMonthReady?
      {start_epoch_s:1790805600,end_epoch_s:1793487600,samples_valid:calendarMonthSamples,samples_expected:89400,
       buckets_retained:700,buckets_expected:745,buckets_used:670,minimum:calendarMonthSamples>=44700?18:null,
       maximum:calendarMonthSamples>=44700?29:null,mean:calendarMonthSamples>=44700?23:null}:null}:{}),buckets:[
     {uptime_ms:0,epoch_s:weekly?d.epoch_s:null,time_consistent:!weekly,captures:monthly?120:weekly?60:10,valid:monthly?108:weekly?54:9,minimum:mean-1,maximum:mean+1,mean},
     ...(weekly&&mean===30?[{uptime_ms:3600000,epoch_s:null,captures:2,valid:1,minimum:37,maximum:37,mean:37}]:
      [{uptime_ms:monthly?3600000:weekly?1800000:300000,epoch_s:null,captures:2,valid:0,minimum:null,maximum:null,mean:null}])
    ]}});
   }
   if(url.pathname==='/api/v1/history/summary'){
    const params=url.searchParams,minutes=Number(params.get('minutes'));
    const checkSpikes=windowCurrent&&windowReady&&minutes>=5;
    summaryRequests.push(params);
    return route.fulfill({json:{source:params.get('source'),signal:params.get('signal'),
     window_min:minutes,unit:history.series.find(s=>s.source===params.get('source')&&s.signal===params.get('signal'))?.unit,
     complete_window:windowReady,
     samples_valid:windowReady?2*minutes:2,samples_expected:2*minutes,
     minimum:windowReady?24:null,maximum:windowReady?(params.has('spike_delta')?31:26):null,mean:windowReady?25:null,
     change:windowReady?2:null,rate_per_minute:windowReady?.5:null,change_span_s:windowReady?240:null,
     trend_per_minute:windowReady&&windowCurrent&&minutes>1?-.25:null,current:windowCurrent,
     median:windowReady?24.5:null,standard_deviation:windowReady?.7:null,
     latest_uptime_ms:summaryTick,
     ...(params.has('filter_samples')?{trailing_filter:{samples:Number(params.get('filter_samples')),
       raw:26,median:params.get('filter_samples')==='3'?25:null}}:{}),
     ...(minutes===5&&params.get('signal')==='climate.temperature_c'?{
      temperature_estimate:{ahead_s:300,value:windowReady&&windowCurrent?27:null}}:{}),
     ...(params.has('spike_delta')?{spikes:{minimum_delta:Number(params.get('spike_delta')),checked:checkSpikes?6:0,count:checkSpikes?1:0,
      latest:checkSpikes?{uptime_ms:0,value:31,baseline:24}:null}}:{}),
     ...(params.get('signal')==='light.lux'?{light_exposure:{
      latest_lux:240,
      lux_hours:params.get('minutes')==='1'?1.5:null,observed_s:30,
      unknown_s:Number(params.get('minutes'))*60-30,
      ...(params.has('light_threshold_lux')?{threshold_lux:Number(params.get('light_threshold_lux')),
       at_or_above_s:15,below_s:15,transitions:minutes===5?
        {checked:3,count:1,latest:{uptime_ms:30000,direction:'rising',before_lux:120,after_lux:240}}:
        {checked:0,count:0}}:{})}}:{}),
     ...(params.has('lower')?{target:{lower:Number(params.get('lower')),upper:Number(params.get('upper')),
      inside_s:minutes*24,outside_s:minutes*12,unknown_s:minutes*24}}:{}),...summaryOverride}});
   }
   if(url.pathname==='/api/v1/history/recipe'){
    ++recipeRequests;
    assert.equal(req.method(),'POST');
    const payload=req.postDataJSON();
    if(payload.result==='zero')return route.fulfill({status:400,json:{error:'DIVISION_BY_ZERO',uptime_ms:0}});
    if(payload.schema===2){
     assert.equal(payload.definitions.filtered.median_samples,3);
     return route.fulfill({json:{schema:1,signal:payload.result,unit:'C',
      capture:{cube_id:d.cube_id,boot_session_id:d.boot_session_id},uptimes_ms:[10,30010,60010],values:[null,null,21]}});
    }
    const report={schema:1,signal:payload.result,unit:'C',
     capture:{cube_id:d.cube_id,boot_session_id:d.boot_session_id},uptimes_ms:[10,30010,60010],values:[0,21,null]};
    alterRecipe?.(report);
    return route.fulfill({json:report});
   }
   if(url.pathname==='/api/v1/history/pid'){
    assert.equal(req.method(),'POST');
    const q=req.postDataJSON();pidRequests.push(q);
    if(holdPid)await holdPid;
    const report={simulation:true,cube_id:d.cube_id,boot_session_id:pidForeign?'old':d.boot_session_id,
     signal:q.signal,source:q.source,percent:[30,35,null,30],uptimes_ms:[10,30010,60010,90010],gaps:1,tracked:2,limited:0};
    alterPid?.(report);
    return route.fulfill({json:report});
   }
   if(url.pathname==='/api/v1/history/climate-score'){
    assert.equal(req.method(),'POST');
    const payload=req.postDataJSON();scoreRequests.push(payload);
    const report={window_min:payload.window_min,current:true,latest_uptime_ms:60000,
     score_percent:scoreCoverage?87.5:null,minimum_coverage_percent:75,
     components:payload.components.map((component,index)=>({...component,unit:index?'kPa':'C',
      weight_percent:index===0?75:25,coverage_percent:scoreCoverage||index===0?75:30,
      observed_s:scoreCoverage||index===0?675:270,inside_s:index===0?675:scoreCoverage?337.5:90,
      in_range_percent:index===0?100:scoreCoverage?50:null,points:index===0?75:scoreCoverage?12.5:null,
      reason:scoreCoverage||index===0?'OK':'INSUFFICIENT_COVERAGE'
     }))};
    alterScore?.(report);
    return route.fulfill({json:report});
   }
   if(url.pathname==='/api/v1/history'&&url.searchParams.get('identity')==='1'){
    historyRequests++;
    const source=url.searchParams.get('source'),signal=url.searchParams.get('signal');
    if(source)assert.equal(url.searchParams.get('sample_ages'),'1');
    const series=source?history.series.filter(s=>s.source===source&&s.signal===signal).map(s=>({...s,
     sample_age_ms:s.values.map(v=>v===null?null:123)})):history.series;
    return route.fulfill({json:{...history,series,capture:{cube_id:d.cube_id,boot_session_id:d.boot_session_id}}});
   }
   if(req.url().endsWith('/api/v1/history')){historyRequests++;return route.fulfill({status:historyError?503:200,json:historyError?{error:'unavailable'}:history});}
   if(req.url().endsWith('/api/v1/status?compression=deflate'))return offline?route.abort():route.fulfill({json:d});
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);
    if(p.cmd==='set_history_retention'){
     const limit=p.limit;
     d.history_retention={limit,settings_ok:true,daily:limit!=='live',weekly:['weekly','monthly'].includes(limit),
                          monthly:limit==='monthly'};
    }
    if(p.cmd==='set_rest_mode')d.rest_mode.enabled=p.enabled;
    if(p.cmd==='configure_equipment'){
     assert.equal(p.expected_revision,d.equipment_revision);
     d.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,startup_remaining_ms:0,remaining_ms:0,requested_percent:0,applied_percent:0,reason:e.plan.enabled?'SCHEDULE':'REST'}));
     d.fan_ports=p.fan_ports;d.equipment_revision++;if(p.start_plans)d.rest_mode.enabled=false;
     for(const o of d.outputs)o.assigned=d.equipment.some(e=>e.output===o.id||e.power_output===o.id);
    }
    return route.fulfill({json:{ok:true,message:'Saved'}});
   }
   return route.fulfill({contentType:'text/html',body:html});
  });
  // The ESP32 may deliver the open <details> before the trailing script arrives.
  await page.setContent(html.slice(0,html.indexOf('<script>')));
  await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
  assert.deepEqual(errors,[],'Opening the history panel during parsing must not call unloaded code');
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  const refreshStatus=async()=>{
   await refreshFixture();
   assert.deepEqual(await page.evaluate(()=>[connected,state.cube_id,state.equipment_revision]),
    [true,d.cube_id,d.equipment_revision]);
  };
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  await page.waitForFunction(()=>!!historyData&&!historyBusy);assert.equal(historyRequests,1);assert.equal(await page.locator('#trendHistory').count(),1);
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('fehlen noch Messpunkte'));
  assert.match(await page.locator('#trendWindowSummary').innerText(),/Trend nicht verfügbar/);
  // Only an explicit busy read may retry, once, after the Core's delay.
  const busyHistory={status:503,headers:{'Retry-After':'1'},json:{error:'HISTORY_BUSY'}};
  const livePattern='**/api/v1/history',busyAt=[];
  await page.route(livePattern,route=>{
   busyAt.push(performance.now());
   if(busyAt.length===5)return route.fulfill({...busyHistory,json:{error:'unavailable'}});
   if(busyAt.length===6)return route.fulfill({...busyHistory,headers:{}});
   return busyAt.length===2?route.fallback():route.fulfill(busyHistory);
  });
  await page.evaluate(()=>refreshHistory());
  assert.equal(busyAt.length,2);
  assert(busyAt[1]-busyAt[0]>=990);
  assert(await page.evaluate(()=>historyFetchedAt!==null));
  await page.evaluate(()=>refreshHistory());
  assert.equal(busyAt.length,4);
  assert(await page.evaluate(()=>historyFetchedAt===null&&historyData.samples.length===3));
  await page.evaluate(()=>refreshHistory());
  assert.equal(busyAt.length,5,'A different 503 must not retry');
  await page.evaluate(()=>refreshHistory());
  assert.equal(busyAt.length,6,'A missing retry delay must not trigger a request');
  await page.unroute(livePattern);
  await page.click('#nav-history');
  const range=value=>page.locator('#trendPeriods [data-range="'+value+'"]').click();
  await page.locator('#historyTools > summary').click();
  await page.locator('#trendAnalysis > summary').click();
  await page.locator('#trendDetails > summary').click();
  const recipe=page.locator('#historyRecipe'),recipeInput=recipe.locator('textarea');
  const changeLanguage=language=>page.evaluate(lang=>setPeriodLanguage(lang,true),language);
  await recipe.locator('summary').click();
  await page.waitForFunction(()=>el('historyRecipeInput').value.length>0);
  assert.equal(JSON.parse(await recipeInput.inputValue()).schema,1);
  const postPattern='**/api/v1/history/recipe';
  let postAttempts=0;
  await page.route(postPattern,route=>{++postAttempts;return route.fulfill(busyHistory);});
  await page.evaluate(()=>calculateHistoryRecipe());
  assert.equal(postAttempts,1,'A POST must never retry');
  assert.equal(await page.evaluate(()=>recipeReport.error),'recipeFailed');
  await page.unroute(postPattern);
  await recipe.getByRole('button').click();
  await page.waitForFunction(()=>el('historyRecipeResult').textContent.includes('2 von 3'));
  assert.match(await recipe.getByRole('status').innerText(),/Letzter Messpunkt: unbekannt.*Minimum: 0/);
  const originalRecipe=await recipeInput.inputValue();
  await changeLanguage('en');
  assert.equal(await recipe.getByLabel('Expression (JSON)').inputValue(),originalRecipe);
  assert.match(await recipe.getByRole('status').innerText(),/Last reading: unknown.*Valid readings: 2 of 3/);
  assert.equal(recipeRequests,1);
  await changeLanguage('de');
  await recipeInput.fill(JSON.stringify({schema:2,definitions:{filtered:{
   source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',median_samples:3}},result:'filtered'}));
  await recipe.getByRole('button').click();
  await page.waitForFunction(()=>el('historyRecipeResult').textContent.includes('1 von 3'));
  assert.match(await recipe.getByRole('status').innerText(),/filtered.*Letzter Messpunkt: 21/);
  await recipeInput.fill('{"result":"zero"}');
  await recipe.getByRole('button').click();
  await page.waitForFunction(()=>el('historyRecipeResult').textContent.includes('Division durch null bei 0 ms'));
  await recipeInput.fill('x'.repeat(8193));
  await recipe.getByRole('button').click();
  assert.match(await recipe.getByRole('status').innerText(),/höchstens 8192 Byte/);
  await changeLanguage('en');
  assert.match(await recipe.getByRole('status').innerText(),/up to 8192 bytes/);
  await changeLanguage('de');
  assert.equal(recipeRequests,3);
  for(const [signal,unit,value,label] of [
   ['climate.humidity_difference_pp','pp',-25,'-25 Prozentpunkte'],
   ['climate.drying_potential_g_kg','g/kg',-14.594,'-14,59 g/kg'],
   ['climate.drying_potential_estimated_g_kg','g/kg',-12.891,'-12,89 g/kg']
  ]){
   await recipeInput.fill(JSON.stringify({schema:1,definitions:{delta:{source:namedSource,signal}},result:'delta'}));
   alterRecipe=r=>Object.assign(r,{unit,values:[value,null,value]});
   await page.evaluate(()=>calculateHistoryRecipe());
   const message=await recipe.getByRole('status').innerText();
   assert(message.includes('Letzter Messpunkt: '+label)&&message.includes('2 von 3'),message);
  }
  await recipeInput.fill(originalRecipe);
  for(const change of [r=>r.signal='other',r=>r.uptimes_ms[1]=10,r=>r.uptimes_ms.reverse()]){
   alterRecipe=change;await page.evaluate(()=>calculateHistoryRecipe());
   assert.equal(await recipe.getByRole('status').innerText(),'Auswertung nicht verfügbar.');
  }
  alterRecipe=r=>r.uptimes_ms=[0xfffffff0,30000,60000];
  await page.evaluate(()=>calculateHistoryRecipe());
  assert.match(await recipe.getByRole('status').innerText(),/2 von 3/);
  alterRecipe=null;
  await recipe.locator('summary').click();
  const climateScore=page.locator('#climateScore'),scoreButton=climateScore.getByRole('button',{name:'Klimabewertung berechnen'});
  await climateScore.locator('summary').click();
  const scoreFields=climateScore.locator('fieldset');
  const scoreSelection='SHT4x@ch0/0x44|climate.temperature_c';
  assert(!(await scoreFields.first().locator('select').innerText()).includes('Helligkeit'));
  await scoreFields.first().getByLabel('Messreihe').selectOption(scoreSelection);
  await scoreFields.first().getByLabel('Zielbereich von').fill('24');
  await scoreFields.first().getByLabel('Zielbereich bis').fill('24');
  await scoreFields.first().getByLabel('Gewicht').fill('3');
  await climateScore.getByRole('button',{name:'Messgröße hinzufügen'}).click();
  const secondScore=scoreFields.nth(1);
  assert(await secondScore.getByLabel('Messreihe').evaluate(node=>node===document.activeElement));
  await secondScore.getByLabel('Messreihe').selectOption(scoreSelection);
  await secondScore.getByLabel('Zielbereich von').fill('1');
  await secondScore.getByLabel('Zielbereich bis').fill('1.4');
  await scoreButton.click();
  assert.match(await climateScore.getByRole('status').innerText(),/eigene Messreihe/);
  assert.equal(scoreRequests.length,0);
  await secondScore.getByLabel('Messreihe').selectOption('SHT4x@ch0/0x44|climate.air_vpd_kpa');
  await scoreButton.click();
  await page.waitForFunction(()=>el('climateScoreResult').textContent.includes('87,5 %'));
  assert.deepEqual(scoreRequests[0],{window_min:15,components:[
   {source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',lower:24,upper:24,weight:3},
   {source:'SHT4x@ch0/0x44',signal:'climate.air_vpd_kpa',lower:1,upper:1.4,weight:1}
  ]});
  assert.match(await climateScore.locator('ul').innerText(),/Gewicht 25 % · Abdeckung 75 % · 50 % im Zielbereich · 12,5 Punkte/);
  await changeLanguage('en');
  assert.equal(await climateScore.getByLabel('Evaluation period').inputValue(),'15');
  assert.equal(await secondScore.getByRole('combobox',{name:'Series',exact:true}).inputValue(),'SHT4x@ch0/0x44|climate.air_vpd_kpa');
  assert.equal(await secondScore.getByLabel('Target range to').inputValue(),'1.4');
  assert.match(await page.locator('#climateScoreResult').innerText(),/Climate score 87\.5 %/);
  assert.match(await climateScore.locator('ul').innerText(),/Weight 25 % · Coverage 75 % · 50 % in range · 12\.5 points/);
  await changeLanguage('de');
  assert.equal(scoreRequests.length,1);
  for(const change of [r=>r.components.reverse(),r=>r.components[1].source='other',r=>r.components[0].unit='%',
   r=>r.components[0].upper=25,r=>r.components[1].weight=7,r=>r.components[1].weight_percent=26,
   r=>r.components[0].inside_s=676,r=>r.components[1].coverage_percent=90,r=>r.components[1].reason='STALE',
   r=>r.components[1].points=20,r=>r.current=false,r=>r.minimum_coverage_percent=1,r=>r.window_min=5,r=>r.score_percent=100]){
   alterScore=change;
   await page.evaluate(()=>calculateClimateScore());
   assert.equal(await page.locator('#climateScoreResult').innerText(),'Klimabewertung konnte nicht geladen werden.');
   assert(await climateScore.locator('ul').isHidden());
  }
  alterScore=null;await page.evaluate(()=>calculateClimateScore());
  scoreCoverage=false;
  await scoreButton.click();
  await page.waitForFunction(()=>el('climateScoreResult').textContent.includes('nicht verfügbar'));
  assert.match(await climateScore.locator('ul').innerText(),/Abdeckung 30 % · zu wenige gültige Messwerte/);
  await changeLanguage('en');
  assert.match(await climateScore.locator('ul').innerText(),/Coverage 30 % · too few valid readings/);
  await changeLanguage('de');
  await secondScore.getByRole('button',{name:'Messgröße entfernen'}).click();
  assert(await climateScore.locator('ul').isHidden());
  await page.setViewportSize({width:390,height:850});
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
  await page.setViewportSize({width:1100,height:950});
  assert.equal(packets.length,0);
  await climateScore.locator('summary').click();
  await page.locator('#trendAnalysis summary').click();
  assert(await page.getByLabel('Auswertungszeitraum').isHidden());
  await page.locator('#trendAnalysis summary').click();
  assert(await page.getByLabel('Auswertungszeitraum').isVisible());
  windowReady=true;
  await page.getByLabel('Auswertungszeitraum').selectOption('5');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Mittel 25 °C'));
  const rejectSummary=async changes=>{
   summaryOverride=changes;
   await page.evaluate(()=>refreshHistorySummary());
   assert.equal(await page.locator('#trendWindowSummary').textContent(),'Auswertung nicht verfügbar.');
   for(const id of ['trendTargetSummary','lightThresholdResult'])assert.equal(await page.locator('#'+id).textContent(),'');
   assert(await page.locator('#spikeReview').isHidden());
   summaryOverride={};
  };
  for(const change of [{unit:'%'},{current:1},{samples_valid:11},{samples_expected:11},
                       {latest_uptime_ms:-1},{temperature_estimate:{ahead_s:60,value:25}},
                       {spikes:{minimum_delta:2,checked:6,count:0,latest:null}},
                       {temperature_estimate:{ahead_s:300,value:'25'}}])await rejectSummary(change);
  await page.evaluate(()=>refreshHistorySummary());
  const windowSummary=await page.locator('#trendWindowSummary').innerText();
  assert(windowSummary.includes('Änderung +2 °C')&&windowSummary.includes('Median 24,5 °C'));
  assert(windowSummary.includes('Standardabweichung 0,7 °C'));
  assert(windowSummary.includes('+0,5 °C/min über 4 min'));
  assert(windowSummary.includes('Linearer Trend -0,25 °C/min · Schätzung 5 min nach letztem Messpunkt: 27 °C · 10 von 10'));
  await page.locator('#trendSpikes summary').click();
  await page.locator('#trendSpikeDelta').fill('0');
  await page.getByRole('button',{name:'Einzelwerte prüfen'}).click();
  assert.match(await page.locator('#trendSpikeResult').innerText(),/größer als null/);
  await page.locator('#trendSpikeDelta').fill('2');
  await page.getByRole('button',{name:'Einzelwerte prüfen'}).click();
  await page.waitForFunction(()=>el('trendSpikeResult').textContent.includes('6 geprüft'));
  const review=page.locator('#spikeReview');
  const candidate={uptime_ms:0,value:31,baseline:24};
  const spikes={minimum_delta:2,checked:6,count:1,latest:candidate};
  for(const change of [{minimum_delta:3},{checked:7},{checked:'6'},{checked:2.5},
                        {checked:-1,count:0,latest:null},{count:7},{count:.5},{count:'1'},
                        {count:0},{latest:null}])await rejectSummary({spikes:{...spikes,...change}});
  for(const change of [{uptime_ms:-1},{uptime_ms:1},{uptime_ms:60001},{uptime_ms:(60000-240000)>>>0},
                        {value:'31'},{baseline:null},{value:26},{value:25},{value:1e308,baseline:-1e308}])
   await rejectSummary({spikes:{...spikes,latest:{...candidate,...change}}});
  await rejectSummary({current:false,temperature_estimate:{ahead_s:300,value:null},spikes});
  await rejectSummary({maximum:30,spikes});
  await rejectSummary({minimum:25,spikes});
  await rejectSummary({capture:{cube_id:d.cube_id,boot_session_id:'wrong boot'},spikes});
  await rejectSummary({capture:{cube_id:'other',boot_session_id:d.boot_session_id},spikes});
  // A measured SHT4x deviation rounded to the same text as the review threshold.
  summaryOverride={minimum:22.7,maximum:22.8,spikes:{...spikes,minimum_delta:.02,
   latest:{uptime_ms:0,value:22.74357,baseline:22.76761}}};
  await page.locator('#trendSpikeDelta').fill('0.02');
  await page.getByRole('button',{name:'Einzelwerte prüfen'}).click();
  await page.waitForFunction(()=>historyAnalysis?.data?.spikes?.minimum_delta===.02);
  assert.match(await review.innerText(),/0,02404 °C.*0,02 °C/);
  await changeLanguage('en');
  assert.match(await review.innerText(),/0\.02404 °C.*0\.02 °C/);
  await changeLanguage('de');
  await rejectSummary({spikes:{...spikes,minimum_delta:.02,latest:{uptime_ms:0,value:24.1,baseline:24.08}}});
  summaryOverride={spikes:{...spikes,count:0,latest:null}};
  await page.locator('#trendSpikeDelta').fill('2');
  await page.getByRole('button',{name:'Einzelwerte prüfen'}).click();
  await page.waitForFunction(()=>historyAnalysis?.data?.spikes?.minimum_delta===2);
  assert.match(await page.locator('#trendSpikeResult').innerText(),/^0 .*6 geprüft/);
  assert(await review.isHidden());
  summaryOverride={latest_uptime_ms:30000,capture:{cube_id:d.cube_id,boot_session_id:d.boot_session_id},
   minimum:null,maximum:null,spikes:{...spikes,latest:{...candidate,uptime_ms:(-30000)>>>0}}};
  await page.evaluate(()=>refreshHistorySummary());
  assert(await review.isVisible());
  summaryOverride={};
  await page.evaluate(()=>refreshHistorySummary());
  assert.match(await review.innerText(),/Referenzmessung prüfen.*7 °C.*2 °C/);
  const reviewState=()=>page.evaluate(()=>[historySummaryRequest,activeSpikeReview,spikeExpiresAt]);
  const beforeLanguage=await reviewState();
  await changeLanguage('en');
  assert.deepEqual(await reviewState(),beforeLanguage);
  assert.match(await review.innerText(),/reference reading.*7 °C.*2 °C/);
  assert.match(await page.locator('#trendWindowSummary').innerText(),/Median 24\.5 °C.*Linear trend -0\.25 °C\/min.*Estimate 5 min.*27 °C.*10 of 10/);
  assert.match(await page.locator('#trendSpikeResult').innerText(),/6 checked.*1 min 0 s ago/);
  assert.equal(await page.getByLabel('Minimum deviation').inputValue(),'2');
  assert.equal(await page.getByLabel('Analysis period').inputValue(),'5');
  await changeLanguage('de');
  assert.deepEqual(await reviewState(),beforeLanguage);
  summaryTick=300000;await page.getByLabel('Auswertungszeitraum').selectOption('60');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('120 von 120'));
  assert.match(await page.locator('#trendSpikeResult').innerText(),/6 geprüft/);
  assert(await review.isHidden());
  summaryTick=60000;await page.getByLabel('Auswertungszeitraum').selectOption('5');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('10 von 10'));
  assert(await review.isVisible());
  await page.getByRole('button',{name:'Hinweis als gelesen markieren'}).click();
  await changeLanguage('en');
  assert(await review.isHidden());
  await changeLanguage('de');
  await page.evaluate(()=>refreshHistorySummary());
  assert(await review.isHidden());
  assert.equal(summaryRequests.at(-1).get('spike_delta'),'2');
  assert.match(await page.locator('#trendSpikeResult').innerText(),/31 °C.*24 °C/);
  windowCurrent=false;
  await page.evaluate(()=>refreshHistorySummary());
  assert.match(await page.locator('#trendWindowSummary').innerText(),/zu alt.*Trend nicht verfügbar.*10 von 10/);
  assert.match(await page.locator('#trendWindowSummary').innerText(),/Schätzung nicht verfügbar/);
  assert.match(await page.locator('#trendSpikeResult').innerText(),/Zu wenig aktuelle Messpunkte/);
  windowCurrent=true;
  await page.getByLabel('Auswertungszeitraum').selectOption('60');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('120 von 120'));
  await page.getByLabel('Auswertungszeitraum').selectOption('1');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('2 von 2'));
  assert.match(await page.locator('#trendWindowSummary').innerText(),/Trend nicht verfügbar.*2 von 2/);
  const median=await page.evaluate(()=>{
   const points=[0xffff0000,0xffff7530,0xffffea60,0x5f90,0x149f0,0x1bf20,0x23450]
    .map(uptime_ms=>({uptime_ms}));
   return historyMedian([20,99,22,null,24,25,26],points,3);
  });
  assert.deepEqual(median,[null,null,22,null,null,null,25]);
  const filter=page.getByLabel('Messreihe glätten');
  await filter.selectOption('3');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Median der letzten 3 Punkte 25 °C'));
  await rejectSummary({trailing_filter:{samples:5,raw:26,median:25}});
  await page.evaluate(()=>refreshHistorySummary());
  assert.match(await page.locator('#trendWindowSummary').innerText(),/letzter Rohwert 26 °C/);

  assert.match(await page.locator('#trendSummary').innerText(),/Median aus 3 Messpunkten/);
  await filter.selectOption('5');
  assert.match(await page.locator('#trendSummary').innerText(),/Median aus 5 Messpunkten/);
  await filter.selectOption('0');
  await page.locator('#trendSeries').selectOption('VEML7700@ch2/0x10|light.lux');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('1,5 lx·h'));
  assert.equal(summaryRequests.at(-1).get('spike_delta'),null);
  assert.equal(await page.locator('#trendSpikeDelta').inputValue(),'');
  await page.getByLabel('Lichtschwelle (lx)').fill('180');
  await page.getByRole('button',{name:'Lichtschwelle auswerten'}).click();
  await page.waitForFunction(()=>el('lightThresholdResult').textContent.includes('Ab 180 lx 15 s'));
  assert((await page.locator('#lightThresholdResult').innerText()).includes('darunter 15 s · unbekannt 30 s'));
  assert((await page.locator('#trendWindowSummary').innerText()).includes('beobachtet 30 s · unbekannt 30 s'));
  assert(!(await page.locator('#trendWindowSummary').innerText()).includes('Photonenmenge'));
  assert(!(await page.locator('#trendWindowSummary').innerText()).includes('geschätzte PPFD'));
  await page.locator('#photonLux').fill('1000');
  await page.locator('#photonPpfd').fill('25');
  await page.getByRole('button',{name:'Referenz im Browser speichern'}).click();
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('0,000135 mol/m²'));
  await changeLanguage('en');
  assert.match(await page.locator('#trendWindowSummary').innerText(),/estimated PPFD 6 .*0\.000135 mol\/m²/);
  assert.match(await page.locator('#lightThresholdResult').innerText(),/At or above 180 lx 15 s.*below 15 s.*unknown 30 s/);
  assert.equal(await page.getByLabel('Light threshold (lx)').inputValue(),'180');
  await changeLanguage('de');
  const exposure=await page.evaluate(()=>historyAnalysis.data.light_exposure);
  for(const change of [{threshold_lux:181},{observed_s:31},{below_s:16},{below_s:-1,at_or_above_s:31}]){
   await rejectSummary({light_exposure:{...exposure,...change}});
  }
  await page.evaluate(()=>refreshHistorySummary());
  assert.match(await page.locator('#trendWindowSummary').innerText(),/240 lx · geschätzte PPFD 6 µmol\/m²\/s/);
  assert.deepEqual(await page.evaluate(()=>[0,null,-1].map(lux=>calibratedPpfd('VEML7700@ch2/0x10',lux))),[0,null,null]);
  assert.equal(await page.evaluate(()=>calibratedPpfd('VEML7700@ch1/0x10',240)),null);
  assert.equal(await page.evaluate(()=>photonIntegral('VEML7700@ch1/0x10',1.5)),null);
  await checkSharedAnalysis(context,page);
  await page.getByLabel('Auswertungszeitraum').selectOption('5');
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Zu wenig Lichtmessungen'));
  assert.match(await page.locator('#lightThresholdResult').innerText(),
   /Lichtwechsel nach oben.*vor 30 s.*120 lx → 240 lx/);
  await page.locator('#trendSeries').selectOption('SHT4x@ch0/0x44|climate.temperature_c');
  await page.waitForFunction(()=>!el('trendWindowSummary').textContent.includes('Luxstunden'));
  assert(await page.locator('#lightThresholdForm').isHidden());
  await page.getByLabel('Auswertungszeitraum').selectOption('5');
  const primary='SHT4x@ch0/0x44',temperature='climate.temperature_c';
  const pid=page.locator('#pidPreview'),runPid=pid.getByRole('button',{name:'PID simulieren'});
  await pid.locator('summary').first().click();
  await pid.locator('[name=target]').fill('25');
  await pid.locator('[name=min_percent]').fill('31');
  await runPid.click();
  assert.match(await pid.getByRole('status').innerText(),/Grenzen/);
  assert.equal(pidRequests.length,0);
  await pid.locator('[name=min_percent]').fill('0');
  await runPid.click();
  await page.waitForFunction(()=>!el('pidSamples').hidden);
  assert.deepEqual(pidRequests[0],{source:primary,signal:temperature,minutes:Number(await page.locator('#trendRange').inputValue()),
   target:25,direction:'raise',min_percent:0,max_percent:100,kp:2,ki:0.1,kd:0,initial_percent:30,filter_s:10,rate_pct_s:1});
  await pid.locator('#pidSamples summary').click();
  assert.match(await pid.locator('li').nth(2).innerText(),/Messlücke/);
  assert.equal(await pid.locator('li').count(),4);
  await changeLanguage('en');
  assert.match(await pid.getByRole('status').innerText(),/3 output values/);
  assert.match(await pid.locator('li').nth(2).innerText(),/30 s before end · Reading gap/);
  assert.equal(await pid.getByLabel('PID setpoint in the unit of the series').inputValue(),'25');
  assert.equal(pidRequests.length,1);
  await changeLanguage('de');
  assert.equal(await pid.locator('li').count(),4);
  // Opening a sensor card must drop the previous source's point and PID result
  // synchronously, even while the next history request is still waiting.
  const jumped=await page.evaluate(()=>{
   el('trendPoint').value=0;
   selectHistoryPoint();
   sensorHistoryLink('SHT4x@ch1/0x44|climate.temperature_c','Temperature').click();
   return [el('pidSource').innerText,el('pidSamples').hidden,historyPointUptime,el('trendPoint').value];
  });
  assert.match(jumped[0],/SHT4x@ch1/);
  assert.deepEqual(jumped.slice(1),[true,null,'2']);
  await page.locator('#trendSeries').selectOption(primary+'|'+temperature);
  // Live timestamps follow the board timezone even with the event log closed.
  assert(!await page.locator('#eventHistory').evaluate(node=>node.open));
  const liveReads=historyRequests;
  d.schedule_timezone='UTC';await refreshStatus();
  assert.match(await page.locator('#latestCaption').innerText(),/08:00:00/);
  assert.match(await page.locator('#liveTable tbody tr').first().innerText(),/08:00:00/);
  d.schedule_timezone='Europe/Berlin';await refreshStatus();
  assert.match(await page.locator('#latestCaption').innerText(),/09:00:00/);
  assert.equal(historyRequests,liveReads);
  for(const change of [r=>r.uptimes_ms[1]=10,r=>r.uptimes_ms[3]=3600011]){
   alterPid=change;await page.evaluate(()=>calculatePidPreview());
   assert(await pid.locator('#pidSamples').isHidden());
   assert.match(await pid.getByRole('status').innerText(),/Keine passende/);
  }
  alterPid=null;
  await pid.locator('[name=ki]').fill('0.2');
  assert(await pid.locator('#pidSamples').isHidden());
  pidForeign=true;await runPid.click();
  await page.waitForFunction(()=>el('pidResult').textContent.includes('Keine passende'));
  pidForeign=false;
  let releasePid;
  holdPid=new Promise(resolve=>{releasePid=resolve;});
  const pendingPid=page.waitForRequest(r=>r.url().endsWith('/api/v1/history/pid'));
  await runPid.click();await pendingPid;
  await pid.locator('[name=target]').fill('24');
  releasePid();
  await page.waitForFunction(()=>!el('pidSubmit').disabled);
  assert.equal(await pid.getByRole('status').innerText(),'');
  assert(await pid.locator('#pidSamples').isHidden());
  assert.equal(packets.length,0);
  await pid.locator('summary').first().click();
  const rule={source:primary,signal:temperature,direction:'lower',target:25,band:4,minimum:22,maximum:28};
  const saveStatus=async()=>{d.equipment_revision++;await refreshStatus();};
  d.fan_ports[0]={...d.fan_ports[0],enabled:true,mode:'automatic',automation:{rules:[rule]}};
  d.fan_ports[1]={...d.fan_ports[1],enabled:false,mode:'automatic',automation:{rules:[{...rule,maximum:30}]}};
  const targetSource=page.locator('#trendTargetSource'),targetBand=page.locator('#trendBand');
  const targetBounds=()=>['lower','upper'].map(key=>summaryRequests.at(-1).get(key));
  const waitTarget=()=>page.waitForFunction(()=>el('trendTargetSummary').textContent.includes('Im Zielbereich'));
  await saveStatus();
  await waitTarget();
  assert.match(await targetSource.innerText(),/Warngrenzen aus der Automatik: 22 °C bis 28 °C/);
  const target=await page.evaluate(()=>historyAnalysis.data.target);
  for(const change of [{lower:21},{upper:29},{inside_s:121},{unknown_s:null},{inside_s:-1,outside_s:181}]){
   await rejectSummary({target:{...target,...change}});
  }
  await page.evaluate(()=>refreshHistorySummary());
  await changeLanguage('en');
  assert.match(await targetSource.innerText(),/Automation warning limits 22 °C to 28 °C/);
  assert.match(await page.locator('#trendTargetSummary').innerText(),/In range 2 min.*outside 1 min.*unknown 2 min/);
  await changeLanguage('de');
  assert.match(await targetBand.innerText(),/Warngrenzen der Hauptreihe/);
  assert.deepEqual(targetBounds(),['22','28']);
  assert.equal(await page.getByLabel('Untergrenze').inputValue(),'');
  await page.locator('#trendSeries').selectOption('SHT4x@ch1/0x44|'+temperature);
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Mittel'));
  assert(await targetSource.isHidden());
  assert.deepEqual(targetBounds(),[null,null]);
  await page.locator('#trendSeries').selectOption(primary+'|'+temperature);

  d.fan_ports[1].enabled=true;
  d.fan_ports[1].automation.rules=[{...rule},{...rule,signal:'climate.humidity_pct',maximum:31},
   {...rule,minimum:21,maximum:undefined}];
  await saveStatus();
  await waitTarget();
  assert.deepEqual(targetBounds(),['22','28']);
  d.fan_ports[1].automation.rules[0].maximum=30;
  await saveStatus();
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Mittel'));
  assert.match(await targetSource.innerText(),/unterschiedliche Warngrenzen/);
  assert(await targetBand.isHidden());
  assert.deepEqual(targetBounds(),[null,null]);

  await page.getByLabel('Untergrenze').fill('26');
  await page.getByLabel('Obergrenze').fill('24');
  await page.getByRole('button',{name:'Zielbereich auswerten'}).click();
  assert((await page.locator('#trendTargetError').innerText()).includes('Obergrenze'));
  await page.getByLabel('Untergrenze').fill('23');
  await page.getByRole('button',{name:'Zielbereich auswerten'}).click();
  await page.waitForFunction(()=>el('trendTargetSummary').textContent.includes('Im Zielbereich 2 min'));
  assert((await page.locator('#trendTargetSummary').innerText()).includes('unbekannt 2 min'));
  assert.match(await targetSource.innerText(),/Eigener Analysebereich/);
  assert.deepEqual(targetBounds(),['23','24']);
  assert.match(await page.locator('#trendBand').innerText(),/Zielbereich der Hauptreihe/);
  const band=await page.evaluate(()=>{
   const ctx=el('trendCanvas').getContext('2d'),original=ctx.fillRect;
   let size;
   ctx.fillRect=function(x,y,w,h){size=[x,y,w,h];return original.call(this,x,y,w,h);};
   try{drawHistory();return size;}finally{ctx.fillRect=original;}
  });
  assert(band&&band[2]>0&&band[3]>2);

  d.fan_ports[1].enabled=false;
  await saveStatus();
  await waitTarget();
  assert.deepEqual(targetBounds(),['23','24']);
  await page.getByRole('button',{name:'Analysebereich entfernen'}).click();
  await waitTarget();
  assert.deepEqual(targetBounds(),['22','28']);
  assert.equal(await page.evaluate(()=>localStorage.getItem(historyTargetsStorageKey(state.cube_id))),'[]');
  d.equipment_settings_ok=false;
  await refreshStatus();
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Mittel'));
  assert(await targetSource.isHidden());
  assert(await targetBand.isHidden());
  assert.deepEqual(targetBounds(),[null,null]);
  d.equipment_settings_ok=true;
  await refreshStatus();
  await waitTarget();
  offline=true;await idle();
  await page.evaluate(()=>showOffline());
  assert(await targetSource.isHidden());
  assert(await targetBand.isHidden());
  offline=false;
  await refreshStatus();
  await waitTarget();
  assert.deepEqual(targetBounds(),['22','28']);
  d.fan_ports[0].mode='manual';
  await saveStatus();
  await page.waitForFunction(()=>el('trendWindowSummary').textContent.includes('Mittel'));
  assert.deepEqual(targetBounds(),[null,null]);
  d.fan_ports[0].enabled=false;
  d.equipment=[{id:'dev1',name:'Abluft',profile:'fan_0_10v',output:'0_10V_OUT_1',
   mode:'automatic',plan:{enabled:false,slots:[]},applied_percent:0,automation:{rules:[rule]}}];
  await saveStatus();
  await waitTarget();
  assert.deepEqual(targetBounds(),['22','28']);
  d.equipment=[];
  await saveStatus();

  assert.equal(await page.locator('#trendSeries option').count(),8);assert((await page.locator('#trendSummary').innerText()).includes('26 °C'));
  const lines=await page.evaluate(()=>{const c=el('trendCanvas').getContext('2d'),original=c.lineTo.bind(c);let calls=0;c.lineTo=(...p)=>{calls++;return original(...p);};drawHistory();c.lineTo=original;return calls;});assert.equal(lines,5,'Only grid lines: null gap must not be bridged');
  await page.click('#compareButton');
  const compare=page.locator('#trendCompare');
  const secondTemperature='SHT4x@ch1/0x44|climate.temperature_c';
  assert.deepEqual(await compare.locator('option').evaluateAll(options=>options.map(option=>option.value)),
    ['',...history.series.slice(1).filter(s=>s.kind==='sensor').map(s=>s.source+'|'+s.signal)]);
  await compare.selectOption(secondTemperature);
  assert.match(await page.locator('#trendSummary').innerText(),/durchgezogen.*26 °C.*gestrichelt.*32 °C/);
  const [liveDownload]=await Promise.all([page.waitForEvent('download'),page.locator('#trendCsv').click()]);
  assert.equal(liveDownload.suggestedFilename(),'grova-verlauf-live.csv');
  assert.equal(fs.readFileSync(await liveDownload.path(),'utf8'),
   'uptime_ms,epoch_s,value:SHT4x@ch0/0x44|climate.temperature_c [C],value:SHT4x@ch1/0x44|climate.temperature_c [C]\r\n'+
   '0,,24,30\r\n30000,,,31\r\n60000,'+d.epoch_s+',26,32\r\n');
  await page.waitForFunction(()=>!historyBusy);
  await page.evaluate(()=>{historyData.samples[0].uptime_ms=0xffffffff;});
  await page.locator('#trendRange').selectOption('1');
  assert.match(await page.locator('#trendSummary').innerText(),/Min 26 °C.*Min 31 °C/);
  const [zoomDownload]=await Promise.all([page.waitForEvent('download'),page.locator('#trendCsv').click()]);
  assert.equal(fs.readFileSync(await zoomDownload.path(),'utf8'),
   'uptime_ms,epoch_s,value:SHT4x@ch0/0x44|climate.temperature_c [C],value:SHT4x@ch1/0x44|climate.temperature_c [C]\r\n'+
   '30000,,,31\r\n60000,'+d.epoch_s+',26,32\r\n');
  const requestsBeforeJson=historyRequests;
  const [rawDownload]=await Promise.all([page.waitForEvent('download'),page.locator('#trendLiveJson').click()]);
  assert.equal(rawDownload.suggestedFilename(),'grova-verlauf-live.json');
  const rawBytes=fs.readFileSync(await rawDownload.path());
  assert(rawBytes.length<=384*1024);
  const savedHistory=JSON.parse(rawBytes);
  assert.equal(savedHistory.samples.length,3);
  assert.equal(savedHistory.samples[0].uptime_ms,0xffffffff);
  assert.deepEqual(savedHistory.series[0].values,[24,null,26]);
  assert.deepEqual(savedHistory.series.find(series=>series.kind==='output').values,[0,40,70]);
  assert.equal(historyRequests,requestsBeforeJson);
  assert.equal(savedHistory.capture,undefined);
  await page.locator('#trendIncludeIdentity').check();
  // Neither a malformed export nor an unsolicited identity can displace
  // or expand the anonymous last good snapshot.
  assert(await page.evaluate(()=>{
   const good=historyData;
   for(const mutate of [
    h=>h.capture={},h=>h.extra=true,h=>h.interval_s=0,h=>h.volatile=false,h=>h.capacity=121,h=>h.omitted=-1,
    h=>h.samples[1].uptime_ms=h.samples[0].uptime_ms,h=>h.samples[2].uptime_ms=20000,
    h=>h.samples[0].epoch_s=false,h=>h.samples[1].extra=true,h=>h.series.push(h.series[0]),
    h=>h.series[0].values.pop(),h=>h.series[0].values[1]='24',h=>h.series[0].values[0]=1e39,
    h=>h.series[0].source+='|',h=>h.series[1].extra=true,h=>h.series[2].kind='other',
    h=>h.series[3].unit='C',h=>h.series[3].values[0]=101,h=>h.series[3].source='unknown'
   ]){
    const h=structuredClone(good);mutate(h);
    if(validLiveHistory(h))return false;
   }
   return validLiveHistory(good);
  }));
  history.series.push(history.series[0]);
  await page.evaluate(()=>refreshHistory());
  assert.match(await page.locator('#trendStatus').innerText(),/zuletzt geladen/);
  assert.equal(await page.evaluate(()=>historyData.samples[0].uptime_ms),0xffffffff);
  await page.evaluate(()=>downloadLiveHistoryJson());
  assert.match(await page.locator('#trendStatus').innerText(),/Controllerkennung nicht verfügbar/);
  history.series.pop();
  await page.evaluate(()=>refreshHistory());
  const [identifiedFile]=await Promise.all([page.waitForEvent('download'),page.locator('#trendLiveJson').click()]);
  assert.deepEqual(JSON.parse(fs.readFileSync(await identifiedFile.path())).capture,
   {cube_id:d.cube_id,boot_session_id:d.boot_session_id});
  await page.locator('#trendIncludeIdentity').uncheck();
  const [sensorFile]=await Promise.all([page.waitForEvent('download'),page.locator('#trendSensorJson').click()]);
  assert.equal(sensorFile.suggestedFilename(),'grova-sensorverlauf.json');
  const sensorSnapshot=JSON.parse(fs.readFileSync(await sensorFile.path()));
  assert.equal(sensorSnapshot.capture,undefined);
  assert.equal(sensorSnapshot.series.length,1);
  assert(sensorSnapshot.series[0].sample_age_ms.includes(123));
  assert.deepEqual(sensorSnapshot.series[0].sample_age_ms,sensorSnapshot.series[0].values.map(v=>v===null?null:123));
  await page.evaluate(()=>{historyData.samples[0].uptime_ms=0;});
  await range('60');
  await page.locator('#trendPointDetails summary').click();
  const point=page.locator('#trendPoint');
  await point.focus();
  await point.press('ArrowLeft');
  assert.match(await page.locator('#trendPointValue').innerText(),/30 s seit Start.*Kein gültiger Messwert.*31 °C/);
  assert.match(await point.getAttribute('aria-valuetext'),/Messpunkt 2 von 3/);
  const chartLanguage=page.locator('#periodLanguage');
  const fetched=await page.evaluate(()=>[historyReceivedAt.getTime(),historyFetchedAt,historyPointUptime]);
  const readsBeforeTranslation=historyRequests;
  await changeLanguage('en');
  assert.equal(await page.locator('#periodLanguage').inputValue(),'en');
  assert.equal(await point.inputValue(),'1');
  assert.equal(await compare.inputValue(),secondTemperature);
  assert.match(await point.getAttribute('aria-valuetext'),/Reading 2 of 3/);
  assert.match(await page.locator('#trendPointValue').innerText(),/30 s since start.*No valid reading.*31 °C/);
  assert.match(await page.locator('#trendCanvas').getAttribute('aria-label'),/Temperature.*solid.*dashed.*Missing readings/);
  assert.match(await page.locator('#trendStatus').innerText(),/last loaded/);
  assert(await page.evaluate(()=>Object.values(chartCaptions).every(pair=>pair.length===2&&pair.every(Boolean))));
  await changeLanguage('de');
  assert.equal(historyRequests,readsBeforeTranslation);
  assert.deepEqual(await page.evaluate(()=>[historyReceivedAt.getTime(),historyFetchedAt,historyPointUptime]),fetched);
  await page.evaluate(()=>refreshHistory());
  assert.equal(await point.inputValue(),'1');
  await page.locator('#trendPointDetails summary').click();
  const comparisonLines=await page.evaluate(()=>{
   const ctx=el('trendCanvas').getContext('2d'),lineTo=ctx.lineTo;
   const segments=[];
   ctx.lineTo=function(...point){segments.push(this.getLineDash());return lineTo.apply(this,point);};
   try{drawHistory();return segments;}finally{ctx.lineTo=lineTo;}
  });
  assert.deepEqual(comparisonLines,[[],[],[],[],[],[5,4],[5,4]],'Primary gap stays open and the second series has two dashed segments');
  d.event_log={overwritten:1,events:[
    {uptime_ms:61000,type:'AFTER_WINDOW'},
    {uptime_ms:45000,type:'INPUT_RECOVERED',epoch_s:1794556790},
    {uptime_ms:15000,type:'INPUT_LOST'},
    {uptime_ms:4294967000,type:'BEFORE_WINDOW'}
  ]};
  await refreshStatus();
  await page.waitForFunction(()=>state.event_log?.events?.[0]?.type==='AFTER_WINDOW');
  await page.locator('#eventHistory > summary').click();
  const eventItems=page.locator('#trendEventList li');
  await eventItems.last().waitFor();
  const labels=await eventItems.allTextContents();
  assert.equal(labels.length,2);
  assert.match(labels[0],/15 s ab Diagrammbeginn.*nicht verfügbar/);
  assert.match(labels[1],/wieder verfügbar/);
  await page.evaluate(()=>setEventLanguage('en'));
  assert.equal(await page.locator('#trendEvents').getAttribute('lang'),'en');
  assert.match(await page.locator('#trendEventNote').innerText(),/Dotted lines.*overwritten/);
  assert.match(await eventItems.first().innerText(),/15 s from chart start.*Reading unavailable/);
  assert.match(await eventItems.last().innerText(),/Reading available again/);
  assert.equal(await chartLanguage.inputValue(),'de');
  await page.evaluate(()=>setEventLanguage('de'));
  const markerPositions=await page.evaluate(()=>{
   const ctx=el('trendCanvas').getContext('2d'),original=ctx.lineTo;
   const positions=[];
   ctx.lineTo=function(x,y){if(this.getLineDash()[0]===2)positions.push(x);return original.call(this,x,y);};
   try{drawHistory();return positions;}finally{ctx.lineTo=original;}
  });
  assert.equal(markerPositions.length,2);
  assert(markerPositions[0]<markerPositions[1]);
  const repeatedEvent={uptime_ms:15000,type:'INPUT_LOST',epoch_s:null};
  d.event_log={volatile:true,capacity:64,count:2,total:8,overwritten:0,events:[
   {...repeatedEvent,sequence:8},{...repeatedEvent,sequence:7}
  ]};
  await refreshStatus();
  await page.waitForFunction(()=>state.event_log?.events?.[0]?.sequence===8);
  const repeatedLabels=await eventItems.allTextContents();
  assert.equal(repeatedLabels.length,2);
  assert.match(repeatedLabels[0],/^#7.*15 s ab Diagrammbeginn.*nicht verfügbar/);
  assert.match(repeatedLabels[1],/^#8.*15 s ab Diagrammbeginn.*nicht verfügbar/);
  await page.locator('#eventHistory > summary').click();
  await page.evaluate(()=>refreshHistory());
  assert.equal(await compare.inputValue(),secondTemperature);
  await page.locator('#trendSeries').selectOption('SHT4x@ch0/0x44|climate.air_vpd_kpa');
  assert(await compare.isEnabled());
  assert.equal(await compare.inputValue(),secondTemperature);
  assert(await page.locator('#compareTrack canvas').isVisible());
  await compare.selectOption('');
  assert(await page.locator('#trendBand').isHidden());
  assert.equal(await page.getByLabel('Untergrenze').inputValue(),'');
  assert.equal(await page.locator('#trendTargetSummary').innerText(),'');
  assert((await page.locator('#trendSeries option:checked').innerText()).includes('Luft-VPD'));
  assert((await page.locator('#trendSummary').innerText()).includes('1,25 kPa'));
  await page.locator('#trendSeries').selectOption(namedSource+'|climate.air_vpd_kpa');
  assert.match(await page.locator('#trendSeries option:checked').innerText(),/Luft-VPD · Nordfenster/);
  assert.match(await page.locator('#trendSummary').innerText(),/1,3(?:0)? kPa/);
  await page.locator('#trendSeries').selectOption(namedSource+'|climate.wet_bulb_estimated_c');
  assert(await compare.isEnabled());
  assert((await page.locator('#trendSeries option:checked').innerText()).includes('Feuchtkugeltemperatur (geschätzt)'));
  assert((await page.locator('#trendSummary').innerText()).includes('14,5 °C'));
  await page.locator('#trendSeries').selectOption(namedSource+'|climate.dew_point_c');
  assert((await page.locator('#trendSeries option:checked').innerText()).includes('Taupunkt · Nordfenster'));
  assert((await page.locator('#trendSummary').innerText()).includes('9,2 °C'));
  d.virtual_sensors.items[0].name='Nord';
  await refreshStatus();
  await page.evaluate(()=>refreshHistory());
  assert.equal(await page.locator('#trendSeries').inputValue(),namedSource+'|climate.dew_point_c');
  assert((await page.locator('#trendSeries option:checked').innerText()).includes('Taupunkt · Nord'));
  await page.locator('#trendSeries').selectOption('SHT4x@ch1/0x44|climate.temperature_c');assert((await page.locator('#trendSummary').innerText()).includes('32 °C'));
  history.samples.push({uptime_ms:90000,epoch_s:d.epoch_s+30});for(const series of history.series)series.values.push(null);await page.evaluate(()=>refreshHistory());assert.equal(await page.locator('#trendSeries').inputValue(),'SHT4x@ch1/0x44|climate.temperature_c');assert.match(await page.locator('#trendLatest').innerText(),/32 °C/);assert.match(await page.locator('#latestCaption').innerText(),/\d+:\d+/);
  historyError=true;await page.evaluate(()=>refreshHistory());assert((await page.locator('#trendStatus').innerText()).includes('zuletzt geladen'));assert.equal(await page.evaluate(()=>historyData.samples.length),4);
  historyError=false;history.samples=[{uptime_ms:0,epoch_s:null}];history.series=[{...history.series[0],values:[null]}];history.omitted=2;await page.evaluate(()=>refreshHistory());assert.match(await page.locator('#trendStatus').innerText(),/Messreihe für diesen Zeitraum nicht verfügbar/);await page.locator('#trendSeries').selectOption(primary+'|'+temperature);assert((await page.locator('#trendSummary').innerText()).includes('Noch keine gültigen'));assert((await page.locator('#trendStatus').innerText()).includes('2 Messreihen'));assert.equal(await page.evaluate(()=>historyData.samples.length),1);
  d.settings_checks={application:false,equipment:true,pause:true,clock:false,fan:true,wifi:true,secret:'PRIVATE_CHECK'};
  d.loop_timing={last_us:2500,max_us:28340,secret:'PRIVATE_TIMING',max_stage_us:{web:22800,serial:160,PRIVATE_STAGE:90000}};
  d.reset_reason='BROWNOUT';d.free_heap=196608;d.minimum_free_heap=131072;d.largest_free_heap_block=98304;d.uptime_s=4323600;
  await refreshStatus();
  await page.click('#nav-settings');
  await page.getByText('Erweitert',{exact:true}).click();
  await page.getByText('Diagnose & Ausgangstests',{exact:true}).click();
  await page.waitForFunction(()=>el('system').childElementCount>0);
  const system=await page.locator('#system').textContent();
  await page.click('#nav-history');
  assert(system.includes('2,5 ms / 28,34 ms'));
  assert(system.includes('Webserver · 22,8 ms'));
  assert(system.includes('Konfiguration prüfen')&&system.includes('Anwendung, Uhrzeit'));
  assert(system.includes('Versorgungsspannung zu niedrig')&&system.includes('192 KiB')&&system.includes('128 KiB')&&system.includes('96 KiB')&&system.includes('50 d 1 h'));
  d.devices=[{type:'SHT4x',channel:0,address:68,valid:true,name:'PRIVATE_SENSOR'}];
  d.virtual_sensors={...d.virtual_sensors,settings_ok:false,privateValue:'PRIVATE_VIRTUAL'};
  const calibratedCube=d.cube_id;
  d.ip='PRIVATE_IP';d.mqtt={password:'PRIVATE_PASSWORD'};d.cube_id='PRIVATE_ID';
  await refreshStatus();
  const [diagnosticDownload]=await Promise.all([
    page.waitForEvent('download'),page.evaluate(()=>downloadDiagnostics())
  ]);
  const diagnosticText=fs.readFileSync(await diagnosticDownload.path(),'utf8');
  const diagnostic=JSON.parse(diagnosticText);
  assert.equal(diagnosticDownload.suggestedFilename(),'grova-diagnose.json');
  assert.equal(diagnostic.format,'grova-diagnostics');assert.equal(diagnostic.version,1);
  assert.deepEqual(diagnostic.loop_timing,{last_us:2500,max_us:28340,max_stage_us:{web:22800,serial:160}});
  assert.deepEqual(diagnostic.settings_checks,{application:false,equipment:true,pause:true,clock:false,fan:true,wifi:true});
  assert.equal(diagnostic.virtual_sensor_settings_ok,false);
  assert.deepEqual(diagnostic.sensors,{physical_detected:1,physical_ready:1,virtual_configured:null});
  assert.deepEqual(diagnostic.rule_inputs,{valid:0,unavailable:0,pending:0});
  assert(!('virtual_sensors' in diagnostic));
  assert.equal(diagnostic.reset_reason,'BROWNOUT');assert.equal(diagnostic.minimum_free_heap,131072);
  assert(!diagnosticText.includes('PRIVATE_')&&!('devices' in diagnostic)&&!('event_log' in diagnostic));
  await range('daily');
  await page.locator('#dailyHistoryTable').waitFor({state:'visible'});
  assert.equal(await page.locator('#dailyBuckets tr').count(),2);
  const daily=await page.locator('#dailyBuckets').innerText();
  assert(daily.includes('9 / 10')&&daily.includes('22 °C')&&daily.includes('Kein gültiger Messwert'));
  assert((await page.locator('#bucketSummary').innerText()).includes('1 / 72'));
  const periodLanguage=page.locator('#periodLanguage'),periodPanel=page.locator('#dailyHistory');
  const initialReads=periodReads;
  await changeLanguage('en');
  assert.equal(await periodPanel.getAttribute('lang'),'en');
  assert.match(await periodPanel.innerText(),/Collecting data.*Temperature.*No valid reading/s);
  assert.equal(await page.evaluate(()=>periodText('invalid')),'Unknown');
  assert.equal(await page.evaluate(()=>periodMeasure(1.5,'pp')),'1.5 percentage points');
  assert.equal(await page.evaluate(()=>periodLabel({source:'OUT12_1'})),'12 V · Output 1 · Commanded output');
  assert(await page.evaluate(()=>Object.values(periodCaptions).every(pair=>pair.length===2&&pair.every(s=>s.trim()))));
  assert.equal(periodReads,initialReads);
  assert.equal(await page.evaluate(()=>localStorage.getItem('grova.periodLanguage')),'en');
  assert.equal(await page.evaluate(()=>el('eventLanguage').value===eventLanguage),true);
  await page.evaluate(()=>{
   const pending=loadTrendAggregate();
   if(!el('dailyHistoryTable').hidden||el('historyCsv').onclick||el('dailyBuckets').childElementCount)
    throw Error('Stale series retained while loading');
   return pending;
  });
  await range('weekly');
  await page.waitForFunction(()=>el('dailyBuckets').innerText.includes('54 / 60')&&!el('dailyHistoryTable').hidden);
  assert.match(await page.locator('#dailyBuckets').innerText(),/−30 min/);
  const [untrustedTime]=await Promise.all([page.waitForEvent('download'),page.locator('#historyCsv').click()]);
  assert.match(fs.readFileSync(await untrustedTime.path(),'utf8'),/\r\n0,,60,54,21,23,22\r\n/);
  assert(await page.evaluate(()=>{
   const {series,data}=periodResult,first=data.buckets[0],second=data.buckets[1];
   const rollover={...first,uptime_ms:0xfffffff0};
   const valid=(buckets,changes={})=>validBucketReport({...data,buckets,...changes},series,'weekly');
   if(!valid([rollover,{...second,uptime_ms:(rollover.uptime_ms+1800000)>>>0}]))return false;
   for(const changes of [{unit:'F'},{kind:'output'},{interval_s:300},{capacity:720},{available:false}]){
    if(valid([first],changes))return false;
   }
   for(const changes of [{uptime_ms:0},{uptime_ms:1800001},{uptime_ms:-1},{valid:3},{captures:61},
                         {valid:true},{mean:1},{time_consistent:1},{epoch_s:-1}]){
    if(valid([first,{...second,...changes}]))return false;
   }
   return !valid([{...first,mean:99}])&&!valid([{...first,maximum:null}]);
  }));
  assert.match(await page.locator('#bucketSummary').innerText(),/21\.5 °C \(3 of 6 previous days\)/);
  assert.match(await page.locator('#calendarYesterday').innerText(),/Yesterday.*\d+\/\d+\/\d+.*1700 of 2880.*Mean 23 °C/);
  assert.match(await page.locator('#calendarComparison').innerText(),/Day before yesterday.*Change in mean yesterday.*\+2 °C/);
  await changeLanguage('de');
  assert((await page.locator('#bucketSummary').innerText()).includes('Mittel 22 °C'));
  assert.match(await page.locator('#bucketSummary').innerText(),/21,5 °C \(3 von 6 Vortagen\)/);
  assert.match(await page.locator('#calendarYesterday').innerText(),/Gestern.*1700 von 2880.*Mittel 23 °C/);
  assert.match(await page.locator('#calendarComparison').innerText(),/Vorgestern.*1500 von 3000.*Mittel 21 °C.*\+2 °C/);
  // A report started in the old zone cannot supply calendar totals in the new one.
  {
   const stale=await page.evaluate(()=>periodResult.data);
   const url='**/api/v1/history/weekly?*';
   let release;
   const pending=new Promise(resolve=>{release=resolve;});
   nextWeeklyReply=async route=>{await pending;return route.fulfill({json:stale});};
   const started=page.waitForRequest(url),reads=periodReads;
   await page.evaluate(()=>{loadTrendAggregate(false);});
   await started;
   d.schedule_timezone='UTC';calendarSamples=1540;
   await refreshStatus();
   release();
   await page.waitForFunction(()=>!historyReading&&!trendAggregateBusy);
   assert.match(await page.locator('#calendarYesterday').innerText(),/1540 von 2880/);
   assert.equal(periodReads,reads+1,'Only the selected calendar series needs a refresh');
   await refreshStatus();
   assert.equal(periodReads,reads+1);
   // A change made in Settings must expire the cached report without fetching in the background.
   await page.click('#nav-settings');
   d.schedule_timezone='Europe/Berlin';calendarSamples=1700;
   await refreshStatus();
   assert.equal(periodReads,reads+1);
   assert(await page.evaluate(()=>!periodResult&&!el('historyCsv').onclick));
   await page.click('#nav-history');
   await page.waitForFunction(()=>el('calendarYesterday').textContent.includes('1700 von 2880'));
  }
  nextWeeklyReply=route=>route.fulfill({json:{source:primary,signal:temperature,unit:'F',buckets:[]}});
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#dailyHistoryStatus').innerText(),/Messreihe nicht verfügbar/);
  assert(await page.evaluate(()=>!periodResult&&el('dailyHistoryTable').hidden&&!el('historyCsv').onclick));
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.equal(await page.evaluate(()=>photonIntegral('VEML7700@ch2/0x10',1.5)),null);
  // Hold the last response from the other board across the fixture switch.
  const priorStatus=JSON.stringify(d);
  let releaseStatus,receivedStatus;
  const pendingStatus=new Promise(resolve=>{receivedStatus=resolve;});
  const statusGate=new Promise(resolve=>{releaseStatus=resolve;});
  await page.route(/\/api\/v1\/status\?compression=deflate$/,async route=>{
   receivedStatus();
   await statusGate;
   await route.fulfill({contentType:'application/json',body:priorStatus});
  },{times:1});
  await page.evaluate(()=>pollStatus());
  await pendingStatus;
  d.cube_id=calibratedCube;
  assert.equal(await page.evaluate(()=>refresh()),false);
  const freshStatus=refreshStatus();
  releaseStatus();
  await freshStatus;
  await page.locator('#trendSeries').selectOption('VEML7700@ch2/0x10|light.lux');
  await page.waitForFunction(()=>el('calendarYesterday').textContent.includes('Belichtung aus Messpunkten'));
  assert.match(await page.locator('#calendarYesterday').innerText(),/2\.160 lx·h/);
  assert.match(await page.locator('#calendarYesterday').innerText(),/Photonenmenge der Messpunkte 0,1944 mol\/m²/);
  assert(!((await page.locator('#calendarComparison').innerText()).includes('Photonenmenge')));
  assert.match(await page.evaluate(()=>calendarPeriodText('Tag',{start_epoch_s:1700000000,end_epoch_s:1700086400,
   samples_valid:2880,samples_expected:2880,light_sampled_lux_hours:2160},'lx','','VEML7700@ch2/0x10')),
   /geschätztes Tageslichtintegral 0,1944 mol\/m²/);
  assert.match(await page.locator('#calendarComparison').innerText(),/Zu wenig Daten für die Belichtung/);
  await changeLanguage('en');
  assert.match(await page.locator('#calendarYesterday').innerText(),/Sampled light exposure 2,160 lx·h.*0\.1944 mol/);
  assert.match(await page.locator('#calendarComparison').innerText(),/Not enough data for light exposure/);
  // Refresh the already loaded calendar when another tab changes or removes
  // the reference, without requesting more history from the controller.
  const storageTab=await context.newPage();
  await storageTab.route('http://grova.test/storage',route=>route.fulfill({contentType:'text/html',body:'<title>Storage</title>'}));
  await storageTab.goto('http://grova.test/storage');
  const key=await page.evaluate(()=>photonKey(periodResult.series.source));
  const priorPeriods=periodReads;
  await storageTab.evaluate(key=>localStorage.setItem(key,'[1000,50]'),key);
  await page.waitForFunction(()=>el('calendarYesterday').textContent.includes('0.3888 mol'));
  await storageTab.evaluate(key=>localStorage.removeItem(key),key);
  await page.waitForFunction(()=>!el('calendarYesterday').textContent.includes('mol/m²'));
  assert.match(await page.locator('#calendarYesterday').innerText(),/Sampled light exposure 2,160 lx·h/);
  assert.equal(periodReads,priorPeriods);
  await storageTab.close();
  await changeLanguage('de');
  await page.locator('#trendSeries').selectOption('SHT4x@ch0/0x44|climate.temperature_c');
  await page.waitForFunction(()=>el('calendarYesterday').textContent.includes('Mittel 23 °C'));
  calendarSamples=500;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarYesterday').innerText(),/500 von 2880.*Zu wenig Daten/);
  assert.match(await page.locator('#calendarComparison').innerText(),/Vergleich nicht verfügbar/);
  calendarSamples=1700;
  previousSamples=400;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarComparison').innerText(),/400 von 3000.*Vergleich nicht verfügbar/);
  calendarReady=false;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarYesterday').innerText(),/Steuerungsuhr nicht verfügbar/);
  assert.equal(await page.locator('#calendarComparison').innerText(),'');
  await range('monthly');
  await page.waitForFunction(()=>el('dailyBuckets').innerText.includes('108 / 120')&&!el('dailyHistoryTable').hidden);
  assert((await page.locator('#bucketSummary').innerText()).includes('108 / 10080 benötigt'));
  assert.equal(await page.locator('#calendarYesterday').innerText(),'');
  assert.match(await page.locator('#calendarWeek').innerText(),/Letzte Kalenderwoche.*bis.*11000 von 20280.*Mittel 24 °C/);
  assert.match(await page.locator('#calendarMonth').innerText(),/Letzter Kalendermonat.*60000 von 89400.*Mittel 23 °C.*700 von 745.*670 auswertbar/);
  await changeLanguage('en');
  assert.match(await page.locator('#calendarMonth').innerText(),/Last calendar month.* to .*700 of 745.*670 usable/);
  await changeLanguage('de');
  calendarWeekSamples=500;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarWeek').innerText(),/500 von 20280.*Zu wenig Daten für Wochenwerte/);
  calendarWeekReady=false;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarWeek').innerText(),/Steuerungsuhr nicht verfügbar/);
  calendarMonthSamples=500;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarMonth').innerText(),/500 von 89400.*Zu wenig Daten für Monatswerte.*700 von 745/);
  calendarMonthReady=false;
  await page.evaluate(()=>loadTrendAggregate(false));
  assert.match(await page.locator('#calendarMonth').innerText(),/Steuerungsuhr nicht verfügbar/);
  await changeLanguage('en');
  assert.match(await page.locator('#calendarMonth').innerText(),/Controller clock unavailable/);
  const downloadReady=page.waitForEvent('download');
  await page.locator('#historyCsv').click();
  const download=await downloadReady;
  assert.equal(download.suggestedFilename(),'grova-verlauf-monthly.csv');
  const csv=fs.readFileSync(await download.path(),'utf8');
  assert.equal(csv,'uptime_ms,epoch_s,captures,valid,minimum,maximum,mean\r\n0,,120,108,21,23,22\r\n3600000,,2,0,,,\r\n');
  await range('weekly');
  await page.waitForFunction(()=>el('trendStatus').textContent==='2 intervals · Averages every 30 minutes');
  assert.match(await page.locator('#trendSummary').innerText(),/Min 22 °C.*of averages/);
  assert.equal(await page.locator('#trendCsv').innerText(),'Averages CSV');
  await changeLanguage('de');
  await page.waitForFunction(()=>el('trendStatus').textContent==='2 Zeitabschnitte · Mittelwerte je 30 Minuten');
  await page.locator('#trendSeries').selectOption('SHT4x@ch0/0x44|climate.temperature_c');
  await page.waitForFunction(()=>trendWindowData().series[0]?.values[0]===22);
  assert.match(await page.locator('#trendSummary').innerText(),/Min 22 °C.*der Mittelwerte/);
  assert(await page.locator('#trendAnalysis').isHidden());
  await page.locator('#trendCompare').selectOption('SHT4x@ch1/0x44|climate.temperature_c');
  await page.waitForFunction(()=>trendWindowData().series.length===2);
  assert.deepEqual(await page.evaluate(()=>trendWindowData().series.map(series=>series.values)),[[22,null],[30,null]]);
  const [aggregateDownload]=await Promise.all([page.waitForEvent('download'),page.locator('#trendCsv').click()]);
  assert.equal(aggregateDownload.suggestedFilename(),'grova-diagramm-weekly.csv');
  assert.equal(fs.readFileSync(await aggregateDownload.path(),'utf8'),
   'uptime_ms,epoch_s,mean:SHT4x@ch0/0x44|climate.temperature_c [C],mean:SHT4x@ch1/0x44|climate.temperature_c [C]\r\n'+
   '0,,22,30\r\n1800000,,,\r\n');
  await range('monthly');
  await page.waitForFunction(()=>el('trendStatus').textContent==='2 Zeitabschnitte · Mittelwerte je 1 Stunde');
  assert.equal(await page.locator('#trendCompare').inputValue(),'SHT4x@ch1/0x44|climate.temperature_c');
  assert.equal(await page.evaluate(()=>trendWindowData().samples[1].uptime_ms),3600000);
  await range('daily');
  await page.waitForFunction(()=>el('trendStatus').textContent==='2 Zeitabschnitte · Mittelwerte je 5 Minuten');
  await page.waitForFunction(()=>!historyReading);
  let weeklyStarted,releaseWeekly;
  const startedWeekly=new Promise(resolve=>weeklyStarted=resolve);
  const holdWeekly=new Promise(resolve=>releaseWeekly=resolve);
  const deferredPattern='**/api/v1/history/weekly?*';
  await page.route(deferredPattern,async route=>{
   weeklyStarted();
   await holdWeekly;
   return route.fallback();
  });
  await range('weekly');
  await startedWeekly;
  const priorReads=[periodReads,historyRequests];
  // While a weekly series is blocked, keep just the latest selected tier
  // plus the ordinary live refresh. Status polling bypasses this queue.
  await page.evaluate(()=>{
   for(const value of ['monthly','daily','monthly','daily']){
    el('trendRange').value=value;
    changeTrendRange();
   }
   window.testPollHistory();
  });
  await range('monthly');
  await refreshStatus();
  assert.deepEqual([periodReads,historyRequests],priorReads);
  assert.equal(await page.evaluate(()=>historyReads.size),2);
  const finishedWeekly=page.waitForResponse(response=>new URL(response.url()).pathname==='/api/v1/history/weekly');
  releaseWeekly();
  await finishedWeekly;
  await page.waitForFunction(()=>!historyReading&&el('trendStatus').textContent==='2 Zeitabschnitte · Mittelwerte je 1 Stunde');
  assert.equal(periodReads,priorReads[0]+4,'Held weekly read, monthly catalog and two monthly series');
  assert.equal(historyRequests,priorReads[1]+1);
  assert.equal(await page.evaluate(()=>trendWindowData().samples[1].uptime_ms),3600000);
  await page.unroute(deferredPattern);
  let catalogStarted,releaseCatalog,weeklySeriesReads=0;
  const startedCatalog=new Promise(resolve=>catalogStarted=resolve);
  const heldCatalog=new Promise(resolve=>releaseCatalog=resolve);
  const catalogPattern='**/api/v1/history/weekly';
  const countWeeklySeries=req=>{
   const url=new URL(req.url());
   if(url.pathname==='/api/v1/history/weekly'&&url.searchParams.has('source'))++weeklySeriesReads;
  };
  await page.route(catalogPattern,async route=>{
   catalogStarted();
   await heldCatalog;
   return route.fallback();
  });
  page.on('request',countWeeklySeries);
  await range('weekly');
  await startedCatalog;
  await page.evaluate(()=>{
   Object.defineProperty(document,'hidden',{configurable:true,get:()=>true});
   document.dispatchEvent(new Event('visibilitychange'));
  });
  releaseCatalog();
  await page.waitForFunction(()=>!trendAggregateBusy&&trendAggregateAt===-Infinity);
  assert.equal(weeklySeriesReads,0);
  await page.unroute(catalogPattern);
  await page.evaluate(()=>{
   delete document.hidden;
   document.dispatchEvent(new Event('visibilitychange'));
  });
  await page.waitForFunction(()=>el('trendStatus').textContent==='2 Zeitabschnitte · Mittelwerte je 30 Minuten');
  assert.equal(weeklySeriesReads,2);
  page.off('request',countWeeklySeries);
  monthlyAvailable=false;
  await range('monthly');
  await page.waitForFunction(()=>el('trendStatus').textContent==='Zeitraum nicht verfügbar.');
  assert.equal(await page.evaluate(()=>trendWindowData().series.length),0);
  assert(await page.locator('#trendCsv').isDisabled());
  await range('60');
  assert(await page.locator('#trendAnalysis').isVisible());
  historyError=true;
  d.uptime_s=0;
  await refreshStatus();
  await page.waitForFunction(()=>!historyBusy&&historyData===null);
  assert(await page.locator('#trendLiveJson').isDisabled());
  historyError=false;
  await page.evaluate(()=>refreshHistory());
  assert(await page.locator('#trendLiveJson').isEnabled());
  const ports=['OUT12_1','OUT12_2','OUT5_1','0_10V_OUT_1','0_10V_OUT_2','FAN1','FAN2'];
  const ticks=Array.from({length:11},(_,i)=>({uptime_ms:(0xffff0000+i*30000)>>>0,epoch_s:null}));
  const sensor={source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',kind:'sensor',unit:'C',
   values:[18,19,20,21,20,22,23,24,25,24,25]};
  history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples:ticks,series:[sensor,...ports.map(source=>({
   source,kind:'output',signal:'actuation.percent',unit:'%',values:ticks.map((_,i)=>source==='OUT12_1'&&i>=5?50:0)
  }))]};
  await page.evaluate(()=>refreshHistory());
  await page.locator('#trendSeries').selectOption(sensor.source+'|'+sensor.signal);
  await page.locator('#trendRange').selectOption('1');
  await page.locator('#trendFilter').selectOption('5');
  const shortMedian=await page.evaluate(()=>liveHistoryWindow(5).filtered);
  assert.deepEqual(shortMedian,[23,24,24]);
  assert.match(await page.locator('#trendSummary').innerText(),/Median aus 5 Messpunkten .*24 °C/);
  assert.match(await page.locator('#trendPointValue').textContent(),/Median aus 5 Messpunkten: 24 °C/);
  await page.locator('#trendFilter').selectOption('0');
  await range('60');
  await page.locator('#actuationComparison summary').click();
  const result=page.locator('#actuationComparisonResult');
  await page.waitForFunction(()=>el('actuationComparisonResult').textContent.includes('beobachtete Differenz 3,5'));
  await changeLanguage('en');
  assert.match(await result.innerText(),/Median before.*observed difference 3\.5 °C.*cannot establish/);
  assert.match(await page.evaluate(()=>actuationComparisonText(historyData,{...historyData.series[0],unit:'%'},
   'OUT12_1',historyData.samples)),/3\.5 percentage points/);
  await changeLanguage('de');
  await page.locator('#actuationComparisonPort').selectOption('FAN2');
  assert.match(await result.innerText(),/Keine passende Ausgangsänderung/);
  await page.locator('#actuationComparisonPort').selectOption('OUT12_1');
  const ticksBeforeGap=history.samples;
  history.samples=ticks.map((tick,i)=>({...tick,uptime_ms:(tick.uptime_ms+(i>=4?31000:0))>>>0}));
  await page.evaluate(()=>refreshHistory());
  assert.match(await result.innerText(),/Aufzeichnungslücke/);
  history.samples=ticksBeforeGap;
  history.series[1].values[7]=51;
  await page.evaluate(()=>refreshHistory());
  assert.match(await result.innerText(),/Weitere Änderung am gewählten Ausgang/);
  history.series[1].values[7]=50;
  history.series.at(-1).values[7]=20;
  await page.evaluate(()=>refreshHistory());
  assert.match(await result.innerText(),/Weitere Ausgänge.*FAN2/);
  history.series.at(-1).values[7]=null;
  await page.evaluate(()=>refreshHistory());
  assert.match(await result.innerText(),/fehlen vollständige Messreihen/);
  history.series.at(-1).values[7]=0;
  sensor.values.fill(null,5,8);
  await page.evaluate(()=>refreshHistory());
  assert.match(await result.innerText(),/Zu wenige gültige Sensorwerte/);
  await range('daily');
  assert(await page.locator('#actuationComparison').isHidden());
  await range('60');
  offline=true;await idle();
  await page.evaluate(()=>showOffline());assert((await page.locator('#trendStatus').innerText()).includes('zuletzt geladen'));assert.equal(packets.length,0);
  await changeLanguage('en');
  assert.match(await page.locator('#trendStatus').innerText(),/Board offline.*last loaded/);
  assert.equal(await page.locator('#dailyHistoryStatus').textContent(),'Board offline.');
  assert(await page.locator('#historyCsv').isHidden());
  assert.equal(await page.locator('#dailyBuckets tr').count(),0);
  const retention=page.locator('#retentionLimit'),save=page.locator('#saveRetention');
  assert(await save.isDisabled());
  // The earlier source-switch scenario latched the Core change. Require a
  // fresh page on the original fixture before exercising local writes.
  offline=false;
  await refreshFixture();
  assert(await retention.isDisabled());
  d.rest_mode.enabled=false;
  await page.reload();
  await refreshFixture();
  assert.equal(await periodLanguage.inputValue(),'en');
  assert.equal(await chartLanguage.inputValue(),'en');
  await page.locator('#nav-settings').click();
  await page.locator('#historyRetention summary').click();
  const retained=page.locator('#retentionStatus');
  assert.match(await retained.innerText(),/Saved: Up to 30 days.*RAM: Up to 24 hours/);
  assert.equal(await retention.inputValue(),'monthly');
  await retention.selectOption('live');
  assert(await save.isDisabled());
  d.rest_mode.enabled=true;
  await refreshFixture();
  assert(await save.isEnabled());
  await changeLanguage('de');
  assert.match(await retained.innerText(),/Gespeichert: Bis zu 30 Tage/);
  assert.equal(await retention.inputValue(),'live');
  await changeLanguage('en');
  let promptText='';
  page.once('dialog',dialog=>{promptText=dialog.message();return dialog.dismiss();});
  await save.click();
  assert.match(promptText,/deleted immediately.*longer histories may be lost/);
  assert.equal(packets.length,0);
  await page.click('#nav-history');
  await range('daily');
  await page.click('#nav-settings');
  page.once('dialog',dialog=>dialog.accept());
  await save.click();
  await page.waitForFunction(()=>!busy&&state.history_retention.limit==='live');
  assert.deepEqual(packets,[{cmd:'set_history_retention',expected_limit:'monthly',limit:'live',
                             boot_session_id:d.boot_session_id,confirm:true}]);
  assert.equal(await page.locator('#trendRange').inputValue(),'60');
  assert(await page.locator('#dailyHistory').isHidden());
  assert.equal(await page.locator('#dailyBuckets tr').count(),0);
  assert(await page.locator('#historyCsv').isHidden());
  assert(await page.locator('#trendRange option[value=daily]').evaluate(option=>option.disabled));
  d.history_retention={limit:'weekly',settings_ok:true,daily:true,weekly:false,monthly:false};
  await refreshFixture();
  assert(await page.locator('[data-range=daily]').isEnabled());
  assert(await page.locator('#trendRange option[value=weekly]').evaluate(option=>option.disabled));
  assert.match(await retained.innerText(),/7 days.*RAM: Up to 24 hours\./);
  await changeLanguage('de');
  assert.match(await page.locator('#retentionStatus').innerText(),/7 Tage.*RAM: Bis zu 24 Stunden\./);
  d.history_retention={limit:'unverified',settings_ok:false,daily:false,weekly:false,monthly:false};
  await refreshFixture();
  assert.equal(await retention.inputValue(),'');
  assert(await save.isDisabled());
  assert.match(await page.locator('#retentionStatus').innerText(),/unbestätigt/);
  await changeLanguage('en');
  assert.match(await retained.innerText(),/unconfirmed/);
  await retention.selectOption('daily');
  assert(await save.isEnabled());
  assert.equal(packets.length,1);
  d.equipment=[{id:'dev1',name:'Wasser',profile:'pump',output:'OUT5_1',voltage:5,mode:'manual',max_runtime_ms:1000,
   applied_percent:0,requested_percent:0,startup_remaining_ms:0,remaining_ms:0,reason:'REST'}];
  await refreshFixture();
  await page.click('#nav-history');
  await page.locator('#usageMeters summary').click();
  const start=page.locator('#meterStart'),store=page.locator('#meterSave'),meterStatus=page.locator('#meterStatus');
  assert.equal(await page.locator('#meterUnit').inputValue(),'mL');
  await page.locator('#meterLimit').fill('0,250');
  await page.locator('#meterRate').fill('2,5001');
  assert(await start.isDisabled());
  await page.locator('#meterRate').fill('2,5');
  assert.match(await page.locator('#usageMeters').innerText(),/alert does not switch off/);
  assert.equal(await page.locator('#meterRateLabel').innerText(),'Flow rate in mL/s');
  await changeLanguage('de');
  assert.equal(await start.innerText(),'Ab jetzt zählen');
  await changeLanguage('en');
  assert.equal(await page.locator('#meterRate').inputValue(),'2,5');
  assert.equal(await page.locator('#meterLimit').inputValue(),'0,250');
  assert.equal(await page.locator('#meterOutput').inputValue(),'OUT5_1');
  assert.equal(await retention.inputValue(),'daily');
  page.once('dialog',dialog=>{promptText=dialog.message();return dialog.dismiss();});await start.click();
  assert.match(promptText,/OUT5_1.*Start counting now.*stay in Pause/);
  assert.equal(packets.length,1);
  page.once('dialog',dialog=>dialog.accept());await start.click();await idle();
  assert.deepEqual(packets.at(-1),{cmd:'usage_meter',action:'start',output:'OUT5_1',unit:'mL',rate_milli:2500,
   threshold_milli:250,expected_revision:0,expected_equipment_revision:d.equipment_revision,
   boot_session_id:d.boot_session_id,confirm:true});
  const meter={output:'OUT5_1',unit:'mL',rate_milli:2500,threshold_milli:250,saved_starts:0,saved_on_ms:0,
   state:'counting',starts:1,on_ms:100,estimated:0.25,threshold_reached:true};
  d.usage_meters={settings_ok:true,revision:1,items:[meter]};
  d.rest_mode.enabled=false;await refreshFixture();
  assert.match(await meterStatus.innerText(),/estimated 0\.25 mL at 2\.5 mL\/s.*Threshold reached/);
  await changeLanguage('de');
  assert.match(await meterStatus.innerText(),/geschätzt 0,25 mL.*Schwelle erreicht/);
  assert(await store.isDisabled());
  d.rest_mode.enabled=true;await refreshFixture();
  assert(await store.isEnabled());
  for(const patch of [{threshold_reached:false},{estimated:0.24},{threshold_reached:'true'},
   {rate_milli:2501},{estimated:null},{unit:'Wh'},{on_ms:99,estimated:0.2475}]){
   d.usage_meters.items=[{...meter,...patch}];await refreshFixture();
   assert(await store.isDisabled(),JSON.stringify(patch));
  }
  d.usage_meters.items=[meter,meter];await refreshFixture();
  assert(await store.isDisabled()&&await page.locator('#meterClear').isDisabled());
  for(const on_ms of [3599999,3600000]){
   const energy={...meter,unit:'Wh',rate_milli:4294967295,threshold_milli:4294967295,
    on_ms,estimated:on_ms/3600000*4294967.295,threshold_reached:on_ms===3600000};
   d.usage_meters.items=[energy];await refreshFixture();
   assert(await store.isEnabled());
   assert.equal((await meterStatus.innerText()).includes('Schwelle erreicht'),energy.threshold_reached);
   energy.threshold_reached=!energy.threshold_reached;await refreshFixture();
   assert(await store.isDisabled());
  }
  d.usage_meters.items=[meter];await refreshFixture();
  assert(await store.isEnabled());
  page.once('dialog',dialog=>dialog.accept());await store.click();await idle();
  assert.deepEqual(packets.at(-1),{cmd:'usage_meter',action:'save',output:'OUT5_1',
   expected_revision:1,expected_equipment_revision:d.equipment_revision,boot_session_id:d.boot_session_id,confirm:true});
  meter.state='saved';await refreshFixture();
  assert.match(await meterStatus.innerText(),/Schätzung gesperrt/);
  assert(await page.locator('#meterResume').isDisabled());
  meter.saved_on_ms=meter.on_ms;meter.saved_starts=meter.starts=0;await refreshFixture();
  assert.match(await meterStatus.innerText(),/Schätzung gesperrt/);
  assert(await page.locator('#meterResume').isDisabled());
  meter.saved_starts=meter.starts=1;await refreshFixture();
  assert(await page.locator('#meterResume').isEnabled()&&await store.isHidden());
  meter.state='assignment_changed';await refreshFixture();
  assert.match(await meterStatus.innerText(),/Schätzung gesperrt/);
  assert(await page.locator('#meterResume').isHidden()&&await page.locator('#meterClear').isEnabled());
  d.usage_meters={settings_ok:false};await refreshFixture();
  assert.match(await meterStatus.innerText(),/nicht lesbar/);
  assert(await page.locator('#meterClear').isDisabled());
  await changeLanguage('en');
  assert.match(await meterStatus.innerText(),/Cannot read meter/);
  // Keep the mock offline across the language assertions. An automatic
  // status poll must not reconnect the page between the two translations.
  offline=true;
  await refreshFixture();
  await changeLanguage('de');
  assert.match(await meterStatus.innerText(),/nicht erreichbar/);
  assert(await save.isDisabled()&&await start.isDisabled()&&await store.isDisabled());
  await changeLanguage('en');
  assert.equal(await retained.innerText(),'Board offline.');
  assert.equal(packets.length,3);
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  assert.deepEqual(errors,[]);console.log('History UI passed: overview read-only load, concrete sources, unit/range, shared browser ranges and photon references, null gaps, selected-source retention, stale failure, reboot reset, limits and mobile');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
