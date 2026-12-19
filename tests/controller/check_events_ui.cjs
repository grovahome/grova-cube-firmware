// Browser workflow acceptance against production HTML, with no hardware access.
const fs=require('fs'),assert=require('assert');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
(async()=>{
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),packets=[],errors=[];
 d.devices=[{type:'SHT4x',source:'SHT4x@ch0/0x44',channel:0,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:26},{id:'climate.humidity_pct',unit:'%',valid:true,value:70}]},{type:'SHT4x',source:'SHT4x@ch1/0x44',channel:1,address:68,signals:[{id:'climate.temperature_c',unit:'C',valid:true,value:27},{id:'climate.humidity_pct',unit:'%',valid:true,value:75}]}];
 d.epoch_s=Date.UTC(2026,10,13,8,0)/1000;d.time_synced=true;d.schedule_timezone='Europe/Berlin';
 const html=fs.readFileSync('src/controller/page.h','utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1100,height:950}});page.on('pageerror',e=>{errors.push(e.message);console.error('Page:',e.message);});
  const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
  await page.route('http://grova.test/**',async route=>{
   const req=route.request();if(req.url().endsWith('/api/v1/status?compression=deflate'))return route.fulfill({json:d});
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
  await page.click('#nav-history');
  assert.equal(await page.locator('#eventList').evaluate(list=>list.childNodes.length),0);
  d.event_log={volatile:true,capacity:64,count:4,total:70,overwritten:66,events:[
   {sequence:70,type:'ABOVE_MAXIMUM',category:'automation',severity:'warning',limit:25,epoch_s:d.epoch_s,uptime_ms:9000,device:'FAN1',name:'Klima <script>bad</script>',priority:1,source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',unit:'C',value:26.5},
   {sequence:69,type:'FALLBACK_REQUIRED',category:'automation',severity:'warning',epoch_s:null,uptime_ms:8000,device:'FAN1',name:'Klima',percent:35,value:null},
   {sequence:68,type:'BOOT',category:'system',severity:'warning',reset_reason:'TASK_WATCHDOG',epoch_s:null,uptime_ms:0,value:null},
   {sequence:67,type:'CONFIGURATION_SAVED',category:'configuration',severity:'info',epoch_s:null,uptime_ms:0,value:null}
  ]};
  await refreshFixture();
  assert.equal(await page.locator('#eventList').evaluate(list=>list.childNodes.length),0);
  await page.locator('#eventHistory > summary').click();
  await page.waitForFunction(()=>document.querySelector('#eventList').childElementCount===4);
  await page.click('#nav-overview');
  assert.equal(await page.locator('#eventList').evaluate(list=>list.childNodes.length),0);
  await refreshFixture();
  await page.click('#nav-history');
  assert.equal(await page.locator('#eventList>div').count(),4);const text=await page.locator('#eventList').innerText();assert(text.includes('Grenze: 25 °C'));assert(text.includes('Task-Watchdog'));assert(text.includes('26,5 °C')&&text.includes('Uhrzeit unbekannt')&&text.includes('Ersatzverhalten erforderlich'));assert(text.includes('<script>bad</script>'));assert.equal(await page.locator('#eventList script').count(),0);assert((await page.locator('#eventMeta').innerText()).includes('66 ältere'));
  const selection=await page.evaluate(()=>{
   const event={type:'SOURCE_CHANGED',selection_reason:'below_quorum',primary_quality:'unknown_sample_time'};
   return ['de','en'].map(id=>eventText(event,eventLanguages[id]));
  });
  assert.match(selection[0],/Zu wenige gültige Quellen.*Messzeitpunkt unbekannt/);
  assert.match(selection[1],/Too few valid sources.*Unknown sample time/);
  const language=page.locator('#eventLanguage');
  const switchEvents=lang=>page.evaluate(value=>setEventLanguage(value,true),lang);
  const preview=page.locator('#nextAction');
  const next={name:'<Pumpe>',minute:65,tomorrow:false,days_ahead:0,pulse:true,variable:false,percent:100};
  const showNext=entry=>page.evaluate(next_action=>{
   renderNextAction({rest_mode:{enabled:false},schedule_run_enabled:true,time_synced:true,next_action});
   return el('nextAction').textContent;
  },entry);
  for(const bad of [{pulse:false,percent:null},{minute:1440},{pulse:true,percent:0},{tomorrow:true},
    {variable:true},{days_ahead:-1},{name:42}])
   assert.equal(await showNext({...next,...bad}),'Nächste Aktion nicht prüfbar.');
  assert.equal(await showNext(next),'Heute 01:05 · <Pumpe> · Impuls');
  await refreshFixture();
  assert(await page.evaluate(()=>['types','signals','resets'].every(table=>
   JSON.stringify(Object.keys(eventLanguages.de[table]).sort())===JSON.stringify(Object.keys(eventLanguages.en[table]).sort()))));
  await switchEvents('en');
  assert.equal(await page.locator('#eventHistory').getAttribute('lang'),'en');
  assert.equal(await page.locator('#warningPanel').getAttribute('lang'),'en');
  assert.equal(await page.locator('header').getAttribute('lang'),'en');
  assert.equal(await page.locator('#lockState').innerText(),'Outputs paused');
  assert.equal(await preview.textContent(),'Schedules paused.');
  assert.equal(await preview.locator('..').getAttribute('aria-label'),'Next scheduled action');
  assert.equal(await showNext({...next,tomorrow:true,days_ahead:1}),'Tomorrow 01:05 · <Pumpe> · Pulse');
  assert.equal(await showNext({...next,pulse:false,days_ahead:2,variable:true,percent:40}),
   'Day after tomorrow 01:05 · <Pumpe> · 40 %');
  assert.equal(await showNext({...next,pulse:false,percent:0}),'Today 01:05 · <Pumpe> · Off');
  assert.equal(await preview.locator('*').count(),0);
  await page.evaluate(()=>renderOperationStatus('checking'));
  assert.equal(await preview.textContent(),'Checking controller status …');
  await refreshFixture();
  await page.click('#nav-settings');
  assert.equal(await page.locator('#rest').innerText(),'Resume operation');
  assert(await page.evaluate(()=>Object.values(operationLabels).every(pair=>pair.length===2&&pair.every(Boolean))));
  await page.locator('#rest').click();
  const review=page.getByRole('dialog',{name:'Resume operation?'});
  assert(await review.isVisible());
  assert.match(await page.locator('#resumeDescription').innerText(),/manual control/);
  const pins=()=>page.evaluate(()=>[el('resumeDialog').dataset.revision,el('resumeDialog').dataset.bootSession]);
  const opening=await pins();
  await page.evaluate(()=>setEventLanguage('de'));
  assert.deepEqual(await pins(),opening);
  assert(await page.locator('#resumeDialog [value="cancel"]').evaluate(button=>button===document.activeElement));
  await page.evaluate(()=>setEventLanguage('en'));
  await page.evaluate(()=>showOffline());
  assert(await page.locator('#confirmResume').isDisabled());
  assert.equal(await page.locator('#resumeDescription').innerText(),'Output state unknown');
  await page.keyboard.press('Escape');
  await refreshFixture();
  d.pause_save_failed=true;await refreshFixture();
  assert.match(await page.locator('#lockHelp').innerText(),/could not be fully saved/);
  assert.equal(await page.locator('#rest').innerText(),'Save pause again');
  d.pause_save_failed=false;await refreshFixture();
  await page.click('#nav-history');
  assert.equal(await page.locator('#downloadEvents').innerText(),'Download log');
  assert.equal(await page.locator('#eventCategory option:checked').innerText(),'All categories');
  assert.equal(await page.locator('#view-history h2').innerText(),'Verlauf');
  const english=await page.locator('#eventList').innerText();
  for(const text of ['Warning · Above maximum','26.5 °C','Limit: 25 °C','Time unknown','Task watchdog','66 older entries replaced']){
   assert((english+' '+await page.locator('#eventMeta').innerText()).includes(text),text);
  }
  assert.equal(await page.locator('#eventList script').count(),0);
  assert.equal(await page.evaluate(()=>eventText({type:'NEW_EVENT',reset_reason:'NEW_RESET'},eventLanguages.en)),
   'NEW_EVENT · Unknown (NEW_RESET)');
  await page.reload();
  await page.waitForFunction(()=>state?.event_log?.count===4);
  assert.equal(await language.inputValue(),'en');
  await page.click('#nav-history');
  if(!await page.locator('#eventHistory').evaluate(panel=>panel.open))await page.locator('#eventHistory > summary').click();
  await page.getByRole('checkbox',{name:'Warnings only'}).check();
  await switchEvents('de');
  const warningsOnly=page.getByRole('checkbox',{name:'Nur Warnungen'});
  assert(await warningsOnly.isChecked());
  await warningsOnly.uncheck();
  await warningsOnly.focus();
  await page.keyboard.press('Space');
  assert.equal(await page.locator('#eventList>div').count(),3);
  assert.match(await page.locator('#eventList').innerText(),/Warnung · Maximum überschritten/);
  assert.doesNotMatch(await page.locator('#eventList').innerText(),/Geräte und Regeln gespeichert/);
  assert.match(await page.locator('#eventMeta').innerText(),/3 Warnungen · 4 Einträge/);
  await refreshFixture();assert.equal(await page.locator('#eventHistory').getAttribute('open'),'');
  assert.equal(await warningsOnly.evaluate(input=>input===document.activeElement),true);
  const downloadPromise=page.waitForEvent('download');await page.locator('#downloadEvents').click();const download=await downloadPromise;const saved=JSON.parse(fs.readFileSync(await download.path(),'utf8'));assert.equal(saved.capacity,64);assert.equal(saved.volatile,true);assert.equal(saved.events[0].sequence,70);assert.equal(saved.events[2].reset_reason,'TASK_WATCHDOG');assert.equal(saved.events[3].severity,'info');assert.equal(saved.cube_id,d.cube_id);assert.equal(saved.connection_live,true);
  assert.equal(saved.events[3].category,'configuration');
  const category=page.locator('#eventCategory');
  await category.selectOption('configuration');
  assert.match(await page.locator('#eventList').innerText(),/Keine Ereignisse im ausgewählten Bereich/);
  await warningsOnly.uncheck();
  assert.equal(await page.locator('#eventList>div').count(),1);
  assert.match(await page.locator('#eventList').innerText(),/Geräte und Regeln gespeichert/);
  await category.selectOption('system');
  assert.equal(await page.locator('#eventList>div').count(),1);
  assert.match(await page.locator('#eventList').innerText(),/Task-Watchdog/);
  await category.selectOption('all');
  await warningsOnly.check();
  d.event_log.events.unshift(...['OVERRIDE_ENDED','OVERRIDE_ACTIVE'].map((type,index)=>({
    sequence:72-index,type,category:'operation',severity:'info',uptime_ms:9000-index,device:'dev1'
  })));
  await category.selectOption('operation');
  await warningsOnly.uncheck();
  await refreshFixture();
  const overrides=await page.locator('#eventList').innerText();
  assert.match(overrides,/Lokaler Handbetrieb übernommen/);
  assert.match(overrides,/Lokaler Handbetrieb beendet/);
  await category.selectOption('all');
  await warningsOnly.check();
  // New RAM session replaces old entries, no local resurrection after a reboot.
  d.event_log={volatile:true,capacity:64,count:1,total:1,overwritten:0,events:[{sequence:1,type:'BOOT',category:'system',severity:'info',reset_reason:'POWER_ON',epoch_s:d.epoch_s+10,uptime_ms:0,value:null}]};
  await refreshFixture();
  assert.match(await page.locator('#eventList').innerText(),/Keine Warnungen/);
  await warningsOnly.uncheck();
  assert.equal(await page.locator('#eventList>div').count(),1);
  assert(!(await page.locator('#eventList').innerText()).includes('Klima'));
  await page.evaluate(()=>showOffline());assert((await page.locator('#eventMeta').innerText()).includes('Letzter empfangener'));assert.equal(packets.length,0);
  await switchEvents('en');
  assert.match(await page.locator('#eventMeta').innerText(),/Board offline/);
  assert.equal(await preview.textContent(),'Controller unavailable.');
  assert.equal(await page.locator('#lockState').innerText(),'Output state unknown');
  assert(await page.locator('#rest').isDisabled());
  await refreshFixture();
  await page.click('#nav-settings');
  await page.locator('#rest').click();
  d.cube_id+='-other';await refreshFixture();
  assert.match(await page.locator('#resumeDescription').innerText(),/Core changed/);
  assert(await page.locator('#confirmResume').isDisabled());
  assert(await page.locator('#rest').isDisabled());
  await page.keyboard.press('Escape');
  assert.match(await page.locator('#coreChange').innerText(),/Commands are blocked/);
  await page.evaluate(()=>setEventLanguage('unsupported'));
  assert.equal(await language.inputValue(),'de');
  assert.equal(packets.length,0);
  for(const width of [390,768]){await page.setViewportSize({width,height:900});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));}
  assert.deepEqual(errors,[]);console.log('Event UI passed: bounded history display, escaped device text, unknown time, JSON download, reboot replacement, offline and mobile; no control writes');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
