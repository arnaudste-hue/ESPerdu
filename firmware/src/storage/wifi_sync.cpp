#include "wifi_sync.h"
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include "boards/board_config.h"
#include "sd_manager.h"
#include "ota_updater.h"
#include "gpx_parser.h"
#include "map_tiles.h"
#include "cloud_sync.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/bike_garage.h"
#include "../core/custom_screens.h"
#include "../core/diagnostics.h"
#include "../radio/espnow_kiroule.h"

namespace esperdu {

WifiSyncServer g_wifi_sync;
static WebServer s_server(80);
static File s_upload_file;

static const char kIndexHtml[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESPerdu OS · Portail Local</title>
<style>
body{background:#000;color:#f1f5f9;font-family:system-ui,-apple-system,sans-serif;margin:0;padding:16px;max-width:780px;margin:auto}
h1{color:#22ff55;margin:0 0 4px;font-size:1.45rem}
.sub{color:#94a3b8;font-size:.86rem;margin-bottom:14px}
.tabs{display:flex;gap:8px;margin-bottom:16px;flex-wrap:wrap}
.tab{background:#121417;color:#94a3b8;border:1px solid #22262c;border-radius:10px;padding:8px 14px;font-weight:700;cursor:pointer}
.tab.active{background:#22ff55;color:#000;border-color:#22ff55}
.pane{display:none}.pane.active{display:block}
.card{background:#121417;border:1px solid #22262c;border-radius:14px;padding:15px;margin-bottom:14px}
.card h2{margin:0 0 10px;font-size:1.02rem;color:#00e5ff}
.btn{background:#22ff55;color:#000;border:0;border-radius:8px;padding:8px 14px;font-weight:700;cursor:pointer;text-decoration:none;display:inline-block;font-size:.86rem}
.btn-sec{background:#1e293b;color:#e2e8f0}
.btn-del{background:#ff3b30;color:#fff;padding:5px 10px;font-size:.78rem}
.btn-dl{background:#00e5ff;color:#000;padding:5px 10px;font-size:.78rem}
.row{display:flex;justify-content:space-between;align-items:center;padding:8px 0;border-bottom:1px solid #1e2228;gap:8px;flex-wrap:wrap}
.row:last-child{border:0}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:10px;margin-bottom:10px}
label{display:block;font-size:.78rem;color:#94a3b8;margin-bottom:3px}
input,select{width:100%;box-sizing:border-box;background:#080a0c;color:#fff;border:1px solid #2a303a;border-radius:8px;padding:7px 9px;font-size:.9rem}
.bike-card{background:#0b0e12;border:1px solid #22262c;border-radius:12px;padding:12px;margin-bottom:10px}
.bike-card.sel{border-color:#22ff55}
pre{background:#080a0c;padding:10px;border-radius:8px;overflow:auto;font-size:.78rem;color:#94a3b8}
</style></head><body>
<h1>ESPerdu OS · Portail Local</h1>
<div class="sub">http://esperdu.local · 192.168.4.1 · Garage Vélos, Fiche ICE, Réglages &amp; GPX</div>

<div class="tabs">
  <button class="tab active" onclick="showTab('garage',this)">Garage Vélos</button>
  <button class="tab" onclick="showTab('screens',this)">Écrans Perso</button>
  <button class="tab" onclick="showTab('ice',this)">Chute / ICE &amp; Réglages</button>
  <button class="tab" onclick="showTab('gpx',this)">Traces GPX</button>
  <button class="tab" onclick="showTab('sys',this)">Diagnostic &amp; OTA</button>
</div>

<div id="pane-garage" class="pane active">
  <div class="card">
    <h2>Mes Vélos (Personnalisation, Suspensions &amp; Entretien)</h2>
    <div id="bikeList">Chargement...</div>
    <div style="display:flex;gap:8px;margin-top:10px;flex-wrap:wrap">
      <button class="btn btn-sec" onclick="addBike()">+ Ajouter un vélo</button>
      <button class="btn" onclick="saveBikes()">Sauvegarder le Garage</button>
    </div>
  </div>
</div>

<div id="pane-screens" class="pane">
  <div class="card">
    <h2>Mes Écrans de Données Personnalisés (jusqu'à 3 pages en plus)</h2>
    <p style="color:#94a3b8;font-size:.84rem;margin-top:0">Choisissez la disposition (4, 5 ou 6 champs) et vos métriques VTT/VAE préférées. Mise à jour instantanée sur l'écran AMOLED sans redémarrage.</p>
    <div id="scrList">Chargement...</div>
    <button class="btn" onclick="saveScreens()" style="margin-top:10px">Sauvegarder mes Écrans Perso</button>
  </div>
</div>

<div id="pane-ice" class="pane">
  <div class="card">
    <h2>Alerte Chute, Fiche Médicale ICE &amp; Réglages Locaux</h2>
    <div class="grid">
      <div><label>Indicatif Kiroule</label><input id="c_call"></div>
      <div><label>FC Max (bpm)</label><input id="c_hrmax" type="number"></div>
      <div><label>Sensibilité Chute</label>
        <select id="c_csens"><option value="0">XC (4.5 G)</option><option value="1">Trail (5.5 G)</option><option value="2">Enduro (6.5 G)</option></select>
      </div>
      <div><label>Alerte Chute</label><select id="c_cdet"><option value="1">Activée</option><option value="0">Désactivée</option></select></div>
      <div><label>Auto-Pause (&lt;1.5 km/h)</label><select id="c_ap"><option value="1">Activée</option><option value="0">Désactivée</option></select></div>
      <div><label>Détecteur Sauts (Air-Time)</label><select id="c_jmp"><option value="1">Activé</option><option value="0">Désactivé</option></select></div>
      <div><label>Profil d'activité</label>
        <select id="c_prof"><option value="0">Enduro</option><option value="1">XC</option><option value="2">Gravel</option><option value="3">Route</option></select>
      </div>
      <div><label>Auto-Lap (m · 0=Off)</label><input id="c_alap" type="number" min="0" step="100"></div>
      <div><label>Rappel Boire (min · 0=Off)</label><input id="c_drink" type="number" min="0"></div>
      <div><label>Rappel Manger (min · 0=Off)</label><input id="c_eat" type="number" min="0"></div>
      <div><label>Orientation Carte</label><select id="c_trkup"><option value="0">Nord en haut</option><option value="1">Cap en haut (Track-Up)</option></select></div>
      <div><label>Export natif .FIT</label><select id="c_fit"><option value="1">Activé (.fit + .gpx)</option><option value="0">Désactivé</option></select></div>
      <div><label>Offset Altimètre (m)</label><input id="c_altcal" type="number" step="0.5"></div>
    </div>
    <h2 style="margin-top:12px;color:#ff3b30">Fiche Médicale d'Urgence (ICE)</h2>
    <div class="grid">
      <div><label>Nom / Prénom</label><input id="c_iname"></div>
      <div><label>Contact Urgence (Tél)</label><input id="c_iphone"></div>
      <div><label>Groupe Sanguin</label><input id="c_iblood"></div>
      <div><label>Allergies / Notes</label><input id="c_inotes"></div>
    </div>
    <button class="btn" onclick="saveConfig()">Enregistrer Réglages &amp; ICE</button>
  </div>
</div>

<div id="pane-gpx" class="pane">
  <div class="card">
    <h2>Importer une Carte Hors-Ligne (.emap · 1 seul fichier)</h2>
    <p style="color:#94a3b8;font-size:.84rem;margin-top:0">Générez votre pack sur <code>rcztracker.duckdns.org/esperdu/maps.html</code> puis envoyez le fichier <code>.emap</code> ici.</p>
    <input type="file" id="mapFile" accept=".emap" style="margin-bottom:8px">
    <button class="btn" onclick="uploadMap()">Importer Carte (.emap)</button>
    <div style="background:#080a0c;border-radius:6px;height:10px;margin-top:8px;overflow:hidden"><div id="mapBar" style="background:#00e5ff;height:100%;width:0%;transition:width .15s"></div></div>
    <div id="mapMsg" style="margin-top:5px;font-size:.82rem;color:#94a3b8"></div>
    <div id="mapList" style="margin-top:10px">...</div>
  </div>
  <div class="card">
    <h2>Ajouter des traces GPX (Glisser-Déposer ou Multi-Sélection)</h2>
    <div id="gpxDrop" onclick="document.getElementById('gpxMulti').click()" style="border:2px dashed #22ff55;border-radius:12px;padding:18px;text-align:center;cursor:pointer;background:#080d0a;margin-bottom:8px">
      <strong style="color:#22ff55;display:block">📂 Touchez ou glissez vos fichiers .gpx ici</strong>
      <small style="color:#94a3b8">Trailforks · Komoot · Strava · Visorando (plusieurs fichiers possibles)</small>
    </div>
    <input type="file" id="gpxMulti" accept=".gpx" multiple style="display:none" onchange="uploadGpxList(this.files)">
    <div id="gpxMsg" style="font-size:.84rem;color:#00e5ff"></div>
  </div>
  <div class="card">
    <h2>Importer un GPX depuis une URL (Komoot / VisuGPX / lien direct)</h2>
    <div class="grid">
      <div><label>URL directe .gpx</label><input id="gpxUrl" placeholder="https://.../trace.gpx"></div>
      <div><label>Nom fichier (optionnel)</label><input id="gpxUrlName" placeholder="ballon_alsace.gpx"></div>
    </div>
    <button class="btn" onclick="importGpxUrl()">Télécharger vers /gpx</button>
    <div id="gpxUrlMsg" style="margin-top:6px;font-size:.84rem;color:#00e5ff"></div>
  </div>
  <div class="card">
    <h2>Cloud Sync (Strava / Intervals.icu / Webhook)</h2>
    <div class="grid">
      <div><label>Wi-Fi Maison (SSID)</label><input id="cs_ssid" placeholder="MaBoxWiFi"></div>
      <div><label>Mot de passe Wi-Fi</label><input id="cs_pass" type="password"></div>
      <div><label>Service Cloud</label>
        <select id="cs_prov" onchange="onCloudProvChange()"><option value="0">Strava API v3</option><option value="1">Intervals.icu</option><option value="2">Webhook personnalisé</option></select>
      </div>
      <div><label>Endpoint URL</label><input id="cs_url" placeholder="https://www.strava.com/api/v3/uploads"></div>
      <div><label>Bearer Token</label><input id="cs_tok" type="password" placeholder="Token OAuth / Bearer"></div>
      <div><label>API Key (Intervals.icu)</label><input id="cs_key" type="password" placeholder="Optionnel"></div>
    </div>
    <div style="display:flex;gap:8px;flex-wrap:wrap">
      <button class="btn btn-sec" onclick="saveCloudCfg()">Sauvegarder Cloud Sync</button>
      <button class="btn" onclick="uploadLatestCloud()">Uploader dernier .FIT / .GPX</button>
    </div>
    <div id="csMsg" style="margin-top:6px;font-size:.84rem;color:#00e5ff"></div>
  </div>
  <div class="card"><h2>Traces à suivre (/gpx) — Cliquez sur « Suivre » pour charger</h2><div id="gpxList">...</div></div>
  <div class="card"><h2>Sorties .FIT (/rides)</h2><div id="rideList">...</div></div>
  <div class="card"><h2>Sorties enregistrées (/tracks)</h2><div id="trkList">...</div></div>
</div>

<div id="pane-sys" class="pane">
  <div class="card">
    <h2>1. Mise à jour 1-Clic en Ligne (Wi-Fi Maison → rcztracker.duckdns.org)</h2>
    <p style="color:#94a3b8;font-size:.84rem;margin-top:0">ESPerdu vérifie automatiquement <code>latest.json</code> et télécharge la dernière version pour votre variante sans câble ni PC.</p>
    <div class="grid">
      <div><label>SSID Wi-Fi Maison</label><input id="o_ssid" placeholder="MaBoxWiFi"></div>
      <div><label>Mot de passe Wi-Fi</label><input id="o_pass" type="password" placeholder="••••••••"></div>
    </div>
    <div style="display:flex;gap:8px;flex-wrap:wrap">
      <button class="btn btn-sec" onclick="runOnlineOta(false)">Vérifier MAJ</button>
      <button class="btn" onclick="runOnlineOta(true)">Télécharger &amp; Installer MAJ</button>
    </div>
    <div id="otaOnlineMsg" style="margin-top:8px;font-size:.86rem;color:#00e5ff"></div>
  </div>
  <div class="card">
    <h2>2. Mise à jour Locale par Fichier (.bin · Sans Internet)</h2>
    <p style="color:#94a3b8;font-size:.84rem;margin-top:0">Choisissez le fichier <code>firmware.bin</code> téléchargé sur votre téléphone (boîtier IP65 fermé).</p>
    <input type="file" id="otaFile" accept=".bin" style="margin-bottom:8px">
    <button class="btn" onclick="uploadOta()">Flasher .bin (OTA)</button>
    <div style="background:#080a0c;border-radius:6px;height:12px;margin-top:10px;overflow:hidden"><div id="otaBar" style="background:#22ff55;height:100%;width:0%;transition:width .15s"></div></div>
    <div id="otaLocalMsg" style="margin-top:6px;font-size:.84rem;color:#94a3b8"></div>
  </div>
  <div class="card">
    <h2>Diagnostic Matériel &amp; Scan Bus I2C</h2>
    <button class="btn btn-sec" onclick="loadDiag()" style="margin-bottom:8px">Relancer Scan I2C</button>
    <pre id="diag">Chargement...</pre>
  </div>
</div>

<script>
let garage = {active_idx:0, bikes:[]};
let cfg = {};
let screens = {pages:[]};
const METRICS = [
  'Vitesse (km/h)','Vitesse Moy (km/h)','Vitesse Max (km/h)','Cardio (bpm)','Zone FC',
  'Batterie VAE (%)','Mode VAE','Autonomie VAE (km)','Cadence (rpm)','Puissance (W)',
  'Altitude (m)','Pente (%)','D+ Session (m)','D- Session (m)','Reste D+ GPX (m)',
  'Distance (km)','Chrono','Heure RTC','Température (°C)','Batterie GPS (%)',
  'Sauts (nb)','Meilleur Saut (m)','Grit Trail (G)','Delta Ghost PR (s)',
  'Temps Tour (Lap)','Distance Tour (km)','Braquet (Di2/AXS)','Reste Côte (ClimbPro)'
];

function renderScreens(){
  const el = document.getElementById('scrList');
  if(!el || !screens.pages) return;
  const opts = v => METRICS.map((m,idx)=>`<option value="${idx}" ${idx===v?'selected':''}>${m}</option>`).join('');
  el.innerHTML = screens.pages.map((p,i)=>`
    <div class="bike-card ${p.enabled?'sel':''}">
      <div class="grid">
        <div><label>Page #${i+1} · Active</label><select onchange="screens.pages[${i}].enabled=this.value==='1';renderScreens()"><option value="1" ${p.enabled?'selected':''}>Activée</option><option value="0" ${!p.enabled?'selected':''}>Masquée</option></select></div>
        <div><label>Titre affiché</label><input value="${p.title}" onchange="screens.pages[${i}].title=this.value"></div>
        <div><label>Disposition</label><select onchange="screens.pages[${i}].layout=+this.value"><option value="2" ${p.layout===2?'selected':''}>1 Grand + 4 Champs</option><option value="0" ${p.layout===0?'selected':''}>4 Grands Champs (2×2)</option><option value="1" ${p.layout===1?'selected':''}>6 Champs (2×3)</option></select></div>
      </div>
      <div class="grid">
        ${p.fields.map((f,j)=>`<div><label>Champ ${j+1}</label><select onchange="screens.pages[${i}].fields[${j}]=+this.value">${opts(f)}</select></div>`).join('')}
      </div>
    </div>`).join('');
}

async function saveScreens(){
  const r = await fetch('/api/screens',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(screens)});
  alert(r.ok ? 'Écrans personnalisés sauvegardés et appliqués !' : 'Erreur sauvegarde');
}

function showTab(id, btn){
  document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));
  document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));
  document.getElementById('pane-'+id).classList.add('active');
  btn.classList.add('active');
}

function renderBikes(){
  const el = document.getElementById('bikeList');
  el.innerHTML = garage.bikes.map((b,i)=>`
    <div class="bike-card ${i===garage.active_idx?'sel':''}">
      <div class="row" style="border:0;padding:0 0 8px">
        <strong>#${i+1} ${b.name} ${i===garage.active_idx?'<span style="color:#22ff55">● ACTIF</span>':''}</strong>
        <div>
          <button class="btn btn-dl" onclick="garage.active_idx=${i};renderBikes()">Activer</button>
          <button class="btn btn-sec" onclick="garage.bikes[${i}].chain_km=0;garage.bikes[${i}].fork_hours=0;renderBikes()">Reset Entretien</button>
          ${garage.bikes.length>1?`<button class="btn btn-del" onclick="garage.bikes.splice(${i},1);if(garage.active_idx>=garage.bikes.length)garage.active_idx=0;renderBikes()">X</button>`:''}
        </div>
      </div>
      <div class="grid">
        <div><label>Nom du vélo</label><input value="${b.name}" onchange="garage.bikes[${i}].name=this.value"></div>
        <div><label>Type</label><select onchange="garage.bikes[${i}].is_ebike=this.value==='1'"><option value="0" ${!b.is_ebike?'selected':''}>Musculaire</option><option value="1" ${b.is_ebike?'selected':''}>VTTAE (e-Bike)</option></select></div>
        <div><label>Circonf. Roue (mm)</label><input type="number" min="1000" max="3000" value="${b.wheelCircumferenceMm||b.wheel_circ_mm||2288}" onchange="const v=+this.value;garage.bikes[${i}].wheelCircumferenceMm=v;garage.bikes[${i}].wheel_circ_mm=v"></div>
        <div><label>Fourche (PSI)</label><input type="number" value="${b.fork_psi}" onchange="garage.bikes[${i}].fork_psi=+this.value"></div>
        <div><label>Amorto (PSI)</label><input type="number" value="${b.shock_psi}" onchange="garage.bikes[${i}].shock_psi=+this.value"></div>
        <div><label>Pneu AV (bar)</label><input type="number" step="0.05" value="${b.tire_front_bar}" onchange="garage.bikes[${i}].tire_front_bar=+this.value"></div>
        <div><label>Pneu AR (bar)</label><input type="number" step="0.05" value="${b.tire_rear_bar}" onchange="garage.bikes[${i}].tire_rear_bar=+this.value"></div>
      </div>
      <small style="color:#94a3b8">Odomètre: ${Math.round(b.odo_km)} km · Chaîne: ${Math.round(b.chain_km)}/1500 km · Fourche: ${b.fork_hours.toFixed(1)}/50 h</small>
    </div>`).join('');
}

function addBike(){
  if(garage.bikes.length>=6){alert('Maximum 6 vélos');return;}
  garage.bikes.push({name:'Nouveau VTT',is_ebike:false,wheel_circ_mm:2288,wheelCircumferenceMm:2288,battery_wh:0,ebike_proto:'auto',fork_psi:95,shock_psi:185,tire_front_bar:1.5,tire_rear_bar:1.7,odo_km:0,chain_km:0,fork_hours:0});
  renderBikes();
}

async function saveBikes(){
  const r = await fetch('/api/bikes',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(garage)});
  alert(r.ok ? 'Garage sauvegardé !' : 'Erreur sauvegarde');
}

async function saveConfig(){
  cfg.rider_callsign = document.getElementById('c_call').value;
  cfg.hr_max_bpm = +document.getElementById('c_hrmax').value;
  cfg.crash_sensitivity = +document.getElementById('c_csens').value;
  cfg.crash_detect_enabled = document.getElementById('c_cdet').value === '1';
  cfg.auto_pause_enabled = document.getElementById('c_ap').value === '1';
  cfg.jump_detect_enabled = document.getElementById('c_jmp').value === '1';
  cfg.activityProfile = +document.getElementById('c_prof').value;
  cfg.autoLapM = +document.getElementById('c_alap').value;
  cfg.drinkIntervalMin = +document.getElementById('c_drink').value;
  cfg.eatIntervalMin = +document.getElementById('c_eat').value;
  cfg.trackUpMode = document.getElementById('c_trkup').value === '1';
  cfg.fitExportEnabled = document.getElementById('c_fit').value === '1';
  cfg.altimeterCalibOffsetM = +document.getElementById('c_altcal').value;
  cfg.ice_name = document.getElementById('c_iname').value;
  cfg.ice_phone = document.getElementById('c_iphone').value;
  cfg.ice_blood = document.getElementById('c_iblood').value;
  cfg.ice_notes = document.getElementById('c_inotes').value;
  const r = await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)});
  alert(r.ok ? 'Réglages & Fiche ICE sauvegardés !' : 'Erreur sauvegarde');
}

async function refresh(){
  garage = await (await fetch('/api/bikes')).json();
  renderBikes();
  screens = await (await fetch('/api/screens')).json();
  renderScreens();
  cfg = await (await fetch('/api/config')).json();
  document.getElementById('c_call').value = cfg.rider_callsign||'';
  document.getElementById('c_hrmax').value = cfg.hr_max_bpm||190;
  document.getElementById('c_csens').value = cfg.crash_sensitivity??1;
  document.getElementById('c_cdet').value = cfg.crash_detect_enabled?'1':'0';
  document.getElementById('c_ap').value = cfg.auto_pause_enabled?'1':'0';
  document.getElementById('c_jmp').value = cfg.jump_detect_enabled?'1':'0';
  document.getElementById('c_prof').value = cfg.activityProfile??0;
  document.getElementById('c_alap').value = cfg.autoLapM??0;
  document.getElementById('c_drink').value = cfg.drinkIntervalMin??20;
  document.getElementById('c_eat').value = cfg.eatIntervalMin??45;
  document.getElementById('c_trkup').value = cfg.trackUpMode?'1':'0';
  document.getElementById('c_fit').value = (cfg.fitExportEnabled!==false)?'1':'0';
  document.getElementById('c_altcal').value = cfg.altimeterCalibOffsetM??0;
  document.getElementById('c_iname').value = cfg.ice_name||'';
  document.getElementById('c_iphone').value = cfg.ice_phone||'';
  document.getElementById('c_iblood').value = cfg.ice_blood||'';
  document.getElementById('c_inotes').value = cfg.ice_notes||'';

  const f = await (await fetch('/api/files')).json();
  const renderF = (el, dir, arr, withSelect) => {
    if(!arr.length){ el.innerHTML='<span style="color:#64748b">Aucun fichier</span>'; return; }
    el.innerHTML = arr.map(x => `<div class="row"><span>${x.name} <small style="color:#64748b">(${(x.size/1024).toFixed(1)} KB)</small></span><div>${withSelect?`<button class="btn" style="padding:5px 10px;font-size:.78rem" onclick="selectGpx('${dir}/${x.name}')">Suivre</button> `:''}<a class="btn btn-dl" href="/download?path=${encodeURIComponent(dir+'/'+x.name)}">DL</a> <button class="btn btn-del" onclick="del('${dir}/${x.name}')">Suppr</button></div></div>`).join('');
  };
  renderF(document.getElementById('mapList'), '/maps', f.maps || [], false);
  renderF(document.getElementById('gpxList'), '/gpx', f.gpx || [], true);
  renderF(document.getElementById('rideList'), '/rides', f.rides || [], false);
  renderF(document.getElementById('trkList'), '/tracks', f.tracks || [], false);
  loadCloudCfg();
  loadDiag();
}
function onCloudProvChange(){
  const p = +document.getElementById('cs_prov').value;
  const u = document.getElementById('cs_url');
  if(p===0) u.value='https://www.strava.com/api/v3/uploads';
  else if(p===1) u.value='https://intervals.icu/api/v1/athlete/0/activities';
}
async function loadCloudCfg(){
  try{
    const c = await (await fetch('/api/cloud-sync')).json();
    document.getElementById('cs_ssid').value = c.wifi_ssid||'';
    document.getElementById('cs_pass').value = c.wifi_pass||'';
    document.getElementById('cs_prov').value = c.provider??0;
    document.getElementById('cs_url').value = c.endpoint_url||'https://www.strava.com/api/v3/uploads';
    document.getElementById('cs_tok').value = c.bearer_token||'';
    document.getElementById('cs_key').value = c.api_key||'';
  }catch(e){}
}
async function saveCloudCfg(){
  const body = {
    wifi_ssid: document.getElementById('cs_ssid').value,
    wifi_pass: document.getElementById('cs_pass').value,
    provider: +document.getElementById('cs_prov').value,
    endpoint_url: document.getElementById('cs_url').value,
    bearer_token: document.getElementById('cs_tok').value,
    api_key: document.getElementById('cs_key').value,
    insecure_tls: true
  };
  const r = await fetch('/api/cloud-sync',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
  document.getElementById('csMsg').textContent = r.ok ? 'Configuration Cloud Sync sauvegardée !' : 'Erreur sauvegarde Cloud Sync';
}
async function uploadLatestCloud(){
  document.getElementById('csMsg').textContent = 'Connexion Wi-Fi et envoi en cours...';
  const r = await fetch('/api/cloud-upload',{method:'POST',headers:{'Content-Type':'application/json'},body:'{}'});
  const j = await r.json();
  document.getElementById('csMsg').textContent = (j.ok?'OK: ':'Erreur: ') + (j.message||'');
}
async function importGpxUrl(){
  const url = document.getElementById('gpxUrl').value.trim();
  const filename = document.getElementById('gpxUrlName').value.trim();
  if(!url){alert('Entrez une URL GPX');return;}
  document.getElementById('gpxUrlMsg').textContent = 'Téléchargement GPX en cours...';
  const r = await fetch('/api/gpx_url',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({url,filename})});
  const j = await r.json();
  document.getElementById('gpxUrlMsg').textContent = (j.ok?'OK: ':'Erreur: ') + (j.message||j.saved_path||'');
  if(j.ok) refresh();
}
async function uploadGpxList(files){
  const msg = document.getElementById('gpxMsg');
  for(let i=0;i<files.length;i++){
    msg.textContent = `Envoi (${i+1}/${files.length}) : ${files[i].name}...`;
    const fd = new FormData(); fd.append('gpx', files[i]);
    await fetch('/upload', {method:'POST', body:fd});
  }
  msg.textContent = `${files.length} trace(s) ajoutée(s) et prête(s) !`;
  refresh();
}
async function selectGpx(p){
  const r = await fetch('/api/gpx-select?path='+encodeURIComponent(p), {method:'POST'});
  alert(r.ok ? 'Trace chargée sur ESPerdu : '+p : 'Erreur chargement GPX');
}
const dz = document.getElementById('gpxDrop');
if(dz){
  dz.ondragover = e => { e.preventDefault(); dz.style.background='#0f2214'; };
  dz.ondragleave = () => { dz.style.background='#080d0a'; };
  dz.ondrop = e => { e.preventDefault(); dz.style.background='#080d0a'; uploadGpxList(e.dataTransfer.files); };
}
function uploadMap(){
  const f = document.getElementById('mapFile').files[0];
  if(!f){alert('Sélectionnez un pack .emap');return;}
  const fd = new FormData(); fd.append('map', f);
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/upload-map', true);
  xhr.upload.onprogress = e => { if(e.lengthComputable){ const p=Math.round(e.loaded*100/e.total); document.getElementById('mapBar').style.width=p+'%'; document.getElementById('mapMsg').textContent='Import carte : '+p+'%'; }};
  xhr.onload = () => { document.getElementById('mapMsg').textContent='Carte importée !'; refresh(); };
  xhr.send(fd);
}
async function loadDiag(){
  const d = await (await fetch('/api/diag')).json();
  document.getElementById('diag').textContent = JSON.stringify(d, null, 2);
}
async function runOnlineOta(apply){
  const msg = document.getElementById('otaOnlineMsg');
  msg.textContent = apply ? 'Connexion Wi-Fi et téléchargement MAJ...' : 'Vérification en cours...';
  const r = await fetch('/api/ota-online',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({ssid:document.getElementById('o_ssid').value,pass:document.getElementById('o_pass').value,apply})});
  const j = await r.json();
  msg.textContent = j.message || 'Terminé';
}
function uploadOta(){
  const f = document.getElementById('otaFile').files[0];
  if(!f){alert('Sélectionnez un fichier .bin');return;}
  const fd = new FormData(); fd.append('firmware', f);
  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/update', true);
  xhr.upload.onprogress = e => { if(e.lengthComputable){ const p=Math.round(e.loaded*100/e.total); document.getElementById('otaBar').style.width=p+'%'; document.getElementById('otaLocalMsg').textContent='Transfert : '+p+'%'; }};
  xhr.onload = () => { document.getElementById('otaLocalMsg').textContent = xhr.responseText; };
  xhr.send(fd);
}
async function del(p){ if(confirm('Supprimer '+p+' ?')){ await fetch('/api/delete?path='+encodeURIComponent(p),{method:'DELETE'}); refresh(); } }
refresh();
</script></body></html>)HTML";

bool WifiSyncServer::start() {
    if (running_) return true;

    g_espnow.stop();

    WiFi.mode(WIFI_AP);
    const char* ssid = g_config.get().wifi_ssid;
    const char* pass = g_config.get().wifi_pass;
    if (!WiFi.softAP(ssid, pass)) {
        Serial.println("[WIFI] Failed to start SoftAP");
        return false;
    }

    if (MDNS.begin("esperdu")) {
        MDNS.addService("http", "tcp", 80);
        Serial.println("[WIFI] mDNS active: http://esperdu.local");
    }

    registerRoutes();
    s_server.begin();
    running_ = true;

    const String ip = WiFi.softAPIP().toString();
    g_telemetry.update([&ip](TelemetrySnapshot& t) {
        t.wifi_ap_active = true;
        strlcpy(t.wifi_ip, ip.c_str(), sizeof(t.wifi_ip));
    });
    Serial.printf("[WIFI] Portal started: SSID=%s http://esperdu.local (%s)\n", ssid, ip.c_str());
    return true;
}

void WifiSyncServer::stop() {
    if (!running_) return;
    MDNS.end();
    s_server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    running_ = false;
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.wifi_ap_active = false;
    });
    g_espnow.init();
    Serial.println("[WIFI] Portal stopped, ESP-NOW resumed");
}

void WifiSyncServer::handleClient() {
    if (running_) {
        s_server.handleClient();
    }
}

void WifiSyncServer::registerRoutes() {
    s_server.on("/", HTTP_GET, []() {
        s_server.send_P(200, "text/html", kIndexHtml);
    });

    s_server.on("/api/bikes", HTTP_GET, []() {
        char buf[2048];
        g_garage.toJson(buf, sizeof(buf));
        s_server.send(200, "application/json", buf);
    });

    s_server.on("/api/bikes", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        const String body = s_server.arg("plain");
        if (g_garage.fromJson(body.c_str())) {
            g_garage.save();
            g_garage.selectIndex(g_garage.activeIndex());
            s_server.send(200, "application/json", "{\"ok\":true}");
        } else {
            s_server.send(400, "application/json", "{\"ok\":false}");
        }
    });

    s_server.on("/api/screens", HTTP_GET, []() {
        char buf[1536];
        g_custom_screens.toJson(buf, sizeof(buf));
        s_server.send(200, "application/json", buf);
    });

    s_server.on("/api/screens", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        if (g_custom_screens.fromJson(s_server.arg("plain").c_str())) {
            g_custom_screens.save();
            s_server.send(200, "application/json", "{\"ok\":true}");
        } else {
            s_server.send(400, "application/json", "{\"ok\":false}");
        }
    });

    s_server.on("/api/config", HTTP_GET, []() {
        char buf[1536];
        g_config.toJson(buf, sizeof(buf));
        s_server.send(200, "application/json", buf);
    });

    s_server.on("/api/config", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        const String body = s_server.arg("plain");
        if (g_config.fromJson(body.c_str())) {
            g_config.save();
            s_server.send(200, "application/json", "{\"ok\":true}");
        } else {
            s_server.send(400, "application/json", "{\"ok\":false}");
        }
    });

    s_server.on("/api/diag", HTTP_GET, []() {
        char buf[1536];
        g_diag.buildJsonReport(buf, sizeof(buf));
        s_server.send(200, "application/json", buf);
    });

    s_server.on("/api/ota-online", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false,\"message\":\"Corps vide\"}");
            return;
        }
        JsonDocument req;
        if (deserializeJson(req, s_server.arg("plain"))) {
            s_server.send(400, "application/json", "{\"ok\":false,\"message\":\"JSON invalide\"}");
            return;
        }
        const char* ssid = req["ssid"] | "";
        const char* pass = req["pass"] | "";
        const bool apply = req["apply"] | false;

        const OtaResult res = g_online_ota.checkAndUpdate(ssid, pass, apply);
        JsonDocument out;
        out["ok"] = res.ok;
        out["updated"] = res.updated;
        out["latest_version"] = res.latest_version;
        out["message"] = res.message;
        String resp;
        serializeJson(out, resp);
        s_server.send(res.ok ? 200 : 500, "application/json", resp);
        if (res.updated) {
            delay(600);
            ESP.restart();
        }
    });

