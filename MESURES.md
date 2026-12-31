# MESURES.md

Machine utilisée pour l'ensemble des relevés ci-dessous :
- **CPU :** Intel(R) Core(TM) i7-8565U @ 1.80 GHz (4 cœurs / 8 threads)
- **GPU :** Intel(R) UHD Graphics 620 (iGPU intégré)
- **OS / Build :** Windows x64 — binaire `Release` compilé avec Jenga `2.12.1` (`clang-mingw` 18, `R3D 1.1.0` + `NKCanvasReseau 1.1.0`)
- **Méthode :** `NkChrono` (`NKTime/NkChrono.h`), première image exclue des moyennes pour écarter le coût d'initialisation des pipelines et du ciel procédural. Nous distinguons `cpuRenduMoy` (temps pur CPU de préparation, mise à jour et soumission 3D/2D avant `Present`) et `totalMoy` (durée complète d'une itération de boucle `WaitFrame` → `Present` → `EndFrame`).

---

## 1. Temps d'image — S1 (pièce fil de fer 1:1, deux yeux, simulateur NKXR)

| Date | Membre | Machine | Mode | Images mesurées | Moyenne (ms) | FPS | Min (ms) | Max (ms) | Vues localisées |
|------|--------|---------|------|-----------------|--------------|-----|----------|----------|-----------------|
| 2026-12-20 | 23P026 | i7-8565U / Intel UHD 620 | Simulateur NKXR, VSync activé | 1771 | 16.655 | 60.0 | 0.838 | 71.067 | 1772 / 1772 |

* **Analyse S1 :** La moyenne de `16.655 ms` (60.0 FPS) correspond à la cadence écran sous VSync (`1000 / 60 ≈ 16.67 ms`). Le minimum de `0.838 ms` montre le coût très léger du tracé fil de fer initial.

---

## 2. Panneau spatial lisible — S3 / S5

Mesures physiques du panneau d'instructions accroché au mur Nord (`Z = -1.86 m`, relevé `[InterfaceVR]` au démarrage) :
- **Dimensions du panneau :** `0.96 m × 0.44 m`
- **Hauteur de lettre :** `45 mm`
- **Distance typique de lecture :** `2.20 m`
- **Taille angulaire verticale :** `1.17°` (lisible sans effort dans le simulateur stéréo).

---

## 3. Coût stéréo et optimisation — S4 (1 lancement, Vulkan et DirectX 11)

Scène complète de l'infirmerie (`147` blocs architecturaux + `13` meubles et équipements chargés depuis `data/objets.txt`, soit `160` objets par œil avant élimination), mesurée avec `--sans-vsync` :

| Date | Membre | Backend RHI | Mode | Images | `cpuRenduMoy` (ms) | `totalMoy` (ms) | `totalMin` (ms) | Soumis / img | Éliminés / img |
|------|--------|-------------|------|--------|--------------------|-----------------|-----------------|--------------|----------------|
| 2026-12-27 | 23P026 | Vulkan | `--mono` (1 œil) | 299 | — | 70.116 | 60.823 | 13.0 | 147.0 |
| 2026-12-27 | 23P026 | Vulkan | `--stereo` (`optim=OUI`) | 299 | — | 183.313 | 118.655 | 54.2 | 265.8 |
| 2026-12-27 | 23P026 | Vulkan | `--stereo --sans-optim` | 281 | — | 200.643 | 127.150 | 320.0 | 0.0 |
| 2026-12-27 | 23P026 | DirectX 11 | `--mono` (1 œil) | 179 | 0.769 | 50.209 | 7.193 | 13.0 | 147.0 |
| 2026-12-27 | 23P026 | DirectX 11 | `--stereo` (`optim=OUI`) | 179 | 1.418 | 68.245 | 5.089 | 26.0 | 294.0 |
| 2026-12-27 | 23P026 | DirectX 11 | `--stereo --sans-optim` | 179 | 1.330 | 80.872 | 7.016 | 320.0 | 0.0 |

---

## 4. Répétition ×3 sous DirectX 11 (suite au retour du jalon 4) — S5 (2026-12-31)

Pour éviter de conclure à partir d'un seul lancement bruité, chaque cas a été relancé **trois fois de suite** (`119` images mesurées par exécution, `--sans-vsync --muet`, `NK_GFX_BACKEND=dx11`) :

| Cas | Run 1 `totalMoy` | Run 2 `totalMoy` | Run 3 `totalMoy` | **Médiane `totalMoy`** | Médiane `cpuRenduMoy` | Médiane `totalMin` | Soumis / img | Éliminés / img |
|-----|------------------|------------------|------------------|------------------------|-----------------------|--------------------|--------------|----------------|
| `--mono` (1 œil) | 67.882 ms | 60.085 ms | 50.010 ms | **`60.085 ms`** | `2.439 ms` | `7.795 ms` | 13.0 | 147.0 (91.9 %) |
| `--stereo` (`optim=OUI`) | 89.266 ms | 85.895 ms | 88.498 ms | **`88.498 ms`** | `1.640 ms` | `8.915 ms` | 26.0 | 294.0 (91.9 %) |
| `--stereo --sans-optim` | 86.498 ms | 83.446 ms | 99.590 ms | **`86.498 ms`** | `1.555 ms` | `6.702 ms` | 320.0 | 0.0 (0 %) |

