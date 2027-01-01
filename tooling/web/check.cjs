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
        const touch = process.argv.includes('--touch');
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
        if (process.argv.includes('--warmup')) {
            if (touch) await page.setViewportSize({width:405,height:720});
            const checkpoint = () => page.evaluate(() => Object.entries(localStorage)
                .filter(([k]) => k.endsWith('/Slipstream/bko-v1.save')));
            await open('');
            await phase('menu');
            if (touch) await page.touchscreen.tap(85,665);
            else await page.keyboard.press('Enter');
            let before;
            await offer(page, {touch, accept:true, onChoice:async () => {
                before = await checkpoint();
                assert.equal(before.length,1);
                await page.waitForTimeout(1400);
                await phase('choice');
            }});
            if (touch) {
                await page.touchscreen.tap(222,50);
                await phase('hold');
                await page.screenshot({path:'warmup-pause.png'});
            } else {
                // Use the ordinary forward+jump inputs. Completing the first
                // drill may earn a medal but must not advance the campaign.
                await page.keyboard.down('w');
                await page.keyboard.press('Space');
                await phase('hold');
                await page.keyboard.up('w');
                await page.screenshot({path:'warmup-grade.png'});
                const score = await page.evaluate(() => Object.entries(localStorage)
                    .find(([k]) => k.endsWith('/Slipstream/school-v1.txt'))?.[1]);
                assert.match(score || '', /^SCHOOL1 [01]\n[123] [1-9]\d*\n/);
            }
            if (touch) await page.touchscreen.tap(105,454);
            else await page.keyboard.press('Escape');
            await phase('opening');
            assert.deepEqual(await checkpoint(), before);
            if (touch) await page.touchscreen.tap(200,350);
            else await page.keyboard.press('Space');
            await phase('flight');
            await open('');
            await phase('menu');
            if (touch) await page.touchscreen.tap(85,665);
            else await page.keyboard.press('Enter');
            await phase('flight');
            assert.deepEqual(await checkpoint(), before);
            assert.deepEqual(errors, []);
            console.log('Warm-up selected, training entered, campaign preserved and continued without another offer');
            return;
        }
        if (process.argv.includes('--portrait')) {
            const save = path => page.screenshot({path:'vertical-' + path + (touch ? '-touch' : '') + '.png'});
            const press = async (x,y) => {
                if (touch) await page.touchscreen.tap(x,y);
                else await page.mouse.click(x,y);
                await page.waitForTimeout(360);
            };
            const shape = async (aspect) => {
                await page.waitForFunction(a => {
                    const el = document.getElementById('canvas'), b = el.getBoundingClientRect();
                    return Math.abs(el.width / el.height - a) < .003 && Math.abs(b.width / b.height - a) < .003;
                },aspect,{timeout:8000});
            };
            await open('?portrait=1');
            await phase('menu');
            await save('locked');
            await shape(9/16);
            await page.setViewportSize({width:405,height:720});
            await open('');
            await phase('menu');
            await shape(9/16);
            await save('menu');
            await press(161,26);
            await save('options');
            await press(269,168);
            await save('rules');
            await press(340,219);
            await press(258,555);
            await save('chosen');
            assert.ok(await page.evaluate(() => Object.values(localStorage).some(v => v.includes('RULES 4 '))), 'Portrait Peaceful selection');
            await press(74,618);
            await phase('flight');
            await save('flight');
            if (touch) await press(222,50);
            else await page.keyboard.press('Escape');
            await phase('hold');
            await save('pause');
            await press(309,332);
            await press(203,395);
            await phase('flight');
            await save('clean');
            await page.setViewportSize({width:720,height:405});
            await shape(16/9);
            await phase('flight');
            await save('landscape');
            if (!touch) {
                await page.keyboard.press('F9');
                await shape(9/16);
                await page.keyboard.press('F9');
                await shape(16/9);
            }
            assert.deepEqual(errors, []);
            console.log('WebGL 9:16, Peaceful, clean HUD and rotation passed');
            return;
        }
        if (process.argv.includes('--peaceful')) {
            const packets = [];
            await ctx.route('https://aridlin.pl/slipstream/rooms/', route => {
                packets.push(route.request().postData());
                return route.abort();
            });
            const press = async (x, y) => {
                if (touch) await page.touchscreen.tap(x, y);
                else await page.mouse.click(x, y);
                await page.waitForTimeout(330);
            };
            const save = path => page.screenshot({path:'peaceful-' + path + (touch ? '-touch' : '') + '.png'});
            await open('');
            await phase('menu');
            await press(512, 36);    // Settings
            await press(359, 75);    // Difficulty
            await press(381, 126);   // Peaceful
            await save('settings');
            await press(327, 470);
            const profile = () => page.evaluate(() => Object.values(localStorage).some(v => v.includes('RULES 4 ')));
            assert.ok(await profile(), 'Peaceful did not persist');
            await open('');
            await phase('menu');
            await press(348, 340);   // Endless
            await phase('flight');
            await save('flight');
            const pause = async () => {
                if (touch) await press(748, 89);
                else await page.keyboard.press('Escape');
                await phase('hold');
            };
            await pause();
            await save('pause');
            await press(584, 241);  // Hide HUD
            await press(481, 301);
            await phase('flight');
            await save('clean');
            if (!touch) {
                // Run off the starting deck and allow time for a rewind.
                await page.keyboard.down('s');
                await page.waitForTimeout(4250);
                await page.keyboard.up('s');
                await page.waitForTimeout(2050);
                await phase('flight');
            }
            await pause();
            await press(584, 241);  // Show HUD
            await press(481, 301);
            await phase('flight');
            await save('restored');
            await pause();
            await press(403, 409);
            await phase('menu');
            assert.ok(await profile());
            assert.deepEqual(packets, []);
            assert.ok(await page.evaluate(() => !Object.keys(localStorage).some(k => k.includes('/distance-'))));
            assert.deepEqual(errors, []);
            console.log('Peaceful profile, Endless launch, HUD controls, pause and record isolation passed');
            return;
        }
        if (process.argv.includes('--journey')) {
            // Exercise the real WASM save and network paths without posting QA records.
            const packets = [];
            await ctx.route('https://aridlin.pl/slipstream/rooms/', route => {
                packets.push(route.request().postDataBuffer().toString());
                return route.fulfill({status:200, headers:{'Access-Control-Allow-Origin':'*'}, body:'D1 651'});
            });
            const launch = async key => {
                await open('');
                await phase('menu');
                await page.keyboard.press(key);
                await phase('flight');
            };
            await launch('e');
            await page.keyboard.down('w');
            await phase('hold');
            await page.keyboard.up('w');
            const records = () => page.evaluate(() => Object.entries(localStorage)
                .filter(([name]) => name.startsWith('slipstream.v1:') && name.includes('/distance-')));
            const files = await records();
            assert.equal(files.length, 1);
            assert.match(files[0][0], /distance-open-[012]-preset\.txt$/);
            assert.match(files[0][1], /^G2 \d+ [1-9]\d* [1-9]\d*\n/);
            await page.waitForTimeout(500);
            await page.screenshot({path:'endless-score.png'});
            await launch('e');
            await page.keyboard.down('s');
            await page.waitForTimeout(600);
            await page.keyboard.up('s');
            await page.screenshot({path:'endless-ghost.png'});
            await launch('d');
            await page.waitForTimeout(500);
            await page.screenshot({path:'daily.png'});
            assert.deepEqual(await records(),files);
            assert.match(packets[0],/^D1 0 [0-2] 0 0$/);
            assert.ok(packets.some(p => /^D1 0 [0-2] [1-9]\d* [1-9]\d*$/.test(p)));
            assert.match(packets.at(-1),/^D1 [1-9]\d+ [0-2] 0 0$/);
            assert.deepEqual(errors,[]);
            console.log('Endless and Daily loaded, replay persisted, isolated boards queried and score sent to local fixture');
            return;
        }
        if (touch) {
            await open('');
            await phase('menu');
            await page.touchscreen.tap(137,424);
            await offer(page, {touch});
            await phase('opening');
            await page.touchscreen.tap(381,376);
            await phase('flight');
            await page.waitForTimeout(1150);
            await page.screenshot({path:'mobile.png'});
            await page.touchscreen.tap(748,89);
            await phase('hold');
            await page.touchscreen.tap(482,302);
            await phase('flight');
            assert.deepEqual(errors, []);
            await page.touchscreen.tap(748,89);
            await phase('hold');
            await page.touchscreen.tap(403,409);
            await phase('menu');
            await open('?story=1&preview=1');
            await phase('opening');
            await page.touchscreen.tap(381,376);
            await phase('flight');
            await page.touchscreen.tap(748,89);
            await phase('hold');
            await page.touchscreen.tap(403,409);
            await page.waitForURL(base + '/index.html', {timeout:8000});
            assert.deepEqual(errors, []);
            console.log('Touch resume and standalone and story Main Menu destinations passed');
            return;
        }
        const saves = () => page.evaluate(() => Object.keys(localStorage).filter(k => k.startsWith('slipstream.v1:')));
        await open('?story=1&black-sun=1&preview=1');
        await phase('room');
        await page.screenshot({path:'room.png'});
        await page.keyboard.press('Space');
        await offer(page, {accept:true});
        await page.keyboard.press('Escape');
        await phase('hold');
        await page.keyboard.press('Escape');
        await phase('opening');
        await page.keyboard.press('Space');
        await phase('flight');
        await page.keyboard.down('w');
        await page.waitForTimeout(380);
        await page.keyboard.up('w');
        await page.screenshot({path:'flight.png'});
        const previewKeys = await saves();
        assert.ok(previewKeys.some(k => k.endsWith('Slipstream-preview/bko-v1.save')));
        assert.ok(previewKeys.every(k => k.includes('/Slipstream-preview/')));
        const snapshot = await page.evaluate(() => Object.entries(localStorage));
        await open('?story=1&black-sun=1&preview=1');
        await phase('room');
        await page.keyboard.press('Space');
        await offer(page);
        await phase('opening');
        assert.deepEqual(await page.evaluate(() => Object.entries(localStorage)), snapshot);
        await open('?story=1&preview=1');
        await phase('flight');
        assert.deepEqual(await page.evaluate(() => Object.entries(localStorage)), snapshot);
        await open('?story=1&menu=1');
        await phase('menu');
        assert.ok(!(await saves()).some(k => k.endsWith('Slipstream-story/bko-v1.save')));
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/index.html', {timeout:8000});
        await open('?story');
        await phase('opening');
        await page.keyboard.press('Space');
        await phase('flight');
        assert.ok((await saves()).some(k => k.endsWith('Slipstream-story/bko-v1.save')));
        for (let visit = 0; visit < 2; ++visit) {
            await page.keyboard.press('Escape');
            await phase('hold');
            await page.mouse.click(403,409);
            await page.waitForURL(base + '/index.html', {timeout:8000});
            await open('?story=1&menu=1');
            await phase('menu');
            await page.keyboard.press('Enter');
            await phase('flight');
        }
        await open('?return=../index.html%3Fback');
        await phase('menu');
        await page.screenshot({path:'menu.png'});
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/index.html?back', {timeout:8000});
        await page.goto(base + '/rookfall/native-abc012345def/slipstream/index.html');
        await phase('menu');
        await page.keyboard.press('Escape');
        await page.waitForURL(base + '/rookfall/', {timeout:8000});
        await open('');
        await phase('menu');
        await page.mouse.click(136,423);
        await offer(page);
        await phase('opening');
        await page.keyboard.press('Space');
        await phase('flight');
        await page.mouse.click(480,270);
        await page.waitForFunction(() => document.pointerLockElement === document.getElementById('canvas'));
        await page.mouse.move(493,288);
        assert.equal(await page.evaluate(() => Module.SDL2.audioContext.state), 'running');
        await page.keyboard.press('Escape');
        await phase('hold');
        await page.waitForFunction(() => document.pointerLockElement === null);
        await page.mouse.click(482,302);
        await phase('flight');
        await page.keyboard.press('Escape');
        await phase('hold');
        await page.mouse.click(403,409);
        await phase('menu');
        console.log('Mouse play, pointer lock, audio, pause, resume and standalone Main Menu passed');
        assert.deepEqual(errors, []);
        console.log('Browser story, skips, preview isolation, save reload, menu and return passed');
    } finally {
        if (browser) await browser.close();
        server.close();
    }
}
run().catch(e => {console.error(e);process.exitCode=1;});
