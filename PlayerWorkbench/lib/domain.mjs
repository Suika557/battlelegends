import {randomUUID} from 'node:crypto';
import {
    MAX_TRANSACTIONS,
    PAGE_COLUMNS,
    PAGE_ROWS,
    PLAN_COUNT,
    PLAN_NAME_MAX,
    SLOT_KEYS
} from './constants.mjs';
import {GameError} from './errors.mjs';
import {
    autoPlaceItem,
    canTargetPage,
    rectOf,
    rectsOverlap,
    sizeOfItem,
    sortWarehouse,
    warehouseItems
} from './layout.mjs';
import {catalogPartFor, catalogGunFor, rawPart, rawWeapon} from './catalog.mjs';
import {fits, family, openSlots, switchPart} from './model.mjs';
import {defaultPlan, validPlanName} from './profile.mjs';

const plain = value => !!value && typeof value === 'object' && !Array.isArray(value);
const now = () => new Date().toISOString();

// Every public operation works on a private clone. A thrown error therefore
// never leaves the caller's gold, items, records or installations half-changed.
const operation = fn => (profile, ...args) => {
    const draft = structuredClone(profile);
    const result = fn(draft, ...args);
    return {profile: draft, result};
};

function makeItem(def, extra = {}) {
    return {
        id: 'itm-' + randomUUID(),
        defId: def.id,
        kind: def.kind,
        ...(def.kind === 'gun' ? {equipped: []} : {}),
        location: null,
        ...extra
    };
}

function findItem(profile, id) {
    const item = profile.items.find(candidate => candidate.id === id);
    if (!item) {
        throw new GameError('未找到物品实例', 'ITEM_NOT_FOUND');
    }
    return item;
}

function requireDef(catalog, defId) {
    const def = catalog.byId.get(defId);
    if (!def) {
        throw new GameError('物品定义当前不可用：' + defId, 'DEF_MISSING');
    }
    return def;
}

function requireGun(catalog, gun) {
    const def = catalog.byId.get(gun.defId);
    if (!def || def.kind !== 'gun') {
        throw new GameError('枪械定义当前不可用，暂不能操作这把枪', 'DEF_MISSING');
    }
    const raw = rawWeapon(catalog, def.gunId);
    if (!raw) {
        throw new GameError('枪械定义当前不可用，暂不能操作这把枪', 'DEF_MISSING');
    }
    return {def, raw};
}

function requirePart(catalog, defId) {
    const def = catalog.byId.get(defId);
    if (!def || def.kind !== 'part') {
        throw new GameError('配件定义当前不可用：' + defId, 'DEF_MISSING');
    }
    const raw = rawPart(catalog, def.partId);
    if (!raw) {
        throw new GameError('配件定义当前不可用：' + defId, 'DEF_MISSING');
    }
    return {def, raw};
}

function installedParts(profile, gun) {
    return gun.equipped.map(id => findItem(profile, id));
}

function hasUnknownInstalled(profile, gun, catalog) {
    return gun.equipped.some(id => {
        const part = findItem(profile, id);
        return !catalog.byId.get(part.defId);
    });
}

function assertGunPartsKnown(profile, gun, catalog) {
    if (hasUnknownInstalled(profile, gun, catalog)) {
        throw new GameError('这把枪上有当前调参配置中已不存在的配件，暂不能改装或出售；请恢复调参配置后处理。', 'PENDING_PARTS');
    }
}

function installedModelIds(profile, gun, catalog) {
    return gun.equipped.map(id => catalog.byId.get(findItem(profile, id).defId).partId);
}

function prependTransactions(profile, records) {
    if (!records.length) {
        return;
    }
    profile.transactions = [...records, ...profile.transactions].slice(0, MAX_TRANSACTIONS);
}

function record(type, name, gold, time = now()) {
    return {time, type, name, quantity: 1, gold};
}

function insufficient(price, balance, extra = {}) {
    return new GameError('金币不足，还差 ' + (price - balance) + ' 金币', 'INSUFFICIENT_FUNDS',
        {deficit: price - balance, ...extra});
}

