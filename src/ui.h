// The bot-style bar on top, and the login form. A local page without access to the account's pages.
#pragma once
static const char* UI_HTML_1 = R"HTML(<!doctype html><html lang="pl"><meta charset="utf-8"><style>
*{box-sizing:border-box}body{margin:0;background:#12161d;color:#dfe6ee;font:14px "Segoe UI",sans-serif;overflow:hidden;user-select:none}
#bar{display:none;height:48px;align-items:center;gap:4px;padding:0 10px;border-bottom:1px solid #252c38;white-space:nowrap;overflow-x:auto;scrollbar-width:none}
button{background:none;border:0;color:#aab6c4;font:inherit;height:34px;padding:0 12px;border-radius:7px;cursor:pointer}
button:hover{background:#1f2632;color:#fff}button:focus-visible{outline:2px solid #f0a92e}button.on{background:#2a2414;color:#ffc04d}
select{background:#1a202a;color:#dfe6ee;border:1px solid #303948;border-radius:7px;height:30px;padding:0 4px;font:inherit;color-scheme:dark;cursor:pointer}select:focus-visible{outline:2px solid #f0a92e}.sep{flex:1}#ing{display:none}#ing button{padding:0 8px}#dot{display:none;width:8px;height:8px;border-radius:50%;margin-left:7px;background:#f0a92e}#dot.real{background:#5fd08a}#pages button{padding:0 9px}.who{color:#6f7c8c;padding:0 8px}.line{width:1px;height:22px;background:#252c38;margin:0 6px}
#login{height:100vh;display:grid;place-items:center}form{width:360px;display:grid;gap:14px}
h1{font-size:22px;font-weight:600;margin:0 0 6px}label{display:grid;gap:6px;color:#8f9bab}
input{background:#1a202a;border:1px solid #303948;color:#fff;border-radius:8px;height:42px;padding:0 12px;font:15px "Segoe UI",sans-serif}
input:focus{outline:0;border-color:#f0a92e}form button{background:#f0a92e;color:#1a1306;font-weight:600;height:44px}form button:hover{background:#ffc04d;color:#1a1306}
form button:disabled{opacity:.55;cursor:default}#msg{min-height:40px;color:#ff8f7a;line-height:1.4}.hint{color:#6f7c8c;font-size:13px;line-height:1.45;margin:0}
</style><div id="bar"><button title="Wstecz" data-do="back">&#8592;</button><button title="Odśwież" data-do="reload">&#8635;</button><span class="line"></span><button data-do="game" data-view="game">Gra</button><button data-do="auctions" data-view="auctions">Licytowanie<i id="dot"></i></button><span class="line"></span><span id="pages"></span><span class="sep"></span><span id="ing"><select id="fps" title="Klatki na sekundę" aria-label="Klatki na sekundę"><option value="60">60 FPS<option value="90">90 FPS<option value="120">120 FPS<option value="144">144 FPS<option value="160">160 FPS<option value="165">165 FPS<option value="180">180 FPS<option value="240">240 FPS</select><button data-do="full" title="Pełny ekran (F11)">&#x26F6;</button><button data-do="end" title="Wyłącz grę" aria-label="Wyłącz grę">&#10005;</button></span><span class="who" id="who"></span><button id="out" data-do="logout">Zmień konto</button></div>
<div id="login"><form autocomplete="off"><h1>Moje konto DarkOrbit</h1><label>Serwer<input id="server" maxlength="12" spellcheck="false" value="gbl6"></label>
<label>SID<input id="sid" type="password" maxlength="64" spellcheck="false" autofocus></label><button id="go">Otwórz konto</button><div id="msg"></div>
<p class="hint">SID trafia tylko na serwer gry i nie jest zapisywany. Bot może działać w tym samym czasie, dopóki nie uruchomisz tu gry.</p></form></div><script>
const PAGES=[["Start","internalStart"],["Hangar","internalDock&tpl=internalDockEquipment"],["Statki","internalDock&tpl=internalDockShips"],["Sklep","internalDock"],["Skylab","internalSkylab"],["Aukcje","internalAuction"],["Bramki","internalGalaxyGates"],["Laboratorium","internalNanoTechFactory"],["Ulepszanie","internalItemUpgradeSystem"],["Klan","internalNewClan"],["Pilot","internalPilotSheet"],["Wiadomości","internalMessaging"]];
)HTML";
static const char* UI_HTML_2 = R"HTML(
const $=i=>document.getElementById(i),send=s=>chrome.webview.postMessage(s);
for(const[n,a]of PAGES){const b=document.createElement('button');b.textContent=n;b.dataset.page=a;b.onclick=()=>send('page|'+a);$('pages').append(b)}
document.querySelectorAll('[data-do]').forEach(b=>b.onclick=()=>send(b.dataset.do));
document.querySelector('form').onsubmit=e=>{e.preventDefault();$('msg').textContent='';$('go').disabled=true;send('login|'+$('server').value.trim()+'|'+$('sid').value.trim());$('sid').value=''};
chrome.webview.addEventListener('message',e=>{const[k,...r]=e.data.split('|'),v=r.join('|');
 if(k==='in'){$('login').style.display='none';$('bar').style.display='flex';$('who').textContent=v;$('go').disabled=false}
 if(k==='out'){$('login').style.display='grid';$('bar').style.display='none';$('msg').textContent=v;$('go').disabled=false;$('sid').focus()}
 if(k==='at'){url=v;mark()}if(k==='view'){view=v;mark()}if(k==='game'){playing=v==='1';mark()}
 if(k==='fps'){$('fps').value=v;$('fps').style.display=v==='0'?'none':''}
 if(k==='bid'){$('dot').style.display=v==='0'?'none':'inline-block';$('dot').className=v==='2'?'real':''}});
$('fps').onchange=()=>send('fps|'+$('fps').value);
let url='',view='pages',playing=false;
function mark(){let best=null;for(const b of document.querySelectorAll('[data-page]')){b.className='';if(url.includes('action='+b.dataset.page)&&(!best||b.dataset.page.length>best.dataset.page.length))best=b}if(best&&view==='pages')best.className='on';
 for(const b of document.querySelectorAll('[data-view]'))b.className=b.dataset.view===view?'on':'';$('ing').style.display=playing&&view==='game'?'inline':'none';$('who').style.display=$('out').style.display=playing&&view==='game'?'none':''}
</script></html>)HTML";

// Added to every page of the game. Browsers have no Flash, so where a page wants one the program is told to put ours there.
static const wchar_t* PAGE_SCRIPT = LR"JS((()=>{
if(window.top!==window)return;const shown=new Map();let n=0;
const send=(...a)=>chrome.webview.postMessage(a.join('\n'));
const rect=e=>{const r=e.getBoundingClientRect(),z=devicePixelRatio;return[r.left,r.top,r.width,r.height].map(v=>Math.round(v*z)).join(' ')};
const vars=o=>!o?'':typeof o==='string'?o:Object.entries(o).map(([k,v])=>encodeURIComponent(k)+'='+encodeURIComponent(v!==null&&typeof v==='object'?JSON.stringify(v):v)).join('&');
function show(where,src,v,w,h,base){const e=typeof where==='string'?document.getElementById(where.replace(/^#/,'')):where&&where.jquery?where[0]:where;if(!e||!src)return;
 for(const[id,x]of shown)if(x===e){send('gone',id);shown.delete(id)}
 const box=document.createElement('div');box.style.cssText='display:inline-block;background:#000;width:'+size(w)+';height:'+size(h);if(e.id)box.dataset.flash=e.id;
 e.replaceChildren(box);const id=String(++n);shown.set(id,box);send('flash',id,new URL(src,location.href).href,base?new URL(base,location.href).href:'',vars(v),rect(box))}
const size=v=>v===undefined||v===null||v===''?'100%':/^\d+$/.test(v)?v+'px':String(v);
setInterval(()=>{for(const[id,e]of shown)if(!e.isConnected||!e.offsetWidth){send('gone',id);if(!e.isConnected)shown.delete(id)}else send('rect',id,rect(e))},120);
const fe=Object.assign((root,conf,v)=>{conf=typeof conf==='string'?{src:conf}:conf||{};show(root,conf.src,v,conf.width,conf.height,conf.base)},{isSupported:()=>true,getVersion:()=>[34,0],asString:()=>'',conf:{},getHTML:()=>''});
Object.defineProperty(window,'flashembed',{get:()=>fe,set(){},configurable:true});
let so;const wrap=o=>{if(!o)return o;o.embedSWF=(src,id,w,h,ver,ex,v,par,att,cb)=>{show(id,src,v,w,h,par&&par.base);if(cb)cb({success:true,id})};o.hasFlashPlayerVersion=()=>true;o.getFlashPlayerVersion=()=>({major:34,minor:0,release:0});return o};
Object.defineProperty(window,'swfobject',{get:()=>so,set(o){so=wrap(o)},configurable:true});
addEventListener('DOMContentLoaded',()=>{for(const o of document.querySelectorAll('object,embed')){const p=k=>o.getAttribute(k)||(o.querySelector('param[name="'+k+'" i]')||{}).value;const src=p('data')||p('src')||p('movie');if(!src||!/\.swf/i.test(src)||o.parentElement.closest('object'))continue;const d=document.createElement('div');o.replaceWith(d);show(d,src,p('flashvars'),o.getAttribute('width'),o.getAttribute('height'),p('base'))}});
})())JS";
