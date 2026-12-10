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
  const blank = fs.readFileSync(options['--blank']);
  const failures = [];
  let downloads = 0, polls = 0;
  const server = http.createServer((req, res) => {
    if (req.method !== 'GET') failures.push(req.method);
    if (req.url === '/') {
      if (!(req.headers['accept-encoding'] || '').split(/,\s*/).includes('gzip')) failures.push('missing gzip offer');
      downloads++;
      res.writeHead(200, {'Content-Type': 'text/html; charset=utf-8', 'Content-Encoding': 'gzip',
        'Content-Length': compressed.length, 'Vary': 'Accept-Encoding'});
      res.end(compressed);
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
    assert.deepEqual(failures, []);
    console.log('Two concurrent browser contexts loaded the compiled dashboard and received status (' +
      compressed.length + ' encoded bytes and ' + size + ' decoded bytes each).');
  } finally {
    await browser.close();
    if (server.listening) await new Promise(resolve => server.close(resolve));
  }
}
main().catch(error => {console.error(error); process.exitCode = 1;});