    s_server.on("/update", HTTP_POST,
        []() {
            const bool ok = !Update.hasError();
            s_server.send(ok ? 200 : 500, "text/plain",
                          ok ? "OTA OK! Redemarrage d'ESPerdu..." : "OTA FAILED");
            if (ok) {
                delay(500);
                ESP.restart();
            }
        },
        []() {
            HTTPUpload& up = s_server.upload();
            if (up.status == UPLOAD_FILE_START) {
                Serial.printf("[OTA] Receiving firmware: %s\n", up.filename.c_str());
                Update.begin(UPDATE_SIZE_UNKNOWN);
            } else if (up.status == UPLOAD_FILE_WRITE) {
                Update.write(up.buf, up.currentSize);
            } else if (up.status == UPLOAD_FILE_END) {
                if (Update.end(true)) {
                    Serial.printf("[OTA] Update success (%u bytes)\n", up.totalSize);
                } else {
                    Update.printError(Serial);
                }
            }
        }
    );

    s_server.on("/api/status", HTTP_GET, []() {
        const auto snap = g_telemetry.getSnapshot();
        JsonDocument doc;
        doc["variant"] = ESPERDU_VARIANT_NAME;
        doc["fw_version"] = ESPERDU_FW_VERSION;
        doc["active_bike"] = snap.active_bike_name;
        doc["battery_pct"] = snap.battery_pct;
        doc["battery_mv"] = snap.battery_mv;
        doc["sd_ready"] = snap.sd_ready;
        doc["sd_used_mb"] = g_sd.usedBytes() / 1048576.0;
        doc["sd_total_mb"] = g_sd.totalBytes() / 1048576.0;
        doc["gnss_fix"] = snap.gnss_fix;
        doc["gnss_sats"] = snap.gnss_sats;
        doc["jump_count"] = snap.jump_count;
        doc["best_jump_m"] = snap.best_jump_dist_m;
        doc["gpx_loaded"] = snap.gpx_name;
        JsonArray mapArr = doc["maps"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/maps", ".emap")) {
            JsonObject o = mapArr.add<JsonObject>();
            o["name"] = f.name;
            o["size"] = f.size;
        }
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
    });

