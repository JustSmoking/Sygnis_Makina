# EQUIPE.md — Répartition des modules (VR-27, ANI-PJ-4067)

## Membres du binôme

- **MAMIA A SANGKWA MA A CHANCE** — Matricule : `23P026` (compte GitHub : `JustSmoking`)
- **NJATCHEU SOUFO RUSSELL** — Matricule : *à compléter par Russell*

## Répartition des modules

| Module | Dossier | Responsable principal | Contenu |
|--------|---------|-----------------------|---------|
| Pièce 1:1 et persistance | `src/piece/` + `data/` | `23P026` | Géométrie 3D aux cotes de l'infirmerie, mètre étalon 1.00 m, chargement de `data/objets.txt`, sauvegarde et rechargement de l'agencement (`data/agencement.txt`), cache des boîtes englobantes. |
| Boucle XR, rendu stéréo et mesures | `src/main.cpp` | `23P026` | Session `NKXR` (simulateur / OpenXR), cibles hors écran par œil (`NkRender3D`), réglage IPD, comparatif mono/stéréo, frustum culling par œil et mesures `NkChrono`. |
| Interaction et scénario VR-27 | `src/interaction/` | Partagé (`23P026` / Russell) | Actions `NKXR`, déplacement au sol borné aux murs, rayon de visée, saisie/déplacement du matériel, lecture et mélange de `data/questions.txt`, arbitrage du quiz et mise en valeur des objets manqués. |
| Interface spatiale et audio 3D | `src/interface/` | Russell (appui `23P026`) | Panneau d'instructions lisible dans l'espace 3D, retour visuel temps/score chez les deux rôles, source sonore 3D spatialisée (`NKAudio` + HRTF synthétique). |
| Synchronisation réseau 2 têtes | `src/reseau/` | `23P026` & Russell | Échange UDP non-bloquant (`NKNetwork` / `NkSocket`) des deux têtes et du rayon de visée, messages de question/clic/verdict autoritaire côté guide, mesure aller-retour (PING/PONG). |
