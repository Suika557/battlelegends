import {loadProfiles, profile as renderGunProfile} from '/studio/kit.mjs';
import * as studio from '/studio/model.mjs';
import {formatTime, paginate, signed} from '/format.mjs';
import * as ratings from '/ratings.mjs';

const TABS = [
    ['inventory', '仓库与装备'],
    ['market', '交易行'],
    ['gunsmith', '改枪台']
];
const SLOT_KEYS = Object.keys(studio.slots);
const SLOT_LABELS = studio.slots;
const SECOND_KEYS = new Set(['interval', 'reload', 'ads', 'runToFireDelay', 'aiInterval', 'hipSpreadRecoveryDelay']);
const STAT_UNITS = {
    damage: '点', head: '点', mag: '发', reserve: '发', interval: 's', reload: 's', ads: 's',
    runToFireDelay: 's', kick: '°', aimKick: '°', yaw: '±°', speed: 'cm/s', aimSpeed: 'cm/s',
    aiInterval: 's', spread: '°', falloffFirst: 'm', falloffSecond: 'm', retentionNear: '%',
    retentionMid: '%', retentionFar: '%', hipSpreadBase: '°', hipSpreadPerShot: '°',
    hipSpreadMax: '°', hipSpreadRecoveryDelay: 's', hipSpreadRecoverySpeed: '°/s'
};
const GUN_ATTRIBUTE_KEYS = [
    'damage', 'head', 'mag', 'reserve', 'interval', 'reload', 'ads', 'runToFireDelay', 'kick', 'aimKick',
    'yaw', 'speed', 'aimSpeed', 'falloffFirst', 'falloffSecond', 'retentionNear', 'retentionMid',
    'retentionFar', 'hipSpreadBase', 'hipSpreadPerShot', 'hipSpreadMax', 'hipSpreadRecoveryDelay',
    'hipSpreadRecoverySpeed', 'aiInterval', 'spread'
];
// Fractions inside the Studio side-view content. Muzzle / sight / grip /
// rear-grip positions follow the layout anchors in Studio/public/kit.mjs; body,
// barrel and magazine are approximations for the placeholder overlay.
const SLOT_ANCHORS = {
    awm: {optic:[.41,.3], muzzle:[.91,.4]},
    m249: {optic:[.38,.3], muzzle:[.91,.4], mag:[.47,.66]},
    standard: {body: [0.55, 0.42], muzzle: [0.913, 0.387], barrel: [0.69, 0.42], grip: [0.648, 0.495], rearGrip: [0.363, 0.562], stock: [0.06, 0.36], mag: [0.52, 0.75], optic: [0.389, 0.267]},
    heavy: {body: [0.55, 0.42], muzzle: [0.898, 0.349], barrel: [0.7, 0.4], grip: [0.571, 0.435], rearGrip: [0.237, 0.45], stock: [0.06, 0.36], mag: [0.5, 0.75], optic: [0.349, 0.248]},
    sks: {body: [0.55, 0.42], muzzle: [0.863, 0.322], barrel: [0.68, 0.38], grip: [0.549, 0.43], rearGrip: [0.236, 0.477], stock: [0.06, 0.36], mag: [0.5, 0.75], optic: [0.343, 0.257]}
};
const ui = {
    tab: 'inventory',
    invPage: 0,
    marketMode: 'buy',
    marketSearch: '',
    marketFavoritesOnly: false,
    marketCategory: 'all',
    sellPage: 0,
    sellSelection: new Set(),
    historyPage: 0,
    gunsmith: {
        gunId: null, slot: null, candidate: null, pending: {}, showBase: true, detailPage: 'damage',
        section: 'mod', planPreview: -1
    },
    modal: null,
    drag: null,
    gunMenu: null,
    busy: false,
    resetRequired: false,
    resetMessage: ''
};
let view = null;
let defs = new Map();
let items = new Map();
let toastTimer = null;
let slotLineFrame = 0;

const $ = selector => document.querySelector(selector);
const esc = value => String(value ?? '').replace(/[&<>"']/g, character => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
}[character]));

function num(value, decimals = 3) {
    if (!Number.isFinite(Number(value))) {
        return '—';
    }
    return String(Math.round(Number(value) * 10 ** decimals) / 10 ** decimals);
}

function definitionOf(defId) {
    return defs.get(defId);
}

function itemOf(itemId) {
    return items.get(itemId);
}

function partIdOfDef(defId) {
    return String(defId ?? '').startsWith('part:') ? String(defId).slice(5) : null;
}

function rawWeaponOfDefId(defId) {
    const def = defs.get(defId);
    if (!def || def.kind !== 'gun') {
        return null;
    }
    return (view.balance.weapons ?? []).find(weapon => weapon.id === def.gunId) ?? null;
}

function rawPartOfDefId(defId) {
    const def = defs.get(defId);
    if (!def || def.kind !== 'part') {
        return null;
    }
    return (view.balance.parts ?? []).find(part => part.id === def.partId) ?? null;
}

function priceOf(def) {
    return def?.price ?? 1;
}

function warehouseItems() {
    return view.profile.items.filter(item => item.location?.type === 'warehouse');
}

function lastPageOf(list) {
    return list.reduce((maximum, item) => Math.max(maximum, item.location?.type === 'warehouse' ? item.location.page : 0), 0);
}

function installedPartItems(gun) {
    return gun.equipped.map(id => itemOf(id)).filter(Boolean);
}

function installedPartDefs(gun) {
    return installedPartItems(gun).map(item => definitionOf(item.defId)).filter(Boolean);
}

function actualDefMap(gun) {
    const map = {};
    for (const def of installedPartDefs(gun)) {
        if (def.kind === 'part') {
            map[def.slot] = def;
        }
    }
    return map;
}

function hasUnknownInstalledParts(gun) {
    return gun.equipped.some(id => {
        const item = itemOf(id);
        return item && !definitionOf(item.defId);
    });
}

function gunCanBeSold(gun) {
    return !!definitionOf(gun.defId) && !hasUnknownInstalledParts(gun);
}

function itemCanBeSold(item) {
    if (!item || item.location?.type !== 'warehouse' || !definitionOf(item.defId)) {
        return false;
    }
    return item.kind !== 'gun' || gunCanBeSold(item);
}

function installedKnownRawIds(gun) {
    return installedPartDefs(gun).map(def => def.partId);
}

function actualPartIdMap(gun) {
    return installedPartDefs(gun).map(def => def.partId);
}

function statsFor(rawWeapon, defIds) {
    const partIds = defIds.map(partIdOfDef).filter(Boolean);
    return studio.resolve(view.balance, {...rawWeapon, equipped: partIds});
}

function statUnit(key) {
    return STAT_UNITS[key] ?? '';
}

function displayStat(stats, key) {
    const value = stats?.[key];
    if (!Number.isFinite(Number(value))) {
        return '—';
    }
    return SECOND_KEYS.has(key) ? num(Number(value) / 1000) : num(Number(value));
}

function scoreBarHtml(score, baseScore, candidateScore, showBase) {
    const base = `style="left:${Math.max(0, Math.min(100, baseScore))}%"`;
    const candidate = candidateScore === null || candidateScore === undefined ? '' :
        `<span class="candidate-mark" style="left:${Math.max(0, Math.min(100, candidateScore))}%"></span>`;
    return `<div class="score-bar"><span class="score-fill" style="width:${Math.max(0, Math.min(100, score))}%"></span>${showBase ? `<span class="base-mark" ${base}></span>` : ''}${candidate}</div>`;
}

function effectChips(part) {
    const {scores, fields} = ratings.partEffects(part);
    const all = [
        ...scores.map(effect => ({label: effect.label, tier: effect.tier, good: effect.good})),
        ...fields.map(effect => ({label: effect.label, tier: effect.tier, good: effect.good}))
    ];
    if (!all.length) {
        return '<span class="muted">无属性变化</span>';
    }
    return all.map(effect => `<span class="effect ${effect.good ? 'good' : 'bad'}"><i class="tier">${'▮'.repeat(effect.tier)}${'▯'.repeat(3 - effect.tier)}</i>${esc(effect.label)}</span>`).join('');
}

function partSwatch(def) {
    const label = SLOT_LABELS[def?.slot] ?? '配件';
    return `<div class="part-swatch" title="${esc(def?.name ?? '')}">${esc(label)}</div>`;
}

function defArt(def, {primary = false} = {}) {
    if (!def) {
        return '<div class="part-swatch">定义缺失</div>';
    }
    if (def.kind === 'gun') {
        return `<img src="${esc(def.image)}" alt="${esc(def.name)}" draggable="false">`;
    }
    return partSwatch(def);
}

function warningsBanner() {
    const warnings = view?.warnings ?? [];
    if (!warnings.length) {
        return '';
    }
    return `<div class="banner warn"><strong>提示</strong><div>${warnings.map(warning => `<div>${esc(warning)}</div>`).join('')}</div></div>`;
}

function toast(message, type = '') {
    const node = $('#toast');
    node.textContent = message;
    node.className = type;
    node.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
        node.hidden = true;
    }, 3600);
}

function setReset(message) {
    ui.resetRequired = true;
    ui.resetMessage = message || '玩家存档与上一份有效备份均已损坏。';
    ui.modal = null;
    ui.drag = null;
    renderReset();
}

function renderReset() {
    $('#tabs').innerHTML = '';
    $('#balance').textContent = '—';
    $('#view').innerHTML = `<div class="error-state">
        <h1>玩家存档需要重置</h1>
        <p>${esc(ui.resetMessage)}</p>
        <p>玩家工作台不提供重置入口。请启动策划调参工作台（Studio.bat），在「游戏分配」页点击「重置玩家资料」并完成二次确认；重置不会修改调参配置。</p>
    </div>`;
    renderModal();
}

async function readState() {
    const response = await fetch('/api/state', {cache: 'no-store'});
    const payload = await response.json();
    if (payload.resetRequired) {
        setReset(payload.error);
        return false;
    }
    if (!payload.ok) {
        throw new Error(payload.error || '无法读取玩家存档');
    }
    applyState(payload.state);
    return true;
}

function applyState(next) {
    view = next;
    defs = new Map((view.catalog?.items ?? []).map(def => [def.id, def]));
    items = new Map((view.profile?.items ?? []).map(item => [item.id, item]));
    ui.resetRequired = false;
    sanitizeUi();
    render();
}

async function postAction(path, body) {
    const response = await fetch('/api/' + path, {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify(body ?? {})
    });
    let payload;
    try {
        payload = await response.json();
    } catch {
        throw new Error('服务器返回了无法解析的内容');
    }
    if (payload.resetRequired) {
        setReset(payload.error);
        const error = new Error(payload.error || '玩家存档需要重置');
        error.resetRequired = true;
        throw error;
    }
    if (!response.ok || !payload.ok) {
        const error = new Error(payload.error || '操作失败');
        error.code = payload.code;
        error.deficit = payload.deficit;
        throw error;
    }
    applyState(payload.state);
    return payload.result;
}

async function submit(fn) {
    if (ui.busy) {
        return false;
    }
    ui.busy = true;
    try {
        await fn();
        return true;
    } catch (error) {
        if (!error.resetRequired) {
            toast(error.message, 'error');
        }
        return false;
    } finally {
        ui.busy = false;
    }
}

function selectedGunFor(gun) {
    return ui.gunsmith.gunId === gun.id;
}

function ownedGuns() {
    const list = [];
    const equipped = view.profile.equipment;
    for (let slot = 0; slot < 2; slot++) {
        const gun = equipped[slot] ? itemOf(equipped[slot]) : null;
        if (gun) {
            list.push({gun, place: slot});
        }
    }
    const stored = warehouseItems().filter(item => item.kind === 'gun')
        .sort((a, b) => a.location.page - b.location.page || a.location.y - b.location.y || a.location.x - b.location.x);
    for (const gun of stored) {
        list.push({gun, place: null});
    }
    return list;
}

function slotAccessible(slot, rawWeapon, actualIds) {
    if (!rawWeapon) {
        return false;
    }
    const sks = studio.family(rawWeapon) === 'sks';
    if (slot === 'body') {
        return sks;
    }
    if (sks && slot === 'mag') {
        return false;
    }
    try {
        return studio.openSlots({...rawWeapon, equipped: actualIds}, view.balance.parts).includes(slot);
    } catch {
        return false;
    }
}

function slotLockReason(slot, rawWeapon, actualIds) {
    if (!rawWeapon) {
        return '枪械定义不可用';
    }
    const sks = studio.family(rawWeapon) === 'sks';
    if (!sks && slot === 'body') {
        return '该枪没有枪身配件槽';
    }
    if (sks && slot === 'mag') {
        return 'SKS 弹匣固定，不能更换';
    }
    if (!slotAccessible(slot, rawWeapon, actualIds)) {
        return sks ? '需先安装 SKS 先进枪身' : '此枪型不支持该槽位';
    }
    return '';
}

function defaultSlotFor(rawWeapon, actualIds) {
    const order = ['optic', 'muzzle', 'grip', 'rearGrip', 'stock', 'barrel', 'mag', 'body'];
    return order.find(slot => slotAccessible(slot, rawWeapon, actualIds)) ?? 'optic';
}

function defaultSlotLabel(slot, rawWeapon) {
    const sks = rawWeapon && studio.family(rawWeapon) === 'sks';
    if (rawWeapon?.id === 'm249' && slot === 'mag') return '原厂弹箱';
    if (sks && slot === 'body') {
        return '原厂木托';
    }
    if (sks && slot === 'mag') {
        return '固定弹匣';
    }
    if (slot === 'body' && !sks) {
        return '不适用';
    }
    return '原厂 / 空';
}

function sanitizeGunsmith() {
    if (!view) {
        return;
    }
    const gs = ui.gunsmith;
    if (!['mod', 'plans'].includes(gs.section)) {
        gs.section = 'mod';
    }
    if (!Number.isInteger(gs.planPreview) || gs.planPreview < -1 || gs.planPreview > 4) {
        gs.planPreview = -1;
    }
    const owned = ownedGuns();
    if (!gs.gunId || !owned.some(entry => entry.gun.id === gs.gunId)) {
        gs.gunId = owned[0]?.gun.id ?? null;
        gs.slot = null;
        gs.candidate = null;
        gs.pending = {};
        gs.planPreview = -1;
    }
    const gun = itemOf(gs.gunId);
    if (!gun) {
        gs.slot = null;
        gs.candidate = null;
        gs.pending = {};
        gs.planPreview = -1;
        return;
    }
    const rawWeapon = rawWeaponOfDefId(gun.defId);
    if (!rawWeapon) {
        gs.slot = null;
        gs.candidate = null;
        gs.pending = {};
        gs.planPreview = -1;
        return;
    }
    const actual = actualDefMap(gun);
    const actualIds = actualPartIdMap(gun);
    for (const [slot, defId] of Object.entries(gs.pending)) {
        const def = defs.get(defId);
        const rawPart = def ? rawPartOfDefId(defId) : null;
        if (!def || def.kind !== 'part' || def.slot !== slot || !rawPart ||
            !studio.fits(rawWeapon, rawPart) || !slotAccessible(slot, rawWeapon, actualIds) ||
            actual[slot]?.id === defId) {
            delete gs.pending[slot];
        }
    }
    if (!gs.slot || !slotAccessible(gs.slot, rawWeapon, actualIds)) {
        gs.slot = defaultSlotFor(rawWeapon, actualIds);
        gs.candidate = null;
    }
    if (gs.candidate) {
        const def = defs.get(gs.candidate);
        const rawPart = def ? rawPartOfDefId(gs.candidate) : null;
        if (!def || def.kind !== 'part' || def.slot !== gs.slot || !rawPart ||
            !studio.fits(rawWeapon, rawPart) || !slotAccessible(gs.slot, rawWeapon, actualIds) ||
            actual[gs.slot]?.id === gs.candidate) {
            gs.candidate = null;
        }
    }
    if (!SLOT_KEYS.includes(gs.detailPage)) {
        gs.detailPage = 'damage';
    }
    const plans = view.profile.plans?.[rawWeapon.id];
    if (!Array.isArray(plans) || gs.planPreview >= plans.length ||
        (gs.planPreview >= 0 && (!plans[gs.planPreview] || planIsEmpty(plans[gs.planPreview])))) {
        gs.planPreview = -1;
    }
}

