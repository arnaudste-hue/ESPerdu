# Changelog — ESPerdu OS

## [1.1.0] — 2026-12-20 (Pack Fonctions Clés GPS Vélo : ClimbPro, Radar BLE, FIT v2.0 & Cloud Sync)

### Navigation Avancée & Cartographie AMOLED
* **ClimbPro (`ClimbProEngine` + `ScreenClimb`)** : Détection automatique des côtes sur toute trace GPX (longueur ≥ 300 m, D+ ≥ 30 m, pente moy. ≥ 3 %) et profil AMOLED coloré par tranche de pente (vert `< 4 %`, jaune `4–7 %`, orange `7–10 %`, rouge `> 10 %`), distance/D+/pente moyenne restante et progression en direct.
* **Mode Track-Up (Cap en haut) & Pan tactile (`MapTileEngine` + `ScreenMap`)** : Bascule rapide **Nord / Cap en haut (`N / ▲`)**, déplacement tactile par glisser avec bouton **Recentrer** automatique.
* **Back-to-Start / TracBack & Vecteur Retour (`BackToStartEngine`)** : Enregistrement fil d'Ariane (512 pts), retour au départ par le chemin inverse (*TracBack*) ou ligne directe (*Direct-to-Start*), et flèche de retour vers la trace en cas de hors-trace.
* **Waypoints & POI `<wpt>` (`WaypointManager`)** : Parsing complet des `<wpt>` GPX et ajout de POI terrain (`Eau`, `Sommet`, `Abri`, `Danger`) persistés dans `/pois.json`, affichés sur la carte avec distance au prochain POI.

### Entraînement, Profils & Sécurité
* **Tours / Laps (`LapManager`)** : Laps manuels (appui court) et **Auto-Lap** configurable par distance, récapitulatif et intégration FIT.
* **Rappels Nutrition / Hydratation & Zones (`RideAlertsEngine` + `OverlayAlerts`)** : Alertes périodiques *Boire* / *Manger* configurables et alertes de dépassement de zones cardio/puissance avec bannière acquittable au tap.
* **Profils d'Activité** : Sélection persistée (VTT, Enduro, VTTAE, Gravel/Route) dans `/config.json`.
* **Historique des Sorties & Menu Fin de Sortie (`RideHistory` + `ScreenHistory` + `ScreenRideEnd`)** : Bilan complet à l'arrêt (**Reprendre / Sauvegarder / Supprimer**, distance, D+, durée, Vmoy, FC moy, sauts, calories, Laps) et navigateur d'historique SD (totaux Semaine/Mois/Total, rechargement trace / mode Ghost).
* **Alarme Antivol IMU — Pause Café (`BikeAlarm`)** : Surveillance accéléromètre (`ARMING / ARMED / WARNING / TRIGGERED`), alarme sonore + alerte distante, désarmement par maintien appui long 3 s.

