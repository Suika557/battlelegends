// Placeholder mapping from the existing Studio weapon fields to the player
// facing four-dimensional scores, 15 detail rows and breath-hold value.
// Replace the formulas / rows here when the formal attribute table arrives.
// The browser imports this module directly; it has no Node dependencies.

export const DIMENSIONS = [
    {key: 'control', label: '后坐力控制', hint: '按腰射/开镜垂直后坐力与水平后坐力上限占位计算'},
    {key: 'stability', label: '据枪稳定性', hint: '按后坐力与腰射散布占位计算'},
    {key: 'handling', label: '操控速度', hint: '按开镜时间、开镜移速、跑射延迟与换弹时间占位计算'},
    {key: 'hipfire', label: '腰射精度', hint: '按腰射基础/最大散布与恢复速度占位计算'}
];

export const BREATH_BASE_SECONDS = 20;

// better: 'high' means a larger Studio value is beneficial for the player.
export const FIELD_META = {
    damage: {label: '身体伤害', better: 'high'},
    head: {label: '头部伤害', better: 'high'},
    mag: {label: '弹匣容量', better: 'high'},
    reserve: {label: '备弹上限', better: 'high'},
    interval: {label: '射击间隔', better: 'low'},
    reload: {label: '换弹时间', better: 'low'},
    ads: {label: '开镜时间', better: 'low'},
    runToFireDelay: {label: '跑射延迟', better: 'low'},
    kick: {label: '腰射垂直后坐力', better: 'low'},
    aimKick: {label: '开镜垂直后坐力', better: 'low'},
    yaw: {label: '水平后坐力上限', better: 'low'},
    speed: {label: '常规移速', better: 'high'},
    aimSpeed: {label: '开镜移速', better: 'high'},
    aiInterval: {label: 'AI 最小射击间隔', better: 'low'},
    spread: {label: 'AI 散布半角', better: 'low'},
    falloffFirst: {label: '第一衰减距离', better: 'high'},
    falloffSecond: {label: '第二衰减距离', better: 'high'},
    retentionNear: {label: '近距离伤害保留', better: 'high'},
    retentionMid: {label: '中距离伤害保留', better: 'high'},
    retentionFar: {label: '远距离伤害保留', better: 'high'},
    hipSpreadBase: {label: '腰射基础散布半角', better: 'low'},
    hipSpreadPerShot: {label: '腰射单发增量', better: 'low'},
    hipSpreadMax: {label: '腰射最大散布半角', better: 'low'},
    hipSpreadRecoveryDelay: {label: '腰射恢复延迟', better: 'low'},
    hipSpreadRecoverySpeed: {label: '腰射恢复速度', better: 'high'}
};

// 15 detail rows. Rows with `placeholder` are temporary values for fields the
// Studio configuration does not provide yet. `extras` are additional Studio
// fields shown on the same page for reference and are not part of the 15.
export const DETAIL_PAGES = [
    {
        id: 'damage', title: '基础伤害',
        rows: [
            {key: 'head', label: '头部伤害', unit: '点'},
            {key: 'damage', label: '胸部伤害', unit: '点'},
            {key: 'damage', label: '腹部伤害', unit: '点'},
            {key: 'damage', label: '四肢伤害', unit: '点'}
        ],
        extras: [
            {key: 'falloffFirst', label: '第一衰减距离', unit: 'm'},
            {key: 'falloffSecond', label: '第二衰减距离', unit: 'm'},
            {key: 'retentionNear', label: '近距离伤害保留', unit: '%'},
            {key: 'retentionMid', label: '中距离伤害保留', unit: '%'},
            {key: 'retentionFar', label: '远距离伤害保留', unit: '%'}
        ],
        note: '胸部、腹部和四肢当前沿用身体伤害；四区独立判定本轮由 UE 端实现。'
    },
    {
        id: 'control', title: '后坐力控制',
        rows: [
            {key: 'kick', label: '腰射垂直后坐力', unit: '°'},
            {key: 'aimKick', label: '开镜垂直后坐力', unit: '°'},
            {key: 'yaw', label: '水平后坐力上限', unit: '±°'}
        ],
        extras: [],
        note: '开火镜头稳定性等细项暂无正式字段，后续替换占位映射。'
    },
    {
        id: 'handling', title: '操控速度',
        rows: [
            {key: 'ads', label: '开镜时间', unit: 's', seconds: true},
            {key: 'aimSpeed', label: '开镜移速', unit: 'cm/s'},
            {key: 'runToFireDelay', label: '跑射延迟', unit: 's', seconds: true}
        ],
        extras: [
            {key: 'reload', label: '换弹时间', unit: 's', seconds: true},
            {key: 'speed', label: '常规移速', unit: 'cm/s'}
        ],
        note: '开镜时间与跑射延迟由 Studio 的毫秒字段换算为秒显示。'
    },
    {
        id: 'stability', title: '据枪稳定性',
        rows: [
            {label: '开镜晃动', unit: '°', placeholder: 0.4},
            {label: '受击上抬', unit: '°', placeholder: 1.1}
        ],
        extras: [],
        note: '开镜晃动与受击上抬为占位数据；屏息时长另见下方，基础 20 秒、本轮配件修正为 0。'
    },
    {
        id: 'hipfire', title: '腰射精度',
        rows: [
            {key: 'hipSpreadBase', label: '腰射基础散布', unit: '°'},
            {key: 'hipSpreadMax', label: '腰射最大散布', unit: '°'},
            {key: 'hipSpreadRecoverySpeed', label: '腰射恢复速度', unit: '°/s'}
        ],
        extras: [
            {key: 'hipSpreadPerShot', label: '腰射单发增量', unit: '°'},
            {key: 'hipSpreadRecoveryDelay', label: '腰射恢复延迟', unit: 's', seconds: true}
        ],
        note: '静止与移动散布的独立字段尚未提供，暂以现有 Studio 腰射字段占位。'
    }
];