function sanitizeUi() {
    if (!view) {
        return;
    }
    const warehouse = warehouseItems();
    const lastPage = lastPageOf(warehouse);
    if (ui.invPage > lastPage) {
        ui.invPage = lastPage;
    }
    if (ui.invPage < 0) {
        ui.invPage = 0;
    }
    if (ui.sellPage > lastPage) {
        ui.sellPage = lastPage;
        ui.sellSelection.clear();
    }
    if (ui.sellPage < 0) {
        ui.sellPage = 0;
    }
    const validSelection = new Set(warehouse.filter(item => item.location.page === ui.sellPage && itemCanBeSold(item)).map(item => item.id));
    for (const id of [...ui.sellSelection]) {
        if (!validSelection.has(id)) {
            ui.sellSelection.delete(id);
        }
    }
    const historyPages = Math.max(1, Math.ceil(view.profile.transactions.length / 20));
    if (ui.historyPage >= historyPages) {
        ui.historyPage = historyPages - 1;
    }
    if (ui.historyPage < 0) {
        ui.historyPage = 0;
    }
    if (ui.modal) {
        if (ui.modal.type === 'market' && !defs.has(ui.modal.defId)) {
            ui.modal = null;
        } else if (ui.modal.type === 'equip' && !itemOf(ui.modal.gunId)) {
            ui.modal = null;
        } else if (ui.modal.type === 'sellGun') {
            const gun = itemOf(ui.modal.gunId);
            if (!gun || gun.location?.type !== 'warehouse') {
                ui.modal = null;
            } else {
                const allowed = new Set([gun.id, ...gun.equipped]);
                for (const id of [...ui.modal.selected]) {
                    if (!allowed.has(id)) {
                        ui.modal.selected.delete(id);
                    }
                }
            }
        } else if (ui.modal.type === 'detail') {
            const gun = itemOf(ui.modal.gunId);
            if (!gun || !rawWeaponOfDefId(gun.defId)) {
                ui.modal = null;
            }
        } else if (ui.modal.type === 'savePlan') {
            const gun = itemOf(ui.modal.gunId);
            if (!gun || !rawWeaponOfDefId(gun.defId) || !Array.isArray(view.profile.plans?.[ui.modal.gunBaseId])) {
                ui.modal = null;
            }
        } else if (ui.modal.type === 'planManage') {
            const gun = itemOf(ui.modal.gunId);
            if (!gun || !rawWeaponOfDefId(gun.defId)) {
                ui.modal = null;
            }
        } else if (ui.modal.type === 'weaponDetail') {
            const gun = itemOf(ui.modal.gunId);
            if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse' || !rawWeaponOfDefId(gun.defId)) {
                ui.modal = null;
            }
        }
    }
    if (ui.gunMenu) {
        const gun = itemOf(ui.gunMenu.gunId);
        if (ui.tab !== 'inventory' || !gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse' || !definitionOf(gun.defId)) {
            ui.gunMenu = null;
        }
    }
    sanitizeGunsmith();
}

function render() {
    if (!view) {
        return;
    }
    if (ui.resetRequired) {
        ui.gunMenu = null;
        renderGunMenu();
        renderReset();
        return;
    }
    $('#tabs').innerHTML = TABS.map(([key, label]) =>
        `<button type="button" data-action="tab" data-tab="${key}" class="${ui.tab === key ? 'active' : ''}">${label}</button>`).join('');
    $('#balance').textContent = view.profile.balance.toLocaleString('zh-CN');
    $('#view').innerHTML = ui.tab === 'inventory' ? renderInventory() :
        ui.tab === 'market' ? renderMarket() : renderGunsmith();
    renderModal();
    renderGunMenu();
    if (ui.tab === 'gunsmith') {
        scheduleSlotLines();
    }
}

function primarySlotHtml(slotIndex) {
    const gunId = view.profile.equipment[slotIndex];
    const gun = gunId ? itemOf(gunId) : null;
    if (!gun) {
        return `<div class="primary-slot empty" data-slot="${slotIndex}"><div class="empty-line"><b>主武器 ${slotIndex + 1} · 空</b><small>拖仓库枪械到这里，或单击枪械后在菜单选择装备</small></div></div>`;
    }
    const def = definitionOf(gun.defId);
    const partDefs = installedPartItems(gun).map(item => ({item, def: definitionOf(item.defId)}));
    let image = def?.image ?? '/rifle.svg';
    if (partDefs.some(entry => entry.def?.visual === 'Advanced')) {
        image = '/sks-advanced.svg';
    }
    const chips = partDefs.length ? partDefs.map(entry =>
        `<span class="chip">${entry.def ? esc(entry.def.name) : '定义缺失（待处理）'}</span>`).join('') :
        '<span class="chip">原厂配置</span>';
    return `<div class="primary-slot" data-slot="${slotIndex}">
        <div class="slot-art"><img src="${esc(image)}" alt="" draggable="false"></div>
        <div class="slot-info">
            <div class="row"><span class="pill">主武器 ${slotIndex + 1}</span></div>
            <h3>${def ? esc(def.name) : '枪械定义缺失（待处理）'}</h3>
            <div class="slot-chips">${chips}</div>
            <div class="slot-actions">
                <button type="button" class="small" data-action="unequip" data-slot="${slotIndex}">卸回仓库</button>
                <button type="button" class="small" data-action="open-gunsmith" data-id="${gun.id}">改装</button>
            </div>
        </div>
    </div>`;
}

function warehouseItemHtml(item, mode) {
    const def = definitionOf(item.defId);
    const loc = item.location;
    const size = def ? {w: def.w, h: def.h} : {w: 1, h: 1};
    const unknown = !def;
    const blocked = mode === 'sell' ? !itemCanBeSold(item) : false;
    const blockedByParts = blocked && !unknown;
    const canToggle = mode === 'sell' && !blocked && !unknown;
    const selected = mode === 'sell' && ui.sellSelection.has(item.id);
    const classes = ['wh-item', item.kind, unknown ? 'pending' : '', blockedByParts ? 'blocked' : '',
        selected ? 'selected' : '', mode === 'sell' && manageableSell(item) ? 'sellable' : ''].filter(Boolean).join(' ');
    const style = `left:calc(var(--cell) * ${loc.x} + 1px);top:calc(var(--cell) * ${loc.y} + 1px);width:calc(var(--cell) * ${size.w} - 3px);height:calc(var(--cell) * ${size.h} - 3px);`;
    const title = unknown
        ? `定义缺失：${item.defId}（实例已保留，暂不能改装或出售）`
        : `${def.name}${item.kind === 'gun' && item.equipped.length ? ` · 已安装 ${item.equipped.length} 个额外配件` : ''} · ${def.w}×${def.h} 格${blockedByParts ? ' · 含定义缺失的配件，暂不能出售' : ''}`;
    const extra = [];
    if (mode === 'inventory') {
        extra.push('data-draggable="true"');
    }
    if (canToggle) {
        extra.push(`data-action="sell-toggle" data-id="${item.id}"`);
    }
    if (mode === 'sell' && item.kind === 'gun' && !blocked) {
        extra.push('data-gun="true"');
    }
    const checkbox = mode === 'sell'
        ? `<span class="sell-check" aria-hidden="true">${selected ? '✓' : ''}</span>` : '';
    const expand = mode === 'sell' && item.kind === 'gun' && !blocked
        ? `<button type="button" class="small ghost expand-btn" data-action="sell-expand" data-id="${item.id}" title="展开枪本体及额外配件">展开</button>` : '';
    const sub = unknown ? '<span class="item-sub">待处理</span>' :
        item.kind === 'gun' && item.equipped.length ? `<span class="item-sub">+${item.equipped.length}</span>` : '';
    const art = unknown ? '<div class="part-swatch">定义缺失</div>' : defArt(def);
    return `<div class="${classes}" data-item-id="${item.id}" ${extra.join(' ')} style="${style}" title="${esc(title)}">
        ${checkbox}${sub}
        <div class="item-art">${art}</div>
        <div class="item-name">${def ? esc(def.name) : '定义缺失'}</div>
        ${expand}
    </div>`;
}

function manageableSell(item) {
    return item.location?.type === 'warehouse' && itemCanBeSold(item);
}

function warehouseGridHtml(list, page, mode) {
    const pageItems = list.filter(item => item.location?.type === 'warehouse' && item.location.page === page);
    const emptyText = list.length === 0
        ? '仓库为空 · 请前往交易行购买枪械和配件'
        : '本页为空 · 可点击「一键整理」重排全部仓库';
    return `<div class="cells">${'<i></i>'.repeat(50)}</div>
        ${pageItems.map(item => warehouseItemHtml(item, mode)).join('')}
        ${pageItems.length === 0 ? `<div class="wh-empty">${emptyText}</div>` : ''}`;
}

function renderInventory() {
    const warehouse = warehouseItems();
    const lastPage = lastPageOf(warehouse);
    if (ui.invPage > lastPage) {
        ui.invPage = lastPage;
    }
    const bothEmpty = !view.profile.equipment[0] && !view.profile.equipment[1];
    return `<div class="view-head">
        <div><h1>仓库与装备</h1><p>每页 10×5 格，无限分页。拖拽移动或交换；在屏幕左右边缘停留 0.5 秒可翻页。每次操作自动保存。</p></div>
        <div class="toolbar"><span class="pill">自动保存</span><button type="button" data-action="sell-entry">出售</button><button type="button" data-action="tab" data-tab="market">前往交易行</button></div>
    </div>
    ${warningsBanner()}
    <div class="loadout">${primarySlotHtml(0)}${primarySlotHtml(1)}</div>
    ${bothEmpty ? '<div class="banner warn"><strong>提示</strong><div>主武器 1 和 2 均为空。两槽都空的仓库状态合法，但正式对局无法进入（由 UE 端限制）。</div></div>' : ''}
    <section class="panel warehouse-panel">
        <div class="panel-head">
            <div><h2>仓库</h2><span class="muted">${warehouse.length} 件 · 第 ${ui.invPage + 1} / ${lastPage + 1} 页</span></div>
            <div class="toolbar">
                <div class="pager">
                    <button type="button" class="small" data-action="inv-prev" ${ui.invPage <= 0 ? 'disabled' : ''}>上一页</button>
                    <b>${ui.invPage + 1} / ${lastPage + 1}</b>
                    <button type="button" class="small" data-action="inv-next" ${ui.invPage >= lastPage ? 'disabled' : ''}>下一页</button>
                </div>
                <button type="button" data-action="sort-inventory">一键整理</button>
            </div>
        </div>
        <div class="warehouse-wrap">
            <div class="warehouse" id="inventory-grid" data-page="${ui.invPage}">${warehouseGridHtml(warehouse, ui.invPage, 'inventory')}</div>
        </div>
        <div class="drop-hint">单击枪械打开菜单（详情页 / 装备 / 出售 / 改装）；把枪拖到主武器槽可直接装备，槽内原枪连同配件回仓。把仓库配件拖到枪上可直接安装，槽位冲突时原配件自动回仓。拖到仓库已占区域时交换，要求双方都能放入对方原位置，失败标红并复原。</div>
    </section>`;
}

/* ---------- Inventory pointer dragging ---------- */

function dragCellContext(drag) {
    if (!drag || !drag.dragging || !view) {
        return null;
    }
    const grid = $('#inventory-grid');
    if (!grid) {
        return null;
    }
    const rect = grid.getBoundingClientRect();
    const cellW = rect.width / 10;
    const cellH = rect.height / 5;
    return {grid, rect, cellW, cellH};
}

function previewValidity(item, page, x, y) {
    const def = definitionOf(item.defId);
    const size = def ? {w: def.w, h: def.h} : {w: 1, h: 1};
    if (x < 0 || y < 0 || x + size.w > 10 || y + size.h > 5) {
        return false;
    }
    const target = {x, y, w: size.w, h: size.h};
    const others = warehouseItems().filter(other => other.id !== item.id && other.location.page === page);
    const overlap = (a, b) => a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
    const rectFor = other => {
        const otherDef = definitionOf(other.defId);
        return {page: other.location.page, x: other.location.x, y: other.location.y,
            w: otherDef?.w ?? 1, h: otherDef?.h ?? 1};
    };
    const overlaps = others.filter(other => {
        const r = rectFor(other);
        return r.page === page && overlap(target, r);
    });
    if (!overlaps.length) {
        return true;
    }
    if (overlaps.length > 1) {
        return false;
    }
    const other = overlaps[0];
    const otherRect = rectFor(other);
    const originalPage = item.location.page;
    const originalRect = {page: originalPage, x: item.location.x, y: item.location.y, w: size.w, h: size.h};
    const free = rect => {
        if (rect.x < 0 || rect.y < 0 || rect.x + rect.w > 10 || rect.y + rect.h > 5) {
            return false;
        }
        return !others.some(candidate => {
            if (candidate.id === other.id) {
                return false;
            }
            const candidateRect = rectFor(candidate);
            return candidateRect.page === rect.page && overlap(rect, candidateRect);
        });
    };
    return free({page: otherRect.page, x: otherRect.x, y: otherRect.y, w: size.w, h: size.h}) &&
        free({page: originalPage, x: originalRect.x, y: originalRect.y, w: otherRect.w, h: otherRect.h});
}

function updateDropPreview(event) {
    const drag = ui.drag;
    if (!drag || !drag.dragging) {
        return;
    }
    const context = dragCellContext(drag);
    const grid = context?.grid;
    const host = grid;
    if (!host) {
        return;
    }
    let preview = host.querySelector('.drop-preview');
    const target = dropTarget(event);
    if (!target) {
        if (preview) {
            preview.remove();
        }
        return;
    }
    if (!preview) {
        preview = document.createElement('div');
        preview.className = 'drop-preview';
        host.appendChild(preview);
    }
    const item = itemOf(drag.itemId);
    if (!item) {
        return;
    }
    const def = definitionOf(item.defId);
    const size = def ? {w: def.w, h: def.h} : {w: 1, h: 1};
    preview.style.left = `calc(var(--cell) * ${target.x} + 1px)`;
    preview.style.top = `calc(var(--cell) * ${target.y} + 1px)`;
    preview.style.width = `calc(var(--cell) * ${size.w} - 3px)`;
    preview.style.height = `calc(var(--cell) * ${size.h} - 3px)`;
    preview.classList.toggle('bad', !previewValidity(item, target.page, target.x, target.y));
}

function dropTarget(event, activeDrag = ui.drag) {
    const drag = activeDrag;
    const context = dragCellContext(drag);
    if (!context) {
        return null;
    }
    const {rect, cellW, cellH} = context;
    if (event.clientX < rect.left || event.clientX > rect.right || event.clientY < rect.top || event.clientY > rect.bottom) {
        return null;
    }
    const item = itemOf(drag.itemId);
    const def = definitionOf(item?.defId);
    if (!def) {
        return null;
    }
    const column = Math.floor((event.clientX - rect.left) / cellW);
    const row = Math.floor((event.clientY - rect.top) / cellH);
    const x = Math.max(0, Math.min(10 - def.w, column - drag.grabX));
    const y = Math.max(0, Math.min(5 - def.h, row - drag.grabY));
    return {page: ui.invPage, x, y};
}

function beginDrag(event) {
    if (!ui.drag || ui.drag.dragging) {
        return;
    }
    const drag = ui.drag;
    drag.dragging = true;
    const source = itemOf(drag.itemId);
    const def = definitionOf(source?.defId);
    const sourceEl = drag.sourceEl;
    const width = sourceEl ? sourceEl.getBoundingClientRect().width : (def?.w ?? 1) * 58;
    const height = sourceEl ? sourceEl.getBoundingClientRect().height : (def?.h ?? 1) * 58;
    const ghost = document.createElement('div');
    ghost.className = 'drag-ghost ' + (source?.kind ?? '');
    ghost.style.width = width + 'px';
    ghost.style.height = height + 'px';
    ghost.innerHTML = sourceEl ? sourceEl.innerHTML : '';
    const menu = ghost.querySelector('.expand-btn');
    if (menu) {
        menu.remove();
    }
    document.body.appendChild(ghost);
    drag.ghost = ghost;
    drag.pixelOffsetX = drag.startX - (sourceEl?.getBoundingClientRect().left ?? event.clientX);
    drag.pixelOffsetY = drag.startY - (sourceEl?.getBoundingClientRect().top ?? event.clientY);
    drag.ghost.style.left = (event.clientX - drag.pixelOffsetX) + 'px';
    drag.ghost.style.top = (event.clientY - drag.pixelOffsetY) + 'px';
    if (sourceEl) {
        sourceEl.classList.add('dragging');
    }
    document.body.classList.add('is-dragging');
}

function edgeTurn(event) {
    const drag = ui.drag;
    if (!drag || !drag.dragging) {
        return;
    }
    const threshold = 30;
    let direction = 0;
    if (event.clientX <= threshold && ui.invPage > 0) {
        direction = -1;
    } else if (event.clientX >= window.innerWidth - threshold && ui.invPage < lastPageOf(warehouseItems())) {
        direction = 1;
    }
    if (direction === drag.edgeDirection) {
        return;
    }
    clearTimeout(drag.edgeTimer);
    drag.edgeTimer = null;
    drag.edgeDirection = direction;
    if (!direction) {
        return;
    }
    drag.edgeTimer = setTimeout(() => {
        const active = ui.drag;
        if (!active || !active.dragging || !active.edgeTimer) {
            return;
        }
        const targetPage = ui.invPage + direction;
        if (targetPage < 0 || targetPage > lastPageOf(warehouseItems())) {
            return;
        }
        ui.invPage = targetPage;
        active.edgeTimer = null;
        active.edgeDirection = 0;
        render();
    }, 500);
}

