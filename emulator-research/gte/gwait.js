// the fuzz host's frame for a program without jumps, the registers its programs start with (BASE), and the reader of the case blocks in a built program
const fs=require('fs'),E=require('./engine.js'),{run}=require('./gtetime.js'),GB=require('./gblocks.js'),item=(...a)=>GB.item(...a);
const BASE={16:0x102000,19:0x102000,17:0x1F801000,18:0x1F800000,kseg1:19};
function casesOf(exe){const f=fs.readFileSync(exe),at=f.indexOf(Buffer.from('315a5546','hex')),W=i=>f.readUInt32LE(at+4*i),n=W(1),out=[];let o=5;for(let i=0;i<n;i++){const id=W(o),nc=W(o+2),nv=W(o+3),w=[];for(let k=0;k<nc;k++)w.push(W(o+4+k));o+=4+nc+2*nv;out.push({id,w})}return out}
const T=(d)=>({k:'io',t2:1,dst:d,b64:0x1F801120>>>6,src:[17,d]}),N={k:'nop'};
const prog=(w)=>[T(30),{k:'nop',src:[28],w:31},N,...w.map((x,i)=>{const it=item(x>>>0,i,BASE);delete it.a;return it}),{k:'nop',src:[31]},N,T(26),N,{k:'nop',src:[26,30]},N];
module.exports={casesOf,prog,BASE};
