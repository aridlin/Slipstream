// Run from a fresh evidence directory with Node, the unpacked web build,
// and Playwright (or an explicit path to playwright-core as the second argument).
// Uses loopback, a temporary profile, and no existing browser session.
const {chromium} = require(process.argv[3] || 'playwright');
const {readFileSync} = require('node:fs');
const {createServer} = require('node:http');
const {resolve} = require('node:path');
const assert = require('node:assert/strict');
const offer = require('./warmup.cjs');

async function run() {
    const dist = resolve(process.argv[2] || 'dist');
    const mime = {'index.html':'text/html', 'slipstream.js':'text/javascript', 'slipstream.wasm':'application/wasm'};
    const server = createServer((req,res) => {
        const name = new URL(req.url, 'http://localhost').pathname.slice('/slipstream/'.length);
        if (!Object.hasOwn(mime,name)) return res.writeHead(404).end();
        res.writeHead(200, {'Content-Type':mime[name]});
        res.end(readFileSync(resolve(dist,name)));
    });
    await new Promise(ready => server.listen(0,'127.0.0.1',ready));
    let browser;
    try {
        const base = 'http://127.0.0.1:' + server.address().port;
        browser = await chromium.launch({headless:true, executablePath:process.env.CHROME || undefined,
            args:['--use-angle=swiftshader','--enable-unsafe-swiftshader']});
        const ctx = await browser.newContext({viewport:{width:405,height:720},hasTouch:true,isMobile:true});
        await ctx.route('**/*', route => route.request().url().startsWith(base+'/')
            ? route.continue() : route.abort());
        const errors = [];
        ctx.on('page',p => {
            p.on('pageerror', e => { console.error(e); errors.push(e.message); });
            p.on('console', m => { if (m.type()==='error') console.log(m.text().slice(0,170)); });
        });
        const page = await ctx.newPage();
        const phase = async (p,tab=page) => {
            await tab.waitForFunction(t=>document.querySelector('#canvas')?.dataset.phase===t ||
                document.getElementById('wait')?.textContent.includes('Could not start'),p,{timeout:20000});
            assert.equal(await tab.locator('#canvas').getAttribute('data-phase'),p);
        };
        const frame = (tab=page) => tab.evaluate(() => new Promise(ok =>
            requestAnimationFrame(() => requestAnimationFrame(() => requestAnimationFrame(() => ok())))));
        const shot = async label=>{
            await page.screenshot({path:label+'.png'});
            console.log(label,await page.locator('#canvas').getAttribute('data-phase'));
        };
        const press = async (key,tab=page)=>{await tab.keyboard.press(key); await frame(tab);};
        const tap = async(x,y)=>{await page.touchscreen.tap(x,y); await frame();};
        const title = async(tab=page)=>{
            await tab.bringToFront();
            await tab.goto(base+'/slipstream/index.html?menu=1');
            await phase('menu',tab);
            await frame(tab);
        };

        const bank = slot => 'bko-v1'+(slot===1?'':'-'+slot)+'.save';
        const marker = 'campaign-slot-v1.txt';
        const records = () => page.evaluate(() => Object.entries(localStorage)
            .filter(([k])=>k.startsWith('slipstream.v1:')).sort());
        await title();
        await shot('01-title');
        await tap(85,665);
        await offer(page);
        await phase('opening');
        const match = (await records()).filter(([k])=>k.endsWith('/'+bank(1)));
        assert.equal(match.length,1);
        const baseKey = match[0][0].slice(0,-bank(1).length);
        const first = match[0][1];
        assert.match(first,/^SLIP-BKO 1 1 /);
        const get = name => page.evaluate(k=>localStorage.getItem(k),baseKey+name);
        const selected = n => get(marker).then(v=>assert.equal(v,'SLOT1 '+n+'\n'));
        const sidecars = {'beacon-v1.txt':'0 0 0\n','times-30.txt':'1 15.4\n','suit-v1.txt':'SUIT1 0\n'};
        await page.evaluate(([prefix,files])=>{
            for(const [name,value] of Object.entries(files)) localStorage.setItem(prefix+name,value);
        },[baseKey,sidecars]);
        await title();
        await tap(50,545);
        await shot('02-choose');
        await tap(120,241);
        await shot('03-switch');
        await tap(289,607);
        await shot('04-second');
        await selected(2);
        await title();
        await tap(85,665);
        await offer(page);
        await phase('opening');
        const second = await get(bank(2));
        assert.match(second,/^SLIP-BKO 1 1 /);
        assert.equal(await get(bank(1)),first);
        await title();
        await tap(308,665);
        await shot('05-new');
        await tap(289,607);
        await offer(page);
        await phase('opening');
        await selected(3);
        const third = await get(bank(3));
        assert.match(third,/^SLIP-BKO 1 1 /);
        await title();
        await press('j');
        await press('1');
        await press('Enter');
        await shot('06-confirm');
        await press('Enter');
        await press('Escape');
        await shot('07-cancel');
        await selected(3);
        assert.equal(await get(bank(1)),first);
        assert.equal(await get(bank(2)),second);
        assert.equal(await get(bank(3)),third);
        console.log('PASS portrait touch, fresh starts, slot switching, reloading and cancellation');

        // A running tab owns the slot it opened. A different tab can switch
        // the boot preference without moving the first tab's campaign.
        await page.evaluate(()=>{
            window.bankReads=[];
            const original=Storage.prototype.getItem;
            Storage.prototype.getItem=function(k){
                if(k.endsWith('.save')) window.bankReads.push(k);
                return original.call(this,k);
            };
        });
        const other=await ctx.newPage();
        await title(other);
        for (const key of ['l','ArrowUp','Enter']) await press(key,other);
        await selected(2);
        await page.bringToFront();
        await press('c');
        await phase('flight');
        assert.deepEqual([...new Set(await page.evaluate(()=>window.bankReads))],[baseKey+bank(3)]);
        await selected(2);
        console.log('PASS tab A continued slot 3 after tab B selected slot 2');

        // Restore a divergent backup that has exactly the same revision.
        // Use another real first-flight record instead of modifying a checksum.
        assert.notEqual(first,third);
        await title();
        for (const key of ['j','3','Enter']) await press(key);
        const restoreBackup = value => other.evaluate(([k,v])=>localStorage.setItem(k,v),
            [baseKey+bank(3),value]);
        await restoreBackup(first);
        await press('y');
        await phase('menu');
        assert.equal(await get(bank(3)),first);
        await selected(2);
        await restoreBackup(third);
        console.log('PASS same-revision divergent backup blocked a stale replacement');

        // While A is deciding to replace a checkpoint, B commits a newer
        // one. A must recheck the same target before honoring confirmation.
        await title();
        for (const key of ['j','1','Enter']) await press(key);
        await other.bringToFront();
        for (const key of ['j','1','Enter','y']) await press(key,other);
        await offer(other);
        await phase('opening',other);
        const newer=await get(bank(1));
        assert.match(newer,/^SLIP-BKO 1 2 /);
        await page.bringToFront();
        await press('y');
        await shot('08-stale');
        await phase('menu');
        await selected(1);
        assert.equal(await get(bank(1)),newer);
        assert.equal(await get(bank(2)),second);
        assert.equal(await get(bank(3)),third);
        for(const [name,value] of Object.entries(sidecars)) assert.equal(await get(name),value);
        console.log('PASS stale replacement blocked and other campaigns intact');

        // A deleted slot must disappear from the in-memory file mirror.
        await title();
        await press('l');
        await press('2');
        await other.evaluate(k=>localStorage.removeItem(k),baseKey+bank(2));
        await other.close();
        await press('Enter');
        await shot('09-deleted');
        await selected(1);
        assert.equal(await get(bank(2)),null);
        await press('2');
        await press('Enter');
        await selected(2);
        await shot('10-empty');
        console.log('PASS external deletion refreshed the slot and required reselection');

        // Exhaust the real ephemeral origin, including its last few bytes,
        // then try to start in the empty slot. Nothing should appear saved.
        const quota = await page.evaluate(()=>{
            let used=0, full=0;
            for(let step=1<<22;step;step>>=1){
                try { localStorage.setItem('test-fill','x'.repeat(used+step)); used+=step; }
                catch(e) { if(e.name!=='QuotaExceededError') throw e; full++; }
            }
            return {used,full};
        });
        assert.ok(quota.used>0 && quota.full>0,'Local storage quota was not reached');
        await tap(85,665);
        await shot('11-quota');
        await phase('menu');
        assert.equal(await get(bank(2)),null);
        await selected(2);
        await tap(289,607);
        await phase('opening');
        await press('Enter');
        await phase('flight');
        assert.equal(await get(bank(2)),null);
        await page.evaluate(()=>localStorage.removeItem('test-fill'));
        console.log('PASS full localStorage rejected the new checkpoint and allowed unsaved play');

        // Reject even a same-length slot preference update. A previous valid
        // marker must remain selected until a durable retry is possible.
        await title();
        await page.evaluate(k=>{
            window.refusals=0;
            const set=Storage.prototype.setItem;
            Storage.prototype.setItem=function(name,value){
                if(name===k){
                    window.refusals++;
                    throw new DOMException('Full','QuotaExceededError');
                }
                return set.call(this,name,value);
            };
        },baseKey+marker);
        for (const key of ['l','3','Enter']) await press(key);
        await shot('12-refused-marker');
        await selected(2);
        assert.equal(await page.evaluate(()=>window.refusals),1);
        await title();
        for (const key of ['l','3','Enter']) await press(key);
        await selected(3);
        assert.equal(await get(bank(3)),third);
        console.log('PASS failed marker write preserved slot 2 and a later retry switched to slot 3');

        // If a switch succeeded but the following write failed, restore the
        // old preference. The previous checkpoint must still be resumable.
        await title();
        await page.evaluate(([bank,marker])=>{
            window.changes=[];
            const set=Storage.prototype.setItem;
            Storage.prototype.setItem=function(name,value){
                if(name===bank) throw new DOMException('Full','QuotaExceededError');
                if(name===marker) window.changes.push(value);
                return set.call(this,name,value);
            };
        },[baseKey+bank(2),baseKey+marker]);
        await press('j');
        await press('Enter');
        await shot('13-rollback');
        await phase('menu');
        assert.deepEqual(await page.evaluate(()=>window.changes),['SLOT1 2\n','SLOT1 3\n']);
        await selected(3);
        assert.equal(await get(bank(2)),null);
        assert.equal(await get(bank(3)),third);
        await title();
        await press('c');
        await phase('flight');
        console.log('PASS failed write rolled the preference back and the old campaign resumed');

        // Re-open with localStorage banned, as in some embedded frames.
        const saved=await records();
        await page.addInitScript(()=>{
            window.denials=0;
            const old=window.localStorage;
            window.restoreStorage=()=>Object.defineProperty(window,'localStorage',{configurable:true,value:old});
            Object.defineProperty(window,'localStorage',{configurable:true,get(){
                window.denials++;
                throw new DOMException('Storage blocked','SecurityError');
            }});
        });
        await title();
        await tap(85,665);
        await shot('14-denied');
        await phase('menu');
        assert.ok(await page.evaluate(()=>window.denials)>0);
        await tap(289,607);
        await phase('opening');
        await press('Enter');
        await phase('flight');
        await shot('15-guest');
        await page.evaluate(()=>window.restoreStorage());
        assert.deepEqual(await records(),saved);
        console.log('PASS blocked localStorage allowed guest play and left the three slots intact');
        assert.deepEqual(errors,[]);
    } finally {
        if (browser) await browser.close();
        server.close();
    }
}
run().catch(e=>{console.error(e);process.exitCode=1;});
