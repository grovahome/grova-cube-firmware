// Real dashboard in Chromium. All status, history and event data stay inside the fixture.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const args = {};
for (let n=2;n<process.argv.length;n+=2) args[process.argv[n]]=process.argv[n+1];
const {chromium}=require(args['--playwright']||'playwright');
const refresh=require('./refresh_fixture.cjs');
const root='http://grova.test';
const sensor={kind:'sensor',source:'SHT4x@ch0/0x44',signal:'climate.temperature_c',unit:'C'};
const second={...sensor,source:'SHT4x@ch1/0x44'};
const humidity={...sensor,signal:'climate.humidity_pct',unit:'%'};
const port={kind:'output',source:'FAN1',signal:'actuation.percent',unit:'%'};
const key=s=>s.source+'|'+s.signal;
const seconds={daily:300,weekly:1800,monthly:3600};
const epoch=Date.UTC(2026,11,19,7)/1000;

async function run(browser,width,lang,before=false){
  const status=JSON.parse(fs.readFileSync(args['--blank'],'utf8'));
  Object.assign(status,{uptime_s:7200,epoch_s:epoch+7200,schedule_timezone:'Europe/Berlin',time_synced:true});
  const html = require('./dashboard_source.cjs').loadDashboard(before ? args['--before'] : undefined);
  const page=await browser.newPage({viewport:{width,height:844},hasTouch:width<600,isMobile:width<600});
  const errors=[],writes=[];
  page.setDefaultTimeout(8000);
  page.on('pageerror',error=>errors.push(error.message));
  let offline=false,empty=false,missing=false;
  const samples=Array.from({length:120},(_,i)=>({uptime_ms:(3600+i*30)*1000,epoch_s:epoch+3600+i*30}));
  const series=[sensor,second,humidity,port].map((s,n)=>({...s,values:samples.map((_,i)=>{
    if(i>=56&&i<=60)return null;
    if(n===3)return i<25?0:i<75?50:25;
    if(n===2)return 55+Math.floor(i/20);
    return Math.round(10*(21+n+Math.sin(i/14)*.9+Math.sin(i/4)*.15+i*.019))/10;
  })}));
  const history={volatile:true,capacity:120,interval_s:30,max_series:64,omitted:0,samples,series};
  await page.route('**/*',route=>{
    const req=route.request(),url=new URL(req.url());
    if(url.origin!==root||req.method()!=='GET'||url.pathname==='/api/v1/control'){
      writes.push([req.method(),url.pathname]);return route.abort();
    }
    if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
    if(offline)return route.abort('connectionfailed');
    const send=json=>route.fulfill({json});
    if(url.pathname==='/api/v1/status')return send(status);
    if(url.pathname==='/api/v1/history')return send(empty?{...history,series:[],samples:[]}:history);
    const tier=url.pathname.split('/').at(-1),step=seconds[tier];
    if(step){
      const catalog=[sensor,...(missing?[]:[second]),humidity,port];
      if(!url.search)return send({available:true,series:catalog});
      const s=catalog.find(x=>x.source===url.searchParams.get('source')&&x.signal===url.searchParams.get('signal'));
      if(!s)return route.fulfill({status:404,json:{}});
      const buckets=Array.from({length:7200/step},(_,i)=>{
        const mean=(s===second?25:s===humidity?55:20)+i/10;
        return {uptime_ms:i*step*1000,epoch_s:epoch+i*step,time_consistent:true,captures:step/30,valid:step/30,
          minimum:mean-1,maximum:mean+1,mean};
      });
      if(tier==='weekly')buckets.splice(1,1);
      if(s===port&&tier==='monthly')for(const bucket of buckets)bucket.uptime_ms+=1000;
      return send({...s,available:true,interval_s:step,buckets});
    }
    return route.fulfill({status:404,json:{}});
  });
  await page.addInitScript(lang=>localStorage.setItem('grova.uiLanguage',lang),lang);
  await page.goto(root+'/');
  await page.waitForFunction(()=>connected&&historyData&&!historyBusy);
  await page.click('#nav-history');
  await page.waitForFunction(()=>!historyBusy);
  const snap=async label=>{
    if(args['--screenshots']&&width===390){
      await page.screenshot({path:path.join(args['--screenshots'],label+'-'+lang+'.png')});
      console.log(label,lang,'chart',await page.locator('#trendCanvas').boundingBox());
    }
  };
  await snap(before?'before':'after');
  if(before){assert.deepEqual(errors,[]);await page.close();return;}
  const plot=page.locator('#trendCanvas');
  assert(await plot.isVisible());
  const size=await plot.boundingBox();
  assert(size.height>=205 && size.y+size.height<770,JSON.stringify(size));
  const title=await page.locator('#historyHeading').boundingBox();
  const daily=await page.locator('#dailyReportTitle').boundingBox();
  assert(daily.height>=44&&daily.x>=title.x+title.width&&daily.y<title.y+title.height&&daily.y+daily.height>title.y,
    'Closed daily report must share the heading row and keep a full touch target');
  const fits=()=>page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth);
  assert(await fits());
  assert.equal(await page.locator('#view-history details[open]').count(),0);
  const de=lang==='de',pick=page.locator('#trendSeries'),report=page.locator('#trendStatus');
  const coverage=page.locator('#trendResolution');
  const period=async id=>{
    await page.locator('#trendPeriods [data-range="'+id+'"]').click();
    await page.waitForFunction(id=>el('trendRange').value===id&&!trendAggregateBusy&&!historyBusy,id);
    assert.equal(await page.locator('#trendPeriods [aria-pressed=true]').getAttribute('data-range'),id);
    assert(await fits(),lang+' '+width+' '+id);
  };
  const exportCsv=async id=>{
    const [download]=await Promise.all([page.waitForEvent('download'),page.locator('#'+id).click()]);
    return fs.readFileSync(await download.path(),'utf8').trim().split('\r\n');
  };
  const segments=()=>page.evaluate(()=>{
    const ctx=el('trendCanvas').getContext('2d'),line=ctx.lineTo;
    let count=0;
    ctx.lineTo=function(...args){if(ctx.lineWidth===2)count++;return line.apply(this,args);};
    try{drawHistory();return count;}finally{ctx.lineTo=line;}
  });
  assert.equal(await page.locator('#view-history select[id$="Language"]').count(),0);
  assert.match(await coverage.innerText(),/115 \/ 120/);
  assert.match(await coverage.innerText(),de?/30-s-Werte.*seit Neustart/:/30-sec readings.*since restart/);
  assert.equal(await segments(),113,'Null readings break both edges of the gap');
  await pick.selectOption(key(second));
  await period('daily');
  assert.equal(await pick.inputValue(),key(second));
  assert.match(await coverage.innerText(),de?/2 h.*5-Min\.-Werte/:/2 h.*5-min averages/);
  assert.match(await page.locator('#trendMin').innerText(),/24 °C/);
  assert.match(await page.locator('#trendMax').innerText(),/28[.,]3 °C/);
  await page.locator('#trendDetails > summary').click();
  await page.locator('#dailyHistoryTable').waitFor({state:'visible'});
  assert.equal(await page.locator('#dailyBuckets tr').count(),24);
  assert.match(await page.locator('#dailyHistoryCaption').innerText(),/ch1/);
  const dailyCsv=await exportCsv('trendCsv');
  assert.equal(dailyCsv.length,25);
  assert(dailyCsv[0].includes('mean:'+key(second)+' [C]'));
  assert(dailyCsv[1].endsWith(',25'));
  assert(await fits());
  await period('weekly');
  assert.equal(await segments(),1,'No interpolation across an absent aggregate bucket');
  assert.equal(await page.locator('#dailyBuckets tr').count(),3);
  assert.equal(await pick.inputValue(),key(second));
  missing=true;
  await period('monthly');
  assert.equal(await pick.inputValue(),key(second));
  assert.match(await report.innerText(),de?/Messreihe.*nicht verfügbar/:/Series unavailable/);
  assert(await page.locator('#trendCsv').isDisabled());
  assert(await page.locator('#dailyHistoryTable').isHidden());
  assert(await page.locator('#trendStats').isHidden());
  missing=false;
  await period('monthly');
  assert.equal(await pick.inputValue(),key(second));
  assert.equal(await page.locator('#dailyBuckets tr').count(),2);
  await period('60');
  assert.equal(await pick.inputValue(),key(second));
  assert.equal(await page.locator('#liveTable tbody tr').count(),120);
  await page.click('#compareButton');
  await page.selectOption('#trendCompare',key(humidity));
  await page.click('#outputButton');
  await page.selectOption('#trendOutput',key(port));
  assert(await page.locator('#compareTrack canvas').isVisible());
  assert.match(await page.locator('#compareTrack p').innerText(),/%/);
  assert(await page.locator('#outputTrack canvas').isVisible());
  assert(await fits());
  const liveCsv=await exportCsv('trendCsv');
  assert.equal(liveCsv.length,121);
  assert.equal(liveCsv[0],'uptime_ms,epoch_s,value:'+key(second)+' [C],value:'+key(humidity)+' [%],value:'+key(port)+' [%]');
  assert(liveCsv[57].endsWith(',,,'));
  await period('daily');
  assert(await page.locator('#outputTrack canvas').isVisible());
  assert(await page.locator('#compareTrack canvas').isVisible());
  assert.equal(await page.locator('#trendCompare').inputValue(),key(humidity));
  assert.equal(await page.locator('#trendOutput').inputValue(),key(port));
  assert.equal(await pick.inputValue(),key(second));
  await period('monthly');
  assert(await page.locator('#outputTrack canvas').isHidden());
  assert.match(await page.locator('#outputTrack p').innerText(),de?/Keine zeitlich passenden/:/No time-aligned/);
  assert(await page.locator('#compareTrack canvas').isVisible());
  await period('daily');
  offline=true;
  await refresh(page);
  assert.match(await report.innerText(),de?/nicht erreichbar/:/offline/);
  assert(await page.locator('#historyCsv').isHidden());
  offline=false;
  await refresh(page);
  await page.waitForFunction(()=>connected&&!historyBusy&&!trendAggregateBusy&&chartStatus==='aggregate');
  assert.equal(await pick.inputValue(),key(second));
  assert.equal(await page.locator('#dailyBuckets tr').count(),24);
  await period('60');
  await page.selectOption('#trendOutput','');
  await page.selectOption('#trendCompare','');
  series[1].values[119]=null;
  await page.evaluate(()=>refreshHistory());
  assert.match(await page.locator('#latestCaption').innerText(),/09:59:00/);
  assert.equal(await page.locator('#trendLatest').innerText(),await page.evaluate(()=>periodMeasure(historyData.series[1].values[118],'C')));
  empty=true;
  status.boot_session_id='abcdef0000000001';
  status.uptime_s=2;
  await refresh(page);
  await page.waitForFunction(()=>!historyBusy&&!historyData.samples.length);
  assert.match(await report.innerText(),de?/noch keine Daten/:/No data/);
  assert(await page.locator('#trendStats').isHidden());
  assert(await page.locator('#trendCsv').isDisabled());
  assert(await fits());
  assert.deepEqual(errors,[]);
  assert.deepEqual(writes,[]);
  await page.close();
}
(async()=>{
  const browser=await chromium.launch({executablePath:args['--browser']});
  try{
    for(const lang of ['de','en']){
      if(args['--before'])await run(browser,390,lang,true);
      for(const width of [320,390,1440]){
        await run(browser,width,lang);
        console.log('History view passed',width,lang);
      }
    }
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