function removePreview() {
    const preview = document.querySelector('.drop-preview');
    if (preview) {
        preview.remove();
    }
}

function onPointerDown(event) {
    if (event.button !== 0 || ui.tab !== 'inventory' || ui.resetRequired || ui.busy) {
        return;
    }
    const element = event.target.closest?.('.wh-item[data-draggable="true"]');
    if (!element) {
        return;
    }
    const item = itemOf(element.dataset.itemId);
    const grid = element.closest('.warehouse');
    if (!item || !grid || !definitionOf(item.defId)) {
        return;
    }
    const elementRect = element.getBoundingClientRect();
    const gridRect = grid.getBoundingClientRect();
    const cellW = gridRect.width / 10;
    const cellH = gridRect.height / 5;
    ui.drag = {
        itemId: item.id,
        startPage: ui.invPage,
        startX: event.clientX,
        startY: event.clientY,
        grabX: Math.max(0, Math.min(9, Math.floor((event.clientX - elementRect.left) / cellW))),
        grabY: Math.max(0, Math.min(4, Math.floor((event.clientY - elementRect.top) / cellH))),
        dragging: false,
        ghost: null,
        edgeTimer: null,
        edgeDirection: 0,
        pixelOffsetX: 0,
        pixelOffsetY: 0,
        sourceEl: element
    };
    event.preventDefault();
}

function onPointerMove(event) {
    const drag = ui.drag;
    if (!drag) {
        return;
    }
    if (!drag.dragging && Math.hypot(event.clientX - drag.startX, event.clientY - drag.startY) > 6) {
        beginDrag(event);
    }
    if (!drag.dragging) {
        return;
    }
    if (drag.ghost) {
        drag.ghost.style.left = (event.clientX - drag.pixelOffsetX) + 'px';
        drag.ghost.style.top = (event.clientY - drag.pixelOffsetY) + 'px';
    }
    updateDropPreview(event);
    edgeTurn(event);
}

function flashItem(itemId) {
    const element = document.querySelector(`.wh-item[data-item-id="${typeof CSS !== 'undefined' && CSS.escape ? CSS.escape(itemId) : itemId}"]`);
    if (element) {
        element.classList.add('flash-bad');
        setTimeout(() => element.classList.remove('flash-bad'), 800);
    }
}

function primarySlotIndexAtPoint(x, y) {
    const element = document.elementFromPoint(x, y);
    const slot = element?.closest?.('.primary-slot[data-slot]');
    return slot ? Number(slot.dataset.slot) : -1;
}

function warehouseGunAtPoint(x, y) {
    const element = document.elementFromPoint(x, y);
    const gun = element?.closest?.('.wh-item.gun[data-item-id]');
    return gun?.dataset.itemId ?? null;
}

async function dragEquipGun(item, slot) {
    ui.busy = true;
    try {
        const result = await postAction('equip', {gunId: item.id, slot});
        toast(result.returnedGunId ? `已装备到主武器 ${slot + 1}，原枪已连同配件回仓` : `已装备到主武器 ${slot + 1}`, 'ok');
    } catch (error) {
        if (!error.resetRequired) {
            toast(error.message, 'error');
        }
        requestAnimationFrame(() => flashItem(item.id));
    } finally {
        ui.busy = false;
    }
}

async function dragInstallPart(item, gunId) {
    const targetGun = itemOf(gunId);
    if (!targetGun || targetGun.kind !== 'gun') {
        toast('目标枪械已不存在', 'error');
        return;
    }
    if (!rawWeaponOfDefId(targetGun.defId)) {
        toast('目标枪械定义当前不可用', 'error');
        return;
    }
    ui.busy = true;
    try {
        const result = await postAction('install', {gunId, defId: item.defId, partId: item.id});
        toast(result.removedPartIds?.length ? '已安装配件，原配件已退回仓库' : '已安装配件', 'ok');
    } catch (error) {
        if (!error.resetRequired) {
            toast(error.message, 'error');
        }
        requestAnimationFrame(() => flashItem(item.id));
    } finally {
        ui.busy = false;
    }
}

async function onPointerUp(event) {
    const drag = ui.drag;
    if (!drag) {
        return;
    }
    const dragging = drag.dragging;
    const target = dragging ? dropTarget(event, drag) : null;
    clearTimeout(drag.edgeTimer);
    if (drag.sourceEl?.isConnected) {
        drag.sourceEl.classList.remove('dragging');
    }
    ui.drag = null;
    removePreview();
    document.body.classList.remove('is-dragging');
    if (drag.ghost) {
        drag.ghost.remove();
    }
    const item = itemOf(drag.itemId);
    if (!dragging) {
        if (item && item.kind === 'gun' && definitionOf(item.defId)) {
            closeGunMenu();
            openGunMenu(item.id, event.clientX, event.clientY);
        }
        return;
    }
    if (!item || ui.busy) {
        return;
    }

    // Drop onto either primary weapon slot: guns equip (replacing the old
    // gun with its attachments back into the warehouse), parts install into
    // the gun currently in that slot.
    const slotIndex = primarySlotIndexAtPoint(event.clientX, event.clientY);
    if (slotIndex >= 0) {
        if (item.kind === 'gun') {
            await dragEquipGun(item, slotIndex);
        } else if (item.kind === 'part') {
            const equippedGunId = view.profile.equipment[slotIndex];
            if (!equippedGunId) {
                toast('主武器槽为空，无法安装配件', 'error');
            } else {
                await dragInstallPart(item, equippedGunId);
            }
        }
        return;
    }

    // A part dropped directly on a gun item installs into that gun instead of
    // swapping warehouse cells. Conflicts are resolved atomically by the API.
    if (item.kind === 'part') {
        const targetGunId = warehouseGunAtPoint(event.clientX, event.clientY);
        if (targetGunId) {
            await dragInstallPart(item, targetGunId);
            return;
        }
    }

    if (!target) {
        return;
    }
    if (item.location.page === target.page && item.location.x === target.x && item.location.y === target.y) {
        return;
    }
    ui.busy = true;
    try {
        await postAction('move', {itemId: drag.itemId, page: target.page, x: target.x, y: target.y});
    } catch (error) {
        ui.busy = false;
        if (!error.resetRequired) {
            toast(error.message, 'error');
        }
        if (drag.startPage !== undefined && ui.invPage !== drag.startPage) {
            ui.invPage = drag.startPage;
            render();
        }
        requestAnimationFrame(() => flashItem(drag.itemId));
        return;
    }
    ui.busy = false;
}

function onPointerCancel() {
    const drag = ui.drag;
    if (!drag) {
        return;
    }
    clearTimeout(drag.edgeTimer);
    if (drag.ghost) {
        drag.ghost.remove();
    }
    ui.drag = null;
    removePreview();
    document.body.classList.remove('is-dragging');
    render();
}

/* ---------- Modal framework ---------- */

function openEquipModal(gunId) {
    const gun = itemOf(gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse') {
        return;
    }
    ui.modal = {type: 'equip', gunId};
    renderModal();
}

function closeGunMenu() {
    ui.gunMenu = null;
    renderGunMenu();
}

function openGunMenu(gunId, x, y) {
    const gun = itemOf(gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse' || !definitionOf(gun.defId)) {
        return;
    }
    ui.gunMenu = {gunId, x, y};
    renderGunMenu();
}

function renderGunMenu() {
    const host = $('#gun-menu');
    if (!host) {
        return;
    }
    if (!view || ui.resetRequired || !ui.gunMenu || ui.tab !== 'inventory') {
        host.hidden = true;
        host.innerHTML = '';
        if (ui.gunMenu && ui.tab !== 'inventory') {
            ui.gunMenu = null;
        }
        return;
    }
    const gun = itemOf(ui.gunMenu.gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse' || !definitionOf(gun.defId)) {
        ui.gunMenu = null;
        host.hidden = true;
        host.innerHTML = '';
        return;
    }
    const canEquip = !view.profile.equipment[0] || !view.profile.equipment[1];
    const entries = [
        ['gun-menu-detail', '详情页'],
        ...(canEquip ? [['gun-menu-equip', '装备']] : []),
        ['gun-menu-sell', '出售'],
        ['gun-menu-gunsmith', '改装']
    ];
    host.innerHTML = entries.map(([action, label]) =>
        `<button type="button" role="menuitem" class="gun-menu-item" data-action="${action}" data-id="${gun.id}">${label}</button>`).join('');
    host.hidden = false;
    const width = 184;
    const height = entries.length * 40 + 12;
    const left = Math.max(8, Math.min(ui.gunMenu.x, window.innerWidth - width - 8));
    const top = Math.max(8, Math.min(ui.gunMenu.y, window.innerHeight - height - 8));
    host.style.left = left + 'px';
    host.style.top = top + 'px';
}

function closeModal() {
    ui.modal = null;
    renderModal();
}

function renderModal() {
    const dialog = $('#modal');
    if (!dialog) {
        return;
    }
    // Keep the same live region and its timeout across dialog re-renders.
    const notice = $('#toast');
    if (dialog.contains(notice)) {
        document.body.append(notice);
    }
    if (!view || ui.resetRequired || !ui.modal) {
        if (dialog.open) {
            dialog.close();
        }
        dialog.innerHTML = '';
        dialog.className = 'modal';
        return;
    }
    const modal = ui.modal;
    const sizes = {detail: 'detail', market: 'wide', sellGun: 'wide', savePlan: 'plan-save', planManage: 'plan-manage', weaponDetail: 'weapon-detail'};
    dialog.className = 'modal ' + (modal.size ?? sizes[modal.type] ?? '');
    dialog.innerHTML = modalHtml(modal);
    dialog.append(notice);
    if (!dialog.open) {
        dialog.showModal();
    }
}

function modalHead(title, subtitle = '') {
    return `<div class="modal-head"><div><h2>${esc(title)}</h2>${subtitle ? `<p>${subtitle}</p>` : ''}</div>
        <button type="button" class="modal-close" data-action="modal-close" aria-label="关闭">×</button></div>`;
}

function modalWrapper(inner, {size = '', head = ''} = {}) {
    return `<div class="modal-card">${head}${inner}</div>`;
}

/* ---------- Market: purchase / sell / history ---------- */

function purchaseDefs() {
    const query = ui.marketSearch.trim().toLowerCase();
    return (view.catalog?.items ?? []).filter(def => {
        if (ui.marketCategory === 'panels' ? !Object.hasOwn(studio.panels,def.slot) : ui.marketCategory !== 'all' && def.kind !== ui.marketCategory) {
            return false;
        }
        if (ui.marketFavoritesOnly && !view.profile.favorites.includes(def.id)) {
            return false;
        }
        if (query && !def.name.toLowerCase().includes(query)) {
            return false;
        }
        return true;
    });
}

function productCardsHtml(list) {
    if (!list.length) {
        return '<div class="empty-list">没有符合条件的商品</div>';
    }
    return list.map(def => `<button type="button" class="product-card" data-action="open-market" data-id="${esc(def.id)}">
        <div class="product-art">${defArt(def)}</div>
        <div class="product-name">${esc(def.name)}</div>
        <div class="product-meta">
            <span>${def.kind === 'gun' ? '枪械' : (SLOT_LABELS[def.slot] ?? '配件')}</span>
            <span class="price">${priceOf(def)} 金币</span>
        </div>
    </button>`).join('');
}

function renderPurchase() {
    const list = purchaseDefs();
    const categories = [['all', '全部'], ['gun', '枪械'], ['part', '配件'], ['panels', '贴片与导轨']];
    return `<div class="market-layout">
        <aside class="market-side">
            <h3>名称搜索</h3>
            <div class="search-row"><input id="market-search" type="search" placeholder="输入物品名称" value="${esc(ui.marketSearch)}" autocomplete="off" spellcheck="false"></div>
            <h3>收藏</h3>
            <button type="button" class="side-filter ${ui.marketFavoritesOnly ? 'active' : ''}" data-action="market-favorite-filter">${ui.marketFavoritesOnly ? '★ 仅看收藏' : '☆ 仅看收藏'}</button>
            <h3>分类</h3>
            ${categories.map(([key, label]) => `<button type="button" class="side-filter ${ui.marketCategory === key ? 'active' : ''}" data-action="market-category" data-id="${key}">${label}</button>`).join('')}
            <p class="muted" style="margin-top:14px">枪械和额外配件均为 1 金币。原厂件随枪自带，不单卖。每次确认只购买 1 件并自动入库。</p>
        </aside>
        <div class="market-main">
            <div class="market-topbar"><h2>购买</h2><span class="muted" id="purchase-count">显示 ${list.length} 件商品</span></div>
            <div class="product-grid" id="product-grid">${productCardsHtml(list)}</div>
        </div>
    </div>`;
}

function updatePurchaseList() {
    const grid = $('#product-grid');
    if (!grid) {
        return;
    }
    const list = purchaseDefs();
    grid.innerHTML = productCardsHtml(list);
    const count = $('#purchase-count');
    if (count) {
        count.textContent = `显示 ${list.length} 件商品`;
    }
}

function selectionSummary(ids) {
    const summary = {gunCount: 0, partCount: 0, gold: 0, pieceCount: 0};
    for (const id of ids) {
        const item = itemOf(id);
        if (!item || item.location?.type !== 'warehouse') {
            continue;
        }
        const def = definitionOf(item.defId);
        if (!def) {
            continue;
        }
        if (item.kind === 'gun') {
            summary.gunCount++;
            summary.gold += priceOf(def);
            summary.pieceCount++;
            for (const partId of item.equipped) {
                const part = itemOf(partId);
                const partDef = part ? definitionOf(part.defId) : null;
                if (!partDef) {
                    continue;
                }
                summary.partCount++;
                summary.gold += priceOf(partDef);
                summary.pieceCount++;
            }
        } else {
            summary.partCount++;
            summary.gold += priceOf(def);
            summary.pieceCount++;
        }
    }
    return summary;
}

function renderSell() {
    const warehouse = warehouseItems();
    const lastPage = lastPageOf(warehouse);
    if (ui.sellPage > lastPage) {
        ui.sellPage = lastPage;
        ui.sellSelection.clear();
    }
    const summary = selectionSummary(ui.sellSelection);
    const equipped = view.profile.equipment.filter(Boolean).length;
    return `<div class="sell-page">
        <div class="sell-summary">
            <div>已选：枪 <b>${summary.gunCount}</b> 把，配件 <b>${summary.partCount}</b> 件；预计收入 <b>${summary.gold}</b> 金币</div>
            <div class="toolbar">
                <button type="button" class="small" data-action="sell-clear" ${ui.sellSelection.size ? '' : 'disabled'}>清空勾选</button>
                <button type="button" class="primary" data-action="sell-batch" ${ui.sellSelection.size ? '' : 'disabled'}>出售所选（当前页）</button>
            </div>
        </div>
        ${equipped ? '<div class="banner">主武器上的枪械需先在仓库页卸回仓库后才能出售。</div>' : ''}
        <section class="panel warehouse-panel">
            <div class="panel-head">
                <div><h2>选择出售</h2><span class="muted">第 ${ui.sellPage + 1} / ${lastPage + 1} 页 · 批量勾选仅限当前页</span></div>
                <div class="toolbar">
                    <div class="pager">
                        <button type="button" class="small" data-action="sell-prev" ${ui.sellPage <= 0 ? 'disabled' : ''}>上一页</button>
                        <b>${ui.sellPage + 1} / ${lastPage + 1}</b>
                        <button type="button" class="small" data-action="sell-next" ${ui.sellPage >= lastPage ? 'disabled' : ''}>下一页</button>
                    </div>
                    <button type="button" data-action="sort-sell">一键整理</button>
                </div>
            </div>
            <div class="warehouse-wrap">
                <div class="warehouse" id="sell-grid">${warehouseGridHtml(warehouse, ui.sellPage, 'sell')}</div>
            </div>
            <div class="drop-hint">勾选整把枪会连同已安装的额外配件一起出售；只卖部分配件请点击枪上的「展开」。原厂件不可拆卖。翻页或整理会清空勾选。出售页仅支持一键整理，不支持拖拽或旋转。</div>
        </section>
    </div>`;
}