function byWarehousePosition(a, b) {
    return a.location.page - b.location.page || a.location.y - b.location.y || a.location.x - b.location.x;
}

function buyImpl(draft, catalog, defId) {
    const def = requireDef(catalog, defId);
    const price = def.price ?? 1;
    if (draft.balance < price) {
        throw insufficient(price, draft.balance);
    }
    const item = makeItem(def);
    autoPlaceItem(draft, item, catalog);
    draft.items.push(item);
    draft.balance -= price;
    prependTransactions(draft, [record('buy', def.name, -price)]);
    return {itemId: item.id, defId: def.id, price, balance: draft.balance, location: item.location};
}

function favoriteImpl(draft, catalog, defId) {
    requireDef(catalog, defId);
    const index = draft.favorites.indexOf(defId);
    if (index >= 0) {
        draft.favorites.splice(index, 1);
        return {favorite: false};
    }
    draft.favorites.push(defId);
    return {favorite: true};
}

function moveImpl(draft, catalog, itemId, target) {
    const item = findItem(draft, itemId);
    if (item.location?.type !== 'warehouse') {
        throw new GameError('只有仓库里的物品可以拖动', 'NOT_IN_WAREHOUSE');
    }
    if (!target || !Number.isInteger(target.page) || !Number.isInteger(target.x) || !Number.isInteger(target.y)) {
        throw new GameError('目标位置格式不正确', 'BAD_TARGET');
    }
    const {page, x, y} = target;
    if (!canTargetPage(draft, page)) {
        throw new GameError('目标仓库页不可用', 'PAGE_INVALID');
    }
    const size = sizeOfItem(item, catalog);
    if (x < 0 || y < 0 || x + size.w > PAGE_COLUMNS || y + size.h > PAGE_ROWS) {
        throw new GameError('目标位置超出仓库页', 'OUT_OF_BOUNDS');
    }
    const targetRect = {page, x, y, w: size.w, h: size.h};
    const others = warehouseItems(draft).filter(other => other.id !== item.id);
    const overlaps = others.filter(other => {
        const rect = rectOf(other, catalog);
        return rect.page === page && rectsOverlap(targetRect, rect);
    });
    if (!overlaps.length) {
        item.location = {type: 'warehouse', page, x, y};
        return {moved: true, swappedWith: null, location: item.location};
    }
    if (overlaps.length > 1) {
        throw new GameError('目标区域有多个物品，无法交换；请先整理仓库', 'SWAP_FAILED');
    }
    const other = overlaps[0];
    const original = {...item.location};
    const otherSize = sizeOfItem(other, catalog);
    const itemAtOther = {page: other.location.page, x: other.location.x, y: other.location.y, w: size.w, h: size.h};
    const otherAtItem = {page: original.page, x: original.x, y: original.y, w: otherSize.w, h: otherSize.h};
    const free = rect => {
        if (rect.x < 0 || rect.y < 0 || rect.x + rect.w > PAGE_COLUMNS || rect.y + rect.h > PAGE_ROWS) {
            return false;
        }
        return !others.some(candidate => {
            if (candidate.id === other.id) {
                return false;
            }
            const candidateRect = rectOf(candidate, catalog);
            return candidateRect.page === rect.page && rectsOverlap(rect, candidateRect);
        });
    };
    if (!free(itemAtOther) || !free(otherAtItem)) {
        throw new GameError('交换失败：双方无法放入对方的原位置', 'SWAP_FAILED');
    }
    item.location = {type: 'warehouse', page: other.location.page, x: other.location.x, y: other.location.y};
    other.location = {type: 'warehouse', page: original.page, x: original.x, y: original.y};
    return {moved: true, swappedWith: other.id, location: item.location};
}

function sortImpl(draft, catalog) {
    return {sorted: sortWarehouse(draft, catalog)};
}

