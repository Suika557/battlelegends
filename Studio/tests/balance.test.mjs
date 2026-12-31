import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {service} from '../server.mjs';
import {resolveAim,damageAt,metrics,resolve,validate,platform,openSlots,switchPart,gameSchema,slots} from '../public/model.mjs';
const base=()=>JSON.parse(fs.readFileSync(new URL('../default.json',import.meta.url)));
test('suppressor uses only the muzzle slot and preserves weapon balance',()=>{
    const d=base();
    for(const gun of d.weapons){
        gun.equipped=[];
        const factory=resolve(validate(d),gun);
        gun.equipped=['muzzle-suppressor'];
        assert.deepEqual(resolve(validate(d),gun),factory);
        gun.equipped.push('muzzle-comp');
        assert.throws(()=>validate(d));
        gun.equipped=[];
    }
});
test('v4 profiles inherit defaults and allow weapon overrides without changing public stats',()=>{
    const d=base(),w=d.weapons[0];
    for(const gun of d.weapons){delete gun.aim;delete gun.yawPattern}
    const legacy=resolve(validate(d),w);
    assert.equal(resolveAim(d,w).extraDelay,10);
    assert.equal(resolveAim(d,w).exhaustedScale,600);
    assert.equal(resolveAim(d,w).breathCamera,50);
    d.aim={extraDelay:30,adsX:.06};
    w.aim={adsX:.09};
    assert.equal(resolveAim(validate(d),w).adsX,.09);
    assert.equal(resolveAim(d,w).extraDelay,30);
    assert.equal(resolveAim(d,d.weapons[1]).adsX,.06);
    assert.deepEqual(legacy,resolve(d,w));
    for(const yawPattern of [[],[1.2],['1'],Array(65).fill(.1)]){
        w.yawPattern=yawPattern;
        assert.throws(()=>validate(d));
    }
    w.yawPattern=[-.6,.3];
    for(const bad of [{innerDeg:12},{windowMs:0},{extraDelay:-1},{adsX:null},{springDamping:0},{unknown:1}]){
        w.aim=bad;
        assert.throws(()=>validate(d));
    }
});
test('aim modifiers stack by installed part and only permitted parts can alter spring settings',()=>{
    const d=base(),w=d.weapons[0];
    const stock=d.parts.find(p=>p.id==='stock-tactical');
    const grip=d.parts.find(p=>p.id==='grip-vertical');
    w.equipped=[stock.id,grip.id];
    stock.aimMods={springY:-10,adsY:-10};
    grip.aimMods={adsY:-15};
    const tuned=resolveAim(validate(d),w);
    assert.equal(tuned.springY,36);
    assert.equal(tuned.adsY,.021);
    assert.equal(resolveAim(d,{...w,equipped:[]}).springY,40);
    assert(!Object.hasOwn(resolve(d,w),'springY'));
    for(const bad of [{springX:2},{springDamping:1},{windowMs:1},{adsX:'3'},{adsX:301}]){
        grip.aimMods=bad;
        assert.throws(()=>validate(d));
    }
});
test('aim schema, UE keys and five factory profiles agree',()=>{
    const d=validate(base());
    const cpp=fs.readFileSync(new URL('../../Source/Arena/DepotAimConfig.cpp',import.meta.url),'utf8');
    const bindings=[...cpp.matchAll(/Rules\.Add\(TEXT\("([a-zA-Z]+)"\)\)\.Member = &FDepotAimTuning::(\w+);/g)];
    assert.deepEqual(bindings.map(m=>m[1]).sort(),Object.keys(gameSchema().aimFields).sort());
    for(const [,key,member] of bindings)assert.equal(member,key[0].toUpperCase()+key.slice(1));
    assert.deepEqual(d.weapons.map(w=>resolveAim(d,w).adsRecover),[130,180,140,140,180]);
    assert.deepEqual(d.weapons.map(w=>+(resolve(d,w).interval+resolveAim(d,w).extraDelay).toFixed(3)),[78.182,130,102.45,110,1410]);
});
test('standard red dot keeps the approved recoil and sway without trial parts',()=>{
    const d=validate(base()),w={...d.weapons.find(g=>g.id==='standard'),equipped:['optic-redDot']};
    const {kick,aimKick,yaw}=resolve(d,w);
    const {breathX,breathY,hipX,hipY,adsX,adsY}=resolveAim(d,w);
    assert.deepEqual([kick,aimKick,yaw],[.9,.56,.12]);
    assert.deepEqual([breathX,breathY,hipX,hipY,adsX,adsY],[.2,.3,.042,.063,.014,.028]);
});
test('standard rifle and shared attachment arithmetic',()=>{
    const d=base(),w=d.weapons[0];
    assert.deepEqual(metrics(resolve(validate(d),w)),{rpm:880,dps:469,shots:4,ttk:205});
    w.equipped=['muzzle-comp','grip-vertical','mag-ext'];
    const v=resolve(validate(d),w);
    assert.equal(v.kick,.657);
    assert.equal(v.aimKick,.42);
    assert.equal(v.mag,39);
    assert.equal(v.reserve,90);
    assert.equal(v.ads,210);
    assert.equal(v.aimSpeed,213.75);
    assert.equal(w.base.mag,30);
});
test('default reserve values and SKS chassis reserve',()=>{
    const d=base();
    assert.equal(d.version,4);
    assert.deepEqual(d.weapons.map(w=>w.base.reserve),[90,30,90,400,25]);
    const sks=d.weapons[1];
    sks.equipped=['body-advanced-sks'];
    assert.equal(resolve(validate(d),sks).reserve,60);
    sks.equipped=[];
    assert.equal(openSlots(sks,d.parts).includes('mag'),false);
    assert.deepEqual(openSlots(d.weapons[0],d.parts).includes('mag'),true);
});
test('invalid values, slots and references cannot be applied',()=>{
    for(const change of [
        d=>d.bot='unknown',d=>d.version=3,d=>d.weapons[0].base.mag=1.5,
        d=>d.weapons[0].base.reserve=-1,d=>d.weapons[0].base.reserve=1.5,
        d=>delete d.weapons[0].base.reserve,d=>d.weapons[1].base.interval=0,
        d=>d.parts[0].mods.kick=Infinity,d=>d.parts[0].mods.bad=10,
        d=>d.parts[0].mods.falloffStart=10,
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
        d=>d.parts[0].mods.kick={},d=>d.version='4',
        d=>d.weapons[0].base.interval='95'
    ]){
        const d=base();change(d);assert.throws(()=>validate(d));
    }
});
test('only the new configuration version is accepted',()=>{
    for(const version of [1,2,3,'3','4',null]){
        const d=base();d.version=version;
        assert.throws(()=>validate(d));
    }
    const old=base();
    old.version=3;
    old.weapons[0].base.falloffStart=15;
    assert.throws(()=>validate(old));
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
    assert.equal(first.data.version,4);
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
test('an old active file is rejected and the draft falls back to the new default',async t=>{
    const dir=fs.mkdtempSync(path.join(os.tmpdir(),'bl-old-active-'));
    const active=base();
    active.version=3;
    const activePath=path.join(dir,'active.json');
    fs.writeFileSync(activePath,JSON.stringify(active,null,2));
    const server=service(dir);
    await new Promise(ok=>server.listen(0,'127.0.0.1',ok));
    t.after(()=>{server.close();fs.unlinkSync(activePath);fs.rmdirSync(dir)});
    const origin='http://127.0.0.1:'+server.address().port;
    const first=await fetch(origin+'/api/data').then(r=>r.json());
    assert.equal(first.data.version,4);
    assert.match(first.warning,/损坏/);
    assert.equal(JSON.parse(fs.readFileSync(activePath,'utf8')).version,3);
});
test('SKS factory preset, family and universal attachments',()=>{
    const d=base(),sks=d.weapons[1],rifle=d.weapons[0];
    assert.equal(sks.id,d.range[1]);
    assert.equal(sks.model,'sks');
    assert.deepEqual(sks.equipped,[]);
    assert.deepEqual(resolve(validate(d),sks),sks.base);
    sks.equipped=['body-advanced-sks','barrel-long-sks','optic-37','grip-vertical','stock-tactical','muzzle-flash'];
    assert.deepEqual(resolve(validate(d),sks),{damage:48,head:96,mag:20,reserve:60,interval:120,reload:2820,ads:352.8,runToFireDelay:198,kick:.88,aimKick:.175,yaw:.04,speed:350,aimSpeed:165.5,aiInterval:600,spread:1.421,falloffFirst:55,falloffSecond:75,retentionNear:100,retentionMid:90,retentionFar:80,hipSpreadBase:3,hipSpreadPerShot:.4,hipSpreadMax:7,hipSpreadRecoveryDelay:200,hipSpreadRecoverySpeed:8});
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
test('damage steps through near, mid and far retention with 0.1 m rounding',()=>{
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
test('new posture configuration is complete, global and range-checked',()=>{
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
test('factory bodies, chassis restrictions and undoable removal',()=>{
    const d=validate(base()),[standard,sks,heavy]=d.weapons;
    assert.deepEqual(d.weapons.map(platform),['standard','sks','heavy','m249','awm']);
    assert.equal(openSlots(standard,d.parts).length,12);
    assert.deepEqual(openSlots(sks,d.parts),['muzzle','optic']);
    assert.throws(()=>switchPart(sks,d.parts,'grip','grip-vertical'),/先进枪身/);
    for(const id of ['grip-vertical','rearGrip-rubber','barrel-long-sks','barrel-stub','stock-tactical']){
        sks.equipped=[id];
        assert.throws(()=>validate(d),/先进枪身/);
    }
    sks.equipped=['muzzle-flash','optic-redDot'];
    sks.equipped=switchPart(sks,d.parts,'body','body-advanced-sks').equipped;
    assert.equal(openSlots(sks,d.parts).length,11);
    sks.equipped.push('barrel-long-sks','grip-vertical','rearGrip-rubber','stock-tactical');
    validate(d);
    const next=switchPart(sks,d.parts,'body','');
    assert.equal(next.removed.length,4);
    assert.deepEqual(next.equipped,['muzzle-flash','optic-redDot']);
    sks.equipped=next.equipped;
    validate(d);
    standard.model='sks';
    assert.throws(()=>validate(d),/枪型/);
});
test('SKS magazine is bound in the new configuration',()=>{
    const d=validate(base()),sks=d.weapons[1];
    sks.equipped=['body-advanced-sks'];
    assert.equal(openSlots(sks,d.parts).includes('mag'),false);
    assert.throws(()=>switchPart(sks,d.parts,'mag','mag-ext'),/弹匣/);
    const withMag=structuredClone(d);
    withMag.weapons[1].equipped=['body-advanced-sks','mag-ext'];
    assert.throws(()=>validate(withMag),/弹匣/);
    const wood=structuredClone(d);
    wood.weapons[1].equipped=['mag-ext'];
    assert.throws(()=>validate(wood),/弹匣/);
    const rifle=base();
    rifle.weapons[0].equipped=['mag-ext'];
    validate(rifle);
});
test('rear grip modifiers still resolve through the shared attachment system',()=>{
    const d=base(),sks=d.weapons[1];
    sks.equipped=['body-advanced-sks','rearGrip-rubber'];
    d.parts.find(p=>p.id==='rearGrip-rubber').mods={kick:-11,ads:4};
    const s=resolve(validate(d),sks);
    assert.ok(s.kick<sks.base.kick);
    assert.equal(s.ads,319.2);
});
test('generated schema matches the new model source',()=>{
    const saved=JSON.parse(fs.readFileSync(new URL('../weapon_schema.generated.json',import.meta.url)));
    assert.deepEqual(saved,gameSchema());
    assert.equal(saved.schemaVersion,3);
    assert.deepEqual(saved.slots,Object.keys(slots));
    assert.equal(Object.keys(saved.fields).length,25);
    assert.equal(saved.legacyFields,undefined);
    assert.equal(saved.fields.falloffStart,undefined);
    assert.equal(saved.fields.reserve.whole,true);
    assert.equal(saved.fields.reserve.min,0);
    assert.equal(saved.fields.reserve.max,1000);
    assert.equal(saved.limits.legacyFalloffStart,undefined);
    assert.equal(saved.fields.damage.whole,true);
    assert.equal(saved.fields.speed.whole,false);
    assert.equal(saved.fields.hipSpreadPerShot.min,0);
    assert.equal(saved.fields.hipSpreadPerShot.max,5);
    assert.equal(saved.limits.maxHealth,1000);
});

test('local weapon artwork is optional on both workbenches', async t => {
    const {createService} = await import('../../PlayerWorkbench/server.mjs');
    const {readWorkbenchFile} = await import('../preview.mjs');
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'bl-previews-'));
    t.after(() => fs.rmdirSync(dir));
    for (const name of ['awm.svg', 'm249.svg']) {
        const schematic = readWorkbenchFile(dir, name);
        assert.match(schematic, /id="rear-sight"/);
        assert.match(schematic, /id="front-sight"/);
        if (name === 'm249.svg') {
            assert.match(schematic, /id="belt"/);
            assert.match(schematic, /<path id="magazine"/);
        }
    }
    for (const server of [service(dir), createService(dir)]) {
        await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
        t.after(() => server.close());
        const origin = 'http://127.0.0.1:' + server.address().port;
        for (const name of ['awm', 'm249']) {
            const response = await fetch(origin + '/' + name + '.svg');
            assert.equal(response.status, 200);
            assert.match(response.headers.get('content-type'), /^image\/svg\+xml/);
            assert.match(await response.text(), new RegExp('<title>' + name.toUpperCase()));
        }
    }
});
