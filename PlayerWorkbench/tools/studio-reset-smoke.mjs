// Optional UI smoke for Studio: player reset (two confirmations), the revised
// AI/legacy fixture labels and the per-item player size editor.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {spawn, spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {service as studioService} from '../../Studio/server.mjs';
import {loadState, playerPaths, saveProfile} from '../lib/store.mjs';
import {buy, buyAndInstall, equipGun} from '../lib/domain.mjs';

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
    console.error('没有找到 Chrome 或 Edge，跳过 Studio 界面冒烟。');
    process.exit(2);
}
const sleep = milliseconds => new Promise(resolve => setTimeout(resolve, milliseconds));
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-studio-ui-root-'));
fs.mkdirSync(path.join(root, 'Studio'), {recursive: true});
fs.copyFileSync(path.join(repo, 'Studio', 'default.json'), path.join(root, 'Studio', 'default.json'));
fs.mkdirSync(path.join(root, 'PlayerWorkbench'), {recursive: true});
fs.writeFileSync(path.join(root, 'PlayerWorkbench', 'sizes.json'), JSON.stringify({
    version: 1,
    slots: {muzzle: [2, 1]},
    parts: {'legacy-part': [3, 2]}
}, null, 2));
const shots = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-studio-ui-shots-'));
const browserProfile = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-studio-ui-chrome-'));
const server = studioService(path.join(root, 'Saved', 'Balance'));
let chrome;
let socket;

function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

