// Exercise the bundled QR encoder and decoder on the same origin as the
// dashboard. No camera, internet access or physical Core is needed.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const blank=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
const lm75File=path.resolve(__dirname,'../../profiles/sensors/LM75B.grovasensor');
const lm75=JSON.parse(fs.readFileSync(lm75File,'utf8'));
const key='grova.sensor-library.v1';

async function exercise(browser,width,lang){
 const d=structuredClone(blank),errors=[],writes=[];
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600});
 page.setDefaultTimeout(8000);
 page.on('pageerror',error=>{errors.push(error.message);console.error(error.message);});
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 const loc=sel=>page.locator(sel),click=sel=>loc(sel).click();
 const fit=async()=>assert(await page.evaluate(()=>[...document.querySelectorAll('dialog[open]')]
  .every(d=>d.scrollWidth<=d.clientWidth)&&document.documentElement.scrollWidth<=innerWidth));
 const idle=()=>page.waitForFunction(()=>connected&&!statusBusy&&!busy);
 const open=async()=>{
  await idle();
  await click('#nav-sensors');await click('#openDriverWizard');await click('#profileLibrary');
  await loc('#librarySearch').waitFor();
 };
 const stored=()=>page.evaluate(k=>JSON.parse(localStorage.getItem(k)),key);
 const file=async selector=>{
  const [download]=await Promise.all([page.waitForEvent('download'),click(selector)]);
  return fs.readFileSync(await download.path());
 };
 const png=buffer=>({name:'QR.png',mimeType:'image/png',buffer});
 const profiles={revision:0,capacity:4,ready:true,items:[],job:{state:'idle'}};
 const drivers=[{model:'VL53L0X',address:0x29,signals:['distance.mm']},
  {model:'SHT4x',address:0x44,signals:['climate.temperature_c','climate.humidity_pct']}];
 await page.route(/^https?:/,route=>{
  const req=route.request(),url=new URL(req.url());
  const reply=json=>route.fulfill({json});
  if(url.hostname!=='grova.test'){errors.push(req.url());return route.abort();}
  if(req.method()!=='GET'){
   const data=req.postDataJSON();writes.push(data);
   if(data.action==='scan'){
    profiles.job={id:data.id,state:'done',found:[{channel:5,address:79},{channel:3,address:72}]};
    return reply({ok:true});
   }
   return reply({ok:false});
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return reply(d);
  if(url.pathname==='/api/v1/history')return reply({samples:[],series:[]});
  if(url.pathname==='/api/v1/sensors/descriptors')
   return reply({version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,items:[],
    i2c_drivers:drivers,sensor_profiles:profiles});
  return route.fulfill({status:404,json:{}});
 });
 await page.goto('http://grova.test/');await open();await fit();
 const search=loc('#librarySearch'),filter=loc('#libraryFilter');
 const hits=loc('.library-card:visible');
 assert.equal(await hits.count(),4);
 await click('.library-more');
 assert.equal(await hits.count(),6);
 await search.fill(lang==='de'?'Licht':'light');
 assert.equal(await hits.count(),1);
 await search.fill('Nonexistent');
 assert.equal(await hits.count(),0);
 await click('.library-create');
 assert.equal(await loc('#profileModel').inputValue(),'Nonexistent');
 assert(await loc('#profileActions .library-save').isDisabled());
 await click('#profileBack');await click('#profileLibrary');
 await search.fill(lang==='de'?'NXP Temperatur':'nxp temperature');
 assert.equal(await hits.count(),1);
 await hits.locator('summary').click();await fit();
 assert.deepEqual(await hits.locator('dt').allTextContents(),['VCC','GND','SDA','SCL']);
 assert.equal(await hits.locator('svg').count(),1);
 await search.fill('SHT41');
 assert.equal(await hits.count(),1);
 await search.fill('STMicroelectronics');
 await hits.locator('summary').click();
 assert.match(await hits.innerText(),/30…2000 mm/);
 await click('[data-driver-model="VL53L0X"]');
 assert.equal(await loc('#driverModel').inputValue(),'VL53L0X');
 assert.match(await loc('#driverRecognition').innerText(),/VL53L0X/);
 await loc('#driverModel').fill('');await click('#profileLibrary');
 await click('[data-profile-model="LM75B"]');
 assert.deepEqual(JSON.parse(await file('#profileExport')),lm75);
 assert.equal(await loc('#profileChannel').inputValue(),'');
 assert(await loc('#profileTest').isDisabled());
 await click('#profileActions .library-save');
 const dialog=loc('.library-dialog[open]'),fields=dialog.locator('input');
 const title=lang==='de'?'Mein Fühler':'My probe';
 await fields.nth(0).fill(title);await fields.nth(1).fill('Müller');
 await fields.nth(2).fill('<b>3.3 V</b>');await fit();
 await click('.library-store');
 assert.deepEqual(await stored(),[{name:title,maker:'Müller',note:'<b>3.3 V</b>',profile:lm75}]);
 await click('#profileActions .library-save');
 await fields.nth(0).fill(title);await click('.library-store');
 assert(await dialog.locator('.library-error').isVisible());
 assert.equal((await stored()).length,1);
 await click('.library-close');
 await page.reload();await open();
 await filter.selectOption('mine');assert.equal(await hits.count(),1);
 await search.fill('mueller');assert.equal(await hits.count(),1);
 await hits.locator('summary').click();
 assert.match(await hits.innerText(),/<b>3.3 V<\/b>/);
 assert.equal(await hits.locator('b').count(),0);
 await hits.locator('.library-share').click();await fit();
 const image=await file('.library-png');
 assert.equal(image.subarray(1,4).toString(),'PNG');
 assert.deepEqual(JSON.parse(await file('.library-file')),lm75);
 await click('.library-close');
 await click('#libraryQR');await fit();
 const photo=dialog.locator('input[type=file]:not([capture])');
 assert.equal(await dialog.locator('[capture]').getAttribute('capture'),'environment');
 await photo.setInputFiles(png(Buffer.from('not an image')));
 await dialog.locator('.library-error').waitFor();
 await photo.setInputFiles(png(image));
 await loc('#profileModel').waitFor();
 assert.equal(await loc('#profileModel').inputValue(),'LM75B');
 assert.deepEqual(JSON.parse(await file('#profileExport')),lm75);
 assert.equal(await loc('#profileChannel').inputValue(),'');
 assert(await loc('#profileTest').isDisabled());
 assert.deepEqual(writes,[]);
 await click('#profileBack');await click('#profileLibrary');await click('#libraryQR');
 const qrText=dialog.locator('textarea');
 for(const bad of ['https://grova.test/',JSON.stringify({...lm75,channel:2}),
   JSON.stringify({...lm75,address:41}),JSON.stringify(lm75).replace('{','{"address":79,')]){
  await qrText.fill(bad);await click('.library-check');
  assert(await dialog.locator('.library-error').isVisible());
 }
 await qrText.fill('GROVA:BH1750');await click('.library-check');
 assert.equal(await loc('#profileHeading').innerText(),'BH1750');
 await click('#profileBack');await click('#profileLibrary');
 const [picker]=await Promise.all([page.waitForEvent('filechooser'),click('#libraryImport')]);
 await picker.setFiles(lm75File);await loc('#profileModel').waitFor();
 assert.deepEqual(JSON.parse(await file('#profileExport')),lm75);
 await click('#profileBack');
 assert.deepEqual(writes,[]);
 await click('#profileScan');
 await click('[data-suggested-template="'+title+'"]');
 assert.equal(await loc('#profileChannel').inputValue(),'5');
 assert.equal(await loc('#profileAddress').inputValue(),'0x4F');
 assert.deepEqual(JSON.parse(await file('#profileExport')),lm75);
 await click('#profileBack');
 await click('[data-suggested-template="LM75B"]');
 assert.equal(await loc('#profileChannel').inputValue(),'3');
 assert.equal(await loc('#profileAddress').inputValue(),'0x48');
 await click('#profileBack');await click('#profileBack');
 await click('#profileLibrary');
 await filter.selectOption('mine');
 await hits.locator('summary').click();
 await hits.locator('.library-edit').click();await fields.nth(1).fill('NXP');
 await click('.library-store');
 assert.equal((await stored())[0].maker,'NXP');
 await filter.selectOption('mine');await hits.locator('summary').click();
 await hits.locator('.library-remove').click();await click('.library-close');
 assert.equal((await stored()).length,1);
 await hits.locator('.library-remove').click();await click('.library-confirm');
 assert.deepEqual(await stored(),[]);
 await click('[data-profile-model="BH1750"]');
 await page.evaluate(k=>{
  const original=Storage.prototype.setItem;
  Storage.prototype.setItem=function(name,value){
   if(name===k)throw new DOMException('storage blocked','QuotaExceededError');
   return original.call(this,name,value);
  };
 },key);
 await click('#profileActions .library-save');await click('.library-store');
 assert(await dialog.locator('.library-error').isVisible());
 assert.deepEqual(await stored(),[]);
 // A new boot invalidates even the local overlay before it can apply data.
 d.boot_session_id='0000000000000088';await refresh(page);
 await dialog.waitFor({state:'hidden'});
 assert.deepEqual(writes.map(p=>p.action),['scan']);
 assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']]){
   await exercise(browser,width,lang);console.log('Sensor library passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
