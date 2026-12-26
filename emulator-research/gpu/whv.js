'use strict';
// the laws against gpu-wh, gpu-whv, gpu-whv2, gpu-spr-w1, gpu-rect-cached (none used to find them). Exports rows(text,test,unit) -> [{k,w,h,v,d,e}]
const L=require('./laws.js');const pf=(w)=>w>>1;
const rowN={0:(w)=>L.NEW.rowF(w),1:(w)=>7+pf(w)+3.5*(w>>4),2:(w)=>7+pf(w)+3.5*(w>>4),3:(w)=>L.NEW.rowF(w),6:(w)=>5+((w+15)>>4),4:(w)=>(L.NEW.copy(w,2)-L.NEW.copy(w,1))};
const base=(k,w,h,old)=>{const K=old?L.OLD:L.NEW;return k===0?K.flat(w,h):k===1||k===2?K.semi(w,h):k===3?(old?K.flat(w,h)-1:K.cached(w,h)):k===4?K.copy(w,h):k===6?K.fill(w,h):null};
const slow=(k,w,h,v)=>{if(!(k in rowN))return null;if(k===4)return v*h;const p=k===6?(w+15)>>4:pf(w);return v+(h-1)*Math.max(0,2+p+v-rowN[k](w))};
function rows(t,test,unit){const old=/^100[01]$/.test(unit),o=[];if(test==='gpu-wh'){for(const m of t.matchAll(/^W (\d) (\d+) (\d+) (\d+)/gm)){const [k,w,h,d]=m.slice(1).map(Number);const b=base(k,w,h,old);if(b!==null)o.push({k,w,h,v:0,d,e:d-b})}return o}
 for(const m of t.matchAll(/^V (\d+) (.*)$/gm)){const v=+m[1];for(const x of m[2].matchAll(/(\d+)\.(\d+)\.(\d+):(\d+)/g)){const [k,w,h,d]=x.slice(1).map(Number),b=base(k,w,h,old),s=old?0:slow(k,w,h,v);if(b===null||s===null){o.push({k,w,h,v,d,e:null});continue}o.push({k,w,h,v,d,e:d-b-s})}}return o}
module.exports={rows,slow,base};
if(require.main===module){const E=require('./engine.js');for(const test of ['gpu-wh','gpu-whv','gpu-whv2'])for(const era of [['7501',0],['1001',1]]){const G={};for(const p of E.logs(test,{units:[era[0]]}))for(const r of rows(E.text(p),test,era[0])){if(r.d>=2152)continue;(G[r.k]??=[]).push(r)}
 for(const k in G){const a=G[k].filter(r=>r.e!==null);if(!a.length){console.log(test,era[0],k,'no law',G[k].slice(0,8).map(r=>[r.w,r.h,r.v,r.d].join(',')).join(' '));continue}const n=x=>a.filter(r=>Math.abs(r.e)<=x).length;console.log(test,era[0],k,a.length,'1:',n(1.01),'2.5:',n(2.5),'5:',n(5),a.filter(r=>Math.abs(r.e)>2.5).slice(0,10).map(r=>`${r.w}x${r.h} v${r.v} ${r.d} ${r.e.toFixed(1)}`).join(' | '))}}}
