// Exercise the runtime profile wizard against a simulated Core and the offline demo.
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const root=path.resolve(__dirname,'../..');
const example=model=>path.join(root,'profiles/sensors/'+model+'.grovasensor');
const library=Object.fromEntries(['BH1750','TMP102','MCP9808','LM75B'].map(name=>
 [name,JSON.parse(fs.readFileSync(example(name),'utf8'))]));
const url='http://grova.test/';
const blank=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
const drivers=[{model:'VL53L0X',address:0x29,signals:['distance.mm']}];

async function exercise(browser,width,lang){
 const d=structuredClone(blank),errors=[],writes=[];
 const page=await browser.newPage({viewport:{width,height:844},isMobile:width<600,hasTouch:width<600});
 page.setDefaultTimeout(7000);
 page.on('pageerror',error=>{errors.push(error.message);console.error(error.message);});
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 const loc=sel=>page.locator(sel),click=sel=>loc(sel).click();
 const dialog=loc('#driverWizard'),save=loc('#profileSave'),test=loc('#profileTest');
 const fit=async()=>assert(await dialog.evaluate(el=>el.scrollWidth<=el.clientWidth&&document.documentElement.scrollWidth<=innerWidth));
 const idle=()=>page.waitForFunction(()=>connected&&!statusBusy&&!busy);
 const blocked=async button=>assert(await button.isHidden()||await button.isDisabled());
 const download=async()=>{
  const [file]=await Promise.all([page.waitForEvent('download'),click('#profileExport')]);
  assert.match(file.suggestedFilename(),/\.grovasensor$/);
  return JSON.parse(fs.readFileSync(await file.path(),'utf8'));
 };
 const profile=library.BH1750,channel=2,source='BH1750@ch2/0x23';
 const idleJob={id:0,state:'idle'};
 const profiles={revision:7,capacity:4,ready:true,items:[],job:idleJob};
 const initialBoot=d.boot_session_id;
 const command=(action,data,expected_revision=7)=>({cmd:'sensor_profile',action,
  boot_session_id:initialBoot,expected_revision,...data});
 // Test an asynchronous scan, a lost measurement and a successful retest.
 let pending=false,failTest=true,competingSave=false,role;
 await page.route('**/*',route=>{
  const req=route.request(),path=new URL(req.url()).pathname;
  const reply=json=>route.fulfill({json});
  if(req.method()==='POST'&&path==='/api/v1/control'){
   const payload=req.postDataJSON(),{action,id}=payload;
   writes.push(payload);
   if(req.headers()['x-grova-local-request']!=='1'||req.headers()['x-grova-core']!==d.cube_id)
    errors.push('Missing local request context');
   if(action==='scan'){
    profiles.job={id,state:'done',found:[{channel,address:35},{channel:5,address:72}]};
    pending=true;
   }else if(action==='test'){
    profiles.job=failTest?{id,state:'error'}:{id,state:'done',value:375};
    if(competingSave)profiles.revision++;
    failTest=competingSave=false;
   }else if(action==='save'){
    profiles.items=[{profile,source,channel}];
    profiles.revision++;profiles.job=idleJob;
   }else if(action==='remove'){
    profiles.items=[];profiles.revision++;d.devices=[];
   }else return reply({ok:false});
   return reply({ok:true});
  }
  if(req.method()!=='GET'){errors.push(req.url());return route.abort();}
  if(path==='/')return route.fulfill({contentType:'text/html',body:html});
  if(path==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(path==='/api/v1/history')return reply({samples:[],series:[]});
  if(path==='/api/v1/sensors/descriptors'){
   const job=pending?{id:profiles.job.id,state:'busy'}:profiles.job;
   pending=false;
   return reply({version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,items:[],
    i2c_drivers:drivers,sensor_profiles:{...profiles,job}});
  }
  return route.fulfill({status:404,json:{}});
 });
 await page.goto(url);await idle();
 // The warning opens recovery directly. No reset is submitted just by inspecting the fault.
 const healthy=structuredClone(d);
 Object.assign(d,{healthy:false,settings_ok:false,warning:'SETTINGS',active_faults:['SETTINGS']});
 d.settings_checks.sensor_profiles=false;
 profiles.ready=false;
 await refresh(page);
 assert.match(await loc('#warningProtection').innerText(),lang==='de'?/I²C-Sensorprofile/:/I²C sensor profiles/);
 await click('#warningProfiles');
 await loc('#profileReset').waitFor();
 await fit();
 await click('#profileReset');
 await loc('#profileConfirmReset').waitFor();
 await click('#driverClose');
 assert.deepEqual(writes,[]);
 Object.assign(d,healthy);
 profiles.ready=true;
 await refresh(page);
 assert(await loc('#warningProfiles').isHidden());
 await click('#nav-sensors');await click('#openDriverWizard');
 await loc('#profileLibrary').waitFor();
 assert.match(await loc('#profileLibrary').innerText(),lang==='de'?/Sensordatenbank/i:/library/i);
 await fit();
 await loc('#driverModel').fill('bh1750');
 assert.equal(await loc('#profileDirect').getAttribute('data-profile-model'),'BH1750');
 await loc('#driverModel').fill('');
 // Library selection, editing and file import are local until explicit testing.
 await click('#profileLibrary');
 await click('[data-profile-model="BH1750"]');
 assert.deepEqual(await download(),profile);
 await blocked(test);await blocked(save);
 await loc('#profileChannel').selectOption('2');
 assert(await test.isEnabled());
 d.rest_mode.enabled=false;await refresh(page);await blocked(test);
 d.rest_mode.enabled=true;await refresh(page);
 assert(await test.isEnabled());
 await loc('#profileAddress').fill('0x29');
 await blocked(test);await fit();await click('#profileBack');
 // A custom 11-bit temperature register must produce the same portable file as the example.
 // Enter follows the primary action, leaving driver generation to its explicit button.
 await loc('#driverModel').fill('LM75B');
 await loc('#driverModel').press('Enter');
 await loc('#profileModel').waitFor();
 assert.equal(await loc('#profileModel').inputValue(),'LM75B');
 await loc('#profileAddress').fill('0x4F');
 await loc('#profileChannel').selectOption('7');
 await loc('#profileSignal').selectOption('climate.temperature_c');
 await loc('#profileRegister').fill('0x00');
 await loc('#profileBytes').selectOption('2');
 await loc('#profileEndian').selectOption('be');await loc('#profileSigned').check();
 await loc('#profileShift').fill('5');await loc('#profileOffset').fill('0');
 await loc('#profileScale').fill('0');await blocked(test);
 await loc('#profileScale').fill(lang==='de'?'0,125':'0.125');
 assert.deepEqual(await download(),library.LM75B);
 await fit();await click('#profileBack');
 await loc('#driverModel').fill('');
 for(const model of ['TMP102','MCP9808','LM75B']){
  await loc('#profileImport').setInputFiles(example(model));
  await test.waitFor();await fit();
  assert.deepEqual(await download(),library[model]);
  await click('#profileBack');
 }
 for(const input of ['{',JSON.stringify({...profile,version:2}),JSON.stringify({...profile,extra:1}),
   JSON.stringify(profile).replace('{','{"address":35,'),JSON.stringify(profile).padEnd(2049),
   JSON.stringify({...library.LM75B,shift:16})]){
  await loc('#profileImport').setInputFiles({name:'bad.grovasensor',mimeType:'application/json',buffer:Buffer.from(input)});
  await loc('#profileError').waitFor();
  await blocked(test);await blocked(save);await click('#profileBack');
 }
 assert.deepEqual(writes,[]);
 await click('#profileScan');
 // The same address can belong to a TMP102 or an LM75B. Reuse the scan,
 // keep the chosen port, and never send a measurement on our own.
 const ambiguous=loc('[data-profile-channel="5"][data-profile-address="72"]');
 await ambiguous.click();
 assert.match(await loc('#profileHeading').innerText(),/TMP102/);
 await fit();await click('#profileOther');
 assert.equal(await loc('#profileModel').inputValue(),'');
 assert.equal(await loc('#profileChannel').inputValue(),'5');
 assert.equal(await loc('#profileAddress').inputValue(),'0x48');
 await blocked(test);await fit();
 const openScanned=async model=>{
  const [picker]=await Promise.all([page.waitForEvent('filechooser'),click('#profilePickFile')]);
  await picker.setFiles(example(model));
 };
 await openScanned('LM75B');
 await page.waitForFunction(()=>el('profileModel').value==='LM75B');
 assert.match(await loc('#profileHint').innerText(),/0x4F.*0x48/);
 assert.deepEqual(await download(),{...library.LM75B,address:72});
 assert.equal(await loc('#profileChannel').inputValue(),'5');
 assert(await test.isEnabled());await blocked(save);
 await click('#profileBack');await ambiguous.click();
 await openScanned('BH1750');
 await loc('#profileError').waitFor();
 await blocked(test);await blocked(save);
 await click('#profileBack');
 assert.deepEqual(writes.map(p=>p.action),['scan']);
 await click('[data-profile-channel="2"][data-profile-address="35"]');
 assert.equal(await loc('#profileChannel').inputValue(),'2');
 assert.deepEqual(await download(),profile);
 await test.click();await loc('#profileError').waitFor();await blocked(save);
 await test.click();await save.waitFor();await fit();
 assert.match(await loc('#profileFeedback').innerText(),/375/);
 const {id:scanId}=writes[0],{id:failedId}=writes[1],{id}=writes[2];
 for(const number of [scanId,failedId,id])assert(Number.isInteger(number)&&number>0&&number<=0xffffffff);
 assert.deepEqual(writes,[command('scan',{id:scanId}),command('test',{id:failedId,channel,profile}),
  command('test',{id,channel,profile})]);
 // A successful save is separate from the first live report.
 await loc('#profileName').fill('Licht Nord');await loc('#profilePin').check();
 await save.click();await loc('#profileSetup').waitFor();
 assert.deepEqual(writes[3],command('save',{id,channel,profile}));
 await blocked(loc('#profileSetup'));
 const measurement={source,id:'light.lux',unit:'lx',value:384,valid:true,quality:'OK',age_ms:0};
 d.devices=[{type:'BH1750',channel,address:35,source,ready:true,valid:true,age_ms:0,signals:[measurement]}];
 await refresh(page);await click('#profileSetup');
 assert.equal(await loc('#assistantSource').getAttribute('title'),source);
 assert.match(await loc('#assistantValue').innerText(),/384.*lx/);
 assert.match(await loc('#assistantSource').innerText(),/Licht Nord/);
 assert(await page.evaluate(key=>visibleSourceCards.has(key),source+'|light.lux'));
 // The same address is blocked only on this port. Opening a file cannot replace the sensor.
 await click('#assistantClose');await click('#openDriverWizard');
 const model=loc('#driverModel'),live=loc('[data-driver-source="'+source+'"]');
 await model.fill('bh1750');await live.waitFor();
 assert.match(await live.innerText(),/Licht Nord/);
 // Never pick an arbitrary device when two ports report the same model.
 const [first]=d.devices,other='BH1750@ch4/0x23';
 d.devices.push({...first,source:other,channel:4,signals:[{...measurement,source:other}]});
 await refresh(page);await model.press('Enter');
 assert.equal(await loc('[data-driver-source]').count(),2);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.driverSource),source);
 const previous=await live.elementHandle();
 d.devices=[];await refresh(page);
 assert.equal(await loc('[data-driver-source]').count(),0);
 assert.equal(await page.evaluate(()=>document.activeElement.id),'driverModel');
 await previous.evaluate(b=>b.click());assert(await dialog.isVisible());
 d.devices=[first];await refresh(page);await live.waitFor();
 assert.match(await loc('#profileDirect').innerText(),lang==='de'?/weiterem Anschluss/:/another port/);
 await click('#profileDirect');await test.waitFor();
 assert.equal(await loc('#profileChannel').inputValue(),'');await blocked(test);
 assert.deepEqual(await download(),profile);
 await click('#profileBack');
 await model.press('Enter');
 assert.equal(await loc('#assistantSource').getAttribute('title'),source);
 await click('#assistantClose');await click('#openDriverWizard');
 const loadLight=async()=>{
  await loc('#profileOpen').waitFor();
  await loc('#profileImport').setInputFiles(example('BH1750'));
  await loc('#profileChannel').selectOption('2');
 };
 await loadLight();await blocked(test);
 assert.match(await loc('#profileLimit').innerText(),lang==='de'?/vergeben/:/assigned/);
 await loc('#profileChannel').selectOption('1');assert(await test.isEnabled());
 await click('#profileBack');await click('#profileManage');
 const setup=loc('[data-profile-setup="'+source+'"]');
 await setup.waitFor();assert(await setup.isEnabled());
 const [device]=d.devices;
 d.devices=[];await refresh(page);assert(await setup.isDisabled());
 d.devices=[{...device,channel:1}];await refresh(page);assert(await setup.isDisabled());
 d.devices=[device];await refresh(page);assert(await setup.isEnabled());
 await click('[data-profile-remove="'+source+'"]');await fit();
 assert.equal(writes.length,4);
 await click('#profileConfirmRemove');
 await loc('#profileConfirmRemove').waitFor({state:'hidden'});await loc('#profileFeedback').waitFor();
 assert.deepEqual(writes[4],command('remove',{source},8));
 // Reject a reading if the profile table changed during the test, even when its request ID matches.
 await click('#profileBack');await loadLight();competingSave=true;
 await test.click();await loc('#profileError').waitFor();await blocked(save);
 assert.match(await loc('#profileError').innerText(),lang==='de'?/geändert/:/changed/);
 await click('#profileBack');await loadLight();await test.click();await save.waitFor();
 // A successful test is bound to the reviewed fields and a particular boot.

 await loc('#profileAddress').fill('0x5C');
 await blocked(save);
 await loc('#profileAddress').fill('0x23');
 await blocked(save);await test.click();await save.waitFor();
 const old=await save.elementHandle();
 d.boot_session_id='1234567890abcdef';await refresh(page);
 await blocked(save);await old.evaluate(button=>button.click());await idle();
 await click('#driverClose');role='viewer';await refresh(page);
 await click('#openDriverWizard');await loadLight();await blocked(test);await blocked(save);
 assert.deepEqual(writes.slice(5).map(p=>p.action),['test','test','test']);
 assert.deepEqual(errors,[]);
 await page.close();
}

