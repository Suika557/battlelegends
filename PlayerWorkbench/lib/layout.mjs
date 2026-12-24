import {PAGE_COLUMNS, PAGE_ROWS, SLOT_KEYS} from './constants.mjs';
import {GameError} from './errors.mjs';

export function rectsOverlap(a, b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

export function warehouseItems(profile) {
    return profile.items.filter(item => item.location?.type === 'warehouse');
}

export function sizeOfItem(item, catalog) {
    const def = catalog.byId.get(item.defId);
    return def ? {w: def.w, h: def.h} : {w: 1, h: 1};
}

export function rectOf(item, catalog) {
    const location = item.location;
    if (!location || location.type !== 'warehouse') {
        return null;
    }
    const size = sizeOfItem(item, catalog);
    return {id: item.id, page: location.page, x: location.x, y: location.y, w: size.w, h: size.h};
}

export function maxWarehousePage(profile) {
    let max = -1;
    for (const item of warehouseItems(profile)) {
        max = Math.max(max, item.location.page);
    }
    return max;
}

export function displayPageCount(profile) {
    return Math.max(1, maxWarehousePage(profile) + 1);
}

// A drop may target an existing page or create exactly one new page directly
// after the last one. When the warehouse is empty only page 0 exists.
export function canTargetPage(profile, page) {
    const max = maxWarehousePage(profile);
    return Number.isInteger(page) && page >= 0 && page <= (max < 0 ? 0 : max + 1);
}

export function findFit(rects, page, w, h) {
    for (let y = 0; y <= PAGE_ROWS - h; y++) {
        for (let x = 0; x <= PAGE_COLUMNS - w; x++) {
            const candidate = {page, x, y, w, h};
            if (!rects.some(rect => rect.page === page && rectsOverlap(candidate, rect))) {
                return {x, y};
            }
        }
    }
    return null;
}

// First-fit into the first gap for one new item. A new page is appended when
// no existing page has room, so storage is effectively unlimited.
export function autoPlaceItem(profile, item, catalog) {
    const others = warehouseItems(profile).filter(other => other !== item);
    const rects = others.map(other => rectOf(other, catalog));
    const size = sizeOfItem(item, catalog);
    const max = others.length ? Math.max(...others.map(other => other.location.page)) : -1;
    for (let page = 0; page <= max + 1; page++) {
        const fit = findFit(rects, page, size.w, size.h);
        if (fit) {
            item.location = {type: 'warehouse', page, x: fit.x, y: fit.y};
            return item.location;
        }
    }
    throw new GameError('仓库没有可用的空位', 'NO_SPACE');
}

export function layoutIsValid(profile, catalog) {
    const rects = [];
    for (const item of warehouseItems(profile)) {
        const rect = rectOf(item, catalog);
        if (rect.page < 0 || rect.x < 0 || rect.y < 0 ||
            rect.x + rect.w > PAGE_COLUMNS || rect.y + rect.h > PAGE_ROWS) {
            return false;
        }
        if (rects.some(other => other.page === rect.page && rectsOverlap(other, rect))) {
            return false;
        }
        rects.push(rect);
    }
    return true;
}

function itemOrder(catalog) {
    const slotOrder = new Map(SLOT_KEYS.map((slot, index) => [slot, index]));
    const gunOrder = new Map(catalog.guns.map((def, index) => [def.id, index]));
    const partOrder = new Map(catalog.parts.map((def, index) => [def.id, index]));
    const rank = def => {
        if (!def) {
            return {group: 2, slot: 0, def: Number.MAX_SAFE_INTEGER};
        }
        if (def.kind === 'gun') {
            return {group: 0, slot: 0, def: gunOrder.get(def.id) ?? Number.MAX_SAFE_INTEGER};
        }
        return {group: 1, slot: slotOrder.get(def.slot) ?? Number.MAX_SAFE_INTEGER, def: partOrder.get(def.id) ?? Number.MAX_SAFE_INTEGER};
    };
    return (a, b) => {
        const da = catalog.byId.get(a.defId);
        const db = catalog.byId.get(b.defId);
        const ra = rank(da);
        const rb = rank(db);
        return ra.group - rb.group || ra.slot - rb.slot || ra.def - rb.def ||
            String(a.defId).localeCompare(String(b.defId)) || String(a.id).localeCompare(String(b.id));
    };
}

// One-click storage sort: guns first, then parts grouped by slot and model,
// re-packed from page 0 without leaving empty pages.
export function sortWarehouse(profile, catalog) {
    const items = warehouseItems(profile).sort(itemOrder(catalog));
    const rects = [];
    for (const item of items) {
        const size = sizeOfItem(item, catalog);
        let page = 0;
        let fit = null;
        while (!(fit = findFit(rects, page, size.w, size.h))) {
            page++;
        }
        item.location = {type: 'warehouse', page, x: fit.x, y: fit.y};
        rects.push({id: item.id, page, x: fit.x, y: fit.y, w: size.w, h: size.h});
    }
    return items.length;
}
