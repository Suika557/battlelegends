import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {createService,stateView} from '../server.mjs';
import {tempProject,defaultCatalog,defaultBalance} from './helpers.mjs';
import {playerPaths} from '../lib/store.mjs';

test('player responses omit tuning, private modifiers and recoil paths',()=>{
    const data=defaultBalance();
    data.aim={springY:50};
    const stock=data.parts.find(p=>p.id==='stock-tactical');
    stock.aimMods={springY:-20};
    const catalog=defaultCatalog(data);
    const response=stateView({balance:{data},catalog});
    assert.doesNotMatch(JSON.stringify(response),/"(aimMods|springY|aim|yawPattern)":/);
    assert.equal(stock.aimMods.springY,-20);
    assert.equal(data.aim.springY,50);
    assert.equal(response.balance.weapons[0].base.kick,data.weapons[0].base.kick);
});

async function start(t) {
    const root = tempProject(null);
    const server = createService(root);
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const origin = 'http://127.0.0.1:' + server.address().port;
    t.after(async () => {
        await new Promise(resolve => server.close(resolve));
        fs.rmSync(root, {recursive: true, force: true});
    });
    const get = route => fetch(origin + route);
    const state = async () => {
        const response = await get('/api/state');
        return {status: response.status, body: await response.json()};
    };
    const post = (route, body, headers = {}) => fetch(origin + route, {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json', ...headers},
        body: JSON.stringify(body ?? {})
    });
    return {root, origin, get, state, post};
}

test('玩家工作台HTTP：初始状态、购买、装备、购买并安装、equipment同步', async t => {
    const {root, get, state, post} = await start(t);
    const initial = await state();
    assert.equal(initial.status, 200);
    assert.equal(initial.body.ok, true);
    assert.equal(initial.body.state.profile.balance, 100000);
    assert.deepEqual(initial.body.state.profile.items, []);
    assert.equal(initial.body.state.catalog.items.some(def => def.id === 'gun:standard'), true);
    assert.equal(initial.body.state.catalog.items.some(def => def.id === 'part:mag-ext'), true);
    const equipmentPath = playerPaths(root).equipment;
    assert.deepEqual(JSON.parse(fs.readFileSync(equipmentPath, 'utf8')), {version: 1, primary: [null, null]});

    const bought = await post('/api/buy', {defId: 'gun:standard'});
    assert.equal(bought.status, 200);
    const boughtBody = await bought.json();
    assert.equal(boughtBody.ok, true);
    assert.equal(boughtBody.state.profile.balance, 99999);
    assert.equal(boughtBody.state.profile.items.length, 1);

    const equipped = await post('/api/equip', {gunId: boughtBody.result.itemId, slot: 0});
    assert.equal(equipped.status, 200);
    const equippedBody = await equipped.json();
    assert.equal(equippedBody.state.profile.equipment[0], boughtBody.result.itemId);

    const installed = await post('/api/buy-install', {gunId: boughtBody.result.itemId, defId: 'part:mag-ext'});
    assert.equal(installed.status, 200);
    const installedBody = await installed.json();
    assert.equal(installedBody.state.profile.balance, 99998);
    const equipment = JSON.parse(fs.readFileSync(equipmentPath, 'utf8'));
    assert.equal(equipment.primary[0].weapon, 'standard');
    assert.deepEqual(equipment.primary[0].equipped, ['mag-ext']);
    assert.equal(equipment.primary[0].stats.mag, 39);
    assert.equal(equipment.primary[0].stats.interval, 0.068182);
    assert.equal(equipment.primary[0].stats.ads, 0.2);
    assert.equal(equipment.primary[0].stats.reload, 1.848);
    assert.equal(equipment.primary[0].stats.reserve, 90);

    // A second buy gives a separate instance and persists to disk.
    const second = await post('/api/buy', {defId: 'part:optic-37'});
    assert.equal(second.status, 200);
    const secondBody = await second.json();
    assert.notEqual(secondBody.result.itemId, boughtBody.result.itemId);
    const main = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8'));
    assert.equal(main.items.length, 3);
    assert.equal(main.balance, 99997);
});

test('玩家工作台HTTP：静态资源、来源校验与不存在重置接口', async t => {
    const {get, post} = await start(t);
    for (const [route, type] of [['/', 'text/html'], ['/style.css', 'text/css'], ['/app.mjs', 'text/javascript'],
        ['/ratings.mjs', 'text/javascript'], ['/format.mjs', 'text/javascript'], ['/studio/model.mjs', 'text/javascript'],
        ['/studio/kit.mjs', 'text/javascript'], ['/rifle.svg', 'image/svg+xml']]) {
        const response = await get(route);
        assert.equal(response.status, 200, route);
        assert.ok(response.headers.get('content-type').includes(type), route);
    }
    assert.equal((await get('/api/does-not-exist')).status, 404);
    assert.equal((await post('/api/reset', {})).status, 404);
    assert.equal((await post('/api/player/reset', {})).status, 404);
    const noOrigin = await fetch((await get('/api/state')).url.replace('/api/state', '/api/buy'), {
        method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify({defId: 'gun:standard'})
    });
    assert.equal(noOrigin.status, 403);
    const wrongOrigin = await fetch((await get('/api/state')).url.replace('/api/state', '/api/buy'), {
        method: 'POST', headers: {origin: 'http://127.0.0.1:1', 'Content-Type': 'application/json'},
        body: JSON.stringify({defId: 'gun:standard'})
    });
    assert.equal(wrongOrigin.status, 403);
    const noContentType = await fetch((await get('/api/state')).url.replace('/api/state', '/api/buy'), {
        method: 'POST', headers: {origin: new URL((await get('/api/state')).url).origin, 'Content-Type': 'text/plain'},
        body: JSON.stringify({defId: 'gun:standard'})
    });
    assert.equal(noContentType.status, 403);
    const badJson = await post('/api/buy', null, {'Content-Type': 'text/plain'});
    assert.equal(badJson.status, 403);
});

