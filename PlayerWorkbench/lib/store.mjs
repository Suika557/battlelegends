import fs from 'node:fs';
import path from 'node:path';
import {loadBalance} from './balance.mjs';
import {loadSizes} from './sizes.mjs';
import {buildCatalog} from './catalog.mjs';
import {initialProfile, normalizeProfile, validateProfile} from './profile.mjs';
import {buildEquipment, writeEquipment} from './equipment.mjs';
import {atomicWriteJson, readJsonFile} from './io.mjs';

export function playerPaths(root) {
    const directory = path.join(path.resolve(root), 'Saved', 'Player');
    return {
        directory,
        profile: path.join(directory, 'profile.json'),
        backup: path.join(directory, 'profile.backup.json'),
        equipment: path.join(directory, 'equipment.json')
    };
}

export function buildConfig(root) {
    const balance = loadBalance(root);
    const sizes = loadSizes(root);
    const catalog = buildCatalog(balance.data, sizes);
    return {balance, sizes, catalog};
}

export function inspectProfileFile(file) {
    if (!fs.existsSync(file)) {
        return {exists: false, valid: false};
    }
    try {
        const profile = validateProfile(readJsonFile(file));
        return {exists: true, valid: true, profile};
    } catch (error) {
        return {exists: true, valid: false, error: error.message};
    }
}

function missingDefinitionWarnings(profile, catalog) {
    const seen = new Set();
    const warnings = [];
    const note = defId => {
        if (!catalog.byId.has(defId) && !seen.has(defId)) {
            seen.add(defId);
            warnings.push('存档中有 ' + defId + '，但当前调参配置中已不存在该定义；实例已保留并标记为待处理。');
        }
    };
    for (const item of profile.items) {
        note(item.defId);
    }
    return warnings;
}

function finishLoad(root, paths, config, profile, source, recovered) {
    const {balance, sizes, catalog} = config;
    const warnings = [];
    if (balance.warning) {
        warnings.push(balance.warning);
    }
    const main = inspectProfileFile(paths.profile);
    const backup = inspectProfileFile(paths.backup);
    const rawMain = main.valid ? main.profile : null;
    const before = JSON.stringify(profile);
    normalizeProfile(profile, catalog);
    validateProfile(profile);
    const changed = JSON.stringify(profile) !== before;

    if (source === 'main') {
        if (changed) {
            if (rawMain) {
                atomicWriteJson(paths.backup, rawMain);
            }
            atomicWriteJson(paths.profile, profile);
        } else if (!backup.valid && rawMain) {
            // A missing or damaged backup is replaced with the current valid
            // main so the next corruption still has something to recover from.
            atomicWriteJson(paths.backup, rawMain);
        }
    } else if (source === 'backup') {
        atomicWriteJson(paths.profile, profile);
        warnings.push('主存档损坏，已从上一份有效备份自动恢复。');
    } else {
        atomicWriteJson(paths.profile, profile);
        atomicWriteJson(paths.backup, profile);
    }
    if (recovered && source !== 'backup') {
        warnings.push('已从上一份有效备份恢复存档。');
    }
    warnings.push(...missingDefinitionWarnings(profile, catalog));
    const equipment = buildEquipment(profile, catalog);
    writeEquipment(paths.equipment, equipment, {ifChanged: true});
    return {
        status: 'ok',
        profile,
        source,
        recovered: recovered || source === 'backup',
        warnings,
        changed,
        paths,
        catalog,
        sizes,
        balance,
        equipment
    };
}

// Load the profile with automatic backup recovery, layout / size migration and
// equipment regeneration. Returns a reset-required state instead of throwing
// when both the main profile and its backup are unusable.
export function loadState(root) {
    const paths = playerPaths(root);
    const config = buildConfig(root);
    const main = inspectProfileFile(paths.profile);
    const backup = inspectProfileFile(paths.backup);
    if (main.valid) {
        return finishLoad(root, paths, config, main.profile, 'main', false);
    }
    if (backup.valid) {
        return finishLoad(root, paths, config, backup.profile, 'backup', true);
    }
    if (!main.exists && !backup.exists) {
        const profile = initialProfile(config.catalog);
        return finishLoad(root, paths, config, profile, 'new', false);
    }
    return {
        status: 'reset-required',
        resetRequired: true,
        error: '玩家存档与上一份有效备份均已损坏。请在策划调参工作台（Studio）中重置玩家资料。',
        paths,
        catalog: config.catalog,
        sizes: config.sizes,
        balance: config.balance,
        warnings: config.balance.warning ? [config.balance.warning] : []
    };
}

// Save a validated profile. The previous valid main file becomes the backup
// before the new main is atomically replaced, and equipment.json is rebuilt.
export function saveProfile(root, profile) {
    const paths = playerPaths(root);
    const config = buildConfig(root);
    normalizeProfile(profile, config.catalog);
    validateProfile(profile);
    const current = inspectProfileFile(paths.profile);
    if (current.valid) {
        atomicWriteJson(paths.backup, current.profile);
    }
    atomicWriteJson(paths.profile, profile);
    const equipment = buildEquipment(profile, config.catalog);
    writeEquipment(paths.equipment, equipment, {ifChanged: true});
    return {...config, profile, equipment, paths};
}

// Studio-only reset: both files are overwritten with a fresh profile so an old
// backup can never resurrect previous items or currency.
export function resetProfile(root) {
    const paths = playerPaths(root);
    const config = buildConfig(root);
    const profile = initialProfile(config.catalog);
    normalizeProfile(profile, config.catalog);
    validateProfile(profile);
    atomicWriteJson(paths.profile, profile);
    atomicWriteJson(paths.backup, profile);
    const equipment = buildEquipment(profile, config.catalog);
    writeEquipment(paths.equipment, equipment, {ifChanged: true});
    return {
        status: 'ok',
        profile,
        source: 'reset',
        recovered: false,
        warnings: [],
        changed: true,
        paths,
        catalog: config.catalog,
        sizes: config.sizes,
        balance: config.balance,
        equipment
    };
}