function equipImpl(draft, catalog, gunId, slotIndex) {
    const slot = Number(slotIndex);
    if (![0, 1].includes(slot)) {
        throw new GameError('主武器槽位只能是 1 或 2', 'BAD_SLOT');
    }
    const gun = findItem(draft, gunId);
    if (gun.kind !== 'gun') {
        throw new GameError('只有枪械可以装备到主武器槽', 'NOT_GUN');
    }
    requireGun(catalog, gun);
    if (draft.equipment[slot] === gun.id) {
        return {changed: false, slot};
    }
    const source = draft.equipment.indexOf(gun.id);
    if (source < 0 && gun.location?.type !== 'warehouse') {
        throw new GameError('这把枪不在仓库或主武器槽中', 'NOT_AVAILABLE');
    }
    let returnedGunId = null;
    const previousId = draft.equipment[slot];
    if (previousId) {
        const previous = findItem(draft, previousId);
        previous.location = null;
        autoPlaceItem(draft, previous, catalog);
        returnedGunId = previous.id;
    }
    if (source >= 0 && source !== slot) {
        draft.equipment[source] = null;
    }
    gun.location = null;
    draft.equipment[slot] = gun.id;
    return {changed: true, slot, returnedGunId};
}

function unequipImpl(draft, catalog, slotIndex) {
    const slot = Number(slotIndex);
    if (![0, 1].includes(slot)) {
        throw new GameError('主武器槽位只能是 1 或 2', 'BAD_SLOT');
    }
    const id = draft.equipment[slot];
    if (!id) {
        return {changed: false, slot};
    }
    const gun = findItem(draft, id);
    gun.location = null;
    autoPlaceItem(draft, gun, catalog);
    draft.equipment[slot] = null;
    return {changed: true, slot, gunId: id, location: gun.location};
}

function settleSale(draft, catalog, gunRequests, warehousePartIds, page = null) {
    if (page !== null && !Number.isInteger(page)) {
        throw new GameError('仓库页不正确', 'PAGE_INVALID');
    }
    const sold = new Set();
    const records = [];
    const requests = [];
    let total = 0;
    let gunCount = 0;
    let partCount = 0;

    const addSale = (item, def) => {
        if (sold.has(item.id)) {
            throw new GameError('出售清单中存在重复物品', 'DUPLICATE_SALE');
        }
        sold.add(item.id);
        records.push({time: now(), type: 'sell', name: def.name, quantity: 1, gold: def.price ?? 1});
        total += def.price ?? 1;
    };

    for (const request of gunRequests) {
        const gun = findItem(draft, request.gunId);
        if (gun.kind !== 'gun') {
            throw new GameError('出售清单中的枪械无效', 'INVALID_SALE');
        }
        if (gun.location?.type !== 'warehouse') {
            throw new GameError('主武器上的枪械需先卸回仓库才能出售', 'EQUIPPED_GUN');
        }
        if (page !== null && gun.location.page !== page) {
            throw new GameError('批量出售仅限当前仓库页', 'PAGE_MISMATCH');
        }
        const {def: gunDef} = requireGun(catalog, gun);
        assertGunPartsKnown(draft, gun, catalog);
        const includeGun = request.includeGun !== false;
        const partIds = request.partIds ?? [];
        if (!Array.isArray(partIds) || new Set(partIds).size !== partIds.length) {
            throw new GameError('枪械的配件出售清单无效', 'INVALID_SALE');
        }
        if (!includeGun && partIds.length === 0) {
            throw new GameError('请选择要出售的物品', 'EMPTY_SALE');
        }
        if (includeGun) {
            addSale(gun, gunDef);
            gunCount++;
        }
        const installed = new Set(gun.equipped);
        for (const partId of partIds) {
            const part = findItem(draft, partId);
            if (part.kind !== 'part' || !installed.has(partId) ||
                part.location?.type !== 'installed' || part.location.gunId !== gun.id) {
                throw new GameError('只能出售这把枪当前安装的额外配件', 'NOT_INSTALLED');
            }
            const def = requireDef(catalog, part.defId);
            addSale(part, def);
            partCount++;
        }
        requests.push({gun, includeGun, partIds});
    }

    for (const id of warehousePartIds) {
        const part = findItem(draft, id);
        if (part.kind !== 'part') {
            throw new GameError('批量出售清单中存在非配件物品', 'INVALID_SALE');
        }
        if (part.location?.type !== 'warehouse') {
            throw new GameError(part.location?.type === 'installed'
                ? '已安装的配件不能单独出售，请连同枪械整枪出售'
                : '物品不在仓库中', 'NOT_IN_WAREHOUSE');
        }
        if (page !== null && part.location.page !== page) {
            throw new GameError('批量出售仅限当前仓库页', 'PAGE_MISMATCH');
        }
        const def = requireDef(catalog, part.defId);
        addSale(part, def);
        partCount++;
    }
    if (!records.length) {
        throw new GameError('请选择要出售的物品', 'EMPTY_SALE');
    }

    for (const request of requests) {
        const {gun} = request;
        for (const partId of request.partIds) {
            draft.items = draft.items.filter(item => item.id !== partId);
            gun.equipped = gun.equipped.filter(id => id !== partId);
        }
        if (request.includeGun) {
            const remaining = installedParts(draft, gun);
            draft.items = draft.items.filter(item => item.id !== gun.id);
            gun.equipped = [];
            gun.location = null;
            for (const part of remaining) {
                part.location = null;
                autoPlaceItem(draft, part, catalog);
            }
        }
    }
    for (const id of warehousePartIds) {
        draft.items = draft.items.filter(item => item.id !== id);
    }
    draft.balance += total;
    const stamp = now();
    prependTransactions(draft, records.map(entry => ({...entry, time: stamp})));
    return {
        gold: total,
        gunCount,
        partCount,
        pieceCount: records.length,
        balance: draft.balance,
        records: records.map(entry => ({name: entry.name, gold: entry.gold}))
    };
}