test('玩家工作台HTTP：失败操作返回错误码且不改存档', async t => {
    const {root, state, post} = await start(t);
    const buy = await (await post('/api/buy', {defId: 'gun:standard'})).json();
    const gunId = buy.result.itemId;
    assert.equal((await post('/api/equip', {gunId, slot: 0})).status, 200);
    const before = await state();
    const sell = await post('/api/sell-batch', {itemIds: [gunId], page: 0});
    assert.equal(sell.status, 400);
    const sellBody = await sell.json();
    assert.equal(sellBody.code, 'EQUIPPED_GUN');
    const after = await state();
    assert.deepEqual(after.body.state.profile, before.body.state.profile);
    const main = JSON.parse(fs.readFileSync(playerPaths(root).profile, 'utf8'));
    assert.equal(main.items.length, 1);
    assert.equal(main.balance, 99999);
    const invalid = await post('/api/buy', {defId: 'part:does-not-exist'});
    assert.equal(invalid.status, 400);
    assert.equal((await invalid.json()).code, 'DEF_MISSING');
});

test('玩家工作台HTTP：收藏、方案保存与应用、出售与记录', async t => {
    const {state, post, get} = await start(t);
    const fav = await post('/api/favorite', {defId: 'gun:standard'});
    assert.equal(fav.status, 200);
    assert.deepEqual((await fav.json()).state.profile.favorites, ['gun:standard']);
    const buy = await (await post('/api/buy', {defId: 'gun:standard'})).json();
    const gunId = buy.result.itemId;
    await post('/api/equip', {gunId, slot: 0});
    const blank = {body: null, muzzle: null, barrel: null, grip: null, rearGrip: null, stock: null, mag: null, optic: null};
    const saved = await post('/api/plan/save', {gunBaseId: 'standard', index: 0, parts: {...blank, mag: 'part:mag-ext'}, name: '  远射方案  '});
    assert.equal(saved.status, 200);
    assert.equal((await saved.json()).state.profile.plans.standard[0].name, '远射方案');
    const applied = await post('/api/plan/apply', {gunId, index: 0, buyMissing: true});
    assert.equal(applied.status, 200);
    const appliedBody = await applied.json();
    assert.equal(appliedBody.result.purchased, 1);
    assert.equal(appliedBody.state.profile.balance, 99998);
    assert.equal(appliedBody.state.profile.items.find(item => item.id === gunId).equipped.length, 1);
    const request = await get('/api/state');
    assert.equal(request.status, 200);
    const rename = await post('/api/plan/rename', {gunBaseId: 'standard', index: 0, name: '近战方案'});
    assert.equal(rename.status, 200);
    assert.equal((await rename.json()).state.profile.plans.standard[0].name, '近战方案');
    const tooLong = await post('/api/plan/rename', {gunBaseId: 'standard', index: 0, name: '1234567890123'});
    assert.equal(tooLong.status, 400);
    assert.equal((await tooLong.json()).code, 'INVALID_NAME');
    const deleteResult = await post('/api/plan/delete', {gunBaseId: 'standard', index: 0});
    assert.equal(deleteResult.status, 200);
    assert.equal((await deleteResult.json()).state.profile.plans.standard[0].name, '方案1');
    const emptyApply = await post('/api/plan/apply', {gunId, index: 0, buyMissing: true});
    assert.equal(emptyApply.status, 400);
    assert.equal((await emptyApply.json()).code, 'EMPTY_PLAN');
    const emptyRename = await post('/api/plan/rename', {gunBaseId: 'standard', index: 0, name: '空名'});
    assert.equal(emptyRename.status, 400);
    assert.equal((await emptyRename.json()).code, 'EMPTY_PLAN');
    const emptyDelete = await post('/api/plan/delete', {gunBaseId: 'standard', index: 0});
    assert.equal(emptyDelete.status, 400);
    assert.equal((await emptyDelete.json()).code, 'EMPTY_PLAN');
});

test('玩家工作台HTTP：主档与备份双损坏时进入待重置状态，POST返回409', async t => {
    const {root, state, post} = await start(t);
    const paths = playerPaths(root);
    const initial = await state();
    assert.equal(initial.body.ok, true);
    fs.writeFileSync(paths.profile, 'broken');
    fs.writeFileSync(paths.backup, 'broken');
    const after = await state();
    assert.equal(after.status, 200);
    assert.equal(after.body.ok, false);
    assert.equal(after.body.resetRequired, true);
    assert.match(after.body.error, /重置/);
    const buy = await post('/api/buy', {defId: 'gun:standard'});
    assert.equal(buy.status, 409);
    const body = await buy.json();
    assert.equal(body.resetRequired, true);
    assert.equal(fs.readFileSync(paths.profile, 'utf8'), 'broken');
    assert.equal(fs.readFileSync(paths.backup, 'utf8'), 'broken');
});
