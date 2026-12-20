# Guide d'impression FDM & Assemblage — Famille ESPerdu (4 Variantes)

Tous les fichiers `.stl` de ce dossier sont générés en CAO B-Rep (`build123d`), vérifiés **watertight / manifold**, orientés **directement à plat sur le plateau (`Z = 0.00 mm`)** et conçus pour s'imprimer **sans aucun support** (`0 % supports`) avec des tolérances d'assemblage FDM calibrées (`0,25–0,30 mm`).

---

## 1. Paramètres Slicer recommandés (Bambu Studio / PrusaSlicer / OrcaSlicer)

| Paramètre | Pièces rigides (`*_PETG.stl`) | Pièces souples (`*_TPU95A.stl`) |
| :--- | :--- | :--- |
| **Matériau** | **PETG / PETG-CF / ASA** *(pas de PLA : chaleur & UV)* | **TPU 95A** |
| **Buse / Hauteur de couche** | `0,4 mm` / **`0,20 mm`** *(3 couches = 0,60 mm pour l'inlay Redface)* | `0,4 mm` / `0,20 mm` |
| **Périmètres (Wall loops)** | `4` *(parois 2,6 mm quasi pleines)* | `3` |
| **Remplissage (Infill)** | `25 %` Gyroid | `100 %` pour joints/boutons, `20 %` Gyroid pour ArmorBumper |
| **Supports** | **DÉSACTIVÉS (0 support)** | **DÉSACTIVÉS (0 support)** |
| **Orientation plateau** | **Déjà orienté prêt à trancher !** *(FrontShell & Redface face vers le bas sur plateau PEI texturé)* | **Déjà orienté à plat !** |

---

## 2. Inlay Redface HFR (AMS / MMU ou Mono-extrudeur)

- **Multi-couleurs (AMS / MMU)** : chargez `*_Redface_Red_PETG.stl` + `*_Redface_Black_PETG.stl` ensemble (ils partagent exactement la même origine et n'ont aucun chevauchement). Imprimez face vers le bas (`0,60 mm` = 3 couches à `0,20 mm`), puis clipsez/collez au cyanoacrylate ou à l'époxy dans le lamage prévu sur la façade (`0,15 mm` de jeu radial).
- **Mono-extrudeur** : imprimez le disque rouge (`0,60 mm`) et les traits noirs séparément, ou utilisez un changement de filament manuel (`M600`).

---

## 3. Contenu & Quincaillerie par variante

### `01_slim_hfr/` — ESPerdu Slim HFR (54 × 92 mm)
- `01_Slim_BackShell_PETG.stl` : coque arrière avec lamage Garmin (`Ø34,2 × 0,8 mm`), cloison LiPo/GNSS, évent baromètre `Ø1,7 mm` (membrane ePTFE), gorge de joint périphérique.
- `01_Slim_FrontShell_PETG.stl` : façade imprimée face vers le bas, logement AMOLED étagé, 4 puits d'inserts laiton M2.5 (`Ø3,6 mm`), lamage Redface `Ø14,5 mm`.
- `01_Slim_Gasket_TPU95A.stl`, `01_Slim_Buttons_2x_TPU95A.stl` (à collerette anti-perte), `01_Slim_USBC_Plug_TPU95A.stl`.
- `01_Slim_Redface_Red_PETG.stl` + `01_Slim_Redface_Black_PETG.stl`.
- **Quincaillerie** : 6× inserts laiton `M2.5 × 4 mm` (4 coins + 2 embase Garmin), 4× vis inox `M2.5 × 12 mm`, 2× vis `M2.5 × 6 mm` + embase mâle Garmin.

### `02_enduro_armor/` — ESPerdu Enduro Armor (58 × 84 mm)
- `02_Enduro_BackShell_PETG.stl`, `02_Enduro_FrontShell_PETG.stl`, `02_Enduro_GNSS_Cap_PETG.stl` *(avec lamage Redface `Ø11,8 mm` sur le dessus)*, `02_Enduro_TopShelf_PETG.stl`.
- `02_Enduro_ArmorBumper_TPU95A.stl` *(coque pare-chocs monobloc à glisser autour du boîtier, jeu `0,30 mm`, 0 support)*, `02_Enduro_Gasket_TPU95A.stl`, `02_Enduro_Buttons_4x_TPU95A.stl`, `02_Enduro_USBC_Plug_TPU95A.stl`.
- `02_Enduro_Redface_Red_PETG.stl` + `02_Enduro_Redface_Black_PETG.stl`.
- **Quincaillerie** : 6× inserts laiton `M2.5 × 4 mm`, 4× vis inox `M2.5 × 14 mm`, 2× vis `M2.5 × 6 mm` + embase Garmin.

### `03_ultraraid_lora/` — ESPerdu UltraRaid LoRa (56 × 104 mm)
- `03_UltraRaid_BackShell_PETG.stl` *(carénage latéral antenne LoRa 868 MHz intégré avec chanfrein 45° sans support, cloison RF, lamage Garmin + lamage dock magnétique pogo 4 broches + 2 aimants `Ø4 mm`)*.
- `03_UltraRaid_FrontShell_PETG.stl` *(lamage Redface `Ø15,0 mm`)*, `03_UltraRaid_Gasket_TPU95A.stl`, `03_UltraRaid_Buttons_3x_TPU95A.stl`.
- `03_UltraRaid_Redface_Red_PETG.stl` + `03_UltraRaid_Redface_Black_PETG.stl`.
- **Quincaillerie** : 6× inserts laiton `M2.5 × 4 mm`, 4× vis inox `M2.5 × 14 mm`, 2× aimants néodyme `Ø4 × 1,5 mm`, 4× pogo pins, 2× vis `M2.5 × 6 mm` + embase Garmin.

### `04_round_topcap/` — ESPerdu Round TopCap (Ø54 mm)
- `04_Round_BackShell_PETG.stl` *(perçage central `M6` avec lamage interne tête de vis potence + centrage `Ø35,4 mm` sur capot alu, 3 vis radiales M2.5 à 120°)*.
- `04_Round_FrontBezel_PETG.stl` *(lunette moletée 36 crans + bossage intégré à 6h avec lamage Redface `Ø8,8 mm`, imprimée face vers le bas sans support)*, `04_Round_SensorCarrier_PETG.stl`.
- `04_Round_Gasket_TPU95A.stl`, `04_Round_Buttons_2x_TPU95A.stl`.
- `04_Round_Redface_Red_PETG.stl` + `04_Round_Redface_Black_PETG.stl`.
- **Quincaillerie** : 3× inserts laiton `M2.5 × 4 mm`, 3× vis inox `M2.5 × 12 mm`, 1× vis potence `M6` (titane/inox) + capot de potence 1-1/8".
