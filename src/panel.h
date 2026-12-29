// The program's own tabs: automatic bidding, and the screen before the game is started. A local page, names from the game are only shown as text.
#pragma once
static const char* PANEL_HTML_1 = R"HTML(<!doctype html><html lang="pl"><meta charset="utf-8"><style>
*{box-sizing:border-box}html,body{height:100%}body{margin:0;background:#12161d;color:#dfe6ee;font:14px "Segoe UI",sans-serif;overflow:hidden;user-select:none;color-scheme:dark}
[hidden]{display:none!important}
button{background:#232b38;border:0;color:#dfe6ee;font:inherit;height:36px;padding:0 14px;border-radius:7px;cursor:pointer;white-space:nowrap}
button:hover{background:#2d3747}button:focus-visible,input:focus-visible{outline:2px solid #f0a92e;outline-offset:1px}button:disabled{opacity:.45;cursor:default}
.main{background:#f0a92e;color:#1a1306;font-weight:600}.main:hover{background:#ffc04d}.stop{background:#e2594b;color:#fff;font-weight:600}.stop:hover{background:#f06a5c}
input[type=text]{background:#1a202a;border:1px solid #303948;color:#fff;border-radius:7px;height:32px;padding:0 10px;font:inherit;min-width:0}
input[type=text]:disabled{opacity:.55}input.bad{border-color:#e2594b}input[type=checkbox]{width:17px;height:17px;accent-color:#f0a92e;margin:0;cursor:pointer}
#auctions{height:100%;display:grid;grid-template:minmax(0,1fr)/minmax(0,1fr) 390px}
#left{display:flex;flex-direction:column;min-width:0;min-height:0;padding:16px 0 0 18px}#right{display:flex;flex-direction:column;min-height:0;padding:16px 18px;gap:14px}
.tools{display:flex;gap:8px;align-items:center;padding:0 18px 12px 0}.tools input[type=text]{width:190px}.tools label{white-space:nowrap}.tools .gap{flex:1}
.seg{display:flex;background:#1a202a;border-radius:7px;padding:3px}.seg button{background:none;height:28px;padding:0 11px;color:#8f9bab}.seg button.on{background:#2d3747;color:#fff}
.list{flex:1;min-height:0;overflow:auto;border-top:1px solid #252c38}table{border-collapse:collapse;width:100%}
th{position:sticky;top:0;background:#12161d;color:#8f9bab;font-weight:400;text-align:left;padding:9px 8px;box-shadow:0 1px #252c38;z-index:1}
td{padding:5px 8px;border-bottom:1px solid #1c222c;height:43px}td.n,th.n{text-align:right;font-variant-numeric:tabular-nums}tr.on td{background:#1c1d1f}td input[type=text]{width:130px;text-align:right}
.mut{color:#76839a}.good{color:#5fd08a}.warn{color:#f0a92e}.bad{color:#ff8f7a}.empty{padding:50px 20px;text-align:center;color:#76839a}
.clocks{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}.clocks div{background:#1a202a;border-radius:8px;padding:9px 11px}.clocks small,.credits small{display:block;color:#8f9bab;margin-bottom:2px}
.clocks b,.credits b{font-weight:600;font-variant-numeric:tabular-nums;font-size:16px;white-space:nowrap}.clocks b{font-size:14px}
.set{display:grid;grid-template-columns:1fr 130px;gap:8px 10px;align-items:center;color:#aab6c4}.set input{text-align:right}
.acts{display:flex;gap:8px}.acts .main,.acts .stop{flex:1}#log{flex:1;min-height:90px;overflow:auto;background:#0e1218;border-radius:8px;padding:10px 12px;font-size:13px;line-height:1.5;user-select:text;overflow-wrap:anywhere}
#log span{color:#5d6a7d;margin-right:8px}#note{background:#33201e;color:#ffb3a5;border-radius:8px;padding:11px 13px;line-height:1.45}#note button{margin-top:9px}
#game{height:100%;display:grid;place-items:center}#game>div{width:430px;display:grid;gap:16px;text-align:center}#game h1{font-size:24px;font-weight:600;margin:0}#game p{margin:0;color:#8f9bab;line-height:1.5}
#game .main{height:48px;font-size:16px}#gmsg{min-height:21px}
dialog{background:#1a202a;color:#dfe6ee;border:1px solid #303948;border-radius:12px;padding:22px;width:460px}dialog::backdrop{background:#0009}dialog h2{margin:0 0 10px;font-size:18px;font-weight:600}
dialog ul{margin:12px 0;padding:0;list-style:none;max-height:240px;overflow:auto}dialog li{display:flex;justify-content:space-between;gap:14px;padding:6px 0;border-bottom:1px solid #28303d}dialog .acts{justify-content:flex-end;margin-top:18px}dialog .acts .main{flex:none}
</style>
<div id="game" hidden><div><h1>DarkOrbit</h1><p>Gra uruchomi się w tym oknie, na tym samym koncie. Jeśli bot lub inny klient jest teraz w grze, zostanie rozłączony.</p>
<button class="main" id="play">Uruchom grę</button><button class="main" id="flash" hidden>Pobierz Flash (13 MB)</button><p id="gmsg" class="bad"></p><p>F11 włącza i wyłącza pełny ekran. Możesz przechodzić do innych zakładek, gra działa dalej.</p></div></div>
<div id="auctions"><div id="left"><div class="tools"><div class="seg" id="cats"></div><input type="text" id="find" placeholder="Szukaj przedmiotu" spellcheck="false"><label style="display:flex;gap:7px;align-items:center;color:#aab6c4"><input type="checkbox" id="only">Tylko zaznaczone</label><span class="gap"></span><button id="load">Odśwież</button></div>
<div class="list"><table><thead><tr><th style="width:36px"></th><th>Przedmiot</th><th>Aukcja</th><th class="n">Teraz</th><th class="n">Twoja oferta</th><th class="n">Dam najwyżej</th></tr></thead><tbody id="rows"></tbody></table><div class="empty" id="empty">Wczytuję aukcje...</div></div></div>
<div id="right"><div class="credits"><small>Kredyty</small><b id="credits">–</b></div><div class="clocks" id="clocks"></div>
<div class="set"><label for="before">Sekund przed końcem</label><input type="text" id="before" value="15"><label for="step">O ile przebijać</label><input type="text" id="step" value="10.000"><label for="reserve">Zawsze zostaw kredytów</label><input type="text" id="reserve" value="0"><label for="minute">Minuta końca godzinnej</label><input type="text" id="minute" value="auto"></div>
<div class="acts"><button class="main" id="real">Licytuj</button><button id="dry">Próba bez wydawania</button><button class="stop" id="stop" hidden>Zatrzymaj</button></div><div id="note" hidden></div><div id="log"></div></div></div>
<dialog id="ask"><h2>Licytować naprawdę?</h2><p class="mut" style="margin:0">W każdej rundzie, aż do zatrzymania, program będzie wydawał kredyty z gry. Najwyżej:</p><ul id="list"></ul><div class="acts"><button id="no">Anuluj</button><button class="main" id="yes">Licytuj</button></div></dialog>
)HTML";
static const char* PANEL_HTML_2 = R"HTML(<script>
const $=i=>document.getElementById(i),send=(...a)=>chrome.webview.postMessage(a.join('\n')),IDS=['hour','day','week'],NAMES=['Godzinna','Dzienna','Tygodniowa'];
const fmt=n=>n<0?'?':String(n).replace(/\B(?=(\d{3})+$)/g,'.'),num=s=>{const t=String(s).replace(/[.\s\u00a0]/g,'');return/^\d{1,13}$/.test(t)?+t:-1};
let items=[],ends={},saved={},cat='all',running=false,dry=false,busy=false,view='auctions',asked=0,problems=0;
const el=(t,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x!==undefined)e.textContent=x;return e};
for(const[k,n]of[['all','Wszystkie'],['hour','Godzinne'],['day','Dzienne'],['week','Tygodniowe']]){const b=el('button',k==='all'?'on':'',n);b.onclick=()=>{cat=k;for(const x of $('cats').children)x.className=x===b?'on':'';draw()};$('cats').append(b)}
IDS.forEach((c,i)=>{const d=el('div');d.append(el('small','',NAMES[i]),el('b','','–'));$('clocks').append(d)});
const mine=k=>saved[k]||{on:false,max:0},rows=new Map();
function row(i){const r=el('tr'),box=el('input'),max=el('input');box.type='checkbox';max.type='text';max.inputMode='numeric';max.spellcheck=false;max.setAttribute('aria-label','Najwyższa stawka: '+i.name);box.setAttribute('aria-label',i.name);
 const now=el('td','n'),own=el('td','n'),a=el('td'),z=el('td','n');a.append(box);z.append(max);r.append(a,el('td','',i.name),el('td','mut',NAMES[i.cat]),now,own,z);
 box.checked=mine(i.key).on;max.value=mine(i.key).max?fmt(mine(i.key).max):'';
 const keep=()=>{const m=num(max.value);saved[i.key]={on:box.checked,max:Math.max(0,m)};max.className=box.checked&&!(m>0)?'bad':'';r.className=box.checked?'on':'';save()};
 box.onchange=()=>{keep();if(box.checked&&!(num(max.value)>0))max.focus();if($('only').checked)draw()};max.oninput=keep;max.onblur=()=>{const m=num(max.value);if(m>=0)max.value=m?fmt(m):''};
 return{r,box,max,now,own}}
function draw(){const q=$('find').value.trim().toLowerCase(),out=[];
 for(const i of items){let x=rows.get(i.key);if(!x)rows.set(i.key,x=row(i));x.now.textContent=fmt(i.now);const lead=i.own>0&&i.own>=i.now;x.own.textContent=i.own>0?fmt(i.own):'–';x.own.className='n '+(lead?'good':i.own>0?'bad':'mut');
  x.r.className=x.box.checked?'on':'';x.box.disabled=x.max.disabled=running;
  if((cat==='all'||IDS[i.cat]===cat)&&(!q||i.name.toLowerCase().includes(q))&&(!$('only').checked||x.box.checked))out.push(x.r)}
 const body=$('rows');if(out.length!==body.children.length||out.some((r,n)=>body.children[n]!==r))body.replaceChildren(...out);
 $('empty').hidden=out.length>0;$('empty').textContent=busy&&!items.length?'Wczytuję aukcje...':items.length?'Nic tu nie pasuje do filtra.':'Nie ma czego pokazać. Kliknij Odśwież.'}
let later;const FIELDS=['before','step','reserve','minute'];
function save(){clearTimeout(later);later=setTimeout(()=>send('save',JSON.stringify({...Object.fromEntries(FIELDS.map(f=>[f,$(f).value])),items:Object.fromEntries(Object.entries(saved).filter(([,v])=>v.on||v.max))})),400)}
FIELDS.forEach(f=>$(f).oninput=save);$('find').oninput=$('only').onchange=draw;
for(const f of['step','reserve'])$(f).onblur=()=>{const n=num($(f).value);if(n>=0)$(f).value=fmt(n)};
function state(){for(const f of FIELDS)$(f).disabled=running;$('real').hidden=$('dry').hidden=running;$('stop').hidden=!running;$('load').disabled=busy||running;$('real').disabled=$('dry').disabled=busy||!items.length;draw()}
function note(t,captcha){$('note').hidden=!t;$('note').replaceChildren(t||'');if(captcha){const b=el('button','','Otwórz Aukcje');b.onclick=()=>send('page','internalAuction');$('note').append(el('br'),b)}}
function log(time,t){const d=el('div',/wysłana stawka/.test(t)?'good':/\[PRÓBA\]/.test(t)?'warn':/odrzuciła|^Nie |^Problem|^Zatrzymano:/.test(t)?'bad':'');d.append(el('span','',time),t);const l=$('log'),end=l.scrollTop+l.clientHeight>l.scrollHeight-30;l.append(d);while(l.children.length>500)l.firstChild.remove();if(end)l.scrollTop=l.scrollHeight}
function begin(isDry){const before=num($('before').value),step=num($('step').value),reserve=num($('reserve').value),m=$('minute').value.trim().toLowerCase(),minute=!m||m==='auto'?-1:num(m);
 const chosen=items.filter(i=>rows.get(i.key).box.checked).map(i=>({...i,max:num(rows.get(i.key).max.value)}));
 if(before<5||before>120)return note('Czas przed końcem to od 5 do 120 sekund.');if(step<1)return note('Wpisz, o ile przebijać.');if(reserve<0)return note('Wpisz, ile kredytów zawsze zostawić, albo 0.');
 if(m&&m!=='auto'&&(minute<0||minute>59))return note('Minuta końca to „auto” albo liczba od 0 do 59.');if(!chosen.length)return note('Zaznacz przynajmniej jeden przedmiot i wpisz, ile dasz najwyżej.');
 const none=chosen.find(i=>!(i.max>0));if(none)return note('Wpisz, ile dasz najwyżej za: '+none.name+'.');note('');
 const go=()=>send('start',before,step,reserve,minute,isDry?1:0,...chosen.flatMap(i=>[i.key,i.name,i.cat,i.max]));if(isDry)return go();
 $('list').replaceChildren(...chosen.map(i=>{const l=el('li','',i.name+' ('+NAMES[i.cat].toLowerCase()+')');l.append(el('b','',fmt(i.max)));return l}));$('yes').onclick=()=>{$('ask').close();go()};$('ask').showModal()}
$('real').onclick=()=>begin(false);$('dry').onclick=()=>begin(true);$('no').onclick=()=>$('ask').close();$('stop').onclick=()=>{$('stop').disabled=true;send('stop')};$('load').onclick=()=>{note('');send('load')};
$('flash').onclick=()=>{$('gmsg').textContent='';$('flash').disabled=true;$('flash').textContent='Pobieram...';send('flash')};
$('play').onclick=()=>{$('gmsg').textContent='';$('play').disabled=true;$('play').textContent='Łączę...';send('play')};
setInterval(()=>{IDS.forEach((c,i)=>{const b=$('clocks').children[i].lastChild,e=ends[c];if(!e){b.textContent='–';b.className='';return}const s=Math.max(0,Math.round((e-Date.now())/1000)),p=n=>String(n).padStart(2,'0');b.textContent=(s>=86400?Math.floor(s/86400)+' d ':'')+p(Math.floor(s/3600)%24)+':'+p(Math.floor(s/60)%60)+':'+p(s%60);b.className=s<60?'warn':''});
 // A new round has started
 const past=Math.min(...Object.values(ends));if(!running&&!busy&&view==='auctions'&&!document.hidden&&Date.now()>past+8000&&Date.now()>asked+60000){asked=Date.now();send('load')}},500);
chrome.webview.addEventListener('message',({data:m})=>{
 if(m.t==='view'){view=m.name;$('game').hidden=m.name!=='game';$('auctions').hidden=m.name==='game'}
 if(m.t==='reset'){items=[];ends={};rows.clear();$('log').replaceChildren();$('credits').textContent='–';note('');if($('ask').open)$('ask').close();state()}
 if(m.t==='settings'){saved=m.data.items||{};for(const f of FIELDS)if(m.data[f]!==undefined)$(f).value=m.data[f]}
 if(m.t==='state'){if(m.running!==running)$('stop').disabled=false;busy=m.busy;running=m.running;dry=m.dry;$('stop').textContent=dry?'Zatrzymaj próbę':'Zatrzymaj licytowanie';state()}
 if(m.t==='page'){const old=new Map(items.map(i=>[i.key,i]));for(const i of m.items)old.set(i.key,i);items=m.all?m.items:[...old.values()];ends=m.ends;if(m.credits>=0)$('credits').textContent=fmt(m.credits);state()}
 if(m.t==='log')log(m.time,m.text);if(m.t==='problem')note(m.text,m.captcha);
 if(m.t==='flash')$('flash').textContent='Pobieram... '+m.percent+'%';
 if(m.t==='game'){$('play').hidden=!!m.flash;$('flash').hidden=!m.flash;$('flash').disabled=false;$('flash').textContent='Pobierz Flash (13 MB)';$('gmsg').className=m.flash?'':'bad';$('play').disabled=false;$('play').textContent='Uruchom grę';$('gmsg').textContent=m.text}});
state();send('ready');
</script></html>)HTML";
