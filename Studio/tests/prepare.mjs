// Prepare an isolated fixture, never write to a player's active configuration.
import fs from 'node:fs';
import {gameFile,resolve} from '../public/model.mjs';
const data=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
// Keep the full attachment fixture independent of the Studio factory preset.
data.weapons[1].equipped=['sks-frame','sks-long','optic37','grip','tactical','flash'];
const w=data.weapons[0];
data.maxHealth=150;
Object.assign(w.base,{falloffStart:8,falloffEnd:30,retention:50});
data.parts.find(p=>p.id==='comp').mods.falloffStart=25;
w.base.damage=45;
w.base.mag=35;
w.equipped=['comp'];
const dir=new URL('../../Saved/StudioTest/',import.meta.url);
fs.mkdirSync(dir,{recursive:true});
const game=gameFile(data);
fs.writeFileSync(new URL('active.json',dir),JSON.stringify(game,null,2));
const writeCase=(name,value)=>fs.writeFileSync(new URL(name,dir),JSON.stringify(value));
const legacy=structuredClone(game);
delete legacy.maxHealth;
delete legacy.parts.find(p=>p.id==='comp').mods.falloffStart;
for(const {base} of legacy.weapons){
    delete base.falloffStart;delete base.falloffEnd;delete base.retention;
}
writeCase('legacy.json',legacy);
writeCase('bad-hp.json',{...game,maxHealth:0});
const bad=structuredClone(game);
bad.weapons[0].base.falloffEnd=9;
writeCase('bad-range.json',bad);
console.log('StudioTest',resolve(data,w));
