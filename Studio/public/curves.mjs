import {damageAt} from './model.mjs';

export function sightLine(range){
    return `<div class="distance">
        <label for="distance">距离</label>
        <input id="distance" min="0" max="90" step="0.1" type="range" value="${range.meters}" style="--pct:${range.meters/90*100}%">
        <input id="meters" type="number" aria-label="距离（米）" min="0" max="90" step="0.1" value="${range.meters.toFixed(1)}"><span>m</span>
        <select aria-label="命中部位" id="zone"><option>身体</option><option ${range.head?'selected':''}>头部</option></select>
    </div>`;
}

export function chart(series,range){
    const left=44,top=14,width=782,height=180;
    const x=m=>left+width*m/90;
    const peak=Math.max(...series.map(s=>damageAt(s,0,range.head)));
    const step=Math.max(1,Math.ceil(peak/4));
    const y=n=>top+height*(1-n/(4*step));
    const ticks=Array.from({length:5},(_,i)=>`<text x="33" y="${y(i*step)+4}" text-anchor="end">${i*step}</text>
        <path d="M${left} ${y(i*step)}h${width}" stroke="#e8e8f1"/>`).join('');
    const meters=[0,15,30,45,60,75,90].map(m=>`<text text-anchor="middle" x="${x(m)}" y="219">${m} m</text>`).join('');
    // v3: three-step retention curve. Legacy: continuous linear falloff.
    const stepped=s=>Object.hasOwn(s,'falloffFirst');
    const curves=series.map((s,i)=>{
        const full=range.head?s.head:s.damage;
        const d=stepped(s)
            ?`M${left} ${y(full*s.retentionNear*.01)} H${x(s.falloffFirst)} V${y(full*s.retentionMid*.01)} H${x(s.falloffSecond)} V${y(full*s.retentionFar*.01)} H${x(90)}`
            :`M${left} ${y(full)} H${x(s.falloffStart)} L${x(s.falloffEnd)} ${y(full*s.retention*.01)} H${x(90)}`;
        return `<path d="${d}"
            fill="none" stroke="var(--series${i})" stroke-width="3" stroke-linejoin="round" ${i?'stroke-dasharray="8 4"':''}/>`;
    }).join('');
    const points=series.map((s,i)=>`<circle cx="${x(range.meters)}" cy="${y(damageAt(s,range.meters,range.head))}" r="${6-i*1.6}" stroke="white" stroke-width="1.6" fill="var(--series${i})"/>`).join('');
    const title=series.some(stepped)?'零到九十米单发伤害阶梯曲线':'零到九十米单发伤害线性曲线';
    return `<svg viewBox="0 0 852 232" role="img" aria-label="${title}">${ticks}${meters}
        <path d="M${x(range.meters)} ${top}v${height}" stroke="#9f9eb7" stroke-dasharray="4 3"/>${curves}${points}</svg>`;
}
