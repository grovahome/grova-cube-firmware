// Inspect one local status at a time. No uploader or controller is involved.
const fs=require('node:fs'),assert=require('node:assert/strict');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const refresh=require('./refresh_fixture.cjs');
const html=fs.readFileSync('src/controller/page.h','utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
(async()=>{
 const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
 try{
  const d=JSON.parse(fs.readFileSync(args['--blank'],'utf8')),errors=[],writes=[];
  const page=await browser.newPage({viewport:{width:390,height:800}});
  page.on('pageerror',error=>errors.push(error.message));
  let offline=false;
  d.firmware_elf_sha256='ab'.repeat(32);
  d.firmware_image_sha256='cd'.repeat(32);
  d.firmware_ota={running_slot:'ota_1',state:'valid',acceptance:'accepted'};
  d.boot_nvs={total_entries:630,free_entries:127,used_entries:377,namespace_count:4};
  d.local_records={profile_phase:[0,0],usage_meters:[0,0],sensor_offsets:[1,123456789]};
  await page.route('**/*',route=>{
   const req=route.request(),url=new URL(req.url());
   if(req.method()!=='GET')writes.push(req.method()+' '+url.pathname);
   if(url.pathname==='/api/v1/status')return offline?route.abort('connectionfailed'):route.fulfill({json:d});
   if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
   return route.fulfill({json:{}});
  });
  await page.goto('http://grova.test/');
  await refresh(page);
  await page.click('#nav-settings');
  await page.getByText('Erweitert',{exact:true}).click();
  await page.getByText('Diagnose & Ausgangstests',{exact:true}).click();
  const read=()=>page.locator('#system').innerText();
  const current=async()=>{await refresh(page);return read();};
  const initial=await current();
  assert(initial.includes(d.firmware_image_sha256),'missing running image');
  assert(initial.includes(d.firmware_elf_sha256));
  assert.match(initial,/ota_1 · gültig/);
  assert.match(initial,/Anwendung akzeptiert/);
  assert.match(initial,/377 belegt · 127 frei · 630 gesamt · 4 Namensräume/);
  assert.match(initial,/1 gespeichert · 2 leer/);
  assert(!initial.includes('123456789'));
  for(const width of [320,390,1080]){
   await page.setViewportSize({width,height:800});
   assert(await page.locator('#bootEvidence').evaluate(el=>el.scrollWidth<=el.clientWidth));
  }
  const exported=await page.evaluate(()=>{
   const original=downloadJson;
   try{
    let result;
    downloadJson=(data,name,limit,indent)=>{
     result=JSON.stringify(data,null,indent);
     if(new Blob([result]).size>limit)throw Error('diagnostic size');
     return true;
    };
    downloadDiagnostics();
    return result;
   }finally{downloadJson=original;}
  });
  assert(exported.includes(d.firmware_elf_sha256));
  assert(!exported.includes(d.firmware_image_sha256));
  assert.doesNotMatch(exported,/boot_nvs|local_records|123456789|profile_phase|usage_meters/);
  delete d.firmware_ota.acceptance;
  assert.match(await current(),/Keine Angabe zur Annahme/);
  d.firmware_ota.acceptance='accepted';
  d.firmware_ota.state='pending_verify';
  assert.doesNotMatch(await current(),/Anwendung akzeptiert/);
  d.firmware_ota.acceptance='confirmation_failed';
  d.firmware_image_sha256='0'.repeat(64);
  d.firmware_elf_sha256=d.firmware_image_sha256;
  d.boot_nvs.free_entries=254;
  d.local_records.sensor_offsets=null;
  const failed=await current();
  assert.match(failed,/Bestätigung fehlgeschlagen/);
  assert(!failed.includes(d.firmware_image_sha256));
  assert.doesNotMatch(failed,/377 belegt|1 gespeichert/);
  assert.match(failed,/Nicht lesbar/);
  d.local_records={profile_phase:[3,22],usage_meters:[2,33],sensor_offsets:[0,0]};
  d.profile_phase={settings_ok:true,revision:3,count:1,active_s:13,saved_active_s:12,unsaved:true,armed:true,counting:false};
  const meter={output:'OUT5_1',state:'counting',on_ms:1,saved_on_ms:0,starts:1,saved_starts:0,
   unit:'mL',rate_milli:1000,threshold_milli:5000};
  d.usage_meters={settings_ok:true,revision:2,items:[meter]};
  assert.equal((await current()).split('Ungespeicherte Änderungen').length-1,2);
  assert.equal(await page.evaluate(()=>connected&&el('meterSave').disabled),true);
  meter.estimated=0;
  d.profile_phase.unsaved=false;
  d.profile_phase.active_s=12;
  meter.on_ms=0;
  meter.starts=0;
  assert.doesNotMatch(await current(),/Ungespeicherte Änderungen/);
  meter.state='assignment_changed';
  d.profile_phase.revision=4;
  assert.equal((await current()).split('Stand nicht prüfbar').length-1,2);
  offline=true;
  assert.doesNotMatch(await current(),/Bestätigung fehlgeschlagen|2 gespeichert/);
  offline=false;
  d.firmware_ota={running_slot:'ota_0',state:'valid'};
  assert.match(await current(),/ota_0 · gültig/);
  assert.deepEqual(writes,[]);
  assert.deepEqual(errors,[]);
  console.log('Local boot evidence, progress warnings and diagnostic privacy passed.');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
