// Offline, temporary browser context. Pass a dist folder followed by an
// optional Playwright module path. No game profile or live server is used.
const {chromium} = require(process.argv[3] && process.argv[3] !== '--touch' ? process.argv[3] : 'playwright');
const {readFileSync} = require('node:fs');
const {createServer} = require('node:http');
const {resolve} = require('node:path');
const assert = require('node:assert/strict');
const offer = require('./warmup.cjs');

async function run() {
    const dist = resolve(process.argv[2] || 'dist');
    const mime = {'index.html':'text/html', 'slipstream.js':'text/javascript', 'slipstream.wasm':'application/wasm'};
    const server = createServer((req, res) => {
        const path = new URL(req.url, 'http://localhost').pathname;
        if (path === '/rookfall/') return res.end('Versioned return target');
        if (path === '/index.html') return res.end('Return target');
        const root = path.startsWith('/rookfall/native-abc012345def/slipstream/')
            ? '/rookfall/native-abc012345def/slipstream/' : '/slipstream/';
        const name = path.slice(root.length);
        if (!path.startsWith(root) || !Object.hasOwn(mime, name)) {
            res.writeHead(404);
            return res.end();
        }
        res.writeHead(200, {'Content-Type':mime[name]});
        res.end(readFileSync(resolve(dist, name)));
    });
    await new Promise(ready => server.listen(0, '127.0.0.1', ready));
    const base = 'http://127.0.0.1:' + server.address().port;
    let browser;
    try {
        browser = await chromium.launch({
            headless: true,
            executablePath: process.env.CHROME || undefined,
            args: ['--use-angle=swiftshader','--enable-unsafe-swiftshader']
        });
        const standalone = process.argv.includes('--standalone');
        const touch = true;
        const ctx = await browser.newContext({viewport:{width:960,height:540}, hasTouch:touch, isMobile:touch});
        await ctx.route('**/*', route => route.request().url().startsWith(base + '/')
            ? route.continue() : route.abort());
        const page = await ctx.newPage();
        const errors = [];
        page.on('console', m => {
            if (m.type() !== 'debug') console.log(m.type(), m.text().slice(0, 420));
            if (m.type() === 'error') errors.push(m.text());
        });
        page.on('pageerror', e => {console.error(e.message, e.stack); errors.push(e.message)});
        const open = query => page.goto(base + '/slipstream/index.html' + query);
        const phase = async p => {
            await page.waitForFunction(t => document.querySelector('#canvas')?.dataset.phase === t ||
                document.getElementById('wait')?.textContent.includes('Could not start'), p, {timeout:30000});
            assert.equal(await page.locator('#canvas').getAttribute('data-phase'), p);
            console.log('reached', p);
        };
        const shot=async label=>{
            await page.screenshot({path:label+'.png'});
            console.log(label,await page.locator('#canvas').getAttribute('data-phase'));
        };
        const tap=async(x,y)=>{ await page.touchscreen.tap(x,y); await page.waitForTimeout(510); };
        const lessons=()=>standalone ? tap(202,508) : tap(321,618);
        const menu=async()=>{await open(''); await phase('menu'); await page.waitForTimeout(650); };
        const profile=async()=>page.evaluate(()=>Object.entries(localStorage).filter(([k])=>k.endsWith('/school-v1.txt')));
        const checkHints=async n=>{
            const entries=await profile();
            assert.equal(entries.length,1);
            const [[k,v]]=entries;
            assert.ok(k.includes(standalone ? 'Slipstream/' : 'Slipstream-095-test/'));
            assert.ok(v.startsWith('SCHOOL1 '+n+'\n'));
        };
        const orientation=async(width,height)=>{await page.setViewportSize({width,height}); await page.waitForTimeout(660);};
        await orientation(405,720);
        await menu();
        await shot('01-title');
        await lessons(); await shot('02-school');
        // A replay launched here must return to the lesson list. The next
        // controls are only present there, and no campaign should be created.
        await tap(248,618);
        await offer(page, {touch});
        await phase('menu');
        await shot('02-return');
        await tap(164,205); await shot('03-glide');
        await tap(156,618); await shot('04-off');
        await checkHints(0);
        await tap(156,618);
        await checkHints(1);
        await tap(340,617); await shot('05-flying');
        await phase('flight');
        await tap(222,50); await shot('06-pause');
        await phase('hold');
        await tap(301,414); await phase('flight');
        await tap(222,50); await phase('hold');
        await tap(104,416); await phase('flight');
        await tap(222,50); await phase('hold');
        await tap(105,454); await phase('menu'); await shot('07-lessons');
        await tap(182,390); await shot('08-final');
        await tap(60,618); await shot('09-back');
        await menu(); await checkHints(1);
        assert.equal(await page.evaluate(()=>Object.keys(localStorage).some(k=>k.endsWith('bko-v1.save'))),false);
        // A browser that refuses the write must leave the previous preference intact.
        await page.evaluate(() => {
            const save=Storage.prototype.setItem;
            Storage.prototype.setItem=function(name,value) {
                if(name.endsWith('/school-v1.txt')) throw new DOMException('Full','QuotaExceededError');
                return save.call(this,name,value);
            };
        });
        await lessons(); await tap(156,618);
        await shot('10-storage');
        await checkHints(1);
        await menu(); await checkHints(1);
        assert.deepEqual(errors,[]);
        console.log('PASS touch select, persist hints, fly, pause, resume, retry, lessons and return. No campaign checkpoint written.');

    } finally {
        if (browser) await browser.close();
        server.close();
    }
}
run().catch(e => {console.error(e);process.exitCode=1;});