### Capteurs BLE, Calibration, Export FIT v2.0 & Cloud Sync
* **Radar arrière BLE (`RadarProvider` + `OverlayAlerts`)** : Compatible Garmin Varia / radars BLE, barre latérale AMOLED temps réel (jusqu'à 8 véhicules, distance et niveau de menace).
* **Transmissions électroniques BLE (`DrivetrainProvider`)** : Support **Shimano Di2** et **SRAM AXS** (braquet affiché ex. `32×42`, batterie dérailleur, compteur de changements de vitesse).
* **Notifications Smartphone BLE (`PhoneNotifyManager`)** : Serveur GATT concurrent (Gadgetbridge / ANCS) pour alertes Appel / SMS / App affichées en bannière discrète.
* **Calibration Altimètre & Circonférence Roue** : Recalage manuel de l'altimètre barométrique sur une borne connue (`calibrateToAltitude` + offset persisté) et circonférence de roue configurable par vélo (`wheelCircumferenceMm`) pour capteur CSC.
* **Export natif `.fit` v2.0 (`FitWriter`) & Cloud Sync (`CloudSyncClient`)** : Enregistrement binaire ANT+ FIT v2.0 dans `/rides/` (compatible Strava / Intervals.icu / Garmin Connect), synchronisation Wi-Fi (Strava, Intervals.icu, Webhook) et téléchargement GPX direct par URL.
* **Écrans Perso étendus (28 métriques)** : Ajout des 4 métriques `Temps Tour (Lap)`, `Distance Tour`, `Braquet Di2/AXS` et `Reste Côte ClimbPro` (indices `24..27`).

### Outils Compagnons (`desktop/`, `web/`, `tools/`)
* **`desktop/esperdu_manager.py`** : Nouvel onglet **Écrans Perso** (parité USB `GET_SCREENS` / `SET_SCREENS`, pages 1–3, layouts `2×2 / 2×3 / Hero 1+4`, 28 métriques + aperçu AMOLED), **Import GPX par URL** (direct / VisuGPX) et **Inspecteur `.FIT` / historique `/rides/`**.
* **`web/gpx.html` & `deploy_esperdu/web/gpx.html`** : Visualisation des `<wpt>` sur Leaflet, outil d'ajout de POI (`Eau`, `Sommet`, `Abri`, `Danger`) avant export GPX et panneau **Aperçu ClimbPro**.
* **`tools/gpx_validator.py`** : Extraction des `<wpt>` et détection automatique des côtes (`detect_climbs`).

## [1.0.0-rc1] — 2026-12-20 (Pack VTT Avancé : Garage, Chute/ICE, Sauts & Réglages Locaux)

### Écrans de Données Personnalisés (`CustomScreensManager` + `ScreenCustom`)
* Jusqu'à **3 pages de données personnalisées** en plus des écrans de base (`/screens.json` sur SD + NVS), activables/masquables indépendamment dans le cycle de navigation.
* **3 dispositions AMOLED** : *1 Grand Champ + 4*, *4 Grands Champs (2×2)* ou *6 Champs (2×3)*.
* **24 métriques VTT / VTTAE disponibles** : Vitesse, Moyenne, Max, Cardio, Zone FC, Batterie VAE, Mode VAE, Autonomie, Cadence, Puissance W, Altitude, Pente %, D+, D-, Reste D+ GPX, Distance, Chrono, Heure, Température, Batterie GPS, Sauts (nb), Meilleur Saut, Grit Trail, Delta Ghost PR.
* Éditeur visuel intégré dans **`http://esperdu.local`** (onglet *Écrans Perso*, mise à jour instantanée sans redémarrage) et commandes USB-CDC (`GET_SCREENS` / `SET_SCREENS`).

### Jalon 04 — Terrain, Maintenance & Release IP65
* **Mise à jour Firmware Sans Fil (OTA Wi-Fi)** (`POST /update` sur `http://esperdu.local`) : Flashage sans fil de `firmware.bin` sur partition OTA `app0`/`app1` sans ouvrir le bouchon USB-C étanche IP65, avec redémarrage automatique.
* **Diagnostic Matériel & Scanner Bus I2C intégré** (`HardwareDiagnostics`, `GET /api/diag`) : Détection et identification automatique des puces I2C (`FT6336`, `CST816S`, `CST9217`, `QMI8658`, `PCF85063`, `BMP280`, `VEML7700`, `AXP2101`), PSRAM/Heap, GNSS, batterie et SD.
* **Auto-Pause réelle & Résumé de Sortie JSON** : Pause automatique sous `1,5 km/h` pendant 5 s, reprise à `2,5 km/h`, et sauvegarde d'un résumé JSON compagnon (`/tracks/ESPerdu_YYYYMMDD_HHMMSS.json`) à la clôture de chaque sortie.
* **Packager de Release (`tools/build_release.py`)** : Empaquette les 5 binaires `firmware.bin` + empreintes `SHA256SUMS.txt` dans `release/<version>/`.

### Garage Multi-Vélos & Entretien (`BikeGarage`)
* Jusqu'à **6 vélos personnalisables** (`/bikes.json` sur SD + NVS) : nom, musculaire ou VTTAE, circonférence de roue, capacité batterie Wh, protocole VAE, **mémo suspensions (Fourche/Amorto PSI)** et **pressions pneus (AV/AR bar)**.
* **Suivi d'entretien automatique** : odomètre vélo, compteur chaîne (alerte > 1500 km) et heures fourche (alerte > 50 h), réinitialisables en 1 clic sur `http://esperdu.local`.
* Changement de vélo en **1 tap** depuis l'écran Réglages du compteur.

### Système d'Alerte de Chute 3 Niveaux & Fiche Médicale ICE (`CrashAlertSystem`)
* **Filtrage anti-faux-positifs VTT** : sensibilité réglable (`XC 4.5 G` / `Trail 5.5 G` / `Enduro 6.5 G`) + vérification d'immobilité 5 s (les gros sauts / drops suivis de roulage s'annulent silencieusement).
* **Compte à rebours 30 s** plein écran avec alarme piézo, bouton géant *« JE VAIS BIEN (ANNULER) »* et annulation par bouton physique.
* **Mode SOS actif** : émission balise `SOS` simultanée sur **ESP-NOW Kiroule + LoRa 868 MHz**, affichage plein écran de la **Fiche Médicale ICE** (Nom, Groupe sanguin, Tél urgence, Allergies, coordonnées GPS exactes) et balise sonore de localisation.
* Bouton **« Tester Alerte Chute / Fiche ICE »** directement dans les réglages locaux.

