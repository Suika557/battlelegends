import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {service} from '../server.mjs';
import {damageAt,metrics,resolve,validate,platform,openSlots,switchPart,upgrade,gameSchema,slots,legacyKeys} from '../public/model.mjs';
const base=()=>JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
const legacyKeySet=new Set(legacyKeys);
const legacyModMap={falloffFirst:'falloffStart',falloffSecond:'falloffEnd'};
function legacyOf(version=2){
    const d=base();
    d.version=version;
    delete d.hipSpreadPosture;
    for(const w of d.weapons){
        const b={};
        for(const k of legacyKeys){
            if(k==='falloffStart')b[k]=15;
            else if(k==='falloffEnd')b[k]=45;
            else if(k==='retention')b[k]=100;
            else b[k]=w.base[k];
        }
        w.base=b;
    }
    for(const p of d.parts){
        const mods={};
        for(const [k,v] of Object.entries(p.mods)){
            if(legacyKeySet.has(k))mods[k]=v;
            else if(Object.hasOwn(legacyModMap,k))mods[legacyModMap[k]]=v;
        }
        p.mods=mods;
    }
    return d;
}
test('standard rifle and shared attachment arithmetic',()=>{
    const d=base(),w=d.weapons[0];
    assert.deepEqual(metrics(resolve(validate(d),w)),{rpm:880,dps:469,shots:4,ttk:205});
    w.equipped=['muzzle-comp','grip-vertical','mag-ext'];
    const v=resolve(validate(d),w);
    assert.equal(v.kick,.329);
    assert.equal(v.aimKick,.21);
    assert.equal(v.mag,39);
    assert.equal(v.ads,210);
    assert.equal(v.aimSpeed,213.75);
    assert.equal(w.base.mag,30);
});
test('invalid values, slots and references cannot be applied',()=>{
    for(const change of [
        d=>d.bot='unknown',d=>d.version=4,d=>d.weapons[0].base.mag=1.5,
        d=>d.weapons[1].base.interval=0,d=>d.parts[0].mods.kick=Infinity,
        d=>d.parts[0].mods.bad=10,d=>d.parts[0].mods.falloffStart=10,
        d=>d.weapons[1].equipped=['muzzle-comp','muzzle-comp'],
        d=>d.weapons[0].equipped=['missing'],d=>d.weapons[1].id='standard',
        d=>d.weapons[1].equipped=['mag-ext'],
        d=>{d.parts[0].mods.ads=-95;d.weapons[0].equipped=['muzzle-comp']}
    ]){
        const d=base();change(d);assert.throws(()=>validate(d));
    }
});
test('numeric strings and non-numeric attachment values are rejected',()=>{
    for(const change of [
        d=>d.parts[0].mods.kick='15',d=>d.parts[0].mods.kick=true,
        d=>d.parts[0].mods.kick=null,d=>d.parts[0].mods.kick=[],
        d=>d.parts[0].mods.kick={},d=>d.version='2',
        d=>d.weapons[0].base.interval='95'
    ]){
        const d=base();change(d);assert.throws(()=>validate(d));
    }
    const legacy=legacyOf(1);
    legacy.parts[0].mods.kick='15';
    assert.throws(()=>upgrade(legacy));
});
test('save, reload, rollback, stale writes and preservation on validation error',async t=>{
    const dir=fs.mkdtempSync(path.join(os.tmpdir(),'bl-studio-'));
    const server=service(dir);
    await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
    t.after(()=>{server.close();for(const file of fs.readdirSync(path.join(dir,'history')))fs.unlinkSync(path.join(dir,'history',file));
        fs.rmdirSync(path.join(dir,'history'));fs.unlinkSync(path.join(dir,'active.json'));fs.rmdirSync(dir)});
    const origin='http://127.0.0.1:'+server.address().port;
    const get=route=>fetch(origin+'/api/'+route).then(r=>r.json());
    const put=(data,revision)=>fetch(origin+'/api/save',{method:'POST',headers:{origin,'Content-Type':'application/json'},body:JSON.stringify({data,revision})});
    const first=await get('data');
    assert.equal(first.data.version,3);
    const saved=await (await put(first.data,first.revision)).json();
    assert.equal((await put(first.data,first.revision)).status,409);
    const invalid=base();invalid.weapons[0].base.damage=0;
    assert.equal((await put(invalid,saved.revision)).status,400);
    assert.deepEqual((await get('data')).data,first.data);
    const updated=base();updated.weapons[0].base.damage=50;
    const next=await (await put(updated,saved.revision)).json();
    assert.equal(next.history.length,1);
    assert.deepEqual(await get('history/'+next.history[0]),first.data);
    assert.deepEqual((await get('data')).data,updated);
});

