// Prepare an isolated fixture, never write to a player's active configuration.
import fs from 'node:fs';
import {validate,resolve} from '../public/model.mjs';
const data=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
const w=data.weapons[0];
w.base.damage=45;
w.base.mag=35;
w.equipped=['comp'];
const dir=new URL('../../Saved/StudioTest/',import.meta.url);
fs.mkdirSync(dir,{recursive:true});
fs.writeFileSync(new URL('active.json',dir),JSON.stringify(validate(data),null,2));
console.log('StudioTest',resolve(data,w));
