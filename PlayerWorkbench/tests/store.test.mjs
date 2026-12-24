import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import {defaultBalance, tempProject, writeProjectJson} from './helpers.mjs';
import {
    buildConfig,
    inspectProfileFile,
    loadState,
    playerPaths,
    resetProfile,
    saveProfile
} from '../lib/store.mjs';
import {
    buy,
    buyAndInstall,
    equipGun,
    installPart,
    sellBatch,
    uninstallPart,
    unequipGun
} from '../lib/domain.mjs';
import {layoutIsValid} from '../lib/layout.mjs';
import {validateProfile} from '../lib/profile.mjs';

const readJson = file => JSON.parse(fs.readFileSync(file, 'utf8'));
const code = expected => error => error.code === expected;

function apply(root, operation, ...args) {
    const state = loadState(root);
    assert.equal(state.status, 'ok');
    const result = operation(state.profile, state.catalog, ...args);
    saveProfile(root, result.profile);
    return result;
}

const profileFiles = root => {
    const paths = playerPaths(root);
    return {
        paths,
        main: readJson(paths.profile),
        backup: readJson(paths.backup),
        equipment: readJson(paths.equipment)
    };
};

test('首次启动创建初始空档、上一份备份与 equipment.json', t => {
    const root = tempProject(t);
    const state = loadState(root);
    assert.equal(state.status, 'ok');
    assert.equal(state.source, 'new');
    assert.equal(state.profile.balance, 100000);
    assert.deepEqual(state.profile.items, []);
    assert.deepEqual(state.profile.equipment, [null, null]);
    validateProfile(state.profile);
    const files = fs.readdirSync(path.join(root, 'Saved', 'Player')).sort();
    assert.deepEqual(files, ['equipment.json', 'profile.backup.json', 'profile.json']);
    const {main, backup, equipment} = profileFiles(root);
    assert.deepEqual(main, backup);
    assert.deepEqual(equipment, {version: 1, primary: [null, null]});
    assert.equal(main.sizesSignature, state.catalog.sizesSignature);
});

test('每次成功操作自动保存，主档替换前旧主档进入备份', t => {
    const root = tempProject(t);
    const bought = apply(root, buy, 'gun:standard');
    let files = profileFiles(root);
    assert.equal(files.main.items.length, 1);
    assert.equal(files.main.balance, 99999);
    assert.equal(files.backup.items.length, 0);
    assert.equal(files.backup.balance, 100000);
    apply(root, buy, 'part:mag-ext');
    files = profileFiles(root);
    assert.equal(files.main.items.length, 2);
    assert.equal(files.main.balance, 99998);
    assert.equal(files.backup.items.length, 1);
    assert.equal(files.backup.balance, 99999);
    assert.equal(files.equipment.primary[0], null);
    assert.equal(files.main.items.some(item => item.id === bought.result.itemId), true);
    assert.equal(fs.readdirSync(path.dirname(files.paths.profile)).some(name => name.endsWith('.tmp')), false);
    validateProfile(files.main);
});

test('保存后 equipment.json 输出字段、单位、备弹与外观标记', t => {
    const root = tempProject(t);
    const gun = apply(root, buy, 'gun:standard').result;
    apply(root, equipGun, gun.itemId, 0);
    const mag = apply(root, buy, 'part:mag-ext').result.itemId;
    const optic = apply(root, buy, 'part:optic-37').result.itemId;
    apply(root, installPart, gun.itemId, 'part:mag-ext', {partId: mag});
    apply(root, installPart, gun.itemId, 'part:optic-37', {partId: optic});
    const {equipment} = profileFiles(root);
    assert.deepEqual(Object.keys(equipment), ['version', 'primary']);
    assert.equal(equipment.primary.length, 2);
    assert.equal(equipment.primary[1], null);
    const entry = equipment.primary[0];
    assert.deepEqual(Object.keys(entry), ['instance', 'weapon', 'name', 'equipped', 'visuals', 'stats']);
    assert.equal(entry.instance, gun.itemId);
    assert.equal(entry.weapon, 'standard');
    assert.equal(entry.name, '标准步枪');
    assert.deepEqual(entry.equipped, ['mag-ext', 'optic-37']);
    assert.deepEqual(entry.visuals, ['Zoom37']);
    // Exact example from the corrected delivery interface document.
    assert.deepEqual(entry.stats, {
        damage: 32, head: 60, mag: 39, reserve: 90, interval: 0.068182, reload: 1.848,
        ads: 0.224, runToFireDelay: 0.12, kick: 0.45, aimKick: 0.28, yaw: 0.06, speed: 380,
        aimSpeed: 225, aiInterval: 0.32, spread: 2.2, falloffFirst: 30, falloffSecond: 45,
        retentionNear: 100, retentionMid: 90, retentionFar: 75, hipSpreadBase: 2,
        hipSpreadPerShot: 0.2, hipSpreadMax: 5, hipSpreadRecoveryDelay: 0.15,
        hipSpreadRecoverySpeed: 12
    });
});

