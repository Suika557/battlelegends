export const fields={
    damage:['身体伤害','点',1,500,1],head:['头部伤害','点',1,1000,1],mag:['弹匣容量','发',1,300,1],
    interval:['射击间隔','ms',35,2000,1],reload:['换弹时间','ms',100,10000,10],ads:['开镜时间','ms',50,2000,1],
    kick:['腰射垂直后坐力','°',0,10,.01],aimKick:['开镜垂直后坐力','°',0,10,.01],yaw:['水平后坐力上限','±°',0,5,.01],
    speed:['常规移速','cm/s',100,650,5],aimSpeed:['开镜移速','cm/s',50,500,5],
    aiInterval:['AI 最小射击间隔','ms',50,3000,5],spread:['AI 散布半角','°',0,20,.1],
    falloffStart:['衰减起点','m',0,89.9,.1],falloffEnd:['衰减终点','m',.1,90,.1],retention:['远端伤害保留','%',1,100,1]
};
export const slots={body:'枪身',muzzle:'枪口',barrel:'枪管',grip:'前握把',rearGrip:'后握把',stock:'枪托',mag:'弹匣',optic:'瞄具'};
export const visuals={Advanced:['body','SKS 先进枪身'],Long:['barrel','SKS 长枪管'],Vertical:['grip','垂直握把'],Zoom37:['optic','3–7 倍光学瞄准镜'],Tactical:['stock','战术枪托'],Flash:['muzzle','消焰器']};
export const previews={Brake:['muzzle','制退器'],Short:['barrel','短枪管'],Rubber:['rearGrip','橡胶后握把'],Light:['stock','轻型枪托'],Extended:['mag','扩容弹匣'],Dot:['optic','红点瞄具']};
export const families={rifle:'突击步枪',sks:'精确射手步枪'};
export const family=w=>w.model||'rifle';
export const platform=w=>family(w)==='sks'?'sks':(w.frame??(w.id==='heavy'?'heavy':'standard'));
export const exclusive=p=>p.slot==='body'||p.visual==='Long';
export const fits=(w,p)=>!exclusive(p)||family(w)==='sks';
export const advanced=(w,parts)=>family(w)==='sks'&&parts.some(p=>p.visual==='Advanced'&&w.equipped.includes(p.id));
export function openSlots(w,parts){
    if(family(w)==='sks'&&!advanced(w,parts))return ['muzzle','optic'];
    return Object.keys(slots).filter(k=>k!=='body');
}
export function switchPart(w,parts,slot,id){
    const replacement=id&&find(parts,id);
    if(id&&(!replacement||replacement.slot!==slot||!fits(w,replacement)))throw Error('配件与槽位不匹配');
    if(slot!=='body'&&!openSlots(w,parts).includes(slot))throw Error('请先安装 SKS 先进枪身');
    const keep=w.equipped.filter(k=>find(parts,k).slot!==slot);
    if(id)keep.push(id);
    const allowed=openSlots({...w,equipped:keep},parts);
    const removed=keep.map(k=>find(parts,k)).filter(p=>p.slot!=='body'&&!allowed.includes(p.slot));
    return {equipped:keep.filter(k=>!removed.some(p=>p.id===k)),removed};
}
export const keys=Object.keys(fields);
const integer=['damage','head','mag'];
export const find=(xs,id)=>xs.find(x=>x.id===id);
export function resolve(data,gun){
    const out={};
    for(const k of keys){
        const sum=gun.equipped.reduce((n,id)=>n+(find(data.parts,id)?.mods[k]??0),0);
        const scale=integer.includes(k)?1:1000;
        out[k]=Math.floor(gun.base[k]*(1+sum*.01)*scale+.500000001)/scale;
    }
    return out;
}
export function damageAt(s,meters,head=false){
    meters=Math.floor(meters*10+.500000001)*.1;
    const t=Math.max(0,Math.min(1,(meters-s.falloffStart)/(s.falloffEnd-s.falloffStart)));
    return Math.max(1,Math.floor((head?s.head:s.damage)*(1-t*(1-s.retention*.01))+.500000001));
}
export function metrics(s,health=100,meters=0,head=false){
    const hit=damageAt(s,meters,head),shots=Math.ceil(health/hit);
    return {rpm:Math.round(60000/s.interval),dps:Math.round(1000*hit/s.interval),
        ttk:shots>s.mag?'—':Math.round((shots-1)*s.interval),shots};
}
export function validate(d){
    function require(ok,msg){if(!ok)throw new Error(msg)}
    const obj=x=>x&&typeof x==='object'&&!Array.isArray(x);
    const has=(o,k)=>Object.hasOwn(o,k);
    require(obj(d)&&d.version===1,'请选择版本 1 的配置文件');
    // Only expand old profiles on load. Partially populated or invalid fields must fail.
    if(!has(d,'maxHealth'))d.maxHealth=100;
    require(Number.isInteger(d.maxHealth)&&d.maxHealth>=1&&d.maxHealth<=1000,'生命值上限应为 1 至 1000 的整数');
    function list(xs,max){
        require(Array.isArray(xs)&&xs.length<=max,'列表格式或数量不正确');
        const ids=new Set();
        for(const x of xs){
            require(obj(x)&&typeof x.id==='string'&&/^[a-zA-Z0-9_-]{1,48}$/.test(x.id)&&!ids.has(x.id),'ID 缺失或重复');
            ids.add(x.id);
            require(typeof x.name==='string'&&x.name.trim()&&x.name.length<=24&&!/[\x00-\x1f]/.test(x.name),'名称须为 1 至 24 个可见字符');
        }
    }
    list(d.parts,256); list(d.weapons,128);
    require(d.weapons.length>0,'请保留至少一把武器');
    for(const p of d.parts){
        require(typeof p.slot==='string'&&has(slots,p.slot)&&obj(p.mods),'配件类型或属性无效');
        if(p.visual!==undefined&&p.visual!=='')require(typeof p.visual==='string'&&visuals[p.visual]?.[0]===p.slot,'外观与安装槽位不匹配');
        if(p.preview!==undefined)require(typeof p.preview==='string'&&!p.visual&&previews[p.preview]?.[0]===p.slot,'预览与槽位不匹配');
        require(p.slot!=='body'||p.visual==='Advanced','枪身槽位需使用 SKS 先进枪身');
        for(const [k,n] of Object.entries(p.mods))
            require(has(fields,k)&&Number.isFinite(n)&&n>=-95&&n<=300,p.name+' 的修正须在 -95% 至 +300% 之间');
    }
    const fixed={standard:'rifle',heavy:'rifle',sks:'sks'};
    for(const w of d.weapons){
        require(w.model===undefined||['sks','rifle'].includes(w.model),'未知枪型');
        require(!has(fixed,w.id)||family(w)===fixed[w.id],'内置武器与枪型不一致');
        require(w.frame===undefined||(family(w)==='rifle'&&['standard','heavy'].includes(w.frame)&&(!has(fixed,w.id)||w.frame===w.id)),'枪身与武器不匹配');
        const used=new Set();
        if(obj(w.base)&&!['falloffStart','falloffEnd','retention'].some(k=>has(w.base,k)))
            Object.assign(w.base,{falloffStart:15,falloffEnd:45,retention:100});
        require(obj(w.base)&&Object.keys(w.base).length===keys.length&&Array.isArray(w.equipped),'武器数据不完整');
        const allowed=openSlots(w,d.parts);
        for(const id of w.equipped){
            const p=find(d.parts,id);
            require(p&&!used.has(p.slot),w.name+' 存在无效或重复槽位');
            require(fits(w,p),p.name+' 仅适用于 SKS');
            require(p.slot==='body'||allowed.includes(p.slot),w.name+' 需安装先进枪身后才能使用'+p.name);
            used.add(p.slot);
        }
        for(const [stage,s] of [['基础',w.base],['配装后',resolve(d,w)]]){
            require(s.falloffStart<s.falloffEnd,w.name+' 的'+stage+'衰减终点必须大于起点');
            for(const [k,[label,,lo,hi]] of Object.entries(fields)){
                const v=s[k];
                require(Number.isFinite(v)&&v>=lo&&v<=hi&&(!integer.includes(k)||Number.isInteger(v)),
                  w.name+' 的'+stage+label+'应为 '+lo+' 至 '+hi+(integer.includes(k)?' 的整数':''));
            }
        }
    }
    require(Array.isArray(d.range)&&d.range.length===3&&[...d.range,d.match,d.bot].every(id=>find(d.weapons,id)),'请检查测试场和对局的武器分配');
    return d;
}

// UE v1 accepts a single grip slot. Keep the editable catalog and project final stats only when a rear grip is worn.
export function gameFile(data){
    validate(data);
    const rear=new Set(data.parts.filter(p=>p.slot==='rearGrip').map(p=>p.id));
    if(!rear.size)return data;
    const active=data.weapons.some(w=>w.equipped.some(id=>rear.has(id)));
    const catalog=data.parts.filter(p=>!rear.has(p.id));
    const file={...data,parts:catalog,studioParts:data.parts};
    if(active){
        file.studioWeapons=data.weapons;
        file.parts=catalog.map(p=>({...p,mods:{}}));
        file.weapons=data.weapons.map(w=>({...w,base:resolve(data,w),equipped:w.equipped.filter(id=>!rear.has(id))}));
    }
    return file;
}
export function studioFile(file){
    const {studioParts,studioWeapons,...data}=file;
    if(studioParts)data.parts=studioParts;
    if(studioWeapons)data.weapons=studioWeapons;
    return validate(data);
}
