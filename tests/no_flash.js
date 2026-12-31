// The program on a computer without the Flash file: node no_flash.js <exe> <shot.ps1> <folder> <a right DarkFlash.ocx>
const {spawn,spawnSync}=require('child_process'),fs=require('fs'),path=require('path'),http=require('http');
const [,,exe,shot,out,right]=process.argv,sleep=ms=>new Promise(r=>setTimeout(r,ms)),port=9361;let failed=0;const check=(t,ok)=>{console.log((ok?'ok    ':'FAIL  ')+t);if(!ok)failed++};
fs.rmSync(out,{recursive:true,force:true,maxRetries:10,retryDelay:300});fs.mkdirSync(out,{recursive:true});const copy=path.join(out,'t.exe'),file=path.join(out,'DarkFlash.ocx');fs.copyFileSync(exe,copy);
const good=fs.readFileSync(right),wrong=Buffer.from(good);wrong[5000000]^=1;let answer='error',asked=[];
http.createServer((q,r)=>{asked.push(q.url);if(answer==='error'){r.statusCode=503;return r.end()}const b=answer==='wrong'?wrong:good;r.setHeader('Content-Length',b.length);
 let at=0;(function some(){if(at>=b.length)return r.end();r.write(b.subarray(at,at+=1500000));setTimeout(some,60)})()}).listen(0,'127.0.0.1',async function(){
 const p=spawn(copy,['--test-flash','https://darkorbit-22.bpsecure.com/spacemap/loadingscreen.swf','900',String(this.address().port)],{env:{...process.env,WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS:'--remote-debugging-port='+port,WEBVIEW2_USER_DATA_FOLDER:path.join(out,'data')}});
 const v={};for(let n=0;n<60&&!(v.bar&&v.panel);n++){await sleep(300);let l=[];try{l=await(await fetch(`http://127.0.0.1:${port}/json`)).json()}catch{continue}
  for(const t of l){if(t.type!=='page'||Object.values(v).some(x=>x.id===t.id))continue;const ws=new WebSocket(t.webSocketDebuggerUrl);await new Promise(r=>ws.onopen=r);let k=0;const w={};ws.onmessage=e=>{const m=JSON.parse(e.data);if(w[m.id])w[m.id](m)};const run=x=>new Promise(r=>{w[++k]=m=>r(m.result?.result?.value);ws.send(JSON.stringify({id:k,method:'Runtime.evaluate',params:{expression:x,awaitPromise:true,returnByValue:true}}))});
   v[await run(`document.getElementById('auctions')?'panel':document.getElementById('bar')?'bar':'page'`)]={id:t.id,run}}}
 const {bar,panel}=v,picture=k=>{const d=path.join(out,k);fs.mkdirSync(d);spawnSync('powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',shot,String(p.pid),d])};
 const message=()=>panel.run(`$('gmsg').textContent`),until=async(x,s)=>{for(let i=0;i<s*10;i++){if(await panel.run(x))return true;await sleep(100)}return false};await sleep(2500);
 try{for(let i=0;i<40&&await bar.run(`$('fps').style.display`)!=='none';i++)await sleep(250);check('no frame rate choice without Flash',await bar.run(`$('fps').style.display`)==='none');
 await panel.run(`$('play').click()`);await sleep(500);picture('offer');check('offers the file, nothing downloaded by itself',await panel.run(`!$('flash').hidden&&$('play').hidden`)&&!asked.length&&/DarkBota/.test(await message()));
 await panel.run(`$('flash').click()`);await sleep(1200);check('says when the server fails: '+await message(),/503/.test(await message())&&await panel.run(`!$('flash').disabled`));
 answer='wrong';await panel.run(`$('flash').click()`);await sleep(400);check('shows how much is done',/%/.test(await panel.run(`$('flash').textContent`)));await until(`!$('flash').disabled`,10);check('refuses a wrong file: '+await message(),/nie zapisuję/.test(await message())&&!fs.existsSync(file)&&!fs.existsSync(file+'.tmp'));
 answer='right';await panel.run(`$('flash').click()`);for(let i=0;i<120&&!fs.existsSync(file);i++)await sleep(100);await sleep(5000);picture('game');
 check('keeps the right one',fs.existsSync(file)&&fs.readFileSync(file).equals(good));check('the game starts at once, with the frame rate choice',await bar.run(`$('ing').style.display!=='none'&&$('fps').style.display!=='none'&&$('fps').value==='240'`));
 }catch(e){check('no error: '+e.stack,false)}check('still running',p.exitCode===null);spawnSync('taskkill',['/PID',String(p.pid),'/T','/F']);console.log(failed?failed+' FAILED':'no flash: ALL PASSED');process.exit(failed?1:0)});
