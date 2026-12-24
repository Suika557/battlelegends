// Optional visual smoke test. It seeds an isolated temporary profile, starts
// the player workbench on an ephemeral port, drives an installed Chrome/Edge
// through the DevTools protocol, and saves screenshots. It never reads or writes
// the real Saved/Player directory and leaves no background process behind.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawn, spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {createService} from '../server.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const repo = path.resolve(here, '..', '..');
const browsers = [
    process.env.CHROME_PATH,
    'C:/Program Files/Google/Chrome/Application/chrome.exe',
    'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
    'C:/Program Files/Microsoft/Edge/Application/msedge.exe'
].filter(Boolean);
const browser = browsers.find(file => fs.existsSync(file));
if (!browser) {
    console.error('没有找到 Chrome 或 Edge，跳过界面冒烟。');
    process.exit(2);
}
const sleep = milliseconds => new Promise(resolve => setTimeout(resolve, milliseconds));

const root = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-player-ui-root-'));
fs.mkdirSync(path.join(root, 'Studio'), {recursive: true});
fs.copyFileSync(path.join(repo, 'Studio', 'default.json'), path.join(root, 'Studio', 'default.json'));
const shots = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-player-ui-shots-'));
const browserProfile = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-player-ui-chrome-'));
const server = createService(root);
let chrome;
let socket;

function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

