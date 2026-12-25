import test from 'node:test';
import assert from 'node:assert/strict';
import {blankParts, defaultCatalog, newProfile} from './helpers.mjs';
import {initialProfile, validateProfile} from '../lib/profile.mjs';
import {
    applyPlan,
    buy,
    buyAndInstall,
    deletePlan,
    equipGun,
    installPart,
    moveItem,
    renamePlan,
    savePlan,
    sellBatch,
    sellGun,
    sortStorage,
    toggleFavorite,
    unequipGun,
    uninstallPart
} from '../lib/domain.mjs';
import {layoutIsValid, maxWarehousePage, rectOf, rectsOverlap, warehouseItems} from '../lib/layout.mjs';
import {paginate} from '../public/format.mjs';

const catalog = defaultCatalog();

const code = expected => error => error.code === expected;
const findGun = profile => profile.items.find(item => item.kind === 'gun');
const installedIds = (profile, gunId) => profile.items.find(item => item.id === gunId).equipped;
const warehouseIds = profile => warehouseItems(profile).map(item => item.id);

test('初始空档、金币与默认五套方案', () => {
    const profile = validateProfile(initialProfile(catalog));
    assert.equal(profile.balance, 100000);
    assert.deepEqual(profile.items, []);
    assert.deepEqual(profile.equipment, [null, null]);
    assert.deepEqual(profile.favorites, []);
    assert.deepEqual(profile.transactions, []);
    assert.equal(profile.version, 1);
    for (const gun of catalog.guns) {
        const plans = profile.plans[gun.gunId];
        assert.equal(plans.length, 5);
        assert.deepEqual(plans.map(plan => plan.name), ['方案1', '方案2', '方案3', '方案4', '方案5']);
        for (const plan of plans) {
            assert.deepEqual(plan.parts, blankParts());
        }
    }
});

test('连续购买产生两个独立实例并逐笔扣款记账', () => {
    let profile = newProfile();
    const first = buy(profile, catalog, 'gun:standard');
    profile = first.profile;
    const second = buy(profile, catalog, 'gun:standard');
    profile = second.profile;
    assert.notEqual(first.result.itemId, second.result.itemId);
    assert.equal(profile.items.length, 2);
    assert.equal(profile.balance, 99998);
    assert.equal(profile.transactions.length, 2);
    for (const item of profile.items) {
        assert.equal(item.kind, 'gun');
        assert.deepEqual(item.equipped, []);
        assert.equal(item.location.type, 'warehouse');
    }
    for (const record of profile.transactions) {
        assert.equal(record.type, 'buy');
        assert.equal(record.name, '标准步枪');
        assert.equal(record.quantity, 1);
        assert.equal(record.gold, -1);
        assert.ok(!Number.isNaN(Date.parse(record.time)));
    }
    validateProfile(profile);
});

test('金币不足与未知定义不改变存档', () => {
    const profile = newProfile();
    profile.balance = 0;
    const before = structuredClone(profile);
    assert.throws(() => buy(profile, catalog, 'gun:standard'), code('INSUFFICIENT_FUNDS'));
    assert.throws(() => buy(profile, catalog, 'part:does-not-exist'), code('DEF_MISSING'));
    assert.deepEqual(profile, before);
});

test('入库自动找位，满页后自动增页', () => {
    let profile = newProfile();
    for (let index = 0; index < 5; index++) {
        profile = buy(profile, catalog, 'gun:standard').profile;
    }
    const guns = profile.items.filter(item => item.kind === 'gun');
    assert.deepEqual(guns.map(gun => [gun.location.page, gun.location.x, gun.location.y]),
        [[0, 0, 0], [0, 5, 0], [0, 0, 2], [0, 5, 2], [1, 0, 0]]);
    assert.equal(layoutIsValid(profile, catalog), true);
    const part = buy(profile, catalog, 'part:optic-scope');
    assert.deepEqual(part.result.location, {type: 'warehouse', page: 0, x: 0, y: 4});
});