function renderHistory() {
    const all = view.profile.transactions;
    const pageData = paginate(all, ui.historyPage, 20);
    ui.historyPage = pageData.page;
    const rows = pageData.items.map(record => `<div class="tx-row">
        <span>${esc(formatTime(record.time))}</span>
        <span class="tx-type ${record.type === 'buy' ? 'buy' : 'sell'}">${record.type === 'buy' ? '购买' : '出售'}</span>
        <span class="tx-name">${esc(record.name)}</span>
        <span>${record.quantity}</span>
        <span class="tx-gold ${record.type === 'buy' ? 'buy' : 'sell'}">${signed(record.gold)}</span>
    </div>`).join('');
    return `<div class="sell-page">
        <div class="market-topbar"><h2>交易记录</h2><span class="muted">最新 ${view.limits?.maxTransactions ?? 100} 条 · 倒序 · 每页 20 条 · 共 ${all.length} 条</span></div>
        <div class="tx-wrap">
            <div class="tx-row tx-head"><span>时间</span><span>类型</span><span>名称</span><span>数量</span><span style="text-align:right">金币变化</span></div>
            ${rows || '<div class="empty-list" style="margin:16px">还没有交易记录</div>'}
        </div>
        <div class="pager" style="justify-content:center">
            <button type="button" class="small" data-action="history-prev" ${pageData.page <= 0 ? 'disabled' : ''}>上一页</button>
            <b>${pageData.page + 1} / ${pageData.pages}</b>
            <button type="button" class="small" data-action="history-next" ${pageData.page >= pageData.pages - 1 ? 'disabled' : ''}>下一页</button>
        </div>
    </div>`;
}

function renderMarket() {
    const modes = [['buy', '购买'], ['sell', '出售'], ['history', '交易记录']];
    const body = ui.marketMode === 'buy' ? renderPurchase() :
        ui.marketMode === 'sell' ? renderSell() : renderHistory();
    return `<div class="view-head">
        <div><h1>交易行</h1><p>本地模拟交易 · 无联网挂单 · 所有枪械与额外配件均为 1 金币 · 每次成功操作自动保存。</p></div>
        <div class="toolbar"><span class="pill">自动保存</span></div>
    </div>
    ${warningsBanner()}
    <div class="subtabs">${modes.map(([key, label]) =>
        `<button type="button" class="${ui.marketMode === key ? 'active' : ''}" data-action="market-mode" data-mode="${key}">${label}</button>`).join('')}</div>
    ${body}`;
}

function marketModalHtml(modal) {
    const def = definitionOf(modal.defId);
    if (!def) {
        return `<div class="modal-card">${modalHead('商品已失效')}
            <div class="modal-body"><p>该物品定义已从当前调参配置中移除。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div>
        </div>`;
    }
    const favorite = view.profile.favorites.includes(def.id);
    const idle = view.profile.items.filter(item => item.defId === def.id && item.location?.type === 'warehouse').length;
    let attributes = '';
    let extra = '';
    if (def.kind === 'gun') {
        const raw = rawWeaponOfDefId(def.id);
        const stats = raw ? statsFor(raw, []) : null;
        const rows = GUN_ATTRIBUTE_KEYS.map(key => `<div><span>${esc(ratings.FIELD_META[key]?.label ?? key)}</span><b>${esc(displayStat(stats, key))} ${esc(statUnit(key))}</b></div>`).join('');
        const slots = raw ? studio.openSlots({...raw, equipped: []}, view.balance.parts).map(slot => SLOT_LABELS[slot]).join('、') : '';
        attributes = `<p class="muted" style="margin-top:12px"><b>枪械基础属性</b></p><div class="attr-list">${rows}</div>`;
        extra = `<p class="muted">枪型：${esc(raw ? (studio.families[studio.family(raw)] ?? raw.name) : '—')} · 适用枪械：枪械本体（不适用于其他枪） · 原厂件随枪自带，不可拆卖。初始开放槽位：${esc(slots)}。</p>`;
    } else {
        const raw = rawPartOfDefId(def.id);
        const guns = (def.applicableGuns ?? []).map(id => definitionOf('gun:' + id)?.name ?? id);
        attributes = `<p class="muted" style="margin-top:12px"><b>属性修正（相对原厂）</b></p><div class="effects">${raw ? effectChips(raw) : '<span class="muted">无属性变化</span>'}</div>`;
        extra = `<p class="muted">安装槽位：${esc(SLOT_LABELS[def.slot] ?? def.slot)} · 适用枪械：${esc(guns.join('、') || '当前配置中没有兼容枪械')}${def.slot === 'barrel' || def.partId === 'mag-ext' ? ' · 第一人称沿用原厂外观' : ['stock','rearGrip'].includes(def.slot) ? ' · 标准步枪支持替换模型' : ''}</p>`;
    }
    return `<div class="modal-card">
        ${modalHead(def.name, `${def.kind === 'gun' ? '枪械' : '配件'} · ${esc(def.id)}`)}
        <div class="modal-body">
            <div class="market-detail">
                <div class="market-detail-art">${defArt(def)}</div>
                <div>
                    <div class="meta-line"><span class="price">${priceOf(def)} 金币</span><span>·</span><span>仓库闲置 <b>${idle}</b> 件（不含已装备和已安装）</span></div>
                    <button type="button" class="ghost" data-action="favorite" data-id="${def.id}" aria-label="收藏切换">${favorite ? '<span class="star">★</span> 已收藏' : '<span class="star off">☆</span> 收藏'}</button>
                    ${attributes}
                    ${extra}
                    <div class="buy-box">
                        <div class="idle-count">每件 <span class="price">${priceOf(def)} 金币</span> · 仓库闲置 <b>${idle}</b> 件</div>
                        <button type="button" class="primary" data-action="buy-def" data-id="${def.id}">购买 1 件</button>
                    </div>
                </div>
            </div>
        </div>
        <div class="modal-foot"><span class="left">每次确认购买 1 件并自动入库；取消或失败不扣款、不记账。当前金币 ${view.profile.balance.toLocaleString('zh-CN')}。</span><button type="button" data-action="modal-close">关闭</button></div>
    </div>`;
}

/* ---------- Gunsmith ---------- */

let profilesReady = false;

function effectiveDefMap(gun) {
    const map = actualDefMap(gun);
    if (gun.id !== ui.gunsmith.gunId) {
        return map;
    }
    for (const [slot, defId] of Object.entries(ui.gunsmith.pending)) {
        const def = definitionOf(defId);
        if (def && def.kind === 'part' && def.slot === slot) {
            map[slot] = def;
        }
    }
    return map;
}

function planDefMap(plan) {
    const map = {};
    for (const slot of SLOT_KEYS) {
        const def = definitionOf(plan?.parts?.[slot]);
        if (def && def.kind === 'part' && def.slot === slot) {
            map[slot] = def;
        }
    }
    return map;
}

function mapDefIds(map) {
    return SLOT_KEYS.map(slot => map[slot]?.id).filter(Boolean);
}

function mapRawParts(map) {
    return SLOT_KEYS.map(slot => map[slot]).filter(Boolean)
        .map(def => rawPartOfDefId(def.id)).filter(Boolean);
}

function gunsmithModelFor(gun, defsOverride = null) {
    const gunDef = definitionOf(gun.defId);
    const rawWeapon = gunDef ? rawWeaponOfDefId(gun.defId) : null;
    if (!rawWeapon) {
        return {gun, gunDef, rawWeapon: null};
    }
    const actual = actualDefMap(gun);
    const effective = defsOverride ?? effectiveDefMap(gun);
    const effectiveIds = mapDefIds(effective);
    const rawParts = mapRawParts(effective);
    const baseStats = statsFor(rawWeapon, []);
    const effectiveStats = statsFor(rawWeapon, effectiveIds);
    const score = ratings.scoreBuild(rawWeapon.base, rawParts);
    const actualIds = actualPartIdMap(gun);
    const accessible = {};
    for (const slot of SLOT_KEYS) {
        accessible[slot] = slotAccessible(slot, rawWeapon, actualIds);
    }
    return {
        gun, gunDef, rawWeapon, actual, effective, effectiveIds, rawParts,
        baseStats, effectiveStats, score, actualIds, accessible,
        hasBlocked: hasUnknownInstalledParts(gun)
    };
}

function plansFor(rawWeapon) {
    return rawWeapon ? (view.profile.plans?.[rawWeapon.id] ?? []) : [];
}

function planIsEmpty(plan) {
    return !!plan && SLOT_KEYS.every(slot => !plan.parts?.[slot]);
}

function planDisplayName(plan) {
    return planIsEmpty(plan) ? '空方案' : (plan?.name ?? '');
}

function emptyPlanArtHtml() {
    return '<div class="plan-empty-art" aria-hidden="true"></div>';
}

function planPreviewModel(gun, plan) {
    return gunsmithModelFor(gun, planDefMap(plan));
}

function planPreviewContext(gun) {
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!gun || !rawWeapon) {
        return null;
    }
    const plans = plansFor(rawWeapon);
    const index = ui.gunsmith.planPreview;
    if (index >= 0 && plans[index] && !planIsEmpty(plans[index])) {
        return {
            gun, rawWeapon, plans, index, plan: plans[index], source: 'plan',
            model: planPreviewModel(gun, plans[index])
        };
    }
    return {gun, rawWeapon, plans, index: -1, plan: null, source: 'current', model: gunsmithModelFor(gun)};
}

function candidateContext(model, candidateId) {
    if (!candidateId) {
        return null;
    }
    const def = definitionOf(candidateId);
    const rawPart = def ? rawPartOfDefId(def.id) : null;
    if (!def || !rawPart || def.kind !== 'part' || def.slot !== ui.gunsmith.slot) {
        return null;
    }
    const map = {...model.effective, [def.slot]: def};
    return {
        def,
        rawPart,
        stats: statsFor(model.rawWeapon, mapDefIds(map)),
        score: ratings.scoreBuild(model.rawWeapon.base, mapRawParts(map))
    };
}

function gunsmithSelector() {
    const owned = ownedGuns();
    if (!owned.length) {
        return '';
    }
    const options = owned.map(({gun, place}) => {
        const def = definitionOf(gun.defId);
        const name = def ? def.name : '定义缺失';
        const where = place === 0 ? '主武器 1' : place === 1 ? '主武器 2' : '仓库';
        return `<option value="${esc(gun.id)}" ${gun.id === ui.gunsmith.gunId ? 'selected' : ''}>${esc(where + ' · ' + name)}</option>`;
    }).join('');
    return `<label for="gun-select">当前枪械</label><select id="gun-select">${options}</select>`;
}

function gunSvgHtml(model) {
    if (!profilesReady) {
        return `<img src="${esc(model.gunDef?.image ?? '/rifle.svg')}" alt="${esc(model.rawWeapon.name)}" draggable="false">`;
    }
    try {
        return renderGunProfile({...model.rawWeapon, equipped: model.effectiveIds.map(partIdOfDef)}, model.rawParts);
    } catch {
        return `<img src="${esc(model.gunDef?.image ?? '/rifle.svg')}" alt="${esc(model.rawWeapon.name)}" draggable="false">`;
    }
}

function slotCardHtml(slot, model) {
    const active = ui.gunsmith.slot === slot;
    const accessible = model.accessible[slot];
    const actualDef = model.actual[slot];
    const pendingId = ui.gunsmith.pending[slot];
    const pending = !!pendingId && actualDef?.id !== pendingId;
    const def = model.effective[slot];
    const shown = def ? def.name : defaultSlotLabel(slot, model.rawWeapon);
    const reason = accessible ? '' : slotLockReason(slot, model.rawWeapon, model.actualIds);
    const title = accessible ? (def ? def.name : '当前槽位无额外配件') : reason;
    return `<button type="button" class="gslot ${active ? 'active' : ''} ${accessible ? '' : 'locked'} ${pending ? 'pending' : ''}" data-slot="${slot}" data-action="gunsmith-slot" ${accessible ? '' : 'disabled'} title="${esc(title)}">
        <span class="gslot-label">${esc(SLOT_LABELS[slot])}</span>
        <b>${esc(shown)}</b>
        ${pending ? '<span class="gslot-pending">预安装</span>' : ''}
    </button>`;
}

function slotCandidateData(model, slot) {
    if (!model.accessible[slot]) {
        return {idle: [], purchasable: [], idleCount: new Map()};
    }
    const installed = new Set(installedPartDefs(model.gun).map(def => def.id));
    const idleCount = new Map();
    for (const item of warehouseItems()) {
        if (item.kind !== 'part') {
            continue;
        }
        const def = definitionOf(item.defId);
        if (!def || def.slot !== slot || installed.has(def.id)) {
            continue;
        }
        const raw = rawPartOfDefId(def.id);
        if (!raw || !studio.fits(model.rawWeapon, raw)) {
            continue;
        }
        idleCount.set(def.id, (idleCount.get(def.id) ?? 0) + 1);
    }
    const idle = (view.catalog?.items ?? []).filter(def => def.kind === 'part' && idleCount.has(def.id));
    const purchasable = (view.catalog?.items ?? []).filter(def => {
        if (def.kind !== 'part' || def.slot !== slot || installed.has(def.id)) {
            return false;
        }
        const raw = rawPartOfDefId(def.id);
        return raw && studio.fits(model.rawWeapon, raw);
    });
    return {idle, purchasable, idleCount};
}

function candidateRowHtml(def, model, section, count) {
    const gs = ui.gunsmith;
    const raw = rawPartOfDefId(def.id);
    const selected = gs.candidate === def.id;
    const pending = gs.pending[gs.slot] === def.id;
    const blocked = model.hasBlocked;
    const preinstallLabel = pending ? '取消预安装' : '预安装';
    let actions;
    if (section === 'idle') {
        actions = `<button type="button" class="small primary" data-action="gunsmith-install" data-id="${def.id}" ${blocked ? 'disabled' : ''} title="${blocked ? '请先恢复调参配置以处理缺失定义的配件' : ''}">安装</button>
            <button type="button" class="small" data-action="gunsmith-preinstall" data-id="${def.id}">${preinstallLabel}</button>`;
    } else {
        actions = `<button type="button" class="small primary" data-action="gunsmith-buy-install" data-id="${def.id}" ${blocked ? 'disabled' : ''} title="${blocked ? '请先恢复调参配置以处理缺失定义的配件' : ''}">购买并安装</button>
            <button type="button" class="small" data-action="gunsmith-preinstall" data-id="${def.id}">${preinstallLabel}</button>`;
    }
    return `<div class="candidate-row ${selected ? 'selected' : ''} ${pending ? 'pending' : ''}">
        <button type="button" class="candidate-main" data-action="gunsmith-candidate" data-id="${def.id}" title="单击比较">
            <b>${esc(def.name)}${count ? ` <span class="muted">×${count}</span>` : ''}</b>
            <div class="effects">${raw ? effectChips(raw) : '<span class="muted">无属性变化</span>'}</div>
        </button>
        <div class="candidate-actions"><div class="row">${actions}</div></div>
    </div>`;
}

function installedRowHtml(def, model) {
    const raw = rawPartOfDefId(def.id);
    return `<div class="candidate-row">
        <div class="candidate-main">
            <b>${esc(def.name)}</b>
            <div class="effects">${raw ? effectChips(raw) : '<span class="muted">无属性变化</span>'}</div>
        </div>
        <div class="candidate-actions"><div class="row">
            <button type="button" class="small" data-action="gunsmith-uninstall" data-slot="${def.slot}" ${model.hasBlocked ? 'disabled' : ''} title="${model.hasBlocked ? '请先恢复调参配置以处理缺失定义的配件' : ''}">卸下</button>
        </div></div>
    </div>`;
}

function slotPanelHtml(model) {
    const gs = ui.gunsmith;
    const slot = gs.slot;
    const rawWeapon = model.rawWeapon;
    const reason = slotLockReason(slot, rawWeapon, model.actualIds);
    const actualDef = model.actual[slot];
    const pendingId = gs.pending[slot];
    const pendingDef = pendingId ? definitionOf(pendingId) : null;
    const data = slotCandidateData(model, slot);
    const installedHtml = actualDef ? installedRowHtml(actualDef, model) :
        '<div class="muted">该槽位当前没有额外配件。</div>';
    const idleHtml = data.idle.length
        ? data.idle.map(def => candidateRowHtml(def, model, 'idle', data.idleCount.get(def.id))).join('')
        : '<div class="muted">仓库中没有闲置的适用配件。</div>';
    const purchasableHtml = data.purchasable.length
        ? data.purchasable.map(def => candidateRowHtml(def, model, 'purchasable', 0)).join('')
        : '<div class="muted">当前没有可购买的适用配件。</div>';
    return `<section class="panel slot-panel">
        <div class="panel-head">
            <div><h2>${esc(SLOT_LABELS[slot])}槽位</h2><span class="slot-target">${esc(rawWeapon.name)} · 单击候选切换比较，操作按钮执行安装/购买/预安装。</span></div>
            <span class="pill">${actualDef ? '已安装 1 件' : '未安装额外配件'}</span>
        </div>
        ${reason ? `<div class="banner" style="margin:14px">${esc(reason)}</div>` : `
        <div class="candidate-section">
            <h3>已安装 ${pendingDef ? `<small>预安装：${esc(pendingDef.name)}</small>` : ''}</h3>
            ${installedHtml}
        </div>
        <div class="candidate-section">
            <h3>仓库闲置 <small>${data.idle.length ? '可直接安装，不扣款' : ''}</small></h3>
            ${idleHtml}
        </div>
        <div class="candidate-section">
            <h3>可购买 <small>购买成功后自动安装，替换件回仓</small></h3>
            ${purchasableHtml}
        </div>`}
        <div class="drop-hint">其他枪已用的配件不会出现；需要先卸下或另购。库存配件按 1 金币结算。</div>
    </section>`;
}

