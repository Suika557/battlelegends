import fs from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, resolve } from 'node:path';

const here = dirname(fileURLToPath(import.meta.url));
const saved = resolve(here, '../../../Saved');

const copies = [
	['StudioTest.json', 'StudioTest/equipment.json'],
	['Reread.json', 'ConfigTest/equipment-live.json']
];

for(const [source, target] of copies)
{
  const destination = resolve(saved, target);
  fs.mkdirSync(dirname(destination), { recursive: true });
  fs.copyFileSync(resolve(here, source), destination);
  console.log(destination);
}
