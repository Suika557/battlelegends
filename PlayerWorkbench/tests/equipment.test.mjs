import test from 'node:test';
import assert from 'node:assert/strict';
import {defaultCatalog, newProfile} from './helpers.mjs';
import {buildEquipment, roundSeconds} from '../lib/equipment.mjs';
import {buy, equipGun, installPart, savePlan, applyPlan} from '../lib/domain.mjs';
import {keys} from '../lib/model.mjs';

const catalog = defaultCatalog();

function equipGunWithParts(catalog, gunDefId, partDefIds) {
    let profile = newProfile(catalog);
    let result = buy(profile, catalog, gunDefId);
    profile = result.profile;
    const gunId = result.result.itemId;
    profile = equipGun(profile, catalog, gunId, 0).profile;
    for (const defId of partDefIds) {
        result = installPart(profile, catalog, gunId, defId, {buy: true});
        profile = result.profile;
    }
    return {profile, gunId};
}

test('空装备输出固定两项 null', () => {
    const profile = newProfile(catalog);
    assert.deepEqual(buildEquipment(profile, catalog), {version: 1, primary: [null, null]});
});

test('标准步枪：字段、秒换算、备弹与visuals只收集visual标记', () => {
    const {profile, gunId} = equipGunWithParts(catalog, 'gun:standard',
        ['part:mag-ext', 'part:optic-37', 'part:grip-vertical']);
    const equipment = buildEquipment(profile, catalog);
    assert.deepEqual(Object.keys(equipment), ['version', 'primary']);
    assert.equal(equipment.primary.length, 2);
    assert.equal(equipment.primary[1], null);
    const entry = equipment.primary[0];
    assert.deepEqual(Object.keys(entry), ['instance', 'weapon', 'name', 'equipped', 'visuals', 'stats']);
    assert.equal(entry.instance, gunId);
    assert.equal(entry.weapon, 'standard');
    assert.equal(entry.name, '标准步枪');
    assert.deepEqual(entry.equipped, ['mag-ext', 'optic-37', 'grip-vertical']);
    assert.deepEqual(entry.visuals, ['Zoom37', 'Vertical']);
    assert.deepEqual(Object.keys(entry.stats), keys);
    assert.equal(entry.stats.damage, 32);
    assert.equal(entry.stats.head, 60);
    assert.equal(entry.stats.mag, 39);
    assert.equal(entry.stats.reserve, 90);
    assert.equal(entry.stats.interval, 0.068182);
    assert.equal(entry.stats.reload, 1.848);
    assert.equal(entry.stats.ads, 0.224);
    assert.equal(entry.stats.runToFireDelay, 0.12);
    assert.equal(entry.stats.kick, 0.792);
    assert.equal(entry.stats.aimKick, 0.504);
    assert.equal(entry.stats.yaw, 0.12);
    assert.equal(entry.stats.speed, 380);
    assert.equal(entry.stats.aimSpeed, 213.75);
    assert.equal(entry.stats.aiInterval, 0.32);
    assert.equal(entry.stats.hipSpreadRecoveryDelay, 0.15);
    assert.equal(entry.stats.hipSpreadRecoverySpeed, 12);
    for (const key of ['interval', 'reload', 'ads', 'runToFireDelay', 'aiInterval', 'hipSpreadRecoveryDelay']) {
        assert.equal(entry.stats[key], roundSeconds(entry.stats[key] * 1000));
    }
});

test('SKS 先进枪身与长枪管后的备弹、弹匣与秒换算', () => {
    const {profile} = equipGunWithParts(catalog, 'gun:sks',
        ['part:body-advanced-sks', 'part:barrel-long-sks', 'part:optic-37']);
    const entry = buildEquipment(profile, catalog).primary[0];
    assert.equal(entry.weapon, 'sks');
    assert.deepEqual(entry.equipped, ['body-advanced-sks', 'barrel-long-sks', 'optic-37']);
    assert.deepEqual(entry.visuals, ['Advanced', 'Long', 'Zoom37']);
    assert.equal(entry.stats.mag, 20);
    assert.equal(entry.stats.reserve, 60);
    assert.equal(entry.stats.interval, 0.12);
    assert.equal(entry.stats.reload, 2.82);
    assert.equal(entry.stats.ads, 0.3584);
    assert.equal(entry.stats.runToFireDelay, 0.198);
    assert.equal(entry.stats.aimSpeed, 175);
    assert.equal(entry.stats.kick, 1);
    assert.equal(entry.stats.aimKick, 0.215);
    assert.equal(entry.stats.hipSpreadBase, 3);
    assert.equal(entry.stats.hipSpreadMax, 7);
    assert.equal(entry.stats.hipSpreadRecoveryDelay, 0.2);
});

