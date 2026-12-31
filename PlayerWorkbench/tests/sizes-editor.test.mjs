import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {service as studioService} from '../../Studio/server.mjs';
import {tempProject, writeProjectJson} from './helpers.mjs';
import {buildConfig, loadState, playerPaths, saveProfile} from '../lib/store.mjs';
import {buy} from '../lib/domain.mjs';
import {layoutIsValid} from '../lib/layout.mjs';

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
    return {origin};
}

function prepareRoot() {
    const root = tempProject(null);
    writeProjectJson(root, 'PlayerWorkbench/sizes.json', {
        version: 1,
        slots: {muzzle: [2, 1]},
        parts: {'legacy-part': [3, 2]}
    });
    // Buy the small part first and the gun second so the initial layout is
    // deliberately not in sort order. A size-signature change must re-pack it.
    let state = loadState(root);
    let output = buy(state.profile, state.catalog, 'part:optic-scope');
    let profile = output.profile;
    const partId = output.result.itemId;
    output = buy(profile, state.catalog, 'gun:standard');
    profile = output.profile;
    const gunId = output.result.itemId;
    saveProfile(root, profile);
    const before = readJson(playerPaths(root).profile);
    assert.deepEqual(before.items.find(item => item.id === partId).location, {type: 'warehouse', page: 0, x: 0, y: 0});
    assert.deepEqual(before.items.find(item => item.id === gunId).location, {type: 'warehouse', page: 0, x: 1, y: 0});
    return {root, partId, gunId};
}

test('Studio尺寸API列出当前物品，保存保留槽位默认与未知项并触发玩家整理', async t => {
    const {root, partId, gunId} = prepareRoot();
    const {origin} = await startStudio(t, root);
    const get = route => fetch(origin + '/api/' + route);
    const post = (route, body) => fetch(origin + route, {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: JSON.stringify(body)
    });
    const sizesFile = path.join(root, 'PlayerWorkbench', 'sizes.json');

    const listedResponse = await get('sizes');
    assert.equal(listedResponse.status, 200);
    const listed = await listedResponse.json();
    assert.equal(listed.ok, true);
    assert.equal(listed.items.filter(item => item.kind === 'gun').length, 5);
    assert.equal(listed.items.filter(item => item.kind === 'part').length, 36);
    assert.ok(listed.items.some(item => item.kind === 'part' && item.id === 'muzzle-suppressor'));
    const standard = listed.items.find(item => item.kind === 'gun' && item.id === 'standard');
    assert.equal(standard.name, '标准步枪');
    assert.deepEqual([standard.width, standard.height], [5, 2]);
    const mag = listed.items.find(item => item.kind === 'part' && item.id === 'mag-ext');
    assert.deepEqual([mag.width, mag.height], [1, 1]);
    assert.deepEqual([mag.defaultWidth, mag.defaultHeight], [1, 1]);
    const muzzle = listed.items.find(item => item.kind === 'part' && item.id === 'muzzle-comp');
    assert.deepEqual([muzzle.width, muzzle.height], [2, 1]);
    assert.deepEqual([muzzle.defaultWidth, muzzle.defaultHeight], [2, 1]);
    assert.deepEqual(listed.sizes.slots.muzzle, [2, 1]);
    assert.deepEqual(listed.sizes.parts['legacy-part'], [3, 2]);

    const savedResponse = await post('/api/sizes', {parts: {'mag-ext': [2, 1]}});
    assert.equal(savedResponse.status, 200);
    const saved = await savedResponse.json();
    assert.equal(saved.ok, true);
    assert.equal(saved.changed, true);
    assert.equal(saved.warning, '');
    const updatedMag = saved.items.find(item => item.kind === 'part' && item.id === 'mag-ext');
    assert.deepEqual([updatedMag.width, updatedMag.height], [2, 1]);
    const written = readJson(sizesFile);
    assert.deepEqual(written.parts['mag-ext'], [2, 1]);
    assert.deepEqual(written.parts['legacy-part'], [3, 2]);
    assert.deepEqual(written.slots.muzzle, [2, 1]);
    assert.deepEqual(written.slots.optic, [1, 1]);
    assert.deepEqual(written.guns.standard, [5, 2]);

    const config = buildConfig(root);
    const main = readJson(playerPaths(root).profile);
    assert.equal(main.sizesSignature, config.catalog.sizesSignature);
    assert.equal(layoutIsValid(main, config.catalog), true);
    assert.deepEqual(main.items.find(item => item.id === gunId).location, {type: 'warehouse', page: 0, x: 0, y: 0});
    assert.deepEqual(main.items.find(item => item.id === partId).location, {type: 'warehouse', page: 0, x: 5, y: 0});

    const sizesBeforeInvalid = fs.readFileSync(sizesFile, 'utf8');
    const profileBeforeInvalid = fs.readFileSync(playerPaths(root).profile, 'utf8');
    for (const invalid of [
        {parts: {'mag-ext': [0, 1]}},
        {parts: {'mag-ext': [1, 0]}},
        {parts: {'mag-ext': [1, 6]}},
        {guns: {standard: [11, 2]}},
        {parts: {'mag-ext': [1.5, 1]}},
        {parts: {'mag-ext': '2x1'}},
        {parts: {'bad id!': [1, 1]}},
        {parts: JSON.parse('{"__proto__":[1,1]}')},
        {slots: {muzzle: [1, 1]}},
        {version: 1},
        []
    ]) {
        const response = await post('/api/sizes', invalid);
        assert.equal(response.status, 400, JSON.stringify(invalid));
    }
    assert.equal(fs.readFileSync(sizesFile, 'utf8'), sizesBeforeInvalid);
    assert.equal(fs.readFileSync(playerPaths(root).profile, 'utf8'), profileBeforeInvalid);
});

test('已有尺寸文件无效时尺寸接口报错且不覆盖，提交范围校验拒绝越界', async t => {
    const root = tempProject(null);
    const sizesFile = path.join(root, 'PlayerWorkbench', 'sizes.json');
    writeProjectJson(root, 'PlayerWorkbench/sizes.json', {
        version: 1,
        parts: {'mag-ext': [0, 1]}
    });
    const original = fs.readFileSync(sizesFile, 'utf8');
    const {origin} = await startStudio(t, root);
    const listed = await fetch(origin + '/api/sizes');
    assert.equal(listed.status, 400);
    const response = await fetch(origin + '/api/sizes', {
        method: 'POST',
        headers: {origin, 'Content-Type': 'application/json'},
        body: JSON.stringify({parts: {'mag-ext': [2, 1]}})
    });
    assert.equal(response.status, 400);
    assert.equal(fs.readFileSync(sizesFile, 'utf8'), original);
    assert.equal(fs.existsSync(path.join(root, 'Saved', 'Player')), false);
});