function detailValueText(row, value) {
    if (value === null || value === undefined || !Number.isFinite(Number(value))) {
        return '—';
    }
    return `${num(value, 3)} ${row.unit ?? ''}`.trim();
}

function detailRowHtml(row, baseStats, currentStats, extra = false) {
    const change = ratings.rowChange(row, baseStats, currentStats);
    const tag = row.placeholder !== undefined ? ' <span class="tag">占位</span>' : '';
    let value;
    if (row.placeholder !== undefined || !row.key || !change.changed) {
        value = `<span>${esc(detailValueText(row, change.after))}</span>`;
    } else {
        value = `<span class="before">${esc(detailValueText(row, change.before))}</span><span class="arrow">→</span><span class="after ${change.improved ? 'good' : 'bad'}">${esc(detailValueText(row, change.after))}</span>`;
    }
    return `<div class="detail-row ${extra ? 'extra' : ''}">
        <div class="row-label">${esc(row.label)}${tag}</div>
        <div class="row-value">${value}</div>
    </div>`;
}

function changedDetailRows(fromStats, toStats) {
    const seen = new Set();
    const rows = [];
    for (const page of ratings.DETAIL_PAGES) {
        for (const row of [...page.rows, ...page.extras]) {
            if (row.placeholder !== undefined || !row.key || seen.has(row.key)) {
                continue;
            }
            const change = ratings.rowChange(row, fromStats, toStats);
            if (!change.changed) {
                continue;
            }
            seen.add(row.key);
            rows.push({row, change});
        }
    }
    return rows;
}

function attrsPanelHtml(model, candidate, options = {}) {
    const gs = ui.gunsmith;
    const previewMode = options.mode === 'preview';
    const pendingEntries = previewMode ? [] : Object.entries(gs.pending)
        .map(([slot, defId]) => ({slot, def: definitionOf(defId)}))
        .filter(entry => entry.def);
    const cards = ratings.DIMENSIONS.map(dimension => {
        const final = model.score.final[dimension.key];
        const base = model.score.base[dimension.key];
        const delta = model.score.displayDelta[dimension.key];
        const candidateValue = candidate ? candidate.score.final[dimension.key] : null;
        const deltaClass = delta > 0 ? 'good' : delta < 0 ? 'bad' : '';
        const candidateText = candidateValue === null ? '' :
            `<div class="candidate-line">候选 ${esc(candidate.def.name)}：${candidateValue}（${signed(candidateValue - final)}）</div>`;
        return `<div class="score-card">
            <h3>${esc(dimension.label)}<span class="score-sub">原厂 ${base}</span></h3>
            <div class="row spread"><span class="score-num">${final}</span><span class="score-delta ${deltaClass}">${delta === 0 ? '±0' : signed(delta)}</span></div>
            ${scoreBarHtml(final, base, candidateValue, gs.showBase)}
            ${candidateText}
            <div class="score-hint">${esc(dimension.hint)}</div>
        </div>`;
    }).join('');
    let compare = '';
    if (candidate) {
        const changes = changedDetailRows(model.effectiveStats, candidate.stats);
        compare = `<div class="candidate-compare">
            <h3><span>候选：${esc(candidate.def.name)}</span><button type="button" class="small ghost" data-action="clear-candidate">关闭对比</button></h3>
            <div class="effects">${effectChips(candidate.rawPart)}</div>
            ${changes.map(({row, change}) => `<div class="compare-row"><span>${esc(row.label)}</span><b>${esc(detailValueText(row, change.before))} <span class="arrow">→</span> <span class="${change.improved ? 'good' : 'bad'}">${esc(detailValueText(row, change.after))}</span></b></div>`).join('')}
            ${changes.length ? '' : '<div class="muted" style="margin-top:8px">候选与当前编辑配装在 15 项细项上无变化；其余修正见上方标签。</div>'}
        </div>`;
    }
    const pendingNote = pendingEntries.length
        ? `<div class="pending-note">预安装（参与计算，不扣款、不占库存）：${pendingEntries.map(entry => `${esc(SLOT_LABELS[entry.slot])} · ${esc(entry.def.name)}`).join('；')}</div>`
        : '';
    const pill = previewMode ? (options.label ?? '方案预览') :
        (pendingEntries.length ? `含 ${pendingEntries.length} 件预安装` : '当前配装');
    const subtitle = options.subtitle ?? (previewMode
        ? '四维 0～100，方案预览对比原厂；屏息基础 20 秒。'
        : '四维 0～100，当前编辑配装对比原厂；屏息基础 20 秒。');
    return `<section class="panel attrs-panel">
        <div class="panel-head">
            <div><h2>属性（占位映射）</h2><span class="slot-target">${subtitle}</span></div>
            <span class="pill">${pill}</span>
        </div>
        <div class="panel-body"><div class="score-grid">${cards}</div></div>
        ${pendingNote}
        ${compare}
        <div class="attr-actions">
            <button type="button" class="small" data-action="toggle-base">初始属性：${gs.showBase ? '显示' : '隐藏'}</button>
            <button type="button" class="primary" data-action="open-details">查看详细属性（五页）</button>
            ${!previewMode && pendingEntries.length ? '<button type="button" class="small" data-action="clear-pending">清空预安装</button>' : ''}
        </div>
    </section>`;
}

function planAvailability(gun, plan) {
    const counts = new Map();
    for (const item of warehouseItems()) {
        if (item.kind === 'part' && definitionOf(item.defId)) {
            counts.set(item.defId, (counts.get(item.defId) ?? 0) + 1);
        }
    }
    const installed = new Set(installedPartDefs(gun).map(def => def.id));
    let missing = 0;
    let unusable = 0;
    for (const slot of SLOT_KEYS) {
        const defId = plan.parts?.[slot];
        if (!defId) {
            continue;
        }
        const def = definitionOf(defId);
        if (!def) {
            unusable++;
            continue;
        }
        if (installed.has(defId)) {
            continue;
        }
        const count = counts.get(defId) ?? 0;
        if (count > 0) {
            counts.set(defId, count - 1);
        } else {
            missing++;
        }
    }
    return {missing, unusable, cost: missing};
}

function planCompatibility(rawWeapon, plan) {
    const desired = [];
    for (const slot of SLOT_KEYS) {
        const defId = plan.parts?.[slot];
        if (!defId) {
            continue;
        }
        const def = definitionOf(defId);
        const rawPart = def ? rawPartOfDefId(defId) : null;
        if (!def || !rawPart || def.kind !== 'part' || def.slot !== slot) {
            return {ok: false, reason: '方案包含当前配置中不存在或槽位不匹配的配件'};
        }
        if (!studio.fits(rawWeapon, rawPart)) {
            return {ok: false, reason: `配件「${def.name}」不适用于当前枪型`};
        }
        desired.push({slot, def, rawPart});
    }
    if (studio.family(rawWeapon) === 'sks' && desired.some(entry => entry.slot === 'mag')) {
        return {ok: false, reason: 'SKS 弹匣固定，不能应用弹匣配件'};
    }
    let allowed;
    try {
        allowed = studio.openSlots({...rawWeapon, equipped: desired.map(entry => entry.def.partId)}, view.balance.parts);
    } catch (error) {
        return {ok: false, reason: error.message};
    }
    for (const entry of desired) {
        if (entry.slot !== 'body' && !allowed.includes(entry.slot)) {
            return {ok: false, reason: `应用失败：「${entry.def.name}」需要先安装兼容的前置配件（如 SKS 先进枪身）`};
        }
    }
    return {ok: true, reason: ''};
}

function planPanelHtml(model) {
    const plans = view.profile.plans?.[model.rawWeapon.id];
    if (!Array.isArray(plans)) {
        return '';
    }
    const cards = plans.map((plan, index) => {
        const partLines = SLOT_KEYS.map(slot => {
            const defId = plan.parts?.[slot];
            if (!defId) {
                return null;
            }
            const def = definitionOf(defId);
            return `<div>${esc(SLOT_LABELS[slot])}：${def ? esc(def.name) : '定义缺失'}</div>`;
        }).filter(Boolean);
        const availability = planAvailability(model.gun, plan);
        const badges = [];
        if (availability.missing) {
            badges.push(`<span class="tag gold">缺 ${availability.missing} 件</span>`);
        }
        if (availability.unusable) {
            badges.push('<span class="tag red">定义缺失</span>');
        }
        return `<div class="plan-card">
            <div class="plan-head"><span class="pill">${index + 1}</span><b title="${esc(plan.name)}">${esc(plan.name)}</b></div>
            <div class="plan-parts">${partLines.length ? partLines.join('') : '<span class="none">空组合</span>'}</div>
            <div class="row">${badges.join('')}</div>
            <div class="plan-actions">
                <button type="button" class="primary" data-action="plan-apply" data-index="${index}" ${model.hasBlocked ? 'disabled' : ''} title="${model.hasBlocked ? '请先恢复调参配置以处理缺失定义的配件' : ''}">应用</button>
                <button type="button" data-action="plan-save" data-index="${index}">覆盖</button>
                <button type="button" data-action="plan-rename" data-index="${index}">重命名</button>
                <button type="button" class="danger" data-action="plan-delete" data-index="${index}">删除</button>
            </div>
        </div>`;
    }).join('');
    return `<section class="panel plan-panel">
        <div class="panel-head">
            <div><h2>方案 · ${esc(model.rawWeapon.name)}</h2><span class="muted">每型号共享 5 套 · 只保存型号与组合 · 不占物品，不影响实际安装，直到应用</span></div>
            <span class="pill">满时手动覆盖</span>
        </div>
        <div class="plan-grid">${cards}</div>
    </section>`;
}

function planListHtml(plans) {
    const item = (index, name, disabled = false) => `<button type="button" class="plan-list-item ${ui.gunsmith.planPreview === index ? 'active' : ''} ${disabled ? 'empty' : ''}" data-action="plan-preview" data-index="${index}" ${disabled ? 'disabled aria-disabled="true" title="空方案不可预览"' : ''}>
        <span class="plan-list-name">${esc(name)}</span>
        ${!disabled && ui.gunsmith.planPreview === index ? '<span class="plan-list-active">预览中</span>' : ''}
    </button>`;
    return `<aside class="plan-list" aria-label="方案列表">
        <div class="plan-list-title">方案</div>
        ${item(-1, '当前改装')}
        <div class="plan-list-subtitle">自定义方案</div>
        ${plans.map((plan, index) => item(index, planDisplayName(plan), planIsEmpty(plan))).join('')}
    </aside>`;
}

function planPageHtml(context) {
    const {rawWeapon, plans, plan, model} = context;
    const selectedLabel = plan ? `方案「${planDisplayName(plan)}」` : '当前改装';
    const subtitle = `${plan ? `方案「${planDisplayName(plan)}」` : '当前改装'}预览对比原厂；屏息基础 20 秒。`;
    return `<div class="plan-page">
        ${planListHtml(plans)}
        <div class="plan-attributes">${attrsPanelHtml(model, null, {
            mode: 'preview',
            label: plan ? '方案预览' : '当前改装',
            subtitle
        })}</div>
        <div class="plan-stage">
            <div class="plan-stage-caption">
                <b>${esc(rawWeapon.name)}</b>
                <span>${esc(selectedLabel)}</span>
            </div>
            <div class="plan-gun">${gunSvgHtml(model)}</div>
            <div class="plan-bottom-actions">
                <button type="button" class="primary plan-save-button" data-action="open-save-plan">保存方案</button>
                <button type="button" data-action="open-plan-manage">方案管理</button>
            </div>
        </div>
    </div>`;
}

function renderGunsmith() {
    const gs = ui.gunsmith;
    const gun = itemOf(gs.gunId);
    const selector = gunsmithSelector();
    const section = gs.section;
    const subtitle = section === 'plans'
        ? '方案页只切换预览的枪械大图与属性，不改实际配装；保存取当前预览方案，当前改装选中时取当前编辑配装（含预安装）。'
        : '按枪型显示可用槽位。每个贴片位置独立选购，预安装可先对比属性，不扣款、不占库存。';
    const head = `<div class="view-head">
        <div><h1>改枪台</h1><p>${subtitle}</p></div>
        <div class="gun-picker">${selector}</div>
    </div>`;
    const sections = `<div class="gunsmith-sections" role="tablist" aria-label="改枪台界面">
        <button type="button" role="tab" aria-selected="${section === 'mod'}" class="${section === 'mod' ? 'active' : ''}" data-action="gunsmith-section" data-section="mod">枪械改装</button>
        <button type="button" role="tab" aria-selected="${section === 'plans'}" class="${section === 'plans' ? 'active' : ''}" data-action="gunsmith-section" data-section="plans">方案</button>
    </div>`;
    if (!gun) {
        return `${head}${sections}${warningsBanner()}<div class="panel"><div class="panel-body">仓库和主武器槽里还没有枪械。请先到交易行购买一把枪，或在仓库页装备。</div></div>`;
    }
    const model = gunsmithModelFor(gun);
    if (!model.rawWeapon) {
        return `${head}${sections}${warningsBanner()}<div class="panel"><div class="panel-body">当前选中枪械的定义已从调参配置中移除。实例仍保留在存档中，但暂不能改装；请恢复配置后继续。</div></div>`;
    }
    const blockedBanner = model.hasBlocked
        ? '<div class="banner warn"><strong>待处理</strong><div>这把枪上有当前调参配置中已不存在的配件。实例已保留；应用方案和出售暂不可用，请恢复调参配置后处理。</div></div>'
        : '';
    if (section === 'plans') {
        return `${head}${sections}${warningsBanner()}${blockedBanner}${planPageHtml(planPreviewContext(gun))}`;
    }
    const candidate = candidateContext(model, gs.candidate);
    const pendingCount = Object.keys(gs.pending).length;
    const slotCards = SLOT_KEYS.filter(slot => model.accessible[slot]).map(slot => slotCardHtml(slot, model)).join('');
    const stage = `<div class="gunsmith-work" id="gunsmith-work">
        <svg class="slot-lines" id="slot-lines" aria-hidden="true"></svg>
        <div class="gun-stage">
            <span class="gun-caption">${esc(model.rawWeapon.name)} · 配装示意图</span>
            <div class="gun-canvas">${gunSvgHtml(model)}</div>
            <div class="gun-tagline">${pendingCount ? `当前编辑含 ${pendingCount} 件预安装（不扣款、不占库存）` : '当前配装'}</div>
            <button type="button" class="gun-save-button" data-action="open-save-plan">保存方案</button>
        </div>
        <div class="slot-cards">${slotCards}</div>
    </div>`;
    return `${head}${sections}${warningsBanner()}${blockedBanner}${stage}
        <div class="gunsmith-columns">${slotPanelHtml(model)}${attrsPanelHtml(model, candidate)}</div>`;
}

function humanSvg(pageId) {
    const active = pageId === 'damage' ? 'active' : '';
    return `<svg class="human-svg" viewBox="0 0 220 330" role="img" aria-label="人体四区示意（占位）">
        <path class="target-stand" d="M110 230 L88 318 M110 230 L132 318" fill="none"/>
        <rect class="target-box" x="64" y="12" width="92" height="264" rx="12"/>
        <circle class="body-part ${active}" cx="110" cy="48" r="20"/>
        <rect class="body-part ${active}" x="86" y="72" width="48" height="64" rx="12"/>
        <rect class="body-part ${active}" x="88" y="138" width="44" height="52" rx="10"/>
        <rect class="body-part ${active}" x="54" y="78" width="22" height="96" rx="11" transform="rotate(8 65 126)"/>
        <rect class="body-part ${active}" x="144" y="78" width="22" height="96" rx="11" transform="rotate(-8 155 126)"/>
        <rect class="body-part ${active}" x="84" y="190" width="22" height="108" rx="11"/>
        <rect class="body-part ${active}" x="114" y="190" width="22" height="108" rx="11"/>
        <text class="body-label" x="110" y="52">头</text>
        <text class="body-label" x="110" y="108">胸</text>
        <text class="body-label" x="110" y="168">腹</text>
        <text class="body-label" x="110" y="250">四肢</text>
    </svg>`;
}

