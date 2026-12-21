export const fields={
    damage:['身体伤害','点',1,500,1],head:['头部伤害','点',1,1000,1],mag:['弹匣容量','发',1,300,1],
    interval:['射击间隔','ms',35,2000,1],reload:['换弹时间','ms',100,10000,10],ads:['开镜时间','ms',50,2000,1],
    kick:['腰射垂直后坐力','°',0,10,.01],aimKick:['开镜垂直后坐力','°',0,10,.01],yaw:['水平后坐力上限','±°',0,5,.01],
    speed:['常规移速','cm/s',100,650,5],aimSpeed:['开镜移速','cm/s',50,500,5],
    aiInterval:['AI 最小射击间隔','ms',50,3000,5],spread:['AI 散布半角','°',0,20,.1],
    falloffStart:['衰减起点','m',0,89.9,.1],falloffEnd:['衰减终点','m',.1,90,.1],retention:['远端伤害保留','%',1,100,1]
};
export const slots={body:'枪身',muzzle:'枪口',barrel:'枪管',grip:'握把',stock:'枪托',mag:'弹匣',optic:'瞄具'};
export const visuals={Advanced:['body','SKS 先进枪身'],Long:['barrel','SKS 长枪管'],Vertical:['grip','垂直握把'],Zoom37:['optic','3–7 倍光学瞄准镜'],Tactical:['stock','战术枪托'],Flash:['muzzle','消焰器']};
export const exclusive=p=>p.slot==='body'||p.visual==='Long';
export const fits=(w,p)=>!exclusive(p)||w.model==='sks';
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
        for(const [k,n] of Object.entries(p.mods))
            require(has(fields,k)&&Number.isFinite(n)&&n>=-95&&n<=300,p.name+' 的修正须在 -95% 至 +300% 之间');
    }
    for(const w of d.weapons){
        require(w.model===undefined||['sks','rifle'].includes(w.model),'未知枪型');
        const used=new Set();
        if(obj(w.base)&&!['falloffStart','falloffEnd','retention'].some(k=>has(w.base,k)))
            Object.assign(w.base,{falloffStart:15,falloffEnd:45,retention:100});
        require(obj(w.base)&&Object.keys(w.base).length===keys.length&&Array.isArray(w.equipped),'武器数据不完整');
        for(const id of w.equipped){
            const p=find(d.parts,id);
            require(p&&!used.has(p.slot),w.name+' 存在无效或重复槽位');
            require(fits(w,p),p.name+' 仅适用于 SKS');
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
