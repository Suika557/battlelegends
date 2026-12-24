import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {service} from '../server.mjs';
import {damageAt,metrics,resolve,validate,platform,openSlots,switchPart,upgrade,gameSchema,slots} from '../public/model.mjs';
const base=()=>JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));

test('standard rifle and shared attachment arithmetic',()=>{
    const d=base(),w=d.weapons[0];
    assert.deepEqual(metrics(resolve(validate(d),w)),{rpm:632,dps:379,shots:3,ttk:190});
    w.equipped=['muzzle-comp','grip-vertical','mag-ext'];
    const v=resolve(validate(d),w);
    assert.equal(v.kick,.277);
    assert.equal(v.aimKick,.158);
    assert.equal(v.mag,39);
    assert.equal(v.ads,215.25);
    assert.equal(w.base.mag,30);
});
test('invalid values, slots and references cannot be applied',()=>{
    for(const change of [
        d=>d.bot='unknown',d=>d.version=3,d=>d.weapons[0].base.mag=1.5,
        d=>d.weapons[1].base.interval=0,d=>d.parts[0].mods.kick=Infinity,
        d=>d.parts[0].mods.bad=10,d=>d.weapons[1].equipped=['muzzle-comp','muzzle-comp'],
        d=>d.weapons[0].equipped=['missing'],d=>d.weapons[1].id='standard',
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
    const legacy=base();
    legacy.version=1;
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
    const active=base();
    active.version=1;
    active.weapons[1].equipped.push('rearGrip-rubber');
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
    assert.deepEqual(resolve(validate(d),sks),{damage:54,head:112,mag:20,interval:200,reload:2350,ads:346.5,kick:.86,aimKick:.48,yaw:.14,speed:360,aimSpeed:190,aiInterval:400,spread:1.421,falloffStart:15,falloffEnd:45,retention:100});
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

test('legacy profiles retain full damage and original HP until edited',()=>{
    const d=base();
    d.version=1;
    delete d.maxHealth;
    for(const {base:b} of d.weapons){
        delete b.falloffStart;delete b.falloffEnd;delete b.retention;
    }
    assert.equal(d.maxHealth,undefined);
    assert.throws(()=>validate(d));
    const migrated=upgrade(d);
    assert.equal(d.maxHealth,undefined);
    assert.deepEqual(migrated,base());
    for(const w of migrated.weapons)assert.equal(damageAt(resolve(migrated,w),90),w.base.damage);
});

test('shared distance, attachment and HP rules match StudioTest',()=>{
    const d=base(),w=d.weapons[0];
    d.maxHealth=150;
    Object.assign(w.base,{damage:45,falloffStart:8,falloffEnd:30,retention:50});
    w.equipped=['muzzle-comp'];
    d.parts[0].mods.falloffStart=25;
    const s=resolve(validate(d),w);
    assert.equal(s.falloffStart,10);
    assert.deepEqual([0,10,20,30,90].map(m=>damageAt(s,m)),[45,45,34,23,23]);
    assert.equal(damageAt(s,20,true),83);
    assert.equal(damageAt(s,20.01,true),83);
    assert.equal(damageAt(s,20.06,true),82);
    assert.deepEqual(metrics(s,d.maxHealth,20),{rpm:632,dps:358,ttk:380,shots:5});
    assert.equal(metrics(s,d.maxHealth,20,true).shots,2);
    assert.equal(metrics({...s,mag:4},150,20).ttk,'—');
    assert.equal(damageAt({...s,damage:1,retention:1},90),1);
});
test('invalid HP and inconsistent falloff are rejected before and after attachments',()=>{
    for(const hp of [0,-1,1.5,1001,'100',null])assert.throws(()=>validate({...base(),maxHealth:hp}));
    for(const patch of [{falloffStart:45},{falloffEnd:91},{retention:null},{retention:101},{retention:0}]){
        const d=base();Object.assign(d.weapons[0].base,patch);assert.throws(()=>validate(d));
    }
    const d=base();d.weapons[0].equipped=['muzzle-comp'];d.parts[0].mods.falloffStart=200;
    assert.throws(()=>validate(d),/配装后衰减/);
    delete d.weapons[0].base.falloffEnd;assert.throws(()=>validate(d));
});

test('factory bodies, chassis restrictions and undoable removal',()=>{
    const d=validate(base()),[standard,sks,heavy]=d.weapons;
    assert.deepEqual(d.weapons.map(platform),['standard','sks','heavy']);
    assert.equal(openSlots(standard,d.parts).length,7);
    assert.deepEqual(openSlots(sks,d.parts),['muzzle','optic']);
    assert.throws(()=>switchPart(sks,d.parts,'grip','grip-vertical'),/先进枪身/);
    for(const id of ['grip-vertical','mag-ext','rearGrip-rubber','barrel-long-sks','barrel-stub','stock-tactical']){
        sks.equipped=[id];
        assert.throws(()=>validate(d),/先进枪身/);
    }
    sks.equipped=['muzzle-flash','optic-redDot'];
    sks.equipped=switchPart(sks,d.parts,'body','body-advanced-sks').equipped;
    assert.equal(openSlots(sks,d.parts).length,7);
    sks.equipped.push('barrel-long-sks','grip-vertical','rearGrip-rubber','stock-tactical','mag-ext');
    validate(d);
    const next=switchPart(sks,d.parts,'body','');
    assert.equal(next.removed.length,5);
    assert.deepEqual(next.equipped,['muzzle-flash','optic-redDot']);
    assert.equal(sks.equipped.length,8);
    sks.equipped=next.equipped;
    validate(d);
    standard.model='sks';
    assert.throws(()=>validate(d),/枪型/);
});

test('rear grip modifiers and all v1 layouts migrate without double counting',()=>{
    const d=base(),w=d.weapons[1];
    d.parts.find(p=>p.id==='rearGrip-rubber').mods={kick:-11,ads:4};
    w.equipped=['grip-vertical','rearGrip-rubber','optic-37','body-advanced-sks','mag-ext'];
    d.weapons[0].equipped=['muzzle-comp','grip-vertical'];
    const raw={...structuredClone(d),version:1};
    const migrated=upgrade(raw);
    assert.equal(migrated.version,2);
    assert.ok(migrated.parts.some(p=>p.slot==='rearGrip'));
    assert.deepEqual(resolve(migrated,migrated.weapons[1]),resolve(d,w));
    const flat=legacyFlatten(structuredClone(raw));
    assert.ok(flat.parts.every(p=>p.slot!=='rearGrip'));
    assert.ok(flat.studioParts&&flat.studioWeapons);
    assert.equal(flat.weapons[1].base.kick,.75);
    assert.deepEqual(upgrade(flat),migrated);
    const catalogOnly=base();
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
    assert.deepEqual(saved.slots,Object.keys(slots));
    assert.equal(saved.fields.damage.whole,true);
    assert.equal(saved.fields.speed.whole,false);
    assert.equal(saved.limits.maxHealth,1000);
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
