import path from 'node:path';
import {loadState, resetProfile} from './store.mjs';

// Studio passes its active-config directory to service(). Only the real project
// layout (<root>/Saved/Balance) may touch the player's Saved/Player files, so
// isolated Studio tests with temporary directories never touch player data.
export function playerRootForBalanceDir(dir) {
    const resolved = path.resolve(dir);
    if (path.basename(resolved) !== 'Balance' || path.basename(path.dirname(resolved)) !== 'Saved') {
        return null;
    }
    return path.dirname(path.dirname(resolved));
}

export function syncPlayerEquipment(root) {
    const state = loadState(root);
    if (state.status !== 'ok') {
        const error = new Error(state.error || '玩家存档不可用');
        error.code = 'PLAYER_RESET_REQUIRED';
        throw error;
    }
    return state;
}

export function resetPlayerProfile(root) {
    return resetProfile(root);
}
