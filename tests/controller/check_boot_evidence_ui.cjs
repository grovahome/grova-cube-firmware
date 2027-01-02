// Inspect one local status at a time. No uploader or controller is involved.
const fs=require('node:fs'),assert=require('node:assert/strict');
const args={};for(let i=2;i<process.argv.length;i+=2)args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');
const refresh=require('./refresh_fixture.cjs');
const html = require('./dashboard_source.cjs').loadDashboard();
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
  delete d.pump_records; // Status before .484
  delete d.settings_checks.sensor_profiles; // Legacy status with three local records.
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
  assert.doesNotMatch(initial,/Pumpenschutz im Speicher/);
  assert(initial.includes(d.firmware_image_sha256),'missing running image');
  assert(initial.includes(d.firmware_elf_sha256));
  assert.match(initial,/ota_1 · gültig/);
  assert.match(initial,/Anwendung akzeptiert/);
  assert.match(initial,/377 belegt · 127 frei · 630 gesamt · 4 Namensräume/);
  assert.match(initial,/1 gespeichert · 2 leer/);
  assert(!initial.includes('123456789'));
  d.settings_checks.sensor_profiles=true;
  assert.match(await current(),/Nicht lesbar/);
  d.local_records.sensor_profiles=[1,987654321];
  const withProfiles=await current();
  assert.match(withProfiles,/2 gespeichert · 2 leer/);
  assert(!withProfiles.includes('987654321'));
  d.local_records.sensor_profiles=null;
  assert.match(await current(),/Nicht lesbar/);
  delete d.settings_checks.sensor_profiles;
  delete d.local_records.sensor_profiles;
  const language=page.locator('#bootLanguage');
  const evidence=page.locator('#bootEvidence');
  assert.equal(await language.inputValue(),'de');
  assert(await page.evaluate(()=>Object.values(bootCaptions).every(pair=>
   pair.length===2&&pair.every(text=>typeof text==='string'&&text.trim()))));
  d.boot_nvs.total_entries=12345;
  d.pump_records={manual_events:[1,345678901],scheduled_runs:[3,345678902],pump_budget:[0,0]};
  d.reset_reason='SOFTWARE';
  d.ota_last_error='IMAGE';
  d.ota_failure_count=1;
  d.ota_last_failed_transfer={written_bytes:1024,total_bytes:1024};
  await refresh(page);
  assert.match(await evidence.innerText(),/12\.345 gesamt/);
  assert.match(await evidence.innerText(),/Pumpenschutz.*Schema 3.*Wiederherstellung/s);
  assert.doesNotMatch(await evidence.innerText(),/34567890[12]/);
  await language.selectOption('en');
  await language.focus();
  assert.equal(await evidence.getAttribute('lang'),'en');
  assert.equal(await page.locator('#eventLanguage').inputValue(),'de');
  const translated=await evidence.innerText();
  for(const text of ['Boot slot (SDK)','ota_1 · valid','Software restart','Application accepted',
                     '12,345 total','Could not verify Founder firmware','1,024 of 1,024 bytes written',
                     'Running image (SHA-256)',d.firmware_image_sha256,'Pump protection','Schema 3',
                     'recovery image','Daily budget','Unused'])assert(translated.includes(text),text);
  assert.equal(await page.evaluate(()=>bootText('missingKey')),'Unknown');
  assert.equal(await page.evaluate(()=>localStorage.getItem('grova.bootLanguage')),'en');
  d.firmware_ota.sdk_only=true;
  await refresh(page);
  assert.doesNotMatch(await evidence.innerText(),/Application accepted/);
  assert.match(await evidence.innerText(),/Cannot verify boot confirmation/);
  delete d.firmware_ota.sdk_only;
  d.ota_last_error='CONNECT';
  d.ota_last_failed_transfer.written_bytes=0;
  await refresh(page);
  assert.match(await evidence.innerText(),/0 of 1,024 bytes written/);
  d.ota_last_failed_transfer.written_bytes=123;
  for(const phase of ['CONNECT','IMAGE','PAUSE','TARGET','AUTH','BEGIN','UNKNOWN','constructor']){
   d.ota_last_error=phase;
   await refresh(page);
   assert.match(await evidence.innerText(),/Cannot verify OTA failure details/);
   assert.doesNotMatch(await evidence.innerText(),/bytes written/);
  }
  d.ota_last_error='RECEIVE';
  for(const count of [0,null,true,2**32]){
   d.ota_failure_count=count;
   await refresh(page);
   assert.match(await evidence.innerText(),/Cannot verify OTA failure details/);
   assert.doesNotMatch(await evidence.innerText(),/bytes written/);
  }
  d.ota_failure_count=1;
  await refresh(page);
  assert.match(await evidence.innerText(),/Receive failed.*123 of 1,024 bytes written/s);
  d.firmware_ota.state='constructor';
  await refresh(page);
  assert.match(await evidence.innerText(),/ota_1 · Unknown/);
  assert.doesNotMatch(await evidence.innerText(),/Application accepted/);
  assert(await language.evaluate(node=>node===document.activeElement));
  d.firmware_ota.state='valid';
  for(const width of [320,390,1080]){
   await page.setViewportSize({width,height:800});
   assert(await page.locator('#bootEvidence').evaluate(el=>el.scrollWidth<=el.clientWidth));
   assert(await page.locator('#bootLanguageBar').evaluate(el=>el.scrollWidth<=el.clientWidth));
  }
  await page.reload();
  await refresh(page);
  await page.click('#nav-settings');
  await page.getByText('Erweitert',{exact:true}).click();
  await page.getByText('Diagnostics and output tests',{exact:true}).click();
  await evidence.waitFor();
  assert.equal(await language.inputValue(),'en');
  assert.equal(await page.locator('#system').getAttribute('lang'),'en');
  assert.equal(await page.locator('#downloadDiagnostics').innerText(),'Download diagnostics');
  assert.equal(await page.locator('#otaWatchPanel').getAttribute('lang'),'en');
  assert.equal(await page.locator('#otaWatch').textContent(),'Start monitoring');
  assert.match(await evidence.innerText(),/Application accepted/);
  for(const pair of [null,[3],[true,0],[3,-1],[1,76],[0,7],[4,12]]){
   d.pump_records.scheduled_runs=pair;
   await refresh(page);
   assert.match(await evidence.innerText(),/Cannot verify pump protection/);
   assert.doesNotMatch(await evidence.innerText(),/Schema 3/);
  }
  d.pump_records.scheduled_runs=[2,678];
  d.equipment_storage_checks={scheduled_runs:false};
  await refresh(page);
  assert.match(await evidence.innerText(),/Cannot verify pump protection/);
  delete d.equipment_storage_checks;
  await refresh(page);
  assert.match(await evidence.innerText(),/Schema 2/);
  assert.doesNotMatch(await evidence.innerText(),/recovery image/);
  d.profile_phase={settings_ok:true,revision:0,count:0,unsaved:true};
  await refresh(page);
  assert.match(await evidence.innerText(),/Cannot verify progress/);
  delete d.profile_phase.unsaved;
  await refresh(page);
  assert.match(await evidence.innerText(),/No plan/);
  await language.selectOption('de');
  assert.match(await evidence.innerText(),/Kein Plan/);
  d.boot_nvs.total_entries=630;
  delete d.ota_last_error;
  delete d.ota_failure_count;
  delete d.ota_last_failed_transfer;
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
  assert.doesNotMatch(exported,/pump_records|345678901/);
  delete d.firmware_ota.acceptance;
  assert.match(await current(),/Keine Angabe zur Annahme/);
  d.firmware_ota.acceptance='accepted';
  d.firmware_ota.state='pending_verify';
  assert.doesNotMatch(await current(),/Anwendung akzeptiert/);
  d.firmware_ota.acceptance='confirmation_failed';
  d.ota_rollback='request_failed';
  assert.match(await current(),/Rückkehr fehlgeschlagen. Ausgänge gesperrt/);
  d.ota_rollback='unavailable';
  assert.match(await current(),/Rückkehr nicht bestätigt/);
  d.ota_rollback='returned';
  assert.doesNotMatch(await current(),/Vorherige Firmware gestartet/);
  delete d.ota_rollback;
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
  meter.on_ms=meter.saved_on_ms=1;
  assert.match(await current(),/Stand nicht prüfbar/);
  assert.deepEqual(await page.evaluate(item=>{
   const saved={...item,starts:1,saved_starts:1};
   return [{on_ms:0},{starts:0},{on_ms:2},{starts:2},{starts:2,on_ms:2},
    {state:'saved',starts:2},{starts:0xffffffff}].map(change=>validMeterWindow({...saved,...change}));
  },meter),[false,false,false,true,true,false,false]);
  meter.on_ms=meter.saved_on_ms=0;
  meter.state='assignment_changed';
  d.profile_phase.revision=4;
  assert.equal((await current()).split('Stand nicht prüfbar').length-1,2);
  offline=true;
  assert.doesNotMatch(await current(),/Bestätigung fehlgeschlagen|2 gespeichert/);
  await language.selectOption('en');
  assert.equal(await evidence.count(),0);
  assert.match(await page.locator('#bootUnavailable').innerText(),/Current boot data unavailable/);
  offline=false;
  d.firmware_ota={running_slot:'ota_0',state:'valid'};
  assert.match(await current(),/ota_0 · valid/);
  assert(await page.locator('#bootUnavailable').isHidden());
  assert.match(await evidence.innerText(),/Acceptance not reported/);
  d.ota_rollback='returned';
  assert.match(await current(),/Update failed. Previous firmware started/);
  await page.evaluate(()=>setBootLanguage('unsupported'));
  assert.match(await evidence.innerText(),/ota_0 · gültig/);
  assert.match(await evidence.innerText(),/Vorherige Firmware gestartet/);
  d.ota_rollback='untrusted note';
  assert.doesNotMatch(await current(),/untrusted note|Vorherige Firmware gestartet/);
  assert.deepEqual(writes,[]);
  assert.deepEqual(errors,[]);
  console.log('Local boot evidence, progress warnings and diagnostic privacy passed.');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
