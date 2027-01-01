// Real WebGL pages from two local deployments. The older copy only differs in
// its version stamp, so this test does not require an archived release.
const {chromium} = require(process.argv[3] || 'playwright');
const {readFileSync} = require('node:fs');
const {createServer} = require('node:http');
const {resolve} = require('node:path');
const assert = require('node:assert/strict');
const offer = require('./warmup.cjs');

async function run() {
    const file = name => readFileSync(resolve(process.argv[2] || 'dist', name));
    const html = file('index.html').toString();
    const version = html.match(/<meta name="slipstream-version" content="([\d.]+)">/)[1];
    const old = html.replaceAll(version, '0.0.0');
    assert.notEqual(old, html);
    const mime = {'slipstream.js':'text/javascript', 'slipstream.wasm':'application/wasm'};
    let pages = 0, checks = 0, resume, scenario;
    const loads = [];
    const server = createServer((req, res) => {
        const url = new URL(req.url, 'http://localhost');
        const name = url.pathname.split('/').pop();
        if (Object.hasOwn(mime, name)) {
            loads.push(name + url.search);
            res.writeHead(200, {'Content-Type':mime[name], 'Cache-Control':'public,max-age=86400'});
            return res.end(file(name));
        }
        if (name !== 'index.html') return res.writeHead(204).end();
        res.writeHead(200, {'Content-Type':'text/html', 'Cache-Control':'public,max-age=86400'});
        if (req.headers['sec-fetch-dest'] === 'document') {
            ++pages;
            return res.end(scenario === 'upgrade' && pages > 1 ? html : old);
        }
        ++checks;
        if (scenario === 'delay') resume = () => res.end(html);
        else if (scenario === 'bad') res.end(html.replaceAll(version, '9.9.9/elsewhere'));
        else res.end(html);
    });
    await new Promise(ready => server.listen(0, '127.0.0.1', ready));
    const base = 'http://127.0.0.1:' + server.address().port;
    let browser;
    try {
        browser = await chromium.launch({
            headless:true, executablePath:process.env.CHROME || undefined,
            args:['--use-angle=swiftshader','--enable-unsafe-swiftshader']
        });
        const errors = [];
        const phase = p => page.waitForFunction(t => document.querySelector('#canvas')?.dataset.phase === t, p);
        let page;
        async function open(test, path) {
            if (page) await page.close();
            scenario = test;
            pages = checks = 0;
            page = await browser.newPage({viewport:{width:960,height:540}});
            page.on('pageerror', e => errors.push(e.message));
            if (test === 'upgrade') {
                // Seed only the old page, before its first title frame.
                // The upgraded page must recover this value on its own.
                await page.addInitScript(() => {
                    if (location.protocol === 'http:' && !new URL(location.href).searchParams.has('slipstream-build'))
                        localStorage.setItem('save-test', 'present');
                });
            }
            // A slow WebGL frame can delay the menu observation until
            // after the first update request. Listen before navigation.
            const probe = test === 'delay' ?
                page.waitForRequest(r => r.resourceType() === 'fetch' && r.url().endsWith('/index.html')) : null;
            await Promise.all([probe, page.goto(base + (path || '/slipstream/index.html?keep=1'))
                .then(() => phase('menu'))]);
        }
        await open('upgrade');
        await page.waitForURL(base + '/slipstream/index.html?keep=1&slipstream-build=' + version);
        await phase('menu');
        await page.waitForTimeout(2600);
        assert.equal(await page.evaluate(() => localStorage.getItem('save-test')), 'present');
        assert.equal(pages, 2);
        assert.equal(checks, 2);
        for (const name in mime)
            for (const v of ['0.0.0', version]) assert.ok(loads.includes(name + '?v=' + v), name + ' ' + v);
        console.log('Menu updated once, JS and Wasm refreshed, profile retained');
        await open('settings');
        await page.mouse.click(516, 36);
        await page.waitForTimeout(2700);
        assert.equal(checks, 0);
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/slipstream/index.html?keep=1&slipstream-build=' + version);
        console.log('Settings blocked the check until returning to the title');
        await open('planner');
        await page.keyboard.press('u');
        for (const digit of '4729')
            await page.keyboard.press(digit);
        await page.waitForTimeout(2700);
        assert.equal(checks, 0, 'Unsaved custom Endless draft triggered an update');
        assert.equal(pages, 1);
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/slipstream/index.html?keep=1&slipstream-build=' + version);
        console.log('Custom draft protected until close; menu update then succeeds.');
        await open('trial');
        await page.keyboard.press('v');
        for (const digit of '4729')
            await page.keyboard.press(digit);
        await page.waitForTimeout(2700);
        assert.equal(checks, 0, 'Unsaved Ghost Race draft triggered an update');
        assert.equal(pages, 1);
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/slipstream/index.html?keep=1&slipstream-build=' + version);
        console.log('Ghost Race draft protected until close, then title can update');
        for (const when of ['choice','flight']) {
            await open('delay');
            await page.keyboard.press('Enter');
            const finishCheck = async () => {
                resume();
                await page.waitForTimeout(900);
                assert.equal(pages, 1);
                assert.equal(checks, 1);
                await phase(when);
            };
            await offer(page, {onChoice:when === 'choice' ? finishCheck : undefined});
            await phase('opening');
            await page.keyboard.press('Space');
            await phase('flight');
            if (when === 'flight') await finishCheck();
            console.log('Delayed update could not interrupt', when);
        }
        for (const [test, path, expected] of [
            ['stale','/slipstream/index.html?slipstream-build=' + version, 1],
            ['bad','/slipstream/index.html', 1],
            ['combined','/rookfall/native-abc012345def/slipstream/index.html', 0],
            ['return','/slipstream/index.html?return=../play.html', 0],
            ['preview','/slipstream/index.html?preview=1', 0]
        ]) {
            await open(test, path);
            await page.waitForTimeout(2700);
            assert.equal(checks, expected, test);
            assert.equal(pages, 1, test);
            console.log(test, 'passed');
        }
        assert.deepEqual(errors, []);
    } finally {
        if (browser) await browser.close();
        server.close();
    }
}
run().catch(e => {console.error(e);process.exitCode=1;});
