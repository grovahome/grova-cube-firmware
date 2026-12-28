// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.fan1.commanded_usage_since_boot={on_ms:65000,starts:3};
 delete d.fan2.commanded_usage_since_boot;
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26}]}];
 d.schedule_changes={FAN1:{minute:600,days_ahead:0,percent:0}};
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 const html = require('./dashboard_source.cjs').loadDashboard();
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950}});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  let offline=false;
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();if(req.url().endsWith('/api/v1/status?compression=deflate'))return offline?route.abort():route.fulfill({json:d});
   if(req.url().endsWith('/api/v1/control')){
    const p=req.postDataJSON();packets.push(p);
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
  const idle=()=>page.waitForFunction(()=>!busy&&!statusBusy&&!pendingEquipment);
  await page.goto('http://grova.test/');await page.waitForSelector('#port_OUT12_1_active',{state:'attached'});await idle();
  const manage=async id=>{await page.locator('#nav-manage').click();if(!await page.locator('#connectorSelect').isVisible())await page.locator('#bulkEquipment').click();await page.locator('#connectorSelect').selectOption(id);};
  const save=async()=>{await page.locator('#saveEquipment').click();await idle();};
  const language=async lang=>{
   await page.click('#nav-settings');await page.selectOption('#uiLanguage',lang);
   await page.click('#nav-overview');await idle();
  };
  const overview=async()=>{await page.locator('#nav-overview').click();await idle();const closed=page.locator('.device-row:not([open])>summary');while(await closed.count())await closed.first().click();};
  await manage('FAN1');await page.locator('#port_FAN1_active').check();
  await page.locator('#port_FAN1_name').fill('Umluft');
  await page.locator('#port_FAN1_mode').selectOption('scheduled');
  const slots=page.locator('#port_FAN1_plan_slots .plan-slot');
  await slots.nth(0).locator('.plan-start').fill('08:00');await slots.nth(0).locator('.plan-end').fill('10:00');await slots.nth(0).locator('.plan-percent').fill('35');
  await page.locator('#port_FAN1_plan_add').click();await slots.nth(1).locator('.plan-start').fill('12:00');await slots.nth(1).locator('.plan-end').fill('13:00');await slots.nth(1).locator('.plan-percent').fill('60');
  await save();assert.equal(d.fan_ports[0].mode,'scheduled');assert.equal(d.fan_ports[0].plan.slots.length,2);assert.equal(d.rest_mode.enabled,true);
  await overview();assert.match(await page.locator('#fanUsage1').innerText(),/PWM seit Neustart.*1 min.*3 Starts/);assert((await page.locator('#fanCard1').innerText()).includes('35 %'));assert((await page.locator('#fan1_next').innerText()).includes('10:00'));assert.equal(await page.locator('#fanvalue1').count(),0);
  const scheduledPackets=packets.length;
  await language('en');
  assert.match(await page.locator('#fanUsage1').innerText(),/PWM since restart.*1 min.*3 starts/);
  assert.match(await page.locator('#fan1_next').innerText(),/Next scheduled change.*10:00/);
  assert.match(await page.locator('#fanCard1').innerText(),/Daily.*08:00/);
  assert.equal(await page.locator('#fanCard1 h3').innerText(),'Umluft');
  assert.equal(await page.locator('#fanReason1').innerText(),'Operation paused');
  d.fan1.reason='OUTPUT TEST';
  await refreshFixture();
  assert.equal(await page.locator('#fanReason1').innerText(),'Output test active');
  await language('de');
  assert.equal(await page.locator('#fanReason1').innerText(),'Ausgangstest aktiv');
  d.fan1.tacho_fault=true;
  await refreshFixture();
  assert.match(await page.locator('#fanReason1').innerText(),/Drehzahlfehler/);
  d.fan1.tacho_fault=false;
  d.fan1.reason='REST OFF';
  await refreshFixture();
  assert.equal(await page.locator('#fanReason1').innerText(),'Betrieb pausiert');
  assert.equal(packets.length,scheduledPackets);
  await page.reload();await idle();await manage('FAN1');assert.equal(await slots.nth(1).locator('.plan-percent').inputValue(),'60');
  await page.locator('#port_FAN1_mode').selectOption('manual');await save();await overview();assert.equal(await page.locator('#fanvalue1').getAttribute('type'),'range');
  const manualPackets=packets.length,fanCard=page.locator('#fanCard1');
  await page.locator('#fanvalue1').fill('47');
  await language('en');
  assert.equal(await fanCard.getByRole('slider',{name:'Power / %'}).inputValue(),'47');
  assert(await fanCard.getByRole('button',{name:'Apply',exact:true}).isDisabled());
  assert(await fanCard.getByRole('button',{name:'Stop',exact:true}).isEnabled());
  await page.click('#nav-manage');
  assert.match(await page.locator('#deviceLinks').innerText(),/Umluft.*Manual.*Operation paused/s);
  await language('de');
  assert.equal(await page.locator('#fanvalue1').inputValue(),'47');
  offline=true;await idle();
  await page.evaluate(()=>pollStatus());
  await language('en');
  assert.equal(await page.locator('#fan1').innerText(),'Unknown');
  assert.equal(await page.locator('#fanReason1').innerText(),'Connection lost');
  assert(await fanCard.getByRole('button',{name:'Apply',exact:true}).isDisabled());
  assert(await page.locator('#fanUsage1').isHidden());
  offline=false;await refreshFixture();
  assert.match(await page.locator('#fanUsage1').innerText(),/PWM since restart/);
  assert.equal(await page.locator('#fanvalue1').inputValue(),'47');
  await language('de');
  assert.equal(packets.length,manualPackets);
  await page.locator('#rest').click();await page.locator('#confirmResume').click();await idle();await page.locator('#fanvalue1').fill('47');await page.locator('#fanCard1').getByRole('button',{name:'Übernehmen',exact:true}).click();await idle();assert.deepEqual(packets.at(-1),{cmd:'set_fan_manual',fan:1,percent:47,
   boot_session_id:d.boot_session_id,expected_revision:d.equipment_revision});
  for(const field of ['boot_session_id','equipment_revision']){
   const count=packets.length;
   await page.locator('#fanvalue1').fill('80');
   const oldApply=await fanCard.locator('[data-energize]').elementHandle();
   if(field==='boot_session_id')d.boot_session_id='0000000000000999';
   else d.equipment_revision++;
   d.fan1.target_pct=0;
   await refreshFixture();
   assert.equal(await page.locator('#fanvalue1').inputValue(),'0');
   await oldApply.evaluate(b=>b.click());await idle();
   assert.equal(packets.length,count);
   await oldApply.dispose();
  }
  await overview();
  await fanCard.getByRole('button',{name:'Stopp',exact:true}).click();
  await idle();
  assert.deepEqual(packets.at(-1),{cmd:'set_fan_manual',fan:1,percent:0});
  await manage('FAN1');await page.locator('#port_FAN1_mode').selectOption('automatic');await page.locator('#port_FAN1_sensor_add').click();assert.equal(await page.locator('#port_FAN1_plan_enabled').isVisible(),false);await save();await overview();assert.equal(await page.locator('#fanvalue1').count(),0);
  await page.click('#fanCard1 .saved-rules summary');
  assert((await page.locator('#fanCard1').innerText()).includes('Ziel 24'));
  await language('en');
  assert.match(await fanCard.locator('.rule-summary').innerText(),/temperature.*Target 24 °C/is);
  await language('de');
  // Either physical PWM connector can take either role.
  await manage('FAN2');await page.locator('#port_FAN2_active').check();await page.locator('#port_FAN2_mode').selectOption('scheduled');await page.locator('#port_FAN2_plan_slots .plan-percent').fill('55');await save();assert.equal(d.fan_ports[1].plan.slots[0].percent,55);assert.equal(d.fan_ports[0].mode,'automatic');
  const virtualSource='virtual/000000000000/1';
  d.virtual_sensors.items.push({id:1,source:virtualSource,name:'Inside',signals:[
   {id:'climate.air_vpd_kpa',unit:'kPa',value:1.35,quality:'OK'}
  ]});
  await refreshFixture();
  // 0–10 V gets the same mode choice and a real slider; DC switches stay on/off.
  await manage('0_10V_OUT_1');await page.locator('#port_0_10V_OUT_1_active').check();await page.locator('#port_0_10V_OUT_1_profile').selectOption('fan_0_10v');await save();await overview();assert.equal(await page.locator('#dev1_percent').getAttribute('type'),'range');
  await manage('0_10V_OUT_1');await page.locator('#port_0_10V_OUT_1_mode').selectOption('automatic');await page.locator('#port_0_10V_OUT_1_sensor_add').click();
  const analogRule=page.locator('#port_0_10V_OUT_1_sensor_rules');
  const key=virtualSource+'|climate.air_vpd_kpa';
  await analogRule.locator('.rule-source').selectOption(key);
  await analogRule.locator('.rule-target').fill('1.2');
  await save();
  assert.equal(d.equipment[0].automation.rules[0].source,virtualSource);
  assert.equal(d.equipment[0].automation.rules[0].signal,'climate.air_vpd_kpa');
  await overview();
  assert.equal(await page.locator('#dev1_percent').count(),0);
  await page.click('#equipment .saved-rules summary');
  assert.match(await page.locator('#equipment').innerText(),/Ziel 1,2/);
  await language('en');
  assert.match(await page.locator('#equipment').innerText(),/Target 1\.2/);
  await language('de');
  await manage('0_10V_OUT_1');
  assert.equal(await analogRule.locator('.rule-source').inputValue(),key);
  await manage('OUT12_1');await page.locator('#port_OUT12_1_active').check();await page.locator('#port_OUT12_1_profile').selectOption('fan_switch');await page.locator('#port_OUT12_1_mode').selectOption('scheduled');assert.equal(await page.locator('#port_OUT12_1_plan_slots .plan-percent').count(),0);await save();
  await manage('FAN1');await page.locator('#port_FAN1_active').uncheck();await save();await overview();assert.equal(await page.locator('#fanCard1').count(),0);
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  const beforeReplay=packets.length;
  await require('./load_feedback.cjs')(page,d,refreshFixture,language);
  assert.equal(packets.length,beforeReplay);
  assert.deepEqual(errors,[]);console.log('Fan UI passed: roles, PWM, 0–10 V, switches, mobile layout and 57 recorded load observations in two languages');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
