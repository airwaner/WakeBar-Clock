// Page de réglage, servie telle quelle par reseau.cpp. Une seule page, sans dépendance
// externe : elle doit fonctionner sur le point d'accès de l'appareil, sans Internet.
//
// Organisation en onglets (v0.7.4, choix de conception) : un en-tête (heure, état) et une barre
// d'onglets fixe en bas d'écran ; chaque onglet tient sur un écran de téléphone, sauf
// « Plus » (réglages techniques). Les clés envoyées à /api/reglages sont inchangées.
#pragma once
#include <Arduino.h>

// Manifeste du raccourci « écran d'accueil » (servi en /manifest.json, icône en /icone.png).
static const char MANIFESTE[] PROGMEM = R"JSON({"name":"WakeBar Clock","short_name":"WakeBar","start_url":"/","display":"standalone","background_color":"#14161a","theme_color":"#14161a","icons":[{"src":"/icone.png","sizes":"192x192","type":"image/png","purpose":"any"}]})JSON";

static const char PAGE_WEB[] PROGMEM = R"HTML(<!doctype html>
<html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>WakeBar Clock</title>
<link rel="manifest" href="/manifest.json"><link rel="icon" href="/icone.png"><link rel="apple-touch-icon" href="/icone.png">
<meta name="apple-mobile-web-app-title" content="WakeBar"><meta name="theme-color" content="#14161a">
<style>
:root{--fond:#14161a;--carte:#1e2127;--texte:#e8e6e1;--doux:#9a968d;--accent:#ffb347;--vert:#5fd38d;--rouge:#e5645a;--bord:#30343c}
@media(prefers-color-scheme:light){:root{--fond:#f4f2ee;--carte:#fff;--texte:#22242a;--doux:#6b675f;--accent:#b8650a;--vert:#1f8a4c;--rouge:#b93a30;--bord:#dcd8d0}}
*{box-sizing:border-box}
body{margin:0;background:var(--fond);color:var(--texte);font:15px/1.4 system-ui,sans-serif}
main{max-width:640px;margin:0 auto;padding:8px 14px 66px}
h2{font-size:1rem;margin:0 0 8px}
h3{font-size:.9rem;margin:7px 0 3px;color:var(--doux);font-weight:600}
section{background:var(--carte);border:1px solid var(--bord);border-radius:12px;padding:10px 14px;margin:8px 0}
.doux{color:var(--doux);font-size:.85rem}
.ok{color:var(--vert)}.ko{color:var(--rouge)}
/* en-tête */
#tete{display:flex;align-items:center;gap:12px}
#heure{font-size:2.3rem;font-weight:600;font-variant-numeric:tabular-nums;line-height:1}
.pastille{display:inline-block;padding:1px 8px;border-radius:99px;border:1px solid var(--bord);font-size:.78rem;margin:2px 3px 2px 0}
#nuit{margin-top:4px}
/* onglets */
.onglet[hidden]{display:none}
#barre{position:fixed;left:0;right:0;bottom:0;display:flex;background:var(--carte);border-top:1px solid var(--bord);z-index:4;padding-bottom:env(safe-area-inset-bottom)}
#barre button{flex:1;margin:0;border:0;border-radius:0;background:none;padding:7px 2px 6px;font-size:.72rem;color:var(--doux);display:flex;flex-direction:column;align-items:center;gap:1px}
#barre button span{font-size:1.25rem;line-height:1.2}
#barre button.actif{color:var(--accent);font-weight:600}
/* formulaires */
table{width:100%;border-collapse:collapse}
th,td{padding:2px 3px;text-align:left;font-weight:400}
td input[type=time]{padding:3px 6px}
th{color:var(--doux);font-size:.8rem}
label{display:block;margin:8px 0 2px}
input,select,button{font:inherit;color:inherit}
input[type=time],input[type=text],input[type=password],input[type=number],input[type=date],select{width:100%;padding:7px;border-radius:8px;border:1px solid var(--bord);background:var(--fond)}
input[type=range]{width:100%;accent-color:var(--accent);margin:2px 0}
input[type=color]{width:46px;height:30px;padding:2px;border-radius:8px;border:1px solid var(--bord);background:var(--fond);vertical-align:middle}
input[type=checkbox]{width:19px;height:19px;accent-color:var(--accent);flex:none}
.ligne{display:flex;align-items:center;gap:10px;margin:6px 0}
.ligne label{margin:0;flex:1}
.jours{display:flex;flex-wrap:wrap;gap:4px 9px}
.jours label{display:flex;align-items:center;gap:4px;margin:0;white-space:nowrap}
button{padding:8px 13px;border-radius:8px;border:1px solid var(--bord);background:var(--fond);cursor:pointer;margin:4px 6px 4px 0}
button.fort{background:var(--accent);color:#1a1205;border-color:var(--accent);font-weight:600}
details summary{cursor:pointer;font-weight:600}
details.aide{display:inline}
details.aide summary{display:inline-block;list-style:none;width:20px;height:20px;border-radius:50%;border:1px solid var(--bord);text-align:center;font-size:.78rem;line-height:18px;color:var(--doux);font-weight:600}
details.aide summary::-webkit-details-marker{display:none}
details.aide[open] p{display:block}
.titre{display:flex;align-items:center;justify-content:space-between;gap:8px}
.titre h2{margin:0}
.aide-texte{margin:6px 0 0}
#msg{position:fixed;left:50%;bottom:76px;transform:translateX(-50%);background:var(--texte);color:var(--fond);padding:7px 15px;border-radius:99px;opacity:0;transition:opacity .3s;pointer-events:none;z-index:6}
#msg.vu{opacity:.95}
/* tutoriel plein écran */
#tuto{position:fixed;inset:0;background:var(--fond);z-index:8;overflow:auto}
#tuto main{display:flex;flex-direction:column;min-height:100vh;padding-bottom:16px}
/* accueil de première configuration */
#accueil{border-color:var(--accent)}
#accueil ol{margin:6px 0 0;padding-left:20px}#accueil li{margin:0 0 10px}
#accueil code{font-size:.85rem}
#t_num{color:var(--doux);font-size:.9rem;margin-top:6px}
#t_titre{font-size:1.6rem;margin:4px 0 12px}
#t_phrase{font-size:1.25rem;font-style:italic;line-height:1.5;background:var(--carte);border:1px solid var(--bord);border-radius:12px;padding:16px;margin:0 0 12px}
#t_bravo{font-size:1.3rem;font-weight:700;color:var(--vert);margin:6px 0}
.t_nav{display:flex;gap:10px;margin-top:auto;padding-top:16px}
.t_nav button{flex:1;padding:18px 8px;font-size:1.1rem;margin:0}
</style></head><body><main>

<div id="tete"><div id="heure">--:--</div><div id="pastilles"></div></div>
<div class="doux" id="nuit"></div>

<!-- ============ Accueil de première configuration (v0.7.7) ============ -->
<section id="accueil" hidden>
<h2>Bienvenue ! Le réveil est installé.</h2>
<ol>
<li><b>Montrez-le à votre enfant.</b> Le tutoriel vous souffle quoi dire pendant que l'enfant regarde le réveil (5 à 8 minutes, dans la pénombre).<br><button class="fort" id="b_acc_tuto">Faire le tutoriel</button></li>
<li><b>Protégez les réglages</b> par un mot de passe (sans identifiant), pour que l'enfant ou un visiteur ne puisse rien changer. Facultatif. Oublié ? Débranchez et rebranchez le réveil 3 fois de suite, à chaque fois pendant « HELLO » : il affiche « PASS » et le mot de passe est effacé.
<div class="ligne"><input type="password" id="acc_mdp" maxlength="31" placeholder="mot de passe" style="flex:1"><button id="b_acc_mdp" style="margin:0">Enregistrer</button></div></li>
<li><b>Gardez cette page sous la main.</b> <span id="acc_ecran"></span><br><span class="doux">Adresse conseillée : <a id="acc_adr"></a> <span id="acc_ip"></span>. Si elle ne s'ouvre pas sur ce téléphone, ajoutez simplement la page actuelle ; dans ce cas, réservez l'adresse du réveil dans la box, sinon elle peut changer.</span></li>
</ol>
<div class="ligne" style="margin:0"><button id="b_acc_tard" style="margin:0">Plus tard</button><button id="b_acc_fin" style="margin:0">C'est fait, ne plus afficher</button></div>
</section>

<!-- ======================= Rythme ======================= -->
<div class="onglet" id="o_rythme">
<section>
<div class="titre"><h2>Horaires</h2><details class="aide"><summary>?</summary></details></div>
<p class="doux aide-texte" hidden>Sieste : cochez les types de journée où elle a lieu ; elle apparaît sur la frise de jour, dans sa couleur, à sa place. Les jours non cochés suivent la colonne « Sans école ». Le profil est celui du matin : la nuit qui précède un jour sans école suit « Sans école », coucher de la veille compris. Grasse matinée : lever décalé d'une heure le lendemain ; sans téléphone, trois tapotements sur le réveil, le soir. Exceptions : pour un pont, une journée sans classe ou un enfant malade, imposez le type du prochain matin (horaires de la nuit qui le précède, coucher compris) ; imposez ou supprimez la sieste du jour. Elles s'effacent d'elles-mêmes le lendemain.</p>
<table>
<tr><th></th><th>Jours d'école</th><th>Sans école</th></tr>
<tr><td>Coucher</td><td><input type="time" id="s_coucher"></td><td><input type="time" id="w_coucher"></td></tr>
<tr><td>Peut se réveiller</td><td><input type="time" id="s_reveil"></td><td><input type="time" id="w_reveil"></td></tr>
<tr><td>Peut se lever</td><td><input type="time" id="s_lever"></td><td><input type="time" id="w_lever"></td></tr>
</table>
<h3>Jours d'école</h3><div id="jours_ecole" class="jours"></div>
<div class="ligne" style="margin:7px 0 4px"><input type="checkbox" id="vacances"><label for="vacances">Vacances : horaires « Sans école »</label></div>
<select id="zone">
<option value="A">Zone A (Bordeaux, Lyon, Grenoble…)</option>
<option value="B">Zone B (Rennes, Nantes, Lille, Normandie…)</option>
<option value="C">Zone C (Paris, Créteil, Toulouse…)</option></select>
<p class="doux" id="vac_etat" style="margin:4px 0 0"></p>
<div class="ligne" style="margin:10px 0 0"><h3 style="margin:0">Sieste</h3><div id="sieste_jours" class="jours"></div></div>
<div class="ligne" id="sieste_h" style="margin:4px 0 0"><span class="doux">de</span><input type="time" id="sieste_debut" style="flex:1"><span class="doux">pendant</span><input type="number" id="sieste_duree" min="10" max="300" style="flex:1"><span class="doux">min</span></div>
<div class="ligne" style="margin:10px 0 0"><button class="fort" id="b_gm" style="margin:0">Grasse matinée : +1 h</button><span class="doux" id="gm_etat"></span></div>
<h3>Exceptions</h3>
<div class="ligne" style="margin:4px 0 0"><label for="f_prochain" style="flex:1">Prochain matin</label><select id="f_prochain" style="flex:1"><option value="auto">Automatique</option><option value="ecole">Jour d'école</option><option value="sans">Sans école</option></select></div>
<div class="ligne" style="margin:4px 0 0"><label for="f_sieste" style="flex:1">Sieste aujourd'hui</label><select id="f_sieste" style="flex:1"><option value="auto">Selon le planning</option><option value="oui">Oui</option><option value="non">Non</option></select></div>
<p class="doux" id="f_etat" style="margin:4px 0 0"></p>
</section>
</div>

<!-- ======================= Affichage ======================= -->
<div class="onglet" id="o_affichage" hidden>
<section>
<div class="titre"><h2>Luminosité</h2><details class="aide"><summary>?</summary></details></div>
<p class="doux aide-texte" hidden>Le réveil montre le niveau en cours de réglage pendant quelques secondes. « Jour » à 100 % = le maximum conseillé derrière la façade. Le jour et la nuit sont décidés par le capteur de lumière (seuil dans « Plus »), pas par l'heure.</p>
<label>Jour <span class="doux" id="v_lum_jour"></span></label><input type="range" id="lum_jour" min="1" max="100" data-apercu="jour">
<label>Nuit <span class="doux" id="v_lum_nuit"></span></label><input type="range" id="lum_nuit" min="0" max="60" data-apercu="nuit">
<label>Après un double tapotement <span class="doux" id="v_lum_tap"></span></label><input type="range" id="lum_tap" min="1" max="100" data-apercu="tap">
<div class="ligne" style="margin:10px 0 0"><span class="doux" style="width:64px">Dans le noir</span><input type="checkbox" id="nuit_digits"><label for="nuit_digits">L'heure et le jour</label><input type="checkbox" id="nuit_frise"><label for="nuit_frise">La frise</label></div>
<div class="ligne"><span class="doux" style="width:64px">Le jour</span><input type="checkbox" id="frise_jour"><label for="frise_jour">La frise, jusqu'au coucher</label></div>
</section>
<section>
<h2>Animations</h2>
<label for="pts_mode">Deux-points</label>
<div class="ligne" style="margin:0"><select id="pts_mode" style="flex:1"><option value="0">Fixes</option><option value="1">Clignotent dans une pièce éclairée</option><option value="2">Clignotent dans le noir</option><option value="3">Clignotent toujours</option></select>
<input type="checkbox" id="pts_franc"><label for="pts_franc" style="flex:none">Franc</label></div>
<label for="frise_mode">Point blanc de la frise</label>
<div class="ligne" style="margin:0"><select id="frise_mode" style="flex:1.3"><option value="0">Fixe</option><option value="1">Respire en douceur</option><option value="2">Respire franchement</option></select>
<select id="cur_precis" style="flex:1"><option value="0">Diffus</option><option value="1">Précis (1 LED)</option></select></div>
</section>
</div>

<!-- ======================= Couleurs ======================= -->
<div class="onglet" id="o_couleurs" hidden>
<section>
<div class="titre"><h2>Couleurs</h2><details class="aide"><summary>?</summary></details></div>
<p class="doux aide-texte" hidden>Rien de coché : blanc chaud. Pendant la nuit, les chiffres prennent toujours la couleur de la frise (rouge, jaune, vert), et pendant la sieste celle de la sieste. En réglant une couleur, le réveil la montre quelques secondes. Lettre du jour : « Sans école » = jours non cochés dans le rythme, « Vacances » = calendrier scolaire.</p>
<div id="jeu0"></div>
<div class="ligne"><label style="flex:1">Point blanc de la frise</label><span class="doux">jour</span><input type="color" id="cur_jour"><span class="doux">nuit</span><input type="color" id="cur_nuit"></div>
<div class="ligne"><label style="flex:1">Sieste (frise et chiffres)</label><input type="color" id="c_sieste"></div>
<h3>Dégradé sur les chiffres (hors nuit)</h3>
<div id="degrades"></div>
</section>
</div>

<!-- ======================= Enfant ======================= -->
<div class="onglet" id="o_enfant" hidden>
<section>
<h2>Tutoriel parent / enfant</h2>
<p class="doux" style="margin:0 0 4px">Expliquez le réveil à votre enfant en le lui montrant pas à pas : le téléphone vous souffle quoi dire, l'enfant regarde le réveil. 5 à 8 minutes, de préférence dans la pénombre. Aucun réglage n'est modifié.</p>
<label for="t_prenom">Prénom de l'enfant (facultatif)</label><input type="text" id="t_prenom" maxlength="20">
<p style="margin:10px 0 0"><button class="fort" id="b_tuto">Commencer le tutoriel</button></p>
</section>
<section>
<h2>Démonstration</h2>
<p class="doux" style="margin:0 0 4px">La prochaine nuit, ou une journée, en accéléré.</p>
<button data-demo="300">Nuit 2 min</button><button data-demo="900">Nuit 45 s</button><button data-demo="600" data-jour="1">Journée 1 min</button><button data-demo="0">Arrêter</button><button id="b_tap">Réveiller l'affichage</button>
</section>
</div>

<!-- ======================= Wi-Fi et heure ======================= -->
<div class="onglet" id="o_wifi" hidden>
<section>
<div class="titre"><h2>Wi-Fi</h2><details class="aide"><summary>?</summary></details></div>
<p class="doux aide-texte" hidden>Jusqu'à 4 réseaux mémorisés (maison, famille, partage de connexion…), essayés à tour de rôle en commençant par le dernier qui a marché. Un cinquième remplace le plus ancien. WPS : appuyez sur le bouton, puis dans les 2 minutes sur le bouton WPS de la box ; le réveil redémarre sur ce réseau, reconnectez alors ce téléphone à la box et ouvrez <span id="adr_nom"></span>.</p>
<div id="wifi_liste"></div>
<div class="ligne"><select id="ssid_liste" style="flex:1"><option value="">recherche en cours…</option></select><button id="b_scan" style="margin:0">↻</button></div>
<input type="text" id="ssid" maxlength="32" autocapitalize="off" placeholder="ou nom du réseau" style="margin-top:6px">
<input type="password" id="mdp" maxlength="64" placeholder="mot de passe" style="margin-top:6px">
<p style="margin:6px 0 0"><button class="fort" id="b_wifi">Ajouter et redémarrer</button><button id="b_wps">WPS</button> <span class="doux" id="wps_etat"></span></p>
</section>
<section>
<div class="titre"><h2>Date et heure</h2><details class="aide"><summary>?</summary></details></div>
<p class="doux aide-texte" hidden>Sans Internet (point d'accès du réveil), quand l'heure est inconnue ou non confirmée, par exemple après une coupure sans pile. L'heure réglée est confirmée : le vert du matin fonctionne. Dès qu'Internet revient, l'heure se recale seule.</p>
<p style="margin:0"><button class="fort" id="b_heure_tel">Prendre l'heure de ce téléphone</button></p>
<div class="ligne"><input type="date" id="h_date" style="flex:1"><input type="time" id="h_heure" style="flex:1"><button id="b_heure" style="margin:0">Régler</button></div>
</section>
</div>

<!-- ======================= Plus ======================= -->
<div class="onglet" id="o_plus" hidden>
<section>
<h2>Réglages fins</h2>
<label>Frise par rapport aux chiffres <span class="doux" id="v_gain_frise"></span></label><input type="range" id="gain_frise" min="10" max="200">
<label>Lettres des jours par rapport aux chiffres <span class="doux" id="v_gain_jours"></span></label><input type="range" id="gain_jours" min="10" max="100">
<label>Durée du vert après « peut se lever » (minutes)</label><input type="number" id="duree_vert" min="0" max="600">
<div class="ligne"><div style="flex:1"><label>Seuil jour / nuit (lux)</label><input type="number" id="seuil_lux" min="0.1" max="500" step="0.1"></div><div style="flex:1"><label>Hystérésis (lux)</label><input type="number" id="hyst_lux" min="0" max="500" step="0.1"></div></div>
<p class="doux" style="margin:4px 0 0"><span id="lux_lu"></span> · sombre sous le seuil, éclairée au-dessus du seuil + hystérésis, après 3 s stables</p>
<label>Seuil de tapotement (1 pas = 15,6 mg ; plus bas = plus sensible)</label><input type="number" id="seuil_tap" min="5" max="127">
<label>Fuseau horaire (format POSIX ; vide = Europe/Paris)</label><input type="text" id="tz" maxlength="47">
<label>Nom sur le réseau (adresse http://nom.local)</label><input type="text" id="nom" maxlength="23">
<label>Mot de passe des réglages (sans identifiant ; vide = aucun) <span class="doux" id="mdp_etat"></span></label><input type="password" id="mdp_admin" maxlength="31" placeholder="inchangé">
<p style="margin:10px 0 0"><button id="b_reboot">Redémarrer</button><button id="b_usine">Réglages d'usine</button><button id="b_acc_revoir">Revoir l'accueil</button></p>
</section>
<section><details><summary>Home Assistant (MQTT) <span class="doux" id="mqtt_etat"></span></summary>
<p class="doux">Le réveil s'annonce tout seul dans Home Assistant (découverte MQTT) sous son nom réseau : luminosité en lux, ambiance (sombre / éclairée), phase, signal Wi-Fi. Il fonctionne de la même façon sans serveur.</p>
<div class="ligne" style="margin:7px 0 4px"><input type="checkbox" id="mqtt"><label for="mqtt">Envoyer à Home Assistant</label></div>
<div class="ligne"><div style="flex:3"><label>Serveur MQTT (adresse IP ou nom)</label><input type="text" id="mqtt_hote" maxlength="63"></div><div style="flex:1"><label>Port</label><input type="number" id="mqtt_port" min="1" max="65535"></div></div>
<label>Identifiant (vide = sans)</label><input type="text" id="mqtt_util" maxlength="31" autocomplete="off">
<label>Mot de passe <span class="doux" id="mqtt_mdp_etat"></span></label><input type="password" id="mqtt_mdp" maxlength="63" placeholder="inchangé" autocomplete="new-password">
</details></section>
<section><details><summary>Mise à jour du logiciel</summary>
<p class="doux">Fichier <code>firmware.bin</code> du firmware compilé.</p>
<input type="file" id="f_maj" accept=".bin">
<p><button id="b_maj">Envoyer</button> <span class="doux" id="maj_etat"></span></p>
</details></section>
<section><details><summary>État technique</summary><p class="doux" id="sous"></p><pre class="doux" id="tech" style="white-space:pre-wrap;margin:8px 0 0"></pre></details></section>
</div>

</main>
<nav id="barre">
<button data-onglet="rythme"><span>🌙</span>Rythme</button>
<button data-onglet="affichage"><span>☀️</span>Affichage</button>
<button data-onglet="couleurs"><span>🎨</span>Couleurs</button>
<button data-onglet="enfant"><span>🧒</span>Enfant</button>
<button data-onglet="wifi"><span>📶</span>Wi-Fi</button>
<button data-onglet="plus"><span>⚙️</span>Plus</button>
</nav>
<div id="tuto" hidden><main>
<div id="t_num"></div><h2 id="t_titre"></h2>
<div class="doux">À dire (avec vos mots) :</div>
<p id="t_phrase"></p>
<div class="doux">Ce que montre le réveil :</div>
<p id="t_montre"></p>
<div id="t_bravo" hidden>Bravo, double tapotement reçu !</div>
<div class="t_nav"><button id="t_prec">◀ Précédent</button><button class="fort" id="t_suiv">Suivant ▶</button></div>
<div class="t_nav" style="margin-top:0;padding-top:10px"><button id="t_rejouer">Rejouer</button><button id="t_quitter">Quitter</button></div>
</main></div><div id="msg"></div>
<script>
const $=i=>document.getElementById(i);
let tMsg,pret=false;
function dire(t){$('msg').textContent=t;$('msg').classList.add('vu');clearTimeout(tMsg);tMsg=setTimeout(()=>$('msg').classList.remove('vu'),2200)}
// Mot de passe seul, sans identifiant (v0.8.0) : gardé dans ce navigateur, envoyé dans l'en-tête
// X-Mdp ; demandé quand le réveil répond 401.
function lireMdp(){try{return localStorage.getItem('mdp')||''}catch(x){return ''}}
function garderMdp(m){try{if(m)localStorage.setItem('mdp',m);else localStorage.removeItem('mdp')}catch(x){}}
async function envoyerAvecMdp(url,options){
  for(let essai=0;essai<3;essai++){
    const r=await fetch(url,Object.assign({},options,{headers:Object.assign({},options.headers||{},{'X-Mdp':lireMdp()})}));
    if(r.status!==401)return r;
    const m=prompt(essai?'Mot de passe incorrect. Mot de passe du réveil :':'Mot de passe du réveil :');
    if(m===null)throw new Error('mot de passe requis');
    garderMdp(m)}
  throw new Error('mot de passe refusé')}
async function poster(url,donnees){
  const r=await envoyerAvecMdp(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(donnees||{})});
  if(!r.ok)throw new Error(r.status);return r.json().catch(()=>({}))}
// ---- Onglets : le dernier ouvert est mémorisé dans le navigateur ----
function ouvrir(nom,garder){
  for(const o of document.querySelectorAll('.onglet'))o.hidden=o.id!=='o_'+nom;
  for(const b of document.querySelectorAll('#barre button'))b.classList.toggle('actif',b.dataset.onglet===nom);
  window.scrollTo(0,0);
  if(garder!==false)try{localStorage.setItem('onglet',nom)}catch(x){}
  if(nom==='wifi')chercher()}
for(const b of document.querySelectorAll('#barre button'))b.onclick=()=>ouvrir(b.dataset.onglet);
// Aides « ? » : montrent le paragraphe qui suit le titre
for(const d of document.querySelectorAll('details.aide')){const p=d.closest('.titre').nextElementSibling;
  d.addEventListener('toggle',()=>{p.hidden=!d.open})}
const GROUPES=[['h','Heures'],['m','Minutes'],['p','Deux-points'],['l','Lettre du jour']];
const OPTIONS=['pts_franc'];
const FORMES=['Aucun','Gauche → droite','Haut → bas','Diagonale ↘','Diagonale ↗','Circulaire, depuis le centre'];
$('degrades').innerHTML='<div class="ligne" style="margin:0"><select id="degrade" data-apercu="jour" style="flex:1">'+FORMES.map((f,i)=>'<option value="'+i+'">'+f+'</option>').join('')+'</select>'
  +'<span id="bloc_deg" hidden><input type="color" id="deg_debut" data-apercu="jour" title="Départ"> → <input type="color" id="deg_fin" data-apercu="jour" title="Arrivée"></span></div>';
OPTIONS.push('degrade','deg_debut','deg_fin');
const JOURS=['lun','mar','mer','jeu','ven','sam','dim'];
$('jours_ecole').innerHTML=JOURS.map((j,i)=>'<label><input type="checkbox" id="je'+i+'"> '+j+'</label>').join('');
{let h='';
  for(const [g,nom] of GROUPES){const c='c0'+g;
    if(g==='l'){  // lettre : une couleur par type de journée, une pour le jour et une pour la nuit
      const T=[['École',0],['Sans école',1],['Vacances',2]];
      h+='<div class="ligne"><input type="checkbox" id="'+c+'"><label for="'+c+'">'+nom+'</label></div>'
       +'<div id="z_'+c+'" hidden style="margin:0 0 4px 29px"><table style="width:auto"><tr><th></th>'+T.map(([t])=>'<th>'+t+'</th>').join('')+'</tr>'
       +[['j','jour','Jour'],['n','nuit','Nuit']].map(([s,m,t])=>'<tr><td class="doux">'+t+'</td>'+T.map(([x,k])=>'<td><input type="color" id="c'+k+'l'+s+'" data-apercu="'+m+'" data-jeu="'+k+'"></td>').join('')+'</tr>').join('')
       +'</table></div>';
      OPTIONS.push(c,'c0lj','c1lj','c2lj','c0ln','c1ln','c2ln');continue}
    h+='<div class="ligne"><input type="checkbox" id="'+c+'"><label for="'+c+'">'+nom+'</label><span id="z_'+c+'" hidden><input type="color" id="'+c+'j" data-apercu="jour"></span></div>';
    OPTIONS.push(c,c+'j')}
  $('jeu0').innerHTML=h}
function visibilite(){
  for(const [g] of GROUPES)$('z_c0'+g).hidden=!$('c0'+g).checked;
  $('bloc_deg').hidden=$('degrade').value==='0'}
const TYPES_SIESTE=['École','Sans école','Vacances'];
$('sieste_jours').innerHTML=TYPES_SIESTE.map((j,i)=>'<label><input type="checkbox" id="si'+i+'"> '+j+'</label>').join('');
function masqueSieste(){let m=0;for(let i=0;i<3;i++)if($('si'+i).checked)m|=1<<i;return m}
function visSieste(){$('sieste_h').style.opacity=(masqueSieste()||$('f_sieste').value==='oui')?1:.45}
for(let i=0;i<3;i++)$('si'+i).addEventListener('change',async()=>{visSieste();if(!pret)return;
  try{await poster('/api/reglages',{sieste:masqueSieste()});dire('Enregistré');rafraichir()}catch(x){dire('Échec : '+x.message)}});
function masqueEcole(){let m=0;for(let i=0;i<7;i++)if($('je'+i).checked)m|=1<<i;return m}
for(let i=0;i<7;i++)$('je'+i).addEventListener('change',async()=>{if(!pret)return;
  try{await poster('/api/reglages',{jours_ecole:masqueEcole()});dire('Enregistré');rafraichir()}catch(x){dire('Échec : '+x.message)}});
const CHAMPS=OPTIONS.concat(['frise_jour','cur_precis','cur_jour','cur_nuit','c_sieste','sieste_debut','sieste_duree','s_coucher','s_reveil','s_lever','w_coucher','w_reveil','w_lever','lum_jour','lum_nuit','lum_tap','nuit_digits','nuit_frise','vacances','zone','gain_frise','gain_jours','duree_vert','seuil_lux','hyst_lux','seuil_tap','tz','nom','mqtt','mqtt_hote','mqtt_port','mqtt_util']);
function valeur(e){return e.type==='checkbox'?(e.checked?'1':'0'):e.value}
// cur_precis est une liste « 0 / 1 » : réponse booléenne de l'API convertie à la lecture
function afficherCurseur(e){const v=$('v_'+e.id);if(v)v.textContent=e.value+' %'}
// Listes composées : une liste de la page = deux clés enregistrées
// Deux-points : clign_jour (pièce éclairée) et clign_nuit (noir). Frise : frise_resp et frise_franc.
function lireComposes(r){
  $('pts_mode').value=String((r.clign_jour?1:0)+(r.clign_nuit?2:0));
  $('frise_mode').value=r.frise_resp?(r.frise_franc?'2':'1'):'0'}
$('pts_mode').addEventListener('change',async()=>{if(!pret)return;const v=+$('pts_mode').value;
  try{await poster('/api/reglages',{clign_jour:(v&1)?'1':'0',clign_nuit:(v&2)?'1':'0'});dire('Enregistré')}catch(x){dire('Échec : '+x.message)}});
$('frise_mode').addEventListener('change',async()=>{if(!pret)return;const v=+$('frise_mode').value;
  try{await poster('/api/reglages',{frise_resp:v?'1':'0',frise_franc:v===2?'1':'0'});dire('Enregistré')}catch(x){dire('Échec : '+x.message)}});
async function chargerReglages(){
  const r=await (await fetch('/api/reglages')).json();
  for(const c of CHAMPS){const e=$(c);if(!e||r[c]===undefined)continue;if(e.type==='checkbox')e.checked=!!r[c];else e.value=typeof r[c]==='boolean'?(r[c]?'1':'0'):r[c];afficherCurseur(e)}
  for(let i=0;i<7;i++)$('je'+i).checked=!!((r.jours_ecole>>i)&1);
  for(let i=0;i<3;i++)$('si'+i).checked=!!((r.sieste>>i)&1);visSieste();
  $('mdp_etat').textContent=r.mdp?'· défini':'· aucun';
  if($('mqtt_mdp_etat'))$('mqtt_mdp_etat').textContent=r.mqtt_mdp?'· défini':'· aucun';
  lireComposes(r);visibilite();pret=true}
const attente={};
function envoyer(e){
  clearTimeout(attente[e.id]);
  attente[e.id]=setTimeout(async()=>{try{await poster('/api/reglages',{[e.id]:valeur(e)});dire('Enregistré');
    if(e.id==='mdp_admin'){garderMdp(e.value);$('mdp_etat').textContent=e.value?'· défini':'· aucun';e.value=''}
    if(e.id==='mqtt_mdp'){$('mqtt_mdp_etat').textContent=e.value?'· défini':'· aucun';e.value=''}}catch(x){dire('Échec : '+x.message)}},(e.type==='range'||e.type==='color')?350:0)}
function apercu(e){const d={mode:e.dataset.apercu};if(e.dataset.jeu)d.jeu=e.dataset.jeu;poster('/api/apercu',d).catch(()=>{})}
for(const c of CHAMPS.concat(['mdp_admin','mqtt_mdp'])){const e=$(c);
  e.addEventListener('change',()=>{if(e.type==='checkbox'||e.tagName==='SELECT')visibilite();if(pret)envoyer(e);if(pret&&e.tagName==='SELECT'&&e.dataset.apercu)apercu(e)});
  if(e.type==='range'||e.type==='color')e.addEventListener('input',()=>{afficherCurseur(e);if(!pret)return;envoyer(e);if(e.dataset.apercu)apercu(e)})}
const PHASES={jour:'Journée',dodo:'Dodo',reveil:'Peut se réveiller',lever:'Peut se lever'};
const PROFILS=['jour d\'école','sans école','vacances'];
function pastille(t,c){return '<span class="pastille '+(c||'')+'">'+t+'</span>'}
let premierEtat=true;
async function rafraichir(){
  let s;try{s=await (await fetch('/api/etat')).json()}catch(x){$('pastilles').innerHTML=pastille('réveil injoignable','ko');return}
  $('sous').textContent='Version '+s.version+' · '+(s.wifi.connecte?s.wifi.ssid+' · '+s.wifi.ip:'point d\'accès '+s.wifi.ap_nom);
  $('heure').textContent=s.connue?s.heure.slice(0,5):'--:--';
  let p=pastille(PHASES[s.phase]||s.phase);
  if(!s.validee)p+=pastille(s.connue?'heure non confirmée':'heure inconnue','ko');
  p+=pastille(s.wifi.connecte?'Wi-Fi':'sans Wi-Fi',s.wifi.connecte?'ok':'ko');
  p+=pastille(s.lux_ok?(s.sombre?'sombre':'éclairée')+' · '+s.lux.toFixed(1)+' lx':'capteur absent',s.lux_ok?'':'ko');
  $('lux_lu').textContent=s.lux_ok?'lecture : '+s.lux.toFixed(1)+' lx, pièce '+(s.sombre?'sombre':'éclairée'):'capteur absent';
  if(s.simu)p+=pastille('démonstration');
  if(s.grasse_matinee)p+=pastille('grasse matinée','ok');
  if(s.sieste)p+=pastille('sieste','ok');
  if(s.echelle<0.999)p+=pastille('courant limité','ko');
  $('pastilles').innerHTML=p;
  $('nuit').textContent=s.connue?(s.phase==='jour'?'Prochaine nuit':'Nuit en cours')+' ('+PROFILS[s.profil]+') : '+s.nuit.coucher+' → '+s.nuit.reveil+' → '+s.nuit.lever:'';
  $('gm_etat').textContent=s.grasse_matinee?'lever à '+s.nuit.lever:'';
  if(s.prochain&&document.activeElement!==$('f_prochain'))$('f_prochain').value=s.prochain.force;
  if(s.sieste_auj&&document.activeElement!==$('f_sieste')){$('f_sieste').value=s.sieste_auj.force;visSieste()}
  if(s.prochain)$('f_etat').textContent='Prochain matin : '+{ecole:'jour d\'école',sans:'sans école',vacances:'vacances'}[s.prochain.type]+' · sieste aujourd\'hui : '+(s.sieste_auj.prevue?'oui':'non');
  $('b_gm').textContent=s.grasse_matinee?'Annuler la grasse matinée':'Grasse matinée : +1 h';
  $('vac_etat').textContent='Calendrier : '+s.vacances.etat+(s.vacances.prochaine?' · prochaines du '+s.vacances.prochaine+' au '+s.vacances.reprise:'');
  const mem=s.wifi.memorises||[];
  const cleWifi=JSON.stringify([mem,s.wifi.connecte&&s.wifi.ssid]);
  if(cleWifi!==wifiAffiches){wifiAffiches=cleWifi;
    $('wifi_liste').innerHTML=mem.length?mem.map((x,i)=>'<div class="ligne"><span style="flex:1">'+x.replace(/</g,'&lt;')+(s.wifi.connecte&&x===s.wifi.ssid?' <span class="ok">· connecté</span>':'')+'</span><button data-oublier="'+i+'" style="margin:0">Oublier</button></div>').join(''):'<p class="doux" style="margin:0">Aucun réseau mémorisé.</p>';
    for(const b of document.querySelectorAll('[data-oublier]'))b.onclick=async()=>{const x=mem[+b.dataset.oublier];
      if(!confirm('Oublier le réseau « '+x+' » ?'))return;
      try{const r=await poster('/api/wifi-oublier',{ssid:x});dire(r.ok?'Oublié':'Introuvable');wifiAffiches='';rafraichir()}catch(e){dire('Échec : '+e.message)}}}
  $('adr_nom').textContent='http://'+($('nom').value||'wakebar')+'.local';
  if(wpsSuivi){const w=s.wifi.wps;
    if(w==='reussi'){wpsSuivi=false;$('wps_etat').textContent='Réussi ! Redémarrage sur la box.'}
    else if(w==='echec'){wpsSuivi=false;$('wps_etat').textContent='Échec : réessayez.'}
    else if(w==='en cours')$('wps_etat').textContent='Appuyez sur WPS de la box…'}
  // Premier affichage : Wi-Fi ou heure à régler → onglet Wi-Fi ; sinon le dernier ouvert.
  if(!$('accueil').hidden)adrAccueil(s);
  if(premierEtat){accueil(s);premierEtat=false;
    const aRegler=!s.wifi.configure||(s.wifi.ap&&!s.wifi.connecte)||((!s.connue||!s.validee)&&!s.simu);
    let o='rythme';try{o=localStorage.getItem('onglet')||'rythme'}catch(x){}
    if(aRegler){ouvrir('wifi',false);remplirHeure()}else ouvrir($('o_'+o)?o:'rythme',false)}
  const MQTT={desactive:'· désactivé','sans serveur':'· serveur à renseigner','attente wifi':'· attend le Wi-Fi',connexion:'· connexion…',connecte:'· connecté'};
  if(s.mqtt)$('mqtt_etat').textContent=MQTT[s.mqtt]||s.mqtt;
  $('tech').textContent=JSON.stringify(s,null,1)}
// ---- Accueil de première configuration ----
// Affiché une fois par téléphone (mémoire du navigateur), quand la page est ouverte depuis le
// Wi-Fi de la maison : pas sur le point d'accès, dont l'adresse ne servira plus ensuite.
function accueil(s,force){
  let vu=false;try{vu=!!localStorage.getItem('accueil')||!!sessionStorage.getItem('accueil')}catch(x){}
  const maison=s.wifi.connecte&&location.hostname!==(s.wifi.ap_ip||'192.168.4.1');
  if(!force&&(vu||!maison))return;
  const ua=navigator.userAgent;
  $('acc_ecran').textContent=/iPhone|iPad|iPod/.test(ua)?'Dans Safari : bouton Partager (carré avec une flèche), puis « Sur l’écran d’accueil ».'
    :/Android/.test(ua)?'Dans Chrome : menu ⋮ en haut à droite, puis « Ajouter à l’écran d’accueil ».'
    :'Ajoutez cette page à vos favoris.';
  adrAccueil(s);$('accueil').hidden=false}
function adrAccueil(s){  // le nom réseau peut arriver après le premier état : recalculé à chaque rafraîchissement
  const adr='http://'+($('nom').value||'wakebar')+'.local';
  $('acc_adr').textContent=adr;$('acc_adr').href=adr+'/';
  $('acc_ip').textContent=s.wifi.ip&&s.wifi.ip!=='0.0.0.0'?'(ou http://'+s.wifi.ip+')':''}
function finAccueil(toujours){$('accueil').hidden=true;
  try{(toujours?localStorage:sessionStorage).setItem('accueil','1')}catch(x){}}
$('b_acc_tuto').onclick=()=>{ouvrir('enfant');window.scrollTo(0,0);$('t_prenom').focus()};
$('b_acc_tard').onclick=()=>finAccueil(false);
$('b_acc_fin').onclick=()=>finAccueil(true);
$('b_acc_mdp').onclick=async()=>{const m=$('acc_mdp').value;if(!m)return dire('Mot de passe vide');
  try{await poster('/api/reglages',{mdp_admin:m});garderMdp(m);$('acc_mdp').value='';$('mdp_etat').textContent='· défini';dire('Mot de passe enregistré')}catch(x){dire('Échec : '+x.message)}};
$('b_acc_revoir').onclick=async()=>{try{const s=await (await fetch('/api/etat')).json();accueil(s,true);window.scrollTo(0,0)}catch(x){}};
let recherche=false;
async function chercher(){if(recherche)return;recherche=true;
  const l=$('ssid_liste');l.innerHTML='<option value="">recherche en cours…</option>';
  try{for(let i=0;i<12;i++){
    const r=await (await fetch('/api/scan')).json();
    if(r.fini){l.innerHTML='<option value="">— réseaux visibles —</option>'+r.reseaux.map(x=>'<option>'+x.ssid.replace(/</g,'&lt;')+'</option>').join('');return}
    await new Promise(f=>setTimeout(f,1500))}
  l.innerHTML='<option value="">aucun réseau trouvé</option>'}catch(x){l.innerHTML='<option value="">recherche impossible</option>'}
  finally{recherche=false}}
$('ssid_liste').onchange=e=>{$('ssid').value=e.target.value};
$('b_scan').onclick=chercher;
let wpsSuivi=false,wifiAffiches='';
$('b_wps').onclick=async()=>{try{const r=await poster('/api/wps');if(!r.ok)return dire('WPS impossible');wpsSuivi=true;$('wps_etat').textContent='Appuyez sur WPS de la box (2 min)…'}catch(x){dire('Échec : '+x.message)}};
$('b_wifi').onclick=async()=>{if(!$('ssid').value)return dire('Nom du réseau manquant');
  try{await poster('/api/wifi',{ssid:$('ssid').value,mdp:$('mdp').value});dire('Enregistré, redémarrage…')}catch(x){dire('Échec : '+x.message)}};
for(const [id,cle] of [['f_prochain','prochain'],['f_sieste','sieste']])$(id).onchange=async()=>{try{const r=await poster('/api/forcer',{[cle]:$(id).value});dire(r.ok?'C\'est noté':'Impossible : heure inconnue');rafraichir()}catch(x){dire('Échec : '+x.message)}};
$('b_gm').onclick=async()=>{try{const r=await poster('/api/grasse-matinee');dire(r.ok?'C\'est noté':'Impossible : heure inconnue');rafraichir()}catch(x){dire('Échec : '+x.message)}};
$('b_tap').onclick=()=>poster('/api/action',{nom:'tap'}).catch(()=>{});
for(const b of document.querySelectorAll('[data-demo]'))b.onclick=()=>poster('/api/action',{nom:'demo',vitesse:b.dataset.demo,jour:b.dataset.jour||'0'}).then(rafraichir).catch(x=>dire('Échec : '+x.message));
$('b_reboot').onclick=()=>poster('/api/action',{nom:'redemarrer'}).then(()=>dire('Redémarrage…')).catch(()=>{});
$('b_usine').onclick=()=>{if(confirm('Effacer tous les réglages, Wi-Fi compris ?'))poster('/api/action',{nom:'usine'}).then(()=>dire('Effacé, redémarrage…')).catch(()=>{})};
$('b_maj').onclick=async()=>{const f=$('f_maj').files[0];if(!f)return dire('Choisir un fichier .bin');
  const d=new FormData();d.append('fichier',f);$('maj_etat').textContent='envoi en cours, ne pas débrancher…';
  try{const r=await envoyerAvecMdp('/maj',{method:'POST',body:d});$('maj_etat').textContent=r.ok?'réussi, redémarrage…':'échec : '+await r.text()}catch(x){$('maj_etat').textContent='échec : '+x.message}};
// ---- Tutoriel parent / enfant (docs/technique/firmware.md) ----
const TUTO=[
 ['Bonjour','Voici ton réveil{, P}. Il sait toujours quelle heure il est.','Tout s\'éteint, puis l\'heure apparaît doucement.'],
 ['Les jours','Regarde ces lettres{, P} : ce sont les jours de la semaine. L comme lundi, M mardi, M mercredi, J jeudi, V vendredi, S samedi, D dimanche. On les montre ensemble ?','Les sept lettres sont allumées, chacune de la couleur de son type de journée si vous l\'avez choisie.'],
 ['Les jours, à toi de voir','Maintenant, c\'est le réveil qui les montre, une par une. Tu les reconnais ?','Les lettres s\'allument une par une, de L à D, en boucle.'],
 ['Le jour d\'aujourd\'hui','Et voilà la lettre d\'aujourd\'hui. Elle te dit quel jour on est.','Seule la lettre du jour reste allumée.'],
 ['Ta nuit','Cette barre, c\'est ta nuit. Rouge : on dort. Jaune : tu peux te réveiller, tout doucement. Vert : tu peux te lever !','La frise montre le rouge, puis le jaune, puis le vert, puis les trois ensemble.'],
 ['Le coucher','Quand tu te couches, la petite lumière blanche est ici, tout au début.','L\'heure du coucher, le curseur blanc tout à gauche, qui pulse.'],
 ['La nuit avance','Pendant que tu dors, la lumière avance tout doucement dans le rouge. Au bout du rouge, tu vois déjà un peu de jaune et de vert : ils t\'attendent.','La nuit défile en accéléré : le curseur traverse le rouge, jusqu\'au jaune.'],
 ['Si tu te réveilles la nuit','Si tu te réveilles et que c\'est rouge, c\'est encore la nuit : on se rendort. Pour mieux voir, tape deux fois sur le réveil. Essaie{, P} !','L\'affichage de la nuit, comme en vrai. Faites taper deux fois l\'enfant sur le réveil : il s\'éclaire.'],
 ['Le jaune','Quand la lumière arrive dans le jaune, le rouge s\'en va et le jaune prend toute la place. Tu peux te réveiller, rester calme dans ta chambre : la lumière avance plus vite vers le vert.','Le curseur arrive au jaune : le rouge glisse hors de la frise, le jaune s\'étire, puis le curseur le traverse.'],
 ['Le vert','Tout est vert{, P} : tu peux te lever et venir nous voir !','La frise passe au vert.'],
 ['La journée','Pendant la journée, la barre reste verte : c\'est le moment de jouer. La lumière blanche avance doucement. Tout au bout, le rouge t\'attend : c\'est le dodo du soir. Quand la lumière arrive au rouge, le vert s\'en va et le rouge prend toute la place : c\'est l\'heure de se coucher. Si tu fais la sieste, elle est là, en orange : c\'est un petit repos, pas la nuit.','La journée défile en accéléré : la frise verte, le point blanc qui avance, la sieste dans sa couleur si vous en avez réglé une, puis au coucher le vert glisse à gauche et la nuit prend la place.'],
 ['On récapitule','Bravo{, P} ! On regarde toute la nuit ? Rouge, on dort. Jaune, on peut se réveiller. Vert, on se lève !','La nuit entière défile en 45 secondes, jusqu\'au vert.']];
let tEtape=0,tSuivi=null;
function tPrenom(){return $('t_prenom').value.trim()}
function tTexte(s){const p=tPrenom();return s.split('{, P}').join(p?', '+p:'')}
function tAfficher(){const [ti,ph,mo]=TUTO[tEtape-1];
  $('t_num').textContent='Étape '+tEtape+' sur '+TUTO.length;$('t_titre').textContent=ti;
  $('t_phrase').textContent=tTexte(ph);$('t_montre').textContent=mo;$('t_bravo').hidden=true;
  $('t_prec').disabled=tEtape===1;
  const fin=tEtape===TUTO.length;$('t_suiv').textContent=fin?'Terminer':'Suivant ▶';$('t_rejouer').textContent=fin?'Revoir':'Rejouer'}
async function tAller(n){
  if(n<1||n>TUTO.length)return tQuitter();
  try{const r=await poster('/api/tuto',{etape:n});if(!r.ok){dire('Impossible : heure inconnue');return tQuitter(true)}}catch(x){dire('Échec : '+x.message);return}
  tEtape=n;tAfficher()}
async function tQuitter(silence){
  clearInterval(tSuivi);tSuivi=null;$('tuto').hidden=true;tEtape=0;
  if(!silence)poster('/api/tuto',{etape:0}).catch(()=>{})}
async function tSurveiller(){if(!tEtape)return;
  try{const s=await (await fetch('/api/etat')).json();
    if(s.tuto&&s.tuto.etape===0){dire('Tutoriel terminé');return tQuitter(true)}
    if(tEtape===8&&s.tuto&&s.tuto.gestes>0)$('t_bravo').hidden=false}catch(x){}}
try{$('t_prenom').value=localStorage.getItem('prenom')||''}catch(x){}
$('t_prenom').onchange=()=>{try{localStorage.setItem('prenom',tPrenom())}catch(x){}};
$('b_tuto').onclick=async()=>{$('tuto').hidden=false;window.scrollTo(0,0);await tAller(1);if(tEtape){clearInterval(tSuivi);tSuivi=setInterval(tSurveiller,1000)}};
$('t_prec').onclick=()=>tAller(tEtape-1);
$('t_suiv').onclick=()=>{if(tEtape===TUTO.length){dire('Bravo à vous deux !');tQuitter()}else tAller(tEtape+1)};
$('t_rejouer').onclick=()=>tAller(tEtape);
$('t_quitter').onclick=()=>tQuitter();
// ---- Date et heure à la main ----
function deuxChiffres(n){return String(n).padStart(2,'0')}
function remplirHeure(){const d=new Date();$('h_date').value=d.getFullYear()+'-'+deuxChiffres(d.getMonth()+1)+'-'+deuxChiffres(d.getDate());$('h_heure').value=deuxChiffres(d.getHours())+':'+deuxChiffres(d.getMinutes())}
async function reglerHeure(d){try{const r=await poster('/api/heure',d);dire(r.ok?'Heure réglée':'Heure refusée');rafraichir()}catch(x){dire('Échec : '+x.message)}}
$('b_heure_tel').onclick=()=>reglerHeure({utc:Math.round(Date.now()/1000)});
$('b_heure').onclick=()=>{if(!$('h_date').value||!$('h_heure').value)return dire('Date ou heure manquante');reglerHeure({date:$('h_date').value,heure:$('h_heure').value})};
remplirHeure();
chargerReglages().catch(()=>dire('Réglages illisibles'));
rafraichir();
setInterval(rafraichir,2000);
</script></body></html>
)HTML";