function sellGunImpl(draft, catalog, gunId, options = {}) {
    const gun = findItem(draft, gunId);
    if (gun.kind !== 'gun') {
        throw new GameError('只能按枪械出售枪械', 'NOT_GUN');
    }
    return settleSale(draft, catalog, [{gunId, includeGun: options.includeGun !== false, partIds: options.partIds ?? []}], []);
}

function sellBatchImpl(draft, catalog, itemIds, page = null) {
    if (!Array.isArray(itemIds) || !itemIds.length || new Set(itemIds).size !== itemIds.length) {
        throw new GameError('请选择要出售的物品', 'EMPTY_SALE');
    }
    const gunRequests = [];
    const warehousePartIds = [];
    for (const id of itemIds) {
        const item = findItem(draft, id);
        if (item.kind === 'gun') {
            if (item.location?.type !== 'warehouse') {
                throw new GameError('主武器上的枪械需先卸回仓库才能出售', 'EQUIPPED_GUN');
            }
            gunRequests.push({gunId: id, includeGun: true, partIds: [...item.equipped]});
        } else {
            if (item.location?.type !== 'warehouse') {
                throw new GameError('已安装的配件不能单独出售，请连同枪械整枪出售', 'NOT_IN_WAREHOUSE');
            }
            warehousePartIds.push(id);
        }
    }
    return settleSale(draft, catalog, gunRequests, warehousePartIds, page);
}

