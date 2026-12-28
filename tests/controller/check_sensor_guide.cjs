// The guide comes from the current Core. Searching must never probe the bus or send commands.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const drivers=[
 ...[68,69].map(address=>({model:'SHT4x',address,signals:['climate.temperature_c','climate.humidity_pct']})),
 {model:'VL53L0X',address:41,signals:['distance.mm']},
 {model:'BME280',address:118,signals:['climate.temperature_c','climate.humidity_pct','climate.pressure_hpa']},
 {model:'BMP280',address:118,signals:['climate.temperature_c','climate.pressure_hpa']},
 {model:'AnotherChip',address:79,signals:['light.lux']}
];
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],de=lang==='de';
 d.devices=[];
 let role,reads=0,reply={};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:true,isMobile:true});
 page.setDefaultTimeout(6000);
 page.on('pageerror',error=>errors.push(error.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d,headers:role?{'X-GROVA-Role':role}:{}});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  if(url.pathname==='/api/v1/sensors/descriptors'){
   reads++;
   return route.fulfill({json:{version:1,cube_id:d.cube_id,boot_session_id:d.boot_session_id,
    items:[],i2c_drivers:drivers,...reply}});
  }
  return route.fulfill({status:404,json:{}});
 });
 const loc=selector=>page.locator(selector);
 const results=loc('#driverMatches'),search=loc('#driverSearch'),retry=loc('#driverRetry'),gateway=loc('#driverGateway');
 const heading=loc('#sensorGuide summary');
 await page.addInitScript(language=>localStorage.setItem('grova.uiLanguage',language),lang);
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 await loc('#nav-sensors').click();
 assert.equal(reads,0);
 await heading.click();await results.locator('.row').first().waitFor();
 assert.equal(await results.locator('.row').count(),5);
 assert.match(await results.innerText(),/SHT4x.*SHT41.*0x44.*0x45/s);
 assert.match(await loc('#sensorGuide').innerText(),de?/Spannung und Pinbelegung/:/voltage and pinout/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await loc('#sensorGuide').screenshot({path:args['--screenshots']+'/guide-'+lang+'.png'});
 for(const [query,model] of [['SHT41','SHT4x'],['vl53l0x','VL53L0X'],[de?'Abstand':'Distance','VL53L0X'],
  ['0X29','VL53L0X'],['0x4f','AnotherChip']]){
  await search.fill(query);
  assert.equal(await results.locator('.row').count(),1);
  assert((await results.innerText()).includes(model));
 }
 await search.fill('0x76');
 assert.equal(await results.locator('.row').count(),2);
 const humidity=de?/Luftfeuchtigkeit/:/Relative humidity/;
 assert.match(await results.getByText('BME280',{exact:false}).locator('..').innerText(),humidity);
 assert.doesNotMatch(await results.getByText('BMP280',{exact:false}).locator('..').innerText(),humidity);
 await refresh(page);assert.equal(reads,1);
 await search.fill('unknown');
 assert.match(await loc('#driverStatus').innerText(),de?/Kein Treffer/:/No match/);
 assert(await gateway.isVisible());
 await gateway.click();
 assert(await loc('#mqttInputId').isVisible());
 await loc('#nav-sensors').click();await search.fill('');
 // A reboot invalidates the previous list. A mismatched or malformed response cannot replace it.
 reply={boot_session_id:d.boot_session_id};d.boot_session_id='1122334455667788';await refresh(page);
 await retry.waitFor();assert.equal(await results.innerText(),'');
 for(const malformed of [{cube_id:'grova-core-111122223333'},{i2c_drivers:[{...drivers[0],address:0}]},
  {i2c_drivers:[{model:'<b>',address:41,signals:['light.lux']}]},{i2c_drivers:null}]){
  reply=malformed;await retry.click();await retry.waitFor();
  assert.equal(await results.innerText(),'');assert(await gateway.isHidden());
 }
 reply={i2c_drivers:drivers.slice(-1)};
 await retry.click();await results.locator('.row').first().waitFor();
 assert.equal(await results.locator('.row').count(),1);
 assert.match(await results.innerText(),/AnotherChip/);
 await search.fill('unknown');
 role='viewer';await refresh(page);assert(await gateway.isHidden());
 // Once paired, loss of a role header must never expose unpaired input setup.
 role=undefined;await refresh(page);assert(await gateway.isHidden());
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en']]){
   await exercise(browser,width,lang);
   console.log('I²C guide passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
