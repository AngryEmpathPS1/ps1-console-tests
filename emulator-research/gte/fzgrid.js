// any program of the fuzz host (hwtests/fuzz-all): its cases out of the .exe, its two times (cold, warm) out of a log, both against gtetime.js.  node fzgrid.js <name>=<exe> ... [-v]
const fs=require('fs'),E=require('./engine.js'),{run}=require('./gtetime.js'),GB=require('./gblocks.js'),item=(...a)=>GB.item(...a),{casesOf,BASE}=require('./gwait.js');
const T=(d,a)=>({k:'io',t2:1,dst:d,b64:0x1F801120>>>6,src:[17,d],a}),N=(a)=>({k:'nop',a});
function prog(w){const P=[T(30,401),{k:'nop',src:[28],w:31,a:402,jmp:1},N(403)];let pc=0,to=-1;const g={};for(let n=0;n<4000&&pc<=w.length+1;n++){if(pc===w.length){P.push({k:'nop',src:[31],a:800+pc,jmp:1});P.push(N(801+pc));break}
  const x=w[pc]>>>0,it=item(x,pc,BASE);it.a=800+pc;const op=x>>>26,here=to;to=-1;const rs=(x>>>21)&31,rt=(x>>>16)&31;if((op===13||op===9)&&(rs===0||g[rs]!==undefined))g[rt]=(rs?g[rs]:0)+((x<<16)>>16);const eq=rs===rt||(g[rs]!==undefined&&rt===0&&g[rs]===0);if((op===5&&!eq)||(op===4&&eq)){to=pc+1+((x<<16)>>16);it.jmp=1}P.push(it);pc=here>=0?here:pc+1}
 P.push(T(26,404),N(405),{k:'nop',src:[26,30],a:406},N(407));return P}
module.exports={prog,casesOf};
