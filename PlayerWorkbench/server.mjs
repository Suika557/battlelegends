import http from 'node:http';
import {readWorkbenchFile} from '../Studio/preview.mjs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawn} from 'node:child_process';
import {loadState, saveProfile} from './lib/store.mjs';
import {GameError} from './lib/errors.mjs';
import * as game from './lib/domain.mjs';
import {
    MAX_BODY_BYTES,
    MAX_TRANSACTIONS,
    PAGE_CELLS,
    PAGE_COLUMNS,
    PAGE_ROWS,
    PLAN_COUNT,
    PLAN_NAME_MAX,
    TRANSACTIONS_PER_PAGE
} from './lib/constants.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const projectRoot = path.resolve(here, '..');
const publicDir = path.join(here, 'public');
const studioPublic = path.join(projectRoot, 'Studio', 'public');

const staticFiles = {
    '/': [publicDir, 'index.html'],
    '/index.html': [publicDir, 'index.html'],
    '/style.css': [publicDir, 'style.css'],
    '/app.mjs': [publicDir, 'app.mjs'],
    '/ratings.mjs': [publicDir, 'ratings.mjs'],
    '/format.mjs': [publicDir, 'format.mjs'],
    '/studio/model.mjs': [studioPublic, 'model.mjs'],
    '/studio/kit.mjs': [studioPublic, 'kit.mjs'],
    '/studio/curves.mjs': [studioPublic, 'curves.mjs'],
    '/m249.svg': [studioPublic, 'm249.svg'],
    '/awm.svg': [studioPublic, 'awm.svg'],
    '/rifle.svg': [studioPublic, 'rifle.svg'],
    '/heavy.svg': [studioPublic, 'heavy.svg'],
    '/sks.svg': [studioPublic, 'sks.svg'],
    '/sks-advanced.svg': [studioPublic, 'sks-advanced.svg']
};
const contentTypes = {
    '.html': 'text/html',
    '.css': 'text/css',
    '.mjs': 'text/javascript',
    '.svg': 'image/svg+xml'
};

export function stateView(state) {
    const catalog = state.catalog;
    const {aim,yawPattern,...balance} = state.balance.data;
    balance.weapons = balance.weapons.map(({aim,yawPattern,...weapon}) => weapon);
    balance.parts = balance.parts.map(({aimMods,...part}) => part);
    return {
        profile: state.profile,
        catalog: {
            items: catalog.items,
            sizes: catalog.sizes,
            sizesSignature: catalog.sizesSignature
        },
        balance,
        balanceSource: state.balance.source,
        warnings: state.warnings,
        source: state.source,
        recovered: state.recovered,
        limits: {
            pageColumns: PAGE_COLUMNS,
            pageRows: PAGE_ROWS,
            pageCells: PAGE_CELLS,
            planCount: PLAN_COUNT,
            planNameMax: PLAN_NAME_MAX,
            transactionsPerPage: TRANSACTIONS_PER_PAGE,
            maxTransactions: MAX_TRANSACTIONS
        }
    };
}

function fail(code, message, extra = {}) {
    return new GameError(message, code, extra);
}

const operations = {
    '/api/buy': (profile, catalog, body) => game.buy(profile, catalog, body.defId),
    '/api/favorite': (profile, catalog, body) => game.toggleFavorite(profile, catalog, body.defId),
    '/api/move': (profile, catalog, body) => game.moveItem(profile, catalog, body.itemId,
        {page: body.page, x: body.x, y: body.y}),
    '/api/sort': (profile, catalog) => game.sortStorage(profile, catalog),
    '/api/equip': (profile, catalog, body) => game.equipGun(profile, catalog, body.gunId, body.slot),
    '/api/unequip': (profile, catalog, body) => game.unequipGun(profile, catalog, body.slot),
    '/api/sell-gun': (profile, catalog, body) => game.sellGun(profile, catalog, body.gunId,
        {includeGun: body.includeGun !== false, partIds: body.partIds ?? []}),
    '/api/sell-batch': (profile, catalog, body) => game.sellBatch(profile, catalog, body.itemIds,
        body.page ?? null),
    '/api/install': (profile, catalog, body) => game.installPart(profile, catalog, body.gunId, body.defId,
        {partId: body.partId}),
    '/api/buy-install': (profile, catalog, body) => game.buyAndInstall(profile, catalog, body.gunId, body.defId),
    '/api/uninstall': (profile, catalog, body) => game.uninstallPart(profile, catalog, body.gunId, body.slot),
            '/api/plan/save': (profile, catalog, body) => game.savePlan(profile, catalog, body.gunBaseId, body.index, body.parts, body.name),
    '/api/plan/rename': (profile, catalog, body) => game.renamePlan(profile, catalog, body.gunBaseId, body.index, body.name),
    '/api/plan/delete': (profile, catalog, body) => game.deletePlan(profile, catalog, body.gunBaseId, body.index),
    '/api/plan/apply': (profile, catalog, body) => game.applyPlan(profile, catalog, body.gunId, body.index,
        {buyMissing: body.buyMissing !== false})
};

