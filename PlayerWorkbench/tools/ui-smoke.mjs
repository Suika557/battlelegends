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
    const blankPlanParts = {body: null, muzzle: null, barrel: null, grip: null, rearGrip: null, stock: null, mag: null, optic: null};
    // Legacy data: an empty plan with an old custom name. The UI must still
    // identify it as empty and display it as 空方案.
    await post('plan/save', {gunBaseId: 'standard', index: 1, parts: blankPlanParts, name: '旧名字'});
    // A non-empty plan for a gun with no installed extras (used to test that
    // 当前改装 remains a real gun/attribute preview and save-empty fallback).
    await post('plan/save', {gunBaseId: 'heavy', index: 0, parts: {...blankPlanParts, muzzle: 'part:muzzle-comp'}});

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
    const stateNow = async () => {
        const payload = await fetch(origin + '/api/state').then(response => response.json());
        check(payload.ok, '读取状态失败');
        return payload.state;
    };
    const ensureWarehouseItem = async itemId => {
        const state = await stateNow();
        const item = state.profile.items.find(entry => entry.id === itemId);
        check(item && item.location?.type === 'warehouse', '目标不在仓库：' + itemId);
        const page = item.location.page;
        for (let attempt = 0; attempt < 12; attempt++) {
            const current = await evaluate(`Number(document.querySelector('#inventory-grid')?.dataset.page ?? -1)`);
            if (current === page) {
                break;
            }
            await click(`[data-action="${current < page ? 'inv-next' : 'inv-prev'}"]`);
        }
        check(await waitFor(`Number(document.querySelector('#inventory-grid')?.dataset.page) === ${page}`), '无法翻到目标仓库页');
        check(await waitFor(`!!document.querySelector('#inventory-grid .wh-item[data-item-id="${itemId}"]')`, 5000), '目标物品未出现在当前仓库页');
    };
    const openWarehouseGunMenu = async gunId => {
        const opened = await evaluate(`(() => {
            const el = document.querySelector('#inventory-grid .wh-item.gun[data-item-id="${gunId}"]');
            if (!el) return false;
            const r = el.getBoundingClientRect();
            const init = {bubbles: true, cancelable: true, clientX: r.left + Math.min(18, r.width / 2), clientY: r.top + Math.min(18, r.height / 2), button: 0, buttons: 1, pointerId: 21, pointerType: 'mouse', isPrimary: true};
            el.dispatchEvent(new PointerEvent('pointerdown', init));
            window.dispatchEvent(new PointerEvent('pointerup', {...init, buttons: 0}));
            return true;
        })()`);
        check(opened, '找不到仓库枪械');
        check(await waitFor(`!!document.querySelector('#gun-menu') && !document.querySelector('#gun-menu').hidden`), '枪械菜单未打开');
    };
    const closeWarehouseGunMenu = async () => {
        await evaluate(`document.dispatchEvent(new KeyboardEvent('keydown', {key: 'Escape', bubbles: true}))`);
        await waitFor(`document.querySelector('#gun-menu')?.hidden`);
    };
    const dragWarehouseItemTo = async (itemId, targetExpression) => {
        const result = await evaluate(`(() => {
            const source = document.querySelector('#inventory-grid .wh-item[data-item-id="${itemId}"]');
            const target = ${targetExpression};
            if (!source || !target) return {ok: false};
            const sr = source.getBoundingClientRect();
            const tr = target.getBoundingClientRect();
            const sx = sr.left + Math.min(18, sr.width / 2);
            const sy = sr.top + Math.min(18, sr.height / 2);
            const tx = tr.left + tr.width / 2;
            const ty = tr.top + tr.height / 2;
            const init = (x, y, buttons) => ({bubbles: true, cancelable: true, clientX: x, clientY: y, button: 0, buttons, pointerId: 22, pointerType: 'mouse', isPrimary: true});
            source.dispatchEvent(new PointerEvent('pointerdown', init(sx, sy, 1)));
            window.dispatchEvent(new PointerEvent('pointermove', init(sx + 14, sy + 14, 1)));
            window.dispatchEvent(new PointerEvent('pointermove', init(tx, ty, 1)));
            window.dispatchEvent(new PointerEvent('pointerup', init(tx, ty, 0)));
            return {ok: true};
        })()`);
        check(result.ok, '拖拽目标不可用：' + targetExpression);
        await sleep(800);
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
    check(await evaluate(`document.querySelectorAll('.gunsmith-sections button').length === 2 && [...document.querySelectorAll('.gunsmith-sections button')].map(el => el.textContent.trim()).join('|') === '枪械改装|方案'`), '改枪台应只有枪械改装与方案两个小界面');
    check(await evaluate(`!document.querySelector('.plan-panel') && document.querySelectorAll('.plan-card').length === 0`), '改装页不应再有方案区');
    check(await evaluate(`document.querySelectorAll('.score-card .score-num').length === 4 && [...document.querySelectorAll('.score-card .score-num')].every(el => /^\\d+$/.test(el.textContent.trim()))`), '四维卡应保留数值');
    check(await evaluate(`!!document.querySelector('.gun-stage .gun-save-button')`), '枪械图左下角缺少保存方案入口');
    await sleep(350);
    check(await evaluate(`document.querySelectorAll('#slot-lines line').length === 8`), '八个槽位指向线未绘制');
    await shot('08-gunsmith.png');
    await click('[data-action="open-details"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('.detail-pages button').length === 5`), '详细属性五页弹窗未打开');
    await click('#modal [data-action="detail-page"][data-page="stability"]');
    check(await evaluate(`document.querySelector('#modal .detail-content')?.textContent.includes('屏息时长')`), '据枪稳定性页缺少屏息时长');
    check(await evaluate(`document.querySelector('#modal .detail-content')?.textContent.includes('基础 20 秒')`), '屏息基础 20 秒未显示');
    await click('#modal [data-action="detail-page"][data-page="control"]');
    const currentControlDetail = await evaluate(`document.querySelector('#modal .detail-content')?.textContent`);
    await shot('10-gunsmith-details.png');
    await click('#modal [data-action="modal-close"]');

    await click('[data-action="gunsmith-slot"][data-slot="muzzle"]');
    check(await waitFor(`document.querySelectorAll('.candidate-row').length >= 2`), '槽位候选列表未渲染');
    check(await waitFor(`document.querySelectorAll('#view .effect').length > 0`), '配件效果标签未渲染');
    check(await evaluate(`[...document.querySelectorAll('#view .effect')].every(el => !/\\d/.test(el.textContent))`), '配件效果标签不应再显示数字');
    const candidate = await evaluate(`(() => { const element = document.querySelector('.candidate-row .candidate-main[data-action="gunsmith-candidate"]'); if (!element) return false; element.click(); return true; })()`);
    check(candidate, '找不到可比较的候选配件');
    check(await waitFor(`document.querySelector('.candidate-compare')`), '候选比较面板未出现');
    await shot('09-gunsmith-compare.png');
    await click('[data-action="gunsmith-preinstall"]');
    check(await waitFor(`document.querySelector('.gslot.pending') && document.querySelector('.pending-note')`), '预安装未显示或未参与面板');
    await click('[data-action="clear-pending"]');
    check(await waitFor(`!document.querySelector('.gslot.pending') && !document.querySelector('.pending-note')`), '清空预安装失败');

    await click('.gun-save-button');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('#modal .save-plan-slot').length === 5`), '保存方案弹窗应只有五个方案位');
    check(await evaluate(`!document.querySelector('#modal .save-plan-slot[data-index="-1"]') && !document.querySelector('#modal').textContent.includes('当前改装')`), '保存弹窗不应出现当前改装位');
    check(await evaluate(`!!document.querySelector('#save-plan-name') && !!document.querySelector('#modal [data-action="save-plan-clear-name"]')`), '保存弹窗缺少方案命名输入或清除按钮');
    check(await evaluate(`document.querySelectorAll('#modal .save-plan-slot.empty').length === 4`), '保存弹窗应识别出四个空方案位');
    check(await evaluate(`[...document.querySelectorAll('#modal .save-plan-slot.empty')].every(el => !el.querySelector('img,svg') && el.querySelector('.save-plan-slot-name')?.textContent.trim() === '空方案')`), '保存弹窗空方案应显示空方案且不显示枪图');
    check(await evaluate(`document.querySelectorAll('#modal .save-plan-slot[disabled]').length === 0`), '保存弹窗空方案仍应可选作保存位置');
    check(await evaluate(`document.querySelector('#modal .save-plan-slot[data-index="1"] .save-plan-slot-name')?.textContent.trim() === '空方案'`), '保存弹窗应忽略空方案的旧名称');
    check(await evaluate(`document.querySelectorAll('#modal .save-plan-slot.selected').length === 1`), '保存弹窗应选中一个方案位');
    await shot('15-save-plan.png');
    await click('#modal [data-action="save-plan-clear-name"]');
    check(await evaluate(`document.querySelector('#save-plan-name')?.value === ''`), '清除方案名按钮未清空输入');
    await click('#modal [data-action="save-plan-select"][data-index="0"]');
    check(await evaluate(`(document.querySelector('#save-plan-name')?.value ?? '').length > 0`), '选择方案位后方案名未回填');
    await click('#modal [data-action="save-plan-submit"]');
    check(await waitFor(`document.querySelector('#modal [data-action="modal-confirm"]') && document.querySelector('#modal .modal-head h2')?.textContent.includes('覆盖已保存方案')`), '覆盖已保存方案应二次确认');
    await click('#modal [data-action="modal-close"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '取消覆盖保存后弹窗未关闭');
    await click('.gun-save-button');
    await click('#modal [data-action="save-plan-select"][data-index="2"]');
    check(await evaluate(`document.querySelector('#save-plan-name')?.value === ''`), '选择空方案位时不应回填存储名称');
    await evaluate(`(() => { const input = document.querySelector('#save-plan-name'); input.value = '远射方案'; input.dispatchEvent(new Event('input', {bubbles: true})); return true; })()`);
    await click('#modal [data-action="save-plan-submit"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '保存方案弹窗未关闭');
    check(await waitFor(`document.querySelector('#toast')?.textContent.includes('方案已保存')`), '保存方案成功提示未出现');
    const modSaved = await fetch(origin + '/api/state').then(response => response.json());
    const modSavedPlan = modSaved.state.profile.plans.standard[2];
    check(modSavedPlan.name === '远射方案', '保存弹窗中的方案名未写入');
    check(modSavedPlan.parts.mag === 'part:mag-ext' && modSavedPlan.parts.optic === 'part:optic-37' && modSavedPlan.parts.grip === 'part:grip-vertical', '改装页保存源不是当前编辑配装');
    await shot('16-gunsmith-after-save.png');

    await click('.gunsmith-sections [data-action="gunsmith-section"][data-section="plans"]');
    check(await waitFor(`document.querySelector('.plan-page') && document.querySelectorAll('.plan-list-item').length === 6`), '方案页应列出当前改装加五个方案');
    check(await evaluate(`document.querySelector('.plan-list-item')?.classList.contains('active') && document.querySelector('.plan-list-item')?.textContent.includes('当前改装')`), '方案页默认应选中当前改装');
    check(await evaluate(`!document.querySelector('.plan-page').textContent.includes('推荐方案') && !document.querySelector('.plan-page').textContent.includes('装弹方案') && !document.querySelector('.plan-page').textContent.includes('导入')`), '方案页不应包含推荐/装弹/导入');
    check(await evaluate(`document.querySelectorAll('.plan-list-item:disabled').length === 3`), '方案页应禁用三个空方案行');
    check(await evaluate(`[...document.querySelectorAll('.plan-list-item:disabled')].every(el => el.querySelector('.plan-list-name')?.textContent.trim() === '空方案')`), '方案页空方案行应统一显示空方案');
    check(await evaluate(`!document.querySelector('.plan-list-item[data-index="1"]')?.textContent.includes('旧名字')`), '方案页不应显示空方案的旧名称');
    await evaluate(`document.querySelector('.plan-list-item[data-index="1"]')?.click()`);
    check(await evaluate(`document.querySelector('.plan-list-item.active')?.dataset.index === '-1'`), '空方案行不应可点击预览');
    const currentPlanImage = await evaluate(`document.querySelector('.plan-gun')?.innerHTML`);
    const currentPlanScores = await evaluate(`[...document.querySelectorAll('.plan-attributes .score-num')].map(el => el.textContent.trim()).join(',')`);
    await shot('17-plan-current.png');
    await click('.plan-list-item[data-index="0"]');
    check(await waitFor(`document.querySelector('.plan-list-item.active')?.dataset.index === '0'`), '点击自定义方案后未切换选中态');
    const previewPlanImage = await evaluate(`document.querySelector('.plan-gun')?.innerHTML`);
    const previewPlanScores = await evaluate(`[...document.querySelectorAll('.plan-attributes .score-num')].map(el => el.textContent.trim()).join(',')`);
    check(previewPlanImage && previewPlanImage !== currentPlanImage, '方案预览未切换枪械大图');
    check(previewPlanScores && previewPlanScores !== currentPlanScores, '方案预览未切换四维属性');
    const previewState = await fetch(origin + '/api/state').then(response => response.json());
    const previewGun = previewState.state.profile.items.find(item => item.id === firstGun);
    check(previewGun.equipped.length === 3, '方案预览不应改变实际安装');
    await shot('18-plan-preview.png');
    await click('[data-action="open-details"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('.detail-pages button').length === 5`), '方案预览详细属性五页弹窗未打开');
    check(await evaluate(`document.querySelector('#modal .modal-head p')?.textContent.includes('方案「方案1」预览')`), '方案预览详细属性未显示方案来源');
    await click('#modal [data-action="detail-page"][data-page="control"]');
    const previewControlDetail = await evaluate(`document.querySelector('#modal .detail-content')?.textContent`);
    check(previewControlDetail !== currentControlDetail, '方案预览详细属性误用了当前改装数据');
    await click('#modal [data-action="modal-close"]');

    const planStateBeforeCopy = await fetch(origin + '/api/state').then(response => response.json());
    const planZeroParts = JSON.stringify(planStateBeforeCopy.state.profile.plans.standard[0].parts);
    await click('.plan-save-button');
    check(await waitFor(`document.querySelector('#modal .save-plan-source')?.textContent.includes('方案「方案1」预览')`), '方案页保存源未显示当前预览方案');
    await click('#modal [data-action="save-plan-select"][data-index="4"]');
    await evaluate(`(() => { const input = document.querySelector('#save-plan-name'); input.value = '复制方案'; input.dispatchEvent(new Event('input', {bubbles: true})); return true; })()`);
    await click('#modal [data-action="save-plan-submit"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '方案页保存弹窗未关闭');
    const copiedState = await fetch(origin + '/api/state').then(response => response.json());
    check(copiedState.state.profile.plans.standard[4].name === '复制方案' && JSON.stringify(copiedState.state.profile.plans.standard[4].parts) === planZeroParts, '方案页保存源不是当前预览方案');
    await click('.plan-list-item[data-index="-1"]');
    await click('.plan-save-button');
    check(await waitFor(`document.querySelector('#modal .save-plan-source')?.textContent.includes('当前编辑配装')`), '方案页选中当前改装时保存源不正确');
    await click('#modal [data-action="modal-close"]');

    await click('.plan-list-item[data-index="2"]');
    check(await waitFor(`document.querySelector('.plan-list-item.active')?.dataset.index === '2'`), '无法预览待删除方案');
    check(await evaluate(`document.querySelector('.plan-stage-caption')?.textContent.includes('远射方案')`), '方案预览标题未显示当前预览方案');
    await click('[data-action="open-plan-manage"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('#modal .plan-manage-card').length === 6`), '方案管理应显示六张卡片');
    check(await evaluate(`getComputedStyle(document.querySelector('#modal .plan-manage-grid')).gridTemplateColumns.split(' ').length === 2`), '方案管理应为两列三行卡片');
    check(await evaluate(`!document.querySelector('#modal .plan-manage-card.current [data-action="plan-delete"]') && !document.querySelector('#modal .plan-manage-card.current [data-action="plan-rename"]')`), '当前改装不可删除或重命名');
    check(await evaluate(`document.querySelectorAll('#modal .plan-manage-card.empty').length === 2`), '方案管理应识别出两个空方案卡');
    check(await evaluate(`[...document.querySelectorAll('#modal .plan-manage-card.empty')].every(card => !card.querySelector('img,svg') && !card.querySelector('[data-action="plan-apply"], [data-action="plan-rename"], [data-action="plan-delete"]') && card.querySelector('.plan-manage-head b')?.textContent.trim() === '空方案')`), '空方案卡应显示空方案、无枪图且没有应用/重命名/删除按钮');
    check(await evaluate(`document.querySelector('#modal .plan-manage-card[data-index="1"] .plan-manage-head b')?.textContent.trim() === '空方案' && !document.querySelector('#modal').textContent.includes('旧名字')`), '方案管理应忽略空方案旧名称');
    check(await evaluate(`!document.querySelector('#modal').textContent.includes('导入') && !document.querySelector('#modal').textContent.includes('分享')`), '方案管理不应有导入/分享');
    await shot('19-plan-manage.png');
    const balanceBeforeManageCancel = await evaluate(`document.querySelector('#balance').textContent`);
    await click('#modal .plan-manage-card:not(.current) [data-action="plan-apply"][data-index="0"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelector('#modal .modal-head h2')?.textContent.includes('应用方案')`), '方案管理应用入口未打开确认');
    await shot('20-plan-apply-confirm.png');
    await click('#modal [data-action="modal-close"]');
    check(await evaluate(`document.querySelector('#balance').textContent`) === balanceBeforeManageCancel, '取消应用方案后余额被改动');
    await click('[data-action="open-plan-manage"]');
    await click('#modal .plan-manage-card:not(.current) [data-action="plan-rename"][data-index="2"]');
    check(await waitFor(`!!document.querySelector('#plan-name-input')`), '方案管理重命名弹窗未打开');
    await evaluate(`(() => { const input = document.querySelector('#plan-name-input'); input.value = '临时方案'; input.dispatchEvent(new Event('input', {bubbles: true})); return true; })()`);
    await click('#modal [data-action="plan-rename-confirm"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '方案管理重命名后弹窗未关闭');
    const renamedState = await fetch(origin + '/api/state').then(response => response.json());
    check(renamedState.state.profile.plans.standard[2].name === '临时方案', '方案管理重命名未写入');
    check(await evaluate(`document.querySelector('.plan-list-item.active')?.dataset.index === '2' && document.querySelector('.plan-stage-caption')?.textContent.includes('临时方案')`), '重命名后预览方案标题未更新');
    await click('[data-action="open-plan-manage"]');
    await click('#modal .plan-manage-card:not(.current) [data-action="plan-delete"][data-index="2"]');
    check(await waitFor(`document.querySelector('#modal [data-action="modal-confirm"]') && document.querySelector('#modal .modal-head h2')?.textContent.includes('删除方案')`), '方案管理删除未二次确认');
    await click('#modal [data-action="modal-confirm"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '方案管理删除后弹窗未关闭');
    const deletedState = await fetch(origin + '/api/state').then(response => response.json());
    check(Object.values(deletedState.state.profile.plans.standard[2].parts).every(value => value === null), '删除方案后未清空其配装');
    check(await evaluate(`document.querySelector('.plan-list-item.active')?.dataset.index === '-1'`), '预览中的方案被删除后未回退到当前改装');
    check(await evaluate(`(() => { const row = document.querySelector('.plan-list-item[data-index="2"]'); return row?.disabled && row.querySelector('.plan-list-name')?.textContent.trim() === '空方案'; })()`), '删除后的方案行未显示空方案并禁用');
    await click('[data-action="open-plan-manage"]');
    check(await waitFor(`document.querySelectorAll('#modal .plan-manage-card.empty').length === 3`), '删除后方案管理应多出一个空方案卡');
    check(await evaluate(`(() => { const card = document.querySelector('#modal .plan-manage-card[data-index="2"]'); return card?.classList.contains('empty') && !card.querySelector('img,svg') && !card.querySelector('[data-action="plan-apply"], [data-action="plan-rename"], [data-action="plan-delete"]') && card.querySelector('.plan-manage-head b')?.textContent.trim() === '空方案'; })()`), '删除后的方案卡未变为空方案');
    await click('#modal [data-action="modal-close"]');

    // A gun with no installed extras still has a real 当前改装 preview; empty
    // saved plans remain disabled. Then making the previewed plan empty via
    // saving must also fall back to 当前改装.
    const heavyState = await fetch(origin + '/api/state').then(response => response.json());
    const heavyForEmptyPlan = heavyState.state.profile.items.find(item => item.defId === 'gun:heavy' && item.location?.type === 'warehouse');
    check(heavyForEmptyPlan, '找不到用于空方案测试的重型步枪');
    await evaluate(`(() => { const select = document.querySelector('#gun-select'); select.value = ${JSON.stringify(heavyForEmptyPlan.id)}; select.dispatchEvent(new Event('change', {bubbles: true})); return true; })()`);
    check(await waitFor(`document.querySelector('#gun-select')?.value === ${JSON.stringify(heavyForEmptyPlan.id)} && document.querySelector('.plan-list-item.active')?.dataset.index === '-1'`), '切换无配件枪械失败');
    check(await evaluate(`!document.querySelector('.plan-list-item[data-index="-1"]')?.disabled && !!document.querySelector('.plan-gun svg, .plan-gun img') && document.querySelectorAll('.plan-attributes .score-card').length === 4`), '无额外配件时当前改装仍应显示枪图和属性');
    check(await evaluate(`[...document.querySelectorAll('.plan-list-item[data-index]')].filter(el => el.dataset.index !== '0' && el.dataset.index !== '-1').every(el => el.disabled && el.querySelector('.plan-list-name')?.textContent.trim() === '空方案') && !document.querySelector('.plan-list-item[data-index="0"]')?.disabled`), '无配件枪械的四个空方案行应禁用且保留已有方案');
    await click('.plan-list-item[data-index="0"]');
    check(await waitFor(`document.querySelector('.plan-list-item.active')?.dataset.index === '0'`), '无法预览重型步枪非空方案');
    await click('.gunsmith-sections [data-action="gunsmith-section"][data-section="mod"]');
    check(await waitFor(`document.querySelectorAll('.gslot').length === 8 && !document.querySelector('.plan-page')`), '重枪切换回枪械改装失败');
    await click('.gun-save-button');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelector('#modal .save-plan-source')?.textContent.includes('当前编辑配装')`), '无配件当前改装的保存源不正确');
    await click('#modal [data-action="save-plan-submit"]');
    check(await waitFor(`document.querySelector('#modal [data-action="modal-confirm"]') && document.querySelector('#modal .modal-head h2')?.textContent.includes('覆盖已保存方案')`), '将当前空配装保存到已有方案应二次确认');
    await click('#modal [data-action="modal-confirm"]');
    check(await waitFor(`!document.querySelector('#modal')?.open`), '保存空配装后弹窗未关闭');
    await click('.gunsmith-sections [data-action="gunsmith-section"][data-section="plans"]');
    check(await waitFor(`document.querySelector('.plan-page') && document.querySelector('.plan-list-item.active')?.dataset.index === '-1'`), '预览方案变成空方案后未回退到当前改装');
    check(await evaluate(`(() => { const row = document.querySelector('.plan-list-item[data-index="0"]'); return row?.disabled && row.querySelector('.plan-list-name')?.textContent.trim() === '空方案'; })()`), '保存空配装后方案行未显示空方案并禁用');
    const heavyEmptyState = await fetch(origin + '/api/state').then(response => response.json());
    check(Object.values(heavyEmptyState.state.profile.plans.heavy[0].parts).every(value => value === null), '保存空配装后方案未变为空');
    await click('.gunsmith-sections [data-action="gunsmith-section"][data-section="mod"]');
    check(await waitFor(`document.querySelectorAll('.gslot').length === 8 && !document.querySelector('.plan-page')`), '枪械改装与方案小界面切换失败');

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

    // Hold a drag at the screen edge for 500 ms and confirm the page turns.
    // Run while the seeded warehouse still has two pages.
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

    // Click a warehouse gun -> four-item context menu. The Equip entry is
    // present while a primary slot is empty and equips to the first empty slot.
    state = await stateNow();
    const heavy = state.profile.items.find(item => item.defId === 'gun:heavy' && item.location?.type === 'warehouse');
    check(heavy, '找不到仓库中的重型步枪');
    await ensureWarehouseItem(secondGun);
    await openWarehouseGunMenu(secondGun);
    const menuLabels = await evaluate(`[...document.querySelectorAll('#gun-menu .gun-menu-item')].map(el => el.textContent.trim())`);
    check(JSON.stringify(menuLabels) === JSON.stringify(['详情页', '装备', '出售', '改装']), '空槽时枪械菜单应显示四项');
    await shot('13-gun-menu.png');
    await click('#gun-menu [data-action="gun-menu-equip"]');
    check(await waitFor(`!document.querySelector('.primary-slot[data-slot="1"]')?.classList.contains('empty')`), '菜单装备未填入主武器 2');
    state = await stateNow();
    check(state.profile.equipment[1] === secondGun, '菜单装备未按优先顺序进入主武器 2');
    await ensureWarehouseItem(heavy.id);
    await openWarehouseGunMenu(heavy.id);
    const fullMenuLabels = await evaluate(`[...document.querySelectorAll('#gun-menu .gun-menu-item')].map(el => el.textContent.trim())`);
    check(JSON.stringify(fullMenuLabels) === JSON.stringify(['详情页', '出售', '改装']), '两槽已满时枪械菜单不应显示装备');
    await closeWarehouseGunMenu();

    // Drag a warehouse gun onto an occupied primary slot: the old gun returns
    // to the warehouse together with its installed parts.
    const stockLightId = state.profile.items.find(item => item.defId === 'part:stock-light' && item.location?.type === 'installed' && item.location.gunId === secondGun)?.id;
    check(stockLightId, '找不到第二把枪上的库存配件');
    await ensureWarehouseItem(heavy.id);
    await dragWarehouseItemTo(heavy.id, `document.querySelector('.primary-slot[data-slot="1"]')`);
    state = await stateNow();
    check(state.profile.equipment[1] === heavy.id, '拖枪到主武器 2 未替换');
    const returnedGun = state.profile.items.find(item => item.id === secondGun);
    check(returnedGun.location?.type === 'warehouse' && returnedGun.equipped.includes(stockLightId), '被替换枪未连同配件回仓');
    await shot('14-gun-drag-replace.png');

    // Pack the warehouse so the part and its target gun share a page.
    await click('[data-action="sort-inventory"]');
    check(await waitFor(`document.querySelector('#toast')?.textContent.includes('已整理全部分页')`), '整理仓库未完成');
    await sleep(250);
    state = await stateNow();
    const stockTactical = state.profile.items.find(item => item.defId === 'part:stock-tactical' && item.location?.type === 'warehouse');
    check(stockTactical, '找不到仓库中的战术枪托');
    await ensureWarehouseItem(stockTactical.id);
    await ensureWarehouseItem(secondGun);
    check(await waitFor(`!!document.querySelector('#inventory-grid .wh-item[data-item-id="${stockTactical.id}"]')`), '战术枪托与目标枪不在同一仓库页');
    await dragWarehouseItemTo(stockTactical.id, `document.querySelector('#inventory-grid .wh-item.gun[data-item-id="${secondGun}"]')`);
    state = await stateNow();
    const afterPartDrop = state.profile.items.find(item => item.id === secondGun);
    check(afterPartDrop.equipped.includes(stockTactical.id), '拖配件到仓库枪上未安装');
    check(!afterPartDrop.equipped.includes(stockLightId), '仓库枪槽位冲突配件未被替换');
    check(state.profile.items.find(item => item.id === stockLightId).location?.type === 'warehouse', '被替换的原配件未退回仓库');
    await shot('15-part-drop-warehouse.png');

    // Drag a part onto the gun inside a primary weapon slot.
    await ensureWarehouseItem(stockLightId);
    await dragWarehouseItemTo(stockLightId, `document.querySelector('.primary-slot[data-slot="0"]')`);
    state = await stateNow();
    check(state.profile.items.find(item => item.id === firstGun).equipped.includes(stockLightId), '拖配件到主武器槽里的枪未安装');
    check(state.profile.items.find(item => item.id === secondGun).equipped.includes(stockTactical.id), '配件安装出现串枪');
    await shot('16-part-drop-slot.png');

    // Incompatible part drop must fail atomically.
    state = await stateNow();
    const invalidPart = state.profile.items.find(item => item.defId === 'part:body-advanced-sks' && item.location?.type === 'warehouse');
    check(invalidPart, '找不到用于非法拖放的 SKS 枪身');
    await ensureWarehouseItem(invalidPart.id);
    const beforeInvalid = await stateNow();
    const originalEquipped = beforeInvalid.profile.items.find(item => item.id === firstGun).equipped.slice().sort().join(',');
    const errorsBeforeInvalidDrop = errors.length;
    await dragWarehouseItemTo(invalidPart.id, `document.querySelector('.primary-slot[data-slot="0"]')`);
    const afterInvalid = await stateNow();
    check(afterInvalid.profile.items.find(item => item.id === invalidPart.id).location?.type === 'warehouse', '不兼容配件拖放后不应被消耗');
    check(afterInvalid.profile.items.find(item => item.id === firstGun).equipped.slice().sort().join(',') === originalEquipped, '不兼容拖放不应部分改动主武器');
    await sleep(150);
    for (let index = errors.length - 1; index >= errorsBeforeInvalidDrop; index--) {
        if (errors[index].includes('Failed to load resource') && errors[index].includes('400')) {
            errors.splice(index, 1);
        }
    }

    // Warehouse weapon detail: only implemented actions and existing data.
    await ensureWarehouseItem(secondGun);
    await openWarehouseGunMenu(secondGun);
    await click('#gun-menu [data-action="gun-menu-detail"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('#modal .weapon-part-tile').length === 8 && document.querySelectorAll('#modal .weapon-summary-row').length === 6`), '武器详情页未完整渲染');
    check(await evaluate(`document.querySelector('#modal .modal-head h2')?.textContent === '标准步枪' && !!document.querySelector('#modal .modal-close')`), '武器详情页顶部枪名或关闭未显示');
    const actionLabels = await evaluate(`[...document.querySelectorAll('#modal .weapon-detail-actions button')].map(el => el.textContent.trim())`);
    check(JSON.stringify(actionLabels) === JSON.stringify(['出售', '改装', '替换/装备', '详细属性']), '武器详情操作按钮应只保留四项');
    const detailText = await evaluate(`document.querySelector('#modal')?.textContent`);
    for (const banned of ['购买子弹', '来源', '搜索关联', '护甲伤害', '枪口初速', '枪声传播距离']) {
        check(!detailText.includes(banned), '武器详情不应包含：' + banned);
    }
    const summaryLabels = await evaluate(`[...document.querySelectorAll('#modal .weapon-summary-label')].map(el => el.textContent.trim())`);
    check(JSON.stringify(summaryLabels) === JSON.stringify(['基础伤害', '优势射程', '后坐力控制', '操控速度', '据枪稳定性', '腰际射击精度']), '武器详情六项属性顺序或名称错误');
    await shot('17-weapon-detail.png');
    await click('#modal [data-action="weapon-attributes"]');
    check(await waitFor(`document.querySelector('#modal')?.open && document.querySelectorAll('#modal .detail-pages button').length === 5`), '武器详情详细属性未打开五页');
    check(await evaluate(`document.querySelector('#modal .modal-head p')?.textContent.includes('仓库实例当前配装')`), '武器详情详细属性未使用仓库实例');
    await click('#modal [data-action="modal-close"]');
    await shot('18-warehouse-after-menu.png');
    await ensureWarehouseItem(secondGun);
    await openWarehouseGunMenu(secondGun);
    await click('#gun-menu [data-action="gun-menu-detail"]');
    await click('#modal [data-action="weapon-equip"]');
    check(await waitFor(`document.querySelectorAll('#modal [data-action="equip-gun"]').length === 2`), '两槽已满时武器详情替换/装备未打开槽位选择');
    await click('#modal [data-action="modal-close"]');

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
