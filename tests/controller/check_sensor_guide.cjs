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
 {model:'SCD41',address:98,signals:['climate.co2_ppm']},
 {model:'VL53L0X',address:41,signals:['distance.mm']},
 {model:'BME280',address:118,signals:['climate.temperature_c','climate.humidity_pct','climate.pressure_hpa']},
 {model:'BMP280',address:118,signals:['climate.temperature_c','climate.pressure_hpa']},
 ...[8,79].map(address=>({model:'AnotherChip',address,signals:['light.lux']}))
];
function detected(type,address,channel){
 const bus=channel<0?'root0':'ch'+channel;
 const source=type+'@'+bus+'/0x'+address.toString(16).padStart(2,'0').toUpperCase();
 return {type,address,channel,source,ready:true,valid:true,
  signals:[{id:'climate.temperature_c',unit:'C',quality:'OK',valid:true,value:21,age_ms:10}]};
}
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[],de=lang==='de';
 d.devices=[];
 let role,reads=0,reply={};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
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
 const name='X'.repeat(32);
 await page.addInitScript(({language,cube,name})=>{
  localStorage.setItem('grova.uiLanguage',language);
  localStorage.setItem('grova.sensor-name.v1:'+cube+':SHT4x@ch4/0x44',name);
  localStorage.setItem('grova.sensor-name.v1:'+cube+':SHT4x@ch3/0x44','Süd Gewächshaus 4 0x45');
  localStorage.setItem('grova.sensor-name.v1:'+cube+':SHT4x@ch7/0x44','Süd Außen');
  const interval=window.setInterval.bind(window);
  window.setInterval=(callback,...args)=>callback.name==='pollStatus'?0:interval(callback,...args);
 },{language:lang,cube:d.cube_id,name});
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!statusBusy);
 await loc('#nav-sensors').click();
 assert.equal(reads,0);
 await heading.click();await results.locator('.row').first().waitFor();
 assert.equal(await results.locator('.row').count(),6);
 assert.match(await results.innerText(),/SHT4x.*SHT41.*0x44.*0x45/s);
 assert.match(await loc('#sensorGuide').innerText(),de?/Spannung und Pinbelegung/:/voltage and pinout/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await loc('#sensorGuide').screenshot({path:args['--screenshots']+'/guide-'+lang+'-'+width+'.png'});
 for(const [query,model] of [['SHT41','SHT4x'],['STMicroelectronics','VL53L0X'],['vl53l0x','VL53L0X'],[de?'Abstand':'Distance','VL53L0X'],
  ['CO₂','SCD41'],['co2','SCD41'],['0X29','VL53L0X'],['0x4f','AnotherChip'],['0X08','AnotherChip'],['SHt41  sht4x 0X45','SHT4x'],
  ['0X29 '+(de?'Abstand':'Distance'),'VL53L0X']]){
  await search.fill(query);
  assert.equal(await results.locator('.row').count(),1);
  assert((await results.innerText()).includes(model));
 }
 await search.fill('0x76');
 assert.equal(await results.locator('.row').count(),2);
 const humidity=de?/Luftfeuchtigkeit/:/Relative humidity/;
 assert.match(await results.getByText('BME280',{exact:false}).locator('..').innerText(),humidity);
 assert.doesNotMatch(await results.getByText('BMP280',{exact:false}).locator('..').innerText(),humidity);
 const target=source=>results.locator('[data-guide-source="'+source+'"]');
 const bmp=detected('BMP280',118,2),bme=detected('BME280',118,5);
 const first=detected('SHT4x',68,4),second=detected('SHT4x',69,4);
 const root={...detected('AnotherChip',8,-1),signals:[{id:'light.lux',unit:'lx',value:50,valid:true,quality:'OK'}]};
 const identifying={...detected('BME280',118,0),source:'',ready:false};
 const unready={...detected('BME280',118,1),ready:false};
 const inconsistent={...detected('BME280',118,7),type:'BMP280'};
 d.devices=[first,second,bmp,bme,root,identifying,unready,inconsistent];
 await refresh(page);assert.equal(reads,1);
 assert.equal(await results.getByRole('button').count(),2);
 assert.match(await target(bmp.source).getAttribute('aria-label'),/^BMP280 .*2 .*0x76/);
 assert.match(await target(bme.source).getAttribute('aria-label'),/^BME280 .*5 .*0x76/);
 await search.fill('bme 0x76');
 assert.equal(await results.getByRole('button').count(),1);
 await target(bme.source).click();
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),bme.source);
 await search.fill('ShT41');
 assert.equal(await results.getByRole('button').count(),2);
 assert((await target(first.source).innerText()).includes(name));
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await loc('#sensorGuide').screenshot({path:args['--screenshots']+'/ports-'+width+'.png'});
 // Two named sensors share both the model and address. Test mixed queries
 // against each real port, including digits that also occur in the names.
 const greenhouse=detected('SHT4x',68,3),outdoor=detected('SHT4x',68,7);
 d.devices.push(greenhouse,outdoor);
 await refresh(page);
 await search.fill('Süd');
 assert.equal(await results.getByRole('button').count(),2);
 for(const query of ['SHT41 Anschluss 3','Port 3 0x44','ch3','Sued Gewaechshaus','sud gewachshaus',
                     'SÜD i²c-port 3',de?'Gewächshaus Temperatur':'gewächshaus temperature']){
  await search.fill(query);
  assert.equal(await results.locator('.row').count(),1,query);
  assert.equal(await results.getByRole('button').getAttribute('data-guide-source'),greenhouse.source,query);
  assert.doesNotMatch(await results.locator('.row>span').first().innerText(),/0x45/);
 }
 await search.fill('Aussen ch7');
 assert.equal(await results.getByRole('button').getAttribute('data-guide-source'),outdoor.source);
 for(const query of ['port 3 0x45','Süd 0x45','süd Anschluss 4','ch3 außen','0x76 ch7','port 8','ch0']){
  await search.fill(query);
  assert.equal(await results.locator('.row').count(),0,query);
 }
 // A new name applies to an open search without waiting for another status poll.
 await search.fill('Aussen');
 await loc('#sensorList article[data-sensor-source="'+outdoor.source+'"] .sensor-settings-toggle').click();
 await loc('#sensorCard [data-name-source="'+outdoor.source+'"]').click();
 await loc('dialog.sensor-name-editor input').fill('Nord');
 await loc('dialog.sensor-name-editor button.primary').click();
 assert.equal(await results.locator('.row').count(),0);
 await search.fill('nord');
 assert.equal(await results.getByRole('button').getAttribute('data-guide-source'),outdoor.source);
 await search.fill('SHT41 0x45');
 assert.equal(await results.getByRole('button').count(),1);
 assert.doesNotMatch(await results.innerText(),/0x44/);
 await target(second.source).focus();
 const button=await target(second.source).elementHandle();
 second.signals[0].value=25;
 await refresh(page);
 assert(await button.evaluate(node=>node===document.activeElement));
 second.binding_required=true;
 await refresh(page);
 assert.match(await target(second.source).innerText(),de?/Messwerte gesperrt/:/Readings blocked/);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.guideSource),second.source);
 d.devices=[first,root];
 await refresh(page);
 assert.equal(await results.getByRole('button').count(),0);
 assert.equal(await page.evaluate(()=>document.activeElement.id),'driverSearch');
 assert.match(await results.innerText(),/SHT4x/); // supported even after disconnection
 await search.fill('sued');
 assert.equal(await results.locator('.row').count(),0); // remembered display names are not live sources
 await search.fill('0x08');
 assert.match(await target(root.source).innerText(),de?/Systembus.*0x08/:/System bus.*0x08/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.equal(reads,1);
 // A timed-out status must invalidate the jump even before the timer updates the UI.
 assert(await target(root.source).evaluate(link=>{
  setupReceivedAt=performance.now()-10000;
  link.click();
  updateOnboarding();
  return !document.activeElement.dataset.sensorSource&&!el('driverMatches').childElementCount;
 }));
 await refresh(page);await target(root.source).waitFor();
 await target(root.source).click();
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),root.source);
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
  {i2c_drivers:[{model:'<b>',address:41,signals:['light.lux']}]},{i2c_drivers:null},{i2c_drivers:[drivers[0],drivers[0]]}]){
  reply=malformed;await retry.click();await retry.waitFor();
  assert.equal(await results.innerText(),'');assert(await gateway.isHidden());
 }
 reply={i2c_drivers:drivers.slice(-1)};
 await retry.click();await results.locator('.row').first().waitFor();
 assert.equal(await results.locator('.row').count(),1);
 assert.match(await results.innerText(),/AnotherChip/);
 await search.fill('unknown');
 role='viewer';await refresh(page);assert(await gateway.isHidden());
 await search.fill('AnotherChip');
 assert.equal(await results.getByRole('button').count(),0); // only 0x4F on this boot
 await search.fill('unknown');
 // Once paired, loss of a role header must never expose unpaired input setup.
 role=undefined;await refresh(page);assert(await gateway.isHidden());
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1280,'de']]){
   await exercise(browser,width,lang);
   console.log('I²C guide passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
