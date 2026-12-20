# DECISIONS.md

## S3 (2026-12-20) — Validation de la boucle stéréo et du métrage avant le rendu 3D plein

- **Problème :** Il fallait valider rapidement la boucle VR (`NKXR`), la stéréoscopie (deux yeux), l'échelle 1:1 de la pièce et la mesure du temps d'image avant la clôture de la semaine, sans bloquer sur la migration vers `NkRender3D`. Le point bloquant principal reste le fait que nous ne maîtrisons pas encore l'ensemble de l'architecture du kit de manière totalement autonome ; nous nous appuyons encore sur Gemini pour comprendre les mécanismes et adapter le code étape par étape.
- **Options :**
  1. Passer immédiatement à `NkRender3D` avec cible hors écran (comme `MonProjetR3D`) avant toute mesure.
  2. Conserver le rendu fil de fer `NkRender2D` de `MonProjetVR` pour valider la pièce 1:1, la localisation des deux yeux et le chronométrage `NkChrono`, tout en prenant le temps de bien assimiler le code existant.
- **Choix :** Option 2.
- **Raison :** Garantit une boucle VR fonctionnelle, mesurée (`16.655 ms`, 100 % des vues localisées) et vérifiable immédiatement à l'échelle 1:1. Ce choix nous évite d'empiler du code 3D complexe que nous ne comprenons pas encore pleinement, et nous laisse la semaine suivante pour assimiler la base avec l'aide de Gemini avant de basculer sereinement vers `NkRender3D`.
