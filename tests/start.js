// The start of the program: a kept login and a new version: node start.js <exe> <parts_test.exe> <folder>. The part with updates needs the key of the releases, without it it's left out.
const {spawn,spawnSync}=require('child_process'),fs=require('fs'),path=require('path'),http=require('http'),os=require('os'),crypto=require('crypto');
const [,,exe,parts,out,only]=process.argv,sleep=ms=>new Promise(r=>setTimeout(r,ms));let failed=0;const check=(t,ok)=>{console.log((ok?'ok    ':'FAIL  ')+t);if(!ok)failed++};
const sha=f=>crypto.createHash('sha256').update(fs.readFileSync(f)).digest('hex');
function folder(name){const d=path.join(out,name);fs.rmSync(d,{recursive:true,force:true});fs.mkdirSync(d,{recursive:true});const c=path.join(d,'t.exe');fs.copyFileSync(exe,c);return{d,c}}
// Short and absolute: with a path near 260 letters the browser doesn't start
const made=[],data=()=>{const t=fs.mkdtempSync(path.join(os.tmpdir(),'mk-'));made.push(t);return t};process.on('exit',()=>made.forEach(t=>{try{fs.rmSync(t,{recursive:true,force:true})}catch{}}));
const run=(c,d,args,port)=>spawn(c,args,{env:{...process.env,WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS:'--remote-debugging-port='+port,WEBVIEW2_USER_DATA_FOLDER:data(d)}});
async function bar(port,seconds=20){for(let n=0;n<seconds*4;n++){await sleep(250);let l=[];try{l=await(await fetch(`http://127.0.0.1:${port}/json`)).json()}catch{continue}
 for(const t of l){if(t.type!=='page')continue;const ws=new WebSocket(t.webSocketDebuggerUrl);if(!await new Promise(r=>{ws.onopen=()=>r(true);ws.onerror=()=>r(false)}))continue;let k=0;const w={};ws.onmessage=e=>{const m=JSON.parse(e.data);if(w[m.id])w[m.id](m)};const go=x=>Promise.race([sleep(3000),new Promise(r=>{w[++k]=m=>r(m.result?.result?.value);ws.send(JSON.stringify({id:k,method:'Runtime.evaluate',params:{expression:x,returnByValue:true}}))})]);if(await go(`!!document.getElementById('keep')`))return go;ws.close()}}}
// The program with its browser processes, also one that was started by an update
const end=c=>spawnSync('powershell.exe',['-NoProfile','-Command',`Get-Process | Where-Object { $_.Path -eq '${path.resolve(c)}' } | ForEach-Object { taskkill /PID $_.Id /T /F | Out-Null }`]);
const until=async(f,s)=>{for(let i=0;i<s*5;i++){if(await f())return true;await sleep(200)}return false};
async function kept(){const{d,c}=folder('kept'),file=path.join(d,'logowanie.dat');spawnSync(parts,['remember',file]);check('kept login made',fs.existsSync(file));
 const p=run(c,d,['--test-kept','x'],9371),b=await bar(9371);check('the form shows',!!b);if(b){check('tries the kept login itself, and says when the server refuses it: '+(await until(async()=>/wygasła/.test(await b(`$('msg').textContent`)),20),await b(`$('msg').textContent`)),/Zapamiętana sesja wygasła/.test(await b(`$('msg').textContent`)));
  check('forgets it then',!fs.existsSync(file)&&await b(`!$('keep').checked&&!$('sid').placeholder&&!$('go').disabled`));check('not kept unless wanted, says which version',await b(`$('version').textContent`)==='Wersja '+version)}end(c)}
const version=fs.readFileSync(path.join(__dirname,'../src/version.h'),'utf8').match(/VERSION "([\d.]+)"/)[1],key=path.join(os.homedir(),'.moje-konto-darkorbit/release-key.dat');
async function updates(){if(!fs.existsSync(key))return console.log('left out: no key of the releases here');
 const next=folder('next'),fresh=path.join(next.d,'fresh.exe'),text=path.join(next.d,'update.txt');fs.copyFileSync(exe,fresh);fs.appendFileSync(fresh,'another one');
 spawnSync('powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',path.join(__dirname,'../tools/sign.ps1'),fresh,'99.0.0',text]);const info=fs.readFileSync(text,'utf8'),good=fs.readFileSync(fresh);
 async function one(name,port,answer,then){const asked=[],s=http.createServer((q,r)=>{asked.push(q.url);const a=answer(q.url);if(a===undefined){r.statusCode=404;return r.end()}if(a===null)return;r.end(a)});await new Promise(r=>s.listen(0,'127.0.0.1',r));
  const{d,c}=folder(name),was=sha(c),p=run(c,d,['--test-update',String(s.address().port)],port);try{await then({d,c,p,was,asked})}finally{end(c);s.close();s.closeAllConnections()}}
 const files=(i,e)=>u=>u.endsWith('/latest/download/update.txt')?i:u.endsWith('/download/v99.0.0/MYDO.exe')?e:undefined;
 const all=[
  ()=>one('update',9372,files(info,good),async({c,p,was})=>{check('exchanged by the new version',await until(()=>sha(c)===sha(fresh)&&sha(c)!==was,15));check('the old one ended',await until(()=>p.exitCode!==null,8));
   const b=await bar(9372);check('the new one started and says so: '+(b&&await b(`$('news').textContent`)),b&&/^Zaktualizowano do /.test(await b(`$('news').textContent`)));check('nothing left behind',await until(()=>!fs.existsSync(c+'.old')&&!fs.existsSync(c+'.new'),12));}),
  ()=>one('wrong',9373,files(info,Buffer.concat([good,Buffer.from('x')])),async({c,p,was})=>{const b=await bar(9373);await sleep(4000);check('a changed program is refused',sha(c)===was&&p.exitCode===null&&b&&await b(`$('news').hidden`)&&!fs.existsSync(c+'.new'))}),
  ()=>one('unsigned',9374,files(info.replace('99.0.0','99.0.1'),good),async({c,p,was,asked})=>{await bar(9374);await sleep(3000);check('a changed description is refused, the program not even asked for ('+[sha(c)===was?'same program':'OTHER PROGRAM',p.exitCode===null?'running':'ENDED '+p.exitCode,asked.length+' asked: '+asked.join(' ')].join(', ')+')',sha(c)===was&&p.exitCode===null&&asked.length===1)}),
  ()=>one('none',9375,()=>undefined,async({c,p,was})=>{const b=await bar(9375);await sleep(2500);check('no update there: just starts',sha(c)===was&&p.exitCode===null&&b&&await b(`$('msg').textContent`)==='')}),
  ()=>one('silent',9376,()=>null,async({p})=>{const b=await bar(9376);check('looks for one first',/nowsza wersja/.test(await b(`$('msg').textContent`)));check("doesn't wait for ever",await until(async()=>await b(`$('msg').textContent`)==='',12)&&p.exitCode===null)})];
 for(const f of all)if(!only||f.toString().includes("one('"+only+"'"))await f()}
(async()=>{if(!only||only==='kept')await kept();await updates();console.log(failed?failed+' FAILED':'start: ALL PASSED');process.exit(failed?1:0)})().catch(e=>{console.log('FAIL',e.stack);process.exit(1)});
