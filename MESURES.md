# MESURES.md

## Temps d'image — S1 (pièce fil de fer 1:1, deux yeux, simulateur NKXR)

| Date | Membre | Machine | Mode | Images mesurées | Moyenne (ms) | FPS | Min (ms) | Max (ms) | Vues localisées |
|------|--------|---------|------|-----------------|--------------|-----|----------|----------|-----------------|
| 2026-12-20 | 23P026 | À compléter | Simulateur NKXR, VSync activé | 1771 | 16.655 | 60.0 | 0.838 | 71.067 | 1772 / 1772 |

* **Méthode de mesure :** `NkChrono` (`NKTime/NkChrono.h`) autour de la boucle principale (`WaitFrame`, `BeginFrame`, `LocateViews`, tracé stéréo des deux yeux, `Present`, `EndFrame`). La première image est exclue des statistiques pour éviter le biais d'initialisation.
* **Analyse :** La moyenne de `16.655 ms` (60.0 FPS) correspond exactement à la cadence de rafraîchissement écran (VSync activé : `1000 / 60 ≈ 16.67 ms`). Le minimum de `0.838 ms` montre le coût réel CPU/GPU très faible du rendu fil de fer ; le pic à `71.067 ms` est un à-coup ponctuel du système / ordonnanceur pendant la session.
