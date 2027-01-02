// Clicks through the program: node drive.js <exe> <shot.ps1> <folder> auctions|game. No account is used.
const {spawn,spawnSync}=require('child_process'),fs=require('fs'),path=require('path'),http=require('http');
const [,,exe,shot,out,what]=process.argv,sleep=ms=>new Promise(r=>setTimeout(r,ms)),slow=+process.env.SLOW||1,cdp=what==='game'?9341:9342;
let failed=0;const check=(t,ok)=>{console.log((ok?'ok    ':'FAIL  ')+t);if(!ok)failed++};
const f=n=>String(n).replace(/\B(?=(\d{3})+$)/g,'.'),NAMES=['Osłona SG3N-B02','CPU auto-rakiety','Powiększenie ładowni','LF-3 <b>test</b>'];
let end=Date.now()+34e3,token=1,credits=28912345,requests=0;const bids=NAMES.map((_,i)=>[i*37500+10000,0]),log=[];
const esc=s=>s.replace(/</g,'&lt;').replace(/>/g,'&gt;');
const row=(c,i,b)=>`<tr itemKey="item_${c}_${i}"><td class="auction_item_name_col">\n ${esc(NAMES[i])}\n</td><td class="auction_item_current">${f(b[0])}</td><td class="auction_item_you">${b[1]?f(b[1]):'-'}</td><td><input id="item_${c}_${i}_lootId" value="loot_${i}"></td></tr>`;
const site=http.createServer((q,r)=>{let body='';requests++;q.on('data',d=>body+=d).on('end',()=>{const p=new URLSearchParams(body);let info='';
 if(q.url.startsWith('/ajax'))return r.end(JSON.stringify({result:'OK',code:NAMES.map((_,i)=>row(p.get('category'),i,[900000+i,0])).join('')}));
 if(Date.now()>end){end=Date.now()+3600e3;log.push('ROUND')}
 if(p.get('subAction')==='bid'){const i=+p.get('itemId').replace(/\D/g,''),a=+p.get('credits');log.push(i+':'+a);bids[i]=[a,a];credits-=a;token++;info="infoText = 'Z\\u0142o\\u017cono ofert\\u0119'; icon = 'ok.png';";if(log.length===1)bids[i][0]+=5000}
 const s=Math.round((end-Date.now())/1000);r.end(`<div id="header_credits">${f(credits)}</div><script>var counterHour={hour:${s/3600|0},minute:${(s/60|0)%60},second:${s%60}};var counterDay={day:0,hour:9,minute:1,second:2};var counterWeek={day:3,hour:9,minute:1,second:2};${info}</script>${bids.map((b,i)=>row('hour',i,b)).join('')}<form name="placeBid" action="?reloadToken=t${token}"></form>`)})});
async function views(){const got={};for(let n=0;n<60*slow&&!(got.bar&&got.panel);n++){await sleep(300);let list=[];try{list=await(await fetch(`http://127.0.0.1:${cdp}/json`)).json()}catch{continue}
 for(const t of list){if(t.type!=='page'||Object.values(got).some(v=>v.id===t.id))continue;const ws=new WebSocket(t.webSocketDebuggerUrl);await new Promise(r=>ws.onopen=r);let n=0;const wait={};ws.onmessage=e=>{const m=JSON.parse(e.data);if(wait[m.id])wait[m.id](m)};
  const run=x=>new Promise(r=>{wait[++n]=m=>r(m.result?.result?.value);ws.send(JSON.stringify({id:n,method:'Runtime.evaluate',params:{expression:x,awaitPromise:true,returnByValue:true}}))});
  const kind=await run(`document.getElementById('auctions')?'panel':document.getElementById('bar')?'bar':'page'`);got[kind]={id:t.id,run}}}return got}
