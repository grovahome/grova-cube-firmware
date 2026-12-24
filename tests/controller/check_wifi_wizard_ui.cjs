// Setup-page acceptance with simulated networking and generated credentials only.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const args = {};
for (let i=2; i<process.argv.length; i+=2) args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');

async function checkRepeatedNetwork(browser,html,ip,setup){
  const page=await browser.newPage();
  try{
    const refresh=require('./refresh_fixture.cjs').bind(null,page,{wifi:true});
    const old='1'.repeat(16),current='2'.repeat(16);
    const saved={state:'saved',connected:true,testing:false,ssid:'Home',storage_ready:true,ip,attempt:old};
    let status=saved,submits=0,receive;
    await page.route('**/*',route=>{
      const req=route.request();
      assert.equal(new URL(req.url()).origin,new URL(setup).origin);
      if(new URL(req.url()).pathname!=='/api/v1/wifi')return route.fulfill({contentType:'text/html',body:html});
      if(req.method()==='GET')return route.fulfill({json:status});
      ++submits;
      receive(action=>action==='lost'?route.abort():route.fulfill({status:202,json:{ok:true,attempt:current}}));
    });
    for(const outcome of ['pending','lost','replaced','missing','invalid-address','confirmed']){
      status=saved;
      await page.goto(setup);
      await page.waitForFunction(()=>storageReady);
      await page.fill('#ssid',saved.ssid);
      await page.click('#next');
      await page.fill('#password','new-fixture-password');
      const request=new Promise(resolve=>{receive=resolve;});
      await page.click('#save');
      const respond=await request;
      if(outcome==='pending'){
        await refresh();
        assert(await page.locator('#appLink').isHidden(),'saved network from before the pending POST');
        assert(await page.locator('#save').isDisabled());
      }
      if(outcome==='replaced')status={...saved,attempt:'3'.repeat(16)};
      if(outcome==='missing')status={...saved,attempt:undefined};
      if(outcome==='invalid-address')status={...saved,attempt:current,ip:'invalid.example'};
      if(outcome==='confirmed'||outcome==='pending')status={...saved,attempt:current};
      await respond(outcome);
      if(outcome==='lost')await page.waitForFunction(()=>el('message').textContent.includes('Antwort fehlt'));
      else await page.waitForFunction(()=>!busy&&!refreshing);
      await refresh();
      const confirmed=['confirmed','pending'].includes(outcome);
      assert.equal(await page.locator('#appLink').isVisible(),confirmed,outcome);
      if(!confirmed)assert(!/wurden gespeichert/.test(await page.innerText('#message')),outcome);
    }
    assert.equal(submits,6);
  }finally{await page.close();}
}

