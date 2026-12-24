import fs from 'node:fs';
import {EQUIPMENT_VERSION, SECOND_KEYS} from './constants.mjs';
import {resolve} from './model.mjs';
import {atomicWrite} from './io.mjs';

export function roundSeconds(milliseconds) {
    return Number((milliseconds / 1000).toFixed(6));
}

// Output documented in Docs/Programming/Deliveries/REQ-INV-001-PlayerEquipmentInterface.md.
// `equipped` / `visuals` only read installed extra attachments; factory parts
// embedded in the gun definition are never listed. Missing definitions are
// skipped so a damaged balance catalog cannot crash the UE hand-off.
export function buildEquipment(profile, catalog) {
    const primary = [];
    for (const gunId of profile.equipment) {
        if (!gunId) {
            primary.push(null);
            continue;
        }
        const gun = profile.items.find(item => item.id === gunId);
        const gunDef = gun ? catalog.byId.get(gun.defId) : null;
        const rawGun = gunDef ? catalog.balance.weapons.find(weapon => weapon.id === gunDef.gunId) : null;
        if (!gun || gun.kind !== 'gun' || !gunDef || !rawGun) {
            primary.push(null);
            continue;
        }
        const installedDefs = [];
        const installedIds = [];
        const visuals = [];
        for (const partId of gun.equipped) {
            const part = profile.items.find(item => item.id === partId);
            const def = part ? catalog.byId.get(part.defId) : null;
            if (!def || def.kind !== 'part') {
                continue;
            }
            installedDefs.push(def.partId);
            installedIds.push(def.partId);
            if (def.visual && !visuals.includes(def.visual)) {
                visuals.push(def.visual);
            }
        }
        const final = resolve(catalog.balance, {...rawGun, equipped: installedIds});
        const stats = {};
        for (const key of Object.keys(final)) {
            stats[key] = SECOND_KEYS.includes(key) ? roundSeconds(final[key]) : final[key];
        }
        primary.push({
            instance: gun.id,
            weapon: rawGun.id,
            name: rawGun.name,
            equipped: installedDefs,
            visuals,
            stats
        });
    }
    return {version: EQUIPMENT_VERSION, primary};
}

export function writeEquipment(file, equipment, {ifChanged = true} = {}) {
    const text = JSON.stringify(equipment, null, 2) + '\n';
    if (ifChanged && fs.existsSync(file)) {
        try {
            if (fs.readFileSync(file, 'utf8') === text) {
                return false;
            }
        } catch {}
    }
    atomicWrite(file, text);
    return true;
}

export function readEquipment(file) {
    return JSON.parse(fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, ''));
}