function sendJson(res, status, value) {
    res.writeHead(status, {
        'Content-Type': 'application/json; charset=utf-8',
        'Cache-Control': 'no-store',
        'X-Content-Type-Options': 'nosniff',
        'Content-Security-Policy': "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'"
    });
    res.end(JSON.stringify(value));
}

function sendStatic(res, file) {
    const extension = path.extname(file[1]);
    res.writeHead(200, {
        'Content-Type': (contentTypes[extension] ?? 'application/octet-stream') + '; charset=utf-8',
        'Cache-Control': 'no-store',
        'X-Content-Type-Options': 'nosniff',
        'Content-Security-Policy': "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'"
    });
    res.end(readWorkbenchFile(...file));
}

export function createService(root = projectRoot) {
    return http.createServer(async (req, res) => {
        const host = '127.0.0.1:' + req.socket.localPort;
        try {
            if (req.headers.host !== host) {
                return sendJson(res, 403, {ok: false, error: '请使用本机地址访问玩家工作台'});
            }
            if (req.method === 'GET') {
                if (Object.hasOwn(staticFiles, req.url)) {
                    return sendStatic(res, staticFiles[req.url]);
                }
                if (req.url === '/api/state') {
                    const state = loadState(root);
                    if (state.status !== 'ok') {
                        return sendJson(res, 200, {ok: false, resetRequired: true, error: state.error});
                    }
                    return sendJson(res, 200, {ok: true, state: stateView(state)});
                }
                return sendJson(res, 404, {ok: false, error: '未找到内容'});
            }
            if (req.method !== 'POST' || !Object.hasOwn(operations, req.url)) {
                return sendJson(res, 404, {ok: false, error: '未找到内容'});
            }
            if (req.headers.origin !== 'http://' + host || req.headers['content-type'] !== 'application/json') {
                return sendJson(res, 403, {ok: false, error: '请从玩家工作台发起操作'});
            }
            let length = 0;
            const chunks = [];
            for await (const chunk of req) {
                length += chunk.length;
                if (length > MAX_BODY_BYTES) {
                    return sendJson(res, 413, {ok: false, error: '请求内容过大'});
                }
                chunks.push(chunk);
            }
            let body;
            try {
                body = JSON.parse(Buffer.concat(chunks).toString('utf8') || '{}');
            } catch {
                return sendJson(res, 400, {ok: false, error: '请求格式不正确'});
            }
            if (!body || typeof body !== 'object' || Array.isArray(body)) {
                return sendJson(res, 400, {ok: false, error: '请求格式不正确'});
            }
            const state = loadState(root);
            if (state.status !== 'ok') {
                return sendJson(res, 409, {ok: false, resetRequired: true, error: state.error,
                    code: 'RESET_REQUIRED'});
            }
            let outcome;
            try {
                outcome = operations[req.url](state.profile, state.catalog, body);
            } catch (error) {
                if (error instanceof GameError) {
                    return sendJson(res, 400, {ok: false, error: error.message, code: error.code,
                        ...(error.deficit !== undefined ? {deficit: error.deficit} : {})});
                }
                throw error;
            }
            saveProfile(root, outcome.profile);
            const next = loadState(root);
            if (next.status !== 'ok') {
                throw fail('SAVE_FAILED', '保存后无法重新读取玩家存档');
            }
            return sendJson(res, 200, {ok: true, result: outcome.result, state: stateView(next)});
        } catch (error) {
            if (res.headersSent) {
                return res.end();
            }
            if (error instanceof GameError) {
                return sendJson(res, 500, {ok: false, error: error.message, code: error.code});
            }
            console.error(error);
            return sendJson(res, 500, {ok: false, error: '服务器内部错误：' + (error?.message ?? String(error))});
        }
    });
}

export function service(root = projectRoot) {
    return createService(root);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
    const port = 47842;
    const url = 'http://127.0.0.1:' + port;
    const open = () => {
        if (!process.argv.includes('--no-open')) {
            spawn('rundll32.exe', ['url.dll,FileProtocolHandler', url], {windowsHide: true, stdio: 'ignore'}).unref();
        }
    };
    try {
        const state = loadState(projectRoot);
        if (state.status === 'ok') {
            console.log('玩家工作台初始化完成，装备文件已同步：' + state.paths.equipment);
        } else {
            console.warn('玩家存档需要重置：' + state.error);
        }
    } catch (error) {
        console.error('无法读取调参配置或玩家工作台数据：' + error.message);
        process.exitCode = 1;
    }
    const server = createService(projectRoot);
    server.on('error', async error => {
        if (error.code === 'EADDRINUSE') {
            try {
                const response = await fetch(url + '/api/state');
                const body = await response.json();
                if (body.state || body.resetRequired) {
                    open();
                    return;
                }
            } catch {}
        }
        console.error(error.message);
        process.exitCode = 1;
    });
    server.listen(port, '127.0.0.1', () => {
        console.log('Battle Legends 玩家工作台  ' + url + '   Ctrl+C to stop');
        open();
    });
}
