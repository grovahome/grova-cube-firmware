// One portable, secret-free envelope. Preview is read-only, each scoped
// operation requires fresh target evidence, Pause and explicit approval.
const fs=require('node:fs'),assert=require('node:assert/strict');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const refresh=require('./refresh_fixture.cjs');
const chip='SHT4x@ch2/0x44',tank='VL53L0X@ch6/0x29';
const light='BH1750@ch4/0x23';
const temp='climate.temperature_c',serial='BABA1234',offset={source:chip,serial_hex:serial,signal:temp,offset_milli:300};
const profile=JSON.parse(fs.readFileSync('profiles/sensors/TMP102.grovasensor','utf8'));
const template={profile,name:'Nord: <b>probe</b>',maker:'TI',note:'Port 5'};
const sample=(source,id,unit,value)=>({source,id,unit,age_ms:10,value,valid:true,quality:'OK'});
async function run(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
 const temperatures=sample(chip,temp,'C',22),range=sample(tank,'distance.mm','mm',550);
 d.devices=[{source:chip,type:'SHT4x',channel:2,address:68,ready:true,valid:true,signals:[temperatures]},
  {source:tank,type:'VL53L0X',channel:6,address:41,ready:true,valid:true,signals:[range]}];
 const lux=sample(light,'light.lux','lx',400);
 d.devices.push({source:light,type:'BH1750',channel:4,address:35,ready:true,valid:true,signals:[lux]});
 d.signals=[temperatures,range,lux];d.wifi_password='never-export';d.mqtt.password='no-secrets';
 const desc={version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,max_sample_age_ms:10000,
  items:[{source:chip,serial_hex:serial,reference_readings:[{signal:temp,raw_value:22,quality:'OK',age_ms:1}]}],
  i2c_drivers:[{model:'SHT4x',address:68,signals:[temp]}],
  display_offsets:{revision:3,settings_ok:true,items:[]},
  sensor_profiles:{revision:2,capacity:4,ready:true,items:[],job:{id:0,state:'idle'}}};
 const backup={format:'grova-core-equipment',version:1,hardware_profile:d.hardware_profile,firmware_version:'test',
  created_at_s:null,configuration:{revision:0,schema:1,equipment:[],fan_ports:structuredClone(d.fan_ports)}};
 let virtual={format:'grova-virtual-climate',version:1,controller:d.cube_id.slice(11),next_id:1,items:[]};
 let layout={version:1,revision:0,layout:null};
 const writes=[],errors=[],previews=[];
 let role='admin',refuse=false,lose=false,ok=true;
 const page=await browser.newPage({viewport:{width,height:820}});
 page.setDefaultTimeout(5500);
 page.on('pageerror',e=>{errors.push(e.message);console.error(e.message);});
 page.on('dialog',dialog=>ok?dialog.accept():dialog.dismiss());
 await page.addInitScript(lang=>{window.setInterval=()=>0;localStorage.setItem('grova.uiLanguage',lang);},lang);
 await page.route('**/*',route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  const reply=json=>route.fulfill({json});
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:{'X-GROVA-Role':role}});
  if(path==='/api/v1/configuration')return reply(backup);
  if(path==='/api/v1/dashboard/layout')return reply(layout);
  if(path==='/api/v1/virtual-sensors/configuration')return reply(virtual);
  if(path==='/api/v1/sensors/descriptors')return reply(desc);
  if(path==='/api/v1/configuration/restore/preview'){
   const p=req.postDataJSON();
   previews.push(p);
   if(refuse)return reply({valid:false,message:'Blocked'});
   const scope={'grova-core-equipment':'equipment','grova-virtual-climate':'virtual_sensors','grova-dashboard-layout':'dashboard_layout'}[p.backup.format];
   return reply({valid:true,scope,expected_revision:p.expected_revision,boot_session_id:d.boot_session_id});
  }
  if(path==='/api/v1/control'){
   const p=req.postDataJSON();
   writes.push(p);
   if(lose)return route.abort();
   if(p.cmd==='restore_equipment'){
    d.equipment_revision++;
    Object.assign(backup.configuration,p.backup.configuration,{revision:d.equipment_revision});
    d.equipment=p.backup.configuration.equipment.map(e=>({...e,applied_percent:0}));
    d.fan_ports=structuredClone(p.backup.configuration.fan_ports);
   }else if(p.cmd==='restore_virtual_sensors'){
    virtual={...p.backup,next_id:Math.max(virtual.next_id,p.backup.next_id)};d.virtual_sensors.revision++;
   }else if(p.cmd==='set_dashboard_layout'){
    layout={version:1,revision:layout.revision+1,layout:p.layout};
   }else if(p.cmd==='restore_setting'){
    d.targets=p.value;
   }else if(p.cmd==='set_sensor_offset'){
    desc.display_offsets.revision++;desc.display_offsets.items=[offset];
    Object.assign(desc.items[0].reference_readings[0],{offset_milli:300,corrected_value:22.3});
   }else return reply({ok:false});
   return reply({ok:true});
  }
  return reply({});
 });
 const node=id=>page.locator('#'+id);
 const click=id=>node(id).click();
 const idle=()=>page.waitForFunction(()=>!el('systemOpen').disabled);
 const key='grova.sensor-library.v1';
 try{
  await page.goto('http://grova.test/');await page.waitForFunction(()=>connected&&!statusBusy);
  await page.evaluate(()=>showView('settings'));
  await node('systemBackup').waitFor();
  await page.evaluate(({chip,tank,key,template,light})=>{
   localStorage.setItem(photonKey(light),'[400,3]');
   localStorage.setItem(sensorNameKey('TMP102@ch1/0x48'),'Disconnected');
   localStorage.setItem(sensorNameKey(chip),'Nord');
   localStorage.setItem(distanceKey(tank),JSON.stringify({empty:850,full:180,minimum:null,capacityLitres:20}));
   localStorage.setItem(key,JSON.stringify([template]));
  },{chip,tank,key,template,light});
  const [file]=await Promise.all([page.waitForEvent('download'),click('systemExport')]);
  const raw=fs.readFileSync(await file.path(),'utf8'),data=JSON.parse(raw);
  assert.equal(file.suggestedFilename(),'GROVA-System.json');
  assert.doesNotMatch(raw,/never-export|no-secrets|password|boot_session_id|sampled_at_ms/);
  assert.deepEqual(data.lights[light],[400,3]);assert.equal(data.names['TMP102@ch1/0x48'],'Disconnected');
  assert.equal(data.names[chip],'Nord');assert.equal(data.monitors[tank].capacityLitres,20);
  assert.deepEqual(data.templates,[template]);assert.deepEqual(data.equipment,backup);
  assert.equal(data.settings.schedule_timezone,'Europe/Berlin');
  const open=async data=>{
   const [picker]=await Promise.all([page.waitForEvent('filechooser'),click('systemOpen')]);
   await picker.setFiles({name:'example.json',mimeType:'application/json',
    buffer:Buffer.from(typeof data==='string'?data:JSON.stringify(data))});
   await idle();
  };
  await open(data);assert(await node('systemReview').isVisible());
  assert.deepEqual(writes,[]);assert.deepEqual(previews,[]);
  for(const bad of [raw.replace('"version":1','"version":2,"version":1'),
   {...data,password:'bad'},{...data,profiles:[{channel:9,profile}]},
   {...data,equipment:{...data.equipment,api_key:'secret'}},{...data,lights:{[light]:[0,42]}},
   {...data,hardware_profile:'v1'},{...data,templates:[template,template]},{...data,offsets:[{...offset,serial_hex:'x'}]},
   {...data,layout:{...data.layout,order:['<script>']}},' '.repeat(192*1024+1)]){
   await open(bad);assert(await node('systemReview').isHidden());
  }
  const patch=structuredClone(data);
  const name='Neue Abluft';
  Object.assign(patch.equipment.configuration.fan_ports[0],{name,enabled:true,mode:'scheduled',
   plan:{enabled:true,slots:[{start_minute:480,end_minute:600,percent:40}]}});
  patch.virtual.items.push({id:1,source:'virtual/563412000000/1',token_low:0,token_high:0,name:'Room A',temperature_source:chip,humidity_source:chip});
  patch.virtual.next_id=2;
  virtual.next_id=3; // A subsequently deleted sensor ID must not be reused.
  patch.settings.climate_targets.temperature_c=24;
  patch.names[chip]='West';patch.lights[light]=[430,4];
  patch.monitors[tank].empty=880;
  patch.templates[0].note='Details';
  patch.layout.hidden=['widget.climate'];
  patch.shared=patch.layout;
  patch.offsets=[offset];patch.profiles=[{channel:5,profile}];
  // Cross-Core files can transfer local settings only after explicit selection.
  // Device-bound definitions, references and serial mismatches are withheld.
  const other=structuredClone(patch);
  other.virtual.controller='aabbccddeeff';other.cube_id='grova-core-'+other.virtual.controller;
  other.offsets[0].serial_hex='01234567';
  other.layout.sourceCards=['virtual/aabbccddeeff/1|climate.temperature_c'];
  other.equipment.configuration.fan_ports[0].automation.rules=[{source:'virtual/aabbccddeeff/1',signal:temp}];
  await open(other);assert(await node('systemReview').isVisible());
  for(const id of ['Virtual','Offset0','Layout','Shared','Equipment'])assert(await node('systemApply'+id).isHidden());
  assert(await node('systemApplyProfiles').isEnabled());
  assert.deepEqual(writes,[]);assert.deepEqual(previews,[]);
  await open(patch);
  assert(await node('systemApplyEquipment').isEnabled());
  const fit=()=>page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1);
  assert(await fit());
  ok=false;await click('systemApplyEquipment');await idle();assert.equal(writes.length,0);
  assert.equal(previews.length,1);ok=true;
  assert.deepEqual(errors,[]);
  if(lang==='en')return;
  refuse=true;await click('systemApplyEquipment');await idle();
  assert(await node('systemApplyShared').isDisabled());assert.equal(writes.length,0);
  refuse=false;d.rest_mode.enabled=false;await refresh(page);await click('systemRefresh');await idle();
  assert(await node('systemApplyEquipment').isDisabled());
  d.rest_mode.enabled=true;await refresh(page);await click('systemRefresh');await idle();
  await click('systemApplyProfiles');await page.locator('[data-backup-source]').waitFor();
  await page.evaluate(()=>el('driverWizard').close());
  assert.equal(writes.length,0);
  // Never overwrite a library that changed between selection and save.
  await page.evaluate(({key,template})=>localStorage.setItem(key,JSON.stringify([{...template,note:'Concurrent'}])),{key,template});
  const templateButton=node('systemApplyTemplates');
  await templateButton.locator('..').locator('input[type=checkbox]').check();
  await templateButton.click();await idle();assert(await templateButton.isDisabled());
  assert.equal(await page.evaluate(k=>JSON.parse(localStorage.getItem(k))[0].note,key),'Concurrent');
  await page.evaluate(({key,template})=>localStorage.setItem(key,JSON.stringify([template])),{key,template});
  await click('systemRefresh');await idle();
  const checked=async suffix=>{
   const action=node('systemApply'+suffix),choice=action.locator('..').locator('input[type=checkbox]');
   assert(!(await choice.isChecked()));await choice.check();await action.click();await idle();
  };
  await checked('Templates');await checked('Names');await checked('Tanks');
  const result=await page.evaluate(({chip,tank,key})=>[JSON.parse(localStorage.getItem(key)),
   localStorage.getItem(sensorNameKey(chip)),JSON.parse(localStorage.getItem(distanceKey(tank)))],{chip,tank,key});
  assert.equal(result[0][1].note,template.note);assert.match(result[0][0].name,/\(2\)$/);
  assert.equal(result[1],'West');assert.equal(result[2].empty,880);assert.equal(writes.length,0);
  for(const suffix of ['Light0','Layout','Shared','Offset0','Virtual','climate_targets','Equipment']){
   await click('systemApply'+suffix);await idle();
   assert(await node('systemApply'+suffix).isHidden(),suffix+' · '+await node('systemNote').textContent());
  }
  assert.deepEqual(writes.map(p=>p.cmd),['set_dashboard_layout','set_sensor_offset','restore_virtual_sensors','restore_setting','restore_equipment']);
  assert.equal(writes.at(-1).expected_dependency_revision,1);
  assert.equal(virtual.next_id,3);
  assert.equal(writes.at(-1).backup.configuration.fan_ports[0].plan.slots[0].percent,40);
  assert(writes.every(p=>p.boot_session_id===d.boot_session_id));
  assert(d.rest_mode.enabled);
  await open(data);
  d.equipment_revision++;backup.configuration.revision++;await refresh(page);
  assert(await node('systemApplyEquipment').isDisabled());
  role='viewer';await refresh(page);assert(await node('systemOpen').isDisabled());assert(await node('systemReview').isHidden());
  role='admin';await refresh(page);await open(data);
  lose=true;await click('systemApplyEquipment');await page.waitForFunction(()=>!connected);
  lose=false;await refresh(page);
  assert(await node('systemApplyEquipment').isDisabled());assert.equal(writes.length,6);
  assert.deepEqual(errors,[]);
 }catch(e){
  console.error((await node('systemBackup').textContent()).slice(-1200),await node('message').textContent());
  throw e;
 }finally{await page.close();}
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{for(const [width,lang] of [[320,'de'],[1290,'en']]){
  await run(browser,width,lang);
  console.log('System backup passed',width,lang);
 }}finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
