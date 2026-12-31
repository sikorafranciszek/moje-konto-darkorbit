// A movie drawn by the graphics card, like the space in the game: node make_3d_swf.js <file> <things to draw in each frame> [lose]. Reports each
// frame, and each click with its place. With lose it throws its 3D away a few times a second and gets a new one, so the drawing queue is really deleted.
const fs=require('fs'),u30=n=>{const o=[];do{let b=n&127;n>>>=7;o.push(n?b|128:b)}while(n);return o};
const S=[],str=s=>{let i=S.indexOf(s);if(i<0)i=S.push(s)-1;return i+1},N=[],ns=s=>{let i=N.indexOf(s);if(i<0)i=N.push(s)-1;return i+1};
const M=[],q=(name,space='')=>{const k=[7,ns(space),str(name)].join();let i=M.indexOf(k);if(i<0)i=M.push(k)-1;return u30(i+1)};ns('');
const index=()=>{let i=M.indexOf('27,1');if(i<0)i=M.push('27,1')-1;return u30(i+1)}; // [ ] of the public ones
const text=s=>[0x2C,...u30(str(s))],get=n=>[0x66,...q(n)],call=(n,c)=>[0x4F,...q(n),c],s24=n=>[n&255,n>>8&255,n>>16&255],stage3D=[0xD0,...get('stage'),...get('stage3Ds'),0x24,0,0x66,...index()];
const main=q('Main'),sprite=q('Sprite','flash.display'),object=q('Object'),K=+process.argv[3]||20;
const draw=[0x09,0xD3,0x24,0,0x24,0,0x24,1,...call('clear',3),0xC3,2],loop=[0x25,...u30(K),0x73,0xD6,...draw,0xD2,0x24,0,0x17,...s24(-(draw.length+7))];
const lose=process.argv[4]?[0x5D,...q('getTimer','flash.utils'),0x46,...q('getTimer','flash.utils'),0,0x25,...u30(255),0xA8,0x24,8,0x18,...s24([0xD3,...call('dispose',0)].length),0xD3,...call('dispose',0)]:[];
const inner=[...loop,0xD3,...call('present',0),0x5D,...q('fscommand','flash.system'),...text('f'),...text('1'),0x4F,...q('fscommand','flash.system'),2,...lose];
const bodies=[
 [0,2,1,[0xD0,0x30,0x65,0,0x60,...sprite,0x30,0x60,...sprite,0x58,0,0x1D,0x68,...main,0x47]],
 [1,1,1,[0xD0,0x30,0x47]],
 [2,4,1,[0xD0,0x30,0xD0,0x49,0,0xD0,...get('stage'),0x24,60,0x61,...q('frameRate'),...stage3D,...text('context3DCreate'),0xD0,...get('onContext'),...call('addEventListener',2),0xD0,...get('stage'),...text('mouseDown'),0xD0,...get('onClick'),...call('addEventListener',2),...stage3D,...call('requestContext3D',0),0x47]],
 [3,5,2,[0xD0,0x30,0xD1,...get('target'),...get('context3D'),0x25,...u30(400),0x25,...u30(300),0x24,0,0x26,...call('configureBackBuffer',4),0xD0,...text('enterFrame'),0xD0,...get('onFrame'),...call('addEventListener',2),0x47]],
 [4,5,4,[0xD0,0x30,...stage3D,...get('context3D'),0x80,...object,0xD7,0xD3,0x12,...s24(inner.length),...inner,0x47]],
 [5,5,2,[0xD0,0x30,0x5D,...q('fscommand','flash.system'),...text('c'),0xD1,...get('stageX'),...text(' '),0xA0,0xD1,...get('stageY'),0xA0,0x4F,...q('fscommand','flash.system'),2,0x47]]];
const body=([m,stack,locals,code])=>[m,stack,locals,1,12,...u30(code.length),...code,0,0],onContext=q('onContext'),onFrame=q('onFrame'),onClick=q('onClick');
const list=(a,f)=>[...u30(a.length+1),...a.flatMap(f)],method=p=>[p,0,...(p?[0]:[]),0,0];
const spaces=N.map(s=>str(s)),tail=[6,...method(0),...method(0),...method(0),...method(1),...method(1),...method(1),0,1,...main,...sprite,0,0,2,3,...onContext,1,0,3,...onFrame,1,0,4,...onClick,1,0,5,1,0,1,0,1,...main,4,0,0,6,...bodies.flatMap(body)];
const abc=[16,0,46,0,0,0,0,...list(S,s=>[...u30(s.length),...Buffer.from(s)]),...list(spaces,s=>[0x16,...u30(s)]),2,1,1,...list(M,m=>{const[k,...r]=m.split(',').map(Number);return[k,...r.flatMap(u30)]}),...tail];
const tag=(id,b)=>{const h=Buffer.alloc(6);h.writeUInt16LE(id<<6|63);h.writeUInt32LE(b.length,2);return Buffer.concat([h,Buffer.from(b)])};
const out=Buffer.concat([Buffer.from([0,0,60,1,0]),tag(69,[8,0,0,0]),tag(82,[1,0,0,0,0,...abc]),tag(76,[1,0,0,0,...Buffer.from('Main\0')]),tag(1,[]),tag(0,[])]),h=Buffer.alloc(8);h.write('FWS');h[3]=30;h.writeUInt32LE(8+out.length,4);
fs.writeFileSync(process.argv[2],Buffer.concat([h,out]));
