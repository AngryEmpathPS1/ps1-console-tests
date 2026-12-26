// The GTE's 22 commands written from the page's text (its first draft: psx-spx's text), with no code of any emulator. BigInt for the 44-bit sums.
const s16=(v)=>v<<16>>16, s32=(b)=>Number(BigInt.asIntN(32,b));
const UNR=[];for(let i=0;i<=256;i++)UNR.push(Math.max(0,Math.floor((0x40000/(i+0x100)+1)/2)-0x101));
// rules that can be switched off, to see what each is worth: OFF.x = 1
const OFF={};
class G{constructor(){this.d=new Int32Array(32);this.c=new Int32Array(32);this.F=0;this.x={}}
 wc(n,v){if([4,12,20,26,27,29,30].includes(n))v=OFF.sext||OFF.sexta||(OFF.hsext&&n===26)?v&0xffff:s16(v);if(n===31&&!OFF.flagw){v&=0x7ffff000;if(v&0x7f87e000)v|=0x80000000}this.c[n]=v}
 wd(n,v){const d=this.d;switch(n){case 1:case 3:case 5:case 8:case 9:case 10:case 11:d[n]=OFF.sexta?v&0xffff:s16(v);break;case 7:case 16:case 17:case 18:case 19:d[n]=v&0xffff;break;
  case 15:if(!OFF.sxyp){d[12]=d[13];d[13]=d[14]}d[14]=v;break;case 28:if(OFF.irgb)break;d[9]=(v&31)<<7;d[10]=(v>>5&31)<<7;d[11]=(v>>10&31)<<7;break;case 29:if(OFF.orgb)this.wd(28,v);break;case 31:break;case 30:d[30]=v;break;default:d[n]=v}}
 rd(n){const d=this.d;if(n===15)return d[14];if(n===28||n===29){const q=(i)=>OFF.orsat?d[i]>>7&31:Math.max(0,Math.min(31,d[i]>>7));return q(9)|q(10)<<5|q(11)<<10}if(n===31){let v=d[30];if(v<0&&!OFF.lzc)v=~v;return Math.clz32(v)}return d[n]}
 rc(n){return this.c[n]}
 fl(b){this.F|=(1<<b)}
 // 44-bit running sum of terms for MAC i; returns the wrapped sum
 sum(i,t){let a=0n;const M=1n<<43n;if(OFF.step)t=[t.reduce((x,y)=>x+y,0n)];if(OFF.rev&&t.length===3)t=[t[0],t[2],t[1]];for(const x of t){a+=x;if(a>=M)this.fl(31-i);if(a<-M)this.fl(28-i);a=BigInt.asIntN(44,a)}return a}
 mac(i,a,sf){this.d[24+i]=s32(sf?a>>12n:a);return this.d[24+i]}
 ir(i,v,lm){const lo=lm?0:-32768;let r=v;if(v<lo)r=lo;if(v>32767)r=32767;if(r!==v)this.fl(25-i);this.d[8+i]=r}
 ir0(v){let r=v<0?0:v>4096?4096:v;if(r!==v)this.fl(12);this.d[8]=r}
 m0(a){if(OFF.m0){this.d[24]=s32(a);return}if(a>0x7fffffffn)this.fl(16);if(a<-0x80000000n)this.fl(15);this.d[24]=s32(a)}
 otz(v){let r=v<0?0:v>65535?65535:v;if(r!==v)this.fl(18);return r}
 sx(v,b){let r=v<-1024?-1024:v>1023?1023:v;if(r!==v)this.fl(b);return r}
 push(){const d=this.d;const q=(i)=>{const v=d[24+i]>>4;const r=v<0?0:v>255?255:v;if(r!==v)this.fl(22-i);return r};const v=q(1)|q(2)<<8|q(3)<<16|(d[6]&0xff000000);d[20]=d[21];d[21]=d[22];d[22]=v}
 mat(k){const c=this.c,b=k*8;return[s16(c[b]),c[b]>>16,s16(c[b+1]),c[b+1]>>16,s16(c[b+2]),c[b+2]>>16,s16(c[b+3]),c[b+3]>>16,s16(c[b+4])]}
 vec(k){const d=this.d;return k===3?[d[9],d[10],d[11]]:[s16(d[k*2]),d[k*2]>>16,d[k*2+1]]}
 mul(M,v,T,sf,lm){const r=[];for(let i=0;i<3;i++)r.push(this.sum(i+1,[BigInt(T[i])*4096n+BigInt(M[i*3]*v[0]),BigInt(M[i*3+1]*v[1]),BigInt(M[i*3+2]*v[2])]));for(let i=0;i<3;i++)this.ir(i+1,this.mac(i+1,r[i],sf),lm)}
 T3(b){return[this.c[b],this.c[b+1],this.c[b+2]]}
 div(){const H=OFF.hneg?s16(this.c[26]):this.c[26]&0xffff,Z=this.d[19];if(OFF.le&&!H&&!Z)return 0;if(OFF.edge?H<=Z*2&&Z:H<Z*2){if(OFF.unr)return Math.min(0x1ffff,Math.floor((Math.floor(H*0x20000/Z)+1)/2));const z=Math.clz32(Z)-16;let n=H*2**z,dd=Z<<z;const u=UNR[(dd-0x7fc0)>>7]+0x101;dd=(0x2000080-dd*u)>>8;dd=(0x80+dd*u)>>8;return Math.min(0x1ffff,Math.floor((n*dd+0x8000)/65536))}if(!OFF.f17)this.fl(17);return 0x1ffff}
 rtp(k,sf,lm,last){const M=this.mat(0),v=this.vec(k),T=this.T3(5),r=[];for(let i=0;i<3;i++)r.push(this.sum(i+1,[BigInt(T[i])*4096n+BigInt(M[i*3]*v[0]),BigInt(M[i*3+1]*v[1]),BigInt(M[i*3+2]*v[2])]));
  for(let i=0;i<3;i++)this.mac(i+1,r[i],sf);if(OFF.rtlm)lm=0;this.ir(1,this.d[25],lm);this.ir(2,this.d[26],lm);const F=this.F;this.ir(3,this.d[27],lm);const z=OFF.maclit?this.d[27]>>12:s32(r[2]>>12n);if(!OFF.ir3){this.F=F;if(z<-32768||z>32767)this.fl(22)}
  const d=this.d;d[16]=d[17];d[17]=d[18];d[18]=d[19];d[19]=this.otz(z);const q=this.div();
  const X=BigInt(q*d[9])+BigInt(this.c[24]),Y=BigInt(q*d[10])+BigInt(this.c[25]);this.m0(X);const x=this.sx(Number(X>>16n),14);this.m0(Y);const y=this.sx(Number(Y>>16n),13);d[12]=d[13];d[13]=d[14];d[14]=(x&0xffff)|(y<<16);
  if(last||OFF.dq){const Q=BigInt(q*this.c[27])+BigInt(this.c[28]);this.m0(Q);this.ir0(Number(Q>>12n))}}
 // MAC = base + (FC - base) * IR0; b = three bases with 12 fraction bits (44-bit)
 dep(b,sf,lm){const r=[],F=this.T3(21);for(let i=0;i<3;i++)r.push(this.sum(i+1,[BigInt(F[i])*4096n-b[i]]));for(let i=0;i<3;i++)this.ir(i+1,this.mac(i+1,r[i],sf),OFF.deplm?lm:0);const o=[];for(let i=0;i<3;i++)o.push(this.sum(i+1,[BigInt(this.d[9+i]*this.d[8])+b[i]]));for(let i=0;i<3;i++)this.ir(i+1,this.mac(i+1,o[i],sf),lm)}
 rgb(w){return[w&255,w>>8&255,w>>16&255]}
 col(sf,lm,mode){const c=this.rgb(this.d[6]),ir=[this.d[9],this.d[10],this.d[11]];const b=c.map((x,i)=>BigInt(x*ir[i])*16n);if(mode==='d')this.dep(b,sf,lm);else{for(let i=0;i<3;i++)this.mac(i+1,b[i],sf);for(let i=0;i<3;i++)this.ir(i+1,this.d[25+i],lm)}}
 nc(k,sf,lm,mode){this.mul(this.mat(1),this.vec(k),[0,0,0],sf,lm);this.mul(this.mat(2),this.vec(3),this.T3(13),sf,lm);if(mode!=='n')this.col(sf,lm,mode);this.push()}
 run(w){this.F=OFF.keep?this.c[31]&0x7ffff000:0;const f=w&63,sf=w>>19&1,lm=w>>10&1,d=this.d,B=BigInt;switch(f){
  case 1:this.rtp(0,sf,lm,1);break;case 0x30:this.rtp(0,sf,lm,0);this.rtp(1,sf,lm,0);this.rtp(2,sf,lm,1);break;
  case 6:{const X=[12,13,14].map(i=>s16(d[i])),Y=[12,13,14].map(i=>d[i]>>16);this.m0(B(X[0]*Y[1]+X[1]*Y[2]+X[2]*Y[0]-X[0]*Y[2]-X[1]*Y[0]-X[2]*Y[1]));break}
  case 0x0c:{const D=[s16(this.c[0]),s16(this.c[2]),s16(this.c[4])],i=[d[9],d[10],d[11]];const r=[i[2]*D[1]-i[1]*D[2],i[0]*D[2]-i[2]*D[0],i[1]*D[0]-i[0]*D[1]];r.forEach((x,k)=>this.mac(k+1,B(x),sf));for(let k=0;k<3;k++)this.ir(k+1,d[25+k],lm);break}
  case 0x10:this.dep(this.rgb(d[6]).map(x=>B(x)<<16n),sf,lm);this.push();break;
  case 0x11:this.dep([d[9],d[10],d[11]].map(x=>B(x)<<12n),sf,lm);this.push();break;
  case 0x2a:for(let k=0;k<3;k++){if(OFF.code)d[6]=(d[6]&0xffffff)|(d[20]&0xff000000);this.dep(this.rgb(d[20]).map(x=>B(x)<<16n),sf,lm);this.push()}break;
  case 0x12:{const mx=w>>17&3,v=this.vec(w>>15&3),cv=w>>13&3;let M;if(mx<3)M=this.mat(mx);else if(OFF.mx3)M=[0,0,0,0,0,0,0,0,0];else{const R=(d[6]&255)<<4,c=this.c;M=[-R,R,d[8],s16(c[1]),s16(c[1]),s16(c[1]),s16(c[2]),s16(c[2]),s16(c[2])]}
   if(cv!==2||OFF.cv2)this.mul(M,v,cv===0?this.T3(5):cv===1?this.T3(13):cv===2?this.T3(21):[0,0,0],sf,lm);else{const F=this.T3(21),r=[];for(let i=0;i<3;i++){const a=this.sum(i+1,[B(F[i])*4096n+B(M[i*3]*v[0])]);if(!OFF.cv2f)this.ir(i+1,s32(sf?a>>12n:a),0);r.push(this.sum(i+1,[B(M[i*3+1]*v[1]),B(M[i*3+2]*v[2])]))}for(let i=0;i<3;i++)this.ir(i+1,this.mac(i+1,r[i],sf),lm)}break}
  case 0x13:this.nc(0,sf,lm,'d');break;case 0x16:for(let k=0;k<3;k++)this.nc(k,sf,lm,'d');break;
  case 0x1b:this.nc(0,sf,lm,'c');break;case 0x3f:for(let k=0;k<3;k++)this.nc(k,sf,lm,'c');break;
  case 0x1e:this.nc(0,sf,lm,'n');break;case 0x20:for(let k=0;k<3;k++)this.nc(k,sf,lm,'n');break;
  case 0x1c:this.mul(this.mat(2),this.vec(3),this.T3(13),sf,lm);this.col(sf,lm,'c');this.push();break;
  case 0x14:this.mul(this.mat(2),this.vec(3),this.T3(13),sf,lm);this.col(sf,lm,'d');this.push();break;
  case 0x29:this.col(sf,lm,'d');this.push();break;
  case 0x28:{const i=[d[9],d[10],d[11]];i.forEach((x,k)=>this.mac(k+1,B(x*x),sf));for(let k=0;k<3;k++)this.ir(k+1,d[25+k],lm);break}
  case 0x2d:case 0x2e:{const n=f===0x2d?3:4,z=n===3?this.c[29]:this.c[30];let s=0;for(let k=20-n;k<20;k++)s+=d[k];const a=B(z)*B(s);this.m0(a);d[7]=this.otz(Number(a>>12n));break}
  case 0x3d:case 0x3e:{const r=[];for(let k=1;k<4;k++)r.push(this.sum(k,(f===0x3e?[B(d[24+k])<<(sf?12n:0n)]:[]).concat([B(d[8]*d[8+k])])));for(let k=1;k<4;k++)this.mac(k,r[k-1],sf);for(let k=1;k<4;k++)this.ir(k,d[24+k],lm);this.push();break}
  default:this.undef(f,w)}
  let F=this.F;if(OFF.err?F:F&0x7f87e000)F|=0x80000000;this.c[31]=F|0}
 undef(){this.bad=1}}
