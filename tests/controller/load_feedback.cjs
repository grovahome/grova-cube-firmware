// Board 1 on .252, 7 December 2026. See docs/board-bringup.md, Board 1 light and fan load test.
// Tuples are [fan number, observations]. Within each observation the fields are
// VEML7700 sample tick, Pause, both 12 V duties, lux, fan target %, applied PWM % and RPM.
// All selected lux samples carried OK quality. No tachometer fault was reported.
const assert = require('node:assert/strict');
const runs = [
  // board1-fan2-20261207-225023.jsonl
  [2, [
    [1166381, true, 0, 0, 3.686, 0, 0, 0],
    [1166381, false, 0, 0, 3.686, 0, 0, 0],
    [1166381, false, 0, 0, 3.686, 50, 4, 0],
    [1168894, false, 0, 0, 3.686, 50, 10, 0],
    [1171370, false, 0, 0, 3.686, 50, 14, 329],
    [1171370, false, 0, 0, 3.686, 50, 19, 329],
    [1173820, false, 0, 0, 3.226, 50, 24, 329],
    [1176221, false, 0, 0, 3.226, 50, 29, 418],
    [1176221, false, 0, 0, 3.226, 50, 34, 584],
    [1178668, false, 0, 0, 3.226, 50, 40, 733],
    [1181074, false, 0, 0, 3.226, 50, 44, 853],
    [1181074, false, 0, 0, 3.226, 50, 49, 853],
    [1183593, false, 0, 0, 3.226, 50, 49, 1001],
    [1185996, false, 0, 0, 3.226, 50, 49, 1080],
    [1185996, false, 0, 0, 3.226, 50, 49, 1107],
    [1188441, false, 0, 0, 3.226, 50, 49, 1079],
    [1190800, false, 0, 0, 3.226, 50, 49, 1092],
    [1190800, true, 0, 0, 3.226, 0, 0, 149],
    [1193346, true, 0, 0, 3.226, 0, 0, 149],
    [1193346, true, 0, 0, 3.226, 0, 0, 0],
  ]],
  // board1-load-20261207-224337.jsonl
  [1, [
    [758767, true, 0, 0, 3.226, 0, 0, 0],
    [758767, false, 0, 0, 3.226, 0, 0, 0],
    [761305, false, 100, 0, 1651.507, 0, 0, 0],
    [763711, false, 100, 0, 1651.507, 0, 0, 0],
    [763711, false, 100, 0, 1651.507, 0, 0, 0],
    [766180, false, 0, 0, 3.226, 0, 0, 0],
    [768580, false, 0, 0, 3.226, 0, 0, 0],
    [768580, false, 0, 100, 3.226, 0, 0, 0],
    [771103, false, 0, 100, 1182.413, 0, 0, 0],
    [773461, false, 0, 100, 1183.795, 0, 0, 0],
    [773461, false, 0, 0, 1183.795, 0, 0, 0],
    [775913, false, 0, 0, 3.226, 0, 0, 0],
    [778324, false, 0, 0, 3.226, 50, 4, 0],
    [778324, false, 0, 0, 3.226, 50, 9, 0],
    [780793, false, 0, 0, 3.226, 50, 14, 0],
    [783273, false, 0, 0, 3.226, 50, 18, 419],
    [783273, false, 0, 0, 3.226, 50, 24, 343],
    [785671, false, 0, 0, 3.226, 50, 29, 449],
    [788099, true, 0, 0, 3.226, 0, 0, 209],
  ]],
  // board1-load-20261207-224420.jsonl
  [1, [
    [802451, true, 0, 0, 3.226, 0, 0, 0],
    [802451, false, 0, 0, 3.226, 0, 0, 0],
    [804920, false, 0, 0, 3.226, 50, 4, 0],
    [804920, false, 0, 0, 3.226, 50, 9, 0],
    [807365, false, 0, 0, 3.226, 50, 14, 374],
    [809735, false, 0, 0, 3.226, 50, 19, 374],
    [809735, false, 0, 0, 3.226, 50, 24, 329],
    [812286, false, 0, 0, 3.226, 50, 29, 449],
    [814685, false, 0, 0, 3.226, 50, 34, 627],
    [814685, false, 0, 0, 3.226, 50, 40, 777],
    [817128, false, 0, 0, 3.226, 50, 44, 777],
    [819540, false, 0, 0, 3.226, 50, 49, 884],
    [819540, false, 0, 0, 3.226, 50, 49, 1032],
    [822017, false, 0, 0, 3.226, 50, 49, 1091],
    [824416, false, 0, 0, 3.226, 50, 49, 1095],
    [824416, false, 0, 0, 3.226, 50, 49, 1076],
    [826869, false, 0, 0, 3.226, 50, 49, 1076],
    [829309, true, 0, 0, 3.226, 0, 0, 1048],
  ]],
];

module.exports = async (page, d, refresh, language) => {
  const source = 'VEML7700@ch1/0x10';
  const reading = {id:'light.lux',unit:'lx',valid:true,quality:'OK',value:3.226};
  d.devices = [{type:'VEML7700',source,channel:1,address:16,valid:true,ready:true,signals:[reading]}];
  d.equipment = [1,2].map(n => ({id:'dev'+n,name:'Licht '+n,profile:'light_switch',output:'OUT12_'+n,
    voltage:12,mode:'manual',max_runtime_ms:0,remaining_ms:0,startup_remaining_ms:0,
    requested_percent:0,applied_percent:0,reason:'REST',plan:{enabled:false}}));
  for (const out of d.outputs) out.assigned = d.equipment.some(e => e.output === out.id);
  for (const lang of ['de','en']) {
    await language(lang);
    await page.click('#nav-sensors'); // Only visible sensor cards render the latest readings.
    const format = n => n.toLocaleString(lang === 'de' ? 'de-DE' : 'en-GB',{maximumFractionDigits:2});
    const label = n => lang === 'de' ? (n ? 'Ein' : 'Aus') : (n ? 'On' : 'Off');
    for (const [fan, rows] of runs) {
      // Each file tracks a single fan. Never combine observations from different runs.
      d.fan_ports.forEach((port,i) => Object.assign(port,{enabled:i+1===fan,mode:'manual',plan:{enabled:false}}));
      d.equipment_revision++;
      for (const [tick,paused,first,second,lux,target,pwm,rpm] of rows) {
        d.rest_mode.enabled = paused;
        for (const [i,level] of [first,second].entries()) {
          const e = d.equipment[i];
          e.reason = paused ? 'REST' : 'MANUAL';
          e.applied_percent = e.requested_percent = level;
          d.outputs.find(o => o.id === e.output).percent = level;
        }
        reading.value = lux;
        Object.assign(d['fan'+fan],{target_pct:target,current_pct:pwm,rpm,tacho_fault:false});
        await refresh();
        const shown = await page.evaluate(({fan,source}) => ({
          switches:[1,2].map(n => document.getElementById('dev'+n+'_live').textContent),
          speed:document.getElementById('fan'+fan).textContent,
          light:document.querySelector('[data-sensor-source="'+source+'"] .sensor-reading').textContent
        }),{fan,source});
        assert.deepEqual(shown.switches,[label(first),label(second)]);
        const command = pwm ? format(pwm)+(lang === 'de' ? ' % Ansteuerung' : '% command') : label(0);
        assert.equal(shown.speed,command+' · '+format(rpm)+(lang === 'de' ? ' U/min' : ' rpm'));
        assert(shown.light.includes(format(lux)+' lx'), 'VEML7700 sample '+tick);
      }
    }
  }
};