async function checkWizard(browser,html,protocol){
  const paired=protocol==='https:',setup=paired?'https://192.168.4.1/wifi':'http://grova.test/wifi';
  const page=await browser.newPage({viewport:{width:320,height:800},isMobile:paired,hasTouch:paired});
  try {
    const refreshFixture=require('./refresh_fixture.cjs').bind(null,page,{wifi:true});
    const errors=[],submissions=[];
    let directRequests=0,scanFailure='';
    let status={state:'setup',error:'',connected:false,requires_key:false,testing:false,storage_ready:true,ssid:'',ip:'-'};
    if(paired)Object.assign(status,{direct_available:true,setup_ip:'192.168.4.1'});
    page.on('pageerror',error=>errors.push(error.message));
    await page.route('**/*',route=>{
      const request=route.request(), {origin,pathname}=new URL(request.url());
      if(pathname==='/'){
        assert([new URL(setup).origin,'https://10.42.23.20'].includes(origin));
        return route.fulfill({contentType:'text/html',body:'<title>Core</title>'});
      }
      assert.equal(origin,new URL(setup).origin);
      if(pathname==='/api/v1/wifi/direct'){
        assert.equal(request.method(),'POST');
        assert.equal(request.headers()['x-grova-setup-request'],'1');
        ++directRequests;
        status={...status,state:'direct',direct:true,direct_available:false};
        return route.fulfill({json:{ok:true}});
      }
      if(pathname==='/api/v1/wifi/scan'){
        if(scanFailure)return route.fulfill({status:403,json:{error:scanFailure,message:'untrusted reply'}});
        if(request.method()==='POST')return route.fulfill({status:202,json:{ok:true}});
        return route.fulfill({json:{scanning:false,networks:[{ssid:'Werkstatt'},{ssid:'Werkstatt'}]}});
      }
      if(pathname==='/api/v1/wifi'){
        if(request.method()==='POST'){
          submissions.push(new URLSearchParams(request.postData()));
          status={...status,state:'testing',testing:true,error:'',attempt:String(submissions.length).repeat(16)};
          return route.fulfill({status:202,json:{ok:true,attempt:status.attempt}});
        }
        return route.fulfill({json:status});
      }
      return route.fulfill({contentType:'text/html',body:html});
    });
    await page.goto(setup);
    await page.waitForFunction(()=>storageReady);
    const locale=page.locator('#setupLanguage');
    const choose=language=>locale.selectOption(language);
    const fits=()=>page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth);
    assert.equal(await locale.inputValue(),'de');
    await choose('en');
    assert.equal(await page.locator('html').getAttribute('lang'),'en');
    assert.equal(await page.title(),'GROVA Wi-Fi setup');
    assert.equal(await page.locator('#message').innerText(),'Choose a network or enter its name.');
    assert(await fits());
    await page.reload();
    await page.waitForFunction(()=>storageReady);
    assert.equal(await locale.inputValue(),'en');
    assert.equal(await page.evaluate(()=>tr('unknown')),'Request failed. Check the status on the Core.');
    assert.equal(await page.evaluate(()=>tr('selected','{1}<i>')),'Selected network: {1}<i>');
    assert.equal(submissions.length+directRequests,0);
    for(const [code,expected] of [['WIFI_SETUP_KEY','Enter the setup password'],['constructor','Request failed']]){
      scanFailure=code;
      await page.locator('#scan').click();
      await page.waitForFunction(()=>!scanning);
      const message=await page.locator('#message').innerText();
      assert(message.includes(expected)&&!message.includes('untrusted reply'));
    }
    scanFailure='';
    assert.equal(await page.locator('#passwordStep').isVisible(),false);
    assert.equal(await page.locator('#directChoice').isVisible(),paired);
    await page.locator('#scan').click();
    await page.locator('#networks').selectOption('Werkstatt');
    await page.locator('#next').click();
    assert.equal(await page.locator('#step').innerText(),'Step 2 of 3');
    assert.equal(await page.locator('#selectedNetwork').innerText(),'Selected network: Werkstatt');
    await choose('de');
    assert.match(await page.locator('#step').innerText(),/2 von 3/);
    assert.match(await page.locator('#selectedNetwork').innerText(),/Werkstatt/);
    await page.locator('#password').fill('test-only-password');
    await page.locator('#save').click();
    const testingMessage=page.locator('#message').filter({hasText:'Bleib im GROVA-WLAN, bis der Test abgeschlossen ist.'});
    await testingMessage.waitFor();
    assert.equal(submissions.length,1);
    assert.equal(submissions[0].get('ssid'),'Werkstatt');
    await choose('en');
    assert.match(await page.locator('#message').innerText(),/Stay on the GROVA network/);
    assert.equal(await page.locator('#password').inputValue(),'test-only-password');
    assert(await page.locator('#save').isDisabled());
    assert.equal(submissions.length,1);
    assert(await fits());
    status={...status,state:'failed',testing:false,error:'connection_failed',disconnect_reason:202};
    await page.locator('#message').filter({hasText:'Sign-in failed'}).waitFor();
    await choose('de');
    await page.locator('#message').filter({hasText:/abgelehnt/}).waitFor();
    assert.equal(await page.locator('#passwordStep').isVisible(),true);
    assert.equal(await page.locator('#save').isEnabled(),true);
    await page.locator('#password').fill('test-only-corrected');
    await page.locator('#save').click();
    await testingMessage.waitFor();
    status={...status,state:'saved',error:'',testing:false,connected:true,ssid:'Werkstatt',ip:paired?'10.42.23.20':'192.0.2.8'};
    await page.locator('#step').filter({hasText:/3 von 3/}).waitFor();
    assert.equal(await page.locator('#password').inputValue(),'');
    await checkRepeatedNetwork(browser,html,status.ip,setup);
    await choose('en');
    assert.equal(await page.locator('#step').innerText(),'Step 3 of 3');
    assert.match(await page.locator('#message').innerText(),/Connected to Werkstatt/);
    assert.match(await page.locator('#destination').innerText(),/Join the selected network/);
    assert.deepEqual(await page.evaluate(()=>Object.entries(localStorage)),[['grova.setupLanguage','en']]);
    await choose('de');
    const appLink=page.locator('#appLink');
    const openDashboard=async target=>{
      assert.equal(await appLink.getAttribute('href'),target);
      if(paired){
        await appLink.click();
        await page.waitForURL(target);
      }
    };
    const reopenSetup=()=>paired?page.goto(setup):page.reload();
    await openDashboard(paired?'https://10.42.23.20/#onboarding':'http://192.0.2.8/');
    assert.equal(submissions.length,2);
    status={state:'setup',error:'',connected:false,requires_key:false,testing:false,storage_ready:true,
      direct_available:true,setup_ip:'192.168.4.1'};
    await reopenSetup();
    await page.locator('#directStart').click();
    await appLink.waitFor();
    assert.match(await page.locator('#message').innerText(),/Ausgänge sind pausiert/);
    await choose('en');
    assert.match(await page.locator('#message').innerText(),/Outputs are paused/);
    assert.match(await page.locator('#appLink').innerText(),/Open Core/);
    await choose('de');
    assert.equal(directRequests,1);
    assert.equal(submissions.length,2);
    await openDashboard(protocol+'//192.168.4.1/#onboarding');
    await reopenSetup();
    await page.locator('#message').filter({hasText:'Der Direktmodus ist aktiv'}).waitFor();
    assert.equal(await page.locator('#directChoice').isVisible(),false);
    assert.equal(await page.locator('#returnLink').isVisible(),true);
    assert.equal(await page.locator('#returnLink').evaluate(link=>link.href),new URL('/',setup).href);
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
    assert(await page.locator('#addressPanel').isHidden());
    const device='GROVA-AABBCCDDEEFF',ip='10.42.23.30',old='10.42.23.20',token='1020304050607080';
    const key='FIXTURE2',sent=[];
    let addressMode='';
    status={state:'connected',error:'',connected:true,requires_key:true,testing:false,storage_ready:true,
     setup_ssid:device,ssid:'Test',ip:old,static_saved:false,address_settings_ok:true,address_available:false};
    await page.route('**/*',route=>{
      const request=route.request(),url=new URL(request.url());
      assert.equal(url.protocol,protocol);
      assert(!url.href.includes(key)&&!url.href.includes(token));
      if(url.pathname==='/api/v1/wifi'){
        assert.equal(request.method(),'GET');
        assert.equal(request.headers()['x-grova-setup-key'],undefined);
        return route.fulfill({json:status});
      }
      if(url.pathname==='/api/v1/wifi/address'){
        assert.equal(request.method(),'POST');
        assert.equal(request.headers()['x-grova-setup-key'],key);
        const data=Object.fromEntries(new URLSearchParams(request.postData()));
        sent.push([url.hostname,data]);
        if(addressMode==='reject')return route.fulfill({status:409,json:{message:'Adresse abgelehnt'}});
        if(data.action==='confirm'){
          status={...status,static_saved:true,address_available:true,testing:false,connected:true,state:'connected'};
          delete status.address_trial;
          delete status.address_ready;
        }
        if(addressMode==='lost')return route.abort();
        return route.fulfill({status:data.action==='confirm'?200:202,json:{ok:true}});
      }
      return route.fulfill({contentType:'text/html',body:html});
    });
    await page.goto(protocol+'//'+old+'/wifi');
    const panel=page.locator('#addressPanel'),start=page.locator('#tryAddress');
    await panel.locator('summary').click();
    assert(await start.isDisabled());
    status.address_available=true;
    await refreshFixture();
    await start.click();
    assert.match(await page.locator('#addressResult').innerText(),/GROVA-Passwort/);
    await page.locator('#key').fill(key);
    await start.click();
    assert.match(await page.locator('#addressResult').innerText(),/vollständige/);
    await page.locator('#stationIp').fill(ip);
    await page.locator('#stationGateway').fill('10.42.23.1');
    await page.locator('#stationDns').fill('10.42.23.1');
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    page.once('dialog',dialog=>dialog.dismiss());
    await start.click();
    assert.equal(sent.length,0);
    assert.equal(await page.locator('#addressResult').textContent(),'');
    addressMode='reject';
    page.once('dialog',dialog=>dialog.accept());
    await start.click();
    await page.locator('#addressResult').filter({hasText:'Adresse abgelehnt'}).waitFor();
    await page.waitForFunction(()=>!refreshing&&!addressBusy);
    await choose('en');
    assert.equal(await page.locator('label[for=stationIp]').innerText(),'Static IPv4 address');
    assert.equal(await page.locator('label[for=stationDns]').innerText(),'DNS server');
    assert.match(await page.locator('#addressResult').innerText(),/Address rejected/);
    assert(await fits());
    await choose('de');
    assert.equal(await page.locator('#key').inputValue(),'');
    addressMode='';
    await page.locator('#key').fill(key);
    page.once('dialog',dialog=>dialog.accept());
    await start.click();
    const link=page.locator('#addressLink');
    await link.waitFor();
    assert.deepEqual(sent[1],[old,{action:'try',device,ip,mask:'255.255.255.0',gateway:'10.42.23.1',dns:'10.42.23.1'}]);
    const next=protocol+'//'+ip+'/wifi#station='+device;
    assert.equal(await link.getAttribute('href'),next);
    status={...status,ip,testing:true,connected:false,address_available:false,address_trial:token,
     address_ready:false,address_remaining_s:119,setup_ssid:'GROVA-000000000000'};
    await link.click();
    await page.waitForURL(next);
    await page.locator('#message').filter({hasText:'Andere Gerätekennung'}).waitFor();
    await choose('en');
    assert.match(await page.locator('#message').innerText(),/Different device ID/);
    assert(await page.locator('#key').isHidden()&&await panel.isHidden());
    assert.equal(sent.length,2);
    status.setup_ssid=device;
    await page.reload();
    const saveAddress=page.locator('#confirmAddress');
    await saveAddress.waitFor();
    assert.equal(await locale.inputValue(),'en');
    assert.match(await page.locator('#addressInfo').innerText(),/119 s left/);
    assert(await saveAddress.isDisabled()&&await page.locator('#networkStep').isHidden());
    assert.match(await page.locator('#addressInfo').innerText(),/119 s/);
    await page.locator('#key').fill(key);
    status.address_ready=true;
    await refreshFixture();
    assert(await saveAddress.isEnabled());
    let prompt='';
    page.once('dialog',dialog=>{prompt=dialog.message();return dialog.dismiss();});
    await saveAddress.click();
    assert(prompt.includes('static address')&&prompt.includes(device));
    await choose('de');
    assert.equal(await page.locator('#key').inputValue(),key);
    assert.equal(sent.length,2);
    addressMode='lost';
    page.once('dialog',dialog=>dialog.accept());
    await saveAddress.click();
    await page.locator('#addressResult').filter({hasText:'Antwort fehlt'}).waitFor();
    await page.waitForFunction(()=>!busy&&!refreshing&&!addressBusy);
    await choose('en');
    assert.match(await page.locator('#addressResult').innerText(),/will not be repeated/);
    assert(await fits());
    await choose('de');
    assert.deepEqual(sent.slice(2),[[ip,{action:'confirm',device,trial:token}]]);
    assert(await saveAddress.isHidden());
    assert.match(await page.locator('#addressInfo').innerText(),/Feste Adresse gespeichert/);
    addressMode='';
    await page.locator('#key').fill(key);
    page.once('dialog',dialog=>dialog.accept());
    await page.locator('#useDhcp').click();
    await page.locator('#addressResult').filter({hasText:'DHCP aktiviert'}).waitFor();
    await choose('en');
    assert.match(await page.locator('#addressResult').innerText(),/DHCP enabled/);
    assert.deepEqual(sent.slice(3),[[ip,{action:'dhcp',device,confirm:'1'}]]);
    assert.equal(await page.locator('#key').inputValue(),'');
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    await page.addInitScript(()=>Object.defineProperty(window,'localStorage',{get(){throw Error('disabled');}}));
    await page.reload();
    await page.waitForFunction(()=>storageReady);
    assert.equal(await locale.inputValue(),'de');
    await choose('en');
    assert.equal(await page.locator('h1').innerText(),'Set up Wi-Fi');
    assert.equal(sent.length,4);
    assert.deepEqual(errors,[]);
    console.log('Wi-Fi wizard passed over '+protocol+' network scan, failed trial, retry, saved connection, paused direct setup and station IPv4 trial with separate confirmation');
  }finally{await page.close();}
}

(async()=>{
  const html=fs.readFileSync('src/modules/wifi_web.cpp','utf8').match(/R"HTML\(([\s\S]*?)\)HTML"/)[1];
  const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
  try{
    await checkWizard(browser,html,'http:');
    await checkWizard(browser,html,'https:');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