async function preview(browser){
 const file=execFileSync(process.env.PYTHON||'python',['-S','-c',
  'import json,sys; from preview_web import preview; print(preview(json.load(sys.stdin),starter_kit=True))'],
  {cwd:path.join(root,'tools'),input:JSON.stringify(blank),encoding:'utf8',maxBuffer:4*1024*1024});
 const page=await browser.newPage({viewport:{width:390,height:844}});
 page.setDefaultTimeout(8000);
 const errors=[];
 page.on('pageerror',error=>errors.push(error.message));
 await page.route('**/*',route=>{
  if(route.request().url()===url)return route.fulfill({contentType:'text/html',body:file});
  errors.push(route.request().url());return route.abort();
 });
 await page.goto(url+'#eigener-sensor');
 await page.click('#profileScan');
 await page.click('[data-profile-channel="4"][data-profile-address="35"]');
 const readings=[['BH1750',4,/640 lx/],['TMP102',5,/23,5 °C/],['MCP9808',2,/21,25 °C/],['LM75B',7,/22,5 °C/]];
 for(const [model,port,expected] of readings){
  if(model!=='BH1750'){
   await page.click('#assistantClose');await page.click('#openDriverWizard');
   await page.locator('#profileOpen').waitFor();
   await page.setInputFiles('#profileImport',example(model));
   await page.selectOption('#profileChannel',String(port));
  }
  await page.click('#profileTest');await page.click('#profileSave');await page.click('#profileSetup');
  const hex=library[model].address.toString(16).toUpperCase();
  assert.equal(await page.getAttribute('#assistantSource','title'),model+'@ch'+port+'/0x'+hex);
  assert.match(await page.innerText('#assistantValue'),expected);
 }
 assert.equal(await page.evaluate(()=>state.devices.length),7);
 await page.click('#assistantClose');
 await page.click('#sensorGuide summary');await page.fill('#driverSearch','lm75b ch7');
 const source='LM75B@ch7/0x4F';
 await page.waitForSelector('[data-guide-source="'+source+'"]');
 await page.click('#openDriverWizard');await page.fill('#driverModel','lm75b');
 await page.waitForSelector('[data-driver-source="'+source+'"]');
 await page.click('#profileDirect');await page.waitForSelector('#profileModel');
 assert.equal(await page.inputValue('#profileModel'),'LM75B');
 assert.equal(await page.inputValue('#profileScale'),'0.125');
 assert.equal(await page.inputValue('#profileChannel'),'');
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']]){
   await exercise(browser,width,lang);console.log('Runtime sensor profile setup passed',lang,width);
  }
  await preview(browser);console.log('Offline profile setup passed');
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
