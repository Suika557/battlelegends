import fs from 'node:fs';
import path from 'node:path';
import {validate} from './model.mjs';
import {readJsonFile} from './io.mjs';

// The player workbench always reads the currently active Studio configuration.
// A broken active file falls back to the shipped default draft, matching the
// way Studio itself opens on an invalid local file.
export function loadBalance(root) {
    const active = path.join(root, 'Saved', 'Balance', 'active.json');
    const fallback = path.join(root, 'Studio', 'default.json');
    let warning = '';
    if (fs.existsSync(active)) {
        try {
            return {data: validate(readJsonFile(active)), source: 'active', warning, path: active};
        } catch (error) {
            warning = '本地调参配置无效，已回退到默认配置：' + error.message;
        }
    }
    const data = validate(readJsonFile(fallback));
    return {data, source: 'default', warning, path: fallback};
}
