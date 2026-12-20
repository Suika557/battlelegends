// Profile illustration keyed to the same finish and accessory choices as UE.
export function profile(w,parts){
    const sks=w.model==='sks',has=id=>parts.some(p=>p.visual===id);
    const sand=has('Advanced'),end=has('Long')||!sks?743:683;
    const repeat=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('');
    const use=(href,x,y)=>`<use href="#${href}" x="${x}" y="${y}"/>`;
    return `<svg role="img" aria-label="当前配装侧视图" xmlns="http://www.w3.org/2000/svg" viewBox="0 0 810 302" stroke="#1f2630" stroke-width="2.2" stroke-linejoin="round" fill="url(#blued)">
    <defs>
     <linearGradient id="blued" x2="0" y2="1"><stop stop-color="#171d25"/><stop offset=".28" stop-color="#5a6170"/><stop offset=".49" stop-color="#313745"/><stop offset="1" stop-color="#141a22"/></linearGradient>
     <linearGradient id="sand" x2="0" y2="1"><stop stop-color="#d6c4a5"/><stop offset=".3" stop-color="#b7a284"/><stop offset=".78" stop-color="#b09b7d"/><stop offset="1" stop-color="#786850"/></linearGradient>
     <g id="bolt"><circle r="3.6" fill="#393637"/><path d="m-2 1 4-2" stroke="#c7c0b5" stroke-width="1.1"/></g>
     <g id="slot"><rect width="13" height="5" rx="2" fill="#161e27"/></g>
    </defs>
    <path d="M108 121h151v20H108zM520 114h${end-520}v15H520z"/>
    <path d="M541 98h${end-610}v13H541zM${end-80} 95h22v38h-22z"/>
    ${has('Flash')?`<g transform="translate(${end} 121)"><rect x="-4" y="-11" width="50" height="22" rx="4"/><path d="M6-11v22m5-22v22M17-5h21m-21 6h21m-21 6h21" stroke-width="4"/></g>`:''}
    ${has('Tactical')?`<g fill="url(#sand)" stroke="#635747">
     <path d="M27 184l105-32-4-9-104 31z"/><path d="M18 107h133l13 7v33l-24 7H48l-17 37H17z"/>
     <path d="M57 158l65-2-7 7H64zM97 120h52v17H97z"/><path d="M32 117h53m-53 8h53m-53 8h53m-53 8h53M102 129h42" stroke-width="3"/>
     <rect x="9" y="105" width="12" height="89" rx="4" fill="#292b30"/>${use('bolt',30,164)}</g>`:'<path d="M45 106h124v43H98l-41 39H45z"/><path d="M36 105h13v85H36z"/>'}
    <path d="M207 148h82l-9 29h-49v-7h45l5-18h-74zM245 152q-8 8 3 15" fill="none" stroke-width="5"/>
    <path d="M313 142h60q9 65 55 108l-46 33q-48-47-69-141z"/><path d="M333 159q17 67 54 105m-37-105q16 61 49 95m-34-97q15 52 44 91" fill="none" stroke-width="4"/>
    <path d="M379 278l47-34 6 9-46 34z"/>
    <path d="M204 122V99l12-9h151l14 11h42v24zM238 87h88v6h-88z"/>
    <path d="M339 112l32-9" stroke="#9297a0" stroke-width="5"/><circle cx="373" cy="101" r="6"/>
    ${sks?`<g fill="${sand?'url(#sand)':'url(#blued)'}" stroke="${sand?'#625445':'#202935'}">
      <path d="M192 143l36 3-32 79-44-7zM147 216l50 7-2 7-51-9z"/>
      <path d="M178 116l10-4h366l10 13-7 17-121 3-52 8H178z"/>
      <path d="M408 110V93l4-4h132v23z"/>
      ${repeat(6,i=>use('slot',418+i*21,106))}
      ${[191,208,282,366,515].map(x=>use('bolt',x,127)).join('')}
      <path d="M225 122h31v10h-31zM476 137h16m5 0h16m5 0h16"/>
      </g>`:`<path d="M175 104h214l18-17h178l18 15v44H370l-6 19h-53l-5-14h-69l-35 74-42-7 22-68h-7z"/>
      ${repeat(8,i=>use('slot',413+i*22,99)+use('slot',413+i*22,123))}
      <path d="M206 117h134v16H206zM182 203l19-44" stroke-width="5"/>`}
    <path d="M244 88v-6h118v6zM440 146h84v6h-84z"/>
    ${has('Vertical')?'<path d="M451 152h52v10l-12 6v53h-28v-53l-12-6z"/>'+repeat(9,i=>`<path d="M463 ${172+5*i}h28"/>`):''}
    ${has('Zoom37')?`<path d="M240 49h15v34h-15zM310 49h15v34h-15zM189 27h43l17 9h77l35-12h37v44h-37l-35-10h-77l-17 7h-43z"/>
      <path d="M185 26h12v40h-12zM360 24h9v44h-9zM391 23h12v46h-12zM267 35V21h27v14z"/>
      <circle cx="280" cy="46" r="16"/><circle cx="280" cy="46" r="11"/>
      <path d="M204 28v36" stroke="#d6a45b" stroke-width="3"/>${repeat(7,i=>`<path d="M${209+i*3} 28v36"/>`)}`:'<path d="M268 82V70h51v12zM273 70l-3-19m45 19 3-19" stroke-width="5"/>'}
    </svg>`;
}
