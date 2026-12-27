# CREDITS.md — Sources externes et outils utilisés

Conformément au règlement du projet, voici tout ce que l'équipe n'a pas produit seule de bout en bout :

## 1. Kits et exemples fournis par l'équipe pédagogique (Rihen)

- **Kit `R3D 1.1.0`** (`NKXR`, `NKRenderer`, `NKRHI`, `NKAudio`, `NKTime`, `NKFileSystem`, `NKMath`, `NKWindow`, `NKFont`) — livraison du 11 décembre 2026 (`R3D-1.1.0-windows-x86_64-clang18-libcxx-statique.zip`), auteur : TEUGUIA TADJUIDJE Rodolf Séderis (Rihen).
- **Kit `NKCanvasReseau 1.1.0`** (`NKNetwork` / `NkSocket`) — livraison du 11 décembre 2026 (`NKCanvasReseau-1.1.0-windows-x86_64-clang18-libcxx-statique.zip`), auteur : Rihen.
- **Exemples de départ `MonProjetVR` et `MonProjetR3D`** inclus dans `R3D 1.1.0` : utilisés comme référence pour l'initialisation du périphérique RHI, des cibles hors écran (`NkOffscreenTarget`) et du cycle `WaitFrame` / `BeginFrame` / `LocateViews` / `EndFrame`.
- **Police et HRTF :** police embarquée par défaut de `NkTextRenderer` (`NKFont`) et jeu HRTF synthétique généré par `NKAudio::AudioEngine::GenerateSyntheticHrtf()`.

## 2. Assistance par intelligence artificielle

- **Outils utilisés :** assistants IA (**Google Gemini** et **Antigravity**) sollicités en appui de développement.
- **Nature de l'aide :**
  - explication des API des kits `R3D 1.1.0` et `NKCanvasReseau 1.1.0` (caméra asymétrique `SetFovAsym`, cibles hors écran par œil, `NkSocket` UDP non-bloquant, `NKAudio` procédural 3D) ;
  - aide à la structuration modulaire C++ (`src/piece/`, `src/interaction/`, `src/interface/`, `src/reseau/`) et à l'écriture du code de rendu 3D, du protocole UDP guide/visiteur et de l'élimination par le tronc de vue asymétrique (`TroncVueXR`) ;
  - relecture et mise en forme de la documentation technique (`PIECE.md`, `DECISIONS.md`, `MESURES.md`, `README.md`).
- **Ce qui provient directement de nous et de notre machine :**
  - le choix, les photos (`docs/img_ref/1.jpeg` à `5.jpeg`) et le relevé de la pièce réelle ;
  - la compilation locale sous Jenga (`clang-mingw` de NKCode) et toutes les exécutions et mesures réelles consignées dans `MESURES.md` (aucun chiffre inventé).

## 3. Médias (images et sons)

- **Photos `docs/img_ref/1.jpeg` à `5.jpeg` :** prises par l'équipe dans la pièce réelle.
- **Sons :** générés de manière procédurale en temps réel via `NKAudio::AudioEngine::PlayProcedural` (balise sonore douce du poste de secours et bips de validation/erreur), aucun fichier audio externe emprunté.
