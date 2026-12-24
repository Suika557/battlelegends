import {
    MAX_TRANSACTIONS,
    PAGE_COLUMNS,
    PAGE_ROWS,
    PLAN_COUNT,
    PLAN_NAME_MAX,
    PROFILE_VERSION,
    SLOT_KEYS,
    STARTER_GOLD
} from './constants.mjs';
import {GameError} from './errors.mjs';
import {layoutIsValid, sortWarehouse} from './layout.mjs';

const plain = value => !!value && typeof value === 'object' && !Array.isArray(value);

export function defaultPlan(index) {
    return {
        name: '方案' + (index + 1),
        parts: Object.fromEntries(SLOT_KEYS.map(slot => [slot, null]))
    };
}

export function defaultPlans() {
    return Array.from({length: PLAN_COUNT}, (_, index) => defaultPlan(index));
}

export function validPlanName(name) {
    return typeof name === 'string' && name.trim().length > 0 &&
        [...name.trim()].length <= PLAN_NAME_MAX && !/[\x00-\x1f]/.test(name);
}

export function initialProfile(catalog) {
    const plans = {};
    for (const gun of catalog.guns) {
        plans[gun.gunId] = defaultPlans();
    }
    return {
        version: PROFILE_VERSION,
        balance: STARTER_GOLD,
        items: [],
        equipment: [null, null],
        favorites: [],
        plans,
        transactions: [],
        sizesSignature: catalog.sizesSignature
    };
}

function invalid(message) {
    throw new GameError('玩家存档结构无效：' + message, 'PROFILE_INVALID');
}

function warehouseLocation(location, what) {
    if (!plain(location) || location.type !== 'warehouse') {
        invalid(what + '的仓库位置无效');
    }
    if (!Number.isInteger(location.page) || location.page < 0 ||
        !Number.isInteger(location.x) || location.x < 0 || location.x >= PAGE_COLUMNS ||
        !Number.isInteger(location.y) || location.y < 0 || location.y >= PAGE_ROWS) {
        invalid(what + '的仓库坐标无效');
    }
}

function validatePlanName(name, what) {
    if (!validPlanName(name)) {
        invalid(what + '的名称须为 1 至 ' + PLAN_NAME_MAX + ' 个字符');
    }
}

