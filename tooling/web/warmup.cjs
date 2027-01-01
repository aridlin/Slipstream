// Exercise a real campaign offer with mouse, keyboard or touch. The stable
// choice is also where an already-pending title update must leave us alone.
const assert = require('node:assert/strict');

async function offer(page, {touch = false, accept = false, onChoice} = {}) {
    const {width, height} = page.viewportSize();
    const tall = height > width;
    const tap = (x,y) => page.touchscreen.tap(Math.round(x*width), Math.round(y*height));
    const skip = () => touch ? (tall ? tap(.875,.04) : tap(.93,.062)) : page.keyboard.press('Escape');
    const expect = value => page.waitForFunction(p => document.querySelector('#canvas')?.dataset.phase === p,
        value, {timeout:30000});
    const shot = name => page.screenshot({path:'warmup-'+name+'.png'});

    await expect('briefing');
    if (accept) {
        await shot('briefing');
        if (touch) await tap(.5,.5);
        else await page.keyboard.press('Space');
        await expect('briefing');
    }
    await skip();
    await expect('choice');
    if (accept) {
        await shot('choice');
        assert.equal(await page.evaluate(() => document.pointerLockElement === null), true);
    }
    if (onChoice) await onChoice();
    if (touch) await tap(tall ? (accept ? .26 : .74) : (accept ? .36 : .64), tall ? .92 : .89);
    else await page.keyboard.press(accept ? 'y' : 'n');
    await expect('briefing');
    if (accept) await shot('accepted');
    // Keep the guided walk and voice prompts in the portrait run. The
    // desktop run checks that a skip still leaves the real countdown.
    if (!accept || !touch) await skip();
    if (!accept) return;
    await expect('simulation');
    const start = Date.now();
    await shot('room');
    if (touch) {
        await page.waitForTimeout(4400);
        await expect('simulation');
        await shot('guide');
    }
    await expect('drill');
    assert.ok(Date.now() - start >= (touch ? 10200 : 2550), 'Training started before the countdown');
    await shot('training');
}

module.exports = offer;
