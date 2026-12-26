'use strict';
// a flat or shaded triangle as rows made one after another and a writer behind them. walk rows from cost.js.
const C=require('./cost.js');
// rows: [{p: units to make (pairs walked+drawn), x0, x1}] ; core x
function rowsOf(g){const w=C.walk(g.pts),o=[];let prev=w.core;w.parts.forEach((part,i)=>{if(i&&w.split)prev=w.core;for(const r of part){if(!r){o.push(null);continue}o.push({from:prev,l:r[0],r:r[1],core:w.core});prev=r[0]}});return o}
function sim(g,q,px){ // times from the set-up's end
  let t=q.c,free=-99;const done=[];let last=0;const R=g.R??=rowsOf(g);let first=true;
  for(const r of R){ if(!r){t+=q.e;continue}
    const a=px?(r.r+1-r.from):(((r.r+1-r.core)>>1)-((r.from-r.core)>>1)); const u=px?1:2;
    if(!first)t+=q.o; first=false;
    // blocks of 32 pixels counted from the row's first drawn pixel
    const n=r.r-r.l+1, walk=a-(px?n:0); const pre=px?walk:Math.max(0,a-((n+1)>>1));
    let k=0; const t0=t+pre;
    // buffer: the row cannot start being made while the writer still owes more than q.Q rows' writes
    for(let b=0;b<n;b+=32){const m=Math.min(32,n-b),end=(b+m>=n);let ask=end?t+a:t0+(b+m)/u; if(ask<free-q.Q){const d=free-q.Q-ask;t+=d;ask+=d}
      const st=Math.max(ask,free);free=st+(end?q.w:q.m)+(q.v===0?m/4:q.v===4?Math.max(1,m>>1)/2:q.v===1?Math.max(0.5,m/4):q.v===2?((m+1)>>1)/2:(((r.l+b+m-1-r.core)>>1)-((r.l+b-r.core)>>1)+1)/2);}
    t+=a; }
  return Math.max(free-2,t);
}
module.exports={sim,rowsOf};
if(require.main===module){const L=C.rows(C.NEW).filter(r=>r.g&&r.g.fam==='tri');const S=a=>Math.sqrt(a.reduce((x,y)=>x+y*y,0)/a.length);
 for(const [kind,px,FIT] of [['flat',0,[3,4,5]],['gour',1,[2,3,6]]]){const A=L.filter(r=>r.g.kind===kind&&r.fast<2152),f=A.filter(r=>FIT.includes(r.n)),h=A.filter(r=>!FIT.includes(r.n));
 for(const v of [1,4]){let best=null;for(const c of [7,7.5,8,8.5,9,9.5,10,10.5,11])for(const w of [3.75,4])for(const m of [0,1])for(const e of [0.3,0.5,0.75,1])for(const o of [2])for(const Q of [8,12,16,20,24,28,32,40]){const q={c,w,m,e,o,Q,v};const s=S(f.map(r=>sim(r.g,q,px)-(r.fast-r.s28)));if(!best||s<best.s)best={s,q}}
 const E=h.map(r=>sim(r.g,best.q,px)-(r.fast-r.s28)),n=x=>E.filter(e=>Math.abs(e)<=x).length;console.log(kind,'v'+v,'fit',f.length,best.s.toFixed(2),JSON.stringify(best.q),'held',h.length,S(E).toFixed(2),'1:',n(1.01),'2:',n(2.01),'5:',n(5));
 console.log('  ',h.map((r,i)=>[E[i],r]).sort((a,b)=>Math.abs(b[0])-Math.abs(a[0])).slice(0,12).map(x=>x[1].n+':'+x[1].l+' '+(x[1].fast-x[1].s28)+' '+x[0].toFixed(1)).join(' | '))}}}
