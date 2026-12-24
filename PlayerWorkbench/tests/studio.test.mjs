import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {service as studioService} from '../../Studio/server.mjs';
import {defaultBalance, tempProject} from './helpers.mjs';
import {loadState, playerPaths, saveProfile} from '../lib/store.mjs';
import {buy, buyAndInstall, equipGun} from '../lib/domain.mjs';

const readJson = file => JSON.parse(fs.readFileSync(file, 'utf8'));

async function startStudio(t, root) {
    const dir = path.join(root, 'Saved', 'Balance');
    fs.mkdirSync(dir, {recursive: true});
    const server = studioService(dir);
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const origin = 'http://127.0.0.1:' + server.address().port;
    t.after(async () => {
        await new Promise(resolve => server.close(resolve));
        fs.rmSync(root, {recursive: true, force: true});
    });
    return {origin, server};
}

function playerWithEquippedStandard(root) {
    let state = loadState(root);
    let result = buy(state.profile, state.catalog, 'gun:standard');
    let profile = result.profile;
    const gunId = result.result.itemId;
    profile = equipGun(profile, state.catalog, gunId, 0).profile;
    profile = buyAndInstall(profile, state.catalog, gunId, 'part:mag-ext').profile;
    saveProfile(root, profile);
    return {gunId, paths: playerPaths(root)};
}

test('Studio保存调参配置后同步重算 equipment.json，且不改动玩家物品', async t => {
    const root = tempProject(null);
    const {gunId, paths} = playerWithEquippedStandard(root);
    const before = readJson(paths.equipment);
    assert.equal(before.primary[0].stats.damage, 32);
    assert.equal(before.primary[0].stats.mag, 39);
    const {origin} = await startStudio(t, root);
    const get = route => fetch(origin + '/api/' + route).then(response => response.json());
    const post = (route, body) => fetch(origin + route, {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: JSON.stringify(body)
    });
    const loaded = await get('data');
    const next = structuredClone(loaded.data);
    next.weapons[0].base.damage = 50;
    next.parts.find(part => part.id === 'mag-ext').mods.mag = 50;
    const saved = await post('/api/save', {data: next, revision: loaded.revision});
    assert.equal(saved.status, 200);
    const body = await saved.json();
    assert.equal(body.playerWarning, '');
    assert.equal(body.playerSynced, true);
    const after = readJson(paths.equipment);
    assert.equal(after.primary[0].instance, gunId);
    assert.equal(after.primary[0].stats.damage, 50);
    assert.equal(after.primary[0].stats.mag, 45);
    assert.deepEqual(after.primary[0].equipped, ['mag-ext']);
    const main = readJson(paths.profile);
    assert.equal(main.items.filter(item => item.kind === 'gun').length, 1);
    assert.equal(main.balance, 99998);
    assert.equal(readJson(path.join(root, 'Saved', 'Balance', 'active.json')).weapons[0].base.damage, 50);

    // A stale Studio save must not write equipment or configuration.
    const stale = await post('/api/save', {data: next, revision: loaded.revision});
    assert.equal(stale.status, 409);
    assert.equal(readJson(paths.equipment).primary[0].stats.damage, 50);
});

test('Studio重置玩家资料：清空玩家档、恢复初始并保留调参配置', async t => {
    const root = tempProject(null);
    const {paths} = playerWithEquippedStandard(root);
    const {origin} = await startStudio(t, root);
    const get = route => fetch(origin + '/api/' + route).then(response => response.json());
    const post = (route, body) => fetch(origin + route, {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: JSON.stringify(body)
    });
    const loaded = await get('data');
    const configured = structuredClone(loaded.data);
    configured.weapons[0].base.damage = 50;
    assert.equal((await post('/api/save', {data: configured, revision: loaded.revision})).status, 200);
    const reset = await post('/api/player/reset', {});
    assert.equal(reset.status, 200);
    assert.equal((await reset.json()).ok, true);
    const main = readJson(paths.profile);
    const backup = readJson(paths.backup);
    assert.equal(main.balance, 100000);
    assert.deepEqual(main.items, []);
    assert.deepEqual(main.equipment, [null, null]);
    assert.deepEqual(main.transactions, []);
    assert.deepEqual(backup, main);
    assert.deepEqual(readJson(paths.equipment), {version: 1, primary: [null, null]});
    assert.equal(readJson(path.join(root, 'Saved', 'Balance', 'active.json')).weapons[0].base.damage, 50);
    assert.equal(fs.existsSync(path.join(root, 'Saved', 'Balance', 'history')), true);
});

test('玩家存档双损坏时Studio保存仍成功但跳过装备同步并给出提示', async t => {
    const root = tempProject(null);
    const {paths} = playerWithEquippedStandard(root);
    fs.writeFileSync(paths.profile, 'broken');
    fs.writeFileSync(paths.backup, 'broken');
    const {origin} = await startStudio(t, root);
    const loaded = await fetch(origin + '/api/data').then(response => response.json());
    const next = structuredClone(loaded.data);
    next.weapons[0].base.damage = 51;
    const response = await fetch(origin + '/api/save', {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: JSON.stringify({data: next, revision: loaded.revision})
    });
    assert.equal(response.status, 200);
    const body = await response.json();
    assert.equal(body.playerSynced, false);
    assert.match(body.playerWarning, /重置/);
    assert.equal(fs.readFileSync(paths.profile, 'utf8'), 'broken');
    assert.equal(fs.readFileSync(paths.backup, 'utf8'), 'broken');
    assert.equal(readJson(path.join(root, 'Saved', 'Balance', 'active.json')).weapons[0].base.damage, 51);
    // Studio reset recovers the player files again.
    const reset = await fetch(origin + '/api/player/reset', {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: '{}'
    });
    assert.equal(reset.status, 200);
    assert.equal(readJson(paths.profile).balance, 100000);
    assert.deepEqual(readJson(paths.profile).items, []);
});

test('Studio重置接口仍校验来源，其他目录不触碰玩家存档', async t => {
    const root = tempProject(null);
    const {origin} = await startStudio(t, root);
    const response = await fetch(origin + '/api/player/reset', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: '{}'
    });
    assert.equal(response.status, 403);
    assert.equal(fs.existsSync(path.join(root, 'Saved', 'Player')), false);
});
