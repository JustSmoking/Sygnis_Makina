# DECISIONS.md

## S3 (2026-12-20) — Validation de la boucle stéréo et du métrage avant le rendu 3D plein

- **Problème :** Il fallait valider rapidement la boucle VR (`NKXR`), la stéréoscopie (deux yeux), l'échelle 1:1 de la pièce et la mesure du temps d'image avant la clôture de la semaine, sans bloquer sur la migration vers `NkRender3D`. Le point bloquant principal reste le fait que nous ne maîtrisons pas encore l'ensemble de l'architecture du kit de manière totalement autonome ; nous nous appuyons encore sur Gemini pour comprendre les mécanismes et adapter le code étape par étape.
- **Options :**
  1. Passer immédiatement à `NkRender3D` avec cible hors écran (comme `MonProjetR3D`) avant toute mesure.
  2. Conserver le rendu fil de fer `NkRender2D` de `MonProjetVR` pour valider la pièce 1:1, la localisation des deux yeux et le chronométrage `NkChrono`, tout en prenant le temps de bien assimiler le code existant.
- **Choix :** Option 2.
- **Raison :** Garantit une boucle VR fonctionnelle, mesurée (`16.655 ms`, 100 % des vues localisées) et vérifiable immédiatement à l'échelle 1:1. Ce choix nous évite d'empiler du code 3D complexe que nous ne comprenons pas encore pleinement, et nous laisse la semaine suivante pour assimiler la base avec l'aide de Gemini avant de basculer sereinement vers `NkRender3D`.

---

## S4 (2026-12-27) — Deux renderers hors écran en profil Forward (`ForMobile`) plutôt qu'un graphe unique `ForGame`

- **Problème :** En basculant la pièce 1:1 sur `NkRender3D` avec l'Intel UHD Graphics 620 de notre machine, le profil par défaut `NkRendererConfig::ForGame` exécutait 20 passes par œil (40 passes par image stéréo : SSAO, 11 passes de Bloom, sélection, FXAA), et appeler `SetFinalColorTarget` pour alterner entre l'œil gauche et l'œil droit provoquait une reconstruction du graphe de rendu.
- **Options :**
  1. Garder un seul `NkRenderer` en profil `ForGame` et changer sa cible de couleur entre les deux yeux à chaque image.
  2. Instancier deux `NkRenderer` légers configurés avec `NkRendererConfig::ForMobile` (`NK_SS_RENDER3D | NK_SS_OFFSCREEN`), attachés chacun une seule fois à sa `NkOffscreenTarget` (`oeil[0]` et `oeil[1]`), plus un renderer d'écran uniquement chargé de composer les deux vignettes et le texte 2D.
- **Choix :** Option 2 (conservant `--profil-lourd` en option de ligne de commande pour comparaison).
- **Raison :** Aucune reconstruction du graphe pendant la boucle d'image et suppression des passes de post-traitement superflues en VR sur iGPU, ce qui ramène le temps minimal d'une image stéréo complète à `5.09 ms` sous DirectX 11.

---

## S4 (2026-12-27) — Culling analytique `TroncVueXR` dans le repère de l'œil plutôt que `NkCamera3D::IsAABBVisible`

- **Problème :** En activant une projection asymétrique OpenXR via `camOeil.SetFovAsym(...)`, l'appel intégré `camOeil.IsAABBVisible(boite)` éliminait à tort presque toute la pièce (`315` blocs sur `320`), à cause du décalage entre l'extraction générique de plans et la matrice hors-axe XR.
- **Options :**
  1. Désactiver complètement l'élimination par le tronc de vue et soumettre les `320` blocs sur les deux yeux à chaque image.
  2. Écrire une structure dédiée `TroncVueXR` (`src/piece/Piece.h`) qui passe les 8 coins de chaque AABB dans le repère local de l'œil (`invOrient * (coin - posOeil)`) et les compare directement aux tangentes exactes du champ de vue XR (`tanLeft`, `tanRight`, `tanUp`, `tanDown`, `near`, `far`).
- **Choix :** Option 2.
- **Raison :** Le test géométrique dans le repère de l'œil respecte exactement les angles asymétriques fournis par `LocateViews`, ne fait disparaître aucun mur ni objet visible en bord de champ, écarte `75 %` à `91 %` des blocs hors vue et économise `12.6 ms` à `17.3 ms` par image selon le backend (`MESURES.md`).

---

## S4 (2026-12-27) — Arbitrage autoritaire du pointage VR-27 sur la machine du Guide

- **Problème :** Le cahier des charges VR-27 impose que la réponse du délégué visiteur soit jugée sur la machine du guide, sans qu'un écart de latence réseau ne transforme une bonne visée en faux raté ni qu'un paquet UDP perdu ne bloque le questionnaire.
- **Options :**
  1. Laisser le poste Visiteur calculer s'il a touché le bon objet et envoyer simplement « juste / faux » au Guide.
  2. Envoyer depuis le Visiteur un paquet `PKT_CLIC_VISITEUR` (répété 3 fois avec un numéro de séquence `seqClic` pour absorber une perte UDP) contenant `numeroQuestion`, `origineRayon` et `directionRayon`, puis recalculer l'intersection rayon-AABB sur les positions autoritaires de la pièce côté Guide avec une tolérance de `3 cm`, avant de diffuser l'état officiel (`PKT_ETAT_QUIZ` à 10 Hz).
- **Choix :** Option 2.
- **Raison :** Respecte strictement la règle d'autorité du Guide, évite les faux ratés liés à la latence ou au mobilier englobant (le test d'arbitrage cible les équipements de secours avec `3 cm` de marge), et garantit que les deux postes affichent exactement le même score, le même temps de réponse et la même liste d'objets manqués en fin de manche.
