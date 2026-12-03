# projet-maths

Projet de géométrie algorithmique sous **Unreal Engine 5.7** (ESGI). Les algorithmes du cours sont écrits à la main en C++, exposés en Blueprint, et testés dans une scène dédiée : un panneau web pilote les calculs, le niveau dessine les résultats, et chaque sortie est vérifiée automatiquement contre une référence.

| Domaine | Algorithmes |
|---|---|
| Enveloppes convexes 2D | Marche de Jarvis, Graham scan |
| Triangulations 2D | Triangulation incrémentale, Delaunay par flips d'arêtes, noyau de Delaunay (ajout et suppression de points) |
| Diagramme de Voronoï | Intersection de demi-plans, dualité avec Delaunay |
| Enveloppe convexe 3D | Insertion incrémentale, traitement des faces coplanaires (Delaunay 2D par flips) |
| Tétraédrisation 3D | Delaunay 3D par Bowyer-Watson, extraction de l'enveloppe |

## Sommaire

1. [Prérequis](#prérequis)
2. [Installation et compilation](#installation-et-compilation)
3. [Lancer la scène de test](#lancer-la-scène-de-test)
4. [Commandes](#commandes)
5. [Les algorithmes](#les-algorithmes)
6. [Architecture du code](#architecture-du-code)
7. [Le panneau web](#le-panneau-web)
8. [Vérifications automatiques](#vérifications-automatiques)
9. [Rendu 3D et textures](#rendu-3d-et-textures)
10. [Conventions géométriques](#conventions-géométriques)
11. [Dépannage](#dépannage)
12. [Contribuer](#contribuer)

## Prérequis

| Outil | Version | Remarque |
|---|---|---|
| Unreal Engine | 5.7 | Epic Games Launcher |
| Visual Studio | 2022 | Composants listés dans `.vsconfig` : *Visual Studio Installer* → *Plus* → *Importer la configuration* |
| Windows | 10 ou 11 | Le panneau utilise le navigateur intégré (`WebBrowser`, CEF) |

## Installation et compilation

Le fichier `Maths_T1.sln` n'est **pas versionné** : chacun le génère sur sa machine.

1. Cloner le dépôt.
2. Clic droit sur `Maths_T1.uproject` → **Generate Visual Studio project files** (Windows 11 : *Afficher d'autres options*). Ou, dans un terminal à la racine du projet :
   ```bat
   "C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="%CD%\Maths_T1.uproject" -game -rocket -progress
   ```
3. Ouvrir `Maths_T1.sln`, configuration **Development Editor**, plateforme **Win64**, puis compiler (`Ctrl+Maj+B`).
4. Ouvrir `Maths_T1.uproject`, ou lancer depuis Visual Studio avec `F5`.

Compiler sans Visual Studio, éditeur fermé :
```bat
"C:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" Maths_T1Editor Win64 Development -Project="%CD%\Maths_T1.uproject" -WaitMutex
```

> **Après un pull qui modifie du C++, il faut recompiler.** Ouvrir le `.uproject` ne recompile que si le module manque ou vient d'une autre version du moteur : des sources modifiées ne déclenchent rien, et l'éditeur tourne alors avec l'ancien code. Régénérer les fichiers de projet si des `.h` / `.cpp` ont été ajoutés, renommés ou supprimés.

Modules utilisés en plus du template (`Maths_T1.Build.cs`) : `WebBrowser` (panneau), `RenderCore` (dessin sur le Canvas), `ProceduralMeshComponent` (faces 3D).

## Lancer la scène de test

1. Ouvrir le projet : l'éditeur démarre sur `Content/LVL_TestUI/LVL_TestUI` (réglé dans `Config/DefaultEngine.ini`). Son *GameMode Override* est `GeomTestGameMode`.
2. **Play** (PIE). Le panneau apparaît à gauche, un nuage de 30 points est créé.
3. Choisir un algorithme (touches `1` à `7`), générer des nuages, ajouter ou déplacer des points à la souris : le résultat se recalcule à chaque modification.

Le niveau est vide : `AGeomTestGameMode` crée la caméra, le visualiseur 2D, la vue 3D et le panneau au lancement.

## Commandes

### Clavier

| Touche | Action |
|---|---|
| `1` `2` `3` `4` `5` | Jarvis · Graham · Triangulation incrémentale · Delaunay · Voronoï |
| `6` | Enveloppe convexe 3D |
| `7` | Tétraèdres (Delaunay 3D) |
| `A` `M` `X` | Outil Ajouter · Déplacer · Supprimer |
| `Ctrl+Z` `Ctrl+Y` | Annuler · Rétablir |
| `F` | Cadrer tous les points |
| `H` | Masquer ou afficher le panneau |

### Souris

| Geste | En 2D | En 3D |
|---|---|---|
| Clic gauche dans le vide | Ajoute un point (outil Ajouter) | Fait tourner la vue (glisser) ; un clic simple ajoute un point dans le plan de l'écran qui passe par le centre de la vue |
| Glisser un point | Le déplace | Le déplace dans le plan de l'écran |
| Clic droit sur un point | Le supprime | Le supprime |
| Clic molette (glisser) | Déplace la vue | Déplace la vue |
| Molette | Zoom | Rapproche ou éloigne la caméra |

## Les algorithmes

Tout le code des algorithmes est dans `Source/Maths_T1/`. Les fonctions 2D sont des `UBlueprintFunctionLibrary` (catégorie *Geometry*) ; les fonctions 3D sont des `UFUNCTION` de classes `UObject`, appelées sur leur objet par défaut.

### Primitives (`GeometryMathLibrary`)

Orientation (déterminant 2 × 2), angle, norme, visibilité d'une arête depuis un point, test « dans le cercle circonscrit » (critère de Delaunay 2D). Les types partagés (liste circulaire de Graham, sommets, arêtes et faces du graphe d'incidence) sont dans `GeometryTypes.h`.

### Enveloppes convexes 2D (`ConvexHullAlgorithms`)

| Fonction | Principe | Coût |
|---|---|---|
| `ComputeJarvisMarch` | Part du point le plus bas, puis choisit à chaque pas le point qui laisse tous les autres du même côté (« emballage du cadeau ») | O(n·h), h = nombre de sommets de l'enveloppe |
| `ComputeGrahamScan` | Trie les points par angle autour d'un pivot, puis retire les sommets qui font un virage dans le mauvais sens | O(n log n) |

Sortie : les sommets de l'enveloppe en sens trigonométrique, sans doublon ni point aligné.

### Triangulations 2D (`DelaunayTriangulation`)

| Fonction | Rôle |
|---|---|
| `IncrementalTriangulation2D` | Trie les points, puis relie chaque nouveau point aux arêtes de l'enveloppe qu'il voit |
| `FlipEdgesToDelaunay` | Retourne chaque arête dont le quadrilatère viole le critère du cercle vide, jusqu'à ce qu'il n'y en ait plus |
| `DelaunayKernel_AddPoint` | Insère un point dans une triangulation de Delaunay existante et rétablit le critère localement |
| `DelaunayKernel_RemovePoint` | Retire un sommet et retriangule son voisinage en restant de Delaunay |

Sortie : un graphe d'incidence (sommets, arêtes, faces) avec les pointeurs entre eux.

### Diagramme de Voronoï (`Voronoi/`)

`ComputeVoronoiHalfPlanes` construit la région de chaque site comme l'intersection des demi-plans « plus près de ce site que de l'autre », bornés par les médiatrices. `ComputeVoronoiCellSteps` donne les étapes pour un site (construction pas à pas dans le panneau). `ExtractVoronoiEdges` et `ExtractVoronoiVertices` en tirent les arêtes et les sommets. Le dossier ne dépend d'aucun autre fichier du projet : il sert aussi à vérifier la dualité avec Delaunay. Détails mathématiques : [Voronoi/README.md](Source/Maths_T1/Voronoi/README.md).

### Enveloppe convexe 3D (`ConvexHull3D`, types dans `GeometryTypes3D.h`)

| Fonction | Rôle |
|---|---|
| `ComputeIncrementalConvexHull3D` | **Partie 1.** Tétraèdre de départ sur 4 points non coplanaires, puis insertion de chaque point : les faces qu'il voit sont retirées, et les arêtes de l'horizon sont reliées au point. Coût O(n²) au pire |
| `ResolveCoplanarFaces` | **Partie 2.** Retire les triangles dégénérés, puis applique le critère de Delaunay 2D entre deux faces voisines du même plan, par flips d'arêtes |

Sortie : sommets, arêtes et faces (`FVertex3D`, `FEdge3D`, `FFace3D`), faces orientées vers l'extérieur.

### Tétraédrisation de Delaunay 3D (`Delaunay3D`)

`UDelaunay3D::ComputeDelaunay3D(Points, OutVertices, OutTetrahedra, OutHullFaces, OutSkippedPoints)`

| Étape | Ce qui est fait |
|---|---|
| **A. Construction** | Tétraèdre de départ sur 4 points non coplanaires, puis insertion de chaque point par Bowyer-Watson. Les tétraèdres dont la sphère circonscrite contient le point forment une cavité, remplacée par des tétraèdres qui relient le point au bord de la cavité. Tous les tétraèdres sont gardés, avec leurs 4 voisins par face |
| **B. Delaunay** | Le critère de la sphère vide (déterminant 4 × 4) est respecté à chaque insertion. Résultat identique aux flips 2-3 / 3-2 |
| **C. Enveloppe** | Les faces qui n'appartiennent qu'à un seul tétraèdre, orientées vers l'extérieur |

L'extérieur est représenté par des tétraèdres « fantômes » reliés à un sommet à l'infini : un point hors de l'enveloppe est en conflit avec les fantômes des faces qu'il voit. Il n'y a donc pas de super-tétraèdre, ni de faces manquantes sur le bord. Coût O(n²) au pire, environ 2 ms pour 200 points.

## Architecture du code

```
Source/Maths_T1/
├── GeometryTypes.h, GeometryMathLibrary.*      primitives et types 2D
├── ConvexHullAlgorithms.*                      Jarvis, Graham
├── DelaunayTriangulation.*                     triangulation, flips, noyau
├── Voronoi/                                    Voronoï par demi-plans (autonome)
├── GeometryTypes3D.h, ConvexHull3D.*           enveloppe 3D, parties 1 et 2
├── Delaunay3D.*                                tétraédrisation, partie 3
└── GeomUI/                                     scène de test (n'écrit dans aucun algorithme)

Content/
├── LVL_TestUI/                                 niveau de test (vide)
└── UI/
    ├── Web/                                    panneau : index.html, style.css, app.js, reference.js, sim.js
    └── Textures/                               textures des faces 3D et matériau M_HullTexture
```

Les dossiers `Variant_Strategy/` et `Variant_TwinStick/` viennent du template Top Down et ne servent pas au projet.

### Comment les morceaux communiquent

```
Panneau web (Content/UI/Web)
   │  window.ue.geom.* : algorithme, points, calques, outils
   ▼
UGeomBridge ──────────────► AGeomVisualizer (2D) ──► ConvexHullAlgorithms, DelaunayTriangulation, Voronoi
   │                        AGeom3DViewer   (3D) ──► ConvexHull3D (par réflexion), Delaunay3D
   │                              │
   ◄──── résultats en JSON ───────┘
   ▼
Panneau : vérifications, statistiques, banc d'essai
```

La scène **appelle** les algorithmes tels qu'ils sont, sans rien y changer. L'enveloppe 3D est appelée par réflexion (`GeomHull3DCall`) : la scène compile même sans `ConvexHull3D`, et le panneau indique alors que la fonction est absente.

### Fichiers de la scène de test (`GeomUI/`)

| Fichier | Rôle |
|---|---|
| `GeomTestGameMode.*` | Crée la caméra, les visualiseurs et le panneau (`SWebBrowser`) ; adapte la taille du panneau à l'échelle de l'écran |
| `GeomBridge.*` | Pont JS ↔ C++ (`window.ue.geom`) : reçoit les commandes, renvoie points et résultats en JSON |
| `GeomVisualizer.*` | Scène 2D : garde les points, appelle les algorithmes, dessine les résultats (`Paint`) |
| `Geom3DViewer.*` | Vue 3D : caméra en orbite, faces (`ProceduralMeshComponent`), arêtes, normales, sol, lumières, tétraèdres, textures |
| `GeomHull3DCall.*` | Appel de `UConvexHull3D` par réflexion |
| `GeomHUD.*`, `GeomCanvas.*` | Dessin 2D antialiasé sur le Canvas : traits, pointillés, disques, polygones, étiquettes |
| `GeomTestPawn.*` | Caméra orthographique de la scène 2D, X à droite et Y en haut |
| `GeomTestPlayerController.*` | Souris et clavier dans le niveau |

## Le panneau web

| Onglet | Contenu |
|---|---|
| **Scène** | Choix de l'outil, nuages types et cas limites (2D et 3D), nombre de points, graine, faces coplanaires (3D), construction pas à pas de Voronoï |
| **Calques** | Ce que dessine le niveau : enveloppe, arêtes, étiquettes, cercles circonscrits, référence JS, différences ; en 3D faces, texture, arêtes, tétraèdres séparés, normales, sol, rotation automatique |
| **Vérifications** | Résultat de chaque test sur la sortie réelle de la fonction C++ |
| **Banc** | Batterie de cas fixes (un algorithme ou tous), courbe du temps C++ en fonction de n |

- **Graine** : même graine, même nuage, pour rejouer exactement un cas.
- **Exporter / importer** une scène en texte, pour partager un cas qui pose problème.
- **Voronoï** : survoler un point met sa région en valeur et relie ses voisins de Delaunay ; survoler un sommet montre son cercle vide.
- Les réglages sont mémorisés d'une session à l'autre.

**Travailler sans Unreal.** Ouvrir `Content/UI/Web/index.html` dans Chrome : `sim.js` remplace le C++ par les versions de référence en JS (`reference.js`) et simule le niveau en 2D et en 3D. `index.html#vide` simule des fonctions pas encore écrites. Dans Unreal, les erreurs JavaScript de la page apparaissent dans le journal (`LogMaths_T1`, préfixe `[Web]`).

## Vérifications automatiques

Chaque résultat est vérifié dans le panneau, sur la sortie réelle de la fonction C++, et comparé à une référence indépendante écrite en JS (`reference.js`). Une sortie vide est signalée comme « fonction encore à écrire ».

| Algorithme | Ce qui est vérifié |
|---|---|
| Enveloppes 2D | Polygone convexe en sens trigonométrique, sans doublon, contient tous les points, mêmes sommets que la référence |
| Triangulations | Euler, pavage exact de l'enveloppe, pointeurs du graphe d'incidence cohérents, pas de NaN, critère du cercle vide (Delaunay) |
| Voronoï | Chaque région a le bon site le plus proche, les régions pavent le cadre, dualité avec Delaunay |
| Enveloppe 3D | Surface fermée (2 faces par arête), orientation cohérente, normales vers l'extérieur, convexe et contient tous les points, Euler (S − A + F = 2), F = 2S − 4, mêmes sommets extrêmes que la référence, Delaunay 2D entre faces coplanaires voisines |
| Tétraèdres | Tout ce qui précède sur l'enveloppe extraite, plus : volume positif, adjacence réciproque, tous les points insérés, sphères circonscrites vides, volume total égal au volume de l'enveloppe, faces d'enveloppe = faces à un seul tétraèdre |

## Rendu 3D et textures

- **Lumières** : une lumière principale avec ombres, une lumière d'appoint qui suit la caméra (aucune face n'est noire), une lumière de contour.
- **Image stable** : exposition fixe, pas de flou de mouvement ni de Lumen dans la vue 3D, FXAA à la place de TSR pendant la vue 3D pour éviter les traînées.
- **Sol** : placé sous le nuage à sa création, il ne bouge plus quand on déplace un point.
- **Repère** XYZ en bas à droite ; sommets de l'enveloppe en orange, points intérieurs en blanc.

**Textures des faces.** Le calque *Texture* applique au choix la grille du moteur ou une matière : bois, marbre, métal brossé, béton, briques. Les textures sont dans `Content/UI/Textures`, appliquées par le matériau `M_HullTexture` (paramètre `Texture`), avec une répétition tous les 5 m. Pour en ajouter une : l'importer dans `Content/UI/Textures`, puis ajouter un bouton `data-tex="<nom de l'asset>"` dans `index.html`. Aucun changement de C++ n'est nécessaire.

## Conventions géométriques

- **Repère du cours** : main droite, z en haut. Unreal étant en main gauche, la vue 3D retourne l'axe y à l'affichage seulement (`ToWorld`) ; les algorithmes reçoivent les coordonnées du cours.
- **Orientation** : sens trigonométrique en 2D ; en 3D, faces orientées normale vers l'extérieur et tétraèdres de volume signé positif.
- **Tolérances** : relatives à la taille du nuage. Des points exactement cocycliques (2D) ou cosphériques (3D) ne déclenchent pas de flip ni de conflit, ce qui évite les boucles dues aux arrondis.
- **Doublons** : fusionnés ; ils ne créent ni face ni tétraèdre.

## Dépannage

| Problème | Solution |
|---|---|
| Le comportement ne change pas après un pull | Le module n'a pas été recompilé : fermer l'éditeur et lancer `Build.bat` (voir [Installation](#installation-et-compilation)) |
| « Modules missing or built with a different engine version » | Accepter la recompilation ; si elle échoue, supprimer `Binaries/` et `Intermediate/`, régénérer les fichiers de projet et recompiler |
| Le panneau est trop grand ou rogné (écran 4K, mise à l'échelle Windows) | Vérifier la ligne « Échelle du viewport » dans le journal (`LogMaths_T1`) |
| La texture choisie ne s'applique pas | Le journal indique « Texture … ou matériau M_HullTexture introuvable » : vérifier que le matériau existe dans `Content/UI/Textures` avec un paramètre nommé `Texture` |
| « UConvexHull3D introuvable » dans le panneau | La classe n'est pas dans le module compilé : vérifier la branche, puis recompiler |

## Contribuer

- Ne jamais pousser directement sur `main` : une branche par sujet, puis une pull request.
- Messages de commit en français au format [Conventional Commits](https://www.conventionalcommits.org/fr/) : `feat: …`, `fix: …`, `docs: …`, `refactor: …`, `chore: …`.
- Les PR sont fusionnées en **squash and merge** : le titre de la PR devient le message du commit sur `main` et suit le même format.
- La CI (hygiène du dépôt, scan de secrets gitleaks, revue des dépendances) doit passer avant la fusion. Elle ne compile pas le projet Unreal : vérifier que ça compile en local avant d'ouvrir la PR.