const clampScore = value => Math.max(0, Math.min(100, Math.round(value)));

export function baseScores(base) {
    const f = key => {
        const value = Number(base?.[key]);
        return Number.isFinite(value) ? value : 0;
    };
    return {
        control: clampScore(100 - 35 * f('kick') - 35 * f('aimKick') - 80 * f('yaw')),
        stability: clampScore(100 - 20 * f('kick') - 40 * f('aimKick') - 2 * f('hipSpreadBase') - f('hipSpreadMax')),
        handling: clampScore(50 + (f('aimSpeed') - 200) / 10 - (f('ads') - 150) / 30 -
            (f('runToFireDelay') - 100) / 40 - (f('reload') - 1500) / 150),
        hipfire: clampScore(100 - 10 * f('hipSpreadBase') - 20 * f('hipSpreadPerShot') -
            3 * f('hipSpreadMax') - f('hipSpreadRecoveryDelay') / 100)
    };
}

// Integer deltas shared by every compatible gun for the same attachment.
export function partScoreDeltas(mods = {}) {
    const m = key => {
        const value = Number(mods?.[key]);
        return Number.isFinite(value) ? value : 0;
    };
    const rounded = value => {
        const result = Math.round(value);
        return result === 0 ? 0 : result;
    };
    return {
        control: rounded(-m('kick') * 0.35 - m('aimKick') * 0.35 - m('yaw') * 0.5),
        stability: rounded(-m('kick') * 0.2 - m('aimKick') * 0.35 - m('hipSpreadBase') * 0.4 - m('hipSpreadMax') * 0.2),
        handling: rounded(-m('ads') * 0.35 - m('runToFireDelay') * 0.25 + m('aimSpeed') * 0.3 - m('reload') * 0.12),
        hipfire: rounded(-m('hipSpreadBase') * 1.2 - m('hipSpreadPerShot') * 2 - m('hipSpreadMax') * 0.4 -
            m('hipSpreadRecoverySpeed') * 0.25 - m('hipSpreadRecoveryDelay') * 0.15)
    };
}

export function scoreBuild(base, parts = []) {
    const stock = baseScores(base);
    const delta = {control: 0, stability: 0, handling: 0, hipfire: 0};
    for (const part of parts) {
        const change = partScoreDeltas(part?.mods ?? {});
        for (const dimension of DIMENSIONS) {
            delta[dimension.key] += change[dimension.key];
        }
    }
    const final = {};
    const displayDelta = {};
    for (const dimension of DIMENSIONS) {
        final[dimension.key] = clampScore(stock[dimension.key] + delta[dimension.key]);
        displayDelta[dimension.key] = final[dimension.key] - stock[dimension.key];
    }
    return {base: stock, delta, final, displayDelta};
}

export function scoreTier(absoluteDelta) {
    const value = Math.abs(Number(absoluteDelta) || 0);
    if (value === 0) {
        return 0;
    }
    if (value <= 3) {
        return 1;
    }
    if (value <= 6) {
        return 2;
    }
    return 3;
}

export function percentTier(absolutePercent) {
    const value = Math.abs(Number(absolutePercent) || 0);
    if (value === 0) {
        return 0;
    }
    if (value <= 5) {
        return 1;
    }
    if (value <= 10) {
        return 2;
    }
    return 3;
}

export function isBeneficial(key, value) {
    const direction = FIELD_META[key]?.better ?? 'high';
    return direction === 'high' ? value > 0 : value < 0;
}

// Effects shown on an attachment card / comparison panel. Four-dimensional
// changes use integer tiers, every other Studio field uses percentage tiers.
export function partEffects(part) {
    const mods = part?.mods ?? part ?? {};
    const deltas = partScoreDeltas(mods);
    const scores = DIMENSIONS.map(dimension => ({...dimension, value: deltas[dimension.key]}))
        .filter(effect => effect.value !== 0)
        .map(effect => ({...effect, tier: scoreTier(effect.value), good: effect.value > 0}));
    const fields = Object.entries(mods)
        .filter(([, value]) => Number.isFinite(value) && value !== 0)
        .map(([key, value]) => ({
            key,
            label: FIELD_META[key]?.label ?? key,
            value,
            tier: percentTier(value),
            good: isBeneficial(key, value)
        }));
    return {scores, fields};
}