test('拖拽到空位、跨页与新页，失败时布局完全不变', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'part:barrel-stub');
    profile = result.profile;
    const barrelId = result.result.itemId;
    result = buy(profile, catalog, 'part:optic-scope');
    profile = result.profile;
    const opticId = result.result.itemId;
    result = buy(profile, catalog, 'part:muzzle-comp');
    profile = result.profile;
    const muzzleId = result.result.itemId;
    profile = moveItem(profile, catalog, opticId, {page: 0, x: 9, y: 0}).profile;
    assert.equal(profile.items.find(item => item.id === opticId).location.x, 9);
    const before = structuredClone(profile);
    assert.throws(() => moveItem(profile, catalog, barrelId, {page: 0, x: 8, y: 0}), code('SWAP_FAILED'));
    assert.deepEqual(profile, before);
    assert.equal(profile.items.find(item => item.id === muzzleId).location.x, 3);
    assert.equal(profile.items.find(item => item.id === barrelId).location.x, 0);
    assert.equal(profile.items.find(item => item.id === opticId).location.x, 9);

    // Cross-page drop creates the next page, then returns to page 0.
    let crossed = moveItem(profile, catalog, muzzleId, {page: 1, x: 2, y: 2});
    assert.equal(crossed.profile.items.find(item => item.id === muzzleId).location.page, 1);
    crossed = moveItem(crossed.profile, catalog, muzzleId, {page: 0, x: 3, y: 3});
    assert.equal(crossed.profile.items.find(item => item.id === muzzleId).location.page, 0);
});

test('占位拖放双方成功换位，不变动第三件', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'part:barrel-stub');
    profile = result.profile;
    const barrelId = result.result.itemId;
    result = buy(profile, catalog, 'part:optic-scope');
    profile = result.profile;
    const opticId = result.result.itemId;
    result = buy(profile, catalog, 'part:muzzle-comp');
    profile = result.profile;
    const muzzleId = result.result.itemId;
    profile = moveItem(profile, catalog, muzzleId, {page: 0, x: 9, y: 4}).profile;
    profile = moveItem(profile, catalog, barrelId, {page: 0, x: 0, y: 2}).profile;
    profile = moveItem(profile, catalog, opticId, {page: 0, x: 3, y: 2}).profile;
    const muzzleBefore = profile.items.find(item => item.id === muzzleId).location;
    const swapped = moveItem(profile, catalog, opticId, {page: 0, x: 0, y: 2});
    assert.equal(swapped.result.swappedWith, barrelId);
    profile = swapped.profile;
    assert.deepEqual(profile.items.find(item => item.id === barrelId).location, {type: 'warehouse', page: 0, x: 3, y: 2});
    assert.deepEqual(profile.items.find(item => item.id === opticId).location, {type: 'warehouse', page: 0, x: 0, y: 2});
    assert.deepEqual(profile.items.find(item => item.id === muzzleId).location, muzzleBefore);
});

test('一键整理：枪优先、配件按槽位、同型号集中并移除空页', () => {
    let profile = newProfile();
    profile = buy(profile, catalog, 'part:mag-ext').profile;
    profile = buy(profile, catalog, 'gun:standard').profile;
    profile = buy(profile, catalog, 'part:optic-scope').profile;
    profile = buy(profile, catalog, 'part:grip-vertical').profile;
    profile = buy(profile, catalog, 'part:grip-vertical').profile;
    const ids = profile.items.map(item => item.id);
    // Push everything onto a second page and leave page 0 empty before sorting.
    const placements = {
        [profile.items.find(item => item.kind === 'gun').id]: [5, 3],
        [profile.items.filter(item => item.kind === 'part')[0].id]: [0, 0],
        [profile.items.filter(item => item.kind === 'part')[1].id]: [1, 0],
        [profile.items.filter(item => item.kind === 'part')[2].id]: [2, 0],
        [profile.items.filter(item => item.kind === 'part')[3].id]: [3, 0]
    };
    for (const [id, [x, y]] of Object.entries(placements)) {
        profile = moveItem(profile, catalog, id, {page: 1, x, y}).profile;
    }
    assert.equal(maxWarehousePage(profile), 1);
    profile = sortStorage(profile, catalog).profile;
    assert.equal(maxWarehousePage(profile), 0);
    const gun = findGun(profile);
    assert.deepEqual(gun.location, {type: 'warehouse', page: 0, x: 0, y: 0});
    const parts = profile.items.filter(item => item.kind === 'part');
    // Slot order is body, muzzle, barrel, grip, rearGrip, stock, mag, optic.
    const grips = parts.filter(item => item.defId === 'part:grip-vertical');
    const mag = parts.find(item => item.defId === 'part:mag-ext');
    const optic = parts.find(item => item.defId === 'part:optic-scope');
    assert.deepEqual(new Set(grips.map(item => [item.location.x, item.location.y].join(','))), new Set(['5,0', '6,0']));
    assert.deepEqual([mag.location.x, mag.location.y], [7, 0]);
    assert.deepEqual([optic.location.x, optic.location.y], [8, 0]);
    assert.equal(layoutIsValid(profile, catalog), true);
    assert.deepEqual(new Set(ids), new Set(profile.items.map(item => item.id)));
    validateProfile(profile);
});