* **Analyse honnête de la variance en DX11 :**
  - Le premier lancement en Mono avait un écart de `17.9 ms` entre le Run 1 (`67.882 ms`) et le Run 3 (`50.010 ms`), et en `sans-optim` de `16.1 ms` (`83.446` à `99.590 ms`). Cela confirme pourquoi annoncer un pourcentage de gain sur un seul run était prématuré.
  - Sur médiane de 3 runs, le surcoût **Mono → Stéréo** est nettement visible (`60.085 ms` → `88.498 ms`, soit **`×1.47`**).
  - En revanche, pour cette petite scène de `160` blocs par œil sous DirectX 11, le culling `TroncVueXR` réduit bien **91.9 % des soumissions** (`320.0` → `26.0`), mais ne fait pas baisser la médiane `totalMoy` (`88.498 ms` vs `86.498 ms`) : la fenêtre non focalisée est bridée par la présentation DWM/GPU et non par le coût CPU de soumission (~`1.6 ms`). Sous Vulkan en S4 (où le GPU/pilote saturait au-dessus de `180 ms`), la réduction des dessins économisait `17.33 ms`.

---

## 5. Persistance atomique de la pièce — S5 (2026-12-31)

Test automatisé `SygnisMakina.exe --test-persistance` (déplacement de `trousse_secours`, `defibrillateur_dae`, `extincteur_eau` → sauvegarde atomique `.tmp` puis remplacement → réinitialisation → rechargement → tentative de chargement d'un fichier corrompu `agencement_vr27;99;1`) :

| Date | Membre | Code sortie | Objets rechargés | Ignorés | Bornés aux murs | Écart max après rechargement | Fichier corrompu refusé | Dérive après refus |
|------|--------|-------------|------------------|---------|-----------------|------------------------------|-------------------------|--------------------|
| 2026-12-31 | 23P026 | `0` | 13 / 13 | 0 | 3 | **`0.000 mm`** | **`OUI`** | **`0.000 mm`** |

---

## 6. Réseau `NKNetwork` — S4 / S5 (boucle locale 1 machine, et protocole 2 machines en attente)

### 6.1. Mesure sur 1 machine (loopback `127.0.0.1`, deux processus simultanés)

| Date | Membre | Instance | Images | Envoyés | Reçus | Poses 2e tête | Pings | RTT reçus | Perte | `rttMin` | `rttMed` | `rttMoy` | `rttMax` | `jitter` |
|------|--------|----------|--------|---------|-------|---------------|-------|-----------|-------|----------|----------|----------|----------|----------|
| 2026-12-27 | 23P026 | Guide (`:7777`) | 219 | 551 | 377 | 195 | — | 68 | — | 1.181 ms | — | 151.247 ms | 366.062 ms | — |
| 2026-12-27 | 23P026 | Visiteur (`:7778`) | 194 | 377 | 351 | 107 | — | 84 | — | 1.522 ms | — | 88.707 ms | 349.575 ms | — |
| 2026-12-31 | 23P026 | Visiteur (`:7778`) | 159 | 300 | 241 | 63 | 72 | 66 | 8.3 % | 2.644 ms | 149.715 ms | 157.772 ms | 366.332 ms | 102.803 ms |
| 2026-12-31 | 23P026 | Guide (`:7777`) | 179 | 464 | 282 | 147 | 100 | 53 | 47.0 % | 2.163 ms | 232.808 ms | 224.193 ms | 578.350 ms | 170.490 ms |

* **Remarque honnête :** sur le run du `2026-12-31`, le Visiteur s'est fermé plus tôt (`160` images vs `180` pour le Guide), ce qui explique les `47.0 %` de perte côté Guide en fin de run. Les moyennes élevées (`149–232 ms` en médiane) proviennent du partage de l'iGPU unique entre les deux fenêtres 3D (alors que `rttMin` descend à `1.18–2.64 ms`).

### 6.2. Mesure sur 2 machines distinctes (LAN) — *à compléter lors de la session avec `22P002`*

Aucun chiffre n'est inventé ici avant l'essai réel sur deux PC. Commande prête avec export CSV (`--csv-latence`) :
```powershell
# Machine Guide (ex. IP_G) :
.\SygnisMakina.exe --guide --port 7777 --pair IP_V:7778 --csv-latence logs/rtt_guide_lan.csv
# Machine Visiteur (ex. IP_V) :
.\SygnisMakina.exe --visiteur --port 7778 --pair IP_G:7777 --csv-latence logs/rtt_visiteur_lan.csv
```
