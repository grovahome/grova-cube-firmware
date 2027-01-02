// A sensor move changes the physical source of existing rules only after a
// fresh read and confirmation. Removing a profile remains a separate command.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const temp='climate.temperature_c',rh='climate.humidity_pct',distance='distance.mm';
const sample=(id,value,unit)=>({id,unit,value,age_ms:50,quality:'OK',valid:true});
function device(type,channel,address,...signals){
 const hex=address.toString(16).toUpperCase().padStart(2,'0');
 return {type,channel,address,signals,source:type+'@ch'+channel+'/0x'+hex,valid:true,ready:true,age_ms:50};
}
const rule=(source,signal=temp,target=24)=>({source,signal,target,band:4,hysteresis:.5,delay_s:5,direction:'lower'});
async function exercise(browser,width,lang){
 const page=await browser.newPage({viewport:{width,height:812}}),errors=[],writes=[];
 page.setDefaultTimeout(6000);
 page.on('pageerror',err=>{errors.push(err.message);console.error(err.message);});
 await page.addInitScript(lang=>{localStorage.setItem('grova.uiLanguage',lang);window.setInterval=()=>0;},lang);
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const original=device('TMP102',0,72,sample(temp,21,'C'));
 const other=device('SHT4x',1,68,sample(temp,22,'C'),sample(rh,70,'%'));
 const target=device('MCP9808',2,24,sample(temp,23,'C'));
 const old=original.source,next=target.source;
 const invalid=device('TMP102',3,72,sample(temp,25,'F'));
 const held={...device('SHT4x',4,68,sample(temp,20,'C')),binding_required:true};
 const distanceProbe=device('VL53L0X',5,41,sample(distance,250,'mm'));
 const stale=device('TMP102',6,72,{...sample(temp,24,'C'),age_ms:10000});
 d.devices=[original,other,target,invalid,held,distanceProbe,stale];
 d.equipment_revision=4;
 const primary=rule(old);
 const reserve={...rule(other.source),source_policy:{signal:temp,sources:[other.source,old],quorum:1,max_spread:4}};
 const active={enabled:true,mode:'automatic',name:'Ventilator',automation:{rules:[primary,reserve],fallback_percent:20,
  demand_policy:'priority',condition:{op:'is_valid',rule:0}}};
 Object.assign(d.fan_ports[0],active);
 Object.assign(d.fan_ports[1],{enabled:true,mode:'manual',name:'Backup',automation:{fallback_percent:0,rules:[rule(old)]}});
 const originalRules=structuredClone(d.fan_ports);
 const named={name:'Raum A',id:1,source:'virtual/1',temperature_source:old,humidity_source:other.source,
  air_vpd_kpa:1.2,quality:'OK',signals:[],in_use:false};
 d.virtual_sensors.items=[named];
 Object.assign(d.virtual_climate,{input_mode:'fixed',temperature_source:old,humidity_source:other.source});
 let role='admin';
 const profile={version:1,model:'TMP102',protocol:'tmp102',address:72,signal:temp};
 await page.route('**/*',route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  const reply=json=>route.fulfill({json});
  if(req.method()==='POST'){
   const payload=req.postDataJSON();
   writes.push(payload);
   if(path!=='/api/v1/control'||payload.cmd!=='configure_equipment')return reply({ok:false});
   d.equipment_revision++;d.fan_ports=structuredClone(payload.fan_ports);
   return reply({ok:true});
  }
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:{'X-GROVA-Role':role}});
  if(path==='/api/v1/history')return reply({samples:[],series:[]});
  if(path==='/api/v1/sensors/descriptors')return reply({
   version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,
   i2c_drivers:[{model:'VL53L0X',address:41,signals:[distance]}],items:[],
   sensor_profiles:{revision:1,capacity:4,ready:true,items:[{source:old,channel:0,profile}]}});
  return route.fulfill({status:404,json:{}});
 });
 const dialog=page.locator('#sensorReplacement'),targetPicker=page.locator('#replacementTarget0');
 const check=page.locator('#replacementCheck0'),save=page.locator('#replacementApply0');
 const open=async(source=old)=>{
  await page.click('#nav-sensors');
  const toggle=page.locator('#sensorList article[data-sensor-source="'+source+'"] .sensor-settings-toggle');
  if(await toggle.getAttribute('aria-expanded')==='false')await toggle.click();
  await page.click('#sensorList [data-replace-source="'+source+'"]');
  await dialog.waitFor();
 };
 const fit=async()=>assert(await dialog.evaluate(n=>n.scrollWidth<=n.clientWidth+1&&document.documentElement.scrollWidth<=innerWidth+1));
 const close=()=>page.click('#sensorReplacementClose');
 const verify=async()=>{await check.click();await save.waitFor();};
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 await page.click('#nav-sensors');await page.click('#openDriverWizard');await page.click('#profileManage');
 await page.click('[data-profile-remove="'+old+'"]');
 const impact=page.locator('#profileChoices');
 assert.match(await impact.innerText(),/Ventilator/);assert.match(await impact.innerText(),/Backup/);
 assert.match(await impact.innerText(),/Raum A/);
 assert(await page.locator('#profileConfirmRemove').isHidden());
 await page.evaluate(()=>runSensorProfile('remove'));
 await impact.locator('[data-replace-source]').click();
 await fit();assert.match(await dialog.innerText(),/21 °C → 23 °C/);
 assert.deepEqual(await targetPicker.locator('option').evaluateAll(opts=>opts.map(o=>o.value)),['',next]);
 const de=lang==='de';
 const help=dialog.locator('[data-replace-group="rules"] .replacement-help');
 const issue=source=>help.locator('[data-rejected-source="'+source+'"]');
 assert.equal(await help.evaluate(n=>n.open),false);
 await help.locator('summary').click();await fit();
 assert.match(await issue(invalid.source).innerText(),de?/Einheit.*°C/:/unit.*°C/);
 assert.match(await issue(held.source).innerText(),de?/Bestätige den Wechsel/:/Confirm the switch/);
 assert.match(await issue(stale.source).innerText(),de?/veraltet.*10 s/:/stale.*10 s/);
 assert.match(await issue(distanceProbe.source).innerText(),de?/Temperatur/:/Temperature/);
 assert.match(await issue(other.source).innerText(),de?/Hauptquelle/:/primary source/);
 assert.equal(await issue(next).count(),0);
 await help.locator('summary').click();
 await verify();await fit();
 // A held or expired target revokes approval. A fresh reading needs a new check.
 target.binding_required=true;await refresh(page);
 assert(await save.isHidden());assert(await check.isDisabled());
 assert.equal(await help.evaluate(n=>n.open),true);
 assert.match(await issue(next).innerText(),de?/Bestätige den Wechsel/:/Confirm the switch/);
 target.binding_required=false;await refresh(page);assert(await save.isHidden());
 assert.equal(await issue(next).count(),0);
 await verify();
 d.equipment_revision++;await refresh(page);
 assert(await save.isHidden());assert(await check.isDisabled());await close();
 d.rest_mode.enabled=false;await refresh(page);await open();
 assert(await check.isDisabled());await close();
 d.rest_mode.enabled=true;await refresh(page);await open();
 await verify();
 role='viewer';await refresh(page);assert(await save.isHidden());await close();
 assert.equal(await page.locator('#sensorList [data-replace-source]').count(),0);
 role='admin';await refresh(page);await open();await verify();
 d.boot_session_id='abcdefab01234567';await refresh(page);
 assert(await save.isHidden());await close();
 await open();await verify();assert.deepEqual(writes,[]);
 await save.click();
 await page.waitForFunction(()=>!busy&&!pendingEquipment);
 assert.equal(writes.length,1);
 const request=writes[0];
 assert.equal(request.expected_revision,5);
 assert.equal(request.boot_session_id,d.boot_session_id);assert.equal(request.pause_before_save,true);
 assert.equal(request.start_plans,false);
 const expected=JSON.parse(JSON.stringify(originalRules).replaceAll(old,next));
 for(let i=0;i<2;i++)assert.deepEqual(request.fan_ports[i].automation,expected[i].automation);
 assert.equal(d.virtual_climate.temperature_source,old);assert.equal(named.temperature_source,old);
 // Climate settings are staged separately. No write on opening a prefilled editor.
 await open();
 await targetPicker.selectOption(next);await verify();await save.click();
 assert.equal(await page.inputValue('#climateTemperatureSource'),next);
 assert.equal(await page.inputValue('#climateHumiditySource'),other.source);
 await page.evaluate(()=>{climateSourcesEdited=false;});
 await open();
 const virtual=page.locator('[data-replace-group="named"]');
 await virtual.locator('select').selectOption(next);
 await virtual.locator('[id^=replacementCheck]').click();await virtual.locator('[id^=replacementApply]').click();
 assert.equal(await page.inputValue('#namedClimateTemperature'),next);
 await page.evaluate(()=>closeNamedClimate());
 // A disconnected built-in probe is still addressable through a saved rule.
 const lost='VL53L0X@ch7/0x29';
 d.fan_ports[0].automation={rules:[rule(lost,distance,300)],fallback_percent:0};d.equipment_revision++;
 await refresh(page);await open(lost);
 assert.equal(await targetPicker.inputValue(),distanceProbe.source);
 assert.match(await dialog.innerText(),/— → 250 mm/);
 await verify();await page.evaluate(()=>{setupReceivedAt=performance.now()-9001;updateOnboarding();});
 assert(await save.isHidden());assert.equal(writes.length,1);
 await close();
 // Include indirect consumers and manual-mode reserve bindings in the
 // review while keeping the virtual registry's lock on a source in use.
 d.fan_ports[0].automation={rules:[rule(named.source,'climate.air_vpd_kpa',1)],fallback_percent:0};
 d.fan_ports[1].automation={rules:[reserve],fallback_percent:0};
 named.in_use=true;d.virtual_sensors.revision++;d.equipment_revision++;
 await refresh(page);await open();
 assert.match(await dialog.innerText(),lang==='de'?/Regeln über virtuelle Sensoren.*Ventilator/:/Rules via virtual sensors.*Ventilator/);
 assert.match(await dialog.innerText(),lang==='de'?/Backup.*inaktiv.*Reserve/:/Backup.*inactive.*reserve/);
 await verify();d.virtual_sensors.revision++;await refresh(page);assert(await save.isHidden());await close();
 await open();await virtual.locator('select').selectOption(next);
 await virtual.locator('[id^=replacementCheck]').click();await virtual.locator('[id^=replacementApply]').click();
 assert.equal(await page.inputValue('#namedClimateTemperature'),old);
 assert(await page.locator('#namedClimateTemperature').isDisabled());
 await page.evaluate(()=>closeNamedClimate());
 // A reserve-only binding must survive review even when no live probe or
 // automatic consumer remains. A disabled candidate cannot authorize a move.
 d.fan_ports[0].automation={rules:[rule(other.source)],fallback_percent:0};d.equipment_revision++;
 d.virtual_sensors.items=[];d.virtual_sensors.revision++;d.virtual_climate.input_mode='auto';
 d.devices=d.devices.filter(item=>item.source!==old);target.ready=false;
 await refresh(page);await open();
 assert(await check.isDisabled());assert.equal(await targetPicker.inputValue(),'');
 assert.equal(await help.evaluate(n=>n.open),true);
 assert.match(await issue(next).innerText(),de?/Nicht bereit/:/Not ready/);
 await page.click('#replacementSetup0');
 await page.waitForSelector('#profileScan');
 await page.click('#driverClose');
 await open();
 await issue(next).getByRole('button').click();
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),next);
 await open();
 target.ready=true;await refresh(page);await verify();
 assert(await page.isHidden('#replacementSetup0'));
 await close();await open(other.source);
 // A source already in a secondary position cannot become the primary
 // source of that same rule. Explain the reason without touching settings.
 d.devices.push(original);await refresh(page);await help.locator('summary').click();
 assert.match(await issue(old).innerText(),de?/als Reserve/:/a reserve/);
 await close();
 assert.equal(writes.length,1);
 assert.deepEqual(errors,[]);await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']])await exercise(browser,width,lang);
  console.log('Sensor replacement: profile dependencies, rule confirmation, climate drafts, missing probe, stale and role changes passed');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