test('两把同型号枪各存自己的安装配件，换枪时整枪带回仓库', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunOne = result.result.itemId;
    result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunTwo = result.result.itemId;
    profile = equipGun(profile, catalog, gunOne, 0).profile;
    result = buyAndInstall(profile, catalog, gunOne, 'part:mag-ext');
    profile = result.profile;
    const magOne = result.result.partId;
    profile = equipGun(profile, catalog, gunTwo, 1).profile;
    result = buyAndInstall(profile, catalog, gunTwo, 'part:stock-tactical');
    profile = result.profile;
    const stockTwo = result.result.partId;
    assert.deepEqual(installedIds(profile, gunOne), [magOne]);
    assert.deepEqual(installedIds(profile, gunTwo), [stockTwo]);
    assert.deepEqual(profile.equipment, [gunOne, gunTwo]);
    assert.equal(warehouseItems(profile).length, 0);

    result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunThree = result.result.itemId;
    const equipped = equipGun(profile, catalog, gunThree, 0);
    profile = equipped.profile;
    assert.equal(equipped.result.returnedGunId, gunOne);
    assert.deepEqual(profile.equipment, [gunThree, gunTwo]);
    const returned = profile.items.find(item => item.id === gunOne);
    assert.equal(returned.location.type, 'warehouse');
    assert.deepEqual(returned.equipped, [magOne]);
    assert.equal(profile.items.find(item => item.id === magOne).location.type, 'installed');
    validateProfile(profile);

    // Moving the same gun to the other slot clears its old slot and returns the
    // previous owner of the target slot to storage.
    const moved = equipGun(profile, catalog, gunThree, 1);
    profile = moved.profile;
    assert.equal(moved.result.returnedGunId, gunTwo);
    assert.deepEqual(profile.equipment, [null, gunThree]);
    assert.equal(profile.items.find(item => item.id === gunTwo).location.type, 'warehouse');
    const emptied = unequipGun(profile, catalog, 1);
    profile = emptied.profile;
    assert.deepEqual(profile.equipment, [null, null]);
    assert.equal(profile.items.find(item => item.id === gunThree).location.type, 'warehouse');
    assert.deepEqual(profile.items.find(item => item.id === stockTwo).location.type, 'installed');
    validateProfile(profile);
});

test('安装、替换与卸下：替换件回仓，卸下不扣款', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = buy(profile, catalog, 'part:stock-light').profile;
    profile = buy(profile, catalog, 'part:stock-tactical').profile;
    const balance = profile.balance;
    const transactions = profile.transactions.length;
    const lightId = profile.items.find(item => item.defId === 'part:stock-light').id;
    result = installPart(profile, catalog, gunId, 'part:stock-light');
    profile = result.profile;
    assert.equal(profile.balance, balance);
    assert.equal(profile.transactions.length, transactions);
    assert.deepEqual(installedIds(profile, gunId), [lightId]);
    const tacticalId = profile.items.find(item => item.defId === 'part:stock-tactical').id;
    result = installPart(profile, catalog, gunId, 'part:stock-tactical');
    profile = result.profile;
    assert.deepEqual(installedIds(profile, gunId), [tacticalId]);
    const replaced = profile.items.find(item => item.id === lightId);
    assert.equal(replaced.location.type, 'warehouse');
    assert.equal(profile.balance, balance);
    result = uninstallPart(profile, catalog, gunId, 'stock');
    profile = result.profile;
    assert.equal(result.result.changed, true);
    assert.deepEqual(installedIds(profile, gunId), []);
    assert.equal(profile.items.find(item => item.id === tacticalId).location.type, 'warehouse');
    assert.equal(profile.balance, balance);
    validateProfile(profile);
    assert.equal(layoutIsValid(profile, catalog), true);
});