function detailPageContentHtml(page, model) {
    const gs = ui.gunsmith;
    const dimensionKey = {control: 'control', stability: 'stability', handling: 'handling', hipfire: 'hipfire'}[page.id] ?? null;
    let score = '';
    if (dimensionKey) {
        const dimension = ratings.DIMENSIONS.find(item => item.key === dimensionKey);
        const final = model.score.final[dimensionKey];
        const base = model.score.base[dimensionKey];
        const delta = model.score.displayDelta[dimensionKey];
        score = `<div class="detail-score">
            <div class="score-line"><span>${esc(dimension.label)}</span><span><b>${final}</b> <span class="score-delta ${delta > 0 ? 'good' : delta < 0 ? 'bad' : ''}">${delta === 0 ? '±0' : signed(delta)}</span></span></div>
            ${scoreBarHtml(final, base, null, gs.showBase)}
            <div class="muted">${esc(dimension.hint)}</div>
        </div>`;
    }
    const rows = page.rows.map(row => detailRowHtml(row, model.baseStats, model.effectiveStats)).join('');
    const extras = page.extras?.length
        ? `<div class="detail-section-title">其他 Studio 参数（参考，不计入 15 项）</div>${page.extras.map(row => detailRowHtml(row, model.baseStats, model.effectiveStats, true)).join('')}`
        : '';
    const breath = page.id === 'stability'
        ? `<div class="breath-box"><span>屏息时长（基础 20 秒；本轮配件修正占位为 0）</span><b>${num(ratings.breathSeconds(model.rawParts), 1)} 秒</b></div>`
        : '';
    return `<div class="row spread"><h3>${esc(page.title)}</h3><button type="button" class="small ghost" data-action="toggle-base">初始属性：${gs.showBase ? '显示' : '隐藏'}</button></div>
        ${score}
        <div class="detail-rows">${rows}</div>
        ${extras}
        ${breath}
        <div class="detail-note">${esc(page.note)}</div>
        ${page.id === 'damage' ? `<div class="zone-legend"><span>头</span><span>胸（身体值）</span><span>腹（身体值）</span><span>四肢（身体值）</span></div>` : ''}`;
}

function highDetailModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    if (!gun) {
        return `<div class="modal-card">${modalHead('详细属性')}
            <div class="modal-body"><p>枪械实例已不存在。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    let model;
    let sourceLabel = '当前编辑配装（含预安装）';
    if (modal.source === 'actual') {
        model = gunsmithModelFor(gun, actualDefMap(gun));
        sourceLabel = '仓库实例当前配装';
    } else if (modal.source === 'plan') {
        const rawWeapon = rawWeaponOfDefId(gun.defId);
        const plan = rawWeapon ? view.profile.plans?.[rawWeapon.id]?.[modal.planIndex] : null;
        if (plan && !planIsEmpty(plan)) {
            model = planPreviewModel(gun, plan);
            sourceLabel = `方案「${esc(plan.name)}」预览`;
        } else {
            model = gunsmithModelFor(gun);
        }
    } else {
        model = gunsmithModelFor(gun);
    }
    if (!model.rawWeapon) {
        return `<div class="modal-card">${modalHead('详细属性')}
            <div class="modal-body"><p>当前枪械定义不可用，无法计算占位属性。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const gs = ui.gunsmith;
    const page = ratings.DETAIL_PAGES.find(item => item.id === gs.detailPage) ?? ratings.DETAIL_PAGES[0];
    return `<div class="modal-card">
        ${modalHead(`${model.rawWeapon.name} · 详细属性`, `占位映射 · ${sourceLabel} 对比原厂`)}
        <div class="modal-body">
            <div class="detail-layout">
                <div class="detail-pages">${ratings.DETAIL_PAGES.map(item => `<button type="button" class="${item.id === page.id ? 'active' : ''}" data-action="detail-page" data-page="${item.id}">${esc(item.title)}</button>`).join('')}</div>
                <div class="detail-content">${detailPageContentHtml(page, model)}</div>
                <div class="detail-right"><h4>图示（占位）</h4>${humanSvg(page.id)}<div class="detail-note">人体四区固定基础值；胸、腹、四肢暂用身体伤害。</div></div>
            </div>
        </div>
        <div class="modal-foot"><span class="left">评分与细项集中映射于 ratings.mjs；正式属性表到位后替换。</span><button type="button" data-action="modal-close">关闭</button></div>
    </div>`;
}

function scheduleSlotLines() {
    if (ui.tab !== 'gunsmith') {
        return;
    }
    cancelAnimationFrame(slotLineFrame);
    slotLineFrame = requestAnimationFrame(() => requestAnimationFrame(drawSlotLines));
}

// The side-view SVG keeps its viewBox aspect ratio, so the drawn gun may be
// letter-boxed inside the element. Map anchor fractions to the actual content
// rectangle rather than the whole SVG box.
function pictureContentRect(picture) {
    const rect = picture.getBoundingClientRect();
    if (picture.tagName.toLowerCase() === 'svg' && picture.viewBox?.baseVal?.width) {
        const viewBox = picture.viewBox.baseVal;
        const scale = Math.min(rect.width / viewBox.width, rect.height / viewBox.height);
        const width = viewBox.width * scale;
        const height = viewBox.height * scale;
        return {
            left: rect.left + (rect.width - width) / 2,
            top: rect.top + (rect.height - height) / 2,
            width, height
        };
    }
    const naturalWidth = picture.naturalWidth;
    const naturalHeight = picture.naturalHeight;
    if (naturalWidth && naturalHeight) {
        const scale = Math.min(rect.width / naturalWidth, rect.height / naturalHeight);
        const width = naturalWidth * scale;
        const height = naturalHeight * scale;
        return {
            left: rect.left + (rect.width - width) / 2,
            top: rect.top + (rect.height - height) / 2,
            width, height
        };
    }
    return rect;
}

function drawSlotLines() {
    const work = $('#gunsmith-work');
    const lines = $('#slot-lines');
    if (!work || !lines) {
        return;
    }
    lines.innerHTML = '';
    const picture = work.querySelector('.gun-canvas svg, .gun-canvas img');
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!picture || !rawWeapon) {
        return;
    }
    const workRect = work.getBoundingClientRect();
    const pictureRect = pictureContentRect(picture);
    if (!workRect.width || !pictureRect.width) {
        return;
    }
    lines.setAttribute('viewBox', `0 0 ${workRect.width} ${workRect.height}`);
    lines.setAttribute('width', String(workRect.width));
    lines.setAttribute('height', String(workRect.height));
    const platform = studio.platform(rawWeapon);
    const anchors = SLOT_ANCHORS[platform] ?? SLOT_ANCHORS.standard;
    for (const slot of SLOT_KEYS) {
        const card = work.querySelector(`.gslot[data-slot="${slot}"]`);
        if (!card) {
            continue;
        }
        const cardRect = card.getBoundingClientRect();
        const panels = {patchTop:[.65,.29],patchLeft:[.63,.39],patchRight:[.63,.45],railLeft:[.71,.39],railRight:[.71,.45]};
        const anchor = anchors[slot] ?? panels[slot] ?? [0.5, 0.5];
        const endX = pictureRect.left - workRect.left + anchor[0] * pictureRect.width;
        const endY = pictureRect.top - workRect.top + anchor[1] * pictureRect.height;
        const startX = cardRect.left - workRect.left;
        const startY = cardRect.top - workRect.top + cardRect.height / 2;
        const active = slot === ui.gunsmith.slot;
        const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
        line.setAttribute('x1', String(startX));
        line.setAttribute('y1', String(startY));
        line.setAttribute('x2', String(endX));
        line.setAttribute('y2', String(endY));
        if (active) {
            line.setAttribute('class', 'active');
        }
        const circle = document.createElementNS('http://www.w3.org/2000/svg', 'circle');
        circle.setAttribute('cx', String(endX));
        circle.setAttribute('cy', String(endY));
        circle.setAttribute('r', active ? '4.4' : '2.6');
        if (active) {
            circle.setAttribute('class', 'active');
        }
        lines.append(line, circle);
    }
}

/* ---------- Remaining modal bodies ---------- */

function effectivePlanParts(model) {
    const parts = {};
    for (const slot of SLOT_KEYS) {
        parts[slot] = model.effective[slot]?.id ?? null;
    }
    return parts;
}

function openConfirm({title, bodyHtml, warning = '', confirmLabel = '确认', danger = false, confirmDisabled = false, onConfirm}) {
    ui.modal = {type: 'confirm', title, bodyHtml, warning, confirmLabel, danger, confirmDisabled, onConfirm};
    renderModal();
}

function openSellGunModal(gunId) {
    const gun = itemOf(gunId);
    if (!gun || gun.location?.type !== 'warehouse' || !gunCanBeSold(gun)) {
        return;
    }
    ui.modal = {type: 'sellGun', gunId, selected: new Set([gun.id, ...gun.equipped])};
    renderModal();
}

function equipModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    if (!gun) {
        return `<div class="modal-card">${modalHead('装备枪械')}<div class="modal-body"><p>枪械实例已不存在。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const def = definitionOf(gun.defId);
    const rows = [0, 1].map(slot => {
        const currentId = view.profile.equipment[slot];
        const current = currentId ? itemOf(currentId) : null;
        const currentDef = current ? definitionOf(current.defId) : null;
        const label = currentId ? `现有：${currentDef ? currentDef.name : '定义缺失（将回仓）'}` : '空';
        return `<button type="button" class="side-filter" data-action="equip-gun" data-id="${gun.id}" data-slot="${slot}" ${ui.busy ? 'disabled' : ''}>
            <span>主武器 ${slot + 1}</span><span class="muted">${esc(label)}</span>
        </button>`;
    }).join('');
    return `<div class="modal-card">
        ${modalHead('装备枪械', esc(def ? def.name : '枪械定义缺失（待处理）'))}
        <div class="modal-body">
            <p>选择主武器槽位。槽位已有枪械时，原枪会连同已安装的额外配件自动回仓。</p>
            <div class="sell-gun-list">${rows}</div>
            <p class="muted">两槽都空仍是合法状态；正式对局的双空限制由 UE 端执行。</p>
        </div>
        <div class="modal-foot"><button type="button" data-action="modal-close">取消</button></div>
    </div>`;
}

function sellGunModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    if (!gun || gun.location?.type !== 'warehouse') {
        return `<div class="modal-card">${modalHead('出售枪械')}<div class="modal-body"><p>枪械已不在仓库。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const def = definitionOf(gun.defId);
    const blocked = !def || hasUnknownInstalledParts(gun);
    const selected = modal.selected instanceof Set ? modal.selected : new Set();
    const extras = installedPartItems(gun);
    const gunSelected = selected.has(gun.id);
    const selectedExtras = extras.filter(part => selected.has(part.id));
    const total = (gunSelected && def ? priceOf(def) : 0) +
        selectedExtras.reduce((sum, part) => sum + priceOf(definitionOf(part.defId) ?? {price: 1}), 0);
    const pieces = (gunSelected && def ? 1 : 0) + selectedExtras.length;
    const gunRow = `<label class="sell-choice ${blocked ? 'factory' : ''}">
        <input type="checkbox" data-sell-part="${gun.id}" ${gunSelected ? 'checked' : ''} ${blocked ? 'disabled' : ''}>
        <span>枪本体 · ${esc(def ? def.name : '定义缺失')}</span><span class="price">${def ? priceOf(def) : '—'} 金币</span>
    </label>`;
    const partRows = extras.map(part => {
        const partDef = definitionOf(part.defId);
        return `<label class="sell-choice">
            <input type="checkbox" data-sell-part="${part.id}" ${selected.has(part.id) ? 'checked' : ''} ${partDef ? '' : 'disabled'}>
            <span>${esc(SLOT_LABELS[partDef?.slot] ?? '配件')} · ${esc(partDef ? partDef.name : '定义缺失')}</span>
            <span class="price">${partDef ? priceOf(partDef) : '—'} 金币</span>
        </label>`;
    }).join('');
    return `<div class="modal-card">
        ${modalHead('出售枪械', esc(def ? def.name : '枪械定义缺失（待处理）'))}
        <div class="modal-body">
            ${blocked ? '<div class="modal-warning modal-danger">这把枪含有当前调参配置中已不存在的配件，暂不能出售；请恢复配置后再处理。</div>' : ''}
            <p>展开枪本体和额外配件。默认全选，可全选或取消；原厂件不可拆卖。</p>
            <div class="toolbar">
                <button type="button" class="small" data-action="sell-gun-all" data-mode="all">全选</button>
                <button type="button" class="small" data-action="sell-gun-all" data-mode="none">取消全选</button>
            </div>
            <div class="sell-gun-list">
                ${gunRow}
                ${partRows || '<div class="muted">这把枪没有已安装的额外配件。</div>'}
                <div class="sell-choice factory"><span>原厂枪身 / 枪管 / 机瞄</span><span>随枪自带 · 不可拆卖</span></div>
            </div>
            <p class="muted">未选中的已安装额外配件保留在枪上；若枪本体被卖出，未选中的额外配件会退回仓库，不会丢失。取消或失败不扣物、不扣钱、不记账。</p>
        </div>
        <div class="modal-foot">
            <span class="left">已选 ${pieces} 件，合计 ${total} 金币</span>
            <button type="button" data-action="modal-close">取消</button>
            <button type="button" class="primary" data-action="sell-gun-confirm" ${pieces === 0 || blocked ? 'disabled' : ''}>出售所选</button>
        </div>
    </div>`;
}

function confirmModalHtml(modal) {
    const body = modal.bodyHtml ?? `<p>${esc(modal.body ?? '')}</p>`;
    return `<div class="modal-card">
        ${modalHead(modal.title ?? '确认')}
        <div class="modal-body">
            ${body}
            ${modal.warning ? `<div class="modal-warning ${modal.danger ? 'modal-danger' : ''}">${esc(modal.warning)}</div>` : ''}
        </div>
        <div class="modal-foot">
            <button type="button" data-action="modal-close">取消</button>
            <button type="button" class="${modal.danger ? 'danger' : 'primary'}" data-action="modal-confirm" ${modal.confirmDisabled ? 'disabled' : ''}>${esc(modal.confirmLabel ?? '确认')}</button>
        </div>
    </div>`;
}

function weaponSummaryBarHtml(bar) {
    const finite = Number.isFinite(Number(bar.value));
    const digits = bar.unit === '米' ? 1 : 0;
    const value = finite ? `${num(bar.value, digits)}${bar.unit ? ' ' + bar.unit : ''}` : '—';
    const percent = Math.max(0, Math.min(100, Number(bar.percent) || 0));
    return `<div class="weapon-summary-row">
        <div class="weapon-summary-label">${esc(bar.label)}</div>
        <div class="weapon-summary-value">${esc(value)}</div>
        <div class="weapon-summary-track"><span style="width:${percent}%"></span></div>
    </div>`;
}

function weaponDetailStatRowHtml(row) {
    const finite = row.value !== null && row.value !== undefined && Number.isFinite(Number(row.value));
    const value = finite ? `${num(row.value, row.rpm ? 0 : 3)}${row.unit ? ' ' + row.unit : ''}` : '—';
    return `<div class="weapon-detail-row"><span>${esc(row.label)}</span><b>${esc(value)}</b></div>`;
}

function openWeaponDetail(gunId) {
    const gun = itemOf(gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse' || !rawWeaponOfDefId(gun.defId)) {
        return;
    }
    ui.modal = {type: 'weaponDetail', gunId: gun.id};
    renderModal();
}

function weaponDetailModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse') {
        return `<div class="modal-card">${modalHead('武器详情')}
            <div class="modal-body"><p>枪械已不在仓库。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const def = definitionOf(gun.defId);
    const model = gunsmithModelFor(gun, actualDefMap(gun));
    if (!def || !model.rawWeapon) {
        return `<div class="modal-card">${modalHead('武器详情')}
            <div class="modal-body"><p>枪械定义当前不可用。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const sellBlocked = !gunCanBeSold(gun);
    const partTiles = SLOT_KEYS.filter(slot => model.accessible[slot] || model.actual[slot]).map(slot => {
        const installed = model.actual[slot];
        const accessible = model.accessible[slot];
        const label = installed ? installed.name : accessible ? defaultSlotLabel(slot,model.rawWeapon) : '不可用';
        const art = installed ? partSwatch(installed) : `<div class="part-swatch empty">${accessible ? '空' : '—'}</div>`;
        return `<div class="weapon-part-tile ${installed ? 'installed' : ''} ${accessible ? '' : 'locked'}">
            <div class="weapon-part-icon">${art}</div>
            <span class="weapon-part-slot">${esc(SLOT_LABELS[slot])}</span>
            <b>${esc(label)}</b>
        </div>`;
    }).join('');
    const bars = ratings.weaponSummaryBars(model.effectiveStats, model.score, model.baseStats);
    const details = ratings.weaponDetailRows(model.effectiveStats);
    return `<div class="modal-card weapon-detail-card">
        ${modalHead(def.name)}
        <div class="modal-body weapon-detail-body">
            ${model.hasBlocked ? '<div class="banner warn"><strong>待处理</strong><div>枪上存在当前配置中缺失的参数定义；出售暂不可用，实际配装仍会保留。</div></div>' : ''}
            <div class="weapon-detail-actions">
                <button type="button" class="small" data-action="weapon-sell" data-id="${gun.id}" ${sellBlocked ? 'disabled' : ''} title="${sellBlocked ? '含定义缺失的配件，暂不能出售' : ''}">出售</button>
                <button type="button" class="small" data-action="weapon-gunsmith" data-id="${gun.id}">改装</button>
                <button type="button" class="small primary" data-action="weapon-equip" data-id="${gun.id}">替换/装备</button>
                <button type="button" class="small" data-action="weapon-attributes" data-id="${gun.id}">详细属性</button>
            </div>
            <h3 class="weapon-detail-section-title">配件</h3>
            <div class="weapon-part-grid">${partTiles}</div>
            <h3 class="weapon-detail-section-title">属性</h3>
            <div class="weapon-summary-list">${bars.map(weaponSummaryBarHtml).join('')}</div>
            <h3 class="weapon-detail-section-title">详细数值</h3>
            <div class="weapon-detail-stats">${details.map(weaponDetailStatRowHtml).join('')}</div>
        </div>
    </div>`;
}

