// Prepare an isolated fixture, never write to a player's active configuration.
import fs from 'node:fs';
import {resolve,validate} from '../public/model.mjs';
const source=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
const data=structuredClone(source);
// Keep the full attachment fixture independent of the Studio factory preset.
data.weapons[1].equipped=['body-advanced-sks','barrel-long-sks','optic-37','grip-vertical','stock-tactical','muzzle-flash'];
const w=data.weapons[0];
data.maxHealth=150;
Object.assign(w.base,{falloffFirst:8,falloffSecond:30,retentionNear:100,retentionMid:90,retentionFar:50});
data.parts.find(p=>p.id==='muzzle-comp').mods.falloffFirst=25;
w.base.damage=45;
w.base.mag=35;
// Match the independent StudioTest equipment fixture, including the half-thousandth rounding case.
Object.assign(w.base,{kick:.45,aimKick:.28,yaw:.06});
w.equipped=['muzzle-comp'];
const active=validate(data);
const dir=new URL('../../Saved/StudioTest/',import.meta.url);
fs.mkdirSync(dir,{recursive:true});
const writeCase=(name,value)=>fs.writeFileSync(new URL(name,dir),JSON.stringify(value,null,2));
writeCase('active.json',active);
for(const name of ['legacy.json','legacy-v2.json','legacy-rear.json','legacy-flat.json']){
    try{fs.unlinkSync(new URL(name,dir))}catch{}
}
writeCase('bad-hp.json',{...active,maxHealth:0});
const bad=structuredClone(active);
bad.weapons[0].base.falloffSecond=9;
writeCase('bad-range.json',bad);
const badSksMag=structuredClone(active);
badSksMag.weapons[1].equipped=['body-advanced-sks','mag-ext'];
writeCase('bad-sks-mag.json',badSksMag);
const badReserve=structuredClone(active);
delete badReserve.weapons[0].base.reserve;
writeCase('bad-reserve.json',badReserve);
const badOldVersion=structuredClone(active);
badOldVersion.version=3;
writeCase('bad-old-version.json',badOldVersion);
const badModString=structuredClone(active);
badModString.parts.find(p=>p.id==='muzzle-comp').mods.kick='15';
writeCase('bad-mod-string.json',badModString);
const badModBool=structuredClone(active);
badModBool.parts.find(p=>p.id==='muzzle-comp').mods.kick=true;
writeCase('bad-mod-bool.json',badModBool);
const badModNull=structuredClone(active);
badModNull.parts.find(p=>p.id==='muzzle-comp').mods.kick=null;
writeCase('bad-mod-null.json',badModNull);
const badBaseString=structuredClone(active);
badBaseString.weapons[0].base.interval='95';
writeCase('bad-base-string.json',badBaseString);
const badVersionString=structuredClone(active);
badVersionString.version='4';
writeCase('bad-version-string.json',badVersionString);
const configDir=new URL('../../Saved/ConfigTest/',import.meta.url);
fs.mkdirSync(configDir,{recursive:true});
const configDefault=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
const writeConfig=(name,value)=>fs.writeFileSync(new URL(name,configDir),JSON.stringify(value,null,2));
writeConfig('default.json',configDefault);
writeConfig('bad-default.json',{version:3});
writeConfig('bad-active.json',{version:3});
const reload=structuredClone(configDefault);
reload.weapons[0].base.damage=50;
reload.maxHealth=125;
validate(reload);
writeConfig('reload-active.json',reload);
writeConfig('ReloadFailure-copy.json',reload);
console.log('StudioTest',resolve(active,w));
