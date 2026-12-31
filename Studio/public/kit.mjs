import {platform,advanced} from './model.mjs';

const layout={
    m249:{file:'m249',view:'0 -16 900 292',muzzle:[826,111],sight:[340,65],grip:[540,145],rear:[269,155,17]},
    awm:{file:'awm',view:'0 -16 900 292',muzzle:[826,108],sight:[348,74],grip:[498,145],rear:[216,150,17]},
    standard:{file:'rifle',view:'-4 -30 813 315',muzzle:[738,92],sight:[312,54],grip:[523,126],rear:[291,147,17],stock:[13,65,1],mag:133},
    heavy:{file:'heavy',view:'20 0 805 347',muzzle:[743,121],sight:[301,86],grip:[480,151],rear:[211,156,20],stock:[34,105,.92],mag:145},
    sks:{file:'sks',view:'-4 -34 1000 342',muzzle:[859,76],sight:[339,54],grip:[545,113],rear:[232,129,24],stock:[15,80,1.05],mag:116}
};
const templates=new Map();
export async function loadProfiles(){
    await Promise.all(Object.values(layout).map(p=>p.file).concat('sks-advanced').map(async file=>{
        const r=await fetch('/'+file+'.svg');
        if(!r.ok)throw Error('无法读取枪身 '+file);
        const svg=new DOMParser().parseFromString(await r.text(),'image/svg+xml').documentElement;
        if(svg.localName!=='svg')throw Error('枪身图格式错误 '+file);
        templates.set(file,svg);
    }));
}
const repeat=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('');
const attachments={
    Flash:'<rect x="-4" y="-12" width="51" height="24" rx="4"/><path d="M5-12v24m6-24v24M18-6h22M18 0h22M18 6h22" stroke-width="3.5"/>',
    Suppressor:'<rect x="-4" y="-13" width="98" height="26" rx="5"/><path d="M1-14h14v28H1zM23-12v24M30-12v24M37-12v24M87-12v24" stroke-width="3"/>',
    Brake:'<rect x="-4" y="-13" width="48" height="26" rx="2"/><path d="M2-12v24m9-21v18m11-18v18m11-18v18" stroke-width="6"/>',
    Vertical:'<path d="M-28 0h56v10l-10 5v66l-5 4h-26l-5-4V15l-10-5z"/>'+repeat(10,i=>`<path d="M-18 ${20+i*6}h36"/>`),
    Rubber:'<rect x="-18" y="1" width="36" height="58" rx="6" fill="#252e38"/>'+repeat(7,i=>`<path d="M-15 ${9+i*7}h30" stroke="#56606c"/>`),
    Dot:'<path d="M-40 0v-10h80V0zM-30-10l6-27h38l16 27z"/><path d="M-18-33h27l10 16h-40z" fill="#a699fe"/><rect x="-10" y="-22" width="20" height="12" rx="4"/>',
    Zoom37:`<path d="M-54 0v-35h15V0zM16 0v-35h15V0zM-108-54h44l17 8h77l35-12h37v44H65L30-24h-77l-17 7h-44z"/>
        <path d="M-111-56h12v40h-12zM65-58h9v44h-9zM96-59h12v46H96zM-28-46v-15h27v15z"/>
        <circle cx="-14" cy="-35" r="15"/><circle cx="-14" cy="-35" r="10"/>
        <path d="M-94-53v35" stroke="#cc9159" stroke-width="3"/>${repeat(6,i=>`<path d="M${-88+i*4}-53v34"/>`)}`,
    Tactical:`<g fill="#b9a487" stroke="#625542"><path d="M10 84l112-37 5 8L11 93zM9 2h133l13 8v33l-24 7H39l-17 37H8z"/>
        <path d="M22 13h53M22 21h53M22 29h53M22 37h53M90 23h42" stroke-width="3"/>
        <rect x="1" y="0" width="12" height="94" rx="4" fill="#292b30"/></g>`,
    Light:'<path d="M5 0h130l12 9v26H68L14 84H5zm13 39v25l27-25z" fill-rule="evenodd"/><rect width="11" height="88" rx="3" fill="#202633"/>'
};
export function profile(w,parts){
    const type=platform(w),pos=layout[type];
    const file=advanced(w,parts)?'sks-advanced':pos.file;
    const svg=templates.get(file).cloneNode(true);
    const node=id=>svg.querySelector('#'+id);
    svg.setAttribute('viewBox',pos.view);
    svg.removeAttribute('width');
    svg.removeAttribute('height');
    svg.dataset.frame=file;
    const chosen=Object.fromEntries(parts.map(p=>[p.slot,p.visual||p.preview]));
    function add(kind,[x,y],transform=''){
        if(!Object.hasOwn(attachments,kind))return;
        const layer=document.createElementNS(svg.namespaceURI,'g');
        layer.dataset.part=kind;
        layer.setAttribute('transform',`translate(${x} ${y}) ${transform}`);
        layer.setAttribute('fill','url(#metal)');
        layer.setAttribute('stroke','#1e2530');
        layer.setAttribute('stroke-width','2.4');
        layer.setAttribute('stroke-linejoin','round');
        layer.innerHTML=attachments[kind];
        svg.appendChild(layer);
    }
    if(chosen.optic==='Scope8')chosen.optic='Zoom37';
    if(type==='m249'&&chosen.mag==='BoxMag'){
        node('belt').remove();
        node('magazine').setAttribute('d','M364 145h57l-5 74h-59z');
        node('magazine').setAttribute('fill','#353f48');
    }
    const dx=chosen.barrel==='Long'?60:chosen.barrel==='Short'?-36:0;
    if(dx){
        if(type==='sks'){
            const scale=1+dx/(859-620);
            node('sks-barrel').setAttribute('transform',`translate(620) scale(${scale} 1) translate(-620)`);
            node('front-base').setAttribute('transform',`translate(${dx})`);
            node('front-sight').setAttribute('transform',`translate(${dx})`);
        }else{
            node('barrel').setAttribute('transform',`translate(${dx})`);
            if(type==='heavy')node('front-sight').setAttribute('transform',`translate(${dx})`);
        }
    }
    const baseLabel=svg.getAttribute('aria-label').replace(' · 原厂机瞄','').replace('与机瞄','');
    if(chosen.optic){
        node('rear-sight').remove();
        node('front-sight').remove();
        add(chosen.optic,pos.sight);
    }
    const sight=parts.some(p=>p.id==='optic-8x')?'8 倍瞄准镜':chosen.optic==='Dot'?'红点瞄具':chosen.optic==='Zoom37'?'3–7 倍光学瞄准镜':'机械瞄具';
    svg.setAttribute('aria-label',baseLabel+' · '+sight);
    svg.querySelector('title').textContent=svg.getAttribute('aria-label');
    if(chosen.stock){
        node('buttstock').remove();
        add(chosen.stock,pos.stock,`scale(${pos.stock[2]})`);
    }
    if(chosen.mag==='Extended')node('magazine').setAttribute('transform',`translate(0 ${pos.mag}) scale(1 1.28) translate(0 ${-pos.mag})`);
    add(chosen.grip,pos.grip);
    add(chosen.rearGrip,pos.rear,`rotate(${pos.rear[2]})`);
    if(chosen.muzzle==='Suppressor'){
        const [x,y,width,height]=pos.view.split(' ').map(Number);
        const span=Math.max(width,pos.muzzle[0]+dx+108-x);
        svg.setAttribute('viewBox',[x,y,span,height].join(' '));
    }
    add(chosen.muzzle,[pos.muzzle[0]+dx,pos.muzzle[1]]);
    const stations = {patchTop:[-28,-49],patchLeft:[-60,-35],patchRight:[-60,-21],railLeft:[5,-35],railRight:[5,-21]};
    const styles = {xtm:['#535f6e',5],kac:['#77684c',8],bcm:['#344542',3],railscales:['#292d37',11]};
    for(const part of parts){
        const offset = stations[part.slot];
        const style = styles[part.id.split('-')[1]];
        if(!offset || !style)continue;
        const x = pos.grip[0]+offset[0], y = pos.grip[1]+offset[1];
        const patch=document.createElementNS(svg.namespaceURI,'g');
        patch.dataset.part=part.id;
        patch.setAttribute('transform',`translate(${x} ${y})`);
        patch.innerHTML=`<rect width="59" height="12" rx="3" fill="${style[0]}" stroke="#161e2b" stroke-width="2"/>`
            +repeat(style[1],i=>`<path d="M${4+i*52/style[1]} 3l3 6" stroke="#b6b7ad" stroke-width="2"/>`);
        svg.appendChild(patch);
    }
    return svg.outerHTML;
}
