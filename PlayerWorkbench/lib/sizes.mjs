import fs from 'node:fs';
import path from 'node:path';
import {PAGE_COLUMNS, PAGE_ROWS, SLOT_KEYS} from './constants.mjs';

export const GUN_FALLBACK_SIZE = [5, 2];
export const PART_FALLBACK_SIZE = [1, 1];

export const DEFAULT_SIZES = {
    version: 1,
    guns: Object.fromEntries(['standard', 'heavy', 'sks', 'm249', 'awm'].map(id => [id, [...GUN_FALLBACK_SIZE]])),
    slots: {
        body: [2, 1],
        barrel: [2, 1],
        stock: [2, 1],
        muzzle: [1, 1],
        grip: [1, 1],
        rearGrip: [1, 1],
        mag: [1, 1],
        optic: [1, 1]
    },
    parts: {}
};

function require(ok, message) {
    if (!ok) {
        throw new Error('尺寸配置无效：' + message);
    }
}

function size(value, what) {
    require(Array.isArray(value) && value.length === 2, what + '应为 [宽, 高]');
    const [w, h] = value;
    require(Number.isInteger(w) && Number.isInteger(h), what + '的宽高必须为整数');
    require(w >= 1 && w <= PAGE_COLUMNS && h >= 1 && h <= PAGE_ROWS, what + '的宽高须在页面范围内');
    return [w, h];
}

export function validateSizes(input) {
    const source = input && typeof input === 'object' && !Array.isArray(input) ? input : {};
    require(source.version === 1 || source.version === undefined, '仅支持版本 1');
    for (const key of Object.keys(source)) {
        require(['version', 'guns', 'slots', 'parts'].includes(key), '未知字段 ' + key);
    }
    const output = {
        version: 1,
        guns: {...DEFAULT_SIZES.guns},
        slots: {...DEFAULT_SIZES.slots},
        parts: {...DEFAULT_SIZES.parts}
    };
    if (source.guns !== undefined) {
        require(source.guns && typeof source.guns === 'object' && !Array.isArray(source.guns), 'guns 应为对象');
        for (const [id, value] of Object.entries(source.guns)) {
            output.guns[id] = size(value, '枪械 ' + id + ' ');
        }
    }
    if (source.slots !== undefined) {
        require(source.slots && typeof source.slots === 'object' && !Array.isArray(source.slots), 'slots 应为对象');
        for (const [slot, value] of Object.entries(source.slots)) {
            require(SLOT_KEYS.includes(slot), '未知槽位 ' + slot);
            output.slots[slot] = size(value, '槽位 ' + slot + ' ');
        }
    }
    if (source.parts !== undefined) {
        require(source.parts && typeof source.parts === 'object' && !Array.isArray(source.parts), 'parts 应为对象');
        for (const [id, value] of Object.entries(source.parts)) {
            output.parts[id] = size(value, '配件 ' + id + ' ');
        }
    }
    return output;
}

export function loadSizes(root, file = path.join(root, 'PlayerWorkbench', 'sizes.json')) {
    if (!fs.existsSync(file)) {
        return validateSizes({});
    }
    return validateSizes(JSON.parse(fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, '')));
}

const SIZE_ID = /^[A-Za-z0-9_-]{1,48}$/;
const RESERVED_IDS = new Set(['__proto__', 'prototype', 'constructor']);

// Merge per-item overrides into an existing size configuration. Slot defaults,
// gun defaults and overrides for items absent from the current configuration
// are kept untouched; only the explicitly supplied ids are replaced.
export function applySizeUpdates(current, updates) {
    const next = validateSizes(current);
    require(updates && typeof updates === 'object' && !Array.isArray(updates), '更新内容应为对象');
    for (const key of Object.keys(updates)) {
        require(key === 'guns' || key === 'parts', '只能修改枪械和配件的尺寸');
    }
    for (const group of ['guns', 'parts']) {
        if (updates[group] === undefined) {
            continue;
        }
        require(updates[group] && typeof updates[group] === 'object' && !Array.isArray(updates[group]),
            group + ' 应为对象');
        for (const [id, value] of Object.entries(updates[group])) {
            require(SIZE_ID.test(id) && !RESERVED_IDS.has(id), '物品 ID 格式无效：' + id);
            next[group][id] = size(value, (group === 'guns' ? '枪械 ' : '配件 ') + id + ' ');
        }
    }
    return validateSizes(next);
}

function sortedObject(value) {
    return Object.fromEntries(Object.keys(value).sort().map(key => [key, value[key]]));
}

export function sizesSignature(sizes) {
    return JSON.stringify({
        guns: sortedObject(sizes.guns),
        slots: sortedObject(sizes.slots),
        parts: sortedObject(sizes.parts)
    });
}

export function sizeForDefinition(sizes, definition) {
    if (!definition) {
        return {w: 1, h: 1};
    }
    let raw;
    if (definition.kind === 'gun') {
        raw = sizes.guns[definition.gunId] ?? GUN_FALLBACK_SIZE;
    } else {
        raw = sizes.parts[definition.partId] ?? sizes.slots[definition.slot] ?? PART_FALLBACK_SIZE;
    }
    return {w: raw[0], h: raw[1]};
}
