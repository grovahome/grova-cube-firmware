// Port links are read-only and resolve exact sources, even when two chips share a lane.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const refresh=require('./refresh_fixture.cjs');
const args={};
for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const html=require('./dashboard_source.cjs').loadDashboard();
const chip=(channel,address)=>({
 source:'SHT4x@'+(channel<0?'root0':'ch'+channel)+'/0x'+address.toString(16),type:'SHT4x',address,channel,
 ready:true,valid:true,signals:[{id:'climate.temperature_c',unit:'C',quality:'OK',valid:true,value:19}]
});
async function exercise(browser,width,lang){
 const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),de=lang==='de',errors=[],writes=[];
 const primary=chip(7,68),second=chip(7,69),pending={...chip(0,68),source:'',ready:false,valid:false,signals:[]};
 const configured=chip(3,68).source;
 d.devices=[chip(-1,68),primary,second,pending];
 d.virtual_climate={input_mode:'fixed',temperature_source:configured,humidity_source:configured,quality:'MISSING'};
 const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
 page.setDefaultTimeout(6000);
 page.on('pageerror',e=>errors.push(e.message));
 await page.route('**/*',route=>{
  const req=route.request(),url=new URL(req.url());
  if(req.method()!=='GET'||url.pathname==='/api/v1/control'){writes.push(url.pathname);return route.abort();}
  if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
  if(url.pathname==='/api/v1/status')return route.fulfill({json:d});
  if(url.pathname==='/api/v1/history')return route.fulfill({json:{samples:[],series:[]}});
  return route.fulfill({status:404,json:{}});
 });
 const name='X'.repeat(32);
 await page.addInitScript(({lang,key,name})=>{
  localStorage.setItem('grova.uiLanguage',lang);localStorage.setItem(key,name);
 },{lang,key:'grova.sensor-name.v1:'+d.cube_id+':'+primary.source,name});
 await page.goto('http://grova.test/');
 await page.waitForFunction(()=>connected&&!busy&&!statusBusy);
 await page.locator('#nav-sensors').click();
 const panel=page.locator('#sensorPorts'),grid=panel.locator('#sensorPortGrid'),ports=grid.locator(':scope > div');
 const target=source=>grid.locator('[data-port-source="'+source+'"]');
 assert(!await panel.evaluate(n=>n.open));
 await panel.locator('summary').click();await ports.first().waitFor();
 assert.equal(await ports.count(),8);assert.equal(await grid.getByRole('button').count(),3);
 assert.match(await ports.nth(0).innerText(),de?/Anschluss wird geprüft/:/Checking connection/);
 assert.doesNotMatch(await ports.nth(0).innerText(),/SHT4x/);
 assert.match(await ports.nth(1).innerText(),de?/Kein Sensor erkannt/:/No sensor detected/);
 assert.match(await target(configured).innerText(),de?/Konfiguriert/:/Configured/);
 assert.equal(await ports.nth(7).getByRole('button').count(),2);
 assert((await target(primary.source).innerText()).includes(name));
 assert.match(await target(second.source).innerText(),/0x45/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 if(args['--screenshots'])await panel.screenshot({path:args['--screenshots']+'/'+width+'.png'});
 await target(primary.source).focus();
 primary.valid=false;primary.signals=[];await refresh(page);
 assert.match(await target(primary.source).innerText(),de?/Warte auf Messwert/:/Waiting for a reading/);
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.portSource),primary.source);
 await page.keyboard.press('Enter');
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),primary.source);
 second.binding_required=true;await refresh(page);
 assert.match(await target(second.source).innerText(),de?/Messwerte gesperrt/:/Readings blocked/);
 await target(second.source).click();
 assert.equal(await page.evaluate(()=>document.activeElement.dataset.sensorSource),second.source);
 d.devices=[primary];await refresh(page);
 assert.match(await target(second.source).innerText(),de?/Nicht mehr erkannt/:/No longer detected/);
 d.boot_session_id='beefbeefbeefbeef';await refresh(page);
 assert.equal(await target(second.source).count(),0);
 d.i2c_root_scan.mux_state='isolation_required';await refresh(page);
 assert.equal(await ports.count(),0);
 assert.match(await panel.innerText(),de?/nicht erreichbar/:/unavailable/);
 d.i2c_root_scan.mux_state='available';await refresh(page);
 assert.equal(await ports.count(),8);
 assert(await page.evaluate(()=>{setupReceivedAt=performance.now()-10000;updateOnboarding();return el('sensorPorts').hidden;}));
 assert.deepEqual(errors,[]);assert.deepEqual(writes,[]);
 await page.close();
}
(async()=>{
 const browser=await chromium.launch({executablePath:args['--browser']});
 try{
  for(const [width,lang] of [[320,'de'],[390,'en'],[1440,'de']]){
   await exercise(browser,width,lang);console.log('Sensor ports passed',lang,width);
  }
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
