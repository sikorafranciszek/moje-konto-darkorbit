// A movie that sets 60 frames a second when it starts, like the game, and reports each frame: node make_as3_swf.js <file> [clock readings in each frame]
const u30=n=>{const o=[];do{let b=n&127;n>>>=7;o.push(n?b|128:b)}while(n);return o},str=s=>[...u30(s.length),...Buffer.from(s)],list=(a,f)=>[...u30(a.length+1),...a.flatMap(f)];
const S=['','Main','flash.display','Sprite','stage','frameRate','addEventListener','enterFrame','flash.system','fscommand','f','onFrame','flash.utils','getTimer'],N=[1,3,9,13],M=[[1,2],[2,4],[1,5],[1,6],[1,7],[3,10],[1,12],[4,14]],R=+process.argv[3]||0;
const method=p=>[p,0,...(p?[0]:[]),0,0],body=(m,stack,locals,code)=>[m,stack,locals,1,12,...u30(code.length),...code,0,0];
const abc=[16,0,46,0, 0,0,0, ...list(S,str), ...list(N,s=>[0x16,s]), 0, ...list(M,([n,s])=>[7,n,s]),
 4,...method(0),...method(0),...method(0),...method(1), 0,
 1, 1,2,0,0,2,1,7,1,0,3, 1,0,
 1, 0,1,1,4,1,0,
 4, ...body(0,2,1,[0xD0,0x30,0x65,0,0x60,2,0x30,0x60,2,0x58,0,0x1D,0x68,1,0x47]), ...body(1,1,1,[0xD0,0x30,0x47]),
 ...body(2,4,1,[0xD0,0x30,0xD0,0x49,0,0xD0,0x66,3,0x24,60,0x61,4,0xD0,0x2C,8,0xD0,0x66,7,0x4F,5,2,0x47]), ...body(3,4,3,[0xD0,0x30,...(R?[0x25,...u30(R),0x73,0xD6,0x10,8,0,0,0x09,0x5D,8,0x4F,8,0,0xC3,2,0xD2,0x24,0,0x17,...[-15&255,255,255]]:[]),0x5D,6,0x2C,11,0x2C,1,0x4F,6,2,0x47])];
const tag=(id,b)=>{const h=Buffer.alloc(6);h.writeUInt16LE(id<<6|63);h.writeUInt32LE(b.length,2);return Buffer.concat([h,Buffer.from(b)])};
const out=Buffer.concat([Buffer.from([0,0,60,1,0]),tag(69,[8,0,0,0]),tag(82,[1,0,0,0,0,...abc]),tag(76,[1,0,0,0,...Buffer.from('Main\0')]),tag(1,[]),tag(0,[])]),h=Buffer.alloc(8);h.write('FWS');h[3]=10;h.writeUInt32LE(8+out.length,4);
require('fs').writeFileSync(process.argv[2],Buffer.concat([h,out]));
