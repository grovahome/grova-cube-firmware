// Unit conversion is a local preview. It must leave the canonical binding draft intact.
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const path=require('node:path');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
d.mqtt={...d.mqtt,connected:true,inputs_ok:true,inputs:[]};
d.time_synced=true;
const node='001122AA55FF',tool=path.resolve(__dirname,'../../tools/founder_sensor_node.py');
const descriptor=execFileSync(process.env.PYTHON||'python',['-S',tool,'describe',d.cube_id,node,'distance.mm']);

async function exercise(browser,width,lang){
 const de=lang==='de',errors=[],writes=[];
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){
   writes.push([req.method(),url.pathname]);
   return route.fulfill({status:403,json:{}});
  }
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector),signal=loc('#mqttInputSignal'),unit=loc('#gatewayInputUnit');
 const input=loc('#gatewayInputValue'),output=loc('#gatewayUnits [role=status]'),help=loc('#gatewayUnits small');
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!historyBusy);
 await loc('#nav-sensors').click();await loc('#addMqttSensor').click();
 await signal.selectOption('climate.humidity_pct');
 assert(await loc('#gatewayUnits').isHidden());
 await signal.selectOption('climate.temperature_c');
 assert(await input.isHidden());
 await loc('#gatewayUnits summary').click();
 assert.match(await help.innerText(),de?/Gateway muss in C senden/:/gateway must publish in C/);
 assert.match(await help.innerText(),/--input-unit F/);
 for(const [raw,converted] of [['-112','-80'],['32','0'],['77','25'],['302','150']]){
  await input.fill(raw);assert.equal(await output.innerText(),raw+' °F → '+converted+' °C');
 }
 await input.fill('303');
 assert.match(await output.innerText(),/-80.*150/);
 await signal.selectOption('climate.pressure_hpa');
 assert.equal(await output.innerText(),'101300 Pa → 1013 hPa');
 await unit.selectOption('kPa');
 assert.equal(await output.innerText(),(de?'101,3':'101.3')+' kPa → 1013 hPa');
 await input.fill('101,3');
 assert.equal(await output.innerText(),(de?'101,3':'101.3')+' kPa → 1013 hPa');
 await loc('#mqttSensorFile').setInputFiles({name:'sensor.json',mimeType:'application/json',buffer:descriptor});
 const review=loc('#mqttSensorReview').filter({hasText:node});
 await review.waitFor();
 assert.equal(await output.innerText(),'35 cm → 350 mm');
 await unit.selectOption('m');
 assert.match(await help.innerText(),/--input-unit m/);
 assert.equal(await output.innerText(),(de?'0,35':'0.35')+' m → 350 mm');
 for(const raw of ['',' ','NaN','0xf','1,2.3','<a>','Infinity']){
  await input.fill(raw);assert.match(await output.innerText(),de?/Zahl/:/number/);
 }
 await input.fill('100.01');
 assert.match(await output.innerText(),/100000 mm/);
 await input.fill('0.875');
 await input.press('Enter');
 await refresh(page);
 assert.equal(await input.inputValue(),'0.875');
 assert.equal(await unit.inputValue(),'m');
 assert.equal(await output.innerText(),(de?'0,875':'0.875')+' m → 875 mm');
 await loc('#uiLanguage').selectOption(de?'en':'de');
 assert.equal(await output.innerText(),(de?'0.875':'0,875')+' m → 875 mm');
 assert.equal(await input.inputValue(),'0.875');
 assert(await review.isVisible());
 assert.equal(await loc('#mqttInputId').inputValue(),JSON.parse(descriptor).input_id);
 assert.equal(JSON.parse(await loc('#mqttInputPayload').innerText()).unit,'mm');
 assert(await loc('#addMqttInput').isEnabled());
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.deepEqual(writes,[]);assert.deepEqual(errors,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('Gateway unit previews passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