test('legacy active is upgraded in memory and history is preserved until save',async t=>{
    const dir=fs.mkdtempSync(path.join(os.tmpdir(),'bl-legacy-'));
    const active=legacyOf(1);
    active.weapons[1].equipped=['body-advanced-sks','rearGrip-rubber'];
    active.parts.find(p=>p.id==='rearGrip-rubber').mods={kick:-11,ads:4};
    const activePath=path.join(dir,'active.json');
    fs.writeFileSync(activePath,JSON.stringify(active,null,2));
    const before=fs.readFileSync(activePath);
    const server=service(dir);
    await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
    t.after(()=>{
        server.close();
        for(const file of fs.readdirSync(path.join(dir,'history')))fs.unlinkSync(path.join(dir,'history',file));
        fs.rmdirSync(path.join(dir,'history'));fs.unlinkSync(activePath);fs.rmdirSync(dir);
    });
    const origin='http://127.0.0.1:'+server.address().port;
    const get=route=>fetch(origin+'/api/'+route).then(r=>r.json());
    const put=(data,revision)=>fetch(origin+'/api/save',{method:'POST',headers:{origin,'Content-Type':'application/json'},body:JSON.stringify({data,revision})});
    const first=await get('data');
    assert.equal(first.data.version,2);
    assert.ok(first.data.parts.some(p=>p.slot==='rearGrip'));
    assert.deepEqual(fs.readFileSync(activePath),before);
    const saved=await put(first.data,first.revision);
    const result=await saved.json();
    assert.equal(saved.status,200);
    const written=JSON.parse(fs.readFileSync(activePath,'utf8'));
    assert.equal(written.version,2);
    assert.ok(!Object.hasOwn(written,'studioParts')&&!Object.hasOwn(written,'studioWeapons'));
    const backup=JSON.parse(fs.readFileSync(path.join(dir,'history',result.history[0]),'utf8'));
    assert.equal(backup.version,1);
});

test('SKS factory preset, family and universal attachments',()=>{
    const d=base(),sks=d.weapons[1],rifle=d.weapons[0];
    assert.equal(sks.id,d.range[1]);
    assert.equal(sks.model,'sks');
    assert.deepEqual(sks.equipped,[]);
    assert.deepEqual(resolve(validate(d),sks),sks.base);
    sks.equipped=['body-advanced-sks','barrel-long-sks','optic-37','grip-vertical','stock-tactical','muzzle-flash'];
    assert.deepEqual(resolve(validate(d),sks),{damage:48,head:96,mag:20,interval:120,reload:2820,ads:352.8,runToFireDelay:198,kick:.88,aimKick:.175,yaw:.04,speed:350,aimSpeed:165.5,aiInterval:600,spread:1.421,falloffFirst:55,falloffSecond:75,retentionNear:100,retentionMid:90,retentionFar:80,hipSpreadBase:3,hipSpreadPerShot:.4,hipSpreadMax:7,hipSpreadRecoveryDelay:200,hipSpreadRecoverySpeed:8});
    rifle.equipped=['muzzle-flash','stock-tactical','optic-37','grip-vertical'];
    validate(d);
    for(const id of ['body-advanced-sks','barrel-long-sks']){
        rifle.equipped=[id];
        assert.throws(()=>validate(d),/仅适用于/);
    }
    rifle.equipped=[];
    d.parts.find(p=>p.id==='muzzle-flash').visual='Zoom37';
    assert.throws(()=>validate(d),/槽位/);
});

