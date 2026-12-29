import {fits, openSlots, family} from './model.mjs';
import {sizeForDefinition, sizesSignature} from './sizes.mjs';
import {ITEM_PRICE, SLOT_KEYS} from './constants.mjs';

const gunImages = {m249: '/m249.svg', awm: '/awm.svg', standard: '/rifle.svg', heavy: '/heavy.svg', sks: '/sks.svg'};

// A part is listed as suitable for a gun only when there is at least one valid
// configuration that can hold it. SKS barrel / stock / grips need the advanced
// chassis, and the SKS magazine is fixed and never replaceable.
function applicableGuns(balance, part) {
    const result = [];
    for (const weapon of balance.weapons) {
        if (!fits(weapon, part)) {
            continue;
        }
        if (part.slot === 'body') {
            result.push(weapon.id);
            continue;
        }
        if (family(weapon) !== 'sks') {
            result.push(weapon.id);
            continue;
        }
        if (part.slot === 'mag') {
            continue;
        }
        if (part.slot === 'muzzle' || part.slot === 'optic') {
            result.push(weapon.id);
            continue;
        }
        const chassis = balance.parts.some(candidate => candidate.visual === 'Advanced' && fits(weapon, candidate));
        if (chassis) {
            result.push(weapon.id);
        }
    }
    return result;
}

export function buildCatalog(balance, sizes) {
    const items = [];
    const guns = [];
    const parts = [];
    const byId = new Map();
    for (const weapon of balance.weapons) {
        const size = sizeForDefinition(sizes, {kind: 'gun', gunId: weapon.id});
        const def = {
            id: 'gun:' + weapon.id,
            kind: 'gun',
            gunId: weapon.id,
            name: weapon.name,
            w: size.w,
            h: size.h,
            price: ITEM_PRICE,
            image: gunImages[weapon.id] ?? gunImages.standard
        };
        guns.push(def);
        items.push(def);
        byId.set(def.id, def);
    }
    for (const part of balance.parts) {
        const size = sizeForDefinition(sizes, {kind: 'part', partId: part.id, slot: part.slot});
        const def = {
            id: 'part:' + part.id,
            kind: 'part',
            partId: part.id,
            slot: part.slot,
            name: part.name,
            w: size.w,
            h: size.h,
            price: ITEM_PRICE,
            visual: part.visual ?? '',
            preview: part.preview ?? '',
            mods: {...part.mods}
        };
        parts.push(def);
        items.push(def);
        byId.set(def.id, def);
    }
    for (const def of parts) {
        def.applicableGuns = applicableGuns(balance, balance.parts.find(part => part.id === def.partId));
    }
    for (const def of guns) {
        const weapon = balance.weapons.find(candidate => candidate.id === def.gunId);
        def.openSlotList = openSlots({...weapon, equipped: []}, balance.parts);
    }
    return {
        items,
        guns,
        parts,
        byId,
        balance,
        sizes,
        sizesSignature: sizesSignature(sizes),
        slotKeys: SLOT_KEYS
    };
}

export function rawWeapon(catalog, gunId) {
    return catalog.balance.weapons.find(weapon => weapon.id === gunId);
}

export function rawPart(catalog, partId) {
    return catalog.balance.parts.find(part => part.id === partId);
}

export function catalogGunFor(catalog, gunId) {
    return catalog.guns.find(gun => gun.gunId === gunId);
}

export function catalogPartFor(catalog, partId) {
    return catalog.parts.find(part => part.partId === partId);
}
