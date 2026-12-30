// The graphical driver kit is a local preparation tool. A known chip should
// open its live assistant, and a new one should download the CLI's exact patch.
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
// Let a real sensor take the example's name or address in a future catalogue.
const {model,address,drivers,patch}=JSON.parse(execFileSync(process.env.PYTHON||'python',['-c',`
import json
from itertools import count
from new_sensor import RESERVED, driver_headers, sensor_patch
from sensor_inventory import MODELS
drivers = [dict(model=m, address=a, signals=s) for m, (addresses, s) in MODELS.items() for a in addresses]
used = {d['address'] for d in drivers} | set(RESERVED)
address = next(a for a in [0x23, *range(8, 120)] if a not in used)
# The guide also matches substrings. Use a name which has no search results.
blocked = {path.name.lower() for path in driver_headers()} | {m.lower() for m in MODELS}
candidates = ('RoomLux' + str(i or '') for i in count())
model = next(name for name in candidates if not any(name.lower() in s for s in blocked))
print(json.dumps(dict(model=model, address=address, drivers=drivers,
                      patch=sensor_patch(model, address, 'light.lux', 25))))
`],{cwd:path.resolve(__dirname,'../../tools'),encoding:'utf8'}));
const hex='0x'+address.toString(16).toUpperCase().padStart(2,'0');

async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],downloads=[];
 const source='SHT4x@ch3/0x44',de=lang==='de';
 d.signals=[{source,id:'climate.temperature_c',unit:'C',value:23.5,valid:true,quality:'OK',age_ms:0}];
 d.devices=[{type:'SHT4x',channel:3,address:68,source,ready:true,valid:true,age_ms:0,signals:d.signals}];
 const page=await browser.newPage({viewport:{width,height:844},isMobile:width<600,hasTouch:width<600});
 page.setDefaultTimeout(6500);
 page.on('pageerror',e=>errors.push(e.message));
 page.on('download',file=>downloads.push(file.suggestedFilename()));
 let reads=0,wrongBoot=true;
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(req.url());return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  if(url.pathname==='/api/v1/sensors/descriptors'){
   reads++;
   return route.fulfill({json:{version:1,cube_id:d.cube_id,boot_session_id:wrongBoot?'bad':d.boot_session_id,
    items:[],i2c_drivers:drivers}});
  }
  return route.fulfill({status:404,json:{}});
 });
 const loc=sel=>page.locator(sel),click=sel=>loc(sel).click();
 const dialog=loc('#driverWizard'),next=loc('#driverNext'),download=loc('#driverDownload');
 const fit=async()=>assert(await dialog.evaluate(el=>el.scrollWidth<=el.clientWidth&&document.documentElement.scrollWidth<=innerWidth));
 async function reject(field,values){
  for(const value of values){
   await loc(field).fill(value);
   assert(await next.isDisabled(),value);
   assert(await loc('#driverError[role=alert]').isVisible(),value);
  }
 }
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 await click('#nav-sensors');assert.equal(reads,0);
 await click('#openDriverWizard');await loc('#driverReload').waitFor();
 assert(await download.isHidden());wrongBoot=false;
 await click('#driverReload');await loc('#driverModel').waitFor();
 assert.equal(reads,2);
 assert.match(await loc('#driverHeading').innerText(),de?/Welcher Chip/:/Which chip/);
 await loc('#driverModel').fill('SHT41');await fit();
 assert(await download.isHidden());
 // A chip removed during setup must not leave a working link to the old source.
 const setup=loc('[data-driver-source="'+source+'"]'),stale=await setup.elementHandle();
 await setup.focus();
 const device=d.devices.pop();await refresh(page);
 assert.equal(await page.evaluate(()=>document.activeElement.id),'driverModel');
 assert.match(await loc('#driverKnown').innerText(),de?/Spannung und Pinbelegung/:/voltage and pinout/);
 assert.equal(await dialog.locator('[data-driver-source]').count(),0);
 await stale.evaluate(node=>node.click());
 assert(await dialog.isVisible());assert(await next.isHidden());assert(await download.isHidden());
 d.devices.push(device);await refresh(page);await setup.click();
 await loc('#sensorAssistant').waitFor();
 assert.match(await loc('#assistantSource').innerText(),/SHT4x.*3/);
 assert(await dialog.isHidden());
 await click('#assistantClose');await click('#openDriverWizard');
 await reject('#driverModel',['1bad','Bad-Name','X'.repeat(29),'TestLux']);
 await loc('#driverModel').fill(model);await next.click();
 await reject('#driverAddress',['0x07','0x78','0x3C','0xGG','0x29']);
 assert.match(await dialog.innerText(),/VL53L0X/);await fit();
 await loc('#driverAddress').fill(width===320?String(address):hex);await next.click();
 assert.match(await loc('#driverSignals').innerText(),de?/Helligkeit/:/Illuminance/);await fit();
 await loc('#driverSignals input[value="light.lux"]').check();await next.click();
 await reject('#driverTime',['-1','1.5','10000']);
 await loc('#driverTime').fill('9999');await next.click();
 await loc('#driverReview').waitFor();assert.match(await loc('#driverReview').innerText(),/9[., ]?999/);
 // A late field change needs a new review before a file can be generated.
 await page.evaluate(()=>{el('driverTime').value='26';el('driverDownload').click();});
 assert.match(await loc('#driverReview').innerText(),/26 ms/);
 assert.equal(await loc('#driverReceipt').innerText(),'');
 await click('#driverBack');assert.equal(await loc('#driverTime').inputValue(),'26');
 await loc('#driverTime').fill('25');await next.click();await fit();
 const review=await loc('#driverReview').innerText();
 assert(review.includes(model)&&review.includes(hex)&&review.includes('25'));
 assert.match(await download.innerText(),de?/Treiberentwurf herunterladen/:/Download driver draft/);
 const [file]=await Promise.all([page.waitForEvent('download'),download.click()]);
 assert.deepEqual(fs.readFileSync(await file.path()),Buffer.from(patch));
 await click('#driverClose');await click('#openDriverWizard');await click('#driverSample');
 await loc('#driverReview').waitFor();await fit();
 // A review row edits just one field, including in the example.
 assert(await loc('#driverExample').isVisible());
 await loc('#driverFields button').first().click();
 await loc('#driverModel').fill('SHT41');
 const old=await setup.elementHandle();
 await loc('#driverModel').fill(model);
 assert.equal(await dialog.locator('[data-driver-source]').count(),0);
 await old.evaluate(node=>node.click());
 await next.click();
 await loc('#driverReview').waitFor();
 assert(await loc('#driverExample').isVisible());
 assert((await loc('#driverFields').innerText()).includes(model));
 d.boot_session_id='1234567890abcdef';await refresh(page);
 await loc('#driverReload').waitFor();assert(await download.isHidden());
 await click('#driverReload');await loc('#driverModel').waitFor();
 await page.keyboard.press('Escape');assert(await dialog.isHidden());
 // A miss in the existing guide should carry the model into the wizard.
 await click('#sensorGuide summary');await loc('#driverMatches .row').first().waitFor();
 await loc('#driverSearch').fill(model);await click('#driverCreate');
 await loc('#driverModel').waitFor();assert.equal(await loc('#driverModel').inputValue(),model);
 await click('#driverClose');
 assert.deepEqual(downloads,[model.toLowerCase()+'.patch']);
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']]){
   await exercise(browser,width,lang);console.log('Graphical I²C driver setup and patch parity passed',lang,width);
  }
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
