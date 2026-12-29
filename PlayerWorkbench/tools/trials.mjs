import fs from 'node:fs';
import {defaultCatalog, newProfile} from '../tests/helpers.mjs';
import {buildEquipment} from '../lib/equipment.mjs';
import {buy, equipGun, installPart} from '../lib/domain.mjs';

const catalog = defaultCatalog();
const groups = {
    Rifles: [
        ['standard','optic-37','muzzle-comp','grip-vertical','stock-tactical','mag-ext',
         'patchTop-xtm','patchLeft-kac','patchRight-kac','railLeft-bcm','railRight-railscales'],
        ['heavy','optic-redDot','grip-vertical','muzzle-flash']
    ],
    SKS: [['sks'],['sks','body-advanced-sks','optic-redDot','grip-vertical']],
    Support: [['m249'],['awm']],
    Optics: [['m249','mag-m249','optic-redDot'],['awm','optic-8x']],
    Factory: [['standard'],['heavy']]
};
const folder = new URL('../../Saved/Trials/',import.meta.url);
fs.mkdirSync(folder,{recursive:true});
for(const [name, pair] of Object.entries(groups)){
    let profile = newProfile(catalog);
    for(const [slot,[weapon,...parts]] of pair.entries()){
        const purchase = buy(profile,catalog,'gun:'+weapon);
        const gun = purchase.result.itemId;
        profile = equipGun(purchase.profile,catalog,gun,slot).profile;
        for(const part of parts){
            profile = installPart(profile,catalog,gun,'part:'+part,{buy:true}).profile;
        }
    }
    const kit = buildEquipment(profile,catalog);
    kit.primary.forEach((entry,i)=>{entry.instance = name+'-'+i;});
    fs.writeFileSync(new URL(name+'.json',folder),JSON.stringify(kit,null,2));
}
