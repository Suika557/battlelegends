import fs from 'node:fs';
import path from 'node:path';

// Supply a schematic when the optional local illustration is unavailable.
// Keep the same part IDs and anchor coordinates used by the two workbenches.
function schematic(beltFed) {
    const name = beltFed ? 'M249' : 'AWM';
    const finish = beltFed ? '#515b51' : '#9c9574';
    const rect = (x, y, width, height, fill = 'url(#metal)', id = '') =>
        `<rect ${id ? 'id="' + id + '"' : ''} x="${x}" y="${y}" width="${width}" height="${height}" rx="3" fill="${fill}"/>`;
    const series = (n, x, step, y, w, h) =>
        Array.from({length:n}, (_, i) => rect(x + i * step, y, w, h, '#202833')).join('');
    const stock = beltFed
        ? '<path d="M18 93H153L218 106V142H163L18 177Z"/>'
        : '<path d="M22 92H181L257 123H338V157H260L233 199H194L202 152H159L22 180ZM126 119V140H174L181 119Z" fill-rule="evenodd"/>';
    const cover = beltFed
        ? '<path d="M208 100L249 73H422L468 100Z"/><path d="M479 101L516 58H576V69H521L496 101Z"/>'
        : rect(56, 80, 116, 19, finish) + rect(237, 82, 178, 37);
    const muzzleY = beltFed ? 111 : 108;
    const railY = beltFed ? 65 : 74;
    const magazine = beltFed
        ? '<path id="magazine" d="M348 146h128v88H348Z" fill="' + finish + '"/>' + '<g id="belt">' + series(6, 359, 19, 163, 7, 54) + '</g>'
        : rect(347, 144, 61, 51, '#2d3640', 'magazine');
    return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 900 285" role="img" aria-label="${name} · 原厂机瞄">
<title>${name} · 原厂机瞄</title>
<defs><linearGradient id="metal" x2="0" y2="1"><stop stop-color="#59687a"/><stop offset="1" stop-color="#18212d"/></linearGradient></defs>
<g stroke="#16202a" stroke-linejoin="round" stroke-width="2.5" fill="url(#metal)">
${rect(502, muzzleY - 7, 324, 14)}${rect(773, muzzleY - 11, 51, 22)}
${rect(711, muzzleY - 42, 10, 36, '#283544', 'front-sight')}
<g fill="${finish}">${stock}</g>${rect(12,90,15,90)}
${beltFed ? '<path d="M268 143H315L284 225H243Z"/>' : ''}
${magazine}${rect(208, 98, 271, 55)}${cover}
${rect(244,railY,185,9)}${series(15,247,12,railY,4,5)}
${rect(260,railY - 17,13,17,'#222c37','rear-sight')}
${rect(226,111,144,18,'#1a242e')}${rect(452,99,165,49,finish)}
${series(9,465,16,116,9,8)}
</g></svg>`;
}

export function readWorkbenchFile(directory, name) {
    const filename = path.join(directory, name);
    if ((name === 'm249.svg' || name === 'awm.svg') && !fs.existsSync(filename)) {
        return schematic(name === 'm249.svg');
    }
    return fs.readFileSync(filename, 'utf8');
}