function planRenameModalHtml(modal) {
    const plan = view.profile.plans?.[modal.gunBaseId]?.[modal.index];
    if (!plan) {
        return `<div class="modal-card">${modalHead('重命名方案')}<div class="modal-body"><p>方案已不存在。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    return `<div class="modal-card">
        ${modalHead('重命名方案', `方案 ${modal.index + 1}`)}
        <div class="modal-body">
            <label class="field">方案名称（1 至 ${view.limits?.planNameMax ?? 12} 个字符）
                <input id="plan-name-input" type="text" maxlength="${view.limits?.planNameMax ?? 12}" value="${esc(plan.name)}" autocomplete="off">
            </label>
        </div>
        <div class="modal-foot">
            <button type="button" data-action="modal-close">取消</button>
            <button type="button" class="primary" data-action="plan-rename-confirm">保存名称</button>
        </div>
    </div>`;
}

function modalHtml(modal) {
    switch (modal.type) {
        case 'market':
            return marketModalHtml(modal);
        case 'equip':
            return equipModalHtml(modal);
        case 'sellGun':
            return sellGunModalHtml(modal);
        case 'confirm':
            return confirmModalHtml(modal);
        case 'planRename':
            return planRenameModalHtml(modal);
        case 'savePlan':
            return savePlanModalHtml(modal);
        case 'planManage':
            return planManageModalHtml(modal);
        case 'weaponDetail':
            return weaponDetailModalHtml(modal);
        case 'detail':
            return highDetailModalHtml(modal);
        default:
            return '';
    }
}

/* ---------- Actions ---------- */

function toggleSellSelection(itemId) {
    const item = itemOf(itemId);
    if (!item || !itemCanBeSold(item) || item.location?.type !== 'warehouse') {
        return;
    }
    if (ui.sellSelection.has(itemId)) {
        ui.sellSelection.delete(itemId);
    } else {
        ui.sellSelection.add(itemId);
    }
    render();
}

function openPlanApply(index) {
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    const plan = rawWeapon ? view.profile.plans?.[rawWeapon.id]?.[index] : null;
    if (!gun || !rawWeapon || !plan) {
        return;
    }
    if (planIsEmpty(plan)) {
        toast('空方案不可应用', 'error');
        return;
    }
    if (hasUnknownInstalledParts(gun)) {
        toast('这把枪有定义缺失的配件，暂不能应用方案', 'error');
        return;
    }
    const availability = planAvailability(gun, plan);
    const compatibility = planCompatibility(rawWeapon, plan);
    let warning = '';
    let confirmDisabled = false;
    if (!compatibility.ok) {
        warning = compatibility.reason;
        confirmDisabled = true;
    } else if (availability.cost > view.profile.balance) {
        warning = `金币不足，还差 ${availability.cost - view.profile.balance} 金币。`;
        confirmDisabled = true;
    }
    const bodyHtml = `<p>将方案「${esc(plan.name)}」应用到 <b>${esc(rawWeapon.name)}</b>：整套替换为方案中的额外配件。</p>
        <p>方案中缺少的配件：<b>${availability.missing}</b> 件，购买需要 <b>${availability.cost}</b> 金币。仓库闲置或当前枪已安装的同型配件会优先使用；未在方案中的当前额外配件会退回仓库。</p>
        <p>应用成功后，当前预安装和候选对比会重置为方案结果。失败时金币、库存、记录和实际安装均不变。</p>`;
    openConfirm({
        title: '应用方案',
        bodyHtml,
        warning,
        confirmDisabled,
        confirmLabel: availability.cost > 0 ? '购买并应用' : '应用方案',
        onConfirm: async () => {
            const result = await postAction('plan/apply', {gunId: gun.id, index, buyMissing: true});
            ui.gunsmith.pending = {};
            ui.gunsmith.candidate = null;
            sanitizeGunsmith();
            render();
            toast(result.purchased ? `已购买 ${result.purchased} 件配件并应用方案` : '方案已应用', 'ok');
        }
    });
}

function openPlanSave(index) {
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    const plan = rawWeapon ? view.profile.plans?.[rawWeapon.id]?.[index] : null;
    if (!gun || !rawWeapon || !plan) {
        return;
    }
    const model = gunsmithModelFor(gun);
    const parts = effectivePlanParts(model);
    openConfirm({
        title: `覆盖方案 ${index + 1}`,
        bodyHtml: `<p>将用当前编辑配装（含预安装）覆盖方案「${esc(plan.name)}」。</p>
            <p>方案只保存型号与组合，不占用物品，也不会立即改变实际安装；只有应用时才检查兼容和库存。</p>`,
        confirmLabel: '覆盖保存',
        onConfirm: async () => {
            await postAction('plan/save', {gunBaseId: rawWeapon.id, index, parts});
            toast(`已覆盖方案「${plan.name}」`, 'ok');
        }
    });
}

function openPlanDelete(index) {
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    const plan = rawWeapon ? view.profile.plans?.[rawWeapon.id]?.[index] : null;
    if (!gun || !rawWeapon || !plan) {
        return;
    }
    if (planIsEmpty(plan)) {
        toast('空方案不可删除', 'error');
        return;
    }
    openConfirm({
        title: `删除方案 ${index + 1}`,
        bodyHtml: `<p>将清空方案「${esc(plan.name)}」的组合并恢复默认名称「方案${index + 1}」。每型号始终保留 5 套方案，本次操作不会影响实际安装。</p>`,
        danger: true,
        confirmLabel: '删除',
        onConfirm: async () => {
            await postAction('plan/delete', {gunBaseId: rawWeapon.id, index});
            toast('方案已删除（已清空）', 'ok');
        }
    });
}

function normalizedPlanParts(parts) {
    const result = {};
    for (const slot of SLOT_KEYS) {
        result[slot] = parts?.[slot] ?? null;
    }
    return result;
}

function planImageHtml(gun, plan = null) {
    if (!gun) {
        return '';
    }
    if (plan && planIsEmpty(plan)) {
        return emptyPlanArtHtml();
    }
    const model = plan ? planPreviewModel(gun, plan) : gunsmithModelFor(gun);
    const def = definitionOf(gun.defId);
    if (model.rawWeapon) {
        return `<div class="plan-preview-art">${gunSvgHtml(model)}</div>`;
    }
    return `<div class="plan-preview-art"><img src="${esc(def?.image ?? '/rifle.svg')}" alt="" draggable="false"></div>`;
}

function openSavePlanModal() {
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!gun || !rawWeapon) {
        return;
    }
    const plans = plansFor(rawWeapon);
    if (!plans.length) {
        toast('当前枪型没有可保存的方案位', 'error');
        return;
    }
    const gs = ui.gunsmith;
    const previewPlan = gs.section === 'plans' && gs.planPreview >= 0 ? plans[gs.planPreview] : null;
    let selected = 0;
    let sourceParts;
    let sourceLabel;
    if (previewPlan && !planIsEmpty(previewPlan)) {
        selected = gs.planPreview;
        sourceParts = normalizedPlanParts(previewPlan.parts);
        sourceLabel = `方案「${planDisplayName(previewPlan)}」预览`;
    } else {
        sourceParts = effectivePlanParts(gunsmithModelFor(gun));
        sourceLabel = '当前编辑配装（含预安装）';
    }
    const destination = plans[selected] ?? plans[0];
    ui.modal = {
        type: 'savePlan', gunId: gun.id, gunBaseId: rawWeapon.id,
        sourceParts, sourceLabel, selected, name: planIsEmpty(destination) ? '' : destination.name
    };
    renderModal();
    requestAnimationFrame(() => {
        const input = $('#save-plan-name');
        if (input) {
            input.focus();
            input.select();
        }
    });
}

function savePlanModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!gun || !rawWeapon) {
        return `<div class="modal-card">${modalHead('保存方案')}
            <div class="modal-body"><p>枪械或方案数据已不存在。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const plans = plansFor(rawWeapon);
    if (!plans.length) {
        return `<div class="modal-card">${modalHead('保存方案')}
            <div class="modal-body"><p>当前枪型没有方案位。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    if (!Number.isInteger(modal.selected) || !plans[modal.selected]) {
        modal.selected = 0;
    }
    if (typeof modal.name !== 'string') {
        modal.name = planIsEmpty(plans[modal.selected]) ? '' : plans[modal.selected].name;
    }
    const cards = plans.map((plan, index) => {
        const selected = modal.selected === index;
        const empty = planIsEmpty(plan);
        return `<button type="button" class="save-plan-slot ${selected ? 'selected' : ''} ${empty ? 'empty' : ''}" data-action="save-plan-select" data-index="${index}" aria-pressed="${selected}">
            <span class="save-plan-slot-name">${esc(planDisplayName(plan))}</span>
            <span class="save-plan-slot-art">${empty ? emptyPlanArtHtml() : planImageHtml(gun, plan)}</span>
        </button>`;
    }).join('');
    const maxLength = view.limits?.planNameMax ?? 12;
    return `<div class="modal-card save-plan-card">
        <button type="button" class="modal-close save-plan-close" data-action="modal-close" aria-label="关闭">×</button>
        <div class="save-plan-body">
            <label class="save-plan-name" for="save-plan-name">
                <span>方案命名</span>
                <span class="save-plan-name-input">
                    <input id="save-plan-name" type="text" maxlength="${maxLength}" value="${esc(modal.name)}" placeholder="输入方案名称" autocomplete="off">
                    <button type="button" class="save-plan-clear" data-action="save-plan-clear-name" aria-label="清除名称">×</button>
                </span>
            </label>
            <h3>选择保存位置</h3>
            <div class="save-plan-grid">${cards}</div>
            <p class="save-plan-source">保存源：${esc(modal.sourceLabel)}</p>
        </div>
        <div class="save-plan-foot"><button type="button" class="primary save-plan-submit" data-action="save-plan-submit">保存</button></div>
    </div>`;
}

function openPlanManageModal() {
    const gun = itemOf(ui.gunsmith.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!gun || !rawWeapon) {
        return;
    }
    ui.modal = {type: 'planManage', gunId: gun.id};
    renderModal();
}

function planManageModalHtml(modal) {
    const gun = itemOf(modal.gunId);
    const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
    if (!gun || !rawWeapon) {
        return `<div class="modal-card">${modalHead('方案管理')}
            <div class="modal-body"><p>枪械或方案数据已不存在。</p></div>
            <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div></div>`;
    }
    const plans = plansFor(rawWeapon);
    const current = gunsmithModelFor(gun);
    const currentCard = `<article class="plan-manage-card current" data-index="-1">
        <div class="plan-manage-head"><b>当前改装</b><span class="pill">当前状态</span></div>
        <div class="plan-manage-image">${planImageHtml(gun)}</div>
        <div class="plan-manage-note">当前编辑配装；不可删除或重命名。</div>
    </article>`;
    const cards = plans.map((plan, index) => {
        const empty = planIsEmpty(plan);
        return `<article class="plan-manage-card ${empty ? 'empty' : ''}" data-index="${index}">
            <div class="plan-manage-head"><b title="${esc(planDisplayName(plan))}">${esc(planDisplayName(plan))}</b><span class="muted">方案 ${index + 1}</span></div>
            <div class="plan-manage-image ${empty ? 'empty' : ''}">${empty ? emptyPlanArtHtml() : planImageHtml(gun, plan)}</div>
            ${empty
                ? '<div class="plan-manage-note">空位置；可在保存方案时选用。</div>'
                : `<div class="plan-manage-actions">
                    <button type="button" class="small primary" data-action="plan-apply" data-index="${index}" ${current.hasBlocked ? 'disabled' : ''} title="${current.hasBlocked ? '请先恢复调参配置以处理缺失定义的配件' : ''}">应用</button>
                    <button type="button" class="small" data-action="plan-rename" data-index="${index}">重命名</button>
                    <button type="button" class="small danger" data-action="plan-delete" data-index="${index}">删除</button>
                </div>`}
        </article>`;
    }).join('');
    return `<div class="modal-card">
        ${modalHead('方案管理', '第一张为当前改装，其余是五个方案位；空方案不可应用、重命名或删除；当前改装不可删除或重命名。')}
        <div class="modal-body"><div class="plan-manage-grid">${currentCard}${cards}</div></div>
        <div class="modal-foot"><button type="button" data-action="modal-close">关闭</button></div>
    </div>`;
}

function firstEmptyPrimarySlot() {
    return [0, 1].find(index => !view.profile.equipment[index]) ?? -1;
}

function openGunsmithFor(gunId) {
    if (!itemOf(gunId)) {
        return;
    }
    ui.gunMenu = null;
    ui.modal = null;
    ui.tab = 'gunsmith';
    const gs = ui.gunsmith;
    gs.gunId = gunId;
    gs.slot = null;
    gs.candidate = null;
    gs.pending = {};
    gs.section = 'mod';
    gs.planPreview = -1;
    sanitizeGunsmith();
    render();
}

function sellWarehouseGunOrToast(gunId) {
    const gun = itemOf(gunId);
    if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse') {
        return;
    }
    if (!gunCanBeSold(gun)) {
        toast('这把枪含定义缺失的配件，暂不能出售', 'error');
        return;
    }
    openSellGunModal(gunId);
}

async function handleAction(action, element) {
    const data = element.dataset;
    const gs = ui.gunsmith;
    if (ui.gunMenu) {
        closeGunMenu();
    }
    switch (action) {
        case 'tab': {
            if (ui.tab === 'market' && data.tab !== 'market') {
                ui.sellSelection.clear();
            }
            ui.tab = data.tab;
            if (ui.tab === 'gunsmith') {
                sanitizeGunsmith();
            }
            render();
            break;
        }
        case 'sell-entry':
            ui.tab = 'market';
            ui.marketMode = 'sell';
            ui.sellPage = 0;
            ui.sellSelection.clear();
            render();
            break;
        case 'modal-close':
            closeModal();
            break;
        case 'modal-confirm': {
            const modal = ui.modal;
            if (!modal || modal.type !== 'confirm' || modal.confirmDisabled || typeof modal.onConfirm !== 'function') {
                return;
            }
            const ok = await submit(modal.onConfirm);
            if (ok && ui.modal === modal) {
                closeModal();
            }
            break;
        }
        case 'inv-prev':
            ui.invPage = Math.max(0, ui.invPage - 1);
            render();
            break;
        case 'inv-next':
            ui.invPage = Math.min(lastPageOf(warehouseItems()), ui.invPage + 1);
            render();
            break;
        case 'sort-inventory':
            ui.sellSelection.clear();
            ui.invPage = 0;
            await submit(async () => {
                await postAction('sort');
                toast('已整理全部分页并移除多余空页', 'ok');
            });
            break;
        case 'sort-sell':
            ui.sellSelection.clear();
            ui.sellPage = 0;
            await submit(async () => {
                await postAction('sort');
                toast('已整理全部分页并移除多余空页', 'ok');
            });
            break;
        case 'unequip': {
            const slot = Number(data.slot);
            await submit(async () => {
                await postAction('unequip', {slot});
                toast('已卸回仓库', 'ok');
            });
            break;
        }
        case 'open-gunsmith': {
            openGunsmithFor(data.id);
            break;
        }
        case 'gun-menu-detail':
            openWeaponDetail(data.id);
            break;
        case 'gun-menu-equip': {
            const gun = itemOf(data.id);
            const slot = firstEmptyPrimarySlot();
            if (!gun || slot < 0) {
                toast('主武器 1 和 2 都已占用', 'error');
                break;
            }
            await dragEquipGun(gun, slot);
            break;
        }
        case 'gun-menu-sell':
            sellWarehouseGunOrToast(data.id);
            break;
        case 'gun-menu-gunsmith':
            openGunsmithFor(data.id);
            break;
        case 'weapon-sell':
            sellWarehouseGunOrToast(data.id);
            break;
        case 'weapon-gunsmith':
            openGunsmithFor(data.id);
            break;
        case 'weapon-equip': {
            const gun = itemOf(data.id);
            if (!gun || gun.kind !== 'gun' || gun.location?.type !== 'warehouse') {
                break;
            }
            const slot = firstEmptyPrimarySlot();
            if (slot >= 0) {
                await dragEquipGun(gun, slot);
            } else {
                ui.modal = {type: 'equip', gunId: gun.id};
                renderModal();
            }
            break;
        }
        case 'weapon-attributes': {
            const gun = itemOf(data.id);
            if (!gun || !rawWeaponOfDefId(gun.defId)) {
                break;
            }
            if (!ratings.DETAIL_PAGES.some(page => page.id === gs.detailPage)) {
                gs.detailPage = 'damage';
            }
            ui.modal = {type: 'detail', gunId: gun.id, source: 'actual', planIndex: null};
            renderModal();
            break;
        }
        case 'equip-gun': {
            const slot = Number(data.slot);
            const gunId = data.id;
            const ok = await submit(async () => {
                const result = await postAction('equip', {gunId, slot});
                toast(result.returnedGunId ? `已装备到主武器 ${slot + 1}，原枪已连同配件回仓` : `已装备到主武器 ${slot + 1}`, 'ok');
            });
            if (ok) {
                closeModal();
            }
            break;
        }
        case 'market-mode':
            if (ui.marketMode !== data.mode) {
                ui.sellSelection.clear();
                ui.marketMode = data.mode;
            }
            render();
            break;
        case 'market-category':
            ui.marketCategory = data.id;
            render();
            break;
        case 'market-favorite-filter':
            ui.marketFavoritesOnly = !ui.marketFavoritesOnly;
            render();
            break;
        case 'open-market':
            ui.modal = {type: 'market', defId: data.id};
            renderModal();
            break;
        case 'favorite':
            await submit(async () => {
                await postAction('favorite', {defId: data.id});
            });
            break;
        case 'buy-def': {
            const name = definitionOf(data.id)?.name ?? '物品';
            await submit(async () => {
                await postAction('buy', {defId: data.id});
                toast(`已购买「${name}」1 件并自动入库`, 'ok');
            });
            break;
        }
        case 'sell-prev':
            ui.sellPage = Math.max(0, ui.sellPage - 1);
            ui.sellSelection.clear();
            render();
            break;
        case 'sell-next':
            ui.sellPage = Math.min(lastPageOf(warehouseItems()), ui.sellPage + 1);
            ui.sellSelection.clear();
            render();
            break;
        case 'sell-toggle':
            toggleSellSelection(data.id);
            break;
        case 'sell-clear':
            ui.sellSelection.clear();
            render();
            break;
        case 'sell-expand':
            openSellGunModal(data.id);
            break;
        case 'sell-batch': {
            if (!ui.sellSelection.size) {
                break;
            }
            const ids = [...ui.sellSelection];
            const page = ui.sellPage;
            const summary = selectionSummary(ids);
            openConfirm({
                title: '确认出售',
                bodyHtml: `<p>将出售仓库第 ${page + 1} 页选中的：枪 <b>${summary.gunCount}</b> 把、配件 <b>${summary.partCount}</b> 件，合计 <b>${summary.pieceCount}</b> 件，总收入 <b>${summary.gold}</b> 金币。</p>
                    <p>勾选的整枪会连同已安装的额外配件一起出售；确认后立即按件结算，并为每一件生成交易记录。</p>`,
                confirmLabel: '确认出售',
                onConfirm: async () => {
                    const result = await postAction('sell-batch', {itemIds: ids, page});
                    ui.sellSelection.clear();
                    toast(`已出售 ${result.pieceCount} 件，获得 ${result.gold} 金币`, 'ok');
                }
            });
            break;
        }
        case 'sell-gun-all': {
            if (!ui.modal || ui.modal.type !== 'sellGun') {
                break;
            }
            const gun = itemOf(ui.modal.gunId);
            if (!gun) {
                break;
            }
            ui.modal.selected = data.mode === 'all' ? new Set([gun.id, ...gun.equipped]) : new Set();
            renderModal();
            break;
        }
        case 'sell-gun-confirm': {
            if (!ui.modal || ui.modal.type !== 'sellGun') {
                break;
            }
            const gun = itemOf(ui.modal.gunId);
            if (!gun || gun.location?.type !== 'warehouse') {
                break;
            }
            const selected = ui.modal.selected instanceof Set ? new Set(ui.modal.selected) : new Set();
            const includeGun = selected.has(gun.id);
            const partIds = [...selected].filter(id => id !== gun.id && gun.equipped.includes(id));
            if (!includeGun && !partIds.length) {
                break;
            }
            let partCount = 0;
            let gold = includeGun ? priceOf(definitionOf(gun.defId) ?? {price: 1}) : 0;
            if (includeGun) {
                partCount = 0;
            }
            for (const id of partIds) {
                const part = itemOf(id);
                const partDef = part ? definitionOf(part.defId) : null;
                if (partDef) {
                    partCount++;
                    gold += priceOf(partDef);
                }
            }
            openConfirm({
                title: '确认出售',
                bodyHtml: `<p>将出售：${includeGun ? '枪械本体 1 件' : ''}${includeGun && partCount ? '，' : ''}${partCount ? `额外配件 ${partCount} 件` : ''}，合计 <b>${(includeGun ? 1 : 0) + partCount}</b> 件，总收入 <b>${gold}</b> 金币。</p>
                    <p>未选中的已安装配件保留在枪上；如果枪本体被卖出，未选中的配件会退回仓库。</p>`,
                confirmLabel: '确认出售',
                onConfirm: async () => {
                    const result = await postAction('sell-gun', {gunId: gun.id, includeGun, partIds});
                    ui.sellSelection.delete(gun.id);
                    toast(`已出售 ${result.pieceCount} 件，获得 ${result.gold} 金币`, 'ok');
                }
            });
            break;
        }
        case 'history-prev':
            ui.historyPage = Math.max(0, ui.historyPage - 1);
            render();
            break;
        case 'history-next':
            ui.historyPage = Math.min(
                Math.max(1, Math.ceil(view.profile.transactions.length / 20)) - 1,
                ui.historyPage + 1);
            render();
            break;
        case 'gunsmith-slot':
            gs.slot = data.slot;
            gs.candidate = null;
            render();
            break;
        case 'gunsmith-candidate':
            gs.candidate = data.id;
            render();
            break;
        case 'clear-candidate':
            gs.candidate = null;
            render();
            break;
        case 'gunsmith-preinstall': {
            const def = definitionOf(data.id);
            if (!def || !gs.slot) {
                break;
            }
            if (gs.pending[gs.slot] === def.id) {
                delete gs.pending[gs.slot];
            } else {
                gs.pending[gs.slot] = def.id;
            }
            gs.candidate = null;
            sanitizeGunsmith();
            render();
            break;
        }
        case 'gunsmith-install': {
            const gunId = gs.gunId;
            const defId = data.id;
            const name = definitionOf(defId)?.name ?? '配件';
            await submit(async () => {
                await postAction('install', {gunId, defId});
                gs.candidate = null;
                sanitizeGunsmith();
                render();
                toast(`已安装「${name}」`, 'ok');
            });
            break;
        }
        case 'gunsmith-buy-install': {
            const gunId = gs.gunId;
            const defId = data.id;
            const name = definitionOf(defId)?.name ?? '配件';
            await submit(async () => {
                await postAction('buy-install', {gunId, defId});
                gs.candidate = null;
                sanitizeGunsmith();
                render();
                toast(`已购买并安装「${name}」`, 'ok');
            });
            break;
        }
        case 'gunsmith-uninstall': {
            const gunId = gs.gunId;
            const slot = data.slot;
            await submit(async () => {
                const result = await postAction('uninstall', {gunId, slot});
                gs.candidate = null;
                sanitizeGunsmith();
                render();
                if (result.changed) {
                    toast('已卸下配件并退回仓库', 'ok');
                }
            });
            break;
        }
        case 'toggle-base':
            gs.showBase = !gs.showBase;
            render();
            break;
        case 'gunsmith-section':
            gs.section = data.section === 'plans' ? 'plans' : 'mod';
            sanitizeGunsmith();
            render();
            break;
        case 'plan-preview':
            {
                const index = Number(data.index);
                const gun = itemOf(gs.gunId);
                const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
                const plan = rawWeapon ? view.profile.plans?.[rawWeapon.id]?.[index] : null;
                gs.planPreview = index >= 0 && plan && !planIsEmpty(plan) ? index : -1;
            }
            sanitizeGunsmith();
            render();
            break;
        case 'open-save-plan':
            openSavePlanModal();
            break;
        case 'open-plan-manage':
            openPlanManageModal();
            break;
        case 'save-plan-select': {
            const modal = ui.modal;
            if (!modal || modal.type !== 'savePlan') {
                break;
            }
            const index = Number(data.index);
            const plan = view.profile.plans?.[modal.gunBaseId]?.[index];
            if (!plan) {
                break;
            }
            modal.selected = index;
            modal.name = planIsEmpty(plan) ? '' : plan.name;
            renderModal();
            break;
        }
        case 'save-plan-clear-name': {
            const modal = ui.modal;
            if (!modal || modal.type !== 'savePlan') {
                break;
            }
            modal.name = '';
            renderModal();
            requestAnimationFrame(() => $('#save-plan-name')?.focus());
            break;
        }
        case 'save-plan-submit': {
            const modal = ui.modal;
            if (!modal || modal.type !== 'savePlan') {
                break;
            }
            const input = $('#save-plan-name');
            if (input) {
                modal.name = input.value;
            }
            const name = String(modal.name ?? '').trim();
            if (!name) {
                toast('请输入方案名称', 'error');
                $('#save-plan-name')?.focus();
                break;
            }
            const plans = view.profile.plans?.[modal.gunBaseId];
            const destination = Array.isArray(plans) ? plans[modal.selected] : null;
            if (!destination) {
                break;
            }
            const save = async () => {
                await postAction('plan/save', {gunBaseId: modal.gunBaseId, index: modal.selected, parts: modal.sourceParts, name});
                if (ui.gunsmith.section === 'plans') {
                    ui.gunsmith.planPreview = modal.selected;
                    sanitizeGunsmith();
                    render();
                }
                toast('方案已保存', 'ok');
            };
            if (!planIsEmpty(destination)) {
                openConfirm({
                    title: '覆盖已保存方案',
                    bodyHtml: `<p>将用 ${esc(modal.sourceLabel)} 覆盖方案「${esc(destination.name)}」${name !== destination.name ? `，并重命名为「${esc(name)}」` : ''}。</p>
                        <p>方案只保存型号与组合，不占用物品，也不会立即改变实际安装；只有应用时才检查兼容和库存。</p>`,
                    confirmLabel: '覆盖保存',
                    onConfirm: save
                });
            } else {
                const ok = await submit(save);
                if (ok) {
                    closeModal();
                }
            }
            break;
        }
        case 'open-details': {
            const gun = itemOf(gs.gunId);
            if (!gun || !rawWeaponOfDefId(gun.defId)) {
                break;
            }
            if (!ratings.DETAIL_PAGES.some(page => page.id === gs.detailPage)) {
                gs.detailPage = 'damage';
            }
            const rawWeapon = rawWeaponOfDefId(gun.defId);
            const previewPlan = gs.planPreview >= 0 ? plansFor(rawWeapon)[gs.planPreview] : null;
            const source = gs.section === 'plans' && previewPlan && !planIsEmpty(previewPlan) ? 'plan' : 'current';
            ui.modal = {type: 'detail', gunId: gun.id, source, planIndex: source === 'plan' ? gs.planPreview : null};
            renderModal();
            break;
        }
        case 'detail-page':
            gs.detailPage = data.page;
            renderModal();
            break;
        case 'clear-pending':
            gs.pending = {};
            gs.candidate = null;
            render();
            break;
        case 'plan-apply':
            openPlanApply(Number(data.index));
            break;
        case 'plan-save':
            openPlanSave(Number(data.index));
            break;
        case 'plan-rename': {
            const gun = itemOf(gs.gunId);
            const rawWeapon = gun ? rawWeaponOfDefId(gun.defId) : null;
            const index = Number(data.index);
            if (!rawWeapon || !view.profile.plans?.[rawWeapon.id]?.[index]) {
                break;
            }
            if (planIsEmpty(view.profile.plans[rawWeapon.id][index])) {
                toast('空方案不可重命名', 'error');
                break;
            }
            ui.modal = {type: 'planRename', gunBaseId: rawWeapon.id, index};
            renderModal();
            requestAnimationFrame(() => {
                const input = $('#plan-name-input');
                if (input) {
                    input.focus();
                    input.select();
                }
            });
            break;
        }
        case 'plan-rename-confirm': {
            const modal = ui.modal;
            const input = $('#plan-name-input');
            if (!modal || modal.type !== 'planRename' || !input) {
                break;
            }
            const currentPlan = view.profile.plans?.[modal.gunBaseId]?.[modal.index];
            if (!currentPlan || planIsEmpty(currentPlan)) {
                toast('空方案不可重命名', 'error');
                break;
            }
            const ok = await submit(async () => {
                await postAction('plan/rename', {gunBaseId: modal.gunBaseId, index: modal.index, name: input.value});
            });
            if (ok) {
                closeModal();
                toast('方案已重命名', 'ok');
            }
            break;
        }
        case 'plan-delete':
            openPlanDelete(Number(data.index));
            break;
        default:
            console.warn('未处理的玩家工作台操作：', action);
    }
}

/* ---------- Events and boot ---------- */

document.addEventListener('click', event => {
    const element = event.target.closest?.('[data-action]');
    if (!element) {
        return;
    }
    event.preventDefault();
    handleAction(element.dataset.action, element).catch(error => {
        console.error(error);
        if (!error.resetRequired) {
            toast(error.message || '操作失败', 'error');
        }
    });
});

document.addEventListener('input', event => {
    if (event.target.id === 'market-search') {
        ui.marketSearch = event.target.value;
        updatePurchaseList();
        return;
    }
    if (event.target.id === 'save-plan-name' && ui.modal?.type === 'savePlan') {
        ui.modal.name = event.target.value;
    }
});

document.addEventListener('change', event => {
    const target = event.target;
    if (target.id === 'gun-select') {
        ui.gunsmith.gunId = target.value;
        ui.gunsmith.slot = null;
        ui.gunsmith.candidate = null;
        ui.gunsmith.pending = {};
        ui.gunsmith.planPreview = -1;
        sanitizeGunsmith();
        render();
        return;
    }
    if (target.matches?.('input[data-sell-part]') && ui.modal?.type === 'sellGun') {
        const id = target.dataset.sellPart;
        if (target.checked) {
            ui.modal.selected.add(id);
        } else {
            ui.modal.selected.delete(id);
        }
        renderModal();
    }
});

window.addEventListener('pointerdown', onPointerDown, {passive: false});
window.addEventListener('pointermove', onPointerMove);
window.addEventListener('pointerup', onPointerUp);
window.addEventListener('pointercancel', onPointerCancel);
window.addEventListener('blur', onPointerCancel);
window.addEventListener('resize', scheduleSlotLines);

document.addEventListener('pointerdown', event => {
    if (!ui.gunMenu) {
        return;
    }
    if (event.target.closest?.('#gun-menu')) {
        return;
    }
    closeGunMenu();
}, true);

document.addEventListener('keydown', event => {
    if (event.key === 'Escape' && ui.gunMenu) {
        event.preventDefault();
        closeGunMenu();
    }
});

const modalElement = $('#modal');
modalElement.addEventListener('cancel', event => {
    event.preventDefault();
    closeModal();
});
modalElement.addEventListener('click', event => {
    if (event.target === modalElement) {
        closeModal();
    }
});

async function boot() {
    try {
        await loadProfiles();
        profilesReady = true;
    } catch (error) {
        console.warn('无法加载武器侧视图：', error);
    }
    try {
        await readState();
    } catch (error) {
        $('#view').innerHTML = `<div class="error-state">
            <h1>无法打开玩家工作台</h1>
            <p>${esc(error.message)}</p>
            <p>请确认已通过 PlayerWorkbench.bat 启动，然后刷新页面重试。</p>
        </div>`;
    }
}

boot();