// Structural validation only. Whether a stored item definition still exists in
// the current balance configuration is intentionally not part of this check:
// removed definitions keep their instances and are shown as pending/disabled.
export function validateProfile(profile) {
    if (!plain(profile)) {
        invalid('根节点');
    }
    if (profile.version !== PROFILE_VERSION) {
        invalid('不支持的存档版本');
    }
    if (!Number.isInteger(profile.balance) || profile.balance < 0) {
        invalid('金币');
    }
    if (!Array.isArray(profile.items)) {
        invalid('物品列表');
    }
    const items = new Map();
    for (const item of profile.items) {
        if (!plain(item) || typeof item.id !== 'string' || !item.id || items.has(item.id)) {
            invalid('物品实例 ID 缺失或重复');
        }
        if (typeof item.defId !== 'string' || !/^(gun|part):.+/.test(item.defId)) {
            invalid('物品定义 ID');
        }
        if (item.kind !== 'gun' && item.kind !== 'part') {
            invalid('物品种类');
        }
        if (item.kind === 'gun' && !item.defId.startsWith('gun:')) {
            invalid('枪械定义 ID');
        }
        if (item.kind === 'part' && !item.defId.startsWith('part:')) {
            invalid('配件定义 ID');
        }
        items.set(item.id, item);
    }
    if (!Array.isArray(profile.equipment) || profile.equipment.length !== 2) {
        invalid('主武器槽位');
    }
    const equippedGuns = new Set();
    for (const id of profile.equipment) {
        if (id === null) {
            continue;
        }
        const gun = items.get(id);
        if (!gun || gun.kind !== 'gun' || equippedGuns.has(id)) {
            invalid('主武器槽位指向了无效枪械');
        }
        equippedGuns.add(id);
    }
    for (const gun of profile.items) {
        if (gun.kind !== 'gun') {
            continue;
        }
        if (equippedGuns.has(gun.id)) {
            if (gun.location !== null) {
                invalid('已装备的枪械仍带仓库位置');
            }
        } else {
            warehouseLocation(gun.location, '枪械 ' + gun.id);
        }
        if (!Array.isArray(gun.equipped) || !gun.equipped.every(id => typeof id === 'string')) {
            invalid('枪械已安装配件列表');
        }
        if (new Set(gun.equipped).size !== gun.equipped.length) {
            invalid('枪械已安装配件重复');
        }
    }
    for (const item of profile.items) {
        if (item.kind !== 'part') {
            continue;
        }
        const location = item.location;
        if (!plain(location)) {
            invalid('配件位置');
        }
        if (location.type === 'installed') {
            const gun = items.get(location.gunId);
            if (!gun || gun.kind !== 'gun' || !gun.equipped.includes(item.id)) {
                invalid('已安装配件与枪械关系不一致');
            }
        } else if (location.type === 'warehouse') {
            warehouseLocation(location, '配件');
            if (profile.items.some(other => other.kind === 'gun' && other.equipped.includes(item.id))) {
                invalid('仓库配件仍标记为已安装');
            }
        } else {
            invalid('配件位置类型');
        }
    }
    for (const gun of profile.items) {
        if (gun.kind !== 'gun') {
            continue;
        }
        for (const partId of gun.equipped) {
            const part = items.get(partId);
            if (!part || part.kind !== 'part' || part.location?.type !== 'installed' ||
                part.location.gunId !== gun.id) {
                invalid('枪械安装的配件不存在或指向其他枪械');
            }
        }
    }
    if (!Array.isArray(profile.favorites) || !profile.favorites.every(id => typeof id === 'string')) {
        invalid('收藏列表');
    }
    if (!plain(profile.plans)) {
        invalid('方案');
    }
    for (const [gunId, plans] of Object.entries(profile.plans)) {
        if (!Array.isArray(plans) || plans.length !== PLAN_COUNT) {
            invalid('枪械 ' + gunId + ' 的方案数量');
        }
        for (const [index, plan] of plans.entries()) {
            if (!plain(plan)) {
                invalid('枪械 ' + gunId + ' 的方案' + (index + 1));
            }
            validatePlanName(plan.name, '枪械 ' + gunId + ' 的方案' + (index + 1));
            if (!plain(plan.parts)) {
                invalid('枪械 ' + gunId + ' 的方案' + (index + 1) + '配件组合');
            }
            for (const [slot, defId] of Object.entries(plan.parts)) {
                if (!SLOT_KEYS.includes(slot)) {
                    invalid('方案中包含未知槽位 ' + slot);
                }
                if (defId !== null && (typeof defId !== 'string' || !defId)) {
                    invalid('方案配件定义 ID');
                }
            }
        }
    }
    if (!Array.isArray(profile.transactions) || profile.transactions.length > MAX_TRANSACTIONS) {
        invalid('交易记录');
    }
    for (const record of profile.transactions) {
        if (!plain(record) || typeof record.time !== 'string' || typeof record.type !== 'string' ||
            typeof record.name !== 'string' || !Number.isInteger(record.quantity) || record.quantity < 1 ||
            !Number.isInteger(record.gold)) {
            invalid('交易记录条目');
        }
    }
    if (typeof profile.sizesSignature !== 'string') {
        invalid('尺寸版本');
    }
    return profile;
}

// Add newly introduced gun plans, fill empty plan slots, and re-pack the
// warehouse when item sizes changed or the stored layout is no longer valid.
export function normalizeProfile(profile, catalog) {
    let changed = false;
    const favorites = [...new Set(profile.favorites)];
    if (favorites.length !== profile.favorites.length) {
        profile.favorites = favorites;
        changed = true;
    }
    for (const gun of catalog.guns) {
        if (!Object.hasOwn(profile.plans, gun.gunId)) {
            profile.plans[gun.gunId] = defaultPlans();
            changed = true;
        }
    }
    for (const plans of Object.values(profile.plans)) {
        for (const [index, plan] of plans.entries()) {
            for (const slot of SLOT_KEYS) {
                if (!Object.hasOwn(plan.parts, slot)) {
                    plan.parts[slot] = null;
                    changed = true;
                }
            }
            if (typeof plan.name !== 'string' || !plan.name.trim()) {
                plan.name = '方案' + (index + 1);
                changed = true;
            }
        }
    }
    if (profile.sizesSignature !== catalog.sizesSignature) {
        sortWarehouse(profile, catalog);
        profile.sizesSignature = catalog.sizesSignature;
        changed = true;
    } else if (!layoutIsValid(profile, catalog)) {
        sortWarehouse(profile, catalog);
        changed = true;
    }
    return changed;
}
