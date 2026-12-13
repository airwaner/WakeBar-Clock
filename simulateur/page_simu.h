// Page du simulateur : la façade dessinée aux cotes de docs/technique/implantation.md, un
// panneau de commande, et la vraie page de réglage du firmware dans un cadre.
#pragma once

static const char PAGE_SIMU[] = R"HTML(<!doctype html>
<html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>WakeBar Clock — simulateur</title>
<style>
:root{--fond:#101216;--carte:#1a1d23;--texte:#e8e6e1;--doux:#9a968d;--accent:#ffb347;--bord:#2c3038;--ko:#e5645a}
*{box-sizing:border-box}
body{margin:0;background:var(--fond);color:var(--texte);font:15px/1.45 system-ui,sans-serif}
main{max-width:1180px;margin:0 auto;padding:16px}
h1{font-size:1.25rem;margin:4px 0 2px}
h2{font-size:.8rem;margin:0 0 8px;color:var(--doux);text-transform:uppercase;letter-spacing:.06em;font-weight:600}
.doux{color:var(--doux);font-size:.85rem}
#scene{background:#000;border-radius:14px;padding:18px;margin:12px 0;border:1px solid var(--bord)}
canvas{display:block;width:100%;height:auto;border-radius:10px}
.grille{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:12px}
.bloc{background:var(--carte);border:1px solid var(--bord);border-radius:12px;padding:12px 14px}
label{display:block;margin:8px 0 2px;font-size:.9rem}
input,select,button{font:inherit;color:inherit}
input[type=range]{width:100%;accent-color:var(--accent)}
input[type=time],input[type=date],select{padding:6px 8px;border-radius:8px;border:1px solid var(--bord);background:var(--fond)}
button{padding:7px 11px;border-radius:8px;border:1px solid var(--bord);background:var(--fond);cursor:pointer;margin:3px 4px 3px 0}
button.fort{background:var(--accent);color:#1a1205;border-color:var(--accent);font-weight:600}
.ligne{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:6px 0}
.ligne input[type=checkbox]{width:18px;height:18px;accent-color:var(--accent)}
.grand{font-size:1.9rem;font-weight:600;font-variant-numeric:tabular-nums}
.val{font-variant-numeric:tabular-nums}
.ko{color:var(--ko)}
table{border-collapse:collapse;width:100%}td{padding:2px 0}td:last-child{text-align:right;font-variant-numeric:tabular-nums}
iframe{width:100%;height:900px;border:1px solid var(--bord);border-radius:12px;background:var(--carte);margin-top:12px}
</style></head><body><main>
<h1>WakeBar Clock — simulateur</h1>
<div class="doux">Le vrai cœur du firmware tourne sur ce PC. Ce que montre la façade est ce que calculera la carte ; le rendu optique (diffuseur, cavités) est une approximation.</div>

<div id="scene"><canvas id="c" width="1216" height="512"></canvas></div>

<div class="grille">
<div class="bloc"><h2>Heure simulée</h2>
<div class="grand" id="heure">--:--:--</div>
<div class="doux" id="date"></div>
<div class="ligne"><input type="time" id="i_heure"><input type="date" id="i_date"></div>
<div class="ligne"><button data-saut="-3600">−1 h</button><button data-saut="-600">−10 min</button><button data-saut="600">+10 min</button><button data-saut="3600">+1 h</button></div>
<div class="ligne">Vitesse <select id="vitesse"><option value="0">pause</option><option value="1" selected>× 1</option><option value="60">× 60</option><option value="300">× 300</option><option value="900">× 900</option></select>
<button id="reel">Heure réelle</button></div>
<div class="ligne"><input type="checkbox" id="connue" checked><label for="connue" style="margin:0">heure connue</label>
<input type="checkbox" id="validee" checked><label for="validee" style="margin:0">validée (NTP ou RTC)</label></div>
</div>

<div class="bloc"><h2>Capteurs</h2>
<label>Lumière ambiante : <span class="val" id="v_lux"></span></label><input type="range" id="lux" min="0" max="100" value="79">
<div class="ligne"><button data-lux="0.5">Nuit noire</button><button data-lux="4">Veilleuse</button><button data-lux="40">Pénombre</button><button data-lux="400">Plein jour</button></div>
<div class="ligne"><input type="checkbox" id="lux_ok" checked><label for="lux_ok" style="margin:0">capteur de lumière présent</label></div>
<label>Tension USB : <span class="val" id="v_vbus"></span></label><input type="range" id="vbus" min="440" max="520" value="500">
<div class="ligne"><button class="fort" data-tap="2">Double tapotement</button><button class="fort" data-tap="3">Triple tapotement</button><button id="b_maj_simu">Mise à jour (animation)</button></div>
<div class="doux">La bascule jour / nuit attend 3 s de confirmation, comme sur la carte.</div>
</div>

<div class="bloc"><h2>État</h2>
<table>
<tr><td>Phase</td><td id="e_phase"></td></tr>
<tr><td>Nuit</td><td id="e_nuit"></td></tr>
<tr><td>Profil</td><td id="e_profil"></td></tr>
<tr><td>Ambiance</td><td id="e_amb"></td></tr>
<tr><td>Plafond de courant</td><td id="e_plafond"></td></tr>
<tr><td>Courant estimé</td><td id="e_courant"></td></tr>
<tr><td>Écrêtage</td><td id="e_echelle"></td></tr>
</table>
<label>Exposition de l'aperçu : <span class="val" id="v_expo"></span></label><input type="range" id="expo" min="0" max="40" value="0">
<div class="doux">Éclaircit le dessin pour examiner les niveaux de nuit. N'agit pas sur le firmware.</div>
</div>
</div>

<iframe src="/page" title="Page de réglage du firmware"></iframe>
</main>
<script>
const $=i=>document.getElementById(i);
const cv=$('c'),g=cv.getContext('2d'),S=8; // 8 pixels par millimètre, carte de 152 × 64 mm
const X=m=>m*S,Y=m=>(64-m)*S;
// Géométrie de docs/technique/implantation.md (millimètres, Y vers le haut)
const DIGITS=[41,62,90,111],CY=36;
const SEG=[[0,11.5,1],[6.5,5.75,0],[6.5,-5.75,0],[0,-11.5,1],[-6.5,-5.75,0],[-6.5,5.75,0],[0,0,1]]; // dx, dy, horizontal
const LETTRES=['D','S','V','J','M','M','L']; // ordre de la chaîne : D71 = dimanche … D77 = lundi
let expo=1,trame=null;
function couleur(i){
  if(!trame)return null;const m=trame.max,l=trame.leds,q=(i>=30&&i<70)?0.33:1; // les 2020 de la frise sortent ~3 fois moins de lumière
  const c=k=>Math.round(255*Math.pow(Math.min(1,expo*q*l[i*3+k]/m),1/2.2));
  const r=c(0),v=c(1),b=c(2);return (r+v+b)?[r,v,b]:null}
function barre(x,y,w,h,coul){
  const r=Math.min(w,h)/2;g.beginPath();g.roundRect(X(x)-w*S/2,Y(y)-h*S/2,w*S,h*S,r*S);
  if(coul){const css='rgb('+coul+')',lum=Math.max(...coul)/255;g.shadowColor=css;g.shadowBlur=26*lum+4;g.fillStyle=css;g.fill();g.shadowBlur=0}
  else{g.fillStyle='#14161b';g.fill()}}
function dessiner(){
  g.globalCompositeOperation='source-over';g.fillStyle='#08090b';g.fillRect(0,0,cv.width,cv.height);
  g.globalCompositeOperation='lighter';
  // Digits
  for(let d=0;d<4;d++){const base=d<2?d*7:16+(d-2)*7;
    for(let s=0;s<7;s++){const [dx,dy,h]=SEG[s];barre(DIGITS[d]+dx,CY+dy,h?11:3.4,h?3.4:9.4,couleur(base+s))}}
  barre(76,41,3.6,3.6,couleur(14));barre(76,31,3.6,3.6,couleur(15));
  // Frise : 40 cellules au pas de 3,4 mm
  for(let n=0;n<40;n++)barre(9.7+3.4*n,7,3.0,5.5,couleur(30+n));
  // Jours
  g.font='600 '+5.2*S+'px system-ui,sans-serif';g.textAlign='center';g.textBaseline='middle';
  for(let k=0;k<7;k++){const coul=couleur(70+k),x=X(121-15*k),y=Y(58);
    if(coul){const css='rgb('+coul+')';g.shadowColor=css;g.shadowBlur=18*Math.max(...coul)/255+3;g.fillStyle=css}else{g.shadowBlur=0;g.fillStyle='#14161b'}
    g.fillText(LETTRES[k],x,y);g.shadowBlur=0}
  // Fenêtre du capteur de lumière (U8)
  g.globalCompositeOperation='source-over';g.strokeStyle='#22252c';g.lineWidth=1;g.strokeRect(X(137)-3.4*S,Y(58)-1.2*S,6.8*S,2.4*S)}
const PHASES={jour:'journée',dodo:'dodo',reveil:'peut se réveiller',lever:'peut se lever'},PROFILS=['semaine','week-end','vacances'];
let saisie=0;
function afficher(t){
  $('heure').textContent=t.heure;$('date').textContent=t.jour+' '+t.date+(t.demo?' · démonstration × '+t.vitesse:t.vitesse!=1?' · × '+t.vitesse:'');
  if(Date.now()>saisie){if(document.activeElement!==$('i_heure'))$('i_heure').value=t.heure.slice(0,5);if(document.activeElement!==$('i_date'))$('i_date').value=t.date;
    if(document.activeElement!==$('vitesse')&&[...$('vitesse').options].some(o=>o.value==t.vitesse))$('vitesse').value=t.vitesse}
  $('e_phase').textContent=PHASES[t.phase];
  $('e_nuit').textContent=t.nuit.coucher+' → '+t.nuit.reveil+' → '+t.nuit.lever+(t.grasse_matinee?' (+1 h)':'');
  $('e_profil').textContent=PROFILS[t.profil];
  $('e_amb').textContent=(t.sombre?'sombre':'clair')+' · teinte '+Math.round(t.teinte*100)+' % blanc';
  $('e_plafond').textContent=t.plafond+' mA';
  $('e_courant').textContent=(t.courant+t.fixe)+' mA dont '+t.courant+' de lumière';
  $('e_echelle').textContent=t.echelle<0.999?'× '+t.echelle.toFixed(2):'aucun';$('e_echelle').className=t.echelle<0.999?'ko':''}
async function boucle(){
  for(;;){
    try{trame=await (await fetch('/sim/trame')).json();afficher(trame);dessiner()}catch(e){$('date').textContent='simulateur arrêté'}
    await new Promise(f=>setTimeout(f,40))}}
function commander(d){saisie=Date.now()+600;return fetch('/sim/commande',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(d)})}
const luxDe=v=>Math.pow(10,-1+v/100*4),curseurDe=l=>(Math.log10(l)+1)*25;
function majLux(){const l=luxDe($('lux').value);$('v_lux').textContent=(l<10?l.toFixed(1):Math.round(l))+' lx';return l}
$('lux').oninput=()=>commander({lux:majLux().toFixed(2)});
for(const b of document.querySelectorAll('[data-lux]'))b.onclick=()=>{$('lux').value=curseurDe(+b.dataset.lux);majLux();commander({lux:b.dataset.lux})};
$('vbus').oninput=()=>{const v=$('vbus').value/100;$('v_vbus').textContent=v.toFixed(2)+' V';commander({vbus:v})};
$('lux_ok').onchange=e=>commander({lux_ok:e.target.checked?1:0});
$('connue').onchange=e=>commander({connue:e.target.checked?1:0});
$('validee').onchange=e=>commander({validee:e.target.checked?1:0});
$('vitesse').onchange=e=>commander({vitesse:e.target.value});
$('reel').onclick=()=>commander({reel:1});
$('i_heure').onchange=e=>{if(e.target.value)commander({heure:e.target.value})};
$('i_date').onchange=e=>{if(e.target.value)commander({date:e.target.value})};
for(const b of document.querySelectorAll('[data-saut]'))b.onclick=()=>commander({saut:b.dataset.saut});
for(const b of document.querySelectorAll('[data-tap]'))b.onclick=()=>commander({tap:b.dataset.tap});
document.getElementById('b_maj_simu').onclick=()=>commander({maj:'1'});
$('expo').oninput=()=>{expo=Math.pow(10,$('expo').value/20);$('v_expo').textContent='× '+expo.toFixed(expo<10?1:0);dessiner()};
majLux();$('vbus').oninput();$('expo').oninput();boucle();
</script></body></html>
)HTML";
