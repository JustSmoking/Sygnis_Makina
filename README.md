# SygnisMakina — VR-27 : L'infirmerie et le matériel de premiers secours (`ANI-PJ-4067`)

Reconstitution en réalité virtuelle à l'échelle 1:1 d'une pièce réelle (`3.20 × 2.75 × 3.80 m`) aménagée en infirmerie scolaire, avec mètre étalon de `1.00 m` au sol.
Un délégué de classe (poste **Visiteur**) apprend à localiser le matériel de premiers secours guidé par la personne qui tient l'infirmerie (poste **Guide**), les deux têtes et leurs rayons se voyant en temps réel sur le réseau.
La machine du Guide tire et mélange les questions, juge chaque désignation au rayon, chronomètre les réponses et met en surbrillance les équipements manqués pour une seconde visite.

## Kits et outils requis

- **`R3D 1.1.0`** (`NKXR`, `NKRenderer`, `NKRHI`, `NKAudio`, `NKTime`, `NKFileSystem`, `NKMath`, `NKFont`) — livraison du 11 décembre 2026
- **`NKCanvasReseau 1.1.0`** (`NKNetwork` / `NkSocket` UDP non-bloquant) — livraison du 11 décembre 2026
- **Build :** Jenga `2.12.1` (`clang-mingw` 18 x86_64 sous Windows)

> Le dossier `Kits/` ne doit jamais être commité dans Git (ignoré par `.gitignore`). Décompressez `R3D` dans `Kits/R3D` et `NKCanvasReseau` dans `Kits/NKCanvasReseau` (ou définissez `R3D_ROOT` et `NKCANVASRESEAU_ROOT`).

## Compiler

```powershell
jenga build --config Release
```

Sous PowerShell, si le pilote Vulkan de l'iGPU est lent, privilégier le backend DirectX 11 :

```powershell
$env:NK_GFX_BACKEND = "dx11"
```

## Lancer (solo ou deux instances réseau)

- **Poste Guide** (écoute UDP `:7777`, envoie vers `:7778` par défaut) :
  ```powershell
  .\Build\Bin\Release-Windows\SygnisMakina\SygnisMakina.exe --guide
  ```
- **Poste Visiteur / Délégué** (dans un second terminal, écoute UDP `:7778`, envoie vers `:7777`) :
  ```powershell
  .\Build\Bin\Release-Windows\SygnisMakina\SygnisMakina.exe --visiteur
  ```
- **Sur deux machines séparées en réseau local (LAN) :**
  ```powershell
  # Sur la machine du Guide (ex. IP 192.168.1.10) :
  .\SygnisMakina.exe --guide --port 7777 --pair 192.168.1.20:7778

  # Sur la machine du Visiteur (ex. IP 192.168.1.20) :
  .\SygnisMakina.exe --visiteur --port 7778 --pair 192.168.1.10:7777
  ```
- **Options de mesure S4 / S5 :** `--mono`, `--stereo`, `--sans-optim`, `--profil-lourd`, `--sans-vsync`, `--sans-prediction`, `--ipd 0.063`, `--auto-visite`, `--images 200`, `--test-persistance`, `--ignorer-sauvegarde`, `--csv-latence logs/rtt.csv`.

## Commandes dans l'application

| Touche / Action | Effet |
|-----------------|-------|
| Simulateur `NKXR` / Stick `MOVE` | Regarder autour de soi et marcher dans la pièce (borné aux murs) |
| `Q` / `E` | Rotation confortable par crans de `30°` |
| `Entrée` ou `N` (poste Guide) | Lancer / relancer une manche VR-27 (questions mélangées) |
| `Espace` ou action `SELECT` | Pointer l'équipement visé par le rayon pour répondre à la question |
| `F` ou action `GRAB` | Saisir / reposer un équipement saisissable pour réaménager la pièce |
| `F5` / `F9` | Sauvegarder / recharger l'agencement courant (`data/agencement.txt`) |
| `+` / `-` | Ajuster l'écart interpupillaire (IPD, `50` à `76 mm`) |
| `O` / `M` / `P` | Basculer en direct l'optimisation culling (`O`), Mono/Stéréo (`M`), prédiction (`P`) |

## Structure du dépôt

- `docs/PIECE.md` & `docs/img_ref/` : plan coté (12 mesures) et photos de la pièce réelle.
- `data/objets.txt` & `data/questions.txt` : mobilier, 7 équipements de secours et questions chargés au démarrage.
- `src/piece/` : géométrie 3D 1:1, mètre étalon `1.00 m`, persistance et culling asymétrique `TroncVueXR`.
- `src/interaction/` : actions `NKXR`, déplacement au sol, saisie, mélange des questions et arbitrage du Guide.
- `src/interface/` : panneau mural lisible en 3D, bandeau de diagnostic et balise audio 3D HRTF (`NKAudio`).
- `src/reseau/` : synchronisation UDP 60 Hz des deux têtes, du rayon, de l'état du quiz et mesure RTT (`NkSocket`).
- `MESURES.md`, `DECISIONS.md`, `EQUIPE.md`, `CREDITS.md`, `journal/` : suivi d'ingénierie et mesures réelles.
