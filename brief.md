# BRIEF PROJET : ESPerdu — Compteur GPS Vélo Open Source (ESP32-S3 AMOLED)
*(Nom de code HFR : **ESPerdu** — alternatives : Gar-Radin, QualitayNav)*

## 1. Objectif du projet
Concevoir et développer un compteur GPS vélo / VTT open source, compact, étanche et 100 % sourcé en France / UE (zéro taxe douanière hors-UE, budget livré **~130 à 158 € TTC**), basé sur une carte **Waveshare ESP32-S3-Touch-AMOLED-2.41**.

Le projet couvre deux volets :
1. **Firmware embarqué** : Cartographie hors-ligne OpenStreetMap, suivi/enregistrement GPX (compatible traces exportées depuis Trailforks / Pinkbike), télémétrie cardio BLE et intégration modulaire des données VAE.
2. **Mécanique / CAO 3D** : Boîtier étanche imprimable en 3D compatible avec les supports quart-de-tour Garmin existants.

---

## 2. Architecture Matérielle & BOM (Stock FR/UE vérifié, port inclus)

| Brique | Composant retenu | Source (FR/UE) | Prix est. (TTC) | Interface & Notes techniques |
| :--- | :--- | :--- | :--- | :--- |
| **MCU + Écran** | **Waveshare ESP32-S3-Touch-AMOLED-2.41** *(version nue ou `-B`, livrée avec 2 câbles `SH1.0 4PIN`)* | RobotShop EU | ~55–65 € *(+ ~7–10 € port)* | ESP32-S3, 8 Mo PSRAM, 16 Mo Flash, dalle 2,41" **450×600** (800 nits, QSPI `RM690B0`), tactile I2C, MicroSD, IMU 6 axes (`QMI8658`), RTC (`PCF85063`), chargeur LiPo (`MX1.25`). PCB : **61,6 × 44,7 × 11,5 mm**. |
| **GNSS + Boussole** | **NewBeeDrone M10Q Micro** *(ou **Axisflying M10 + QMC5883**)* | studioSPORT (FR) | 23,90 € *(ou 33,90 €)* *(+ ~4,90 € port)* | Multi-constellations u-blox M10 (UART) + compas magnétique (I2C). Antenne céramique orientée vers le ciel. Vérifier tension VCC requise (3,3 V vs 5 V/VSYS). |
| **Baromètre** | **DFRobot BMP280 `SEN0372`** *(code GoTronic 37086)* | GoTronic (FR) | 7,60 € *(port groupé 5,90 €)* | Bus I2C partagé (via câble `SH1.0`). Calcul du dénivelé (D+) et de la pente instantanée. |
| **Batterie LiPo 1S** | **Accu LiPo 3,7 V 2200 mAh `L903759`** | GoTronic (FR) | 16,50 € *(port groupé)* | Dimensions réelles : **61,5 × 38 × 9,5 mm**. **Attention** : adapter/souder un connecteur **MX1.25 2 broches** et **vérifier la polarité `+`/`-` au multimètre** avant branchement sur la Waveshare. |
| **Commandes** | **2× Boutons poussoirs subminiatures 6×6 mm `KRS0611`** *(code 07125)* | GoTronic (FR) | ~0,80 € *(port groupé)* | 2 GPIO libres (pull-up interne). Indispensables sous la pluie / avec gants (verrouillage tactile, zoom, changement d'écran). |
| **Fixation vélo** | **Kit de réparation languette mâle Garmin Edge** *(à visser)* | Amazon.fr (UE) | ~8–10 € *(0 à 4 € port)* | Pièce moulée par injection (remplaçable), boulonnée par 2 vis dans la coque arrière. |
| **Divers / Stockage** | MicroSD 16 ou 32 Go (FAT32), 6 inserts laiton M2.5, vis inox M2.5, connecteur MX1.25 | Stock perso / GSB | — | Cartes OSM hors-ligne + traces GPX. |
| **TOTAL LIVRÉ** | **100 % FR / UE (frais de port inclus)** | **3–4 paniers** | **~130 à 158 €** | **~130–148 €** avec NewBeeDrone M10Q / **~140–158 €** avec Axisflying M10. |

---

## 3. Architecture Logicielle (Firmware)

* **Environnement** : PlatformIO (C++ / ESP-IDF ou Arduino framework).
* **Base recommandée** : S'inspirer ou forker **`IceNav-v3`** (`jgauchia/IceNav-v3`) pour le moteur cartographique, avec **LVGL** + **LovyanGFX** configuré pour le driver AMOLED QSPI `RM690B0` (résolution 450×600, mode portrait).

### Fonctionnalités attendues
1. **Cartographie & Navigation**
   * Lecture de fonds de carte **OpenStreetMap hors-ligne** (tuiles ou vectoriel, thème sombre optimisé AMOLED) depuis la MicroSD.
   * Chargement et affichage de traces **.GPX** (notamment issues d'exports manuels Trailforks / Pinkbike).
   * Serveur web Wi-Fi local (à la demande) pour transférer les fichiers GPX sans retirer la carte SD.
2. **Tracking (Enregistrement)**
   * Enregistrement de la sortie sur MicroSD au format **.GPX** (coordonnées GNSS + altitude barométrique lissée + fréquence cardiaque).
3. **Capteurs BLE (`NimBLE`)**
   * **Ceinture cardio** : Client GATT standard *Heart Rate Service* (`0x180D`) pour affichage temps réel (BPM + zone cardiaque) et logging dans le GPX.
   * **Données VAE (Architecture modulaire)** : Prévoir une interface abstraite `EBikeProvider` en BLE (l'ESP32-S3 n'ayant pas d'ANT+ natif) permettant d'injecter batterie %, mode d'assistance, autonomie estimée et cadence via décodage GATT propriétaire selon le moteur.
4. **Gestion d'énergie & Ergonomie**
   * Gestion de la luminosité AMOLED + mode veille écran / extinction pixels noirs (`#000000`).
   * Verrouillage/déverrouillage du tactile capacitif par appui bouton physique.

---

## 4. Spécifications UI / UX (LVGL – 450×600 Portrait)

* **Charte graphique** : Fond noir pur (`#000000`) obligatoire pour le contraste en plein soleil et l'autonomie sur AMOLED. Typographie sans-serif haute lisibilité.
* **Barre d'état supérieure (commune)** : Fix GPS, icônes BLE (Cardio / VAE), heure (RTC), batterie compteur (%).
* **3 écrans principaux (navigation par swipe ou bouton physique)** :
  1. **Navigation** : Carte OSM sombre (70–75 % de la hauteur), trace GPX vert fluo, flèche de position orientée, boutons zoom `+`/`-`, bandeau bas 3 champs (`Vitesse`, `Cardio`, `Batterie/Mode VAE`).
  2. **Tableau de bord Télémétrie** : Vitesse en très gros en haut ; ligne centrale (`Cardio + barre de zone` | `Batterie VAE + Mode + Autonomie`) ; ligne basse (`D+`, `Cadence`, `Distance`) ; pied de page (`REC` + chrono).
  3. **Profil altimétrique & Contrôles rapides** : Haut : graphe de profil GPX avec position actuelle, pente instantanée (%) et D+ restant. Bas : grille 2×2 de gros boutons utilisables avec des gants (`Verrouillage tactile`, `Statut Cardio BLE`, `Statut VAE BLE`, `Pause/Stop GPX`).

---

## 5. Spécifications Mécaniques & Boîtier 3D

* **Dimensions cibles** : **~82–85 × 56 × 24–26 mm** (hors ergots Garmin), ajustées autour de l'empilement réel.
* **Agencement interne** :
  * Empilement : Écran/PCB Waveshare (`61,6 × 44,7 × 11,5 mm`) + batterie LiPo `L903759` (`61,5 × 38 × 9,5 mm`) placée derrière le PCB.
  * **Zone antenne GNSS** : Dégagement dédié de ~12 mm en partie haute au-dessus de l'écran, sans aucune pièce métallique ni batterie entre l'antenne céramique et le ciel.
* **Matériaux d'impression** :
  * Coque (2 demi-coques) : **PETG** ou **ASA** (résistance UV et chaleur estivale, pas de PLA).
  * Étanchéité (cible IP54/IP65) : Gorge périphérique pour **joint continu en TPU**, membranes/cabochons TPU pour les 2 boutons latéraux (`KRS0611`), bouchon TPU captif pour le port USB-C en bas.
* **Assemblage & Fixation vélo** :
  * Fermeture de la coque par **4 vis inox M2.5** sur inserts laiton.
  * Fixation **Garmin quart-de-tour** : **NE PAS** imprimer les ailettes directement avec la coque. Prévoir un lamage arrière avec **2 inserts laiton** pour boulonner l'embase mâle Garmin vissable.

---

## 6. Plan d'action initial pour Antigravity

1. **Hardware & Pinout** : Valider le mapping exact des broches de la Waveshare ESP32-S3-Touch-AMOLED-2.41 (UART GNSS, I2C BMP280/compas, alimentation module M10Q, 2 GPIO boutons `KRS0611`) et produire le schéma de câblage.
2. **Setup Firmware** : Initialiser le projet PlatformIO (`esp32-s3-devkitc-1` / board custom 8 Mo PSRAM), valider l'affichage LVGL sur l'AMOLED `RM690B0` et le tactile.
3. **Prototypage UI** : Implémenter les 3 écrans LVGL avec données simulées (mock) avant d'intégrer les drivers capteurs.
4. **Intégration Capteurs & Carto** : Brancher GNSS M10Q + BMP280 + MicroSD (OSM/GPX) + client `NimBLE` Cardio (`0x180D`) + stub `EBikeProvider`.
5. **CAO 3D (`build123d`)** : Générer le boîtier paramétrique à partir des cotes réelles de la Waveshare (`61,6 × 44,7 × 11,5 mm`), de la LiPo `L903759` (`61,5 × 38 × 9,5 mm`), du module M10Q et de l'embase Garmin vissable.