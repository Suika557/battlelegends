import {chart,sightLine} from './curves.mjs';
import {profile} from './kit.mjs';
import {fields,slots,keys,find,resolve,damageAt,metrics,validate,visuals,exclusive,fits} from './model.mjs';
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
 bot:'M4 7h16v12H4zM12 3v4M8 11v3m8-3v3M1 11v4m22-4v4',
 chart:'M3 3v18h18M8 16v-5m5 5V6m5 10V9'
};
const icon=k=>k?`<svg class="icon" viewBox="0 0 24 24" aria-hidden="true"><path d="${icons[k]}"/></svg>`:'';
const btn=(action,title,i='',cls='',id='')=>`<button type="button" class="${cls}" data-action="${action}" data-id="${esc(id)}" title="${esc(title)}">${icon(i)}${title}</button>`;
const options=(obj,current)=>Object.entries(obj).map(([k,v])=>`<option value="${esc(k)}" ${current===k?'selected':''}>${esc(v)}</option>`).join('');
const pages={gun:'武器配置',parts:'配件库',settings:'游戏分配',history:'版本记录'};
const tabs={base:'基础属性',kit:'配件装配',compare:'数值对比'};
const groups=[['target','火力参数',['damage','head','interval','mag']],['chart','射程与伤害衰减',['falloffStart','falloffEnd','retention']],['settings','操控与后坐力',['ads','reload','kick','aimKick','yaw']],['move','移动速度',['speed','aimSpeed']],['bot','AI 开火',['aiInterval','spread']]];
let data,revision,historyList,saved,selected,page='gun',tab='base',past=[],future=[],timer,callback,working=false,defaultData;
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
    return [a.length?'测试场 '+a.join(' / '):'',g.id===data.match?'正式对局':'',g.id===data.bot?'AI':''].filter(Boolean).join(' · ')||'未分配';
}
function head(title,desc,buttons=''){
    return `<div class="head"><div><h1>${title}</h1><p>${desc}</p></div><div class="toolbar">${buttons}</div></div>`;
}
function render(){
    const g=gun(); selected=g.id;
    $('nav').innerHTML=Object.entries(pages).map(([k,title])=>btn('page',title,k,k===page?'active':'',k)).join('');
    $('crumb').innerHTML='数值工作台 <span> / </span><b>'+pages[page]+'</b>';
    $('guns').innerHTML=data.weapons.map((w,i)=>`<button data-action="select" data-id="${w.id}" class="${w===g&&page==='gun'?'active':''}"><b>${String(i+1).padStart(2,'0')}</b><span>${esc(w.name)}</span></button>`).join('');
    $('view').innerHTML=({gun:weaponPage,parts:partsPage,settings:settingsPage,history:versions})[page]();
    status();
    if($('plot')||$('preview'))redraw();
}
function weaponPage(){
    const w=gun();
    const actions=btn('rename','重命名','edit')+btn('copy','复制','copy')+btn('remove','删除','trash','danger')+btn('newGun','新增武器','plus');
    const title=`<span class="row">${esc(w.name)}<span class="pill">${based(w)}</span></span>`;
    const nav=`<div class="tabs">${Object.entries(tabs).map(([k,t])=>btn('tab',t,k==='base'?'settings':k==='compare'?'chart':'parts',k===tab?'active':'',k)).join('')}</div>`;
    const content=tab==='compare'?compare():tab==='kit'?kit(w):params(w);
    const editor=`<div class="panel">${nav}${content}</div>`;
    return head(title,'武器 ID　'+esc(w.id),actions)+(tab==='compare'?editor:`<div class="layout">${editor}<div id="preview" class="panel preview"></div></div>`);
}
function params(w){
    return groups.map(([i,title,items])=>`<section class="group"><h3>${icon(i)}${title}</h3>${items.map(k=>{
        const [label,unit,lo,hi,step]=fields[k],val=w.base[k];
        return `<div class="param"><label for="num-${k}">${label}</label><input type="range" aria-label="${label}滑块" id="bar-${k}" data-key="${k}" min="${lo}" max="${hi}" step="${step}" value="${val}" style="--pct:${100*(val-lo)/(hi-lo)}%"><input type="number" id="num-${k}" data-key="${k}" min="${lo}" max="${hi}" step="${['damage','head','mag'].includes(k)?1:'any'}" value="${val}"><span class="unit">${unit}</span></div>`;
    }).join('')}${i==='chart'?'<small>起点前伤害不变，之后线性降低。保留 100% 时全程不衰减。</small>':''}</section>`).join('')+`<div class="help">射击间隔越短，射速越快。AI 使用武器间隔与 AI 最小间隔中的较大值。水平后坐力只转动镜头，命中始终按画面中心判定。</div>`;
}
function delta(k,diff){
    if(!diff)return '';
    const good=['damage','head','mag','speed','aimSpeed','falloffStart','falloffEnd','retention'].includes(k)?diff>0:diff<0;
    return `<span class="${good?'pos':'neg'}">${diff>0?'+':''}${digits(diff)}</span>`;
}
function preview(){
    const w=gun(),s=resolve(data,w),m=metrics(s,data.maxHealth,range.meters,range.head);
    const equipment=data.parts.filter(p=>w.equipped.includes(p.id));
    const sks=w.model==='sks';
    const numbers=[['理论射速',m.rpm,'RPM'],['理论秒伤',m.dps,'DPS'],['理论击杀时间',m.ttk,'ms'],['击杀所需',m.shots,'发']];
    const shown=[...new Set([...keys.filter(k=>w.base[k]!==s[k]),'damage','ads','kick','aimKick','mag'])];
    return `<div class="panelTop"><h2>配装预览</h2><span class="pill">${w.equipped.length} / ${sks?7:6} 个配件</span></div>
    <div class="figure"><span>${sks?'SKS　/　半自动':'RIFLE　/　全自动'}${equipment.some(p=>p.visual==='Zoom37')?'　·　3–7×':''}</span>${sks||equipment.some(p=>p.visual)?profile(w,equipment):'<img src="/rifle.svg" alt="步枪示意图">'}</div>
    ${sightLine(range)}
    <div class="line damageNow"><span>单发伤害 <b>${damageAt(s,range.meters,range.head)}</b></span><span>目标生命 ${data.maxHealth}</span></div>
    <div class="metrics">${numbers.map(([label,val,u])=>`<div><small>${label}</small><b>${val}</b><span class="unit">${u}</span></div>`).join('')}</div>
    <div class="detail"><h3>最终属性</h3>${shown.map(k=>{
        const [label,unit,,hi]=fields[k];
        const max=({damage:100,ads:500,kick:1,aimKick:1,mag:60})[k]||hi;
        return `<div class="line"><span>${label}</span><strong>${delta(k,s[k]-w.base[k])}　${s[k]} ${unit}</strong></div><div class="bar"><i style="width:${Math.max(0,Math.min(100,100*s[k]/max))}%"></i></div>`;
    }).join('')}</div><div class="help">按所选距离和部位连续命中估算，不计换弹。首发记为 0 ms。单匣不足击杀时显示 —。</div>`;
}
function mods(p){
    return Object.entries(p.mods).map(([k,n])=>`<span class="chip">${fields[k][0]} ${delta(k,n)||0}%</span>`).join('');
}
function kit(w){
    return `<div class="box"><div class="line"><h3>选择已装配的部件</h3>${btn('page','管理配件 →','','link','parts')}</div>
    <div class="slot"><label for="family">枪型</label><select id="family">${options({rifle:'标准步枪 · 全自动',sks:'SKS · 半自动'},w.model||'rifle')}</select></div>
    ${Object.entries(slots).filter(([s])=>s!=='body'||w.model==='sks').map(([slot,label])=>{
        const all=data.parts.filter(p=>p.slot===slot&&fits(w,p)),current=all.find(p=>w.equipped.includes(p.id));
        return `<div class="slot"><label for="kit-${slot}">${label}</label><select id="kit-${slot}" data-slot="${slot}">${options({'':slot==='optic'?'默认红点':slot==='body'?'基础枪身':'不装配',...Object.fromEntries(all.map(p=>[p.id,p.name+(exclusive(p)?' · 专属':'')]))},current?.id||'')}</select>${current?'<small class="chips">'+mods(current)+'</small>':''}</div>`;
    }).join('')}</div><div class="help">同一属性的百分比先相加，再乘以基础值。零基础值保持为零。带模型的配件会同步改变游戏外观。倍率镜开镜后用滚轮调节。</div>`;
}
function compare(){
    const others=data.weapons.filter(w=>w!==gun());
    if(!find(others,compareId))compareId=others[0]?.id||'';
    const choices=Object.fromEntries(others.map(w=>[w.id,w.name]));
    return `<div class="review">
        <div class="line"><h2>单发伤害随距离变化</h2>
        ${others.length?`<label>对比 <select id="compareTo">${options(choices,compareId)}</select></label>`:''}</div>
        <div id="plot"></div>${sightLine(range)}
        <small>目标生命 ${data.maxHealth} · 在「游戏分配」调整生命上限。曲线展示衰减趋势，单发伤害取整。</small>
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
    const stats={hit:['当前距离伤害','点'],shots:['击杀所需','发'],ttk:['理论击杀时间','ms'],rpm:['射速','RPM'],dps:['理论秒伤',''],...fields};
    $('results').innerHTML=`<div class="tables"><table><thead><tr><th>配装后</th>${data.weapons.map(w=>`<th class="${w===gun()?'selected':''}">${esc(w.name)}</th>`).join('')}</tr></thead><tbody>
    ${Object.entries(stats).map(([k,[label,u]])=>`<tr><td>${label} <small>${u}</small></td>${rows.map((s,i)=>`<td class="${data.weapons[i]===gun()?'selected':''}">${s[k]}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`;
}
function partsPage(){
    return head('配件库','通用配件可跨枪型使用。编辑后会同步影响已装配的武器。',btn('newPart','新增配件','plus','primary')+btn('kit','返回配装'))+
    '<div class="grid">'+data.parts.map(p=>`<div class="card panel">
        <div class="line"><h2>${esc(p.name)}</h2><span class="pill">${slots[p.slot]}</span></div>
        <small>${exclusive(p)?'SKS 专属':'通用'} · ${visuals[p.visual]?.[1]??'仅数值'} · 已装配到 ${data.weapons.filter(w=>w.equipped.includes(p.id)).length} 把武器</small>
        <div class="chips">${mods(p)||'无数值变化'}</div>
        <div class="toolbar">${btn('editPart','编辑','edit','',p.id)}${btn('copyPart','复制','','',p.id)}${btn('removePart','删除','','danger',p.id)}</div></div>`).join('')+'</div>';
}
function settingsPage(){
    const choices=Object.fromEntries(data.weapons.map(w=>[w.id,w.name+' · '+w.id]));
    return head('游戏分配','将武器配置分配给测试场快捷键、正式对局玩家和 AI。')+
    `<div class="panel box"><h2>角色生命值</h2>
    <div class="health"><label for="maxHealth">玩家与 AI 共同上限</label><input type="number" min="1" max="1000" step="1" id="maxHealth" value="${data.maxHealth??''}"><span>HP</span></div>
    <small>默认 100，范围 1 至 1000。上限变化时，测试场中存活的角色恢复满血。击杀目标仍为 100。</small></div>
    <br><div class="panel box">${[...data.range,data.match,data.bot].map((k,i)=>`<div class="slot"><label for="bind${i}">${['按键 1','按键 2','按键 3','5v5 玩家','全部 AI'][i]}</label><select data-bind="${i}" id="bind${i}">${options(choices,k)}</select></div>`).join('')}</div>
    <br><div class="panel box"><h2>如何应用</h2><p>保存配置后，在测试场按 F6 立即读取并补满弹匣。正式对局在下一局读取。枪型、配件和数值跟随武器分配。SKS 为半自动，开镜后滚轮调节倍率。</p><br><p class="muted">本机配置文件　Saved / Balance / active.json</p></div>`;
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
function nameBox(value){
    return `<label>名称<input required type="text" name="name" maxlength="24" value="${esc(value)}" autofocus></label>`;
}
function getName(){
    const s=$('form').elements.namedItem('name').value.trim();
    if(!s)throw Error('请输入名称');
    return s;
}
function weaponForm(action){
    const w=gun(),editing=action==='rename';
    const template=action==='newGun'?defaultData.weapons[0]:w;
    if(!editing&&data.weapons.length>=128)return toast('武器库最多 128 把');
    modal(editing?'重命名':action==='copy'?'复制武器':'新增武器',nameBox(editing?w.name:action==='copy'?(w.name.slice(0,20)+' 副本'):'')+
        (!editing?'<small>创建后前往「游戏分配」绑定测试场快捷键。</small>':''),()=>{
        const name=getName();
        if(data.weapons.some(x=>x.name===name&&(!editing||x!==w)))throw Error('名称已存在');
        change(()=>{
            if(editing)w.name=name;
            else{
                selected=uid('w');
                data.weapons.push({...clone(template),id:selected,name});
                tab='base';page='gun';
            }
        });
    });
}
function addMod(key='',value=0){
    const row=document.createElement('div');
    row.className='changes';
    const taken=Array.from($('mods').querySelectorAll('select')).map(e=>e.value);
    if(taken.length>=keys.length)return;
    row.innerHTML=`<select aria-label="属性">${options(Object.fromEntries(keys.map(k=>[k,fields[k][0]])),key||keys.find(k=>!taken.includes(k)))}</select>
    <input type="number" aria-label="修正百分比" min="-95" max="300" step="any" value="${value}" required>
    ${btn('drop','×','','danger')}`;
    $('mods').append(row);
}
function partForm(part,copy=false){
    const editing=part&&!copy;
    if(!editing&&data.parts.length>=256)return toast('配件库最多 256 个');
    modal(editing?'编辑配件':'新增配件',nameBox(copy?part.name.slice(0,20)+' 副本':part?.name||'')+
    `<label>安装槽位<select id="partSlot" ${editing?'disabled':''}>${options(slots,part?.slot||'muzzle')}</select></label>
    <label>配件模型<select id="partVisual"></select></label>
    <div class="line"><h3>属性修正（%）</h3>${btn('addMod','添加属性','plus','link')}</div>
    <div id="mods"></div><p class="muted">输入 -15 表示减少 15%，输入 10 表示增加 10%。</p>`,()=>{
        const mods={};
        for(const row of $('mods').children){
            const k=row.querySelector('select').value;
            if(Object.hasOwn(mods,k))throw Error('同一属性只能添加一次');
            mods[k]=row.querySelector('input').valueAsNumber;
        }
        const p={id:editing?part.id:uid('p'),name:getName(),slot:$('partSlot').value,visual:$('partVisual').value,mods};
        if(data.weapons.some(w=>w.equipped.includes(p.id)&&!fits(w,p)))throw Error('请先从其他枪型上卸下此配件');
        if(data.parts.some(x=>x.name===p.name&&x.id!==p.id)) throw Error('名称已存在');
        change(()=>editing?Object.assign(part,p):data.parts.push(p));
    });
    const showVisuals=()=>{
        const choices=Object.entries(visuals).filter(([,v])=>v[0]===$('partSlot').value);
        $('partVisual').innerHTML=options({'':'仅修改数值',...Object.fromEntries(choices.map(([k,v])=>[k,v[1]]))},part?.visual||'');
    };
    $('partSlot').onchange=showVisuals;
    showVisuals();
    if(part)Object.entries(part.mods).forEach(([k,v])=>addMod(k,v));else addMod('kick',-10);
}
function loadDraft(d){
    validate(d);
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
        toast('配置已保存。在测试场按 F6 应用，正式对局下一局生效。');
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
        case 'page':page=id;render();break;
        case 'kit':page='gun';tab='kit';render();break;
        case 'select':selected=id;page='gun';render();break;
        case 'undo':travel(past,future);break;
        case 'redo':travel(future,past);break;
        case 'newGun':case 'rename':case 'copy':weaponForm(a);break;
        case 'remove':{
            if(data.weapons.length===1)return toast('请保留至少一把武器');
            const other=data.weapons.find(x=>x!==w);
            modal('删除武器',`<p>删除「${esc(w.name)}」？它的游戏分配会转给「${esc(other.name)}」。</p>`,()=>change(()=>{
                const rebind=v=>v===w.id?other.id:v;
                data.range=data.range.map(rebind);data.match=rebind(data.match);data.bot=rebind(data.bot);
                data.weapons=data.weapons.filter(x=>x!==w);selected=other.id;
            }),'删除');break;
        }
        case 'newPart':partForm();break;
        case 'editPart':partForm(p);break;
        case 'copyPart':partForm(p,true);break;
        case 'removePart':modal('删除配件',`<p>从配件库和全部武器上移除「${esc(p.name)}」？</p>`,()=>change(()=>{
            data.parts=data.parts.filter(x=>x!==p);
            data.weapons.forEach(g=>g.equipped=g.equipped.filter(k=>k!==id));
        }),'删除');break;
        case 'drop':el.closest('.changes').remove();break;
        case 'addMod':addMod();break;
        case 'cancel':$('modal').close();break;
        case 'export':download();break;
        case 'import':$('upload').click();break;
        case 'restore':loadDraft(await api('history/'+id));break;
        case 'default':loadDraft(defaultData);break;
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
        if(file.size>1048576)throw Error('文件不能超过 1 MB');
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
    if(!k&&el.id!=='maxHealth')return;
    if(!el.dataset.changed){checkpoint();el.dataset.changed='1'}
    const v=el.valueAsNumber;
    if(el.id==='maxHealth'){data.maxHealth=Number.isFinite(v)?v:null;status();return}
    gun().base[k]=Number.isFinite(v)?v:null;
    const bar=$('bar-'+k);
    if(el===bar)$('num-'+k).value=v;
    else if(Number.isFinite(v))bar.value=v;
    bar.style.setProperty('--pct',100*(bar.value-fields[k][2])/(fields[k][3]-fields[k][2])+'%');
    status();
    redraw();
};
$('view').onchange=e=>{
    const el=e.target,{key,slot,bind}=el.dataset;
    if(el.id==='meters'){el.value=range.meters.toFixed(1);return}
    if(el.id==='maxHealth'){delete el.dataset.changed;return}
    if(el.id==='zone'){range.head=el.selectedIndex===1;redraw();return}
    if(el.id==='compareTo'){compareId=el.value;redraw();return}
    if(el.id==='family'){
        const w=gun(),model=el.value;
        const keep=w.equipped.filter(id=>fits({model},find(data.parts,id)));
        const apply=()=>change(()=>{w.model=model;w.equipped=keep});
        if(keep.length===w.equipped.length)apply();
        else {
            el.value=w.model;
            modal('切换枪型','<p>将卸下 SKS 专属配件，保留通用配件和基础属性。</p>',apply);
        }
        return;
    }
    if(key)delete el.dataset.changed;
    if(slot)change(()=>{
        const w=gun();w.equipped=w.equipped.filter(id=>find(data.parts,id).slot!==slot);
        if(el.value)w.equipped.push(el.value);
    });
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
    const loaded=await api('data');
    defaultData=validate(await api('default'));
    data=validate(loaded.data);revision=loaded.revision;historyList=loaded.history;
    saved=json(data);selected=data.range[0];render();notice(loaded.warning);
}catch(e){$('view').textContent='无法读取本机配置。请重新启动 Studio.bat。';notice(e.message)}
