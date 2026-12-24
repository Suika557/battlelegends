export const fields={
    damage:['身体伤害','点',1,500,1],head:['头部伤害','点',1,1000,1],mag:['弹匣容量','发',1,300,1],
    interval:['射击间隔','ms',35,2000,1],reload:['换弹时间','ms',100,10000,10],ads:['开镜时间','ms',50,2000,1],
    runToFireDelay:['跑射延迟','ms',0,2000,1],
    kick:['腰射垂直后坐力','°',0,10,.01],aimKick:['开镜垂直后坐力','°',0,10,.01],yaw:['水平后坐力上限','±°',0,5,.01],
    speed:['常规移速','cm/s',100,650,5],aimSpeed:['开镜移速','cm/s',50,500,5],
    aiInterval:['AI 最小射击间隔','ms',50,3000,5],spread:['AI 散布半角','°',0,20,.1],
    falloffFirst:['第一衰减距离','m',0,89.9,.1],falloffSecond:['第二衰减距离','m',.1,90,.1],
    retentionNear:['近距离伤害保留','%',1,100,1],retentionMid:['中距离伤害保留','%',1,100,1],retentionFar:['远距离伤害保留','%',1,100,1],
    hipSpreadBase:['腰射基础散布半角','°',0,20,.1],hipSpreadPerShot:['腰射单发增量','°',0,5,.01],
    hipSpreadMax:['腰射最大散布半角','°',0,20,.1],hipSpreadRecoveryDelay:['腰射恢复延迟','ms',0,3000,10],
    hipSpreadRecoverySpeed:['腰射恢复速度','°/s',0,90,.1]
};
export const legacyFields={
    damage:['身体伤害','点',1,500,1],head:['头部伤害','点',1,1000,1],mag:['弹匣容量','发',1,300,1],
    interval:['射击间隔','ms',35,2000,1],reload:['换弹时间','ms',100,10000,10],ads:['开镜时间','ms',50,2000,1],
    kick:['腰射垂直后坐力','°',0,10,.01],aimKick:['开镜垂直后坐力','°',0,10,.01],yaw:['水平后坐力上限','±°',0,5,.01],
    speed:['常规移速','cm/s',100,650,5],aimSpeed:['开镜移速','cm/s',50,500,5],
    aiInterval:['AI 最小射击间隔','ms',50,3000,5],spread:['AI 散布半角','°',0,20,.1],
    falloffStart:['衰减起点','m',0,89.9,.1],falloffEnd:['衰减终点','m',.1,90,.1],retention:['远端伤害保留','%',1,100,1]
};
export const keys=Object.keys(fields);
export const legacyKeys=Object.keys(legacyFields);
export const integer=['damage','head','mag'];
export const fieldSetFor=version=>version===3?fields:legacyFields;
export const fieldKeysFor=version=>version===3?keys:legacyKeys;
export const hipSpreadPosture={
    standing:['静止站立',100],moving:['常规移动',125],crouchStill:['蹲伏静止',80],
    crouchMoving:['蹲伏移动',100],slide:['滑铲',150],air:['空中',200]
};
export const postureKeys=Object.keys(hipSpreadPosture);
export const postureLimits={min:1,max:500};
export const limits={
    maxParts:256,maxWeapons:128,minWeapons:1,rangeCount:3,
    maxIdLength:48,maxNameLength:24,minModPercent:-95,maxModPercent:300,
    minHealth:1,maxHealth:1000,maxFileBytes:1048576,
    legacyHealth:100,legacyFalloffStart:15,legacyFalloffEnd:45,legacyRetention:100
};
export const slots={body:'枪身',muzzle:'枪口',barrel:'枪管',grip:'前握把',rearGrip:'后握把',stock:'枪托',mag:'弹匣',optic:'瞄具'};
export const visuals={Advanced:['body','SKS 先进枪身'],Long:['barrel','SKS 长枪管'],Vertical:['grip','垂直握把'],Zoom37:['optic','3–7 倍光学瞄准镜'],Tactical:['stock','战术枪托'],Flash:['muzzle','消焰器']};
export const previews={Brake:['muzzle','制退器'],Short:['barrel','短枪管'],Rubber:['rearGrip','橡胶后握把'],Light:['stock','轻型枪托'],Extended:['mag','扩容弹匣'],Dot:['optic','红点瞄具']};
const fieldRules=defs=>Object.fromEntries(Object.entries(defs).map(([id,[,,min,max]])=>[id,{min,max,whole:integer.includes(id)}]));
export function gameSchema(){
    return {
        schemaVersion:2,
        fields:fieldRules(fields),
        legacyFields:fieldRules(legacyFields),
        hipSpreadPosture:Object.fromEntries(postureKeys.map(k=>[k,{min:postureLimits.min,max:postureLimits.max}])),
        slots:Object.keys(slots),
        visuals:Object.fromEntries(Object.entries(visuals).map(([key,[slot]])=>[key,slot])),
        previews:Object.fromEntries(Object.entries(previews).map(([key,[slot]])=>[key,slot])),
        limits
    };
}
export const families={rifle:'突击步枪',sks:'精确射手步枪'};
export const family=w=>w.model||'rifle';
export const platform=w=>family(w)==='sks'?'sks':(w.id==='heavy'?'heavy':'standard');
export const exclusive=p=>p.slot==='body'||p.visual==='Long';
export const fits=(w,p)=>!exclusive(p)||family(w)==='sks';
export const advanced=(w,parts)=>family(w)==='sks'&&parts.some(p=>p.visual==='Advanced'&&w.equipped.includes(p.id));
export function openSlots(w,parts,version=2){
    if(family(w)==='sks'&&!advanced(w,parts))return ['muzzle','optic'];
    if(family(w)==='sks'&&version===3)return Object.keys(slots).filter(k=>k!=='body'&&k!=='mag');
    return Object.keys(slots).filter(k=>k!=='body');
}
export function switchPart(w,parts,slot,id,version=2){
    const replacement=id&&find(parts,id);
    if(id&&(!replacement||replacement.slot!==slot||!fits(w,replacement)))throw Error('配件与槽位不匹配');
    if(slot!=='body'&&!openSlots(w,parts,version).includes(slot)){
        if(version===3&&family(w)==='sks'&&slot==='mag')throw Error('SKS 弹匣已固定，不能更换弹匣配件');
        throw Error('请先安装 SKS 先进枪身');
    }
    const keep=w.equipped.filter(k=>find(parts,k).slot!==slot);
    if(id)keep.push(id);
    const allowed=openSlots({...w,equipped:keep},parts,version);
    const removed=keep.map(k=>find(parts,k)).filter(p=>p.slot!=='body'&&!allowed.includes(p.slot));
    return {equipped:keep.filter(k=>!removed.some(p=>p.id===k)),removed};
}
export const find=(xs,id)=>xs.find(x=>x.id===id);
export function resolve(data,gun){
    const activeFields=fieldSetFor(data.version);
    const out={};
    for(const k of Object.keys(activeFields)){
        const sum=gun.equipped.reduce((n,id)=>n+(find(data.parts,id)?.mods[k]??0),0);
        const scale=integer.includes(k)?1:1000;
        out[k]=Math.floor(gun.base[k]*(1+sum*.01)*scale+.500000001)/scale;
    }
    return out;
}
export function damageAt(s,meters,head=false){
    meters=Math.floor(meters*10+.500000001)*.1;
    if(Object.hasOwn(s,'falloffFirst')){
        const retention=meters<s.falloffFirst?s.retentionNear:meters<s.falloffSecond?s.retentionMid:s.retentionFar;
        return Math.max(1,Math.floor((head?s.head:s.damage)*(retention*.01)+.500000001));
    }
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
    require(obj(d)&&(d.version===2||d.version===3),'请选择版本 2 或 3 的配置文件');
    const v3=d.version===3;
    const activeFields=v3?fields:legacyFields;
    const activeKeys=v3?keys:legacyKeys;
    require(!has(d,'studioParts')&&!has(d,'studioWeapons'),'版本 '+d.version+' 配置不能包含旧版字段');
    if(v3){
        require(obj(d.hipSpreadPosture)&&Object.keys(d.hipSpreadPosture).length===postureKeys.length&&postureKeys.every(k=>has(d.hipSpreadPosture,k)),
            '腰射姿态参数不完整');
        for(const k of postureKeys){
            const n=d.hipSpreadPosture[k];
            require(Number.isFinite(n)&&n>=postureLimits.min&&n<=postureLimits.max,
                hipSpreadPosture[k][0]+'应为 '+postureLimits.min+' 至 '+postureLimits.max+' 的百分比');
        }
    }else{
        require(!has(d,'hipSpreadPosture'),'版本 2 配置不能包含腰射姿态参数');
    }
    require(has(d,'maxHealth')&&Number.isInteger(d.maxHealth)&&d.maxHealth>=limits.minHealth&&d.maxHealth<=limits.maxHealth,
        '生命值上限应为 '+limits.minHealth+' 至 '+limits.maxHealth+' 的整数');
    function list(xs,max){
        require(Array.isArray(xs)&&xs.length<=max,'列表格式或数量不正确');
        const ids=new Set();
        for(const x of xs){
            require(obj(x)&&typeof x.id==='string'&&new RegExp('^[a-zA-Z0-9_-]{1,'+limits.maxIdLength+'}$').test(x.id)&&!ids.has(x.id),'ID 缺失或重复');
            ids.add(x.id);
            require(typeof x.name==='string'&&x.name.trim()&&x.name.length<=limits.maxNameLength&&!/[\x00-\x1f]/.test(x.name),
                '名称须为 1 至 '+limits.maxNameLength+' 个可见字符');
        }
    }
    list(d.parts,limits.maxParts); list(d.weapons,limits.maxWeapons);
    require(d.weapons.length>=limits.minWeapons,'请保留至少一把武器');
    for(const p of d.parts){
        require(typeof p.slot==='string'&&has(slots,p.slot)&&obj(p.mods),'配件类型或属性无效');
        if(p.visual!==undefined&&p.visual!=='')require(typeof p.visual==='string'&&visuals[p.visual]?.[0]===p.slot,'外观与安装槽位不匹配');
        if(p.preview!==undefined)require(typeof p.preview==='string'&&!p.visual&&previews[p.preview]?.[0]===p.slot,'预览与槽位不匹配');
        require(p.slot!=='body'||p.visual==='Advanced','枪身槽位需使用 SKS 先进枪身');
        for(const [k,n] of Object.entries(p.mods))
            require(has(activeFields,k)&&Number.isFinite(n)&&n>=limits.minModPercent&&n<=limits.maxModPercent,
                p.name+' 的修正须在 '+limits.minModPercent+'% 至 +'+limits.maxModPercent+'% 之间');
    }
    const fixed={standard:'rifle',heavy:'rifle',sks:'sks'};
    for(const w of d.weapons){
        require(w.model===undefined||['sks','rifle'].includes(w.model),'未知枪型');
        require(!has(fixed,w.id)||family(w)===fixed[w.id],'内置武器与枪型不一致');
        const used=new Set();
        require(obj(w.base)&&Object.keys(w.base).length===activeKeys.length&&activeKeys.every(k=>has(w.base,k))&&Array.isArray(w.equipped),'武器数据不完整');
        const allowed=openSlots(w,d.parts,d.version);
        for(const id of w.equipped){
            const p=find(d.parts,id);
            require(p&&!used.has(p.slot),w.name+' 存在无效或重复槽位');
            require(fits(w,p),p.name+' 仅适用于 SKS');
            if(v3)require(!(family(w)==='sks'&&p.slot==='mag'),w.name+' 的 SKS 弹匣不可更换，不能安装'+p.name);
            require(p.slot==='body'||allowed.includes(p.slot),w.name+' 需安装先进枪身后才能使用'+p.name);
            used.add(p.slot);
        }
        for(const [stage,s] of [['基础',w.base],['配装后',resolve(d,w)]]){
            if(v3){
                require(s.falloffFirst<s.falloffSecond,w.name+' 的'+stage+'第一衰减距离必须小于第二衰减距离');
                require(s.hipSpreadBase<=s.hipSpreadMax,w.name+' 的'+stage+'腰射最大散布不能小于基础散布');
            }else{
                require(s.falloffStart<s.falloffEnd,w.name+' 的'+stage+'衰减终点必须大于起点');
            }
            for(const [k,[label,,lo,hi]] of Object.entries(activeFields)){
                const v=s[k];
                require(Number.isFinite(v)&&v>=lo&&v<=hi&&(!integer.includes(k)||Number.isInteger(v)),
                  w.name+' 的'+stage+label+'应为 '+lo+' 至 '+hi+(integer.includes(k)?' 的整数':''));
            }
        }
    }
    require(Array.isArray(d.range)&&d.range.length===limits.rangeCount&&[...d.range,d.match,d.bot].every(id=>find(d.weapons,id)),'请检查测试场和对局的武器分配');
    return d;
}