### Réglages Locaux & Fonctions Bonus VTT
* **Écran Réglages Locaux enrichi** (liste défilante AMOLED) : sélecteur vélo + mémo PSI/bar, portail Wi-Fi + QR Code, sensibilité chute, Auto-Pause (`< 1,5 km/h`), Buzzer, Profil Batterie, Luminosité AMOLED, Mode Démo.
* **Portail `http://esperdu.local` à onglets** : *Garage Vélos*, *Chute / ICE & Réglages*, *Traces GPX* (sauvegarde instantanée JSON via `/api/bikes` et `/api/config`).
* **Détecteur de Sauts (`JumpDetector`)** : mesure du temps en l'air (*Air-Time* en secondes) et distance estimée par détection de chute libre `QMI8658` (`< 0,35 G`), toast temps réel *« SAUT ! 0.62s · 4.8m »* et suivi du meilleur saut de la sortie.
* **Indicateur de rugosité du terrain (Grit RMS)** calculé en continu depuis l'accéléromètre.

## [0.9.5-beta] — 2026-12-20 (Jalons 01, 02 & 03 Roadmap Complets)

### Jalon 01 — Socle HW & Drivers (Compléments)
* **Capteur de luminosité ambiante `VEML7700` (`0x10`)** : `Veml7700Driver` avec courbe logarithmique Auto-Lux OLED (75–255) adaptée plein soleil / sous-bois.
* **PMIC `AXP2101` (`0x34`)** : Lecture directe jauge batterie matérielle (`0xA4`), tension et détection charge VBUS sur Version D (`Top-Cap Round` 1,75"), avec repli automatique ADC sur 2,41".

### Jalon 02 — Navigation Turn-By-Turn (TBT) & VTTAE
* **Moteur Turn-By-Turn (`TbtEngine`)** : Détection géométrique automatique des virages (Gauche, Droite, Épingle, Demi-tour, Arrivée) sur toute trace GPX chargée, bandeau flottant sur la carte, alerte hors-trace (`> 40 m`) et double-bip piézo + réveil écran à 60 m et 15 m.
* **Nouveaux providers BLE VTTAE (`IEBikeProvider`)** : Ajout de **Shimano STEPS / EP8**, **Giant SyncDrive / RideControl** et **BLE Cycling Power (`0x1818` / `0x2A63`)** en complément de Specialized Turbo, BLE CSC et du pont ANT+ LEV.

### Jalon 03 — Kiroule ESP-NOW, Mode Race Ghost & Portail `esperdu.local`
* **Kiroule ESP-NOW + Parking Join 10 s (`EspNowKiroule`)** : Réseau maillé 2,4 GHz disponible sur les **4 variantes** (sans LoRa requis). Synchronisation de groupe en 10 s au parking, balises position/altitude/cardio/SOS toutes les 5 s et marqueurs potes affichés directement sur la carte.
* **Mode Race Ghost & Spéciales Enduro (`RaceGhostEngine`)** : Fantôme virtuel PR sur la trace GPX, delta chrono temps réel (`-0.0 s` vert en avance / `+0.0 s` rouge en retard), point magenta sur la carte et déclenchement distant Haut↔Bas via ESP-NOW.
* **Écran dédié Kiroule & Race (`ScreenKiroule`)** : Radar potes, bouton *Parking Join 10s* et chrono Spéciale Ghost.
* **Portail `http://esperdu.local` (`ESPmDNS`) + QR Code Wi-Fi** : Affichage d'un QR Code scannable (`lv_qrcode`) directement sur l'écran AMOLED Réglages pour connecter son smartphone en 1 seconde.

## [0.9.0-beta] — 2026-12-19

### Firmware (`firmware/`)
* **Architecture Dual-Core FreeRTOS** (Core 0 capteurs/radios/SD, Core 1 LVGL 8.3 60 fps) sur ESP32-S3R8 (16 Mo Flash / 8 Mo OPI PSRAM).
* **HAL Multi-Variantes** (`platformio.ini` + `include/boards/`):
  * `esperdu_slim` & `esperdu_slim_demo` (Waveshare 2,41" RM690B0 450×600, 2 boutons)
  * `esperdu_enduro` (4 boutons gants, Rain-Lock, GNSS 5 Hz)
  * `esperdu_ultraraid` (SX1262 LoRa 868 MHz + Pont UART nRF52840 ANT+ LEV)
  * `esperdu_round` (Waveshare 1,75" CO5300 466×466, UI circulaire native, SDMMC 1-bit)
* **Driver QSPI AMOLED natif** (`driver/spi_master.h` Quad-IO 40 MHz, alignement 2 px, DCS `0x51` luminosité & `SLPIN`/`SLPOUT`).
* **Capteurs & Fusion** :
  * `GnssDriver` (u-blox M10 UART + TinyGPS++ + UBX `CFG-RATE` 1–5 Hz).
  * `BaroDriver` (BMP280/BME280 I2C + filtre complémentaire GNSS + hystérésis D+/D- 3 m + pente lissée %).
  * `ImuRtcDriver` (QMI8658 détection chute > 5,5 G avec compte à rebours 30 s + PCF85063 RTC).
  * `TouchDriver` (auto-détection FT6336 / CST816S / CST9217 + Rain-Lock matériel).
  * `InputDriver` (anti-rebond 30 ms, appui court / long 750 ms, 2 ou 4 boutons).
  * `Buzzer` (LEDC PWM non-bloquant : clic, lock, fix GPS, TBT, alerte cardio, alarme chute).
* **BLE & VAE Modulaire (`NimBLE-Arduino`)** :
  * Client GATT Heart Rate (`0x180D` / `0x2A37`, 8-bit & 16-bit BPM + 5 zones).
  * Interface abstraite `IEBikeProvider` + décodeurs `SpecializedTurboProvider` et `GenericCscEBikeProvider`.
* **Cartographie, GPX & Wi-Fi Sync** :
  * `GpxTrack` (parser GPX 1.1 PSRAM compatible Trailforks/Pinkbike/Komoot, projection off-track & D+ restant).
  * `GpxRecorder` (enregistrement crash-safe GPX 1.1 avec extensions Garmin HR/Cadence).
  * `MapTileEngine` (tuiles hors-ligne `/maps/{z}/{x}/{y}.bin` RGB565 avec cache LRU 12 tuiles PSRAM + fallback topographique procédural + trace verte fluo + flèche cyan).
  * `WifiSyncServer` (AP local `ESPerdu-Sync` / `192.168.4.1`, interface web sombre upload/download GPX).
* **Interface AMOLED LVGL 8.3** fidèle aux maquettes `UI2`/`UI3`/`UI4` + UI circulaire `ScreenRound`.
* **Simulateur embarqué (`DemoSimulator`)** permettant de tester l'OS sur carte Waveshare nue.

### Outils PC (`tools/`) & Documentation (`docs/`, `web/`)
* `tools/tile_builder.py` : Générateur de tuiles hors-ligne OpenTopoMap / OSM / CyclOSM converties en thème sombre AMOLED RGB565 `.bin`.
* `tools/gpx_validator.py` : Inspecteur et validateur de traces GPX (distance, D+ hystérésis, empreinte PSRAM).
* Documentation complète (`README.md`, `ARCHITECTURE.md`, `HARDWARE_PINOUTS.md`, `BUILD_AND_FLASH.md`, `PROTOCOLS.md`).
* Nouvelle page web `web/firmware.html` synchronisée dans `deploy_esperdu/web/`.