test('upgrade accepts v1, v2 and v3 without auto-upgrading legacy versions',()=>{
    const v2=legacyOf(2);
    assert.deepEqual(upgrade(v2),v2);
    assert.equal(upgrade(v2).version,2);
    assert.equal(upgrade(legacyOf(1)).version,2);
    const v3=base();
    assert.deepEqual(upgrade(v3),v3);
    assert.equal(upgrade(v3).version,3);
    const mixed=structuredClone(v3);mixed.version=2;
    assert.throws(()=>validate(mixed));
    const cross=structuredClone(v2);cross.version=3;
    assert.throws(()=>validate(cross));
    const v2Posture=legacyOf(2);v2Posture.hipSpreadPosture=structuredClone(v3.hipSpreadPosture);
    assert.throws(()=>validate(v2Posture));
    const v3LegacyMod=base();v3LegacyMod.parts[0].mods.falloffStart=5;
    assert.throws(()=>validate(v3LegacyMod));
    const v2NewMod=legacyOf(2);v2NewMod.parts[0].mods.runToFireDelay=5;
    assert.throws(()=>validate(v2NewMod));
});

test('legacy profiles retain full damage and original HP until edited',()=>{
    const d=legacyOf(1);
    delete d.maxHealth;
    for(const {base:b} of d.weapons){
        delete b.falloffStart;delete b.falloffEnd;delete b.retention;
    }
    assert.equal(d.maxHealth,undefined);
    assert.throws(()=>validate(d));
    const migrated=upgrade(d);
    assert.equal(d.maxHealth,undefined);
    assert.equal(migrated.version,2);
    assert.equal(migrated.maxHealth,100);
    for(const w of migrated.weapons){
        assert.equal(w.base.falloffStart,15);
        assert.equal(w.base.falloffEnd,45);
        assert.equal(w.base.retention,100);
        assert.equal(damageAt(resolve(migrated,w),90),w.base.damage);
    }
});

test('shared distance, attachment and HP rules match StudioTest',()=>{
    const d=base(),w=d.weapons[0];
    d.maxHealth=150;
    Object.assign(w.base,{damage:45,mag:35,falloffFirst:8,falloffSecond:30,retentionNear:100,retentionMid:90,retentionFar:50});
    w.equipped=['muzzle-comp'];
    d.parts[0].mods.falloffFirst=25;
    const s=resolve(validate(d),w);
    assert.equal(s.falloffFirst,10);
    assert.deepEqual([0,10,20,30,90].map(m=>damageAt(s,m)),[45,41,41,23,23]);
    assert.equal(damageAt(s,20,true),54);
    assert.equal(damageAt(s,29.94),41);
    assert.equal(damageAt(s,29.96),23);
    assert.equal(damageAt(s,29.94,true),54);
    assert.equal(damageAt(s,29.96,true),30);
    assert.deepEqual(metrics(s,d.maxHealth,20),{rpm:880,dps:601,ttk:205,shots:4});
    assert.equal(metrics(s,d.maxHealth,20,true).shots,3);
    assert.equal(metrics({...s,mag:3},150,20).ttk,'—');
    assert.equal(damageAt({...s,damage:1,retentionFar:1},90),1);
});
test('v3 damage steps through near, mid and far retention with 0.1 m rounding',()=>{
    const d=base(),w=d.weapons[0];
    Object.assign(w.base,{damage:100,head:200,falloffFirst:10,falloffSecond:20,retentionNear:100,retentionMid:60,retentionFar:30});
    const s=resolve(validate(d),w);
    for(const [meters,hit] of [[0,100],[9.9,100],[10,60],[19.9,60],[20,30],[90,30]])assert.equal(damageAt(s,meters),hit);
    assert.equal(damageAt(s,9.94),100);
    assert.equal(damageAt(s,9.96),60);
    assert.equal(damageAt(s,19.94),60);
    assert.equal(damageAt(s,19.96),30);
    assert.equal(damageAt(s,9.94,true),200);
    assert.equal(damageAt(s,9.96,true),120);
    assert.equal(damageAt(s,19.96,true),60);
});
test('legacy damage keeps the linear falloff formula',()=>{
    const d=legacyOf(2),w=d.weapons[0];
    Object.assign(w.base,{damage:40,falloffStart:10,falloffEnd:30,retention:50});
    const s=resolve(validate(d),w);
    assert.equal(damageAt(s,10),40);
    assert.equal(damageAt(s,20),30);
    assert.equal(damageAt(s,30),20);
    assert.equal(damageAt(s,90),20);
});
test('invalid HP, falloff and hip spread are rejected before and after attachments',()=>{
    for(const hp of [0,-1,1.5,1001,'100',null])assert.throws(()=>validate({...base(),maxHealth:hp}));
    for(const patch of [
        {falloffFirst:45},{falloffFirst:89.9,falloffSecond:45},{falloffSecond:91},
        {falloffFirst:30,falloffSecond:30},{retentionNear:null},{retentionMid:101},{retentionFar:0},
        {hipSpreadBase:6},{hipSpreadMax:1}
    ]){
        const d=base();Object.assign(d.weapons[0].base,patch);assert.throws(()=>validate(d));
    }
    const d=base();d.weapons[0].equipped=['muzzle-comp'];d.parts[0].mods.falloffFirst=200;
    assert.throws(()=>validate(d),/配装后第一衰减/);
    delete d.weapons[0].base.falloffSecond;assert.throws(()=>validate(d));
    const spread=base();spread.weapons[0].base.hipSpreadBase=5;spread.weapons[0].base.hipSpreadMax=5;
    spread.weapons[0].equipped=['muzzle-comp'];spread.parts[0].mods.hipSpreadBase=10;
    assert.throws(()=>validate(spread),/配装后腰射最大散布/);
});

