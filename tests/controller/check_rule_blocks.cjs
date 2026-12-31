// Exercise the complete editor and explicit save on the production dashboard.
const fs=require('node:fs'),assert=require('node:assert/strict');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const html=require('./dashboard_source.cjs').loadDashboard();
 const state=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const source='SHT4x@ch0/0x44',temperature='climate.temperature_c',humidity='climate.humidity_pct';
 const distance='VL53L0X@ch1/0x29';
 state.devices=[
  {type:'SHT4x',source,channel:0,address:68,signals:[
   {id:temperature,unit:'C',valid:true,value:27},{id:humidity,unit:'%',valid:true,value:72}]},
  {type:'VL53L0X',source:distance,channel:1,address:41,signals:[{id:'distance.mm',unit:'mm',valid:true,value:120}]}
 ];
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 const writes=[],errors=[],previews=[];
 try{
  const page=await browser.newPage({viewport:{width:1100,height:1000},hasTouch:true});
  page.on('pageerror',error=>{errors.push(error.message);console.error(error.message);});
  const refresh=require('./refresh_fixture.cjs').bind(null,page);
  await page.route('http://grova.test/**',async route=>{
   const request=route.request(),url=request.url();
   if(url.includes('/api/v1/status'))return route.fulfill({json:state});
   if(url.endsWith('/api/v1/automation/preview')){
    const draft=request.postDataJSON();previews.push(draft);
    return route.fulfill({json:{simulation:true,slot:draft.slot,equipment_revision:state.equipment_revision,
     automation_status:{reason:'BRANCH_THEN',demand_percent:80,winning_rule:-1,condition_result:'TRUE'}}});
   }
   if(request.method()==='POST'){
    const payload=request.postDataJSON();writes.push(payload);
    if(payload.cmd==='configure_equipment'){
     assert.equal(payload.expected_revision,state.equipment_revision);
     state.fan_ports=payload.fan_ports;state.equipment=payload.equipment;state.equipment_revision++;
    }
    return route.fulfill({json:{ok:true}});
   }
   return route.fulfill({contentType:'text/html',body:html});
  });
  const $=selector=>page.locator(selector);
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment&&!equipmentSaving);
  const next=()=>$('#wizardNext').click();
  await page.goto('http://grova.test/');
  await page.waitForSelector('#port_FAN1_active',{state:'attached'});
  await idle();
  await page.evaluate(()=>startWizard('FAN1'));
  await $('#port_FAN1_mode').selectOption('automatic');
  await next();
  await $('#port_FAN1_sensor_fields .block-switch').click();
  const panel=$('#port_FAN1_blocks'),rows=panel.locator('.block-input');
  const first=rows.first(),second=rows.nth(1);
  const result=()=>panel.locator('.block-result output').innerText();
  await first.locator('.block-value').fill('26');
  await panel.locator('.block-add').click();
  await second.locator('.block-value').fill('70');
  await panel.locator('.block-otherwise').fill('30');
  await panel.locator('.block-fallback').fill('5');
  assert.equal(await result(),'Dann · 80 %');
  await first.locator('.block-test').fill('26.00001');
  assert.equal(await result(),'Sonst · 30 %'); // Within the controller's comparison tolerance.
  await first.locator('.block-test').fill('26');
  assert.equal(await result(),'Sonst · 30 %');
  await first.locator('.block-op').selectOption('ge');
  assert.equal(await result(),'Dann · 80 %');
  await first.locator('.block-op').selectOption('gt');
  await panel.locator('.block-join').selectOption('or');
  assert.equal(await result(),'Dann · 80 %');
  await panel.locator('.block-reset').click();
  state.devices[0].signals[1].valid=false;
  await refresh();
  assert.equal(await result(),'Bei Sensorausfall · 5 %'); // Missing takes priority even for OR.
  state.devices[0].signals[1].valid=true;
  await refresh();
  assert.equal(await result(),'Dann · 80 %');
  assert.equal(await page.evaluate(()=>{
   setupStatus(false);
   return document.querySelector('#port_FAN1_blocks output').innerText;
  }),'Bei Sensorausfall · 5 %');
  await refresh();
  assert.equal(await result(),'Dann · 80 %');
  await second.locator('.block-source').selectOption(source+'|'+temperature);
  await second.locator('.block-value').fill('26');
  assert.match(await panel.locator('.block-conflict').innerText(),/Doppelte/);
  await second.locator('.block-op').selectOption('le');
  assert.match(await panel.locator('.block-conflict').innerText(),/Sonst/);
  await panel.locator('.block-join').selectOption('and');
  await next();
  assert.match(await $('#wizardError').innerText(),/Widerspruch/);
  assert.equal(writes.length,0);
  await second.locator('.block-value').fill('36');
  await second.locator('.block-test').fill('27');
  assert.equal(await first.locator('.block-test').inputValue(),'27');
  await panel.locator('.block-reset').click();
  await second.locator('.block-source').selectOption(distance+'|distance.mm');
  await second.locator('.block-value').fill('20');
  assert.match(await second.locator('.block-verdict').innerText(),/30 – 2.000 mm/);
  assert.equal(await panel.locator('.block-result').isVisible(),false);
  await second.locator('.block-source').selectOption(source+'|'+humidity);
  await second.locator('.block-value').fill('70');
  await second.locator('.block-op').selectOption('gt');
  await page.evaluate(()=>setUiLanguage('en'));
  assert.equal(await result(),'Then · 80 %');
  assert.match(await panel.innerText(),/Test value/);
  await page.setViewportSize({width:320,height:780});
  assert.equal(await panel.evaluate(n=>n.scrollWidth<=n.clientWidth+1),true);
  await page.setViewportSize({width:1100,height:1000});
  await page.evaluate(()=>setUiLanguage('de'));
  await first.locator('.block-grip').press('ArrowDown');
  assert.equal(await first.locator('.block-source').inputValue(),source+'|'+humidity);
  await second.locator('.block-grip').dragTo(first.locator('.block-grip'));
  assert.equal(await first.locator('.block-source').inputValue(),source+'|'+temperature);
  await first.locator('.block-test').fill('22');
  assert.equal(await result(),'Sonst · 30 %');
  await next();
  assert.match(await $('#wizardReview').innerText(),/Dann 80 % · Sonst 30 %/);
  assert.equal(await $('#draftConditions').count(),0);
  await $('#wizardReview').getByRole('button',{name:'Entwurf simulieren'}).click();
  await page.waitForFunction(()=>document.querySelector('#wizardReview .rule-preview')?.textContent.includes('80 %'));
  assert.equal(previews.length,1);
  assert(!('test_readings' in previews[0]));
  assert.equal(writes.length,0);
  await $('#wizardBack').click();
  assert.equal(await first.locator('.block-test').inputValue(),'22');
  await next();
  await next();
  await idle();
  assert.deepEqual(writes.map(item=>item.cmd),['configure_equipment']);
  assert.equal(writes[0].start_plans,false);
  const saved=writes[0].fan_ports[0].automation;
  assert.deepEqual(saved,previews[0].configuration.fan_ports[0].automation);
  assert.equal(saved.demand_policy,'branches');
  assert.equal(saved.then_percent,80);assert.equal(saved.else_percent,30);assert.equal(saved.fallback_percent,5);
  assert.deepEqual(saved.condition,{op:'and',args:[{op:'gt',rule:0,right_target_rule:0},{op:'gt',rule:1,right_target_rule:1}]});
  assert.deepEqual(saved.rules.map(r=>[r.signal,r.target]),[[temperature,26],[humidity,70]]);
  await page.evaluate(()=>startWizard('FAN1'));
  await next();await next();
  assert.equal(await panel.isVisible(),true);
  assert.equal(await first.locator('.block-test').inputValue(),'');
  assert.equal(await result(),'Dann · 80 %');
  await $('#wizardCancel').click();
  const draft={join:'or',blocks:[{source:distance,signal:'distance.mm',op:'le',value:150}],
   thenPercent:40,elsePercent:0,fallbackPercent:0};
  assert(await page.evaluate(data=>openRuleBlocks('FAN2',data),draft));
  assert.equal(await $('#port_FAN2_blocks output').innerText(),'Dann · 40 %');
  assert.deepEqual(await page.evaluate(()=>equipmentPayload().fan_ports[1].automation.condition),
   {op:'le',rule:0,right_target_rule:0});
  await $('#wizardCancel').click();
  // Switched outputs can request only on/off. A timed pump retains the pulse editor.
  await page.evaluate(()=>startWizard('OUT12_1'));
  await $('#port_OUT12_1_profile').selectOption('switch');
  await next();
  await $('#port_OUT12_1_mode').selectOption('automatic');
  await next();
  await $('#port_OUT12_1_sensor_fields .block-switch').click();
  const digital=$('#port_OUT12_1_blocks');
  assert.deepEqual(await digital.locator('.block-then option').evaluateAll(nodes=>nodes.map(item=>item.value)),['0','100']);
  await digital.locator('.block-otherwise').selectOption('100');
  assert.match(await digital.locator('.block-conflict').innerText(),/gleich/);
  await digital.locator('.block-then').selectOption('0');
  assert.equal(await page.evaluate(()=>equipmentPayload().equipment[0].automation.else_percent),100);
  await $('#wizardCancel').click();
  await page.evaluate(()=>startWizard('OUT5_1'));
  await $('#port_OUT5_1_profile').selectOption('pump');
  assert.equal(await $('#port_OUT5_1_sensor_fields .block-switch').count(),0);
  assert.equal(writes.length,1);
  assert.deepEqual(errors,[]);
  console.log('Rule blocks, live simulation, conflicts, keyboard, drag, DE/EN, review and paused save passed');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