function installImpl(draft, catalog, gunId, defId, options = {}) {
    const gun = findItem(draft, gunId);
    if (gun.kind !== 'gun') {
        throw new GameError('只有枪械可以安装配件', 'NOT_GUN');
    }
    const {raw: rawGun} = requireGun(catalog, gun);
    const {def: partDef, raw: rawPartDef} = requirePart(catalog, defId);
    assertGunPartsKnown(draft, gun, catalog);
    if (installedModelIds(draft, gun, catalog).includes(partDef.partId)) {
        throw new GameError('该配件已安装在当前枪械上', 'ALREADY_INSTALLED');
    }
    const currentIds = installedModelIds(draft, gun, catalog);
    let switched;
    try {
        switched = switchPart({...rawGun, equipped: currentIds}, catalog.balance.parts, partDef.slot, partDef.partId);
    } catch (error) {
        throw new GameError('无法安装：' + error.message, 'INCOMPATIBLE');
    }
    const buy = options.buy === true;
    let source = null;
    if (!buy) {
        if (options.partId) {
            source = findItem(draft, options.partId);
            if (source.kind !== 'part' || source.defId !== partDef.id) {
                throw new GameError('所选配件实例与要安装的配件不一致', 'PART_MISMATCH');
            }
            if (source.location?.type !== 'warehouse') {
                throw new GameError('该配件不在仓库闲置状态', 'NOT_IDLE');
            }
        } else {
            const idle = warehouseItems(draft)
                .filter(item => item.kind === 'part' && item.defId === partDef.id)
                .sort(byWarehousePosition);
            if (!idle.length) {
                throw new GameError('仓库没有闲置的这件配件，可购买后安装', 'NO_IDLE_PART');
            }
            source = idle[0];
        }
    }
    const price = partDef.price ?? 1;
    if (buy && draft.balance < price) {
        throw insufficient(price, draft.balance);
    }

    const kept = [];
    const removed = [];
    for (const part of installedParts(draft, gun)) {
        const def = catalog.byId.get(part.defId);
        if (def && def.kind === 'part' && switched.equipped.includes(def.partId)) {
            kept.push(part);
        } else {
            removed.push(part);
        }
    }
    let installed;
    if (buy) {
        installed = makeItem(partDef, {location: {type: 'installed', gunId: gun.id}});
        draft.items.push(installed);
        draft.balance -= price;
        prependTransactions(draft, [record('buy', partDef.name, -price)]);
    } else {
        installed = source;
        installed.location = {type: 'installed', gunId: gun.id};
    }
    for (const part of removed) {
        part.location = null;
        autoPlaceItem(draft, part, catalog);
    }
    gun.equipped = [...kept.map(part => part.id), installed.id];
    return {
        gunId,
        partId: installed.id,
        defId: partDef.id,
        removedPartIds: removed.map(part => part.id),
        balance: draft.balance,
        partName: partDef.name,
        slot: partDef.slot
    };
}

function buyInstallImpl(draft, catalog, gunId, defId) {
    return installImpl(draft, catalog, gunId, defId, {buy: true});
}

function uninstallImpl(draft, catalog, gunId, slot) {
    if (!SLOT_KEYS.includes(slot)) {
        throw new GameError('未知配件槽位', 'BAD_SLOT');
    }
    const gun = findItem(draft, gunId);
    if (gun.kind !== 'gun') {
        throw new GameError('只有枪械可以卸下配件', 'NOT_GUN');
    }
    const {raw: rawGun} = requireGun(catalog, gun);
    assertGunPartsKnown(draft, gun, catalog);
    const currentIds = installedModelIds(draft, gun, catalog);
    let switched;
    try {
        switched = switchPart({...rawGun, equipped: currentIds}, catalog.balance.parts, slot, '');
    } catch (error) {
        throw new GameError('无法卸下：' + error.message, 'INCOMPATIBLE');
    }
    const kept = [];
    const removed = [];
    for (const part of installedParts(draft, gun)) {
        const def = catalog.byId.get(part.defId);
        if (def && def.kind === 'part' && switched.equipped.includes(def.partId)) {
            kept.push(part);
        } else {
            removed.push(part);
        }
    }
    if (!removed.length) {
        return {gunId, slot, changed: false, removedPartIds: []};
    }
    for (const part of removed) {
        part.location = null;
        autoPlaceItem(draft, part, catalog);
    }
    gun.equipped = kept.map(part => part.id);
    return {gunId, slot, changed: true, removedPartIds: removed.map(part => part.id)};
}

function requirePlan(profile, gunBaseId, index) {
    const plans = profile.plans[gunBaseId];
    if (!Array.isArray(plans)) {
        throw new GameError('未找到该枪型的方案', 'PLAN_NOT_FOUND');
    }
    if (!Number.isInteger(index) || index < 0 || index >= PLAN_COUNT) {
        throw new GameError('方案编号应为 1 至 ' + PLAN_COUNT, 'BAD_PLAN_INDEX');
    }
    return plans[index];
}

