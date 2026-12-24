import path from 'node:path';
import {
    DEFAULT_SIZES,
    GUN_FALLBACK_SIZE,
    PART_FALLBACK_SIZE,
    applySizeUpdates,
    loadSizes,
    sizesSignature
} from './sizes.mjs';
import {atomicWriteJson} from './io.mjs';
import {buildConfig} from './store.mjs';
import {syncPlayerEquipment} from './studio-sync.mjs';

export const SIZES_RELATIVE_PATH = path.join('PlayerWorkbench', 'sizes.json');

export function sizesFilePath(root) {
    return path.join(path.resolve(root), SIZES_RELATIVE_PATH);
}

function gunDefaultSize(gunId) {
    return DEFAULT_SIZES.guns[gunId] ?? GUN_FALLBACK_SIZE;
}

function partDefaultSize(sizes, slot) {
    return sizes.slots[slot] ?? DEFAULT_SIZES.slots[slot] ?? PART_FALLBACK_SIZE;
}

// Current effective configuration plus the sizes file the player workbench
// reads. Only items present in the active balance configuration are listed;
// overrides for items that disappeared from the configuration stay in the
// returned sizes object and are preserved by savePlayerSizes.
export function readPlayerSizes(root) {
    const {balance, sizes, catalog} = buildConfig(root);
    const items = [
        ...catalog.guns.map(def => {
            const fallback = gunDefaultSize(def.gunId);
            return {
                kind: 'gun',
                id: def.gunId,
                name: def.name,
                slot: null,
                width: def.w,
                height: def.h,
                defaultWidth: fallback[0],
                defaultHeight: fallback[1]
            };
        }),
        ...catalog.parts.map(def => {
            const fallback = partDefaultSize(sizes, def.slot);
            return {
                kind: 'part',
                id: def.partId,
                name: def.name,
                slot: def.slot,
                width: def.w,
                height: def.h,
                defaultWidth: fallback[0],
                defaultHeight: fallback[1]
            };
        })
    ];
    return {
        sizes,
        items,
        balanceSource: balance.source,
        warning: balance.warning ?? ''
    };
}

// Apply per-item size changes to PlayerWorkbench/sizes.json, then immediately
// let the player store normalize its layout. A size-signature change is
// detected by loadState and triggers the full warehouse sort. A damaged player
// profile never blocks saving the size configuration; the response carries a
// warning instead.
export function savePlayerSizes(root, updates) {
    const file = sizesFilePath(root);
    const current = loadSizes(root);
    const next = applySizeUpdates(current, updates);
    const changed = sizesSignature(current) !== sizesSignature(next);
    atomicWriteJson(file, next);
    let playerWarning = '';
    if (changed) {
        try {
            syncPlayerEquipment(root);
        } catch (error) {
            playerWarning = error.code === 'PLAYER_RESET_REQUIRED'
                ? '玩家存档损坏，未整理仓库；请在 Studio 重置玩家资料。'
                : '玩家仓库整理失败：' + error.message;
        }
    }
    const view = readPlayerSizes(root);
    return {
        ...view,
        changed,
        warning: [playerWarning, view.warning].filter(Boolean).join(' ')
    };
}