    s_server.on("/api/files", HTTP_GET, []() {
        JsonDocument doc;
        JsonArray gpxArr = doc["gpx"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/gpx", ".gpx")) {
            JsonObject o = gpxArr.add<JsonObject>();
            o["name"] = f.name;
            o["size"] = f.size;
        }
        JsonArray trkArr = doc["tracks"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/tracks", ".gpx")) {
            JsonObject o = trkArr.add<JsonObject>();
            o["name"] = f.name;
            o["size"] = f.size;
        }
        JsonArray rideArr = doc["rides"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/rides", ".fit")) {
            JsonObject o = rideArr.add<JsonObject>();
            o["name"] = f.name;
            o["size"] = f.size;
        }
        JsonArray mapArr = doc["maps"].to<JsonArray>();
        for (const auto& f : g_sd.listDir("/maps", ".emap")) {
            JsonObject o = mapArr.add<JsonObject>();
            o["name"] = f.name;
            o["size"] = f.size;
        }
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
    });

    s_server.on("/download", HTTP_GET, []() {
        if (!s_server.hasArg("path") || !g_sd.isReady()) {
            s_server.send(400, "text/plain", "Missing path");
            return;
        }
        const String path = s_server.arg("path");
        if (!path.startsWith("/gpx/") && !path.startsWith("/tracks/") && !path.startsWith("/rides/")) {
            s_server.send(403, "text/plain", "Forbidden path");
            return;
        }
        File f = g_sd.fs().open(path, FILE_READ);
        if (!f) {
            s_server.send(404, "text/plain", "Not found");
            return;
        }
        const char* mime = path.endsWith(".fit") ? "application/octet-stream" : "application/gpx+xml";
        s_server.streamFile(f, mime);
        f.close();
    });