test('v3 posture configuration is complete, global and range-checked',()=>{
    const d=base();
    assert.deepEqual(d.hipSpreadPosture,{standing:100,moving:125,crouchStill:80,crouchMoving:100,slide:150,air:200});
    for(const change of [
        d=>delete d.hipSpreadPosture,d=>{d.hipSpreadPosture.extra=100},
        d=>{delete d.hipSpreadPosture.air},d=>{d.hipSpreadPosture.standing=0},
        d=>{d.hipSpreadPosture.standing=501},d=>{d.hipSpreadPosture.standing=NaN},
        d=>{d.hipSpreadPosture.standing='100'},d=>{d.hipSpreadPosture.standing=null}
    ]){
        const x=base();change(x);assert.throws(()=>validate(x));
    }
    for(const value of [1,500]){
        const x=base();x.hipSpreadPosture.standing=value;validate(x);
    }
});

test('factory bodies, chassis restrictions and undoable removal for v3',()=>{
    const d=validate(base()),[standard,sks,heavy]=d.weapons;
    assert.deepEqual(d.weapons.map(platform),['standard','sks','heavy']);
    assert.equal(openSlots(standard,d.parts,3).length,7);
    assert.deepEqual(openSlots(sks,d.parts,3),['muzzle','optic']);
    assert.throws(()=>switchPart(sks,d.parts,'grip','grip-vertical',3),/先进枪身/);
    for(const id of ['grip-vertical','rearGrip-rubber','barrel-long-sks','barrel-stub','stock-tactical']){
        sks.equipped=[id];
        assert.throws(()=>validate(d),/先进枪身/);
    }
    sks.equipped=['muzzle-flash','optic-redDot'];
    sks.equipped=switchPart(sks,d.parts,'body','body-advanced-sks',3).equipped;
    assert.equal(openSlots(sks,d.parts,3).length,6);
    sks.equipped.push('barrel-long-sks','grip-vertical','rearGrip-rubber','stock-tactical');
    validate(d);
    const next=switchPart(sks,d.parts,'body','',3);
    assert.equal(next.removed.length,4);
    assert.deepEqual(next.equipped,['muzzle-flash','optic-redDot']);
    assert.equal(sks.equipped.length,7);
    sks.equipped=next.equipped;
    validate(d);
    standard.model='sks';
    assert.throws(()=>validate(d),/枪型/);
});

test('v3 SKS magazine is bound; legacy SKS keeps magazine upgrades',()=>{
    const d=validate(base()),sks=d.weapons[1];
    sks.equipped=['body-advanced-sks'];
    assert.equal(openSlots(sks,d.parts,3).includes('mag'),false);
    assert.throws(()=>switchPart(sks,d.parts,'mag','mag-ext',3),/弹匣/);
    const withMag=structuredClone(d);
    withMag.weapons[1].equipped=['body-advanced-sks','mag-ext'];
    assert.throws(()=>validate(withMag),/弹匣/);
    const wood=structuredClone(d);
    wood.weapons[1].equipped=['mag-ext'];
    assert.throws(()=>validate(wood),/弹匣/);
    const rifle=base();
    rifle.weapons[0].equipped=['mag-ext'];
    validate(rifle);
    const legacy=legacyOf(2);
    legacy.weapons[1].equipped=['body-advanced-sks','mag-ext'];
    validate(legacy);
    assert.equal(resolve(legacy,legacy.weapons[1]).mag,23);
    assert.ok(openSlots(legacy.weapons[1],legacy.parts,2).includes('mag'));
    assert.equal(openSlots(legacy.weapons[1],legacy.parts,3).includes('mag'),false);
});

