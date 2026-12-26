// pair-dep / pair-ext / pair-cdep: every pair with a GTE instruction, against gtetime.js
const E=require('./engine.js'),{run}=require('./gtetime.js');
const T2=(d)=>({k:'io',t2:1,dst:d,b64:'T',src:[18,d]}),N={k:'nop'};
const st=(b,r)=>({k:'st',blk:b>>10,b64:b>>6,src:[16,r]}),ld=(b,r)=>({k:'ram',b64:b>>6,dst:r,src:[16,r]});
const GC=(n,s=[16,0])=>({k:'nop',gte:n,gw:1,src:s});
const dep=(k)=>[N,{k:'nop',src:[12,12],w:13},ld(0x80,12),{k:'io',b64:'I',dst:12,src:[18,12]},{k:'spu',b64:'S',dst:12,src:[18,12]},{k:'spad',dst:12,src:[17,12]},st(0x40,12),{k:'mul',src:[8,9],lat:7},
 {k:'spad',gw:1,src:[12],w:12,cr:1},{k:'spad',src:[12],cw:1},GC(8,[16,0]),GC(15,[16,24]),{...ld(0x80,9),dst:0,c2:1},{...st(0x40,25),gw:1},{k:'nop',src:[8,0],br:1,jmp:1},{k:'spad',src:[12],w:12}][k];
const st2=(b)=>st(b,8),ext=(k,r)=>[N,ld(0x82,r),ld(0x83,r),st2(0x42),ld(0x81,r),ld(0x81,r),st2(0x41),st2(0x41),{k:'mul',src:[8,9],lat:37},{k:'mf',w:13,src:[]},{k:'mt',src:[8]},{k:'spad',gw:1,src:[12],src2:[2],w:12,cr:1},{k:'spad',src:[8],cw:1},{k:'spad',src:[8],cw:1},{k:'mt',src:[8]},{k:'spad',dst:r,src:[17,r]}][k];
const reps=(P,n)=>{for(let i=0;i<n;i++)P.push(N)};
module.exports={dep,ext,T2,N,GC,ld,st};
