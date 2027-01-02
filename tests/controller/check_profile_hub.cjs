// Exercise consent, search and an offline download through the operator entry points.
const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const { createHash } = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const { chromium } = require('playwright');

async function run() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'grova-profile-hub-'));
  let browser;
  try {
    const profiles = path.join(dir, 'profiles');
    fs.cpSync('profiles', profiles, { recursive: true });
    const catalog = path.join(profiles, 'catalog.json');
    const index = JSON.parse(fs.readFileSync(catalog));
    const original = index.profiles[0];
    const profile = JSON.parse(fs.readFileSync(path.join(profiles, original.path)));
    profile.version = '0.2.0';
    profile.minimum_firmware_version = 'founder-dev.test';
    profile.description = 'Local <sensor> review';
    const bytes = Buffer.from(JSON.stringify(profile));
    const revision = { ...original, version: profile.version, path: 'library/' + profile.id + '-0.2.0.json',
      sha256: createHash('sha256').update(bytes).digest('hex') };
    fs.mkdirSync(path.join(profiles, 'library'), { recursive: true });
    fs.writeFileSync(path.join(profiles, revision.path), bytes);
    index.profiles.push(revision);
    fs.writeFileSync(catalog, JSON.stringify(index));
    const file = path.join(dir, 'index.html');
    const cli = (...args) => {
      const result = spawnSync(process.env.PYTHON || 'python', args, { encoding: 'utf8' });
      if (result.error) throw result.error;
      return result;
    };
    const build = (...args) => cli('tools/profile_hub.py', file, '--catalog', catalog, ...args);
    assert.notEqual(build().status, 0);
    assert.notEqual(build('--approve', original.sha256, '--approve', '0'.repeat(64)).status, 0);
    assert(!fs.existsSync(file));
    const built = build('--approve', original.sha256, '--approve', revision.sha256);
    assert.equal(built.status, 0, built.stderr);
    const pageBytes = fs.readFileSync(file);
    assert.notEqual(build('--approve', original.sha256).status, 0);
    assert.deepEqual(fs.readFileSync(file), pageBytes);
    browser = await chromium.launch({ executablePath: process.env.GROVA_TEST_CHROMIUM || undefined });
    const context = await browser.newContext({ offline: true });
    const page = await context.newPage();
    await page.goto(pathToFileURL(file).href);
    const visible = page.locator('article:visible');
    assert.equal(await visible.count(), 2);
    await page.getByLabel('Search profiles').fill('does-not-exist');
    assert.equal(await visible.count(), 0);
    await page.getByLabel('Search profiles').fill(profile.id);
    await page.getByLabel('Target firmware', { exact: false }).fill('other');
    assert.equal(await visible.count(), 1);
    assert((await visible.textContent()).includes(original.version));
    await page.getByLabel('Target firmware', { exact: false }).fill(profile.minimum_firmware_version);
    assert.equal(await visible.count(), 2);
    await page.getByLabel('Search profiles').fill('0.2.0');
    assert.equal(await visible.count(), 1);
    assert((await visible.textContent()).includes('Local <sensor> review'));
    await visible.locator('summary').click();
    assert.equal(await visible.locator('code').textContent(), 'SHA-256 ' + revision.sha256);
    const pending = page.waitForEvent('download');
    await visible.getByRole('link').click();
    const download = await pending;
    const saved = path.join(dir, download.suggestedFilename());
    await download.saveAs(saved);
    assert.deepEqual(fs.readFileSync(saved), bytes);
    assert.equal(cli('tools/validate_profiles.py', saved, '--firmware-version', profile.minimum_firmware_version).status, 0);
    fs.unlinkSync(file);
    fs.appendFileSync(path.join(profiles, revision.path), ' ');
    assert.notEqual(build('--approve', revision.sha256).status, 0);
    assert(!fs.existsSync(file));
    console.log('Profile hub passed consent, exact compatibility, offline search, review and byte-exact download');
  } finally {
    if (browser) await browser.close();
    fs.rmSync(dir, { recursive: true, force: true });
  }
}
run().catch(error => { console.error(error); process.exitCode = 1; });