test('其他枪已用的配件不能直接转移', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunOne = result.result.itemId;
    result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunTwo = result.result.itemId;
    result = buyAndInstall(profile, catalog, gunOne, 'part:mag-ext');
    profile = result.profile;
    const magId = result.result.partId;
    assert.throws(() => installPart(profile, catalog, gunTwo, 'part:mag-ext'), code('NO_IDLE_PART'));
    const before = structuredClone(profile);
    assert.throws(() => installPart(profile, catalog, gunTwo, 'part:mag-ext', {partId: magId}), code('NOT_IDLE'));
    assert.deepEqual(profile, before);
});

test('购买并安装直接扣款安装，兼容性失败不扣钱', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    const balance = profile.balance;
    result = buyAndInstall(profile, catalog, gunId, 'part:mag-ext');
    profile = result.profile;
    assert.equal(profile.balance, balance - 1);
    assert.equal(profile.transactions[0].type, 'buy');
    assert.equal(profile.transactions[0].gold, -1);
    const installed = profile.items.find(item => item.id === result.result.partId);
    assert.equal(installed.location.type, 'installed');
    assert.equal(profile.items.filter(item => item.defId === 'part:mag-ext' && item.location.type === 'warehouse').length, 0);

    const before = structuredClone(profile);
    assert.throws(() => buyAndInstall(profile, catalog, gunId, 'part:body-advanced-sks'), code('INCOMPATIBLE'));
    assert.deepEqual(profile, before);
});

test('SKS 先进枪身与长枪管规则、弹匣固定、卸下联动回仓', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:sks');
    profile = result.profile;
    const sksId = result.result.itemId;
    profile = buy(profile, catalog, 'part:barrel-long-sks').profile;
    profile = buy(profile, catalog, 'part:body-advanced-sks').profile;
    profile = buy(profile, catalog, 'part:mag-ext').profile;
    const barrelId = profile.items.find(item => item.defId === 'part:barrel-long-sks').id;
    const bodyId = profile.items.find(item => item.defId === 'part:body-advanced-sks').id;
    const before = structuredClone(profile);
    assert.throws(() => installPart(profile, catalog, sksId, 'part:barrel-long-sks'), code('INCOMPATIBLE'));
    assert.deepEqual(profile, before);
    result = installPart(profile, catalog, sksId, 'part:body-advanced-sks');
    profile = result.profile;
    result = installPart(profile, catalog, sksId, 'part:barrel-long-sks');
    profile = result.profile;
    assert.deepEqual(new Set(installedIds(profile, sksId)), new Set([bodyId, barrelId]));
    const stillBefore = structuredClone(profile);
    assert.throws(() => installPart(profile, catalog, sksId, 'part:mag-ext'), code('INCOMPATIBLE'));
    assert.deepEqual(profile, stillBefore);
    result = uninstallPart(profile, catalog, sksId, 'body');
    profile = result.profile;
    assert.deepEqual(installedIds(profile, sksId), []);
    assert.equal(profile.items.find(item => item.id === bodyId).location.type, 'warehouse');
    assert.equal(profile.items.find(item => item.id === barrelId).location.type, 'warehouse');
    assert.equal(profile.items.find(item => item.defId === 'part:mag-ext').location.type, 'warehouse');
    validateProfile(profile);
    assert.equal(layoutIsValid(profile, catalog), true);
});

