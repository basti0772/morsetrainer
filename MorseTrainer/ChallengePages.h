#pragma once
#include <Arduino.h>
const char dashboard[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Namens-Challenge · Veranstaltungsleitung</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#f2f5f9;color:#142e47;font:1rem/1.5 system-ui,sans-serif}
header{background:#142e47;color:white}header div,main{max-width:64rem;margin:auto;padding:1.2rem}
h1,h2,p{margin:0}h1{font-size:clamp(1.65rem,4vw,2.5rem)}h2,summary{font-size:1.2rem;font-weight:700}
main{display:grid;grid-template-columns:minmax(0,1.2fr) minmax(0,1fr);gap:1rem}section,details{background:white;border:1px solid #cbd6e1;border-radius:1rem;padding:1.25rem}
section>h2,summary{margin-bottom:.7rem}details,.wide,#error{grid-column:1/-1}summary{cursor:pointer}
form,label{display:grid;gap:.4rem}form{gap:1rem}.pair{display:grid;grid-template-columns:1fr 1fr;gap:1rem}
input,button,.link{font:inherit;border-radius:.55rem;padding:.55rem .8rem}input{width:100%;border:1px solid #8295a6;color:inherit}
button,.link{cursor:pointer;border:1px solid #175ea9;color:#164b80;background:white;font-weight:600;text-decoration:none}
.primary{background:#175ea9;color:white}button:disabled{opacity:.5;cursor:default}button:focus-visible,a:focus-visible,input:focus-visible{outline:3px solid #eda900;outline-offset:2px}
#phase{font-size:1.45rem;font-weight:700}progress{accent-color:#1967ae;width:100%;margin:.6rem 0}.actions,li{display:flex;align-items:center;gap:.6rem;flex-wrap:wrap}
li{padding:.6rem 0;border-top:1px solid #dae2eb}li span{margin-right:auto;overflow-wrap:anywhere}ul{padding:0;list-style:none}
#error{color:#832517;background:#fff1e9;padding:.6rem 1rem;border-radius:.5rem}small{color:#42576c}#feedback{min-height:1.6em}
@media(max-width:42rem){main{grid-template-columns:1fr;padding:.75rem}.pair{gap:.5rem}}[hidden]{display:none!important}
</style>
<header><div><h1>Namens-Challenge</h1><p id="eventTitle">Veranstaltungsleitung</p></div></header>
<main><p id="error" role="alert" hidden></p>
<section><h2>Training starten</h2><form id="training">
<label>Vorname des Kindes<input name="name" maxlength="64" required autocomplete="off" placeholder="z. B. Jule"></label>
<small>Bis zu 24 Morsebuchstaben. Ä, Ö, Ü und ß werden als AE, OE, UE und SS gemorst. Leerzeichen und Bindestriche trennen Namensteile.</small>
<div class="pair"><label>Tempo (WPM)<input name="wpm" type="number" min="5" max="40" value="12" required></label>
<label>Wiederholungen je Buchstabe<input name="repeats" type="number" min="1" max="10" value="2" required></label></div>
<button class="primary" id="start" disabled>Training starten</button></form></section>
<section aria-labelledby="live"><h2 id="live">Live-Status</h2><p id="phase">Verbindung wird aufgebaut …</p><p id="who"></p>
<progress id="progress" max="1" value="0" aria-label="Lernfortschritt"></progress><p id="counts"></p><p id="feedback"></p>
<div class="actions"><button id="abort" disabled>Training abbrechen</button><button id="retry" hidden>Speichern erneut versuchen</button></div></section>
<details><summary>Veranstaltungsdaten</summary><form id="settings"><div class="pair">
<label>Veranstaltungsname<input name="event" maxlength="80" required></label><label>Datum<input name="date" type="date"></label>
<label>Ortsverband<input name="club" maxlength="64"></label><label>Rufzeichen<input name="call" maxlength="16"></label></div>
<button>Veranstaltungsdaten speichern</button><small id="saved" role="status"></small></form></details>
<section class="wide"><h2>Bestandene Teilnehmer</h2><a class="link" href="/api/participants.csv" download>CSV exportieren</a>
<ul id="people"></ul></section></main>
<script>
'use strict';
const el=id=>document.getElementById(id);
let version=null,busy=false;
function warn(msg){el('error').textContent=msg;el('error').hidden=!msg}
async function api(path,method='GET',body){
 const opt={method,cache:'no-store'};if(method!=='GET')opt.headers={'X-Challenge':'1'};
 if(body)opt.body=new URLSearchParams(new FormData(body));
 const r=await fetch(path,opt);const data=await r.json();if(!r.ok)throw Error(data.error||'Anfrage fehlgeschlagen');return data
}
async function people(){
 const rows=await api('/api/participants');const ul=el('people');ul.replaceChildren();
 if(!rows.length){ul.textContent='Noch keine bestandenen Teilnehmer.';return}
 for(const p of rows){const li=document.createElement('li'),name=document.createElement('span'),a=document.createElement('a'),b=document.createElement('button');
 name.textContent=p.name;a.className='link';a.href='/urkunde?id='+encodeURIComponent(p.id);a.target='_blank';a.rel='noopener';a.textContent='Urkunde';
 b.textContent='Löschen';b.onclick=()=>{if(confirm('Teilnahme von '+p.name+' dauerhaft löschen?'))action(()=>api('/api/participants/'+p.id,'DELETE'))};
 li.append(name,a,b);ul.append(li)}
}
async function refresh(){
 const s=await api('/api/status');el('phase').textContent=s.status;el('who').textContent=s.name;
 el('progress').max=s.total||1;el('progress').value=s.correct;
 el('counts').textContent=s.total?s.correct+' von '+s.total+' Zeichen richtig · '+s.errors+' Fehlversuche':'';
 el('feedback').textContent=s.storage?s.feedback:'Teilnehmerspeicher nicht verfügbar.';
 el('start').disabled=!s.storage||![0,6].includes(s.phase);
 el('abort').disabled=[0,5,6].includes(s.phase);el('retry').hidden=s.phase!==7;
 if(s.storage&&s.version!==version){await people();version=s.version}
}
async function action(fn){
 if(busy)return;busy=true;try{warn('');await fn();await refresh()}catch(e){warn(e.message)}finally{busy=false}
}
el('training').onsubmit=e=>{e.preventDefault();action(()=>api('/api/training','POST',el('training')))};
el('abort').onclick=()=>action(()=>api('/api/training','DELETE'));
el('retry').onclick=()=>action(()=>api('/api/retry','POST'));
function title(c){el('eventTitle').textContent=[c.event,c.date,c.club,c.call].filter(Boolean).join(' · ')}
el('settings').onsubmit=e=>{e.preventDefault();action(async()=>{title(await api('/api/event','POST',el('settings')));el('saved').textContent='Gespeichert.'})};
let loaded=false;
async function poll(){
 if(!busy){try{
 if(!loaded){const c=await api('/api/event');for(const [k,v] of Object.entries(c))el('settings').elements[k].value=v;title(c);loaded=true}
 await refresh();
 }catch(e){el('phase').textContent='Verbindung unterbrochen';el('start').disabled=true;el('abort').disabled=true;version=null}}
 setTimeout(poll,900)
}
poll();
</script></html>)HTML";

const char certificate[] PROGMEM = R"HTML(<!doctype html>
<html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Urkunde · Namens-Challenge</title>
<style>
*{box-sizing:border-box}body{margin:0;padding:1rem;background:#e6ebef;color:#142e47;font:1.05rem/1.5 system-ui,sans-serif}
nav,article{max-width:210mm;margin:0 auto}nav{padding-bottom:1rem}button{padding:.7em 1.2em;border:0;border-radius:.5em;background:#175ea9;color:white;font:inherit}
article{background:white;text-align:center;padding:clamp(1rem,5vw,4rem);min-height:75vh;border:3px double #7793a4;overflow-wrap:anywhere}
h1{font:clamp(3rem,9vw,5rem) Georgia,serif;margin:.2em 0;color:#173c55}h2{font:clamp(2rem,7vw,3.5rem) Georgia,serif}
code{display:block;white-space:normal;font:bold clamp(1.1rem,4vw,1.7rem) monospace;line-height:1.6;color:#164c7a}
footer{margin:4rem auto 0;border-top:1px solid #486175;padding-top:.5rem;max-width:15rem}
@page{size:A4 portrait;margin:14mm}@media print{body{padding:0;background:white}nav{display:none}article{width:100%;min-height:258mm;padding:18mm 12mm;break-inside:avoid}footer{margin-top:28mm}}
</style><nav><button id="print" disabled>Urkunde drucken</button></nav>
<article><p id="event"></p><h1>Urkunde</h1><p>Namens-Challenge</p><h2 id="name"></h2>
<p id="result">Urkunde wird geladen …</p><code id="code"></code><p id="where"></p><footer>Unterschrift</footer></article>
<script>
const el=id=>document.getElementById(id);
(async()=>{try{const id=new URLSearchParams(location.search).get('id')||'';
const r=await fetch('/api/participants/'+encodeURIComponent(id),{cache:'no-store'});if(!r.ok)throw Error();
const p=await r.json(),e=p.eventInfo;el('event').textContent=e.event;el('name').textContent=p.name;
el('result').textContent='hat den eigenen Namen erfolgreich gemorst.';el('code').textContent=p.morse;
el('where').textContent=[e.date,e.club,e.call].filter(Boolean).join(' · ');el('print').disabled=false;
el('print').onclick=()=>window.print()}catch{el('result').textContent='Die Urkunde ist nicht verfügbar.'}})();
</script></html>)HTML";
