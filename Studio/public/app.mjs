import {chart,sightLine} from './curves.mjs';
import {loadProfiles,profile} from './kit.mjs';
import {slots,find,resolve,damageAt,metrics,validate,visuals,exclusive,fits,previews,family,families,platform,advanced,openSlots,switchPart,limits,integer,hipSpreadPosture,fields,keys,aimFields,aimBase,resolveAim,aimModAllowed,defaultPattern} from './model.mjs';
const $=id=>document.getElementById(id);
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const icons={
 gun:'M3 9h18v4h-9l-2 5H7l1-5H3z M5 9V7h6v2 M21 11h2 M15 13l2 4',
 parts:'M12 3 2 8l10 5 10-5z M2 12l10 5 10-5 M2 16l10 5 10-5',
 settings:'M3 6h6m4 0h8M3 12h12m4 0h2M3 18h3m4 0h11M9 4v4h4V4zM15 10v4h4v-4zM6 16v4h4v-4z',
 history:'M3 5v5h5M3.5 9a9 9 0 1 1 .7 7 M12 7v5l3 2',
 download:'M12 3v12m-5-5 5 5 5-5M4 15v5h16v-5',upload:'M12 15V3m-5 5 5-5 5 5M4 15v5h16v-5',
 save:'M4 3h13l4 4v14H3V3z M7 3v6h9V3 M7 21v-8h10v8',
 undo:'M9 5 3 11l6 6M3 11h11q6 0 6 7',redo:'M15 5l6 6-6 6m6-6H10q-6 0-6 7',
 copy:'M9 9h12v12H9zM5 15H3V3h12v2',plus:'M4 12h16M12 4v16',
 edit:'M4 16 17 3l4 4L8 20l-5 1zM14 6l4 4',trash:'M3 6h18M9 6V3h6v3M5 6l1 15h12l1-15M10 10v7M14 10v7',
 target:'M12 2v5m0 10v5M2 12h5m10 0h5M20 12a8 8 0 1 1-16 0 8 8 0 1 1 16 0M12 12h.1',
 move:'M3 12h18m-4-4 4 4-4 4M7 8l-4 4 4 4M12 3v18M8 7l4-4 4 4M8 17l4 4 4-4',
 sizes:'M3 6h18M3 12h18M3 18h18M8 3v6m8 6v6M8 17v4',
 bot:'M4 7h16v12H4zM12 3v4M8 11v3m8-3v3M1 11v4m22-4v4',
 chart:'M3 3v18h18M8 16v-5m5 5V6m5 10V9'
};
const icon=k=>k?`<svg class="icon" viewBox="0 0 24 24" aria-hidden="true"><path d="${icons[k]}"/></svg>`:'';
const btn=(action,title,i='',cls='',id='')=>`<button type="button" class="${cls}" data-action="${action}" data-id="${esc(id)}" title="${esc(title)}">${icon(i)}${title}</button>`;
const options=(obj,current)=>Object.entries(obj).map(([k,v])=>`<option value="${esc(k)}" ${current===k?'selected':''}>${esc(v)}</option>`).join('');
const pages={gun:'武器配置',parts:'配件库',settings:'游戏分配',sizes:'物品尺寸',history:'版本记录'};
const tabs={base:'基础属性',aim:'瞄准与回弹',kit:'配件装配',compare:'数值对比'};
const groupsV3=[
    ['target','火力参数',['damage','head','interval','mag','reserve']],
    ['chart','射程与伤害衰减（三段阶梯）',['falloffFirst','falloffSecond','retentionNear','retentionMid','retentionFar']],
    ['settings','操控与后坐力',['ads','reload','runToFireDelay','kick','aimKick','yaw']],
    ['move','移动速度',['speed','aimSpeed']],
    ['target','腰射散布',['hipSpreadBase','hipSpreadPerShot','hipSpreadMax','hipSpreadRecoveryDelay','hipSpreadRecoverySpeed']],
    ['bot','AI 开火',['aiInterval','spread']]
];
let data,revision,historyList,saved,selected,page='gun',tab='base',past=[],future=[],timer,callback,working=false,defaultData,sizesEditor=null,sizesError='';
const activeFields=()=>fields;
const activeKeys=()=>keys;
const groups=()=>groupsV3;
const falloffHint=()=>'距离按 0.1 米取整。第一衰减距离前使用近距离保留，第一与第二衰减距离之间使用中距离保留，之后使用远距离保留；三段为阶梯跳变。';
const supportTag=p=>{
    if(['barrel','rearGrip','stock'].includes(p.slot)||p.id==='mag-ext')return '部分枪型仅数值';
    if(p.visual||p.preview||/^(rail|patch)/.test(p.slot))return '第一人称模型';
    return '仅数值';
};
const artLabel=p=>(visuals[p.visual]?.[1]??previews[p.preview]?.[1]??slots[p.slot])+' · '+supportTag(p);
const range={meters:20,head:false};
let compareId='';
const gun=()=>find(data.weapons,selected)??data.weapons[0];
const clone=structuredClone;
const digits=v=>+(v.toFixed(3));
const json=JSON.stringify;
const uid=prefix=>prefix+'_'+crypto.randomUUID().slice(0,12);
function toast(msg){$('toast').textContent=msg;$('toast').hidden=false;clearTimeout(timer);timer=setTimeout(()=>$('toast').hidden=true,3500)}
function notice(msg=''){$('notice').textContent=msg;$('notice').hidden=!msg}
async function api(path,opt){
    const r=await fetch('/api/'+path,opt);
    const body=await r.json();
    if(!r.ok)throw new Error(body.error||'读取失败');
    return body;
}
function checkpoint(){
    past.push(clone(data));if(past.length>60)past.shift();future=[];
}
function change(fn){checkpoint();fn();render()}
function travel(from,to){
    if(!from.length)return;
    to.push(clone(data));data=from.pop();render();
}
function status(){
    let issue='';
    try{validate(data)}catch(e){issue=e.message}
    notice(issue);
    const dirty=json(data)!==saved;
    $('save').disabled=working||!!issue;
    $('dirty').classList.toggle('modified',dirty);
    $('dirty').textContent=working?'保存中…':dirty?'有未保存的更改':revision==='0'?'初始配置':'已保存到本机';
    $('undo').disabled=!past.length;$('redo').disabled=!future.length;
}
function based(g){
    const a=data.range.flatMap((v,i)=>v===g.id?[String(i+1)]:[]);
    return [a.length?'旧测试夹具 '+a.join(' / '):'',g.id===data.match?'旧测试夹具（正式对局）':'',g.id===data.bot?'AI 工厂武器':''].filter(Boolean).join(' · ')||'未分配';
}
function head(title,desc,buttons=''){
    return `<div class="head"><div><h1>${title}</h1><p>${desc}</p></div><div class="toolbar">${buttons}</div></div>`;
}
function render(){
    const g=gun(); selected=g.id;
    $('nav').innerHTML=Object.entries(pages).map(([k,title])=>btn('page',title,k,k===page?'active':'',k)).join('');
    $('crumb').innerHTML='数值工作台 <span> / </span><b>'+pages[page]+'</b>';
    $('guns').innerHTML=Object.entries(families).map(([key,name])=>{
        const members=data.weapons.filter(w=>family(w)===key);
        const active=family(g)===key&&page==='gun';
        return `<button data-action="category" data-id="${key}" class="${active?'active':''}">
            <b>${({sks:'DMR',rifle:'AR',lmg:'LMG',sniper:'SR'})[key]}</b><span>${name}</span><small>${members.length}</small></button>`;
    }).join('');
    $('view').innerHTML=({gun:weaponPage,parts:partsPage,settings:settingsPage,sizes:sizesPage,history:versions})[page]();
    status();
    if($('plot')||$('preview'))redraw();
}
function weaponPage(){
    const w=gun();
    const siblings=data.weapons.filter(x=>family(x)===family(w));
    const picker=siblings.length===1?'':`<div class="weapon-picker" role="group" aria-label="选择武器">
       ${siblings.map(x=>`<button data-action="select" data-id="${x.id}" aria-pressed="${x===w}">${esc(x.name)}</button>`).join('')}
    </div>`;
    const actions=btn('rename','重命名','edit')+btn('remove','删除','trash','danger');
    const title=`<span class="row">${esc(w.name)}<span class="pill">${based(w)}</span></span>`;
    const nav=`<div class="tabs">${Object.entries(tabs).map(([k,t])=>btn('tab',t,k==='base'?'settings':k==='aim'?'target':k==='compare'?'chart':'parts',k===tab?'active':'',k)).join('')}</div>`;
    const content=tab==='aim'?aimEditor(w):tab==='compare'?compare():tab==='kit'?kit(w):params(w);
    const editor=`<div class="panel">${nav}${content}</div>`;
    return head(title,'武器 ID　'+esc(w.id),actions)+picker+(tab==='compare'?editor:`<div class="layout">${editor}<div id="preview" class="panel preview"></div></div>`);
}
function aimEditor(w){
    const owner=w??data,values=w?resolveAim(data,w):null;
    const groups=[
        ['据枪稳定性','breathX breathY breathSeconds hipX hipY hipRecover adsX adsY adsRecover'],
        ['回正与水平轨迹','extraDelay halfLife returnX returnY yawNoise'],
        ['单发回弹 · 玩家隐藏','springX springY springRate springDamping'],
        ['高级 · 累积与起点','hipLimitX hipLimitY adsLimitX adsLimitY breathCmX breathCmY hipCmX hipCmY adsCmX adsCmY'],
        ['高级 · 转移与晃动规则','windowMs innerDeg outerDeg peakMs breathRate heldScale exhaustedScale breathCamera frameScale']
    ];
    const pattern=owner.yawPattern?.join(', ')??'';
    const inherited=(w?data.yawPattern:null)??defaultPattern;
    const note=w?'灰色数字为全局值。清空输入即可恢复继承。配装值已计入配件修正。':'留空恢复内置值。武器单独设置的属性优先。';
    return `<div class="help">${note}</div>`+groups.map(([title,list],i)=>{
        const rows=list.split(' ').map(k=>{
            const [name,unit,lo,hi,initial]=aimFields[k];
            const inherited=w?aimBase(data,null,k):initial;
            return `<div class="aim-row"><label for="aim-${k}">${name}</label>
              <input type="number" id="aim-${k}" data-aim="${k}" min="${lo}" max="${hi}" step="any"
                title="${lo} – ${hi}" placeholder="${inherited}" value="${owner.aim?.[k]??''}">
              <span class="unit">${unit}</span>${w?`<output id="final-${k}" for="aim-${k}">${values[k]}</output>`:''}</div>`;
        }).join('');
        const path=i===1?`<label class="aim-path">水平轨迹 · 每发依次取值，循环使用，范围 -1 至 1
          <input type="text" data-aim="yawPattern" placeholder="${inherited.join(', ')}" value="${esc(pattern)}"></label>
          ${w?`<p id="return-delay">停火回正等待 ${+(resolve(data,w).interval+values.extraDelay).toFixed(3)} ms</p>`:''}`:'';
        const head=`<div class="aim-row aim-head"><span>属性</span><span>${w?"武器设置":"全局设置"}</span><span>单位</span><span>${w?"配装值":""}</span></div>`;
        return `<details class="group aim-group" ${w&&i===0?'open':''}><summary>${title}</summary>${head}${rows}${path}</details>`;
    }).join('');
}
function updateAim(el){
    const w=page==='gun'?gun():null,owner=w??data,k=el.dataset.aim;
    if(!el.dataset.changed){checkpoint();el.dataset.changed='1'}
    if(k==='yawPattern'){
        if(!el.value.trim())delete owner.yawPattern;
        else owner.yawPattern=el.value.trim().split(/[,，]/).map(x=>x.trim()&&Number.isFinite(Number(x))?Number(x):null);
    }else if(el.value===''&&!el.validity.badInput){
        if(owner.aim)delete owner.aim[k];
    }else{
        owner.aim??={};
        owner.aim[k]=Number.isFinite(el.valueAsNumber)?el.valueAsNumber:null;
    }
    if(w&&k!=='yawPattern'){
        const final=resolveAim(data,w);
        $('final-'+k).textContent=final[k];
        $('return-delay').textContent='停火回正等待 '+(+(resolve(data,w).interval+final.extraDelay).toFixed(3))+' ms';
    }
    status();
}
function params(w){
    const defs=activeFields();
    return groups().map(([i,title,items])=>`<section class="group"><h3>${icon(i)}${title}</h3>${items.map(k=>{
        const [label,unit,lo,hi,step]=defs[k],val=w.base[k];
        return `<div class="param"><label for="num-${k}">${label}</label><input type="range" aria-label="${label}滑块" id="bar-${k}" data-key="${k}" min="${lo}" max="${hi}" step="${step}" value="${val}" style="--pct:${100*(val-lo)/(hi-lo)}%"><input type="number" id="num-${k}" data-key="${k}" min="${lo}" max="${hi}" step="${integer.includes(k)?1:'any'}" value="${val}"><span class="unit">${unit}</span></div>`;
    }).join('')}${i==='chart'?'<small>'+falloffHint()+'</small>':''}</section>`).join('')+`<div class="help">射击间隔越短，射速越快。AI 使用武器间隔与 AI 最小间隔中的较大值。水平后坐力只转动镜头；每发按实际散布射线判定命中，中心准星只负责低位收枪。</div>`;
}
function delta(k,diff){
    if(!diff)return '';
const good=[...integer,'speed','aimSpeed','reserve','falloffFirst','falloffSecond','retentionNear','retentionMid','retentionFar','hipSpreadRecoverySpeed'].includes(k)?diff>0:diff<0;
    return `<span class="${good?'pos':'neg'}">${diff>0?'+':''}${digits(diff)}</span>`;
}
function preview(){
    const w=gun(),s=resolve(data,w),m=metrics(s,data.maxHealth,range.meters,range.head);
    const defs=activeFields();
    const equipment=data.parts.filter(p=>w.equipped.includes(p.id));
    const sks=family(w)==='sks',frame=advanced(w,data.parts);
    const fitted=equipment.filter(p=>p.slot!=='body');
    const count=frame?'先进枪身 · ':'';
    const optic=equipment.find(p=>p.slot==='optic'&&(p.visual||p.preview));
    const label=['m249','awm'].includes(platform(w))?esc(w.name):sks?(frame?'SKS 精确射手步枪':'SKS 射手步枪'):platform(w)==='heavy'?'重型步枪':'标准步枪';
    const finish=platform(w)==='awm'?'栓动':sks?(frame?'先进枪身':'原厂木托'):'全自动';
    const sight=optic?esc(optic.name)+' · '+supportTag(optic):'机械瞄具';
    const total=openSlots(w,data.parts).length;
    const numbers=[['理论射速',m.rpm,'RPM'],['理论秒伤',m.dps,'DPS'],['理论击杀时间',m.ttk,'ms'],['击杀所需',m.shots,'发']];
    const shown=[...new Set([...activeKeys().filter(k=>w.base[k]!==s[k]),'damage','ads','kick','aimKick','mag'])];
    return `<div class="panelTop"><h2>配装预览</h2><span class="pill">${count}${fitted.length} / ${total} 个配件</span></div>
    <div class="figure"><span>${label}　/　${finish}</span>${profile(w,equipment)}</div>
    <div class="loadout-summary"><b>${sight}</b>${equipment.length?equipment.filter(p=>p!==optic).map(p=>`<span>${esc(p.name)} · ${supportTag(p)}</span>`).join(''):'<span>原厂配置</span>'}</div>
    ${sightLine(range)}
    <div class="line damageNow"><span>单发伤害 <b>${damageAt(s,range.meters,range.head)}</b></span><span>目标生命 ${data.maxHealth}</span></div>
    <div class="metrics">${numbers.map(([label,val,u])=>`<div><small>${label}</small><b>${val}</b><span class="unit">${u}</span></div>`).join('')}</div>
    <div class="detail"><h3>最终属性</h3>${shown.map(k=>{
        const [label,unit,,hi]=defs[k];
        const max=({damage:100,ads:500,kick:1,aimKick:1,mag:60})[k]||hi;
        return `<div class="line"><span>${label}</span><strong>${delta(k,s[k]-w.base[k])}　${s[k]} ${unit}</strong></div><div class="bar"><i style="width:${Math.max(0,Math.min(100,100*s[k]/max))}%"></i></div>`;
    }).join('')}</div><div class="help">按所选距离和部位连续命中估算，不计换弹。首发记为 0 ms。单匣不足击杀时显示 —。</div>`;
}
function mods(p){
    return Object.entries({...p.mods,...p.aimMods}).map(([k,n])=>`<span class="chip">${(fields[k]??aimFields[k])[0]} ${delta(k,n)||0}%</span>`).join('');
}
function kit(w){
    const sks=family(w)==='sks';
    const body=advanced(w,data.parts);
    const available=openSlots(w,data.parts);
    const picker=slot=>{
        const all=data.parts.filter(p=>p.slot===slot&&fits(w,p));
        const current=all.find(p=>w.equipped.includes(p.id));
        const choices=Object.fromEntries(all.map(p=>[p.id,p.name]));
        const empty=slot==='body'?'原厂枪身':slot==='mag'&&platform(w)==='m249'?'原厂弹箱 · 200 发':'无配件';
        return `<div class="slot"><label for="kit-${slot}">${slots[slot]}</label>
            <select id="kit-${slot}" data-slot="${slot}">${options({'':empty,...choices},current?.id||'')}</select>
            ${current?'<small class="chips">'+mods(current)+'</small>':''}</div>`;
    };
    return `<div class="box"><div class="line"><h3>配件装配</h3>${btn('page','管理配件 →','','link','parts')}</div>
    ${sks?`<div class="chassis">${picker('body')}<small>${body?'先进枪身已安装，开放枪管、握把、枪托和贴片等槽位。':'木托可装枪口和瞄具。安装先进枪身后解锁枪管、前握把、后握把和枪托槽位，弹匣固定不可更换。'}</small></div>`:''}
    ${available.map(picker).join('')}</div>
    <div class="help">无配件时显示原厂部件和机械瞄具。贴片按安装位置独立选购。短枪管、长枪管、扩容弹匣仅修改数值和网页外观，独立后握把和枪托适用于标准步枪。</div>`;
}
function equip(slot,id){
    const w=gun(),{equipped,removed}=switchPart(w,data.parts,slot,id);
    const apply=()=>change(()=>{w.equipped=equipped});
    if(removed.length){
        $('kit-body').value=w.equipped.find(k=>find(data.parts,k).slot==='body');
        modal('恢复原厂木托',`<p>将同时卸下${removed.map(p=>esc(p.name)).join('、')}。枪口和瞄具保持不变。</p>`,apply,'恢复木托');
    }else apply();
}
function compare(){
    const others=data.weapons.filter(w=>w!==gun());
    if(!find(others,compareId))compareId=others[0]?.id||'';
    const choices=Object.fromEntries(others.map(w=>[w.id,w.name]));
    return `<div class="review">
        <div class="line"><h2>单发伤害随距离变化</h2>
        ${others.length?`<label>对比 <select id="compareTo">${options(choices,compareId)}</select></label>`:''}</div>
        <div id="plot"></div>${sightLine(range)}
        <small>目标生命 ${data.maxHealth} · 在「游戏分配」调整生命上限。曲线展示三段阶梯衰减趋势，单发伤害取整。</small>
    </div><div id="results"></div>`;
}
function redraw(){
    if(!$('notice').hidden){
        const warning='<div class="box">请先修正上方提示的参数，预览将自动恢复。</div>';
        if($('preview'))$('preview').innerHTML=warning;
        if($('plot')){$('plot').innerHTML=warning;$('results').innerHTML=''}
        return;
    }
    if($('preview')){
        const tmp=document.createElement('div');tmp.innerHTML=preview();
        // Keep the distance slider mounted during pointer gestures.
        if(!$('preview').querySelector('.distance')){$('preview').innerHTML=tmp.innerHTML;return}
        for(const selector of ['.damageNow','.metrics','.detail'])
            $('preview').querySelector(selector).replaceWith(tmp.querySelector(selector));
        return;
    }
    if(!$('plot'))return;
    const rows=data.weapons.map(w=>{
        const s=resolve(data,w);
        return {...s,hit:damageAt(s,range.meters,range.head),...metrics(s,data.maxHealth,range.meters,range.head)};
    });
    const indices=[data.weapons.indexOf(gun()),data.weapons.findIndex(w=>w.id===compareId)].filter(i=>i>=0);
    const legend=indices.map((index,i)=>{
        const s=rows[index];
        return `<div class="series" style="--color:var(--series${i})"><strong>${esc(data.weapons[index].name)}</strong>
        <span><b>${s.hit}</b> 点</span><span>${s.shots} 发</span><span>${s.ttk} ms</span></div>`;
    }).join('');
    $('plot').innerHTML=`<div class="legend">${legend}</div>`+chart(indices.map(i=>rows[i]),range);
    const stats={hit:['当前距离伤害','点'],shots:['击杀所需','发'],ttk:['理论击杀时间','ms'],rpm:['射速','RPM'],dps:['理论秒伤',''],...activeFields()};
    $('results').innerHTML=`<div class="tables"><table><thead><tr><th>配装后</th>${data.weapons.map(w=>`<th class="${w===gun()?'selected':''}">${esc(w.name)}</th>`).join('')}</tr></thead><tbody>
    ${Object.entries(stats).map(([k,[label,u]])=>`<tr><td>${label} <small>${u}</small></td>${rows.map((s,i)=>`<td class="${data.weapons[i]===gun()?'selected':''}">${s[k]}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
}
function partsPage(){
    return head('配件库','通用配件可跨枪型使用。编辑后会同步影响已装配的武器。',btn('kit','返回配装'))+
    '<div class="grid">'+data.parts.map(p=>`<div class="card panel">
        <div class="line"><h2>${esc(p.name)}</h2><span class="pill">${slots[p.slot]}</span></div>
        <small>${exclusive(p)?'SKS 专属':'通用'} · ${artLabel(p)} · 已装配到 ${data.weapons.filter(w=>w.equipped.includes(p.id)).length} 把武器</small>
        <div class="chips">${mods(p)||'无数值变化'}</div>
        <div class="toolbar">${btn('editPart','编辑','edit','',p.id)}${btn('removePart','删除','','danger',p.id)}</div></div>`).join('')+'</div>';
}
function settingsPage(){
    const choices=Object.fromEntries(data.weapons.map(w=>[w.id,w.name+' · '+w.id]));
    const posture=`<div class="panel box"><h2>腰射姿态倍率（全局）</h2>
    ${Object.entries(hipSpreadPosture).map(([k,[label]])=>`<div class="slot"><label for="posture-${k}">${label}</label><div class="posture"><input type="number" min="1" max="500" step="any" id="posture-${k}" data-posture="${k}" value="${data.hipSpreadPosture?.[k]??''}"><span class="unit">%</span></div></div>`).join('')}
    <small>百分比（%），范围 1 至 500。六个姿态共用一套全局倍率，作用于腰射散布。默认：${Object.values(hipSpreadPosture).map(([label,value])=>label+' '+value+'%').join('、')}。</small></div><br>`;
    const ai=`<div class="panel box"><h2>AI 工厂武器</h2>
    <div class="slot"><label for="bind4">全部 AI</label><select data-bind="4" id="bind4">${options(choices,data.bot)}</select></div>
    <small>AI 继续使用策划配置的工厂武器和数值，不读取玩家装备。玩家测试场与正式对局的两把主武器由 PlayerWorkbench 提供，不再使用下方的旧测试夹具。</small></div>`;
    const oldFixtureRows=[
        ['bind0','旧测试夹具：测试场按键 1',data.range[0]],
        ['bind1','旧测试夹具：测试场按键 2',data.range[1]],
        ['bind2','旧测试夹具：测试场按键 3',data.range[2]],
        ['bind3','旧测试夹具：5v5 玩家',data.match]
    ].map(([id,label,value])=>`<div class="slot"><label for="${id}">${label}</label><select data-bind="${id.slice(4)}" id="${id}">${options(choices,value)}</select></div>`).join('');
    const legacy=`<div class="panel box"><h2>旧测试夹具（不再用于玩家）</h2>
    <p>以下 range / match 字段仅为旧测试夹具和数据结构兼容保留；玩家测试场与正式对局已从 PlayerWorkbench 的 Saved / Player / equipment.json 读取两把主武器，这些选择不再决定玩家武器。</p>
    ${oldFixtureRows}
    <small>保留这些控件只为旧测试夹具与数据结构兼容，修改它们不会改变玩家在测试场或正式对局使用的枪。</small></div>`;
    const player=`<div class="panel box"><h2>玩家资料</h2>
    <p>玩家仓库、主武器、方案、收藏和交易记录保存在独立的玩家工作台（PlayerWorkbench.bat）。保存上方调参配置后会自动重算并写入 Saved / Player / equipment.json。</p>
    <p>重置会清空玩家仓库、主武器、方案、收藏、交易记录和金币，并恢复初始状态；不会修改上方调参配置。</p>
    <p>玩家物品尺寸在独立的「物品尺寸」页逐件编辑，保存到 PlayerWorkbench/sizes.json；尺寸变化会触发玩家工作台重新整理仓库。</p>
    <div class="toolbar">${btn('page','玩家物品尺寸','sizes','','sizes')}${btn('resetPlayer','重置玩家资料','trash','danger')}</div></div>`;
    return head('游戏分配','AI 工厂武器仍在本页配置；玩家测试场与正式对局的两把主武器来自 PlayerWorkbench，旧测试夹具不再决定玩家武器。')+
    `<div class="panel box"><h2>全局瞄准与回弹</h2>${aimEditor(null)}</div><br>`+posture+`<div class="panel box"><h2>角色生命值</h2>
    <div class="health"><label for="maxHealth">玩家与 AI 共同上限</label><input type="number" min="1" max="1000" step="1" id="maxHealth" value="${data.maxHealth??''}"><span>HP</span></div>
    <small>默认 100，范围 1 至 1000。上限变化时，测试场中存活的角色恢复满血。击杀目标仍为 100。</small></div>`+
    `<br>${ai}<br>${legacy}<br>${player}
    <br><div class="panel box"><h2>如何应用</h2><p>保存调参配置后，重新进入测试场或开始正式对局时读取生效，运行中的对局不会更新。玩家测试场与正式对局的两把主武器由 PlayerWorkbench 的 Saved / Player / equipment.json 提供；AI 工厂武器仍由本页「AI 工厂武器」决定。旧测试夹具不影响玩家。标有「网页预览」的外观只在 Studio 中显示。SKS 为半自动，开镜后滚轮调节倍率。</p><br><p class="muted">本机配置文件　Saved / Balance / active.json</p></div>`;
}
function sizeRow(item){
    const type=item.kind==='gun'?'枪械':(slots[item.slot]??'配件');
    return `<div class="size-row" data-size-item="${item.kind}:${esc(item.id)}">
        <span class="pill">${esc(type)}</span>
        <span class="size-main"><b>${esc(item.name)}</b><code>${esc(item.id)}</code><small class="size-default">默认 ${item.defaultWidth}×${item.defaultHeight}</small></span>
        <span class="size-fields">
            <label>宽 <input type="number" min="1" max="10" step="1" inputmode="numeric" aria-label="${esc(item.name)} 宽" data-size-kind="${item.kind}" data-size-id="${esc(item.id)}" data-size-dim="w" value="${item.width}"></label>
            <label>高 <input type="number" min="1" max="5" step="1" inputmode="numeric" aria-label="${esc(item.name)} 高" data-size-kind="${item.kind}" data-size-id="${esc(item.id)}" data-size-dim="h" value="${item.height}"></label>
            <span class="unit">格</span>
        </span>
    </div>`;
}
async function loadSizesEditor(){
    try{
        sizesEditor=await api('sizes');
        sizesError='';
    }catch(error){
        sizesEditor=null;
        sizesError=error.message;
    }
}
async function saveSizesEditor(){
    if(!sizesEditor)throw Error('尚未读取物品尺寸');
    const originals=new Map(sizesEditor.items.map(item=>[item.kind+':'+item.id,item]));
    const rows=new Map();
    for(const input of document.querySelectorAll('#view input[data-size-kind]')){
        const kind=input.dataset.sizeKind,id=input.dataset.sizeId,dim=input.dataset.sizeDim;
        const key=kind+':'+id;
        const row=rows.get(key)??{kind,id};
        const n=input.valueAsNumber;
        if(!Number.isInteger(n))throw Error('宽高必须为整数');
        if(dim==='w'){
            if(n<1||n>10)throw Error('宽必须在 1 至 10 格之间');
            row.width=n;
        }else{
            if(n<1||n>5)throw Error('高必须在 1 至 5 格之间');
            row.height=n;
        }
        rows.set(key,row);
    }
    const updates={guns:{},parts:{}};
    let count=0;
    for(const row of rows.values()){
        const original=originals.get(row.kind+':'+row.id);
        if(!original||!Number.isInteger(row.width)||!Number.isInteger(row.height))throw Error('请填写完整的整数宽高');
        if(original.width===row.width&&original.height===row.height)continue;
        updates[row.kind==='gun'?'guns':'parts'][row.id]=[row.width,row.height];
        count++;
    }
    if(!count){toast('没有修改任何物品尺寸');return}
    const result=await api('sizes',{method:'POST',headers:{'Content-Type':'application/json'},body:json(updates)});
    sizesEditor=result;
    sizesError='';
    toast((result.changed?'物品尺寸已保存；玩家工作台已按新尺寸整理仓库。':'物品尺寸已保存。')+(result.warning?' '+result.warning:''));
    if(page==='sizes')render();
}
function sizesPage(){
    const actions=btn('reloadSizes','重新读取','history')+(sizesEditor?btn('saveSizes','保存物品尺寸','save','primary'):'');
    const title=head('物品尺寸','按当前生效的调参配置列出枪械和 Studio 配件，逐件设置仓库占用的宽×高。宽 1–10 格、高 1–5 格；保存写入 PlayerWorkbench/sizes.json。',actions);
    if(!sizesEditor){
        return title+`<div class="panel box">${sizesError?'无法读取物品尺寸：'+esc(sizesError):'正在读取物品尺寸…'}</div>`;
    }
    const guns=sizesEditor.items.filter(item=>item.kind==='gun');
    const parts=sizesEditor.items.filter(item=>item.kind==='part');
    const rows=list=>list.length?list.map(sizeRow).join(''):'<div class="muted">当前没有物品</div>';
    const warning=sizesEditor.warning?`<br><div class="panel box"><small>${esc(sizesEditor.warning)}</small></div>`:'';
    return title+warning+
    `<div class="panel"><div class="panelTop"><span>枪械（${guns.length}）</span><span class="muted">每页仓库为 10×5 格</span></div><div class="box">${rows(guns)}</div></div>
    <br><div class="panel"><div class="panelTop"><span>配件（${parts.length}）</span><span class="muted">未单独设置的配件沿用槽位默认</span></div><div class="box">${rows(parts)}</div></div>
    <div class="help">保存只写入相对当前生效尺寸发生变化的条目；槽位默认值和当前配置中未列出的历史项都会保留。新添加的枪械/配件请先保存调参配置，再回到本页「重新读取」。保存后若尺寸签名变化，玩家工作台会按新尺寸重排整个仓库；玩家主档与备份都损坏时会给出提示而不会覆盖主档。宽高必须为整数，宽 1–10、高 1–5。</div>
    <div class="toolbar" style="justify-content:flex-end;margin-top:14px">${actions}</div>`;
}
function versions(){
    return head('版本记录','恢复操作会先载入草稿，确认后再保存到本机。',btn('default','载入初始配置','history'))+
    '<div class="panel">'+(historyList.length?historyList.map(x=>`<div class="panelTop"><span>${new Date(Number(x.split('.')[0])).toLocaleString('zh-CN')} 保存前</span>${btn('restore','载入草稿','history','',x)}</div>`).join(''):'<div class="box">尚无历史版本。覆盖本机配置时会自动备份上一版。</div>')+'</div>';
}

function modal(title,body,submit,label='确定'){
    $('dialogBody').innerHTML='<h2>'+esc(title)+'</h2>'+body+'<p id="error" class="danger"></p>';
    $('confirm').textContent=label;
    callback=submit;
    $('modal').showModal();
}
function resetPlayer(){
    modal('重置玩家资料','<p>将清空玩家仓库、主武器、方案、收藏和交易记录，金币恢复为 100000。调参配置保持不变。</p><p>此操作无法撤销，请确认没有需要保留的玩家物品。</p>',()=>{
        setTimeout(()=>modal('再次确认','<p>确定要清空玩家资料并恢复初始状态吗？</p>',()=>{
            api('player/reset',{method:'POST',headers:{'Content-Type':'application/json'},body:'{}'})
                .then(()=>toast('玩家资料已重置，equipment.json 已同步。'))
                .catch(error=>notice('重置失败：'+error.message));
        },'确认重置'),0);
    },'继续');
}
function nameBox(value){
    return `<label>名称<input required type="text" name="name" maxlength="24" value="${esc(value)}" autofocus></label>`;
}
function getName(){
    const s=$('form').elements.namedItem('name').value.trim();
    if(!s)throw Error('请输入名称');
    return s;
}
function weaponForm(){
    const w=gun();
    modal('重命名',nameBox(w.name),()=>{
        const name=getName();
        if(data.weapons.some(x=>x.name===name&&x!==w))throw Error('名称已存在');
        change(()=>{w.name=name});
    });
}
function addMod(key='',value=0){
    const row=document.createElement('div');
    row.className='changes';
    const taken=Array.from($('mods').querySelectorAll('select')).map(e=>e.value);
    const part={id:$('mods').dataset.part};
    const ids=[...keys,...Object.keys(aimFields).filter(k=>aimModAllowed(part,k))],defs={...fields,...aimFields};
    if(taken.length>=ids.length)return;
    row.innerHTML=`<select aria-label="属性">${options(Object.fromEntries(ids.map(k=>[k,defs[k][0]])),key||ids.find(k=>!taken.includes(k)))}</select>
    <input type="number" aria-label="修正百分比" min="-95" max="300" step="any" value="${value}" required>
    ${btn('drop','×','','danger')}`;
    $('mods').append(row);
}
function partForm(part){
    modal('编辑配件',nameBox(part.name)+
    `<label>安装槽位<select id="partSlot" disabled>${options(slots,part.slot)}</select></label>
    <label>配件外观<select id="partVisual"></select></label>
    <div class="line"><h3>属性修正（%）</h3>${btn('addMod','添加属性','plus','link')}</div>
    <div id="mods"></div><p class="muted">回弹修正仅对指定配件开放，玩家端隐藏。</p><p class="muted">输入 -15 表示减少 15%，输入 10 表示增加 10%。</p>`,()=>{
        const mods={};
        for(const row of $('mods').children){
            const k=row.querySelector('select').value;
            if(Object.hasOwn(mods,k))throw Error('同一属性只能添加一次');
            mods[k]=row.querySelector('input').valueAsNumber;
        }
        const look=$('partVisual').value;
        const p={id:part.id,name:getName(),slot:part.slot,mods};
        for(const k of Object.keys(mods)){
            if(!Object.hasOwn(aimFields,k))continue;
            p.aimMods??={};
            p.aimMods[k]=mods[k];
            delete mods[k];
        }
        if(look)p[Object.hasOwn(visuals,look)?'visual':'preview']=look;
        if(data.weapons.some(w=>w.equipped.includes(p.id)&&!fits(w,p)))throw Error('请先从其他枪型上卸下此配件');
        if(data.parts.some(x=>x.name===p.name&&x.id!==p.id)) throw Error('名称已存在');
        change(()=>data.parts.splice(data.parts.indexOf(part),1,p));
    });
    const showVisuals=()=>{
        const slot=$('partSlot').value;
        const choices=Object.entries({...visuals,...previews}).filter(([,v])=>v[0]===slot);
        const names=Object.fromEntries(choices.map(([k,v])=>[k,v[1]+(Object.hasOwn(visuals,k)?' · 游戏模型支持':' · 网页预览（游戏模型待制作）')]));
        $('partVisual').innerHTML=options(slot==='body'?names:{'':'仅修改数值（无游戏模型）',...names},part.visual||part.preview||'');
    };
    $('partSlot').onchange=showVisuals;
    showVisuals();
    $('mods').dataset.part=part.id;
    Object.entries({...part.mods,...part.aimMods}).forEach(([k,v])=>addMod(k,v));
}
function loadDraft(d){
    d=validate(d);
    change(()=>{data=clone(d);selected=data.range[0];page='gun';tab='base'});
    toast('已载入草稿，保存后生效');
}
async function save(){
    if(working)return;
    validate(data);
    const pending=json(data);
    working=true;status();
    try{
        const result=await api('save',{method:'POST',headers:{'Content-Type':'application/json'},body:json({data,revision})});
        revision=result.revision;historyList=result.history;saved=pending;
        if(page==='history')render();
        toast((result.playerSynced?'配置已保存，玩家装备文件已同步。':'配置已保存。')+'重新进入测试场或开始正式对局后生效。'+(result.playerWarning?' '+result.playerWarning:''));
    }finally{working=false;status()}
}
function download(){
    validate(data);
    const link=document.createElement('a');
    link.href=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)],{type:'application/json'}));
    link.download='battle-legends-'+new Date().toISOString().slice(0,10)+'.json';
    link.click();setTimeout(()=>URL.revokeObjectURL(link.href),2000);
}
async function action(a,id,el){
    const w=gun(),p=find(data.parts,id);
    switch(a){
        case 'tab':tab=id;render();break;
        case 'page':
            if(id==='sizes')await loadSizesEditor();
            page=id;render();break;
        case 'kit':page='gun';tab='kit';render();break;
        case 'category':{
            const first=data.weapons.find(x=>family(x)===id);
            if(!first)return toast('该类别没有武器');
            if(family(w)!==id)selected=first.id;
            page='gun';render();break;
        }
        case 'select':selected=id;page='gun';render();break;
        case 'undo':travel(past,future);break;
        case 'redo':travel(future,past);break;
        case 'rename':weaponForm();break;
        case 'remove':{
            if(data.weapons.length===1)return toast('请保留至少一把武器');
            const other=data.weapons.find(x=>x!==w&&family(x)===family(w))??data.weapons.find(x=>x!==w);
            modal('删除武器',`<p>删除「${esc(w.name)}」？它的游戏分配会转给「${esc(other.name)}」。</p>`,()=>change(()=>{
                const rebind=v=>v===w.id?other.id:v;
                data.range=data.range.map(rebind);data.match=rebind(data.match);data.bot=rebind(data.bot);
                data.weapons=data.weapons.filter(x=>x!==w);selected=other.id;
            }),'删除');break;
        }
        case 'editPart':partForm(p);break;
        case 'removePart':{
            if(p.slot==='body'&&data.weapons.some(g=>g.equipped.includes(id)))return toast('请先将使用该枪身的武器恢复为木托');
            if(p.slot==='body'&&data.parts.filter(x=>x.visual==='Advanced').length===1)return toast('请保留一种 SKS 先进枪身');
            modal('删除配件',`<p>从配件库和全部武器上移除「${esc(p.name)}」？</p>`,()=>change(()=>{
                data.parts=data.parts.filter(x=>x!==p);
                data.weapons.forEach(g=>g.equipped=g.equipped.filter(k=>k!==id));
            }),'删除');break;
        }
        case 'drop':el.closest('.changes').remove();break;
        case 'addMod':addMod();break;
        case 'cancel':$('modal').close();break;
        case 'export':download();break;
        case 'import':$('upload').click();break;
        case 'restore':loadDraft(await api('history/'+id));break;
        case 'default':loadDraft(defaultData);break;
        case 'resetPlayer':resetPlayer();break;
        case 'saveSizes':await saveSizesEditor();break;
        case 'reloadSizes':await loadSizesEditor();if(page==='sizes')render();break;
        case 'save':await save();break;
    }
}
$('form').onsubmit=e=>{
    e.preventDefault();
    try{callback();$('modal').close()}catch(error){$('error').textContent=error.message}
};
document.addEventListener('click',e=>{
    const b=e.target.closest('[data-action]');
    if(b&&data)action(b.dataset.action,b.dataset.id,b).catch(err=>notice(err.message));
});
$('upload').onchange=async e=>{
    const file=e.target.files[0];e.target.value='';
    if(!file)return;
    try{
        if(file.size>limits.maxFileBytes)throw Error('文件不能超过 1 MB');
        loadDraft(JSON.parse((await file.text()).replace(/^\uFEFF/,'')));
    }catch(err){notice('导入失败，'+err.message)}
};
$('view').oninput=e=>{
    const el=e.target,k=el.dataset.key;
    if(el.id==='distance'||el.id==='meters'){
        if(!Number.isFinite(el.valueAsNumber)||!el.validity.valid)return;
        range.meters=el.valueAsNumber;
        $('distance').style.setProperty('--pct',range.meters/90*100+'%');
        if(el.id==='distance')$('meters').value=range.meters.toFixed(1);
        else $('distance').value=range.meters;
        redraw();return;
    }
    if(el.dataset.aim){updateAim(el);return}
    if(el.dataset.posture){
        if(!el.dataset.changed){checkpoint();el.dataset.changed='1'}
        const v=el.valueAsNumber;
        data.hipSpreadPosture[el.dataset.posture]=Number.isFinite(v)?v:null;
        status();return;
    }
    if(!k&&el.id!=='maxHealth')return;
    if(!el.dataset.changed){checkpoint();el.dataset.changed='1'}
    const v=el.valueAsNumber;
    if(el.id==='maxHealth'){data.maxHealth=Number.isFinite(v)?v:null;status();return}
    gun().base[k]=Number.isFinite(v)?v:null;
    const bar=$('bar-'+k);
    if(el===bar)$('num-'+k).value=v;
    else if(Number.isFinite(v))bar.value=v;
    const def=activeFields()[k];
    bar.style.setProperty('--pct',100*(bar.value-def[2])/(def[3]-def[2])+'%');
    status();
    redraw();
};
$('view').onchange=e=>{
    const el=e.target,{key,slot,bind}=el.dataset;
    if(el.id==='meters'){el.value=range.meters.toFixed(1);return}
    if(el.id==='maxHealth'){delete el.dataset.changed;return}
    if(el.dataset.aim){delete el.dataset.changed;return}
    if(el.dataset.posture){delete el.dataset.changed;return}
    if(el.id==='zone'){range.head=el.selectedIndex===1;redraw();return}
    if(el.id==='compareTo'){compareId=el.value;redraw();return}
    if(key)delete el.dataset.changed;
    if(slot)equip(slot,el.value);
    if(bind!==undefined)change(()=>{
        if(+bind<3)data.range[bind]=el.value;
        else data[bind==='3'?'match':'bot']=el.value;
    });
};
window.addEventListener('beforeunload',e=>{if(data&&json(data)!==saved){e.preventDefault();e.returnValue=true}});
window.addEventListener('keydown',e=>{
    if(!data||$('modal').open||!(e.ctrlKey||e.metaKey))return;
    const a={z:e.shiftKey?'redo':'undo',y:'redo',s:'save'}[e.key.toLowerCase()];
    if(a){e.preventDefault();action(a).catch(err=>notice(err.message))}
});
$('transfer').innerHTML=btn('import','导入','upload')+btn('export','导出','download');
$('undo').innerHTML=icon('undo');$('redo').innerHTML=icon('redo');$('save').innerHTML=icon('save')+'保存配置';
try{
    await loadProfiles();
    const loaded=await api('data');
    defaultData=validate(await api('default'));
    data=validate(loaded.data);revision=loaded.revision;historyList=loaded.history;
    saved=json(data);selected=data.range[0];render();notice(loaded.warning);
}catch(e){$('view').textContent='无法读取本机配置。请重新启动 Studio.bat。';notice(e.message)}