export function upgrade(file){
    if(!file||typeof file!=='object'||Array.isArray(file))throw new Error('配置文件格式无效');
    const version=file.version;
    if(version!==1&&version!==2&&version!==3)throw new Error('不支持的配置版本');
    const hasStudioParts=Object.hasOwn(file,'studioParts');
    const hasStudioWeapons=Object.hasOwn(file,'studioWeapons');
    if(version!==1&&(hasStudioParts||hasStudioWeapons))throw new Error('版本 '+version+' 配置不能包含旧版字段');
    if(hasStudioWeapons&&!hasStudioParts)throw new Error('旧版配置缺少配件目录');
    const data=structuredClone(file);
    delete data.studioParts;
    delete data.studioWeapons;
    if(version===1){
        if(hasStudioParts)data.parts=file.studioParts;
        if(hasStudioWeapons)data.weapons=file.studioWeapons;
        data.version=2;
        if(!Object.hasOwn(data,'maxHealth'))data.maxHealth=limits.legacyHealth;
        if(Array.isArray(data.weapons)){
            for(const w of data.weapons){
                if(!w||!w.base||typeof w.base!=='object'||Array.isArray(w.base))continue;
                if(!['falloffStart','falloffEnd','retention'].some(k=>Object.hasOwn(w.base,k))){
                    Object.assign(w.base,{falloffStart:limits.legacyFalloffStart,
                        falloffEnd:limits.legacyFalloffEnd,retention:limits.legacyRetention});
                }
            }
        }
    }
    return validate(data);
}
