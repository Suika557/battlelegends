import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {service} from '../server.mjs';
import {damageAt,metrics,resolve,validate,platform,openSlots,switchPart,gameFile,studioFile} from '../public/model.mjs';
const base=()=>JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));

test('standard rifle and shared attachment arithmetic',()=>{
    const d=base(),w=d.weapons[0];
    assert.deepEqual(metrics(resolve(validate(d),w)),{rpm:632,dps:379,shots:3,ttk:190});
    w.equipped=['comp','grip','ext'];
    const v=resolve(validate(d),w);
    assert.equal(v.kick,.277);
    assert.equal(v.aimKick,.158);
    assert.equal(v.mag,39);
    assert.equal(v.ads,215.25);
    assert.equal(w.base.mag,30);
});
test('invalid values, slots and references cannot be applied',()=>{
    for(const change of [
        d=>d.bot='unknown',d=>d.version=2,d=>d.weapons[0].base.mag=1.5,
        d=>d.weapons[1].base.interval=0,d=>d.parts[0].mods.kick=Infinity,
        d=>d.parts[0].mods.bad=10,d=>d.weapons[1].equipped=['comp','comp'],
        d=>d.weapons[0].equipped=['missing'],d=>d.weapons[1].id='standard',
        d=>{d.parts[0].mods.ads=-95;d.weapons[0].equipped=['comp']}
    ]){
        const d=base();change(d);assert.throws(()=>validate(d));
    }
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

test('SKS factory preset, family and universal attachments',()=>{
    const d=base(),sks=d.weapons[1],rifle=d.weapons[0];
    assert.equal(sks.id,d.range[1]);
    assert.equal(sks.model,'sks');
    assert.deepEqual(sks.equipped,[]);
    assert.deepEqual(resolve(validate(d),sks),sks.base);
    sks.equipped=['sks-frame','sks-long','optic37','grip','tactical','flash'];
    assert.deepEqual(resolve(validate(d),sks),{damage:54,head:112,mag:20,interval:200,reload:2350,ads:346.5,kick:.86,aimKick:.48,yaw:.14,speed:360,aimSpeed:190,aiInterval:400,spread:1.421,falloffStart:15,falloffEnd:45,retention:100});
    rifle.equipped=['flash','tactical','optic37','grip'];
    validate(d);
    for(const id of ['sks-frame','sks-long']){
        rifle.equipped=[id];
        assert.throws(()=>validate(d),/仅适用于/);
    }
    rifle.equipped=[];
    d.parts.find(p=>p.id==='flash').visual='Zoom37';
    assert.throws(()=>validate(d),/槽位/);
});

test('legacy profiles retain full damage and original HP until edited',()=>{
    const d=base();
    delete d.maxHealth;
    for(const {base:b} of d.weapons){
        delete b.falloffStart;delete b.falloffEnd;delete b.retention;
    }
    assert.deepEqual(validate(d),base());
    for(const w of d.weapons)assert.equal(damageAt(resolve(d,w),90),w.base.damage);
});

test('shared distance, attachment and HP rules match StudioTest',()=>{
    const d=base(),w=d.weapons[0];
    d.maxHealth=150;
    Object.assign(w.base,{damage:45,falloffStart:8,falloffEnd:30,retention:50});
    w.equipped=['comp'];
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
    const d=base();d.weapons[0].equipped=['comp'];d.parts[0].mods.falloffStart=200;
    assert.throws(()=>validate(d),/配装后衰减/);
    delete d.weapons[0].base.falloffEnd;assert.throws(()=>validate(d));
});

test('factory frames, chassis restrictions and undoable removal',()=>{
    const d=validate(base()),[standard,sks,heavy]=d.weapons;
    assert.deepEqual(d.weapons.map(platform),['standard','sks','heavy']);
    assert.equal(platform({...heavy,id:'copy',frame:platform(heavy)}),'heavy');
    assert.equal(openSlots(standard,d.parts).length,7);
    assert.deepEqual(openSlots(sks,d.parts),['muzzle','optic']);
    assert.throws(()=>switchPart(sks,d.parts,'grip','grip'),/先进枪身/);
    for(const id of ['grip','ext','rear-rubber','sks-long','stub','tactical']){
        sks.equipped=[id];
        assert.throws(()=>validate(d),/先进枪身/);
    }
    sks.equipped=['flash','red-dot'];
    sks.equipped=switchPart(sks,d.parts,'body','sks-frame').equipped;
    assert.equal(openSlots(sks,d.parts).length,7);
    sks.equipped.push('sks-long','grip','rear-rubber','tactical','ext');
    validate(d);
    const next=switchPart(sks,d.parts,'body','');
    assert.equal(next.removed.length,5);
    assert.deepEqual(next.equipped,['flash','red-dot']);
    assert.equal(sks.equipped.length,8);
    sks.equipped=next.equipped;
    validate(d);
    standard.model='sks';
    assert.throws(()=>validate(d),/枪型/);
});

test('rear grip modifiers survive Studio round trips without a second UE grip or double counting',()=>{
    const d=base(),w=d.weapons[1];
    d.parts.find(p=>p.id==='rear-rubber').mods={kick:-11,ads:4};
    w.equipped=['grip','rear-rubber','optic37','sks-frame','ext'];
    d.weapons[0].equipped=['comp','grip'];
    const saved=JSON.parse(JSON.stringify(gameFile(d)));
    assert.ok(saved.parts.every(p=>p.slot!=='rearGrip'));
    assert.deepEqual(saved.weapons[1].equipped,['grip','optic37','sks-frame','ext']);
    assert.equal(saved.weapons[1].base.kick,.75);
    for(const [i,x] of saved.weapons.entries())assert.deepEqual(resolve(saved,x),resolve(d,d.weapons[i]));
    assert.deepEqual(studioFile(saved),d);
    assert.deepEqual(studioFile(gameFile(base())),base());
});