async function main() {
    await new Promise((resolve, reject) => {
        server.once('error', reject);
        server.listen(0, '127.0.0.1', resolve);
    });
    const origin = 'http://127.0.0.1:' + server.address().port;
    const post = async (route, body) => {
        const response = await fetch(origin + '/api/' + route, {
            method: 'POST',
            headers: {origin, 'Content-Type': 'application/json'},
            body: JSON.stringify(body ?? {})
        });
        const payload = await response.json();
        if (!response.ok || !payload.ok) {
            throw new Error(`${route}: ${payload.error ?? response.status}`);
        }
        return payload;
    };
    let state = await fetch(origin + '/api/state').then(response => response.json());
    check(state.ok, '初始状态读取失败');

    // Seed a readable profile so all tabs have meaningful content.
    const firstGun = (await post('buy', {defId: 'gun:standard'})).result.itemId;
    await post('equip', {gunId: firstGun, slot: 0});
    for (const defId of ['part:mag-ext', 'part:optic-37', 'part:grip-vertical']) {
        await post('buy-install', {gunId: firstGun, defId});
    }
    await post('buy', {defId: 'gun:sks'});
    await post('buy', {defId: 'gun:heavy'});
    const secondGun = (await post('buy', {defId: 'gun:standard'})).result.itemId;
    await post('buy-install', {gunId: secondGun, defId: 'part:stock-light'});
    for (const defId of ['part:stock-tactical', 'part:body-advanced-sks', 'part:barrel-long-sks', 'part:mag-ext']) {
        await post('buy', {defId});
    }
    await post('favorite', {defId: 'part:optic-37'});
    await post('plan/save', {gunBaseId: 'standard', index: 0, parts: {
        body: null, muzzle: 'part:muzzle-comp', barrel: null, grip: null, rearGrip: null,
        stock: null, mag: 'part:mag-ext', optic: 'part:optic-37'
    }});

    chrome = spawn(browser, [
        '--headless=new', '--disable-gpu', '--no-sandbox', '--disable-extensions',
        '--disable-background-networking', '--no-first-run', '--no-default-browser-check',
        '--window-size=1440,1100', '--remote-debugging-port=0',
        '--user-data-dir=' + browserProfile, 'about:blank'
    ], {stdio: ['ignore', 'ignore', 'pipe'], windowsHide: true});
    let browserSocket;
    let chromeError = '';
    chrome.stderr.on('data', chunk => {
        const text = chunk.toString();
        const match = text.match(/DevTools listening on (ws:\/\/\S+)/);
        if (match && !browserSocket) {
            browserSocket = match[1];
        }
        if (/error/i.test(text) && !match) {
            chromeError += text;
        }
    });
    for (let attempt = 0; attempt < 100 && !browserSocket; attempt++) {
        await sleep(100);
    }
    check(browserSocket, 'Chrome DevTools 未就绪：' + chromeError);
    const port = new URL(browserSocket).port;
    let target;
    for (let attempt = 0; attempt < 50 && !target; attempt++) {
        const targets = await fetch('http://127.0.0.1:' + port + '/json/list').then(response => response.json());
        target = targets.find(entry => entry.type === 'page');
        if (!target) {
            await sleep(100);
        }
    }
    check(target, '没有找到 Chrome 页面目标');
    socket = new WebSocket(target.webSocketDebuggerUrl);
    await new Promise((resolve, reject) => {
        socket.addEventListener('open', resolve, {once: true});
        socket.addEventListener('error', reject, {once: true});
    });
    let sequence = 0;
    const pending = new Map();
    const errors = [];
    socket.addEventListener('message', event => {
        const message = JSON.parse(event.data);
        if (message.id) {
            const waiter = pending.get(message.id);
            pending.delete(message.id);
            if (message.error) {
                waiter.reject(new Error(message.error.message));
            } else {
                waiter.resolve(message.result);
            }
            return;
        }
        if (message.method === 'Runtime.exceptionThrown') {
            errors.push('exception: ' + (message.params.exceptionDetails.exception?.description ??
                message.params.exceptionDetails.text));
        }
        if (message.method === 'Runtime.consoleAPICalled' && message.params.type === 'error') {
            errors.push('console: ' + message.params.args.map(arg => arg.value ?? arg.description ?? '').join(' '));
        }
        if (message.method === 'Log.entryAdded' && message.params.entry.level === 'error') {
            errors.push('log: ' + message.params.entry.text);
        }
    });
    const send = (method, params = {}) => new Promise((resolve, reject) => {
        const id = ++sequence;
        pending.set(id, {resolve, reject});
        socket.send(JSON.stringify({id, method, params}));
    });
    const evaluate = async expression => {
        const result = await send('Runtime.evaluate', {expression, awaitPromise: true, returnByValue: true});
        if (result.exceptionDetails) {
            throw new Error(result.exceptionDetails.text + ' ' +
                (result.exceptionDetails.exception?.description ?? ''));
        }
        return result.result.value;
    };
    const waitFor = async (expression, timeout = 6000) => {
        const start = Date.now();
        while (Date.now() - start < timeout) {
            try {
                if (await evaluate(`!!(${expression})`)) {
                    return true;
                }
            } catch {}
            await sleep(100);
        }
        return false;
    };
    const click = async selector => {
        const clicked = await evaluate(`(() => { const element = document.querySelector(${JSON.stringify(selector)}); if (!element) return false; element.click(); return true; })()`);
        check(clicked, '找不到可点击元素：' + selector);
        await sleep(180);
    };
    const shot = async name => {
        const result = await send('Page.captureScreenshot', {format: 'png'});
        const file = path.join(shots, name);
        fs.writeFileSync(file, Buffer.from(result.data, 'base64'));
        return file;
    };

    await send('Page.enable');
    await send('Runtime.enable');
    await send('Log.enable');
    await send('Emulation.setDeviceMetricsOverride', {width: 1440, height: 1100, deviceScaleFactor: 1, mobile: false});
    await send('Page.navigate', {url: origin + '/'});
    check(await waitFor(`document.querySelectorAll('#tabs button').length >= 3`), '页面未完成启动');
    await sleep(400);
    check((await evaluate(`document.querySelector('.brand')?.textContent`)).includes('玩家工作台'), '品牌标题缺失');
    check(await evaluate(`document.querySelectorAll('.warehouse .cells i').length === 50`), '仓库背景格不是 50 格');
    check(await evaluate(`document.querySelectorAll('.wh-item').length > 0`), '仓库中没有入库物品');
    check(await evaluate(`document.querySelectorAll('.primary-slot').length === 2`), '主武器槽应为两个');
    await shot('01-warehouse.png');

    await click('[data-action="tab"][data-tab="market"]');
    check(await waitFor(`document.querySelectorAll('.product-card').length >= 5`), '购买页商品卡未渲染');
    check(await evaluate(`document.querySelectorAll('.product-grid').length === 1`), '购买页商品网格缺失');
    await evaluate(`(() => { const input = document.querySelector('#market-search'); input.value = '瞄具'; input.dispatchEvent(new Event('input', {bubbles: true})); return true; })()`);
    await sleep(180);
    check(await evaluate(`(() => { const names = [...document.querySelectorAll('.product-name')]; return names.length === 2 && names.every(el => el.textContent.includes('瞄具')); })()`), '名称搜索过滤异常');
    await evaluate(`(() => { const input = document.querySelector('#market-search'); input.value = ''; input.dispatchEvent(new Event('input', {bubbles: true})); return true; })()`);
    await sleep(180);
    check(await evaluate(`document.querySelectorAll('.product-card').length >= 5`), '清空名称搜索后商品未恢复');
    await shot('02-market-buy.png');
    await click('.product-card');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelector('#modal [data-action="buy-def"]')`), '商品详情弹窗未打开');
    check(await evaluate(`document.querySelector('#modal .meta-line')?.textContent.includes('仓库闲置')`), '详情弹窗缺少仓库闲置数量');
    check(await evaluate(`!!document.querySelector('#modal [data-action="favorite"]')`), '详情弹窗缺少收藏按钮');
    const beforeBuy = await evaluate(`document.querySelector('#balance').textContent`);
    await shot('03-market-detail.png');
    await click('#modal [data-action="buy-def"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelector('#modal [data-action="buy-def"]')`), '购买后弹窗应保持打开');
    const afterBuy = await evaluate(`document.querySelector('#balance').textContent`);
    check(beforeBuy !== afterBuy, '购买后余额未刷新');
    await shot('04-market-after-buy.png');
    await click('#modal [data-action="modal-close"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '关闭商品弹窗失败');

    await click('[data-action="tab"][data-tab="inventory"]');
    check(await waitFor(`!!document.querySelector('[data-action="sell-entry"]')`), '仓库缺少出售入口');
    await click('[data-action="sell-entry"]');
    check(await waitFor(`!!document.querySelector('#sell-grid')`), '仓库出售入口未进入出售页');

    await click('[data-action="market-mode"][data-mode="sell"]');
    check(await waitFor(`document.querySelectorAll('#sell-grid .wh-item').length > 0`), '出售页未复用仓库网格');
    check(await evaluate(`!document.querySelector('#sell-grid [data-draggable="true"]')`), '出售页不应支持拖拽');
    await click(`#sell-grid .wh-item[data-item-id="${secondGun}"] [data-action="sell-expand"]`);
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelector('#modal [data-action="sell-gun-confirm"]')`), '单枪展开弹窗未打开');
    check(await evaluate(`document.querySelectorAll('#modal input[data-sell-part]').length >= 2`), '单枪展开应列出枪和额外配件');
    check(await evaluate(`document.querySelectorAll('#modal input[data-sell-part]:checked').length === document.querySelectorAll('#modal input[data-sell-part]').length`), '单枪展开默认应全选');
    await shot('05-sell-gun.png');
    await click('#modal [data-action="sell-gun-all"][data-mode="none"]');
    check(await evaluate(`document.querySelectorAll('#modal input[data-sell-part]:checked').length === 0`), '取消全选失败');
    check(await evaluate(`document.querySelector('#modal [data-action="sell-gun-confirm"]').disabled`), '未选任何物品时应禁用出售');
    await click('#modal [data-action="modal-close"]');
    await click('[data-action="sell-toggle"]');
    check(await evaluate(`[...document.querySelectorAll('.sell-summary b')].map(el => Number(el.textContent))[2] >= 1`), '批量勾选后汇总未更新');
    const balanceBeforeSellCancel = await evaluate(`document.querySelector('#balance').textContent`);
    const selectedBeforeCancel = await evaluate(`document.querySelectorAll('#sell-grid .wh-item.selected').length`);
    await click('[data-action="sell-batch"]');
    check(await waitFor(`document.querySelector('#modal [data-action="modal-confirm"]')`), '批量出售确认弹窗未打开');
    await shot('06-sell-batch-confirm.png');
    await click('#modal [data-action="modal-close"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '取消出售确认后弹窗未关闭');
    check(await evaluate(`document.querySelector('#balance').textContent`) === balanceBeforeSellCancel, '取消出售确认后余额被改动');
    check(await evaluate(`document.querySelectorAll('#sell-grid .wh-item.selected').length`) === selectedBeforeCancel, '取消出售确认后物品或勾选被改动');
    await click('[data-action="market-mode"][data-mode="history"]');
    check(await waitFor(`document.querySelectorAll('.tx-row:not(.tx-head)').length > 0`), '交易记录为空');
    await shot('07-history.png');

    await click('[data-action="tab"][data-tab="gunsmith"]');
    check(await waitFor(`document.querySelectorAll('.gslot').length === 8`), '改枪台应有八个槽位卡');
    check(await evaluate(`document.querySelectorAll('.score-card').length === 4`), '改枪台应有四维评分卡');
    check(await evaluate(`document.querySelectorAll('.plan-card').length === 5`), '改枪台应有五套方案');
    await sleep(350);
    check(await evaluate(`document.querySelectorAll('#slot-lines line').length === 8`), '八个槽位指向线未绘制');
    await shot('08-gunsmith.png');
    await click('[data-action="gunsmith-slot"][data-slot="muzzle"]');
    check(await waitFor(`document.querySelectorAll('.candidate-row').length >= 2`), '槽位候选列表未渲染');
    const candidate = await evaluate(`(() => { const element = document.querySelector('.candidate-row .candidate-main[data-action="gunsmith-candidate"]'); if (!element) return false; element.click(); return true; })()`);
    check(candidate, '找不到可比较的候选配件');
    check(await waitFor(`document.querySelector('.candidate-compare')`), '候选比较面板未出现');
    await shot('09-gunsmith-compare.png');
    await click('[data-action="gunsmith-preinstall"]');
    check(await waitFor(`document.querySelector('.gslot.pending') && document.querySelector('.pending-note')`), '预安装未显示或未参与面板');
    await click('[data-action="open-details"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('.detail-pages button').length === 5`), '详细属性五页弹窗未打开');
    await click('#modal [data-action="detail-page"][data-page="stability"]');
    check(await evaluate(`document.querySelector('#modal .detail-content')?.textContent.includes('屏息时长')`), '据枪稳定性页缺少屏息时长');
    check(await evaluate(`document.querySelector('#modal .detail-content')?.textContent.includes('基础 20 秒')`), '屏息基础 20 秒未显示');
    await shot('10-gunsmith-details.png');
    await click('#modal [data-action="modal-close"]');
    const balanceBeforePlanCancel = await evaluate(`document.querySelector('#balance').textContent`);
    await click('[data-action="plan-apply"][data-index="0"]');
    check(await waitFor(`document.querySelector('#modal [data-action="modal-confirm"]')`), '应用方案确认弹窗未打开');
    await shot('11-plan-apply-confirm.png');
    await click('#modal [data-action="modal-close"]');
    check(await evaluate(`document.querySelector('#balance').textContent`) === balanceBeforePlanCancel, '取消应用方案后余额被改动');

    await click('[data-action="tab"][data-tab="inventory"]');
    check(await waitFor(`document.querySelectorAll('#inventory-grid .wh-item').length > 0`), '返回仓库后未渲染');
    await shot('12-warehouse-again.png');

    // Real pointer-event drag using a free cell found from the rendered layout.
    const dragStart = await evaluate(`(() => {
        const grid = document.querySelector('#inventory-grid');
        if (!grid) return {error: 'no grid'};
        const gr = grid.getBoundingClientRect();
        const cw = gr.width / 10, ch = gr.height / 5;
        const items = [...grid.querySelectorAll('.wh-item[data-draggable="true"]')];
        const occupied = new Set();
        for (const el of items) {
            const r = el.getBoundingClientRect();
            const x0 = Math.max(0, Math.floor((r.left - gr.left) / cw));
            const y0 = Math.max(0, Math.floor((r.top - gr.top) / ch));
            const x1 = Math.min(10, Math.ceil((r.right - gr.left) / cw));
            const y1 = Math.min(5, Math.ceil((r.bottom - gr.top) / ch));
            for (let x = x0; x < x1; x++) for (let y = y0; y < y1; y++) occupied.add(x + ',' + y);
        }
        const free = [];
        for (let y = 0; y < 5; y++) for (let x = 0; x < 10; x++) if (!occupied.has(x + ',' + y)) free.push([x, y]);
        const item = items.find(el => {
            const r = el.getBoundingClientRect();
            return el.classList.contains('part') && r.width <= cw * 1.1 && r.height <= ch * 1.1;
        });
        if (!item) return {error: 'no 1x1 part'};
        if (!free.length) return {error: 'no free cell'};
        const target = free[0];
        const r = item.getBoundingClientRect();
        const start = {x: r.left + cw * 0.5, y: r.top + ch * 0.5};
        const end = {x: gr.left + (target[0] + 0.5) * cw, y: gr.top + (target[1] + 0.5) * ch};
        const init = (x, y, buttons) => ({bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, buttons,
            pointerId: 7, pointerType: 'mouse', isPrimary: true});
        item.dispatchEvent(new PointerEvent('pointerdown', init(start.x, start.y, 1)));
        window.dispatchEvent(new PointerEvent('pointermove', init(start.x + 12, start.y + 12, 1)));
        window.dispatchEvent(new PointerEvent('pointermove', init(end.x, end.y, 1)));
        window.dispatchEvent(new PointerEvent('pointerup', init(end.x, end.y, 0)));
        return {itemId: item.dataset.itemId, target};
    })()`);
    check(dragStart && !dragStart.error, '无法发起拖拽：' + JSON.stringify(dragStart));
    await sleep(700);
    const dragEnd = await evaluate(`(() => {
        const grid = document.querySelector('#inventory-grid');
        const el = document.querySelector('#inventory-grid .wh-item[data-item-id="${dragStart.itemId}"]');
        if (!grid || !el) return null;
        const gr = grid.getBoundingClientRect(), r = el.getBoundingClientRect();
        return [Math.floor((r.left - gr.left) / (gr.width / 10)), Math.floor((r.top - gr.top) / (gr.height / 5))];
    })()`);
    check(dragEnd && dragEnd[0] === dragStart.target[0] && dragEnd[1] === dragStart.target[1],
        `拖拽后位置不正确：${JSON.stringify(dragStart.target)} -> ${JSON.stringify(dragEnd)}`);

    // Click (pointer down/up without movement) a warehouse gun and equip it to slot 2.
    const gunId = await evaluate(`(() => {
        const el = document.querySelector('#inventory-grid .wh-item.gun[data-draggable="true"]');
        if (!el) return null;
        const r = el.getBoundingClientRect();
        const init = {bubbles: true, cancelable: true, clientX: r.left + 15, clientY: r.top + 15, button: 0, buttons: 1,
            pointerId: 8, pointerType: 'mouse', isPrimary: true};
        el.dispatchEvent(new PointerEvent('pointerdown', init));
        window.dispatchEvent(new PointerEvent('pointerup', {...init, buttons: 0}));
        return el.dataset.itemId;
    })()`);
    check(gunId, '找不到可点击的仓库枪械');
    check(await waitFor(`document.querySelector('#modal [data-action="equip-gun"][data-slot="1"]')`), '点击枪械未打开装备弹窗');
    await click('#modal [data-action="equip-gun"][data-slot="1"]');
    check(await waitFor(`!document.querySelector('#modal')?.open && !document.querySelector('.primary-slot:nth-child(2)').textContent.includes('空')`), '装备到主武器 2 失败');
    await shot('13-inventory-after-drag-and-equip.png');

    // Hold a drag at the screen edge for 500 ms and confirm the page turns.
    const canTurnPage = await evaluate(`document.querySelector('.warehouse-panel .pager b')?.textContent.includes('/ 2')`);
    if (canTurnPage) {
        const started = await evaluate(`(() => {
            const grid = document.querySelector('#inventory-grid');
            const el = grid?.querySelector('.wh-item[data-draggable="true"]');
            if (!grid || !el) return false;
            const r = el.getBoundingClientRect();
            const init = (x, y, buttons) => ({bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, buttons,
                pointerId: 9, pointerType: 'mouse', isPrimary: true});
            el.dispatchEvent(new PointerEvent('pointerdown', init(r.left + 15, r.top + 15, 1)));
            window.dispatchEvent(new PointerEvent('pointermove', init(r.left + 40, r.top + 40, 1)));
            window.dispatchEvent(new PointerEvent('pointermove', init(window.innerWidth - 4, r.top + 30, 1)));
            return true;
        })()`);
        check(started, '无法开始边缘翻页拖拽');
        await sleep(850);
        check(await evaluate(`document.querySelector('.warehouse-panel .pager b')?.textContent.includes('2 / 2')`), '屏幕右边缘停留 500ms 未翻页');
        check(await evaluate(`!!document.querySelector('.drag-ghost')`), '翻页过程中拖拽残影丢失');
        await evaluate(`window.dispatchEvent(new PointerEvent('pointerup', {bubbles: true, clientX: window.innerWidth - 4, clientY: 300, button: 0, buttons: 0, pointerId: 9, pointerType: 'mouse', isPrimary: true}))`);
        await sleep(220);
        check(await evaluate(`!document.querySelector('.drag-ghost')`), '拖拽结束后残影未清理');
        await shot('14-edge-page-turn.png');
    } else {
        console.log('当前只有一页，跳过跨页边缘翻页检查。');
    }

    console.log('界面冒烟通过。截图目录：' + shots);
    console.log('控制台错误：' + (errors.length ? JSON.stringify(errors, null, 2) : '无'));
    if (errors.length) {
        process.exitCode = 1;
    }
}

try {
    await main();
} catch (error) {
    console.error('界面冒烟失败：' + error.message);
    console.error('截图目录：' + shots);
    process.exitCode = 1;
} finally {
    try {
        if (socket) {
            socket.close();
        }
    } catch {}
    try {
        if (chrome) {
            spawnSync('taskkill', ['/pid', String(chrome.pid), '/T', '/F'], {stdio: 'ignore'});
        }
    } catch {}
    await new Promise(resolve => server.close(resolve));
    try {
        fs.rmSync(root, {recursive: true, force: true});
        fs.rmSync(browserProfile, {recursive: true, force: true});
    } catch {}
}