test('单枪只卖部分额外配件时其余配件保持安装', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    for (const defId of ['part:mag-ext', 'part:muzzle-comp', 'part:grip-vertical']) {
        profile = buyAndInstall(profile, catalog, gunId, defId).profile;
    }
    const equipped = installedIds(profile, gunId);
    assert.equal(equipped.length, 3);
    const soldPartId = equipped[0];
    const balance = profile.balance;
    result = sellGun(profile, catalog, gunId, {includeGun: false, partIds: [soldPartId]});
    profile = result.profile;
    assert.equal(result.result.gunCount, 0);
    assert.equal(result.result.partCount, 1);
    assert.equal(result.result.gold, 1);
    assert.equal(profile.balance, balance + 1);
    assert.ok(!profile.items.some(item => item.id === soldPartId));
    const gun = profile.items.find(item => item.id === gunId);
    assert.equal(gun.location.type, 'warehouse');
    assert.deepEqual(new Set(gun.equipped), new Set(equipped.slice(1)));
    assert.equal(gun.equipped.every(id => profile.items.find(item => item.id === id).location.type === 'installed'), true);
    assert.equal(profile.transactions[0].type, 'sell');
    assert.equal(profile.transactions[0].gold, 1);
    validateProfile(profile);
});

test('卖出枪本体时未选中的额外配件退回仓库，不丢失', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    for (const defId of ['part:mag-ext', 'part:muzzle-comp', 'part:grip-vertical']) {
        profile = buyAndInstall(profile, catalog, gunId, defId).profile;
    }
    const equipped = installedIds(profile, gunId);
    const soldPartId = equipped[1];
    const keptFirst = equipped[0];
    const keptSecond = equipped[2];
    const balance = profile.balance;
    result = sellGun(profile, catalog, gunId, {includeGun: true, partIds: [soldPartId]});
    profile = result.profile;
    assert.equal(result.result.gunCount, 1);
    assert.equal(result.result.partCount, 1);
    assert.equal(result.result.gold, 2);
    assert.equal(result.result.pieceCount, 2);
    assert.equal(profile.balance, balance + 2);
    assert.ok(!profile.items.some(item => item.id === gunId));
    assert.ok(!profile.items.some(item => item.id === soldPartId));
    for (const id of [keptFirst, keptSecond]) {
        const part = profile.items.find(item => item.id === id);
        assert.equal(part.location.type, 'warehouse');
    }
    assert.equal(layoutIsValid(profile, catalog), true);
    validateProfile(profile);
});

test('整枪批售：一枪三配件收入 4 金币、四条记录', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    for (const defId of ['part:mag-ext', 'part:muzzle-comp', 'part:grip-vertical']) {
        profile = buyAndInstall(profile, catalog, gunId, defId).profile;
    }
    const buyRecords = profile.transactions.length;
    const balance = profile.balance;
    result = sellBatch(profile, catalog, [gunId], 0);
    profile = result.profile;
    assert.equal(result.result.gunCount, 1);
    assert.equal(result.result.partCount, 3);
    assert.equal(result.result.pieceCount, 4);
    assert.equal(result.result.gold, 4);
    assert.equal(profile.balance, balance + 4);
    assert.deepEqual(profile.items, []);
    assert.equal(profile.transactions.length, buyRecords + 4);
    const newest = profile.transactions.slice(0, 4);
    assert.equal(newest.every(record => record.type === 'sell' && record.quantity === 1 && record.gold === 1), true);
    assert.deepEqual(new Set(newest.map(record => record.name)), new Set(['标准步枪', '扩容弹匣', '制退器', '垂直握把']));
    validateProfile(profile);
});

test('批量出售仅限当前页，已装备枪械与空选择失败不记账', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = buyAndInstall(profile, catalog, gunId, 'part:mag-ext').profile;
    profile = buyAndInstall(profile, catalog, gunId, 'part:optic-37').profile;
    const before = structuredClone(profile);
    assert.throws(() => sellBatch(profile, catalog, [gunId], 1), code('PAGE_MISMATCH'));
    assert.throws(() => sellBatch(profile, catalog, [], 0), code('EMPTY_SALE'));
    assert.throws(() => sellGun(profile, catalog, gunId, {includeGun: false, partIds: []}), code('EMPTY_SALE'));
    assert.deepEqual(profile, before);

    profile = equipGun(profile, catalog, gunId, 0).profile;
    const equippedBefore = structuredClone(profile);
    assert.throws(() => sellBatch(profile, catalog, [gunId], 0), code('EQUIPPED_GUN'));
    assert.throws(() => sellGun(profile, catalog, gunId, {includeGun: true}), code('EQUIPPED_GUN'));
    assert.deepEqual(profile, equippedBefore);
});

