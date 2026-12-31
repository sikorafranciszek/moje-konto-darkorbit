#pragma once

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