// Studio has no breath-hold modifier field yet. Keep the 20 second baseline
// and allow a future `breath` percentage on a part without changing the UI.
export function breathSeconds(parts = []) {
    let percent = 0;
    for (const part of parts) {
        const value = Number(part?.mods?.breath ?? part?.breath ?? 0);
        if (Number.isFinite(value)) {
            percent += value;
        }
    }
    return BREATH_BASE_SECONDS * (1 + percent / 100);
}

export function rowValue(row, stats) {
    if (row.placeholder !== undefined) {
        return row.placeholder;
    }
    if (!stats || !Number.isFinite(Number(stats[row.key]))) {
        return null;
    }
    const value = Number(stats[row.key]);
    return row.seconds ? value / 1000 : value;
}

export function rowChange(row, fromStats, toStats) {
    const before = rowValue(row, fromStats);
    const after = rowValue(row, toStats);
    if (before === null || after === null) {
        return {before: null, after: null, delta: 0, changed: false, improved: false};
    }
    const delta = after - before;
    const better = row.key ? (FIELD_META[row.key]?.better ?? 'high') : 'high';
    return {
        before,
        after,
        delta,
        changed: Math.abs(delta) > 1e-9,
        improved: delta === 0 ? false : (better === 'high' ? delta > 0 : delta < 0)
    };
}

// Six headline bars shown by the warehouse weapon detail page. The four
// dimension values are exactly the same scores as the gunsmith attribute
// cards. Studio has no formal "base damage vs range" bar scale yet, so those
// two placeholder bars use 0-100 damage and 0-90 m (Studio's falloff ceiling).
// Every value comes from the existing resolved stats; no new game fields are
// introduced here.
export const WEAPON_SUMMARY_SCALES = {
    damage: 100,
    range: 90
};

export const WEAPON_DETAIL_ROWS = [
    {key: 'interval', label: '射速', unit: '发/分', rpm: true},
    {key: 'mag', label: '弹匣容量', unit: '发'},
    {key: 'reserve', label: '备弹上限', unit: '发'},
    {key: 'reload', label: '换弹时间', unit: 's', seconds: true},
    {key: 'runToFireDelay', label: '跑射延迟', unit: 's', seconds: true},
    {key: 'ads', label: '开镜时间', unit: 's', seconds: true},
    {key: 'speed', label: '常规移速', unit: 'cm/s'},
    {key: 'aimSpeed', label: '开镜移速', unit: 'cm/s'},
    {key: 'kick', label: '腰射垂直后坐力', unit: '°'},
    {key: 'aimKick', label: '开镜垂直后坐力', unit: '°'},
    {key: 'yaw', label: '水平后坐力上限', unit: '±°'},
    {key: 'hipSpreadMax', label: '腰射最大散布', unit: '°'},
    {key: 'hipSpreadRecoveryDelay', label: '腰射恢复延迟', unit: 's', seconds: true},
    {key: 'hipSpreadRecoverySpeed', label: '腰射恢复速度', unit: '°/s'},
    {key: 'retentionFar', label: '远距离伤害保留', unit: '%'}
];

const summaryPercent = (value, scale) => {
    const number = Number(value);
    if (!Number.isFinite(number) || !Number.isFinite(scale) || scale <= 0) {
        return 0;
    }
    return Math.max(0, Math.min(100, number / scale * 100));
};

export function weaponSummaryBars(stats, score, baseStats = null) {
    const current = stats ?? {};
    const base = baseStats ?? null;
    const bars = [
        {
            key: 'damage', label: '基础伤害', unit: '点', value: Number(current.damage),
            base: base && Number.isFinite(Number(base.damage)) ? Number(base.damage) : null,
            percent: summaryPercent(current.damage, WEAPON_SUMMARY_SCALES.damage)
        },
        {
            key: 'range', label: '优势射程', unit: '米', value: Number(current.falloffFirst),
            base: base && Number.isFinite(Number(base.falloffFirst)) ? Number(base.falloffFirst) : null,
            percent: summaryPercent(current.falloffFirst, WEAPON_SUMMARY_SCALES.range)
        }
    ];
    const labels = {control: '后坐力控制', handling: '操控速度', stability: '据枪稳定性', hipfire: '腰际射击精度'};
    const order = ['control', 'handling', 'stability', 'hipfire'];
    for (const key of order) {
        const dimension = DIMENSIONS.find(item => item.key === key);
        const value = score?.final?.[dimension.key];
        bars.push({
            key: dimension.key, label: labels[dimension.key] ?? dimension.label, unit: '',
            value: Number(value), base: Number(score?.base?.[dimension.key]), percent: summaryPercent(value, 100)
        });
    }
    return bars;
}

export function weaponDetailRows(stats) {
    const current = stats ?? {};
    return WEAPON_DETAIL_ROWS.map(row => {
        let value;
        if (row.rpm) {
            const milliseconds = Number(current[row.key]);
            value = milliseconds > 0 ? 60000 / milliseconds : null;
        } else {
            const raw = Number(current[row.key]);
            value = Number.isFinite(raw) ? (row.seconds ? raw / 1000 : raw) : null;
        }
        return {...row, value};
    });
}
