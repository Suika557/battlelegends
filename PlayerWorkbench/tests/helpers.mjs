import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {validate} from '../lib/model.mjs';
import {validateSizes} from '../lib/sizes.mjs';
import {buildCatalog} from '../lib/catalog.mjs';
import {initialProfile, validateProfile} from '../lib/profile.mjs';
import {SLOT_KEYS} from '../lib/constants.mjs';

export const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');

// Tests always use the shipped draft and default sizes, never the developer's
// Saved/Balance/active.json or a locally edited sizes.json.
export function defaultBalance() {
    return validate(JSON.parse(fs.readFileSync(path.join(repoRoot, 'Studio', 'default.json'), 'utf8')));
}

export function defaultCatalog(balance = defaultBalance(), sizes = validateSizes({})) {
    return buildCatalog(balance, sizes);
}

export function newProfile(catalog = defaultCatalog()) {
    return validateProfile(initialProfile(catalog));
}

export function blankParts() {
    return Object.fromEntries(SLOT_KEYS.map(slot => [slot, null]));
}

// An isolated project root with the shipped balance draft. Player tests never
// read or write the real Saved/Player directory.
export function tempProject(t, {sizes, active} = {}) {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-player-'));
    fs.mkdirSync(path.join(root, 'Studio'), {recursive: true});
    fs.copyFileSync(path.join(repoRoot, 'Studio', 'default.json'), path.join(root, 'Studio', 'default.json'));
    if (sizes) {
        fs.mkdirSync(path.join(root, 'PlayerWorkbench'), {recursive: true});
        fs.writeFileSync(path.join(root, 'PlayerWorkbench', 'sizes.json'), JSON.stringify(sizes, null, 2));
    }
    if (active) {
        fs.mkdirSync(path.join(root, 'Saved', 'Balance'), {recursive: true});
        fs.writeFileSync(path.join(root, 'Saved', 'Balance', 'active.json'), JSON.stringify(active, null, 2));
    }
    if (t) {
        t.after(() => fs.rmSync(root, {recursive: true, force: true}));
    }
    return root;
}

export function writeProjectJson(root, relative, value) {
    const file = path.join(root, relative);
    fs.mkdirSync(path.dirname(file), {recursive: true});
    fs.writeFileSync(file, JSON.stringify(value, null, 2));
    return file;
}
