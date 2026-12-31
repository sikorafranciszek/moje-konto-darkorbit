// Makes mydo.svg, mydo-small.svg and mydo.ico: node icon/make.js <a Chrome or Edge program>. Up to 32 pixels the orbit would only blur the letter, so the small one is without it.
const fs=require('fs'),os=require('os'),path=require('path'),{spawnSync}=require('child_process');
const defs=`<defs><linearGradient id="b" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#243044"/><stop offset="1" stop-color="#0a0e15"/></linearGradient><linearGradient id="m" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffd584"/><stop offset=".55" stop-color="#f0a92e"/><stop offset="1" stop-color="#cc7a12"/></linearGradient><linearGradient id="o" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#2f6d8c"/><stop offset=".6" stop-color="#6fd3ff"/><stop offset="1" stop-color="#d8f4ff"/></linearGradient><radialGradient id="g"><stop offset="0" stop-color="#f0a92e" stop-opacity=".34"/><stop offset="1" stop-color="#f0a92e" stop-opacity="0"/></radialGradient></defs>`;
const svg=(corner,inside)=>`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">${defs}<rect x="6" y="6" width="244" height="244" rx="${corner}" fill="url(#b)"/>${inside}</svg>\n`;
const orbit=(front,color,width)=>`<path transform="translate(128 132) rotate(-22)" d="M-108 0A108 38 0 0 ${front?0:1} 108 0" fill="none" stroke="${color}" stroke-width="${width}" stroke-linecap="round"/>`;
const big=svg(58,`<rect x="8" y="8" width="240" height="240" rx="56" fill="none" stroke="#fff" stroke-opacity=".1" stroke-width="4"/><circle cx="128" cy="132" r="116" fill="url(#g)"/>${orbit(false,'url(#o)',9)}<path d="M50 196V74L128 144L206 74V196L172 168V146L128 185L84 146V168Z" fill="url(#m)" stroke="#0c1119" stroke-width="9" stroke-linejoin="round" paint-order="stroke"/>${orbit(true,'#0c1119',19)}${orbit(true,'url(#o)',10)}<circle cx="228" cy="91.500" r="14" fill="#e6f8ff"/>`);
const small=svg(52,`<path d="M36 206V54L128 136L220 54V206L176 170V148L128 190L80 148V170Z" fill="url(#m)"/>`);
const here=__dirname,SIZES=[16,20,24,32,40,48,64,128,256];
fs.writeFileSync(path.join(here,'mydo.svg'),big);fs.writeFileSync(path.join(here,'mydo-small.svg'),small);
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'icon-')),page=path.join(dir,'p.html');
fs.writeFileSync(page,`<pre id="r"></pre><script>const s=${JSON.stringify([small,big].map(x=>'data:image/svg+xml;base64,'+Buffer.from(x).toString('base64')))};(async()=>{const out={};for(const n of ${JSON.stringify(SIZES)}){const i=new Image();i.src=s[n>32?1:0];await i.decode();const c=document.createElement('canvas');c.width=c.height=n;const x=c.getContext('2d');x.imageSmoothingQuality='high';x.drawImage(i,0,0,n,n);out[n]=n===256?c.toDataURL().split(',')[1]:btoa(String.fromCharCode.apply(null,[]) + Array.from(x.getImageData(0,0,n,n).data,v=>String.fromCharCode(v)).join(''))}document.getElementById('r').textContent='@@'+JSON.stringify(out)+'@@'})()</script>`);
const dom=spawnSync(process.argv[2],['--headless=new','--disable-gpu','--user-data-dir='+path.join(dir,'d'),'--virtual-time-budget=8000','--dump-dom','file:///'+page.replace(/\\/g,'/')],{encoding:'utf8',maxBuffer:1e8}).stdout;
fs.rmSync(dir,{recursive:true,force:true});
const all=JSON.parse(dom.match(/@@(\{.*?\})@@<\/pre>/s)[1]);
const images=SIZES.map(n=>{const d=Buffer.from(all[n],'base64');if(n===256)return d; // As PNG, the others as bitmaps
 const h=Buffer.alloc(40);h.writeUInt32LE(40,0);h.writeInt32LE(n,4);h.writeInt32LE(n*2,8);h.writeUInt16LE(1,12);h.writeUInt16LE(32,14);
 const px=Buffer.alloc(n*n*4);for(let y=0;y<n;y++)for(let x=0;x<n;x++){const f=(y*n+x)*4,t=((n-1-y)*n+x)*4;px[t]=d[f+2];px[t+1]=d[f+1];px[t+2]=d[f];px[t+3]=d[f+3]}
 return Buffer.concat([h,px,Buffer.alloc(Math.ceil(n/32)*4*n)])});
const head=Buffer.alloc(6+16*SIZES.length);head.writeUInt16LE(1,2);head.writeUInt16LE(SIZES.length,4);let at=head.length;
SIZES.forEach((n,i)=>{const o=6+16*i;head[o]=head[o+1]=n&255;head.writeUInt16LE(1,o+4);head.writeUInt16LE(32,o+6);head.writeUInt32LE(images[i].length,o+8);head.writeUInt32LE(at,o+12);at+=images[i].length});
fs.writeFileSync(path.join(here,'mydo.ico'),Buffer.concat([head,...images]));console.log('mydo.ico',at,'bytes');
