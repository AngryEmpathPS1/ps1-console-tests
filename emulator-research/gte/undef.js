// the undocumented codes that have a rule on the page and are no documented command: 04h and 3Bh, 2Bh and 2Ch
const E=require('./engine.js'),{G,load,save}=require('./gtem.js');
const EDGE=[0,1,-1,0x7fff,0x8000,0xffff,-32768,0x7fffffff,-2147483648,0x1000,-4096,0x10000];
const mk=(seed)=>{let r=seed|0;const n=()=>{r^=r<<13;r^=r>>>17;r^=r<<5;return r>>>0};const val=()=>{switch(n()%8){case 0:case 1:case 2:return(n()&0x1fff)-0x1000;case 3:return(n()&0xffff)-0x8000;case 4:return n()|0;case 5:return EDGE[n()%12];case 6:return 0}return n()&0xfff};const set=()=>{const c=[],d=[];for(let i=0;i<32;i++)c.push(val()|0);for(let i=0;i<32;i++)d.push(val()|0);return{c,d}};return{n,val,set}};
const lim=(v,a,b)=>v<a?a:v>b?b:v;
// 04h and 3Bh: the end of an RTPS, with the divider's last result and one register S in place of OFX and OFY
function c04(g,div,S){g.F=0;const d=g.d,B=BigInt;const X=B(div*d[9])+B(S),Y=B(div*d[10])+B(S);g.m0(X);const x=g.sx(Number(X>>16n),14);g.m0(Y);const y=g.sx(Number(Y>>16n),13);d[12]=d[13];d[13]=d[14];d[14]=(x&0xffff)|(y<<16);const Q=B(div*g.c[27])+B(g.c[28]);g.m0(Q);g.ir0(Number(Q>>12n));g.c[31]=(g.F&0x7f87e000)?g.F|0x80000000:g.F}
// 2Bh and 2Ch: DPCT's last two passes or its last one, on slots s, s+1 / s+1 of the ring, each on its own colour and back into it; MAC and IR stay as they were unless the slot is RGB2
function c2b(g,f,sf,lm,s){g.F=0;const d=g.d,save0=()=>[9,10,11,25,26,27].map(r=>d[r]),put=(v)=>[9,10,11,25,26,27].forEach((r,i)=>d[r]=v[i]);
 for(const slot of f===0x2b?[s%3,(s+1)%3]:[(s+1)%3]){const keep=save0(),fifo=[d[20],d[21],d[22]];g.dep(g.rgb(d[20+slot]).map(x=>BigInt(x)<<16n),sf,lm);g.push();const r=d[22];d[20]=fifo[0];d[21]=fifo[1];d[22]=fifo[2];d[20+slot]=r;if(slot!==2)put(keep)}
 g.c[31]=(g.F&0x7f87e000)?g.F|0x80000000:g.F}
const same=(o,v)=>{for(let r=0;r<32;r++)if((o[r]>>>0)!==v[r])return 0;return(o[63]>>>0)===v[32]?1:0};
module.exports={mk,c04,c2b,same};
