// Prepare an isolated fixture, never write to a player's active configuration.
import fs from 'node:fs';
import {resolve,upgrade,validate,legacyKeys,limits} from '../public/model.mjs';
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
w.equipped=['muzzle-comp'];
const active=validate(data);
const dir=new URL('../../Saved/StudioTest/',import.meta.url);
fs.mkdirSync(dir,{recursive:true});
const writeCase=(name,value)=>fs.writeFileSync(new URL(name,dir),JSON.stringify(value,null,2));
writeCase('active.json',active);
const legacyKeySet=new Set(legacyKeys);
const modMap={falloffFirst:'falloffStart',falloffSecond:'falloffEnd'};
function toLegacy(value,version){
    const file=structuredClone(value);
    file.version=version;
    delete file.hipSpreadPosture;
    for(const weapon of file.weapons){
        const base={};
        for(const k of legacyKeys){
            if(k==='falloffStart')base[k]=weapon.id==='standard'?weapon.base.falloffFirst:limits.legacyFalloffStart;
            else if(k==='falloffEnd')base[k]=weapon.id==='standard'?weapon.base.falloffSecond:limits.legacyFalloffEnd;
            else if(k==='retention')base[k]=weapon.id==='standard'?weapon.base.retentionFar:limits.legacyRetention;
            else base[k]=weapon.base[k];
        }
        weapon.base=base;
    }
    for(const part of file.parts){
        const mods={};
        for(const [k,v] of Object.entries(part.mods)){
            if(legacyKeySet.has(k))mods[k]=v;
            else if(Object.hasOwn(modMap,k))mods[modMap[k]]=v;
        }
        part.mods=mods;
    }
    return file;
}
const legacyV2=toLegacy(active,2);
writeCase('legacy-v2.json',legacyV2);
const legacy=toLegacy(active,1);
delete legacy.maxHealth;
for(const {base} of legacy.weapons){
    delete base.falloffStart;delete base.falloffEnd;delete base.retention;
}
writeCase('legacy.json',legacy);
const rear=toLegacy(active,1);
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
upgrade(legacyV2);
upgrade(legacy);
upgrade(rear);
const flat=legacyFlattened(rear);
upgrade(flat);
writeCase('legacy-flat.json',flat);
writeCase('bad-hp.json',{...active,maxHealth:0});
const bad=structuredClone(active);
bad.weapons[0].base.falloffSecond=9;
writeCase('bad-range.json',bad);
const badSksMag=structuredClone(active);
badSksMag.weapons[1].equipped=['body-advanced-sks','mag-ext'];
writeCase('bad-sks-mag.json',badSksMag);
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
