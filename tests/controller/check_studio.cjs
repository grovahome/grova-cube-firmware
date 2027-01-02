// Exercise the same offline demo users can open. Block any extra requests and
// count writes separately so a simulated action cannot hide behind demo replies.
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const root=path.resolve(__dirname,'../..');
const url='http://grova.test/';
const demo=execFileSync(process.env.PYTHON||'python',['-S','-c',
 'import json,sys; from preview_web import preview; print(preview(json.load(sys.stdin),starter_kit=True))'],
 {cwd:path.join(root,'tools'),input:fs.readFileSync(args['--blank']),encoding:'utf8',maxBuffer:5*1024*1024});

async function calculations(page){
 const result=await page.evaluate(()=>{
  const model=twinExample(),day=mode=>twinDay(model,{scenario:mode,start:480,failed:'SHT4x',release:true});
  const normal=day('normal'),sensor=day('sensor'),heat=day('heat'),humidity=day('humid'),tank=day('tank'),power=day('power');
  const fan=model.devices[0],rule=fan.automation.rules[0],ref={op:'ge',rule:0,right_target_rule:0};
  const choice={...fan,automation:{rules:[rule],demand_policy:'branches',condition:ref,
   then_percent:85,else_percent:30,fallback_percent:15}};
  const demand=(device,values)=>twinDemand(device,values,0,{rules:[]});
  const test=(options,values)=>demand({...fan,automation:{...fan.automation,...options}},values);
  const curve={...rule,curve:[{input:20,percent:0},{input:30,percent:100}]};
  return {
   parse:[parseStudioGoal('Temperatur zwischen 22 und 26 °C halten und Tank überwachen'),
    parseStudioGoal('21,5–25,5 °C und 45 bis 65 % Luftfeuchte'),parseStudioGoal('keep humidity below 70%'),
    parseStudioGoal('🤷'),parseStudioGoal('24 °C und 60 %'),parseStudioGoal('Luftfeuchte 50 % und Tank unter 30 %'),
    parseStudioGoal('Temperatur 30°F'),parseStudioGoal('22-26°C und 45-65%'),parseStudioGoal('Temperatur 22-26 °C'),
    parseStudioGoal('20 % Tank und 60 % Luftfeuchtigkeit'),parseStudioGoal('22C, Luftfeuchte 57%'),
    parseStudioGoal('-8 bis -4 °C'),parseStudioGoal('Lüfter ab 26 °C auf 100 %'),
    parseStudioGoal('Temperatur 22–26 °C und Licht 50 %')],minutes:normal.minutes,first:power.frames[420].outputs[2].pulse,
   outage:[479,480,494,495,509,510].map(i=>power.frames[i].power),
   spike:[heat.frames[540],humidity.frames[540]].map(f=>f.outputs[0].percent),
   level:tank.frames[540].alarms.map(([,r])=>r),
   lost:[sensor.frames[480].outputs[0],sensor.frames[600].outputs[0].reason],
   policy:['exclusive','priority','lowest','highest'].map(demand_policy=>test({demand_policy},[25,69])),
   limits:test({rules:[{...rule,maximum:25,above_percent:45}],condition:{op:'is_invalid',rule:0}},[26]),
   curve:test({rules:[curve]},[24]),
   branches:[23,23.99999,25,null].map(v=>demand(choice,[v])),
   unknown:test({condition:{op:'trend_above',minutes:10,rule:0}},[30,60]),
   midnight:[1439,0,9,10].map(i=>twinWindow(i,1380,10)),
   intervals:[0,59,60,61].map(i=>!!twinSlot({enabled:true,interval:{every_minutes:60,anchor_minute:60,duration_minutes:1}},i,false)),
   blocked:twinDay({...model,devices:[{...model.devices[2],max_daily_runtime_ms:1000}]},
    {scenario:'normal',start:0}).frames[780].outputs[0].reason
  };
 });
 assert.deepEqual(result.parse,[{temp:[22,26],tank:[]},{temp:[21.5,25.5],humidity:[45,65]},{humidity:[50,70]},{},
  {temp:[22,26],humidity:[50,70]},{humidity:[40,60],tank:[30]},{},{temp:[22,26],humidity:[45,65]},
  {temp:[22,26]},{tank:[20],humidity:[50,70]},{temp:[20,24],humidity:[47,67]},{temp:[-8,-4]},{temp:[24,28]},{temp:[22,26]}]);
 assert.equal(result.first,1000);
 assert.equal(result.minutes[1],840);
 assert.equal(Math.round(result.minutes[2]*60),3);
 assert.deepEqual(result.outage,['on','outage','outage','pause','pause','on']);
 assert.deepEqual(result.spike,[100,100]);
 assert(result.level.includes('low'));
 assert.deepEqual(result.lost,[{percent:25,reason:'missing'},'rule']);
 assert.deepEqual(result.policy,[[0,'conflict'],[50,'rule'],[50,'rule'],[90,'rule']]);
 assert.deepEqual(result.limits,[45,'limit']);
 assert.deepEqual(result.curve,[40,'rule']);
 assert.deepEqual(result.branches,[[30,'else'],[85,'then'],[85,'then'],[15,'missing']]);
 assert.deepEqual(result.unknown,[0,'unsupported']);
 assert.deepEqual(result.midnight,[true,true,true,false]);
 assert.deepEqual(result.intervals,[false,false,true,false]);
 assert.equal(result.blocked,'budget');
}
async function exercise(browser,width,lang){
 const page=await browser.newPage({viewport:{width,height:780},locale:lang==='de'?'de-DE':'en-US'});
 const errors=[];
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  if(route.request().url().split('#')[0]===url)return route.fulfill({contentType:'text/html',body:demo});
  errors.push(route.request().url());return route.abort();
 });
 await page.goto(url);
 await page.waitForFunction(()=>freshSetupStatus());
 await page.evaluate(lang=>{
  setUiLanguage(lang);
  const fetchDemo=window.fetch;
  window.writes=[];
  window.fetch=(url,options)=>{
   if(options?.method&&options.method!=='GET')writes.push(JSON.parse(options.body));
   return fetchDemo(url,options);
  };
 },lang);
 const fits=async selector=>{
  const dims=await page.locator(selector).evaluate(node=>[node.scrollWidth,node.clientWidth]);
  assert(dims[0]<=dims[1]+1,selector+' overflow at '+width+' · '+dims);
 };
 const click=selector=>page.click(selector);
 const read=selector=>page.locator(selector).innerText();
 await calculations(page);
 const refused=await page.evaluate(()=>{
  const before=dashboardCardLayout(),orig=Storage.prototype.setItem;
  try{
   return [goalStorageKey(),dashboardCardsStorageKey(state.cube_id)].map(key=>{
    Storage.prototype.setItem=function(name,value){
     if(name===key)throw new Error('test full');
     return orig.call(this,name,value);
    };
    return [saveGoalSetup([{id:'temp',source:state.devices[1].source,min:20,max:24}]),
     readGoalWatch().length,JSON.stringify(before)===JSON.stringify(dashboardCardLayout())];
   });
  }finally{Storage.prototype.setItem=orig;}
 });
 assert.deepEqual(refused,[['noStorage',0,true],['noStorage',0,true]]);
 await click('#view-overview [data-goal]');
 await fits('#goalSetup');
 await page.fill('#goalText','xxx');await click('#goalNext');
 assert(await page.isVisible('#goalSetup [role=alert]'));
 await click('#goalSample1');
 await fits('#goalSetup');
 await page.fill('#goal_temp_min','26');await click('#goalReview');
 assert(await page.isVisible('#goalSetup [role=alert]'));
 await click('#goalBack');await click('#goalSample0');
 await page.selectOption('#goalFan','FAN2');await page.selectOption('#goalPump','OUT5_1');
 await click('#goalReview');await fits('#goalSetup');
 await click('#goalApply');
 assert(await page.isVisible('#goalSetup [role=alert]'));
 await click('#goalSimulate');
 assert.equal(await page.inputValue('#twinPlant'),'own');
 await fits('#digitalTwin');
 assert.match(await read('.twin-scene'),/FAN2/);
 await page.selectOption('#twinScenario','heat');
 assert.match(await read('.twin-scene'),/100 %/);
 await click('#twinPlay');await page.waitForFunction(()=>Number(el('twinSeek').value)>540);
 await click('#twinPlay');await click('#twinReset');await click('#twinStep');
 assert.equal(await page.inputValue('#twinSeek'),'15');
 await page.selectOption('#twinPlant','example');
 for(const mode of ['humid','tank','sensor','power']){
  await page.selectOption('#twinScenario',mode);await fits('#digitalTwin');
 }
 assert.equal(await page.locator('.twin-scene').getAttribute('data-power'),'outage');
 await click('#twinStep');await click('#twinStep');
 assert.equal(await page.locator('.twin-scene').getAttribute('data-power'),'pause');
 await page.selectOption('#twinRelease','yes');
 await click('#twinStep');await click('#twinStep');
 assert.equal(await page.locator('.twin-scene').getAttribute('data-power'),'on');
 await page.keyboard.press('Escape');
 await page.waitForSelector('#digitalTwin',{state:'detached'});
 assert.deepEqual(await page.evaluate(()=>[writes.length,equipmentDirty,readGoalWatch().length]),[0,false,0]);
 await page.check('#goalWiring');
 await page.evaluate(()=>{previewState.equipment_revision++;return refresh();});
 await click('#goalApply');assert(await page.isVisible('#goalSetup [role=alert]'));
 await click('#goalBack');await click('#goalReview');await page.check('#goalWiring');
 await click('#goalApply');await page.waitForSelector('#goalSetup',{state:'detached'});
 const payload=await page.evaluate(()=>equipmentPayload());
 assert.equal(payload.expected_revision,1);assert.equal(payload.start_plans,false);
 assert.equal(payload.fan_ports[0].enabled,false);
 assert.equal(payload.fan_ports[1].automation.rules[0].target,24);
 assert.equal(payload.equipment[0].mode,'manual');assert.equal(payload.equipment[0].voltage,5);
 assert.equal(payload.equipment[0].max_runtime_ms,1000);
 assert.equal(payload.equipment[0].max_daily_runtime_ms,10000);
 assert.deepEqual(await page.evaluate(()=>[writes.length,equipmentDirty,readGoalWatch().length]),[0,true,2]);
 await click('#saveEquipment');
 await page.waitForFunction(()=>!equipmentDirty&&state.equipment_revision===2);
 assert.deepEqual(await page.evaluate(()=>[writes.map(w=>w.cmd),state.rest_mode.enabled]),[['configure_equipment'],true]);
 await click('#nav-overview');
 assert(await page.isVisible('#goalWatch'));await fits('#goalWatch');
 const expired=await page.evaluate(()=>{
  const receipt=setupReceivedAt;
  setupReceivedAt=performance.now()-setupFreshMs-500;updateOnboarding();
  const result=[el('goalStatus').textContent,el('goalCalibrate').disabled];
  setupReceivedAt=receipt;updateOnboarding();
  return result;
 });
 assert.match(expired[0],/Messwert fehlt|No recent reading/);assert(expired[1]);
 await click('#view-overview [data-goal]');await click('#goalSample0');
 assert.equal(await page.locator('#goalFan option[value=FAN2],#goalPump option[value=OUT5_1]').count(),0);
 await click('#goalSetupClose');
 await click('#view-overview [data-twin]');assert.equal(await page.inputValue('#twinPlant'),'own');
 await click('#digitalTwinClose');
 await page.evaluate(()=>{
  const extra=structuredClone(previewState.devices.find(d=>d.type==='SHT4x'));
  extra.channel=4;extra.source=extra.source.replace('@ch3','@ch4');
  previewState.devices.push(extra);return refresh();
 });
 await click('#view-overview [data-goal]');await click('#goalSample0');
 assert.equal(await page.inputValue('#goalSource_temp'),'');
 await click('#goalReview');assert(await page.isVisible('#goalSetup [role=alert]'));
 await page.selectOption('#goalSource_temp',{index:1});await click('#goalReview');
 await page.evaluate(()=>{previewState.devices=previewState.devices.filter(d=>d.channel!==3);return refresh();});
 await click('#goalBack');assert.equal(await page.inputValue('#goalSource_temp'),'');
 await click('#goalSetupClose');
 await page.evaluate(()=>{previewState.devices=[];return refresh();});
 await click('#view-overview [data-goal]');await click('#goalSample0');
 assert(await page.isVisible('#goalRetry'));assert.equal(await page.locator('#goalReview').count(),0);
 await click('#goalSetupClose');
 await page.check('#previewPressure');
 await page.waitForFunction(()=>state.free_heap<50000);
 await click('#previewMonitorOpen');
 await page.waitForSelector('#systemMonitorBody .monitor-notices');
 assert.match(await page.innerText('#systemMonitor'),/Simulierte Systemwerte.*hohe Last/);
 await page.uncheck('#previewPressure');
 await page.waitForFunction(()=>state.free_heap>180000);
 assert.equal(await page.locator('#systemMonitorBody .monitor-notices').count(),0);
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch(args['--browser']?{executablePath:args['--browser']}:{});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']])await exercise(browser,width,lang);
  console.log('Local goals, manual pump, reviewed assignments, failure scenarios and 24-hour simulation passed');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