test('主档损坏自动用备份恢复；两份均损坏保留错误状态且不覆盖文件', t => {
    const root = tempProject(t);
    const gun = apply(root, buy, 'gun:standard').result;
    apply(root, buy, 'part:mag-ext');
    const {paths} = profileFiles(root);
    fs.writeFileSync(paths.profile, '{"broken":');
    const recovered = loadState(root);
    assert.equal(recovered.status, 'ok');
    assert.equal(recovered.source, 'backup');
    assert.equal(recovered.recovered, true);
    assert.equal(recovered.profile.items.length, 1);
    assert.equal(recovered.profile.items[0].id, gun.itemId);
    assert.match(recovered.warnings.join('\n'), /恢复/);
    assert.deepEqual(readJson(paths.profile), readJson(paths.backup));
    assert.equal(inspectProfileFile(paths.profile).valid, true);

    fs.writeFileSync(paths.profile, '[]');
    fs.writeFileSync(paths.backup, 'not-json');
    const broken = loadState(root);
    assert.equal(broken.status, 'reset-required');
    assert.equal(broken.resetRequired, true);
    assert.match(broken.error, /重置/);
    assert.equal(fs.readFileSync(paths.profile, 'utf8'), '[]');
    assert.equal(fs.readFileSync(paths.backup, 'utf8'), 'not-json');
});

test('结构损坏的主档（合法 JSON）也会回退备份', t => {
    const root = tempProject(t);
    apply(root, buy, 'gun:standard');
    apply(root, buy, 'part:mag-ext');
    const {paths} = profileFiles(root);
    fs.writeFileSync(paths.profile, JSON.stringify({version: 1, balance: 10}));
    const recovered = loadState(root);
    assert.equal(recovered.status, 'ok');
    assert.equal(recovered.source, 'backup');
    assert.equal(recovered.profile.items.length, 1);
    assert.equal(recovered.profile.items[0].kind, 'gun');
});

test('重置清空玩家档与旧备份，损坏后旧备份不会复活', t => {
    const root = tempProject(t);
    const gun = apply(root, buy, 'gun:standard').result;
    apply(root, equipGun, gun.itemId, 0);
    apply(root, buy, 'part:mag-ext');
    resetProfile(root);
    const afterReset = profileFiles(root);
    assert.equal(afterReset.main.balance, 100000);
    assert.deepEqual(afterReset.main.items, []);
    assert.deepEqual(afterReset.main.equipment, [null, null]);
    assert.deepEqual(afterReset.main.transactions, []);
    assert.deepEqual(afterReset.backup, afterReset.main);
    assert.deepEqual(afterReset.equipment, {version: 1, primary: [null, null]});

    fs.writeFileSync(afterReset.paths.profile, 'damaged');
    const recovered = loadState(root);
    assert.equal(recovered.status, 'ok');
    assert.equal(recovered.profile.items.length, 0);
    assert.equal(recovered.profile.balance, 100000);
    assert.deepEqual(recovered.profile.equipment, [null, null]);
    assert.equal(filesTexts(root).includes(gun.itemId), false);
});

function filesTexts(root) {
    const paths = playerPaths(root);
    return [paths.profile, paths.backup, paths.equipment].map(file => fs.readFileSync(file, 'utf8')).join('\n');
}

test('尺寸配置变化触发全库整理并更新尺寸签名', t => {
    const root = tempProject(t);
    const part = apply(root, buy, 'part:optic-scope').result;
    const gun = apply(root, buy, 'gun:standard').result;
    let state = loadState(root);
    const beforeSignature = state.profile.sizesSignature;
    assert.deepEqual(state.profile.items.find(item => item.id === part.itemId).location, {type: 'warehouse', page: 0, x: 0, y: 0});
    assert.deepEqual(state.profile.items.find(item => item.id === gun.itemId).location, {type: 'warehouse', page: 0, x: 1, y: 0});

    writeProjectJson(root, 'PlayerWorkbench/sizes.json', {version: 1, slots: {mag: [2, 1]}});
    state = loadState(root);
    assert.equal(state.status, 'ok');
    assert.notEqual(state.profile.sizesSignature, beforeSignature);
    assert.equal(state.profile.sizesSignature, state.catalog.sizesSignature);
    assert.deepEqual(state.profile.items.find(item => item.id === gun.itemId).location, {type: 'warehouse', page: 0, x: 0, y: 0});
    assert.deepEqual(state.profile.items.find(item => item.id === part.itemId).location, {type: 'warehouse', page: 0, x: 5, y: 0});
    assert.equal(layoutIsValid(state.profile, state.catalog), true);
    // The pre-sort main from before the size change is retained as backup.
    const backup = readJson(playerPaths(root).backup);
    assert.deepEqual(backup.items.find(item => item.id === gun.itemId).location, {type: 'warehouse', page: 0, x: 1, y: 0});
    assert.equal(layoutIsValid(state.profile, state.catalog), true);

    // A hand-edited overlap is also repaired by a full sort.
    const paths = playerPaths(root);
    const main = readJson(paths.profile);
    main.items.find(item => item.id === part.itemId).location = {type: 'warehouse', page: 0, x: 0, y: 0};
    fs.writeFileSync(paths.profile, JSON.stringify(main, null, 2));
    const repaired = loadState(root);
    assert.equal(repaired.status, 'ok');
    assert.equal(layoutIsValid(repaired.profile, repaired.catalog), true);
    assert.notDeepEqual(repaired.profile.items.find(item => item.id === part.itemId).location, {type: 'warehouse', page: 0, x: 0, y: 0});
});

