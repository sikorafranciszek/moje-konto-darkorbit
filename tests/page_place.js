// Moves and resizes the window while a page is hidden behind another tab, then checks that the page fills its place: node page_place.js <exe> <tree.ps1> <size.ps1> <folder>
const {spawn,spawnSync}=require('child_process'),fs=require('fs'),path=require('path');const [,,exe,tree,size,out]=process.argv,sleep=ms=>new Promise(r=>setTimeout(r,ms)),port=9351;
let failed=0;fs.rmSync(out,{recursive:true,force:true});fs.mkdirSync(out,{recursive:true});const copy=path.join(out,'t.exe');fs.copyFileSync(exe,copy);
const ps=(f,...a)=>String(spawnSync('powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',f,...a.map(String)]).stdout);
const p=spawn(copy,['--test-game','https://darkorbit-22.bpsecure.com/spacemap/loadingscreen.swf','6000'],{env:{...process.env,WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS:'--remote-debugging-port='+port+' '+(process.env.BROWSER||''),WEBVIEW2_USER_DATA_FOLDER:path.join(out,'data')}});
(async()=>{let bar;for(let n=0;n<60&&!bar;n++){await sleep(300);let l=[];try{l=await(await fetch(`http://127.0.0.1:${port}/json`)).json()}catch{continue}
 for(const t of l){if(t.type!=='page')continue;const ws=new WebSocket(t.webSocketDebuggerUrl);await new Promise(r=>ws.onopen=r);let k=0;const w={};ws.onmessage=e=>{const m=JSON.parse(e.data);if(w[m.id])w[m.id](m)};const run=x=>new Promise(r=>{w[++k]=m=>r(m.result?.result?.value);ws.send(JSON.stringify({id:k,method:'Runtime.evaluate',params:{expression:x}}))});if(await run(`!!document.getElementById('bar')`)){bar=run;break}ws.close()}}
 await sleep(2500);ps(size,p.pid,3);await sleep(6500);const click=async s=>{await bar(`document.querySelector('${s}').click()`);await sleep(1500)};
 const check=what=>{const t=ps(tree,p.pid).split(/\r?\n/);let host=null,bad=[],pages=0;for(const l of t){const m=l.match(/^( *)(.*?) (-?\d+),(-?\d+) (\d+)x(\d+)( hidden)?/);if(!m)continue;if(m[2]==='Chrome_WidgetWin_0')host=m;if(m[2]==='Intermediate D3D Window'&&host&&!host[7]){pages++;if(m[3]!==host[3]||m[4]!==host[4]||+m[5]<+host[5]||+m[6]<+host[6]||+host[5]<100)bad.push(m.slice(3,7)+' instead of '+host.slice(3,7))}}
  const ok=!bad.length&&pages>=2;if(!ok)failed++;console.log((ok?'ok    ':'FAIL  ')+what+(bad.length?': '+bad.join('; '):'')+' ('+pages+' views)')};
 const PAGE='[data-page=internalAuction]',GAME='[data-view=game]',BID='[data-view=auctions]';
 await click(PAGE);await sleep(2500);check('maximized before the login');
 await click(GAME);ps(size,p.pid,3);await sleep(800);await click(PAGE);check('maximized while the game was shown');
 await click(BID);check('own tab');await click(GAME);ps(size,p.pid,9);await sleep(800);await click(PAGE);check('restored while the game was shown');
 ps(size,p.pid,6);await sleep(800);ps(size,p.pid,3);await sleep(1200);check('minimized, then maximized');
 await click(GAME);await click('[data-do=full]');await click(PAGE);check('back from full screen');
 ps(path.join(path.dirname(tree),'nudge.ps1'),p.pid,-190,-213);await sleep(1500);check('straightened after it was shifted');
 console.log(failed?failed+' FAILED':'page place: ALL PASSED');p.kill();process.exit(failed?1:0)})();