test('批量出售可以混入仓库配件，枪仍自动带齐已安装配件', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = buyAndInstall(profile, catalog, gunId, 'part:mag-ext').profile;
    result = buy(profile, catalog, 'part:optic-scope');
    profile = result.profile;
    const loosePartId = result.result.itemId;
    const balance = profile.balance;
    result = sellBatch(profile, catalog, [gunId, loosePartId], 0);
    profile = result.profile;
    assert.equal(result.result.gunCount, 1);
    assert.equal(result.result.partCount, 2);
    assert.equal(result.result.pieceCount, 3);
    assert.equal(profile.balance, balance + 3);
    assert.deepEqual(profile.items, []);
});

test('已安装配件不能单独出现在批量清单中', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    result = buyAndInstall(profile, catalog, gunId, 'part:mag-ext');
    profile = result.profile;
    const installedId = result.result.partId;
    const before = structuredClone(profile);
    assert.throws(() => sellBatch(profile, catalog, [installedId], 0), code('NOT_IN_WAREHOUSE'));
    assert.deepEqual(profile, before);
});

test('交易记录保留最新 100 条并按 20 条分页', () => {
    let profile = newProfile();
    profile = buy(profile, catalog, 'gun:standard').profile;
    for (let index = 0; index < 100; index++) {
        profile = buy(profile, catalog, 'gun:heavy').profile;
    }
    assert.equal(profile.transactions.length, 100);
    assert.equal(profile.transactions.some(record => record.name === '标准步枪'), false);
    assert.equal(profile.transactions.every(record => record.name === '重型步枪' && record.type === 'buy' && record.gold === -1), true);
    assert.equal(profile.balance, 100000 - 101);
    const firstPage = paginate(profile.transactions, 0, 20);
    assert.equal(firstPage.pages, 5);
    assert.equal(firstPage.items.length, 20);
    const lastPage = paginate(profile.transactions, 4, 20);
    assert.equal(lastPage.items.length, 20);
    const clamped = paginate(profile.transactions, 99, 20);
    assert.equal(clamped.page, 4);
    assert.equal(clamped.items.length, 20);
});

test('收藏切换、未知定义收藏失败', () => {
    let profile = newProfile();
    const on = toggleFavorite(profile, catalog, 'gun:standard');
    profile = on.profile;
    assert.equal(on.result.favorite, true);
    assert.deepEqual(profile.favorites, ['gun:standard']);
    const off = toggleFavorite(profile, catalog, 'gun:standard');
    profile = off.profile;
    assert.equal(off.result.favorite, false);
    assert.deepEqual(profile.favorites, []);
    assert.throws(() => toggleFavorite(profile, catalog, 'part:missing'), code('DEF_MISSING'));
});

test('五套方案保存、覆盖、重命名与清除', () => {
    let profile = newProfile();
    const parts = {...blankParts(), mag: 'part:mag-ext', optic: 'part:optic-37'};
    profile = savePlan(profile, catalog, 'standard', 0, parts).profile;
    assert.deepEqual(profile.plans.standard[0].parts, parts);
    assert.equal(profile.plans.standard[0].name, '方案1');
    assert.equal(profile.plans.standard.length, 5);
    const overwrite = {...blankParts(), muzzle: 'part:muzzle-comp'};
    profile = savePlan(profile, catalog, 'standard', 0, overwrite).profile;
    assert.deepEqual(profile.plans.standard[0].parts, overwrite);
    assert.equal(profile.plans.standard.length, 5);
    profile = renamePlan(profile, catalog, 'standard', 0, '  近战方案  ').profile;
    assert.equal(profile.plans.standard[0].name, '近战方案');
    const before = structuredClone(profile);
    assert.throws(() => renamePlan(profile, catalog, 'standard', 0, ''), code('INVALID_NAME'));
    assert.throws(() => renamePlan(profile, catalog, 'standard', 0, '1234567890123'), code('INVALID_NAME'));
    assert.throws(() => savePlan(profile, catalog, 'standard', 5, parts), code('BAD_PLAN_INDEX'));
    assert.deepEqual(profile, before);
    const cleared = deletePlan(profile, catalog, 'standard', 0);
    profile = cleared.profile;
    assert.equal(profile.plans.standard.length, 5);
    assert.equal(profile.plans.standard[0].name, '方案1');
    assert.deepEqual(profile.plans.standard[0].parts, blankParts());
    validateProfile(profile);
});