test('同型号两把枪使用不同实例与各自已安装配件', () => {
    let profile = newProfile(catalog);
    let result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunOne = result.result.itemId;
    result = buy(profile, catalog, 'gun:standard');
    profile = result.profile;
    const gunTwo = result.result.itemId;
    profile = equipGun(profile, catalog, gunOne, 0).profile;
    result = installPart(profile, catalog, gunOne, 'part:mag-ext', {buy: true});
    profile = result.profile;
    const magId = result.result.partId;
    profile = equipGun(profile, catalog, gunTwo, 1).profile;
    result = installPart(profile, catalog, gunTwo, 'part:grip-vertical', {buy: true});
    profile = result.profile;
    const equipment = buildEquipment(profile, catalog);
    assert.equal(equipment.primary[0].instance, gunOne);
    assert.equal(equipment.primary[1].instance, gunTwo);
    assert.notEqual(equipment.primary[0].instance, equipment.primary[1].instance);
    assert.equal(equipment.primary[0].weapon, 'standard');
    assert.equal(equipment.primary[1].weapon, 'standard');
    assert.deepEqual(equipment.primary[0].equipped, ['mag-ext']);
    assert.deepEqual(equipment.primary[1].equipped, ['grip-vertical']);
    assert.ok(profile.items.find(item => item.id === magId));
    assert.equal(equipment.primary[1].stats.mag, 30);
    assert.equal(equipment.primary[0].stats.kick, 0.9);
});

test('仓库存放或未装备的枪不进入equipment输出', () => {
    let profile = newProfile(catalog);
    const result = buy(profile, catalog, 'gun:heavy');
    profile = result.profile;
    const equipment = buildEquipment(profile, catalog);
    assert.deepEqual(equipment.primary, [null, null]);
});

test('五个位置各占一个库存件，重复图案分别计入属性', () => {
    const ids = ['patchTop-xtm','patchLeft-kac','patchRight-kac','railLeft-bcm','railRight-railscales'];
    const {profile} = equipGunWithParts(catalog, 'gun:standard', ids.map(id => 'part:' + id));
    const entry = buildEquipment(profile, catalog).primary[0];
    assert.deepEqual(entry.equipped,ids);
    assert.equal(entry.stats.kick,.846);
    assert.equal(entry.stats.aimKick,.549);
    assert.equal(entry.stats.yaw,.116);
    assert.equal(entry.stats.ads,.196);
    assert.throws(() => equipGunWithParts(catalog,'gun:sks',['part:patchTop-xtm']));
});

test('弹箱、独立弹匣和栓动瞄具不跨枪型', () => {
    const build = (id, parts) => buildEquipment(equipGunWithParts(catalog,'gun:'+id,parts).profile,catalog).primary[0];
    assert.equal(build('m249',[]).stats.mag,200);
    assert.equal(build('m249',['part:mag-m249']).stats.mag,30);
    assert.equal(build('m249',['part:mag-m249']).stats.reload,2.6);
    assert.equal(build('awm',[]).stats.mag,5);
    assert.deepEqual(build('awm',[]).equipped,[]);
    assert.throws(() => build('m249',['part:mag-ext']));
    assert.throws(() => build('standard',['part:mag-m249']));
    assert.throws(() => build('heavy',['part:optic-8x']));
});

test('同型号双枪的贴片方案独立，拆装后复用已有库存', () => {
    const starter = equipGunWithParts(catalog,'gun:standard',['part:patchLeft-xtm']);
    const purchase = buy(starter.profile,catalog,'gun:standard');
    const second = purchase.result.itemId;
    let profile = equipGun(purchase.profile,catalog,second,1).profile;
    profile = savePlan(profile,catalog,'standard',0,{patchLeft:'part:patchLeft-xtm',patchRight:'part:patchRight-bcm'}).profile;
    profile = savePlan(profile,catalog,'standard',1,{railLeft:'part:railLeft-kac'}).profile;
    const first = applyPlan(profile,catalog,second,0);
    assert.equal(first.result.purchased,2);
    const swap = applyPlan(first.profile,catalog,second,1);
    const reapply = applyPlan(swap.profile,catalog,second,0);
    assert.equal(reapply.result.purchased,0);
    const [a,b] = buildEquipment(reapply.profile,catalog).primary;
    assert.deepEqual(a.equipped,['patchLeft-xtm']);
    assert.deepEqual(b.equipped,['patchLeft-xtm','patchRight-bcm']);
    assert.equal(a.stats.ads,.2);
    assert.equal(b.stats.ads,.196);
});
