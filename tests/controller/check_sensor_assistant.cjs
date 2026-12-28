// Follow setup into the production rule editor. No selection is a command.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {execFileSync}=require('node:child_process');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip={source:'SHT4x@ch1/0x44',type:'SHT4x',address:68,channel:1,ready:true,valid:true,
 signals:[{id:'climate.temperature_c',valid:true,quality:'OK',unit:'C',value:22,age_ms:45},
          {id:'climate.humidity_pct',valid:true,quality:'OK',unit:'%',value:54,age_ms:80}]};
const laser={source:'VL53L0X@ch6/0x29',type:'VL53L0X',address:41,channel:6,ready:true,valid:true,
 signals:[{id:'distance.mm',valid:true,quality:'OK',unit:'mm',value:378,age_ms:20}]};
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[];
 d.devices=[chip];
 Object.assign(d.fan_ports[0],{enabled:true,name:'Zuluft',mode:'manual'});
 let role;
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',error=>{errors.push(error.message);console.error(error.message);});
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector),click=selector=>loc(selector).click();
 const panel=loc('#sensorAssistant'),target=loc('#assistantDevice'),signal=loc('#assistantSignal');
 const setup=source=>'[data-setup-source="'+source+'"]';
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 assert(await panel.isHidden());
 d.devices.push(laser);
 await refresh(page);
 await click('#setupDetected');
 assert(await panel.isVisible());
 assert.equal(await signal.inputValue(),'distance.mm');
 assert.match(await loc('#assistantValue').innerText(),/378.*mm/);
 assert(await loc('#assistantDistance').isVisible());
 assert(await loc('#assistantReserve').isHidden());
 assert(await loc('#assistantRule').isDisabled());
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await panel.screenshot({path:args['--screenshots']+'/assistant-'+lang+'.png'});
 await click('#assistantPin');
 const pinned=()=>page.evaluate(()=>visibleSourceCards.has('VL53L0X@ch6/0x29|distance.mm'));
 assert(await pinned());
 await refresh(page);await click('#assistantPin');
 assert(!await pinned());
 await target.selectOption('FAN1');
 assert.match(await loc('#assistantNote').innerText(),lang==='de'?/Betriebsmodus/:/operating mode/);
 await click('#assistantRule');
 assert.equal(await loc('#port_FAN1_mode').inputValue(),'automatic');
 assert.equal(await loc('#port_FAN1_sensor_rules .rule-source').inputValue(),laser.source+'|distance.mm');
 assert.equal(await loc('#port_FAN1_sensor_rules .rule-target').inputValue(),'');
 await click('#wizardNext');
 assert(await loc('#wizardReview').isHidden());
 await loc('#port_FAN1_sensor_rules .rule-target').fill('400');
 await click('#wizardNext');
 assert(await loc('#wizardReview').isVisible(),await loc('#wizardError').innerText());
 await click('#wizardBack');await click('#wizardCancel');await click('#nav-sensors');
 await click('#assistantClose');
 await refresh(page);assert(await panel.isHidden());
 await click(setup(chip.source));
 await signal.selectOption('climate.humidity_pct');
 await target.selectOption('new');
 d.devices.reverse();await refresh(page);
 assert.equal(await signal.inputValue(),'climate.humidity_pct');
 assert.equal(await target.inputValue(),'new');
 assert(await loc('#assistantDistance').isHidden());
 await click('#assistantRule');
 await click('#wizardPorts [data-answer="fan"]');await click('#wizardPorts [data-answer="fan_pwm"]');
 await click('#wizardPorts button');
 await click('#wizardNext');await click('#wizardNext');
 const row=loc('#port_FAN2_sensor_rules .rule-source');
 assert.equal(await row.inputValue(),chip.source+'|climate.humidity_pct');
 await click('#wizardBack');await click('#wizardNext');assert.equal(await row.count(),1);
 await click('#wizardCancel');await click('#nav-sensors');await click('#assistantClose');
 const backup={...chip,source:'SHT4x@ch3/0x44',channel:3};
 d.devices.push(backup);await refresh(page);
 assert(await panel.isVisible());
 assert((await loc('#assistantSource').innerText()).includes(backup.source));
 await click('#assistantReserve');
 assert.equal(await loc('#redundancyPrimary').inputValue(),backup.source);
 assert.equal(await loc('#redundancyFallback').inputValue(),chip.source);
 assert.equal(await loc('#redundancySignal').inputValue(),'climate.temperature_c');
 assert(await loc('#rememberRedundancy').isDisabled());
 d.devices.pop();await refresh(page);
 assert(await loc('#assistantRule').isHidden());
 assert(await loc('#assistantValue').isHidden());
 d.devices.push({...backup,binding_required:true});await refresh(page);
 assert(await loc('#assistantName').isHidden());assert(await loc(setup(backup.source)).isHidden());
 await click(setup(chip.source));role='viewer';await refresh(page);
 assert(await loc('#assistantRules').isHidden());
 role=undefined;d.boot_session_id='1122334455667788';await refresh(page);
 assert(await loc('#assistantName').isHidden());
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
async function exercisePreview(browser){
 const temp=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'grova-sensor-preview-'));
 const page=await browser.newPage({viewport:{width:390,height:844},offline:true});
 const issues=[];
 page.on('pageerror',e=>issues.push(e.message));
 const url='http://preview.test/';
 page.on('request',req=>{if(req.url()!==url)issues.push(req.url());});
 page.setDefaultTimeout(5000);
 try{
  const file=path.join(temp,'preview.html'),example=path.join(temp,'example.json');
  const sample=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
  sample.note='</script><script>window.injected=true</script>';
  fs.writeFileSync(example,JSON.stringify(sample));
  const build=(...flags)=>execFileSync(process.env.PYTHON||'python',['-S',
   path.resolve(__dirname,'../../tools/preview_web.py'),'--blank-status',args['--blank'],'--output',file,...flags]);
  build('--example-status',example);
  await page.route(url,route=>route.fulfill({path:file,contentType:'text/html'}));
  await page.goto(url);
  await page.waitForFunction(()=>connected&&!statusBusy);
  assert(await page.locator('#previewBanner').isVisible());
  assert.equal(await page.evaluate(()=>window.injected),undefined);
  assert.equal(await page.locator('#previewMode').inputValue(),'blank');
  build('--sensor-demo');
  await page.reload();
  await page.waitForFunction(()=>connected&&!statusBusy);
  await page.click('#previewSetup');
  await page.locator('#assistantValue').waitFor();
  assert.match(await page.innerText('#assistantValue'),/500.*mm/);
  await page.click('#assistantDistance');
  await page.fill('#distance-empty','800');
  await page.fill('#distance-full','200');
  await page.click('dialog.distance-monitor button.primary');
  const note=page.locator('#sensorList .distance-status');
  assert.match(await note.innerText(),/50 %/);
  await page.fill('#previewMm','350');
  await page.waitForFunction(()=>document.querySelector('#sensorList .distance-status')?.textContent.includes('75 %'));
  assert.match(await page.innerText('#previewBanner .distance-status'),/75 %/);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  if(args['--screenshots'])await page.screenshot({path:args['--screenshots']+'/preview.png'});
  await page.selectOption('#previewMode','blank');
  await page.waitForFunction(()=>!state.devices.length);
  assert(await page.locator('#assistantValue').isHidden());
  assert(await page.locator('#previewSetup').isHidden());
  assert.deepEqual(issues,[]);
  console.log('Offline preview passed with simulated distance, fill height and removal');
 }finally{await page.close();fs.rmSync(temp,{recursive:true,force:true});}
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  await exercisePreview(browser);
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Sensor setup passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