    s_server.on("/api/gpx-select", HTTP_POST, []() {
        if (!s_server.hasArg("path")) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        const String path = s_server.arg("path");
        if (!path.startsWith("/gpx/")) {
            s_server.send(403, "application/json", "{\"ok\":false}");
            return;
        }
        if (g_gpx_track.loadFromSd(path.c_str())) {
            strlcpy(g_config.get().default_gpx, path.c_str(), sizeof(g_config.get().default_gpx));
            g_config.save();
            s_server.send(200, "application/json", "{\"ok\":true}");
        } else {
            s_server.send(404, "application/json", "{\"ok\":false}");
        }
    });

    s_server.on("/api/delete", HTTP_DELETE, []() {
        if (!s_server.hasArg("path") || !g_sd.isReady()) {
            s_server.send(400, "text/plain", "Missing path");
            return;
        }
        const String path = s_server.arg("path");
        if (!path.startsWith("/gpx/") && !path.startsWith("/tracks/") &&
            !path.startsWith("/maps/") && !path.startsWith("/rides/")) {
            s_server.send(403, "text/plain", "Forbidden path");
            return;
        }
        const bool ok = g_sd.removeFile(path.c_str());
        if (ok && path.startsWith("/maps/")) g_map_engine.reloadPacks();
        s_server.send(ok ? 200 : 404, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
    });

    s_server.on("/upload-map", HTTP_POST,
        []() {
            s_server.send(200, "application/json", "{\"ok\":true}");
        },
        []() {
            HTTPUpload& up = s_server.upload();
            if (!g_sd.isReady()) return;
            if (up.status == UPLOAD_FILE_START) {
                String path = "/maps/" + up.filename;
                s_upload_file = g_sd.fs().open(path, FILE_WRITE);
            } else if (up.status == UPLOAD_FILE_WRITE) {
                if (s_upload_file) s_upload_file.write(up.buf, up.currentSize);
            } else if (up.status == UPLOAD_FILE_END) {
                if (s_upload_file) {
                    s_upload_file.close();
                    g_map_engine.reloadPacks();
                }
            }
        }
    );

    s_server.on("/upload", HTTP_POST,
        []() {
            s_server.sendHeader("Location", "/");
            s_server.send(303);
        },
        []() {
            HTTPUpload& up = s_server.upload();
            if (!g_sd.isReady()) return;
            if (up.status == UPLOAD_FILE_START) {
                String path = "/gpx/" + up.filename;
                s_upload_file = g_sd.fs().open(path, FILE_WRITE);
            } else if (up.status == UPLOAD_FILE_WRITE) {
                if (s_upload_file) s_upload_file.write(up.buf, up.currentSize);
            } else if (up.status == UPLOAD_FILE_END) {
                if (s_upload_file) {
                    s_upload_file.close();
                    String path = "/gpx/" + up.filename;
                    g_gpx_track.loadFromSd(path.c_str());
                }
            }
        }
    );

    // Cloud Sync configuration (Strava / Intervals.icu / Custom Webhook)
    s_server.on("/api/cloud-sync", HTTP_GET, []() {
        g_cloud_sync.loadConfig();
        const auto& c = g_cloud_sync.config();
        JsonDocument doc;
        doc["wifi_ssid"] = c.wifiSsid;
        doc["wifi_pass"] = c.wifiPass;
        doc["provider"] = static_cast<int>(c.provider);
        doc["endpoint_url"] = c.endpointUrl;
        doc["bearer_token"] = c.bearerToken;
        doc["api_key"] = c.apiKey;
        doc["insecure_tls"] = c.insecureTls;
        String out;
        serializeJson(doc, out);
        s_server.send(200, "application/json", out);
    });

    s_server.on("/api/cloud-sync", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        JsonDocument doc;
        if (deserializeJson(doc, s_server.arg("plain"))) {
            s_server.send(400, "application/json", "{\"ok\":false}");
            return;
        }
        CloudSyncConfig cfg = g_cloud_sync.config();
        strlcpy(cfg.wifiSsid, doc["wifi_ssid"] | cfg.wifiSsid, sizeof(cfg.wifiSsid));
        strlcpy(cfg.wifiPass, doc["wifi_pass"] | cfg.wifiPass, sizeof(cfg.wifiPass));
        cfg.provider = static_cast<CloudProvider>(doc["provider"] | static_cast<int>(cfg.provider));
        strlcpy(cfg.endpointUrl, doc["endpoint_url"] | cfg.endpointUrl, sizeof(cfg.endpointUrl));
        strlcpy(cfg.bearerToken, doc["bearer_token"] | cfg.bearerToken, sizeof(cfg.bearerToken));
        strlcpy(cfg.apiKey, doc["api_key"] | cfg.apiKey, sizeof(cfg.apiKey));
        cfg.insecureTls = doc["insecure_tls"] | cfg.insecureTls;
        g_cloud_sync.setConfig(cfg);
        const bool ok = g_cloud_sync.saveConfig();
        s_server.send(ok ? 200 : 500, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
    });

    // Helper: ensure STA link alongside SoftAP so browser receives HTTP response
    auto ensureApStaLink = []() -> bool {
        if (WiFi.status() == WL_CONNECTED) return true;
        g_cloud_sync.loadConfig();
        const auto& c = g_cloud_sync.config();
        if (c.wifiSsid[0] == '\0') return false;
        WiFi.mode(WIFI_AP_STA);
        WiFi.begin(c.wifiSsid, c.wifiPass);
        const uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 12000) {
            delay(100);
        }
        return WiFi.status() == WL_CONNECTED;
    };

