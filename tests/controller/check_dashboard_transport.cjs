// Load the binary response produced by the native Founder HTTP route in two independent browser contexts.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const zlib = require('node:zlib');

async function main() {
  const options = {};
  for (let i = 2; i < process.argv.length; i += 2) options[process.argv[i]] = process.argv[i + 1];
  const { chromium } = require(options['--playwright'] || 'playwright');
  const compressed = fs.readFileSync(options['--dashboard-gzip']);
  const size = zlib.gunzipSync(compressed).length;
  const headerLines = fs.readFileSync(options['--dashboard-gzip'] + '.headers', 'latin1').split('\r\n');
  const headers = Object.fromEntries(headerLines.slice(1).filter(Boolean).map(line => {
    const sep = line.indexOf(': ');
    assert(sep > 0);
    return [line.slice(0, sep), line.slice(sep + 2)];
  }));
  assert.equal(headers['Content-Security-Policy'], "frame-ancestors 'self'");
  assert.equal(headers['X-Frame-Options'], 'SAMEORIGIN');
  assert.equal(headers['Content-Encoding'], 'gzip');
  assert.equal(Number(headers['Content-Length']), compressed.length);
  const blank = fs.readFileSync(options['--blank']);
  const failures = [];
  let downloads = 0, polls = 0;
  const frame = res => {
    res.writeHead(200, {'Content-Type': 'text/html'});
    res.end('<iframe name="dashboard" src="http://127.0.0.1:' + server.address().port + '/"></iframe>');
  };
  const other = http.createServer((req, res) => frame(res));
  const server = http.createServer((req, res) => {
    if (req.method !== 'GET') failures.push(req.method);
    if (req.url === '/') {
      if (!(req.headers['accept-encoding'] || '').split(/,\s*/).includes('gzip')) failures.push('missing gzip offer');
      downloads++;
      res.writeHead(200, headers);
      res.end(compressed);
    } else if (req.url === '/frame') {
      frame(res);
    } else if (req.url === '/api/v1/status?compression=deflate') {
      polls++;
      res.writeHead(200, {'Content-Type': 'application/json', 'Cache-Control': 'no-store'});
      res.end(blank);
    } else {
      res.writeHead(404);
      res.end();
    }
  });
  const browser = await chromium.launch({headless: true,
    ...(options['--browser'] ? {executablePath: options['--browser']} : {})});
  try {
    await new Promise((resolve, reject) => {
      server.once('error', reject);
      server.listen(0, '127.0.0.1', resolve);
    });
    const pages = await Promise.all([browser.newPage(), browser.newPage()]);
    await Promise.all(pages.map(async page => {
      page.on('pageerror', error => failures.push(error.message));
      await page.goto('http://127.0.0.1:' + server.address().port + '/');
      await page.waitForFunction(() => connected && state?.cube_id);
      assert.equal(await page.title(), 'GROVA Core');
      const bytes = await page.evaluate(() => {
        const nav = performance.getEntriesByType('navigation')[0];
        return [nav.encodedBodySize, nav.decodedBodySize];
      });
      assert.deepEqual(bytes, [compressed.length, size]);
    }));
    assert.equal(downloads, 2);
    assert(polls >= 2);
    await Promise.all(pages.map(page => page.close()));
    await new Promise((resolve, reject) => {
      other.once('error', reject);
      other.listen(0, '127.0.0.1', resolve);
    });
    const embedded = await browser.newPage();
    await embedded.goto('http://127.0.0.1:' + server.address().port + '/frame');
    const dashboard = embedded.frame({name: 'dashboard'});
    await dashboard.waitForFunction(() => connected && state?.cube_id);
    assert.equal(await dashboard.title(), 'GROVA Core');
    await embedded.close();
    const outside = await browser.newPage();
    const issues = [];
    outside.on('console', message => issues.push(message.text()));
    const before = polls;
    await outside.goto('http://127.0.0.1:' + other.address().port + '/frame');
    assert.equal(downloads, 4);
    assert(issues.some(text => /frame-ancestors|X-Frame-Options/i.test(text)), issues.join(' '));
    assert.equal(polls, before);
    assert.deepEqual(failures, []);
    console.log('Compiled headers allowed a local frame and blocked the cross-origin frame before polling.');
    console.log('Two concurrent browser contexts loaded the compiled dashboard and received status (' +
      compressed.length + ' encoded bytes and ' + size + ' decoded bytes each).');
  } finally {
    await browser.close();
    if (other.listening) await new Promise(resolve => other.close(resolve));
    if (server.listening) await new Promise(resolve => server.close(resolve));
  }
}
main().catch(error => {console.error(error); process.exitCode = 1;});
