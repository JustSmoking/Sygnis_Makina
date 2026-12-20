# SygnisMakina — Infirmerie VR (ANI-PJ-4067)

Reconstitution en réalité virtuelle à l'échelle 1:1 d'une chambre réelle reconvertie en infirmerie (`3.20 × 2.75 × 3.80 m`).
Le projet permet à la personne servie d'évaluer l'aménagement et les déplacements dans la pièce sans casque obligatoire, grâce au simulateur stéréo `NKXR`.
L'application intègre également la mesure de performance en temps réel (`NkChrono`) et préparera la synchronisation multi-têtes en réseau (`NKCanvasReseau`).

## Version du kit

- **Kit R3D** : `1.1.0` (`NKXR`, `NKRenderer`, `NKTime`, `NKAudio`)
- **Kit réseau** : `NKCanvasReseau 1.1.0` (`NKNetwork`, prévu pour les jalons S4–S5)
- **Outil de build** : Jenga (`clang` / `llvm-mingw`, Windows x86_64)

## Construire

1. Placer le kit **R3D 1.1.0** dans le dossier local prévu sur votre machine (le dossier `Kits/` n'est jamais versionné dans le dépôt).
2. À la racine du projet, compiler avec :
   ```text
   jenga build
3. Puis pour le lancer :
   ```text
   jenga run
