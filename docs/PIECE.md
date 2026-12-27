# PIECE.md — Plan coté et références de l'infirmerie (VR-27)

## 1. La pièce choisie et son usage

- **Lieu mesuré :** chambre réelle (`3.20 m × 3.80 m`, hauteur sous plafond `2.75 m`) aménagée comme poste d'infirmerie pour le scénario VR-27. Aucune personne soignée ni aucun tiers n'apparaît sur les photos.
- **Personne servie :** un délégué de classe de l'établissement (visiteur novice en VR).
- **Usage en une phrase :** apprendre à repérer sans hésiter où se trouve chaque équipement de premiers secours (trousse, couverture de survie, brancard, DAE, extincteur, gants, point d'eau) sous la supervision du guide qui tient l'infirmerie.

## 2. Les cotes relevées (échelle 1:1, en mètres)

L'origine `(0, 0, 0)` de la scène est placée au centre du sol (`Y = 0.00 m`). L'axe `-Z` pointe vers le mur Nord (fenêtre), `+Z` vers le mur Sud (porte et tête de lit), `-X` vers le mur Ouest (placard) et `+X` vers le mur Est.

| N° | Élément | Cote mesurée | Détail / position dans la pièce |
|----|---------|--------------|---------------------------------|
| 1 | Largeur intérieure (axe X) | `3.20 m` | De `X = -1.60 m` (mur placard) à `X = +1.60 m` (mur droit) |
| 2 | Profondeur intérieure (axe Z) | `3.80 m` | De `Z = -1.90 m` (mur fenêtre) à `Z = +1.90 m` (mur porte) |
| 3 | Hauteur sous plafond (axe Y) | `2.75 m` | Du sol rouge (`Y = 0.00 m`) au plafond blanc (`Y = 2.75 m`) |
| 4 | Fenêtre mur Nord (largeur × hauteur) | `1.20 m × 1.10 m` | Cadre métallique bleu centré (`X = -0.60` à `+0.60 m`) |
| 5 | Allège de la fenêtre | `0.95 m` | Hauteur du rebord inférieur au-dessus du sol (`Y = 0.95` à `2.05 m`) |
| 6 | Porte bois mur Sud (largeur × hauteur) | `0.80 m × 2.00 m` | Dans l'angle Sud-Ouest (`X = -1.35` à `-0.55 m`, `Z = +1.90 m`) |
| 7 | Lit d'examen (L × P × H assise) | `1.40 m × 1.90 m × 0.50 m` | Adossé à l'angle Sud-Est (`X = +0.20` à `+1.60 m`, `Z = 0.00` à `+1.90 m`), tête de lit à `0.82 m` |
| 8 | Placard mural en bois (P × L × H) | `0.55 m × 1.50 m × 2.65 m` | Contre le mur Ouest (`X = -1.60` à `-1.05 m`, `Z = -0.50` à `+1.00 m`), étagères basses à `0.35 m`, `0.65 m`, `0.95 m` |
| 9 | Bureau d'angle (L × P × H) | `0.75 m × 0.50 m × 0.75 m` | Angle Nord-Est (`X = +0.85` à `+1.60 m`, `Z = -1.90` à `-1.40 m`) |
| 10 | Petite table de soins (L × P × H) | `0.60 m × 0.45 m × 0.65 m` | Devant la fenêtre à droite (`X = +0.10` à `+0.70 m`, `Z = -1.70` à `-1.25 m`) |
| 11 | Chaise en bois (L × P × H dossier) | `0.45 m × 0.45 m × 0.90 m` | Devant la fenêtre (`X = -0.45` à `0.00 m`, assise à `0.45 m`) |
| 12 | Table de chevet (L × P × H) | `0.36 m × 0.36 m × 0.46 m` | Contre le mur Sud, à gauche de la tête du lit (`X ≈ 0.00 m`, `Z ≈ +1.68 m`) |

Un **mètre étalon virtuel de `1.00 m`** gradué tous les `10 cm` est posé au sol devant le visiteur (`X = -0.50` à `+0.50 m`, `Z = -0.95 m`) pour contrôler visuellement l'échelle 1:1 dès l'ouverture du simulateur.

## 3. Plan de dessus (vue schématique)

```text
          Mur Nord (Z = -1.90 m) — Fenêtre [1.20 x 1.10 m, allège 0.95 m]
    +-------------------------------------------------------------------+
    |            [==== Fenêtre ====]             [ Bureau d'angle ]     |
    |                                            [ 0.75 x 0.50 m  ]     |
    | [Placard]      [Chaise]   [Table soins]        (DAE)              |
    | [ 0.55  ]                  (Trousse)                              |
    | [   x   ]                                                         |
    | [ 1.50m ]         [=== Mètre 1.00 m ===]                          |
    | (Gants)                                     +-------------------+ |
    |                                             |                   | |
    |                                             |   Lit d'examen    | |  Mur Est
    |                                             |   1.40 x 1.90 m   | | (X = +1.60 m)
    | [Brancard]                                  |   (Couverture)    | |
    |                                             |                   | |
    |                   [Extincteur]  [Chevet]    |   [Tête de lit]   | |
    +------[ Porte 0.80 m ]-----------------------+-------------------+
          Mur Sud (Z = +1.90 m)
```

## 4. Photos de référence prises sur place

Les 5 photos de référence prises dans la pièce (sans aucune personne présente) sont dans `docs/img_ref/` :

1. `docs/img_ref/1.jpeg` — Mur Nord (fenêtre bleue), chaise en bois, petite table couverte d'un drap blanc, bureau d'angle avec écran et pied du lit.
2. `docs/img_ref/2.jpeg` — Mur Est, prise murale, bureau d'angle et longueur du lit.
3. `docs/img_ref/3.jpeg` — Tête du lit contre le mur Sud, table de chevet sombre avec bouteille d'eau, ampoule centrale au plafond.
4. `docs/img_ref/4.jpeg` — Porte en bois dans l'angle Sud-Ouest, sol peint en rouge brique et structure du placard en bois.
5. `docs/img_ref/5.jpeg` — Vue de face du placard ouvert (étagères basses et penderie) accolé au mur de la fenêtre.