test('配件定义消失后实例保留为待处理，改装、出售与装备同步跳过且不崩溃', t => {
    const root = tempProject(t);
    const gun = apply(root, buy, 'gun:standard').result;
    apply(root, equipGun, gun.itemId, 0);
    apply(root, buyAndInstall, gun.itemId, 'part:mag-ext');
    const active = defaultBalance();
    active.parts = active.parts.filter(part => part.id !== 'mag-ext');
    writeProjectJson(root, 'Saved/Balance/active.json', active);
    const state = loadState(root);
    assert.equal(state.status, 'ok');
    assert.match(state.warnings.join('\n'), /mag-ext/);
    assert.equal(state.profile.items.some(item => item.defId === 'part:mag-ext'), true);
    assert.equal(state.profile.items.find(item => item.defId === 'part:mag-ext').location.type, 'installed');
    assert.deepEqual(state.equipment.primary[0].equipped, []);
    assert.equal(state.equipment.primary[0].stats.mag, 30);
    const before = structuredClone(state.profile);
    assert.throws(() => installPart(state.profile, state.catalog, gun.itemId, 'part:muzzle-comp', {buy: true}), code('PENDING_PARTS'));
    assert.throws(() => uninstallPart(state.profile, state.catalog, gun.itemId, 'mag'), code('PENDING_PARTS'));
    assert.deepEqual(state.profile, before);
    // Equipping is still possible; the unknown extra stays attached to the gun.
    const unequipped = unequipGun(state.profile, state.catalog, 0);
    const warehouseBefore = structuredClone(unequipped.profile);
    assert.throws(() => sellBatch(unequipped.profile, state.catalog, [gun.itemId], 0), code('PENDING_PARTS'));
    assert.deepEqual(unequipped.profile, warehouseBefore);
    const equippedAgain = equipGun(unequipped.profile, state.catalog, gun.itemId, 0);
    assert.deepEqual(equippedAgain.profile.equipment, [gun.itemId, null]);
    assert.equal(equippedAgain.profile.items.find(item => item.defId === 'part:mag-ext').location.type, 'installed');
    assert.deepEqual(state.profile, before);
});

test('仓库中定义消失的配件不会被出售，实例保留', t => {
    const root = tempProject(t);
    const part = apply(root, buy, 'part:optic-scope').result;
    const active = defaultBalance();
    active.parts = active.parts.filter(candidate => candidate.id !== 'optic-scope');
    writeProjectJson(root, 'Saved/Balance/active.json', active);
    const state = loadState(root);
    assert.equal(state.status, 'ok');
    assert.match(state.warnings.join('\n'), /optic-scope/);
    const before = structuredClone(state.profile);
    assert.throws(() => sellBatch(state.profile, state.catalog, [part.itemId], 0), code('DEF_MISSING'));
    assert.deepEqual(state.profile, before);
    assert.equal(state.profile.items.length, 1);
});

test('无效的active调参配置稳定回退到默认配置并给出提示', t => {
    const root = tempProject(t, {active: {version: 999}});
    const state = loadState(root);
    assert.equal(state.status, 'ok');
    assert.equal(state.balance.source, 'default');
    assert.match(state.warnings.join('\n'), /回退/);
    assert.equal(state.catalog.balance.version, 4);
    // Repeated loads stay on the same fallback.
    const again = loadState(root);
    assert.equal(again.status, 'ok');
    assert.equal(again.balance.source, 'default');
});

test('buildConfig只读当前有效调参，sizes配置可逐件覆盖', t => {
    const root = tempProject(t);
    const config = buildConfig(root);
    assert.equal(config.balance.data.weapons.find(weapon => weapon.id === 'standard').base.damage, 32);
    writeProjectJson(root, 'PlayerWorkbench/sizes.json', {version: 1, parts: {'optic-scope': [3, 1]}});
    const next = buildConfig(root);
    const part = next.catalog.byId.get('part:optic-scope');
    assert.equal(part.w, 3);
    assert.equal(part.h, 1);
    const gun = next.catalog.byId.get('gun:standard');
    assert.equal(gun.w, 5);
    assert.equal(gun.h, 2);
});
