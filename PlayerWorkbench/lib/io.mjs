import fs from 'node:fs';
import path from 'node:path';
import {randomUUID} from 'node:crypto';

export function readJsonFile(file) {
    return JSON.parse(fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, ''));
}

// Write the whole file to a sibling temporary file, flush it, then replace the
// destination in one rename. A crash can never leave a half-written JSON file.
export function atomicWrite(file, text) {
    fs.mkdirSync(path.dirname(file), {recursive: true});
    const tmp = file + '.' + process.pid + '.' + randomUUID() + '.tmp';
    let fd;
    try {
        fd = fs.openSync(tmp, 'w');
        fs.writeFileSync(fd, text, 'utf8');
        fs.fsyncSync(fd);
        fs.closeSync(fd);
        fd = undefined;
        fs.renameSync(tmp, file);
    } catch (error) {
        if (fd !== undefined) {
            try {
                fs.closeSync(fd);
            } catch {}
        }
        try {
            fs.unlinkSync(tmp);
        } catch {}
        throw error;
    }
}

export function atomicWriteJson(file, value) {
    atomicWrite(file, JSON.stringify(value, null, 2) + '\n');
}