function savePlanImpl(draft, catalog, gunBaseId, index, parts, name) {
    const plan = requirePlan(draft, gunBaseId, index);
    const rawGun = catalog.balance.weapons.find(weapon => weapon.id === gunBaseId);
    if (!rawGun) {
        throw new GameError('枪械型号定义当前不可用', 'DEF_MISSING');
    }
    if (name !== undefined) {
        if (typeof name !== 'string' || !validPlanName(name)) {
            throw new GameError('方案名称须为 1 至 ' + PLAN_NAME_MAX + ' 个字符', 'INVALID_NAME');
        }
        plan.name = name.trim();
    }
    if (!plain(parts)) {
        throw new GameError('方案组合格式无效', 'INVALID_PLAN');
    }
    for (const key of Object.keys(parts)) {
        if (!SLOT_KEYS.includes(key)) {
            throw new GameError('方案包含未知槽位：' + key, 'INVALID_PLAN');
        }
    }
    const normalized = {};
    for (const slot of SLOT_KEYS) {
        const value = parts[slot] ?? null;
        if (value === null || value === '') {
            normalized[slot] = null;
            continue;
        }
        const def = catalog.byId.get(value);
        if (!def || def.kind !== 'part') {
            throw new GameError('方案中的配件当前不存在：' + value, 'DEF_MISSING');
        }
        if (def.slot !== slot) {
            throw new GameError('配件「' + def.name + '」与槽位不匹配', 'SLOT_MISMATCH');
        }
        const rawPartDef = rawPart(catalog, def.partId);
        if (!rawPartDef || !fits(rawGun, rawPartDef)) {
            throw new GameError('配件「' + def.name + '」不适用于该枪型', 'INCOMPATIBLE');
        }
        normalized[slot] = value;
    }
    plan.parts = normalized;
    return {gunBaseId, index, plan: structuredClone(plan)};
}

function renamePlanImpl(draft, catalog, gunBaseId, index, name) {
    const plan = requirePlan(draft, gunBaseId, index);
    if (SLOT_KEYS.every(slot => !plan.parts?.[slot])) {
        throw new GameError('空方案不可重命名', 'EMPTY_PLAN');
    }
    if (typeof name !== 'string' || !validPlanName(name)) {
        throw new GameError('方案名称须为 1 至 ' + PLAN_NAME_MAX + ' 个字符', 'INVALID_NAME');
    }
    plan.name = name.trim();
    return {gunBaseId, index, name: plan.name};
}

// The five plan slots always exist. "Delete" clears one slot back to its
// default name and empty combination instead of changing the five-plan layout.
function deletePlanImpl(draft, catalog, gunBaseId, index) {
    const plan = requirePlan(draft, gunBaseId, index);
    if (SLOT_KEYS.every(slot => !plan.parts?.[slot])) {
        throw new GameError('空方案不可删除', 'EMPTY_PLAN');
    }
    draft.plans[gunBaseId][index] = defaultPlan(index);
    return {gunBaseId, index, plan: structuredClone(draft.plans[gunBaseId][index])};
}