    // Import GPX from direct URL (Komoot / VisuGPX / direct .gpx link) into /gpx/
    s_server.on("/api/gpx_url", HTTP_POST, [ensureApStaLink]() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"ok\":false,\"message\":\"Corps vide\"}");
            return;
        }
        JsonDocument req;
        if (deserializeJson(req, s_server.arg("plain"))) {
            s_server.send(400, "application/json", "{\"ok\":false,\"message\":\"JSON invalide\"}");
            return;
        }
        const char* url = req["url"] | "";
        const char* fname = req["filename"] | "";
        if (!url[0]) {
            s_server.send(400, "application/json", "{\"ok\":false,\"message\":\"URL manquante\"}");
            return;
        }
        ensureApStaLink();
        const CloudSyncResult res = g_cloud_sync.downloadGpxToSd(url, fname[0] ? fname : nullptr);
        JsonDocument out;
        out["ok"] = res.ok;
        out["http_status"] = res.httpStatus;
        out["bytes"] = res.bytesTransferred;
        out["saved_path"] = res.savedPath;
        out["message"] = res.message;
        String resp;
        serializeJson(out, resp);
        s_server.send(res.ok ? 200 : 500, "application/json", resp);
    });

    // Upload a .fit or .gpx ride file (or latest ride on SD) to Strava / Intervals.icu / Webhook
    s_server.on("/api/cloud-upload", HTTP_POST, [ensureApStaLink]() {
        String targetPath;
        String actName;
        if (s_server.hasArg("plain")) {
            JsonDocument req;
            if (!deserializeJson(req, s_server.arg("plain"))) {
                targetPath = req["path"] | "";
                actName = req["name"] | "";
            }
        }
        if (targetPath.isEmpty()) {
            const auto rides = g_sd.listDir("/rides", ".fit");
            if (!rides.empty()) {
                targetPath = "/rides/" + rides.back().name;
            } else {
                const auto trks = g_sd.listDir("/tracks", ".gpx");
                if (!trks.empty()) {
                    targetPath = "/tracks/" + trks.back().name;
                }
            }
        }
        if (targetPath.isEmpty()) {
            s_server.send(404, "application/json", "{\"ok\":false,\"message\":\"Aucune sortie .fit/.gpx sur SD\"}");
            return;
        }
        ensureApStaLink();
        const CloudSyncResult res = g_cloud_sync.uploadRideFile(
            targetPath.c_str(), actName.isEmpty() ? nullptr : actName.c_str());
        JsonDocument out;
        out["ok"] = res.ok;
        out["http_status"] = res.httpStatus;
        out["bytes"] = res.bytesTransferred;
        out["path"] = targetPath;
        out["message"] = res.message;
        String resp;
        serializeJson(out, resp);
        s_server.send(res.ok ? 200 : 500, "application/json", resp);
    });
}

} // namespace esperdu