async function main() {
    // Seed player data so the reset has something visible to remove.
    let state = loadState(root);
    let result = buy(state.profile, state.catalog, 'gun:standard');
    let profile = result.profile;
    const gunId = result.result.itemId;
    profile = equipGun(profile, state.catalog, gunId, 0).profile;
    profile = buyAndInstall(profile, state.catalog, gunId, 'part:mag-ext').profile;
    saveProfile(root, profile);
    const seeded = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8'));
    check(seeded.items.length === 2 && seeded.equipment[0] === gunId, '玩家数据预置失败');

    await new Promise((resolve, reject) => {
        server.once('error', reject);
        server.listen(0, '127.0.0.1', resolve);
    });
    const origin = 'http://127.0.0.1:' + server.address().port;

    chrome = spawn(browser, [
        '--headless=new', '--disable-gpu', '--no-sandbox', '--disable-extensions',
        '--disable-background-networking', '--no-first-run', '--no-default-browser-check',
        '--window-size=1440,1000', '--remote-debugging-port=0',
        '--user-data-dir=' + browserProfile, 'about:blank'
    ], {stdio: ['ignore', 'ignore', 'pipe'], windowsHide: true});
    let browserSocket;
    let chromeError = '';
    chrome.stderr.on('data', chunk => {
        const text = chunk.toString();
        const match = text.match(/DevTools listening on (ws:\/\/\S+)/);
        if (match && !browserSocket) {
            browserSocket = match[1];
        } else if (/error/i.test(text) && !browserSocket) {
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
        await sleep(200);
    };
    const shot = async name => {
        const result = await send('Page.captureScreenshot', {format: 'png'});
        fs.writeFileSync(path.join(shots, name), Buffer.from(result.data, 'base64'));
    };

    await send('Page.enable');
    await send('Runtime.enable');
    await send('Log.enable');
    await send('Emulation.setDeviceMetricsOverride', {width: 1440, height: 1000, deviceScaleFactor: 1, mobile: false});
    await send('Page.navigate', {url: origin + '/'});
    check(await waitFor(`document.querySelectorAll('#nav button').length >= 4`), 'Studio 页面未完成启动');
    check(await evaluate(`document.body.textContent.includes('旧测试夹具 1')`), '武器页仍显示旧测试场标签');
    check(await evaluate(`document.body.textContent.includes('AI 工厂武器')`), '武器页缺少 AI 工厂武器标签');
    await click('#nav [data-action="page"][data-id="settings"]');
    check(await waitFor(`document.querySelector('[data-action="resetPlayer"]')`), '设置页没有重置玩家资料入口');
    check(await evaluate(`document.querySelectorAll('#view select[data-bind]').length === 5`), '游戏分配页的旧夹具和 AI 控件数量不正确');
    check(await evaluate(`document.body.textContent.includes('重置会清空玩家仓库')`), '重置说明缺失');
    check(await evaluate(`document.body.textContent.includes('旧测试夹具（不再用于玩家）')`), '旧测试夹具未明确标注');
    check(await evaluate(`document.body.textContent.includes('AI 工厂武器')`), 'AI 工厂武器说明缺失');
    check(await evaluate(`document.body.textContent.includes('玩家测试场与正式对局的两把主武器来自 PlayerWorkbench')`), '玩家主武器来源说明缺失');
    await shot('studio-settings.png');

    await click('[data-action="resetPlayer"]');
    check(await waitFor(`document.querySelector('#modal[open] h2')?.textContent.includes('重置玩家资料')`), '第一次确认弹窗未打开');
    check(JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8')).items.length === 2, '仅点击入口不应重置');
    await shot('studio-first-confirm.png');
    await click('#confirm');
    check(await waitFor(`document.querySelector('#modal[open] h2')?.textContent.includes('再次确认')`), '第二次确认弹窗未打开');
    check(JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8')).items.length === 2, '第二次确认前不应重置');
    await shot('studio-second-confirm.png');
    await click('#confirm');
    for (let attempt = 0; attempt < 50; attempt++) {
        const main = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8'));
        if (main.items.length === 0 && main.balance === 100000) {
            break;
        }
        await sleep(100);
    }
    const main = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8'));
    const backup = JSON.parse(fs.readFileSync(playerPaths(root).backup, 'utf8'));
    const equipment = JSON.parse(fs.readFileSync(playerPaths(root).equipment, 'utf8'));
    check(main.items.length === 0 && main.balance === 100000, '二次确认后玩家数据未重置');
    check(backup.items.length === 0 && backup.balance === 100000, '重置后旧备份仍在');
    check(equipment.primary[0] === null && equipment.primary[1] === null, '重置后 equipment.json 未清空');
    check(await waitFor(`document.querySelector('#toast')?.textContent.includes('玩家资料已重置')`), '重置成功提示未出现');
    check(await evaluate(`!document.querySelector('#modal')?.open`), '确认后弹窗未关闭');
    await shot('studio-after-reset.png');

    // Size editor: reachable from the player panel, lists current items, saves
    // an override while keeping the slot default and the unknown legacy entry.
    const signatureBefore = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8')).sizesSignature;
    await click('#view [data-action="page"][data-id="sizes"]');
    check(await waitFor(`document.querySelectorAll('#view .size-row').length >= 4`), '物品尺寸页未列出物品');
    check(await evaluate(`!!document.querySelector('#view input[data-size-kind="part"][data-size-id="mag-ext"][data-size-dim="w"]')`), '物品尺寸页缺少配件输入框');
    await shot('studio-sizes.png');
    await evaluate(`(() => {
        const input = document.querySelector('#view input[data-size-kind="part"][data-size-id="mag-ext"][data-size-dim="w"]');
        input.value = '2';
        input.dispatchEvent(new Event('input', {bubbles: true}));
        input.dispatchEvent(new Event('change', {bubbles: true}));
        return true;
    })()`);
    await click('[data-action="saveSizes"]');
    check(await waitFor(`document.querySelector('#toast')?.textContent.includes('物品尺寸已保存')`), '保存物品尺寸成功提示未出现');
    const sizes = JSON.parse(fs.readFileSync(path.join(root, 'PlayerWorkbench', 'sizes.json'), 'utf8'));
    check(Array.isArray(sizes.parts['mag-ext']) && sizes.parts['mag-ext'][0] === 2 && sizes.parts['mag-ext'][1] === 1, '配件尺寸覆盖未写入 sizes.json');
    check(Array.isArray(sizes.parts['legacy-part']) && sizes.parts['legacy-part'][0] === 3 && sizes.parts['legacy-part'][1] === 2, '未知尺寸项未保留');
    check(Array.isArray(sizes.slots.muzzle) && sizes.slots.muzzle[0] === 2 && sizes.slots.muzzle[1] === 1, '槽位默认未保留');
    check(await waitFor(`document.querySelector('#view input[data-size-kind="part"][data-size-id="mag-ext"][data-size-dim="w"]')?.value === '2'`), '保存后尺寸输入未刷新');
    const signatureAfter = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8')).sizesSignature;
    check(signatureAfter !== signatureBefore, '尺寸变化后玩家尺寸签名未更新');
    await shot('studio-sizes-after.png');
    console.log('Studio 重置与物品尺寸界面冒烟通过。截图目录：' + shots);
    console.log('控制台错误：' + (errors.length ? JSON.stringify(errors, null, 2) : '无'));
    if (errors.length) {
        process.exitCode = 1;
    }
}

try {
    await main();
} catch (error) {
    console.error('Studio 重置/物品尺寸界面冒烟失败：' + error.message);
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