test('方案只接受槽位匹配且适用于枪型的配件，允许暂缺前置件', () => {
    let profile = newProfile();
    const before = structuredClone(profile);
    assert.throws(() => savePlan(profile, catalog, 'standard', 0, {...blankParts(), mag: 'part:optic-37'}), code('SLOT_MISMATCH'));
    assert.throws(() => savePlan(profile, catalog, 'standard', 0, {...blankParts(), body: 'part:body-advanced-sks'}), code('INCOMPATIBLE'));
    assert.throws(() => savePlan(profile, catalog, 'standard', 0, {...blankParts(), mag: 'part:missing'}), code('DEF_MISSING'));
    assert.deepEqual(profile, before);
    const saved = savePlan(profile, catalog, 'sks', 1, {...blankParts(), barrel: 'part:barrel-long-sks'});
    profile = saved.profile;
    assert.equal(profile.plans.sks[1].parts.barrel, 'part:barrel-long-sks');
    assert.equal(profile.plans.sks[1].parts.body, null);
});

test('应用方案使用已安装与闲置件，缺件一键购齐并整套替换', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    result = buyAndInstall(profile, catalog, gunId, 'part:mag-ext');
    profile = result.profile;
    const magId = result.result.partId;
    result = buyAndInstall(profile, catalog, gunId, 'part:stock-light');
    profile = result.profile;
    const stockId = result.result.partId;
    profile = savePlan(profile, catalog, 'standard', 2, {...blankParts(), mag: 'part:mag-ext', optic: 'part:optic-37'}).profile;
    const balance = profile.balance;
    result = applyPlan(profile, catalog, gunId, 2);
    profile = result.profile;
    assert.equal(result.result.purchased, 1);
    assert.equal(result.result.cost, 1);
    assert.equal(result.result.balance, balance - 1);
    assert.equal(profile.balance, balance - 1);
    const gun = profile.items.find(item => item.id === gunId);
    assert.equal(gun.equipped.includes(magId), true);
    assert.equal(gun.equipped.length, 2);
    const optic = profile.items.find(item => item.defId === 'part:optic-37');
    assert.equal(optic.location.type, 'installed');
    assert.equal(profile.items.find(item => item.id === stockId).location.type, 'warehouse');
    assert.equal(profile.plans.standard[2].parts.optic, 'part:optic-37');
    assert.equal(profile.transactions[0].type, 'buy');
    assert.equal(profile.transactions[0].name, '3–7 倍光学瞄准镜');
    validateProfile(profile);
    assert.equal(layoutIsValid(profile, catalog), true);
});

test('应用方案优先使用仓库闲置件，不重复购买', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    result = buy(profile, catalog, 'part:mag-ext');
    profile = result.profile;
    const idleId = result.result.itemId;
    profile = savePlan(profile, catalog, 'standard', 0, {...blankParts(), mag: 'part:mag-ext'}).profile;
    const balance = profile.balance;
    result = applyPlan(profile, catalog, gunId, 0);
    profile = result.profile;
    assert.equal(result.result.purchased, 0);
    assert.equal(result.result.cost, 0);
    assert.equal(profile.balance, balance);
    assert.deepEqual(installedIds(profile, gunId), [idleId]);
    assert.equal(profile.items.find(item => item.id === idleId).location.type, 'installed');
});