test('rear grip modifiers and all v1 layouts migrate without double counting',()=>{
    const d=legacyOf(2);
    d.parts.find(p=>p.id==='rearGrip-rubber').mods={kick:-11,ads:4};
    const w=d.weapons[1];
    w.equipped=['body-advanced-sks','grip-vertical','rearGrip-rubber','optic-37','mag-ext'];
    d.weapons[0].equipped=['muzzle-comp','grip-vertical'];
    const expected=resolve(validate(d),w);
    const raw={...structuredClone(d),version:1};
    const migrated=upgrade(raw);
    assert.equal(migrated.version,2);
    assert.ok(migrated.parts.some(p=>p.slot==='rearGrip'));
    assert.deepEqual(resolve(migrated,migrated.weapons[1]),expected);
    const flat=legacyFlatten(structuredClone(raw));
    assert.ok(flat.parts.every(p=>p.slot!=='rearGrip'));
    assert.ok(flat.studioParts&&flat.studioWeapons);
    assert.deepEqual(flat.weapons[1].base,expected);
    assert.deepEqual(upgrade(flat),migrated);
    const catalogOnly=legacyOf(2);
    catalogOnly.version=1;
    catalogOnly.studioParts=structuredClone(catalogOnly.parts);
    catalogOnly.parts=catalogOnly.parts.filter(p=>p.slot!=='rearGrip');
    assert.ok(upgrade(catalogOnly).parts.some(p=>p.slot==='rearGrip'));
    const broken=structuredClone(raw);
    broken.studioWeapons=structuredClone(broken.weapons);
    assert.throws(()=>upgrade(broken));
    const mixed=structuredClone(d);
    mixed.studioParts=structuredClone(mixed.parts);
    assert.throws(()=>upgrade(mixed));
});

test('generated schema matches the model source',()=>{
    const saved=JSON.parse(fs.readFileSync(new URL('../weapon_schema.generated.json',import.meta.url)));
    assert.deepEqual(saved,gameSchema());
    assert.equal(saved.schemaVersion,2);
    assert.deepEqual(saved.slots,Object.keys(slots));
    assert.equal(Object.keys(saved.fields).length,24);
    assert.equal(Object.keys(saved.legacyFields).length,16);
    assert.equal(saved.fields.falloffStart,undefined);
    assert.equal(saved.fields.falloffEnd,undefined);
    assert.equal(saved.fields.retention,undefined);
    assert.ok(saved.legacyFields.falloffStart&&saved.legacyFields.falloffEnd&&saved.legacyFields.retention);
    assert.equal(saved.legacyFields.falloffFirst,undefined);
    assert.equal(saved.legacyFields.runToFireDelay,undefined);
    assert.deepEqual(Object.keys(saved.hipSpreadPosture),['standing','moving','crouchStill','crouchMoving','slide','air']);
    for(const rule of Object.values(saved.hipSpreadPosture))assert.deepEqual(rule,{min:1,max:500});
    assert.equal(saved.fields.damage.whole,true);
    assert.equal(saved.fields.speed.whole,false);
    assert.equal(saved.fields.hipSpreadPerShot.min,0);
    assert.equal(saved.fields.hipSpreadPerShot.max,5);
    assert.equal(saved.limits.maxHealth,1000);
    assert.equal(saved.limits.legacyFalloffStart,15);
    assert.equal(saved.limits.legacyFalloffEnd,45);
    assert.equal(saved.limits.legacyRetention,100);
});

function legacyFlatten(source){
    const file=structuredClone(source);
    const rear=new Set(file.parts.filter(p=>p.slot==='rearGrip').map(p=>p.id));
    const worn=file.weapons.some(weapon=>weapon.equipped.some(id=>rear.has(id)));
    file.studioParts=structuredClone(source.parts);
    file.parts=file.parts.filter(p=>!rear.has(p.id));
    if(worn){
        file.studioWeapons=structuredClone(source.weapons);
        file.parts=file.parts.map(p=>({...p,mods:{}}));
        file.weapons=source.weapons.map(weapon=>({...structuredClone(weapon),
            base:resolve(source,weapon),equipped:weapon.equipped.filter(id=>!rear.has(id))}));
    }
    return file;
}
