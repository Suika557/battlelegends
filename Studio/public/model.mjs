export const fields={
    damage:['身体伤害','点',1,500,1],head:['头部伤害','点',1,1000,1],mag:['弹匣容量','发',1,300,1],
    reserve:['备弹上限','发',0,1000,1],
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
export const keys=Object.keys(fields);
export const integer=['damage','head','mag','reserve'];
export const hipSpreadPosture={
    standing:['静止站立',100],moving:['常规移动',125],crouchStill:['蹲伏静止',80],
    crouchMoving:['蹲伏移动',100],slide:['滑铲',150],air:['空中',200]
};
export const postureKeys=Object.keys(hipSpreadPosture);
export const postureLimits={min:1,max:500};
export const limits={
    maxParts:256,maxWeapons:128,minWeapons:1,rangeCount:3,
    maxIdLength:48,maxNameLength:24,minModPercent:-95,maxModPercent:300,
    minHealth:1,maxHealth:1000,maxFileBytes:1048576
};
export const panels={"patchTop": "上贴片", "patchLeft": "左贴片", "patchRight": "右贴片", "railLeft": "左导轨", "railRight": "右导轨"};
export const slots={body:'枪身',muzzle:'枪口',barrel:'枪管',grip:'前握把',rearGrip:'后握把',stock:'枪托',mag:'弹匣',optic:'瞄具',...panels};
export const visuals={Advanced:['body','SKS 先进枪身'],Long:['barrel','SKS 长枪管'],Vertical:['grip','垂直握把'],Zoom37:['optic','3–7 倍光学瞄准镜'],Tactical:['stock','战术枪托'],Flash:['muzzle','消焰器']};
export const previews={BoxMag:['mag','M249 弹匣'],Scope8:['optic','8 倍镜'],Brake:['muzzle','制退器'],Suppressor:['muzzle','消音器'],Short:['barrel','短枪管'],Rubber:['rearGrip','橡胶后握把'],Light:['stock','轻型枪托'],Extended:['mag','扩容弹匣'],Dot:['optic','红点瞄具']};
const fieldRules=defs=>Object.fromEntries(Object.entries(defs).map(([id,[,,min,max]])=>[id,{min,max,whole:integer.includes(id)}]));
// Sway is resolved separately from public stats so it never enters equipment or player ratings.
export const aimFields={
    breathX:['水平呼吸','°',0,3,0.1],
    breathY:['垂直呼吸','°',0,3,0.15],
    hipX:['腰射水平晃动','°',0,3,0.12],
    hipY:['腰射垂直晃动','°',0,3,0.18],
    adsX:['开镜水平晃动','°',0,3,0.04],
    adsY:['开镜垂直晃动','°',0,3,0.08],
    hipRecover:['腰射晃动恢复','ms',1,1500,110],
    adsRecover:['开镜晃动恢复','ms',1,1500,130],
    breathSeconds:['屏息时长','s',0.1,120,20],
    springX:['水平回弹比例','%',0,100,30,'spring'],
    springY:['垂直回弹比例','%',0,100,40,'spring'],
    springRate:['回弹强度','rad/s',5,160,48,'spring'],
    springDamping:['回弹阻尼比','',0.4,2,1,'spring'],
    returnX:['水平回正比例','%',0,100,100],
    returnY:['垂直回正比例','%',0,100,100],
    halfLife:['回正半衰期','ms',1,1000,50],
    extraDelay:['额外回正延迟','ms',0,2000,10],
    yawNoise:['水平轨迹随机量','%',0,100,18],
    breathCmX:['呼吸起点水平','cm',0,8,1],
    breathCmY:['呼吸起点垂直','cm',0,8,1.5],
    hipCmX:['腰射起点水平','cm',0,8,0.8],
    hipCmY:['腰射起点垂直','cm',0,8,1.2],
    adsCmX:['开镜起点水平','cm',0,8,0.5],
    adsCmY:['开镜起点垂直','cm',0,8,1],
    hipLimitX:['腰射水平累积上限','°',0,8,0.3],
    hipLimitY:['腰射垂直累积上限','°',0,8,0.45],
    adsLimitX:['开镜水平累积上限','°',0,8,0.08],
    adsLimitY:['开镜垂直累积上限','°',0,8,0.15],
    peakMs:['晃动达峰','ms',1,150,15,'rule'],
    breathRate:['呼吸频率系数','rad/s',0.1,10,1.4,'rule'],
    heldScale:['屏息晃动','%',0,100,40,'rule'],
    exhaustedScale:['耗尽晃动','%',100,600,600,'rule'],
    breathCamera:['呼吸镜头跟随','%',0,100,50,'rule'],
    windowMs:['转移检测时长','ms',20,500,100,'rule'],
    innerDeg:['完全回正范围','°',0,30,3,'rule'],
    outerDeg:['停止回正阈值','°',1,90,12,'rule'],
    frameScale:['红点镜框跟随','%',0,100,45,'rule']
};
export const springParts=['stock-tactical'];
export const defaultPattern=[.3,.55,.85,.4,-.35,-.7,-.5,.2];
export const aimModAllowed=(part,key)=>Object.hasOwn(aimFields,key)&&aimFields[key][5]!=='rule'&&
    (aimFields[key][5]!=='spring'||springParts.includes(part.id));
export function aimBase(data,gun,key){
    return gun?.aim?.[key]??data.aim?.[key]??aimFields[key][4];
}
export function resolveAim(data,gun){
    const out={};
    for(const [k,[,,lo,hi,,kind]] of Object.entries(aimFields)){
        if(kind==='rule'){out[k]=aimBase(data,gun,k);continue}
        const sum=gun.equipped.reduce((n,id)=>n+(find(data.parts,id)?.aimMods?.[k]??0),0);
        const result=Math.floor(aimBase(data,gun,k)*(1+sum*.01)*1000+.500000001)/1000;
        out[k]=Math.min(hi,Math.max(lo,result));
    }
    return out;
}
export function gameSchema(){
    return {
        schemaVersion:3,
        aimFields:Object.fromEntries(Object.entries(aimFields).map(([k,[,,min,max,value,kind]])=>
            [k,{min,max,value,kind:kind??'normal'}])),
        springParts,defaultPattern,
        fields:fieldRules(fields),
        hipSpreadPosture:Object.fromEntries(postureKeys.map(k=>[k,{min:postureLimits.min,max:postureLimits.max}])),
        slots:Object.keys(slots),
        visuals:Object.fromEntries(Object.entries(visuals).map(([key,[slot]])=>[key,slot])),
        previews:Object.fromEntries(Object.entries(previews).map(([key,[slot]])=>[key,slot])),
        limits
    };
}
export const families={rifle:'突击步枪',sks:'精确射手步枪',lmg:'轻机枪',sniper:'狙击步枪'};
export const family=w=>w.model||'rifle';
export const platform=w=>family(w)==='lmg'?'m249':family(w)==='sniper'?'awm':family(w)==='sks'?'sks':(w.id==='heavy'?'heavy':'standard');
export const exclusive=p=>p.slot==='body'||p.visual==='Long';
const fixedSlots=['muzzle','optic','patchLeft','patchRight','railLeft','railRight'];
export function fits(w,p){
    const type=platform(w);
    if(p.id==='mag-m249')return type==='m249';
    if(p.id==='optic-8x')return type==='awm';
    if(type==='m249'||type==='awm')return fixedSlots.includes(p.slot);
    return !exclusive(p)||family(w)==='sks';
}
export const advanced=(w,parts)=>family(w)==='sks'&&parts.some(p=>p.visual==='Advanced'&&w.equipped.includes(p.id));
export function openSlots(w,parts){
    if(platform(w)==='m249')return [...fixedSlots,'mag'];
    if(platform(w)==='awm')return [...fixedSlots];
    if(family(w)==='sks'&&!advanced(w,parts))return ['muzzle','optic'];
    if(family(w)==='sks')return Object.keys(slots).filter(k=>k!=='body'&&k!=='mag');
    return Object.keys(slots).filter(k=>k!=='body');
}
export function switchPart(w,parts,slot,id){
    const replacement=id&&find(parts,id);
    if(id&&(!replacement||replacement.slot!==slot||!fits(w,replacement)))throw Error('配件与槽位不匹配');
    if(slot!=='body'&&!openSlots(w,parts).includes(slot)){
        if(family(w)==='sks'&&slot==='mag')throw Error('SKS 弹匣已固定，不能更换弹匣配件');
        throw Error('请先安装 SKS 先进枪身');
    }
    const keep=w.equipped.filter(k=>find(parts,k).slot!==slot);
    if(id)keep.push(id);
    const allowed=openSlots({...w,equipped:keep},parts);
    const removed=keep.map(k=>find(parts,k)).filter(p=>p.slot!=='body'&&!allowed.includes(p.slot));
    return {equipped:keep.filter(k=>!removed.some(p=>p.id===k)),removed};
}
export const find=(xs,id)=>xs.find(x=>x.id===id);
export function resolve(data,gun){
    const out={};
    for(const k of keys){
        const sum=gun.equipped.reduce((n,id)=>n+(find(data.parts,id)?.mods[k]??0),0);
        const scale=integer.includes(k)?1:1000;
        out[k]=Math.floor(gun.base[k]*(1+sum*.01)*scale+.500000001)/scale;
    }
    if(platform(gun)==='m249'&&gun.equipped.includes('mag-m249'))out.mag=30;
    return out;
}
export function damageAt(s,meters,head=false){
    meters=Math.floor(meters*10+.500000001)*.1;
    const retention=meters<s.falloffFirst?s.retentionNear:meters<s.falloffSecond?s.retentionMid:s.retentionFar;
    return Math.max(1,Math.floor((head?s.head:s.damage)*(retention*.01)+.500000001));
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
    require(obj(d)&&d.version===4,'仅支持版本 4 的配置文件');
    require(!has(d,'studioParts')&&!has(d,'studioWeapons'),'版本 '+d.version+' 配置不能包含旧版字段');
    require(obj(d.hipSpreadPosture)&&Object.keys(d.hipSpreadPosture).length===postureKeys.length&&postureKeys.every(k=>has(d.hipSpreadPosture,k)),
        '腰射姿态参数不完整');
    for(const k of postureKeys){
        const n=d.hipSpreadPosture[k];
        require(Number.isFinite(n)&&n>=postureLimits.min&&n<=postureLimits.max,
            hipSpreadPosture[k][0]+'应为 '+postureLimits.min+' 至 '+postureLimits.max+' 的百分比');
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
            require(has(fields,k)&&Number.isFinite(n)&&n>=limits.minModPercent&&n<=limits.maxModPercent,
                p.name+' 的修正须在 '+limits.minModPercent+'% 至 +'+limits.maxModPercent+'% 之间');
    }
    function checkAim(owner,label){
        if(has(owner,'aim')){
            require(obj(owner.aim),label+'瞄准设置格式错误');
            for(const [k,v] of Object.entries(owner.aim)){
                require(has(aimFields,k),label+'存在未知瞄准属性');
                const [name,,lo,hi]=aimFields[k];
                require(Number.isFinite(v)&&v>=lo&&v<=hi,label+name+'应为 '+lo+' 至 '+hi);
            }
        }
        require(aimBase(d,owner,'innerDeg')<aimBase(d,owner,'outerDeg'),label+'完全回正范围须小于停止回正阈值');
        if(has(owner,'yawPattern')){
            const path=owner.yawPattern;
            require(Array.isArray(path)&&path.length>0&&path.length<=64&&path.every(v=>Number.isFinite(v)&&Math.abs(v)<=1),
                label+'水平轨迹须包含 1 至 64 个介于 -1 和 1 之间的值');
        }
    }
    checkAim(d,'全局');
    for(const part of d.parts){
        if(!has(part,'aimMods'))continue;
        require(obj(part.aimMods),part.name+' 瞄准修正格式错误');
        for(const [k,n] of Object.entries(part.aimMods)){
            require(aimModAllowed(part,k)&&Number.isFinite(n)&&n>=limits.minModPercent&&n<=limits.maxModPercent,
                part.name+' 无权修改该瞄准属性或修正超出范围');
        }
    }
    const fixed={standard:'rifle',heavy:'rifle',sks:'sks',m249:'lmg',awm:'sniper'};
    for(const w of d.weapons){
        checkAim(w,w.name);
        require(w.model===undefined||has(families,w.model),'未知枪型');
        require(!has(fixed,w.id)||family(w)===fixed[w.id],'内置武器与枪型不一致');
        const used=new Set();
        require(obj(w.base)&&Object.keys(w.base).length===keys.length&&keys.every(k=>has(w.base,k))&&Array.isArray(w.equipped),'武器数据不完整');
        const allowed=openSlots(w,d.parts);
        for(const id of w.equipped){
            const p=find(d.parts,id);
            require(p&&!used.has(p.slot),w.name+' 存在无效或重复槽位');
            require(fits(w,p),p.name+(exclusive(p)?' 仅适用于 SKS':' 与当前枪型不兼容'));
            require(!(family(w)==='sks'&&p.slot==='mag'),w.name+' 的 SKS 弹匣不可更换，不能安装'+p.name);
            require(p.slot==='body'||allowed.includes(p.slot),w.name+' 需安装先进枪身后才能使用'+p.name);
            used.add(p.slot);
        }
        for(const [stage,s] of [['基础',w.base],['配装后',resolve(d,w)]]){
            require(s.falloffFirst<s.falloffSecond,w.name+' 的'+stage+'第一衰减距离必须小于第二衰减距离');
            require(s.hipSpreadBase<=s.hipSpreadMax,w.name+' 的'+stage+'腰射最大散布不能小于基础散布');
            for(const [k,[label,,lo,hi]] of Object.entries(fields)){
                const v=s[k];
                require(Number.isFinite(v)&&v>=lo&&v<=hi&&(!integer.includes(k)||Number.isInteger(v)),
                  w.name+' 的'+stage+label+'应为 '+lo+' 至 '+hi+(integer.includes(k)?' 的整数':''));
            }
        }
    }
    require(Array.isArray(d.range)&&d.range.length===limits.rangeCount&&[...d.range,d.match,d.bot].every(id=>find(d.weapons,id)),'请检查测试场和对局的武器分配');
    return d;
}