test('应用方案失败不改金币、库存、记录或安装，余额不足报告差额', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = savePlan(profile, catalog, 'standard', 0, {...blankParts(), mag: 'part:mag-ext', optic: 'part:optic-37'}).profile;
    profile.balance = 1;
    const before = structuredClone(profile);
    assert.throws(() => applyPlan(profile, catalog, gunId, 0), error => {
        assert.equal(error.code, 'INSUFFICIENT_FUNDS');
        assert.equal(error.deficit, 1);
        return true;
    });
    assert.deepEqual(profile, before);

    // Incompatible SKS dependency fails before any purchase.
    let sks = newProfile();
    result = buy(sks, catalog, 'gun:sks');
    sks = result.profile;
    const sksId = result.result.itemId;
    sks = savePlan(sks, catalog, 'sks', 0, {...blankParts(), barrel: 'part:barrel-long-sks'}).profile;
    const sksBefore = structuredClone(sks);
    assert.throws(() => applyPlan(sks, catalog, sksId, 0), code('INCOMPATIBLE'));
    assert.deepEqual(sks, sksBefore);
});

test('应用方案不挪用其他枪已安装的配件，并优先保留当前枪上的同型件', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunOne = result.result.itemId;
    result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunTwo = result.result.itemId;
    result = buyAndInstall(profile, catalog, gunOne, 'part:optic-37');
    profile = result.profile;
    const opticsOnOne = result.result.partId;
    profile = savePlan(profile, catalog, 'standard', 0, {...blankParts(), optic: 'part:optic-37'}).profile;
    const balance = profile.balance;
    result = applyPlan(profile, catalog, gunTwo, 0);
    profile = result.profile;
    assert.equal(result.result.purchased, 1);
    assert.equal(profile.balance, balance - 1);
    assert.deepEqual(installedIds(profile, gunOne), [opticsOnOne]);
    assert.equal(profile.items.find(item => item.id === opticsOnOne).location.type, 'installed');
    assert.equal(profile.items.filter(item => item.defId === 'part:optic-37').length, 2);
    const gunTwoOptic = installedIds(profile, gunTwo)[0];
    assert.notEqual(gunTwoOptic, opticsOnOne);
});

test('应用整套 SKS 方案：购买先进枪身、长枪管并安装', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:sks');
    profile = result.profile;
    const sksId = result.result.itemId;
    profile = savePlan(profile, catalog, 'sks', 0, {
        ...blankParts(),
        body: 'part:body-advanced-sks',
        barrel: 'part:barrel-long-sks',
        optic: 'part:optic-37'
    }).profile;
    const balance = profile.balance;
    result = applyPlan(profile, catalog, sksId, 0);
    profile = result.profile;
    assert.equal(result.result.purchased, 3);
    assert.equal(result.result.cost, 3);
    assert.equal(profile.balance, balance - 3);
    assert.equal(installedIds(profile, sksId).length, 3);
    assert.equal(profile.transactions.slice(0, 3).every(record => record.type === 'buy'), true);
    validateProfile(profile);
});

test('保存方案可按名称一起写入，名称非法时不改动方案组合', () => {
    let profile = newProfile();
    const parts = {...blankParts(), mag: 'part:mag-ext'};
    const saved = savePlan(profile, catalog, 'standard', 2, parts, '  弓步方案  ');
    profile = saved.profile;
    assert.equal(saved.result.plan.name, '弓步方案');
    assert.equal(profile.plans.standard[2].name, '弓步方案');
    assert.deepEqual(profile.plans.standard[2].parts, parts);
    const before = structuredClone(profile);
    assert.throws(() => savePlan(profile, catalog, 'standard', 2, parts, ''), code('INVALID_NAME'));
    assert.throws(() => savePlan(profile, catalog, 'standard', 2, parts, '1234567890123'), code('INVALID_NAME'));
    assert.deepEqual(profile, before);
});

test('空方案（含旧名称）不可应用、重命名或删除', () => {
    let profile = newProfile();
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = savePlan(profile, catalog, 'standard', 0, blankParts(), '旧名字').profile;
    const before = structuredClone(profile);
    assert.throws(() => applyPlan(profile, catalog, gunId, 0), code('EMPTY_PLAN'));
    assert.throws(() => renamePlan(profile, catalog, 'standard', 0, '新名字'), code('EMPTY_PLAN'));
    assert.throws(() => deletePlan(profile, catalog, 'standard', 0), code('EMPTY_PLAN'));
    assert.deepEqual(profile, before);
});
