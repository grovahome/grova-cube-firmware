// Connect only to the native paired app started by check_paired_access.py.
// Each browser process trusts the disposable test issuer in an isolated HOME.
const assert = require('node:assert/strict');
const { chromium } = require('playwright');
const [port, home, executablePath] = process.argv.slice(2);
assert(/^\d+$/.test(port) && home);
const origin = 'https://127.0.0.1:' + port;

(async () => {
  const browser = await chromium.launch({
    executablePath, headless: true,
    env: { ...process.env, HOME: home, XDG_CONFIG_HOME: home + '/.config',
      XDG_DATA_HOME: home + '/.local/share', XDG_CACHE_HOME: home + '/.cache' }
  });
  try {
    for (const [role, username, byte] of [['viewer', 'grova1', 'ab'], ['admin', 'grova2', 'cd']]) {
      const context = await browser.newContext({
        viewport: {width: 390, height: 844}, isMobile: true, hasTouch: true,
        httpCredentials: { origin, username, password: byte.repeat(16) }
      });
      const page = await context.newPage();
      const errors = [];
      page.on('pageerror', e => errors.push(e.message));
      const status = page.waitForResponse(r => r.url().startsWith(origin + '/api/v1/status?') && r.ok());
      const dashboard = await page.goto(origin + '/');
      assert.equal(dashboard.status(), 200);
      assert.equal(dashboard.headers()['content-encoding'], 'gzip');
      const observed = await status;
      assert.equal(observed.headers()['x-grova-role'], role);
      assert.equal(observed.headers()['content-encoding'], 'deflate');
      assert.equal((await observed.json()).cube_id, 'grova-core-563412000000');
      await page.waitForFunction(() => connected && !statusBusy && !busy);
      assert.match(await page.locator('#accessNotice').innerText(),
                   role === 'viewer' ? /Nur lesen|Viewer/ : /Administration|Administrator/);
      assert.equal(await page.locator('#saveDisplay').isDisabled(), role === 'viewer');
      const response = await page.evaluate(async () => {
        const r = await fetch('/api/v1/control', {
          method: 'POST', headers: {'Content-Type': 'application/json', 'X-GROVA-Local-Request': '1'},
          body: JSON.stringify({cmd: 'stop_all'})
        });
        return {code: r.status, body: await r.json()};
      });
      if (role === 'viewer') {
        assert.equal(response.code, 403);
        assert.equal(response.body.error, 'ACCESS_ROLE');
      } else {
        assert.equal(response.code, 200);
        assert.equal(response.body.ok, true);
      }
      assert.deepEqual(errors, []);
      await context.close();
    }
    console.log('Mobile Chromium passed native HTTPS, per-client roles, gzip, live status and control permissions');
  } finally {
    await browser.close();
  }
})().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
