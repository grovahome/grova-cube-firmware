// Setup-page acceptance with simulated networking and generated credentials only.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const args = {};
for (let i=2; i<process.argv.length; i+=2) args[process.argv[i]]=process.argv[i+1];
const {chromium}=require(args['--playwright']||'playwright');

(async()=>{
  const html=fs.readFileSync('src/modules/wifi_web.cpp','utf8').match(/R"HTML\(([\s\S]*?)\)HTML"/)[1];
  const browser=await chromium.launch({headless:true,...(args['--browser']?{executablePath:args['--browser']}:{})});
  try {
    const page=await browser.newPage({viewport:{width:320,height:800}});
    const refreshFixture=require('./refresh_fixture.cjs').bind(null,page,{wifi:true});
    const errors=[],submissions=[];
    let directRequests=0;
    let status={state:'setup',error:'',connected:false,requires_key:false,testing:false,storage_ready:true,ssid:'',ip:'-'};
    page.on('pageerror',error=>errors.push(error.message));
    await page.route('http://grova.test/**',route=>{
      const request=route.request(), pathname=new URL(request.url()).pathname;
      if(pathname==='/api/v1/wifi/direct'){
        assert.equal(request.method(),'POST');
        assert.equal(request.headers()['x-grova-setup-request'],'1');
        ++directRequests;
        status={...status,state:'direct',direct:true,direct_available:false};
        return route.fulfill({json:{ok:true}});
      }
      if(pathname==='/api/v1/wifi/scan'){
        if(request.method()==='POST')return route.fulfill({status:202,json:{ok:true}});
        return route.fulfill({json:{scanning:false,networks:[{ssid:'Werkstatt'},{ssid:'Werkstatt'}]}});
      }
      if(pathname==='/api/v1/wifi'){
        if(request.method()==='POST'){
          submissions.push(new URLSearchParams(request.postData()));
          status={...status,state:'testing',testing:true,error:''};
          return route.fulfill({status:202,json:{ok:true}});
        }
        return route.fulfill({json:status});
      }
      return route.fulfill({contentType:'text/html',body:html});
    });
    await page.goto('http://grova.test/wifi');
    await page.waitForFunction(()=>storageReady);
    assert.equal(await page.locator('#passwordStep').isVisible(),false);
    assert.equal(await page.locator('#directChoice').isVisible(),false);
    await page.locator('#scan').click();
    await page.locator('#networks').selectOption('Werkstatt');
    await page.locator('#next').click();
    assert.match(await page.locator('#step').innerText(),/2 von 3/);
    assert.match(await page.locator('#selectedNetwork').innerText(),/Werkstatt/);
    await page.locator('#password').fill('test-only-password');
    await page.locator('#save').click();
    const testingMessage=page.locator('#message').filter({hasText:'Bleib im GROVA-WLAN, bis der Test abgeschlossen ist.'});
    await testingMessage.waitFor();
    assert.equal(submissions.length,1);
    assert.equal(submissions[0].get('ssid'),'Werkstatt');
    status={...status,state:'failed',testing:false,error:'connection_failed',disconnect_reason:202};
    await page.locator('#message').filter({hasText:/abgelehnt/}).waitFor();
    assert.equal(await page.locator('#passwordStep').isVisible(),true);
    assert.equal(await page.locator('#save').isEnabled(),true);
    await page.locator('#password').fill('test-only-corrected');
    await page.locator('#save').click();
    await testingMessage.waitFor();
    status={...status,state:'saved',error:'',testing:false,connected:true,ssid:'Werkstatt',ip:'192.0.2.8'};
    await page.locator('#step').filter({hasText:/3 von 3/}).waitFor();
    assert.equal(await page.locator('#password').inputValue(),'');
    assert.equal(await page.locator('#appLink').getAttribute('href'),'http://192.0.2.8/');
    assert.equal(submissions.length,2);
    status={state:'setup',error:'',connected:false,requires_key:false,testing:false,storage_ready:true,
      direct_available:true,setup_ip:'192.168.4.1'};
    await page.reload();
    await page.locator('#directStart').click();
    await page.locator('#appLink').waitFor();
    assert.equal(await page.locator('#appLink').getAttribute('href'),'http://192.168.4.1/#onboarding');
    assert.match(await page.locator('#message').innerText(),/Ausgänge sind pausiert/);
    assert.equal(directRequests,1);
    assert.equal(submissions.length,2);
    await page.reload();
    await page.locator('#message').filter({hasText:'Der Direktmodus ist aktiv'}).waitFor();
    assert.equal(await page.locator('#directChoice').isVisible(),false);
    assert.equal(await page.locator('#returnLink').isVisible(),true);
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
    assert(await page.locator('#addressPanel').isHidden());
    const device='GROVA-AABBCCDDEEFF',ip='10.42.23.30',old='10.42.23.20',token='1020304050607080';
    const key='FIXTURE2',sent=[];
    let addressMode='';
    status={state:'connected',error:'',connected:true,requires_key:true,testing:false,storage_ready:true,
     setup_ssid:device,ssid:'Test',ip:old,static_saved:false,address_settings_ok:true,address_available:false};
    await page.route('**/*',route=>{
      const request=route.request(),url=new URL(request.url());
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
    await page.goto('http://'+old+'/wifi');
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
    assert.equal(await page.locator('#key').inputValue(),'');
    addressMode='';
    await page.locator('#key').fill(key);
    page.once('dialog',dialog=>dialog.accept());
    await start.click();
    const link=page.locator('#addressLink');
    await link.waitFor();
    assert.deepEqual(sent[1],[old,{action:'try',device,ip,mask:'255.255.255.0',gateway:'10.42.23.1',dns:'10.42.23.1'}]);
    const next='http://'+ip+'/wifi#station='+device;
    assert.equal(await link.getAttribute('href'),next);
    status={...status,ip,testing:true,connected:false,address_available:false,address_trial:token,
     address_ready:false,address_remaining_s:119,setup_ssid:'GROVA-000000000000'};
    await link.click();
    await page.locator('#message').filter({hasText:'Andere Gerätekennung'}).waitFor();
    assert(await page.locator('#key').isHidden()&&await panel.isHidden());
    assert.equal(sent.length,2);
    status.setup_ssid=device;
    await page.reload();
    const saveAddress=page.locator('#confirmAddress');
    await saveAddress.waitFor();
    assert(await saveAddress.isDisabled()&&await page.locator('#networkStep').isHidden());
    assert.match(await page.locator('#addressInfo').innerText(),/119 s/);
    await page.locator('#key').fill(key);
    status.address_ready=true;
    await refreshFixture();
    assert(await saveAddress.isEnabled());
    page.once('dialog',dialog=>dialog.dismiss());
    await saveAddress.click();
    assert.equal(sent.length,2);
    addressMode='lost';
    page.once('dialog',dialog=>dialog.accept());
    await saveAddress.click();
    await page.locator('#addressResult').filter({hasText:'Antwort fehlt'}).waitFor();
    await page.waitForFunction(()=>!busy&&!refreshing&&!addressBusy);
    assert.deepEqual(sent.slice(2),[[ip,{action:'confirm',device,trial:token}]]);
    assert(await saveAddress.isHidden());
    assert.match(await page.locator('#addressInfo').innerText(),/Feste Adresse gespeichert/);
    addressMode='';
    await page.locator('#key').fill(key);
    page.once('dialog',dialog=>dialog.accept());
    await page.locator('#useDhcp').click();
    await page.locator('#addressResult').filter({hasText:'DHCP aktiviert'}).waitFor();
    assert.deepEqual(sent.slice(3),[[ip,{action:'dhcp',device,confirm:'1'}]]);
    assert.equal(await page.locator('#key').inputValue(),'');
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    assert.deepEqual(errors,[]);
    console.log('Wi-Fi wizard passed: network scan, failed trial, retry, saved connection, paused direct setup and station IPv4 trial with separate confirmation');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
