import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {service} from '../server.mjs';
import {metrics,resolve,validate} from '../public/model.mjs';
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
    assert.deepEqual(resolve(validate(d),sks),{damage:54,head:112,mag:20,interval:200,reload:2350,ads:346.5,kick:.86,aimKick:.48,yaw:.14,speed:360,aimSpeed:190,aiInterval:400,spread:1.421});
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
