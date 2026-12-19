// Exercise the normal wizard and board map against simulated controller responses.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i]] = process.argv[i + 1];
const { chromium } = require(args['--playwright'] || 'playwright');

(async () => {
  const d = JSON.parse(fs.readFileSync(args['--blank'], 'utf8'));
  const blank = structuredClone(d);
  const requests = [], errors = [];
  d.equipment.push({
    id:'dev1', name:'Älterer Dimmer', profile:'light_0_10v', output:'0_10V_OUT_1',
    power_output:'OUT12_1', power_voltage:12, mode:'manual', plan:{enabled:false,slots:[]},
    applied_percent:0, requested_percent:0, reason:'REST',
  });
  const html = fs.readFileSync('src/controller/page.h','utf8').match(/R"HTML\(([\s\S]*)\)HTML"/)[1];
  const browser = await chromium.launch({headless:true, ...(args['--browser'] ? {executablePath:args['--browser']} : {})});
  try {
    const page = await browser.newPage({viewport:{width:1024,height:900}});
    const refreshFixture=require('./refresh_fixture.cjs').bind(null,page);
    page.on('pageerror', error => errors.push(error.message));
    await page.route('http://grova.test/**', async route => {
      const request=route.request(), path=new URL(request.url()).pathname;
      if (path==='/api/v1/status') return route.fulfill({json:d});
      if (path==='/api/v1/history') return route.fulfill({json:{
        volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples:[],series:[]
      }});
      if (path==='/api/v1/control') {
        const command=request.postDataJSON();
        requests.push(command);
        if (command.cmd==='configure_equipment') {
          assert.equal(command.expected_revision,d.equipment_revision);
          assert.equal(command.start_plans,false);
          assert.equal(d.rest_mode.enabled,true);
          d.equipment=command.equipment.map(e=>({...e,applied_percent:0,requested_percent:0,reason:'REST'}));
          d.fan_ports=command.fan_ports;
          d.equipment_revision++;
        } else if (command.cmd==='set_rest_mode') {
          d.rest_mode.enabled=command.enabled;
        }
        return route.fulfill({json:{ok:true}});
      }
      return route.fulfill({contentType:'text/html',body:html});
    });
    const idle=()=>page.waitForFunction(()=>connected&&!busy&&!statusBusy&&!pendingEquipment&&!equipmentSaving);
    const next=()=>page.locator('#wizardNext').click();
    const map=id=>page.locator('#controllerMap [data-connector="'+id+'"]');
    const assigned=d.equipment;
    d.equipment=[];
    d.wifi_direct=true;
    d.wifi_connected=false;
    d.ip='192.168.4.1';
    await page.goto('http://grova.test/#onboarding');
    await idle();
    assert.match(await page.locator('#connection').innerText(),/Direkt verbunden/);
    assert.equal(await page.locator('#onboardingProfile').isVisible(),false);
    assert.equal(await page.locator('#onboardingReview').isVisible(),false);
    assert.equal(await page.locator('#view-overview [data-add-device]').isVisible(),false);
    await page.locator('#onboardingDevice').click();
    assert.equal(await page.locator('#wizardPorts').isVisible(),true);
    assert.equal(await page.locator('#onboarding').isVisible(),false);
    await page.locator('#wizardCancel').click();
    d.equipment=assigned;
    await refreshFixture();
    await page.locator('#onboardingProfile').click();
    assert.equal(await page.locator('#applicationProfileFile').evaluate(el=>document.activeElement===el),true);
    await page.locator('#onboardingReview').click();
    assert.equal(await page.locator('#resumeDialog').isVisible(),true);
    await page.getByRole('dialog').getByRole('button',{name:'Abbrechen'}).click();
    await page.locator('#onboarding').getByRole('button',{name:'Zur Übersicht'}).click();
    assert.equal(new URL(page.url()).hash,'');
    assert.equal(await page.locator('#onboarding').isVisible(),false);
    assert.equal(requests.length,0);
    await page.goto('http://grova.test/');
    await idle();
    await page.locator('#nav-manage').click();
    await page.locator('#manageActions [data-add-device]').click();
    assert.equal(await page.locator('#wizardPorts button').count(),4);
    assert.equal(await page.locator('#wizardPorts [data-connector]').count(),0);
    await page.click('[data-answer="pump"]');
    await page.click('[data-answer="5"]');
    const language=lang=>page.evaluate(value=>setUiLanguage(value),lang);
    await language('en');
    assert.match(await page.locator('#wizardTitle').innerText(),/Choose port/);
    assert.match(await page.locator('#wizardPorts [data-connector="OUT5_1"]').innerText(),/Switched 5 V supply/);
    await language('de');
    assert.equal(await page.locator('#wizardPorts [data-connector="OUT12_1"]').count(),0);
    assert.equal(await page.locator('#wizardPorts [data-connector="0_10V_OUT_1"]').count(),0);
    assert.equal(await page.locator('#wizardPorts [data-connector="OUT5_1"]').count(),1);
    await page.locator('#wizardPorts [data-connector="OUT5_1"]').click();
    assert.equal(await page.locator('#port_OUT5_1_profile').inputValue(),'pump');
    await next();
    await page.locator('#port_OUT5_1_mode').selectOption('scheduled');
    await next();
    await page.locator('#port_OUT5_1_catchup').selectOption('15');
    await page.locator('#port_OUT5_1_plan_slots .plan-duration').fill('0.001');
    await next();
    assert.match(await page.locator('#wizardReview').innerText(),/0,001 s.*15 Minuten später/s);
    await language('en');
    assert.match(await page.locator('#wizardReview').innerText(),/0\.001 s.*15 minutes later/s);
    await language('de');
    await page.locator('#wizardCancel').click();
    assert.equal(requests.length,0);
    await page.locator('#nav-manage').click();
    if(!await page.locator('#portMap').evaluate(node=>node.open))await page.locator('#portMap > summary').click();
    await map('FAN2').click();
    assert.match(await page.locator('#wizardCaption').innerText(),/PWM-Lüfter 2.*Steuerung wählen/);
    await page.locator('#port_FAN2_name').fill('Abluft');
    await page.locator('#port_FAN2_mode').selectOption('scheduled');
    await next();
    const slots=page.locator('#port_FAN2_plan_slots .plan-slot');
    await slots.nth(0).locator('.plan-start').fill('08:00');
    await slots.nth(0).locator('.plan-end').fill('10:00');
    await page.locator('#port_FAN2_plan_add').click();
    await slots.nth(1).locator('.plan-start').fill('09:00');
    await slots.nth(1).locator('.plan-end').fill('11:00');
    await next();
    assert.match(await page.locator('#wizardError').innerText(),/überschneiden/);
    assert.equal(requests.length,0);
    await slots.nth(1).locator('.plan-start').fill('19:30');
    await slots.nth(1).locator('.plan-end').fill('06:00');
    await slots.nth(1).locator('.plan-percent').fill('40');
    await next();
    assert.match(await page.locator('#wizardReview').innerText(),/08:00–10:00.*19:30–06:00.*40 %/s);
    const initialPause=d.rest_mode.enabled;
    await language('en');
    assert.match(await page.locator('#wizardCaption').innerText(),/Review and save/);
    assert.match(await page.locator('#wizardReview').innerText(),/Abluft.*Device type.*PWM fan.*Schedule.*19:30–06:00.*40 %/s);
    assert.equal(await page.locator('#wizardNext').innerText(),'Save in Pause');
    d.rest_mode.enabled=false;await refreshFixture();
    assert.match(await page.locator('#wizardPauseNotice').innerText(),/will pause all outputs/);
    d.rest_mode.enabled=true;await refreshFixture();
    assert.match(await page.locator('#wizardPauseNotice').innerText(),/will remain paused/);
    d.rest_mode.enabled=initialPause;await refreshFixture();
    await language('de');
    assert.equal(requests.length,0);
    await next();
    await idle();
    assert.equal(d.fan_ports[1].name,'Abluft');
    assert.equal(d.fan_ports[1].plan.slots.length,2);
    assert.equal(d.equipment[0].power_output,'OUT12_1');
    assert.equal(requests.length,1);
    await page.locator('#nav-manage').click();
    if(!await page.locator('#portMap').evaluate(node=>node.open))await page.locator('#portMap > summary').click();
    await map('0_10V_OUT_2').click();
    assert.match(await page.locator('#wizardIdentityHint').innerText(),/separat versorgt/);
    await language('en');
    assert.match(await page.locator('#wizardIdentityHint').innerText(),/separate power supply/);
    await language('de');
    await page.locator('#port_0_10V_OUT_2_profile').selectOption('fan_0_10v');
    await page.locator('#port_0_10V_OUT_2_name').fill('Externer Lüfter');
    await next();
    await page.locator('#port_0_10V_OUT_2_mode').selectOption('manual');
    await next();
    await next();
    await next();
    await idle();
    assert.equal(d.equipment.length,2);
    assert.equal(d.equipment[1].output,'0_10V_OUT_2');
    assert.ok(!('power_output' in d.equipment[1]));
    for (const width of [320,390,1024]) {
      await page.setViewportSize({width,height:900});
      await page.locator('#nav-overview').click();
      assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    }
    await page.locator('#rest').click();
    assert.match(await page.locator('#resumeDevices').innerText(),/Abluft/);
    assert.equal(requests.length,2);
    d.equipment_revision++;
    await refreshFixture();
    assert.equal(await page.locator('#confirmResume').isDisabled(),true);
    await page.getByRole('dialog').getByRole('button',{name:'Abbrechen'}).click();
    await page.locator('#rest').click();
    d.boot_session_id='0000000000000002';
    d.uptime_s+=10;
    await refreshFixture();
    assert.equal(await page.locator('#confirmResume').isDisabled(),true);
    assert.match(await page.locator('#resumeDescription').innerText(),/Core wurde neu gestartet/);
    assert.equal(requests.length,2);
    await page.getByRole('dialog').getByRole('button',{name:'Abbrechen'}).click();
    await page.locator('#rest').click();
    await page.locator('#confirmResume').click();
    await idle();
    assert.deepEqual(requests.at(-1),{cmd:'set_rest_mode',enabled:false,
      expected_revision:d.equipment_revision,boot_session_id:d.boot_session_id});
    // LED-001. The real unqualified build offers no PWM option. Advertise
    // only one simulated port, including a second 12 V port as a negative.
    const pwmOption='option[value="light_pwm_12v"]';
    assert.equal(await page.locator(pwmOption).count(),0);
    Object.assign(d,blank);
    d.device_catalog.push({id:'light_pwm_12v',label:'12-V-LED (PWM-tauglich)',
      connection:'led_pwm_12v',timed:false,optional_power:false,max_runtime_ms:0,startup_lock_ms:0});
    d.output_capabilities.find(c=>c.id==='OUT12_2').led_pwm_12v=true;
    await page.reload();
    await idle();
    await language('de');
    assert.equal(await page.locator(pwmOption).count(),1);
    await page.locator('#nav-manage').click();
    await page.locator('#manageActions [data-add-device]').click();
    await page.click('[data-answer="light"]');
    await page.click('[data-answer="light_pwm_12v"]');
    assert.equal(await page.locator('#wizardPorts [data-connector]').count(),1);
    await page.locator('#wizardPorts [data-connector="OUT12_2"]').click();
    assert.equal(await page.locator('#port_OUT12_2_profile').inputValue(),'light_pwm_12v');
    await page.locator('#port_OUT12_2_name').fill('LED Cube');
    await next();
    assert.equal(await page.locator('#port_OUT12_2_mode option').count(),1);
    assert.match(await page.locator('#assignmentCard').innerText(),/PWM-taugliche/);
    await next();
    await next();
    await idle();
    const led=d.equipment[0];
    assert.equal(led.voltage,12);
    assert.equal(led.profile,'light_pwm_12v');
    assert.equal(led.mode,'manual');
    assert.equal(led.plan.enabled,false);
    await page.locator('#nav-overview').click();
    const card=page.locator('#equipment .device-row').filter({hasText:'LED Cube'});
    await card.locator('> summary').click();
    const slider=card.getByRole('slider'),apply=card.locator('[data-device]');
    assert.equal(await slider.inputValue(),'0');
    assert.ok(await apply.isDisabled());
    assert.match(await card.innerText(),/Helligkeits-Sollwert.*0 = Aus/);
    await language('en');
    assert.match(await card.innerText(),/Brightness setpoint.*0 = off/);
    assert.equal(await slider.getAttribute('min'),'0');
    assert.equal(await slider.getAttribute('max'),'100');
    d.rest_mode.enabled=false;
    led.reason='OFF';
    await refreshFixture();
    for(const percent of [50,100,0]){
      await slider.fill(String(percent));
      await apply.click();
      await idle();
      const sent=requests.at(-1);
      assert.equal(sent.cmd,'set_device');
      assert.equal(sent.id,led.id);
      assert.equal(sent.percent,percent);
      assert.equal(sent.boot_session_id,d.boot_session_id);
      assert.equal(sent.expected_revision,d.equipment_revision);
      assert.ok(!('state' in sent));
      led.applied_percent=led.requested_percent=percent;
      await refreshFixture();
      assert.equal(await page.locator('#'+led.id+'_live').innerText(),percent?percent+'% command':'Off');
    }
    await slider.fill('72');
    d.rest_mode.enabled=true;
    await refreshFixture();
    assert.equal(await slider.inputValue(),'0');
    d.rest_mode.enabled=false;
    led.reason='OUTPUT_INIT';
    await refreshFixture();
    assert.ok(await apply.isDisabled());
    await page.setViewportSize({width:320,height:900});
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
    assert.deepEqual(errors,[]);
    console.log('Device wizard passed: free ports, existing wiring, map shortcuts, two daily slots, separate resume, LED PWM setpoints and responsive views');
  } finally {
    await browser.close();
  }
})().catch(error => {console.error(error);process.exitCode=1;});