function applyPlanImpl(draft, catalog, gunId, index, options = {}) {
    const buyMissing = options.buyMissing !== false;
    const gun = findItem(draft, gunId);
    if (gun.kind !== 'gun') {
        throw new GameError('只有枪械可以应用方案', 'NOT_GUN');
    }
    const {def: gunDef, raw: rawGun} = requireGun(catalog, gun);
    assertGunPartsKnown(draft, gun, catalog);
    const plan = requirePlan(draft, gunDef.gunId, index);
    if (SLOT_KEYS.every(slot => !plan.parts?.[slot])) {
        throw new GameError('空方案不可应用', 'EMPTY_PLAN');
    }
    const desired = [];
    for (const slot of SLOT_KEYS) {
        const defId = plan.parts[slot] ?? null;
        if (!defId) {
            continue;
        }
        const def = catalog.byId.get(defId);
        if (!def || def.kind !== 'part') {
            throw new GameError('方案包含当前配置中不存在的配件：' + defId, 'DEF_MISSING');
        }
        if (def.slot !== slot) {
            throw new GameError('方案中的配件与槽位不匹配：' + def.name, 'SLOT_MISMATCH');
        }
        const rawPartDef = rawPart(catalog, def.partId);
        if (!rawPartDef) {
            throw new GameError('方案包含当前配置中不存在的配件：' + defId, 'DEF_MISSING');
        }
        if (!fits(rawGun, rawPartDef)) {
            throw new GameError('方案中的配件「' + def.name + '」不适用于当前枪型', 'INCOMPATIBLE');
        }
        desired.push({slot, def, raw: rawPartDef});
    }
    if (family(rawGun) === 'sks') {
        for (const candidate of desired) {
            if (candidate.slot === 'mag') {
                throw new GameError('SKS 弹匣固定，不能应用弹匣配件', 'INCOMPATIBLE');
            }
        }
    }
    const allowed = openSlots({...rawGun, equipped: desired.map(candidate => candidate.def.partId)}, catalog.balance.parts);
    for (const candidate of desired) {
        if (candidate.slot !== 'body' && !allowed.includes(candidate.slot)) {
            throw new GameError('应用失败：「' + candidate.def.name + '」需要先安装兼容的前置配件（如 SKS 先进枪身）', 'INCOMPATIBLE');
        }
    }

    const currentInstalled = installedParts(draft, gun);
    const currentByPart = new Map();
    for (const part of currentInstalled) {
        currentByPart.set(catalog.byId.get(part.defId).partId, part);
    }
    const warehousePool = warehouseItems(draft).filter(item => item.kind === 'part');
    const selected = [];
    const missing = [];
    for (const candidate of desired) {
        let item = currentByPart.get(candidate.def.partId) ?? null;
        let source = item ? 'installed' : null;
        if (!item) {
            item = warehousePool.find(entry => entry.defId === candidate.def.id &&
                !selected.some(chosen => chosen.item === entry)) ?? null;
            if (item) {
                source = 'warehouse';
            } else {
                source = 'buy';
                missing.push(candidate);
            }
        }
        selected.push({...candidate, item, source});
    }
    const cost = missing.reduce((sum, candidate) => sum + (candidate.def.price ?? 1), 0);
    if (missing.length && !buyMissing) {
        throw new GameError('方案缺少 ' + missing.length + ' 件配件', 'MISSING_PARTS', {missing: missing.length});
    }
    if (cost > draft.balance) {
        throw insufficient(cost, draft.balance, {missing: missing.length});
    }

    for (const chosen of selected) {
        if (chosen.source === 'warehouse') {
            chosen.item.location = {type: 'installed', gunId: gun.id};
        }
    }
    const selectedItems = new Set(selected.filter(chosen => chosen.item).map(chosen => chosen.item));
    for (const part of currentInstalled) {
        if (!selectedItems.has(part)) {
            part.location = null;
            autoPlaceItem(draft, part, catalog);
        }
    }
    const stamp = now();
    const buyRecords = [];
    for (const chosen of selected) {
        if (chosen.source !== 'buy') {
            continue;
        }
        const price = chosen.def.price ?? 1;
        const item = makeItem(chosen.def, {location: {type: 'installed', gunId: gun.id}});
        draft.items.push(item);
        chosen.item = item;
        draft.balance -= price;
        buyRecords.push({time: stamp, type: 'buy', name: chosen.def.name, quantity: 1, gold: -price});
    }
    gun.equipped = selected.map(chosen => chosen.item.id);
    prependTransactions(draft, buyRecords);
    return {
        gunId,
        index,
        purchased: missing.length,
        cost,
        balance: draft.balance,
        parts: selected.map(chosen => chosen.def.id)
    };
}

export const buy = operation(buyImpl);
export const toggleFavorite = operation(favoriteImpl);
export const moveItem = operation(moveImpl);
export const sortStorage = operation(sortImpl);
export const equipGun = operation(equipImpl);
export const unequipGun = operation(unequipImpl);
export const sellGun = operation(sellGunImpl);
export const sellBatch = operation(sellBatchImpl);
export const installPart = operation(installImpl);
export const buyAndInstall = operation(buyInstallImpl);
export const uninstallPart = operation(uninstallImpl);
export const savePlan = operation(savePlanImpl);
export const renamePlan = operation(renamePlanImpl);
export const deletePlan = operation(deletePlanImpl);
export const applyPlan = operation(applyPlanImpl);
export {catalogGunFor, catalogPartFor};
