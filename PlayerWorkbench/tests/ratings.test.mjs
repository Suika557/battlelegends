import test from 'node:test';
import assert from 'node:assert/strict';
import * as ratings from '../public/ratings.mjs';
import {defaultBalance} from './helpers.mjs';

const balance = defaultBalance();
const standard = balance.weapons.find(weapon => weapon.id === 'standard');
const sks = balance.weapons.find(weapon => weapon.id === 'sks');

test('四维基础评分在0到100之间且无配件时等于原厂', () => {
    for (const weapon of balance.weapons) {
        const build = ratings.scoreBuild(weapon.base, []);
        for (const dimension of ratings.DIMENSIONS) {
            const score = build.final[dimension.key];
            assert.ok(score >= 0 && score <= 100, `${weapon.id} ${dimension.key}`);
            assert.equal(score, build.base[dimension.key]);
            assert.equal(build.displayDelta[dimension.key], 0);
        }
    }
    const standardBuild = ratings.scoreBuild(standard.base, []);
    assert.equal(standardBuild.base.control, 70);
    assert.equal(standardBuild.base.stability, 71);
    assert.equal(standardBuild.base.handling, 49);
    assert.equal(standardBuild.base.hipfire, 60);
});

test('配件四维增减值只由配件修正决定，可跨枪共享并限制在100', () => {
    const muzzle = balance.parts.find(part => part.id === 'muzzle-comp');
    const deltas = ratings.partScoreDeltas(muzzle.mods);
    assert.deepEqual(deltas, {control: 11, stability: 8, handling: -2, hipfire: 0});
    const standardBuild = ratings.scoreBuild(standard.base, [muzzle]);
    const sksBuild = ratings.scoreBuild(sks.base, [muzzle]);
    assert.equal(standardBuild.final.control, standardBuild.base.control + 11);
    assert.equal(sksBuild.final.control, sksBuild.base.control + 11);
    const alreadyFull = ratings.scoreBuild({...standard.base, kick: 0, aimKick: 0, yaw: 0}, [muzzle]);
    assert.equal(alreadyFull.base.control, 100);
    assert.equal(alreadyFull.final.control, 100);
    assert.equal(alreadyFull.displayDelta.control, 0);
});

test('四维与百分比档位阈值', () => {
    assert.equal(ratings.scoreTier(0), 0);
    assert.equal(ratings.scoreTier(1), 1);
    assert.equal(ratings.scoreTier(3), 1);
    assert.equal(ratings.scoreTier(4), 2);
    assert.equal(ratings.scoreTier(6), 2);
    assert.equal(ratings.scoreTier(7), 3);
    assert.equal(ratings.scoreTier(-12), 3);
    assert.equal(ratings.percentTier(0), 0);
    assert.equal(ratings.percentTier(5), 1);
    assert.equal(ratings.percentTier(5.1), 2);
    assert.equal(ratings.percentTier(10), 2);
    assert.equal(ratings.percentTier(10.1), 3);
    assert.equal(ratings.isBeneficial('kick', -15), true);
    assert.equal(ratings.isBeneficial('kick', 15), false);
    assert.equal(ratings.isBeneficial('aimSpeed', 12), true);
    assert.equal(ratings.isBeneficial('ads', 5), false);
});

test('配件效果：四维用整数档位，其他属性用百分比档位', () => {
    const muzzle = balance.parts.find(part => part.id === 'muzzle-comp');
    const effects = ratings.partEffects(muzzle);
    assert.deepEqual(effects.scores.map(effect => [effect.key, effect.value, effect.tier, effect.good]),
        [['control', 11, 3, true], ['stability', 8, 3, true], ['handling', -2, 1, false]]);
    assert.deepEqual(effects.fields.map(effect => [effect.key, effect.value, effect.tier, effect.good]), [
        ['kick', -15, 3, true],
        ['aimKick', -15, 3, true],
        ['ads', 5, 1, false]
    ]);
    const empty = ratings.partEffects({mods: {}});
    assert.deepEqual(empty.scores, []);
    assert.deepEqual(empty.fields, []);
});

test('五页与 15 项细项，加屏息基础 20 秒', () => {
    assert.deepEqual(ratings.DETAIL_PAGES.map(page => page.title),
        ['基础伤害', '后坐力控制', '操控速度', '据枪稳定性', '腰射精度']);
    const rows = ratings.DETAIL_PAGES.flatMap(page => page.rows);
    assert.equal(rows.length, 15);
    assert.equal(ratings.BREATH_BASE_SECONDS, 20);
    assert.equal(ratings.breathSeconds([]), 20);
    assert.equal(ratings.breathSeconds([{mods: {}}]), 20);
    assert.equal(ratings.DETAIL_PAGES.find(page => page.id === 'stability').rows.every(row => row.placeholder !== undefined), true);
});

test('细项数值换算为秒并按收益/削弱着色', () => {
    const adsRow = ratings.DETAIL_PAGES.find(page => page.id === 'handling').rows.find(row => row.key === 'ads');
    const change = ratings.rowChange(adsRow, {ads: 200}, {ads: 224});
    assert.equal(change.before, 0.2);
    assert.equal(change.after, 0.224);
    assert.equal(change.changed, true);
    assert.equal(change.improved, false);
    const speedRow = ratings.DETAIL_PAGES.find(page => page.id === 'handling').rows.find(row => row.key === 'aimSpeed');
    const better = ratings.rowChange(speedRow, {aimSpeed: 200}, {aimSpeed: 220});
    assert.equal(better.improved, true);
    const placeholderRow = ratings.DETAIL_PAGES.find(page => page.id === 'stability').rows[0];
    assert.equal(ratings.rowValue(placeholderRow, {}), 0.4);
    assert.equal(ratings.rowChange(placeholderRow, {}, {}).changed, false);
});