site.listen(0,'127.0.0.1',async function(){const dir=path.join(out,what);fs.rmSync(dir,{recursive:true,force:true,maxRetries:10,retryDelay:300});fs.mkdirSync(dir,{recursive:true});const copy=path.join(dir,'t.exe');fs.copyFileSync(exe,copy);
 const settings=path.join(dir,'ustawienia-licytacji.json');
 if(what==='auctions')fs.writeFileSync(settings,JSON.stringify({before:'12',step:'10.000',reserve:'1.000.000',minute:'auto',items:{'hour|loot_0|Osłona SG3N-B02':{on:true,max:200000},'hour|loot_1|CPU auto-rakiety':{on:true,max:50000},'day|loot_0|Osłona SG3N-B02':{on:false,max:777}}}));
 const args=what==='game'?['--test-game',process.env.MOVIE||'https://darkorbit-22.bpsecure.com/spacemap/loadingscreen.swf']:['--test-auctions','http://127.0.0.1:'+this.address().port];
 const p=spawn(copy,args,{env:{...process.env,WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS:'--remote-debugging-port='+cdp+' '+(process.env.BROWSER||''),WEBVIEW2_USER_DATA_FOLDER:path.join(dir,'data')}});
 // Not spawnSync: the site above has to answer meanwhile
 const windows=k=>{const d=path.join(dir,k);fs.mkdirSync(d,{recursive:true});return new Promise(r=>{let t='';const s=spawn('powershell.exe',['-NoProfile','-ExecutionPolicy','Bypass','-File',shot,String(p.pid),d]);s.stdout.on('data',x=>t+=x);s.on('close',()=>r(t.trim()))})};
 try{const v=await views(),{bar,panel}=v;check('all parts of the window started',!!bar&&!!panel);await sleep(5500);
 if(what==='auctions'){
  check('items of three auctions, names only as text',await panel.run(`document.querySelectorAll('#rows tr').length===12&&!document.querySelector('#rows b')&&$('rows').textContent.includes('LF-3 <b>test</b>')`));
  check('saved choices are back',await panel.run(`[...document.querySelectorAll('#rows input[type=checkbox]')].filter(x=>x.checked).length===2&&$('reserve').value==='1.000.000'`));
  check('and also when they come after the list',await panel.run(`(()=>{const was=saved,v=Object.fromEntries(FIELDS.map(f=>[f,$(f).value]));saved={};rows.clear();draw();const none=[...document.querySelectorAll('#rows input[type=checkbox]')].filter(x=>x.checked).length;receive({t:'settings',data:{...v,items:was}});return none===0&&[...document.querySelectorAll('#rows input[type=checkbox]')].filter(x=>x.checked).length===2})()`));
  const scrolls=await panel.run(`(()=>{const l=document.querySelector('.list'),b=$('rows'),kept=[...b.children],g=$('log');for(let i=0;i<60;i++){b.append(kept[0].cloneNode(true));const d=document.createElement('div');d.textContent='x';g.append(d)}l.scrollTop=1e6;g.scrollTop=1e6;const last=b.lastChild.getBoundingClientRect(),r=[l.scrollTop>500,last.bottom<=innerHeight+1,g.scrollTop>100,g.getBoundingClientRect().bottom<=innerHeight+1];b.replaceChildren(...kept);g.replaceChildren();l.scrollTop=0;return r.join()})()`);check('long lists scroll to their end: '+scrolls,scrolls==='true,true,true,true');
  await panel.run(`$('real').click()`);await sleep(300);check('asks before spending, nothing sent yet',await panel.run(`$('ask').open&&$('list').textContent`)==='Osłona SG3N-B02 (godzinna)200.000CPU auto-rakiety (godzinna)50.000'&&!log.length);await windows('ask');
  end=Math.max(end,Date.now()+20e3);await panel.run(`$('yes').click()`);await sleep(500);check('shows it is on, fields locked',await panel.run(`!$('stop').hidden&&$('real').hidden&&$('step').disabled`)&&await bar.run(`$('dot').className==='real'&&$('dot').style.display!=='none'`));
  p.stdin;await bar.run(`document.querySelector('[data-view=game]').click()`);await sleep(700);await windows('start');check('start screen of the game',await panel.run(`!$('game').hidden&&$('auctions').hidden`)); // Bidding goes on behind another tab
  while(Date.now()<end-1000&&!log.includes('ROUND'))await sleep(500);await sleep(3500);await bar.run(`document.querySelector('[data-view=auctions]').click()`);await sleep(4000);await windows('after');
  console.log('      bids',log.join(' '));check('bid from behind another tab, over the answer, within limits',log.filter(x=>x!=='ROUND').join()==='0:20000,1:57500'.replace(',1:57500','')+',0:35000');
  console.log(await panel.run(`$('log').innerText`));
  await bar.run(`document.querySelector('[data-view=stats]').click()`);await sleep(500);check('statistics tab',await panel.run(`!$('stats').hidden&&$('auctions').hidden&&$('game').hidden`));
  await panel.run(`receive({t:'stats',on:true,seconds:5400,rows:[[42156122,1500000,20000,1000000,1250000],[640707,5100,0,3400,3600],[67795001,90000,0,60000,-1],[-72,0,0,-1,-1]]})`);await windows('stats');check('shows what is earned in an hour',await panel.run(`[$('c0').textContent,$('c1').textContent,$('l1').textContent,$('stime').textContent,$('srows').children[0].children[1].textContent,$('srows').children[3].children[1].textContent,$('srows').children[3].children[4].textContent].join('|')`)==='1.000.000|3.400|Ostatnie 10 minut: 3.600/h|Czas gry: 1 h 30 min|42.156.122|-72|liczę...');
  await bar.run(`document.querySelector('[data-view=auctions]').click()`);await sleep(300);
  const n=requests;await panel.run(`$('stop').click()`);await sleep(1200);check('stops',await panel.run(`$('stop').hidden&&!$('real').hidden&&$('note').hidden`));
  await panel.run(`$('step').value='20000';$('step').oninput()`);await sleep(900);check('saves choices',JSON.parse(fs.readFileSync(settings,'utf8')).step==='20000'&&JSON.parse(fs.readFileSync(settings,'utf8')).items['day|loot_0|Osłona SG3N-B02'].max===777);
  check('keeps a log without the session',/wysłana stawka 20\.000/.test(fs.readFileSync(path.join(dir,'przebieg.txt'),'utf8'))&&!/abcdef1234/.test(fs.readFileSync(path.join(dir,'przebieg.txt'),'utf8')));
  await panel.run(`document.querySelectorAll('#rows input[type=text]')[1].value='';$('dry').click()`);await sleep(200);check('refuses a missing limit',await panel.run(`$('note').textContent`)==='Wpisz, ile dasz najwyżej za: CPU auto-rakiety.');
 }else{
  await windows('game');let on=false;for(let i=0;i<20*(+process.env.SLOW||1)&&!on;i++){if(i)await sleep(250);on=await bar.run(`getComputedStyle($('ing')).display!=='none'`)}check('game is on',on);check('bar fits',await bar.run(`$('bar').scrollWidth<=innerWidth`));
  check('240 frames at first',await bar.run(`$('fps').value`)==='240');await bar.run(`$('fps').value='120';$('fps').onchange()`);await sleep(400);check('keeps the chosen frame rate',fs.readFileSync(path.join(dir,'klatki.txt'),'utf8').trim()==='120');
  await bar.run(`document.querySelector('[data-view=auctions]').click()`);await sleep(900);await windows('other');
  await bar.run(`document.querySelector('[data-page=internalAuction]').click()`);await sleep(5000);await windows('page');check('a refused page does not end the game',await bar.run(`$('login').style.display==='none'&&playing`));
  await bar.run(`document.querySelector('[data-view=game]').click()`);await sleep(900);await windows('back');
  await bar.run(`document.querySelector('[data-do=full]').click()`);await sleep(1500);console.log('      '+await windows('full'));
  }
 }catch(e){check('no error: '+e.stack,false)}
 check('still running',p.exitCode===null);spawnSync('taskkill',['/PID',String(p.pid),'/T','/F']);console.log(failed?failed+' FAILED':'ALL PASSED '+what);process.exit(failed?1:0)});
