// Prepare an isolated fixture, never write to a player's active configuration.
import fs from 'node:fs';
import {resolve,upgrade,validate} from '../public/model.mjs';
const data=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
// Keep the full attachment fixture independent of the Studio factory preset.
data.weapons[1].equipped=['body-advanced-sks','barrel-long-sks','optic-37','grip-vertical','stock-tactical','muzzle-flash'];
const w=data.weapons[0];
data.maxHealth=150;
Object.assign(w.base,{falloffStart:8,falloffEnd:30,retention:50});
data.parts.find(p=>p.id==='muzzle-comp').mods.falloffStart=25;
w.base.damage=45;
w.base.mag=35;
w.equipped=['muzzle-comp'];
const active=validate(data);
const dir=new URL('../../Saved/StudioTest/',import.meta.url);
fs.mkdirSync(dir,{recursive:true});
const writeCase=(name,value)=>fs.writeFileSync(new URL(name,dir),JSON.stringify(value,null,2));
writeCase('active.json',active);
const legacy=structuredClone(active);
legacy.version=1;
delete legacy.maxHealth;
for(const {base} of legacy.weapons){
    delete base.falloffStart;delete base.falloffEnd;delete base.retention;
}
writeCase('legacy.json',legacy);
const rear=structuredClone(active);
rear.version=1;
rear.weapons[1].equipped.push('rearGrip-rubber');
rear.parts.find(p=>p.id==='rearGrip-rubber').mods={kick:-11,ads:4};
writeCase('legacy-rear.json',rear);
function legacyFlattened(source){
    const file=structuredClone(source);
    const rearParts=new Set(file.parts.filter(p=>p.slot==='rearGrip').map(p=>p.id));
    const worn=file.weapons.some(weapon=>weapon.equipped.some(id=>rearParts.has(id)));
    file.parts=file.parts.filter(p=>!rearParts.has(p.id));
    file.studioParts=structuredClone(source.parts);
    if(worn){
        file.studioWeapons=structuredClone(source.weapons);
        file.parts=file.parts.map(p=>({...p,mods:{}}));
        file.weapons=source.weapons.map(weapon=>({...structuredClone(weapon),
            base:resolve(source,weapon),equipped:weapon.equipped.filter(id=>!rearParts.has(id))}));
    }
    return file;
}
upgrade(legacy);
upgrade(rear);
writeCase('legacy-flat.json',legacyFlattened(rear));
writeCase('bad-hp.json',{...active,maxHealth:0});
const bad=structuredClone(active);
bad.weapons[0].base.falloffEnd=9;
writeCase('bad-range.json',bad);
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
badVersionString.version='2';
writeCase('bad-version-string.json',badVersionString);
const configDir=new URL('../../Saved/ConfigTest/',import.meta.url);
fs.mkdirSync(configDir,{recursive:true});
const configDefault=JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
const writeConfig=(name,value)=>fs.writeFileSync(new URL(name,configDir),JSON.stringify(value,null,2));
writeConfig('default.json',configDefault);
writeConfig('bad-default.json',{version:2});
writeConfig('bad-active.json',{version:2});
const reload=structuredClone(configDefault);
reload.weapons[0].base.damage=50;
reload.maxHealth=125;
validate(reload);
writeConfig('reload-active.json',reload);
writeConfig('ReloadFailure-copy.json',reload);
console.log('StudioTest',resolve(active,w));
