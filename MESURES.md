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

## 2. Coût de la stéréoscopie — S4 (Mono 1 œil vs Stéréo 2 yeux, scène 3D pleine 1:1)

Scène complète de l'infirmerie (`147` blocs architecturaux + `13` meubles et équipements de secours chargés depuis `data/objets.txt`, soit `160` objets par œil avant élimination), mesurée avec `--sans-vsync` :

| Date | Membre | Backend RHI | Mode | Images | `cpuRenduMoy` (ms) | `cpuMin` (ms) | `totalMoy` (ms) | `totalMin` (ms) | Dessins soumis / img | Blocs éliminés / img |
|------|--------|-------------|------|--------|--------------------|---------------|-----------------|-----------------|----------------------|----------------------|
| 2026-12-27 | 23P026 | DirectX 11 | `--mono` (1 œil) | 179 | 0.769 | 0.424 | 50.209 | 7.193 | 13.0 | 147.0 |
| 2026-12-27 | 23P026 | DirectX 11 | `--stereo` (2 yeux) | 179 | 1.418 | 0.678 | 68.245 | 5.089 | 26.0 | 294.0 |
| 2026-12-27 | 23P026 | Vulkan | `--mono` (1 œil) | 299 | — | — | 70.116 | 60.823 | 13.0 | 147.0 |
| 2026-12-27 | 23P026 | Vulkan | `--stereo` (2 yeux) | 299 | — | — | 183.313 | 118.655 | 54.2 | 265.8 |

* **Analyse du surcoût stéréo :**
  - Côté CPU (`DirectX 11`), passer d'un œil à deux yeux fait passer la préparation et la soumission 3D de `0.769 ms` à `1.418 ms` (**×1.84**), tandis que la mise à jour de la pièce, de l'interaction, de l'audio 3D et du réseau reste exécutée **une seule fois par image** hors de la boucle des yeux.
  - Côté temps total sous `Vulkan` sur l'iGPU `Intel UHD 620`, le second œil fait passer l'image de `70.116 ms` à `183.313 ms` (**×2.61**, `min` de `60.823 ms` à `118.655 ms`).
  - Remarque sur `totalMoy` vs `totalMin` sous Windows : lors des bancs automatisés lancés depuis le terminal, le compositeur Windows (DWM) bride la cadence de présentation des fenêtres qui ne sont pas actives au premier plan après les premières images. Le coût non bridé d'une image complète Stéréo sous DirectX 11 descend à **`5.089 ms`** (pic à ~196 FPS, et `11.875 ms` soit ~84 FPS en balayage panoramique de la pièce).

---

## 3. Optimisation S4 — Avant et après (culling asymétrique `TroncVueXR` + cache matrices + profil Forward)

Deux optimisations complémentaires ont été mises en place sur l'iGPU :
1. **Graphe de rendu par œil :** remplacement du profil `NkRendererConfig::ForGame` (20 passes par œil, soit 40 passes par image stéréo avec SSAO, 11 passes de Bloom et FXAA) par deux renderers dédiés en profil Forward `NkRendererConfig::ForMobile` (`NK_SS_RENDER3D | NK_SS_OFFSCREEN`), chacun attaché une seule fois à sa `NkOffscreenTarget` pour éviter de reconstruire le graphe de rendu à chaque œil.
2. **Cache de transformations (`sale`) hors boucle d'œil + élimination analytique `TroncVueXR` :** calcul unique des matrices/AABB des objets immobiles et test des 8 sommets de chaque boîte dans le repère de l'œil contre les 6 plans exacts du champ asymétrique OpenXR (`angleLeft`, `angleRight`, `angleUp`, `angleDown`, `near = 0.05 m`, `far = 25.0 m`).

Comparaison directe **sans** (`--stereo --sans-optim`) et **avec** (`--stereo`) le cache + culling `TroncVueXR`, toutes choses égales par ailleurs :