const hash=(o)=>{let h=2166136261;for(const v of o)for(let b=0;b<32;b+=8)h=Math.imul(h^(v>>>b&255),16777619);return h>>>0};
const FN=[1,6,0xc,0x10,0x11,0x12,0x13,0x14,0x16,0x1b,0x1c,0x1e,0x20,0x28,0x29,0x2a,0x2d,0x2e,0x30,0x3d,0x3e,0x3f];
const EDGE=[0,1,-1,0x7fff,0x8000,0xffff,-32768,0x7fffffff,-2147483648,0x1000,-4096,0x10000];
const UND=[0,2,3,4,5,7,8,9,10,11,13,14,15,0x15,0x17,0x18,0x19,0x1a,0x1d,0x1f,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x2b,0x2c,0x2f,0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x3b,0x3c];
function gen(id,und){let r=Math.imul(0x9E3779B9,id+1)|0;const n=()=>{r^=r<<13;r^=r>>>17;r^=r<<5;return r>>>0};n();n();
 const val=()=>{switch(n()%8){case 0:case 1:case 2:return(n()&0x1fff)-0x1000;case 3:return(n()&0xffff)-0x8000;case 4:return n()|0;case 5:return EDGE[n()%12];case 6:return 0}return n()&0xfff};
 const c=[],d=[];for(let i=0;i<32;i++)c.push(val()|0);for(let i=0;i<32;i++)d.push(val()|0);const fn=und?UND[id>>4]:n()%10?FN[n()%22]:n()%64;let w=(fn|(n()&0xfe400))>>>0;if(!(n()%4))w=(w|(n()&0x1f00000))>>>0;return{c,d,w}}
const load=(g,q)=>{for(let i=0;i<32;i++)g.wc(i,q.c[i]);for(let i=0;i<32;i++)g.wd(i,q.d[i])};
const save=(g)=>{const o=[];for(let i=0;i<32;i++)o.push(g.rd(i));for(let i=0;i<32;i++)o.push(g.rc(i));return o};
module.exports={OFF,G,hash,gen,load,save,FN};