| Date | Membre | Backend RHI | Configuration | Images | Dessins soumis / img | Éliminés / img | `totalMoy` (ms) | `totalMin` (ms) | Gain observé |
|------|--------|-------------|---------------|--------|----------------------|----------------|-----------------|-----------------|--------------|
| 2026-12-27 | 23P026 | DirectX 11 | **Avant** (`--sans-optim`) | 179 | 320.0 | 0.0 (0 %) | 80.872 | 7.016 | Référence |
| 2026-12-27 | 23P026 | DirectX 11 | **Après** (`optim=OUI`, vue fixe) | 179 | 26.0 | 294.0 (91.9 %) | 68.245 | 5.089 | **-12.627 ms** sur `totalMoy` (-15.6 %), **-27.5 %** sur `totalMin` |
| 2026-12-27 | 23P026 | DirectX 11 | **Après** (`optim=OUI`, visite mobile) | 209 | 81.8 | 258.2 (75.9 %) | — | 11.875 | **75.9 %** des soumissions 3D évitées en rotation |
| 2026-12-27 | 23P026 | Vulkan | **Avant** (`--sans-optim`) | 281 | 320.0 | 0.0 (0 %) | 200.643 | 127.150 | Référence |
| 2026-12-27 | 23P026 | Vulkan | **Après** (`optim=OUI`, visite mobile) | 299 | 54.2 | 265.8 (83.1 %) | 183.313 | 118.655 | **-17.330 ms / image** (-8.6 %) et **83.1 %** des blocs écartés |

---

## 4. Comparaison des deux backends RHI & prédiction de pose XR

- **Vulkan vs DirectX 11 (`NK_GFX_BACKEND=dx11`) :** aucune erreur de validation ni fuite signalée à la fermeture sur les deux backends. Sur l'Intel UHD Graphics 620 de la machine de test, le pilote **DirectX 11** s'avère beaucoup plus rapide que le pilote Vulkan intégré (`totalMin = 5.089 ms` en stéréo sous DX11 contre `118.655 ms` sous Vulkan).
- **Écart de prédiction `LocateViews(predictedDisplayTime)` vs `LocateViews(Now())` :** en mouvement de rotation continu (`--auto-visite`), l'écart moyen mesuré sur la position d'œil entre l'instant prédit d'affichage et l'instant courant vaut **`0.106 mm` à `0.206 mm`** dans le simulateur `NKXR`.

---

## 5. Réseau `NKNetwork` — Deux instances simultanées (deux têtes + arbitrage VR-27)

Test exécuté avec deux processus `SygnisMakina.exe` lancés simultanément sur la machine (`127.0.0.1`, UDP non-bloquant `NkSocket`, cadence d'envoi de pose à 60 Hz et `PING`/`PONG` toutes les `250 ms`) :

| Date | Membre | Instance & Port UDP | Images | Paquets envoyés | Paquets reçus | Poses 2e tête reçues | Échantillons RTT | `rttMin` (ms) | `rttMoy` (ms) | `rttMax` (ms) |
|------|--------|---------------------|--------|-----------------|---------------|----------------------|------------------|---------------|---------------|---------------|
| 2026-12-27 | 23P026 | Poste **Guide** (`:7777` → `:7778`) | 219 | 551 | 377 | 195 | 68 | **1.181** | 151.247 | 366.062 |
| 2026-12-27 | 23P026 | Poste **Visiteur** (`:7778` → `:7777`) | 194 | 377 | 351 | 107 | 84 | **1.522** | 88.707 | 349.575 |

* *(Sur une seconde passe à `239` / `209` images : Guide `605` envoyés / `418` reçus / `210` poses 2e tête / `rttMin = 1.086 ms` ; Visiteur `418` envoyés / `414` reçus / `127` poses 2e tête / `rttMin = 1.431 ms`, avec arbitrage effectif côté Guide des clics du Visiteur.)*
* **Analyse réseau :** Le temps aller-retour minimal en boucle locale est de **`1.09 ms` à `1.52 ms`**. La moyenne RTT (`88–151 ms`) reflète directement le partage du même iGPU par les deux fenêtres 3D stéréo simultanées (les sockets UDP étant dépilés une fois par itération de la boucle d'image de chaque instance). Sur deux machines distinctes en S5, chaque instance disposera de son propre GPU.
