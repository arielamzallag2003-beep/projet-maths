# projet-maths

Projet de géométrie algorithmique sous Unreal Engine 5.7 : enveloppes convexes (marche de Jarvis, Graham scan), triangulation incrémentale 2D, triangulation de Delaunay (flips d'arêtes, ajout et suppression de points), diagramme de Voronoï, enveloppe convexe incrémentale 3D et tétraédrisation de Delaunay 3D.

## Prérequis

- **Unreal Engine 5.7** (Epic Games Launcher)
- **Visual Studio 2022** avec les composants listés dans `.vsconfig`.
  Dans le Visual Studio Installer : *Plus* → *Importer la configuration* → choisir `.vsconfig`.

## Démarrage

Le fichier `Maths_T1.sln` n'est **pas versionné** : il est généré par Unreal à partir du `.uproject`, et chacun le régénère sur sa machine.

1. Cloner le dépôt.
2. Clic droit sur `Maths_T1.uproject` → **Generate Visual Studio project files**.
   Si l'option n'apparaît pas (Windows 11 : *Afficher d'autres options*), lancer depuis un terminal :
   ```bat
   "C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="%CD%\Maths_T1.uproject" -game -rocket -progress
   ```
3. Ouvrir `Maths_T1.sln`, configuration **Development Editor**, plateforme **Win64**, puis compiler (`Ctrl+Maj+B`).
4. Ouvrir `Maths_T1.uproject` (ou lancer depuis Visual Studio avec `F5`).

À refaire après chaque pull qui ajoute, renomme ou supprime des fichiers `.h`/`.cpp`.

Si l'éditeur refuse de s'ouvrir après un pull (« modules missing or built with a different engine version »), supprimer `Binaries/` et `Intermediate/`, puis régénérer et recompiler.

## Structure du code

Tout le code des algorithmes est dans `Source/Maths_T1/` :

| Fichier | Contenu |
|---|---|
| `GeometryTypes.h` | Structures : liste circulaire (Graham), sommets, arêtes, faces du graphe d'incidence |
| `GeometryMathLibrary.*` | Primitives : orientation, déterminant, cercle circonscrit, critère de Delaunay |
| `ConvexHullAlgorithms.*` | Marche de Jarvis, Graham scan |
| `DelaunayTriangulation.*` | Triangulation incrémentale, flips, noyau de Delaunay (ajout / suppression) |
| `Voronoi/` | Diagramme de Voronoï par intersection de demi-plans, indépendant des autres fichiers ([détails](Source/Maths_T1/Voronoi/README.md)) |
| `ConvexHull3D.*`, `GeometryTypes3D.h` | Enveloppe convexe incrémentale 3D (branche `Enzo/Algos3D`) |
| `Delaunay3D.*` | Tétraédrisation de Delaunay 3D (Bowyer-Watson) et extraction de l'enveloppe convexe |
| `GeomUI/` | Scène de test de l'UI (voir plus bas), sans lien avec les algorithmes |

Toutes les fonctions sont exposées en Blueprint (`UBlueprintFunctionLibrary`), catégorie *Geometry*.

Les dossiers `Variant_Strategy/` et `Variant_TwinStick/` viennent du template Top Down.

## Scène de test de l'UI

Une scène dédiée pour essayer le panneau web et voir la sortie des algorithmes dans le niveau. Elle **appelle** les fonctions de `ConvexHullAlgorithms`, `DelaunayTriangulation` et `VoronoiDiagram` telles qu'elles sont, sans rien y changer.

### Lancer la scène

1. Compiler le projet (le module dépend de `WebBrowser`).
2. Ouvrir le projet : l'éditeur démarre directement sur `Content/LVL_TestUI/LVL_TestUI` (réglé dans `Config/DefaultEngine.ini`, qui en fait aussi le niveau par défaut du jeu). Son *GameMode Override* est **GeomTestGameMode**.
3. *Play* (PIE). Le panneau apparaît à gauche, un nuage de 30 points est créé.

Le niveau ne contient rien : `AGeomTestGameMode` crée la caméra, le visualiseur et le panneau.

### Ce qu'on peut tester

- **Les 5 fonctions** (touches `1` à `5`) sur des nuages types (disque, gaussien, amas, cercle, grille cocyclique, alignés) et des **cas limites** (3 points, carré + centre, que des colinéaires, doublons, même abscisse, nuage de 6 cm). Chaque nuage dépend d'une **graine** : même graine, même nuage, pour rejouer exactement un cas.
- **Souris** : ajouter, glisser, supprimer des points ; le résultat se recalcule à chaque modification (10 fois par seconde au plus si l'algorithme est lent).
- **Mode noyau** (Delaunay) : ajouts et suppressions via `DelaunayKernel_AddPoint` / `DelaunayKernel_RemovePoint`.
- **Vérifications** de la sortie réelle : polygone convexe en sens trigonométrique, sans doublon, tous les points dedans, Euler, pavage de l'enveloppe, pointeurs du graphe d'incidence, NaN, critère de Delaunay, comparaison avec une référence JS. Pour Voronoï : chaque région a le bon site le plus proche, les régions pavent le cadre, dualité avec Delaunay. Une sortie vide est signalée comme « fonction encore à écrire ».
- **Calques** : différences avec la référence (rouge : attendu mais absent, violet : en trop), référence JS, cercles circonscrits, Voronoï, triangulation duale (avec Voronoï).
- **Banc d'essai** : batterie de 14 cas fixes (un algorithme ou tous d'un coup, cliquer une ligne recharge le cas) et courbe du temps C++ en fonction de n.
- **Exporter / importer** une scène en texte, pour partager un cas qui plante.
- **Voronoï** : survoler un point met sa région en valeur et relie ses voisins (les arêtes de Delaunay) ; survoler un sommet montre son cercle vide. La **construction pas à pas** (onglet *Scène*) découpe la région d'un point médiatrice par médiatrice, avec lecture automatique.
- Survoler un point affiche ses informations en bas du panneau. Les réglages du panneau sont mémorisés.

### Vue 3D (touche `6`)

*Enveloppe 3D* dans le panneau bascule le niveau en vue 3D : la caméra passe en perspective, en orbite autour du nuage.

- **Nuages 3D** : boule, sphère (tous les points sur l'enveloppe), cube, gaussien ; cas limites : 4 points, tétraèdre + intérieur, grille sur un cube (faces coplanaires), points tous coplanaires, doublons.
- **Souris** : glisser dans le vide fait tourner la vue, clic molette la déplace, molette pour rapprocher. Un clic ajoute un point dans le plan de l'écran qui passe par le centre de la vue ; glisser un point le déplace dans ce plan ; clic droit le supprime.
- **Rendu** : faces éclairées (trois lumières directionnelles), texture en option (grille, ou bois, marbre, métal, béton, briques : `Content/UI/Textures`, appliquées par `M_HullTexture`), arêtes en tubes, sommets de l'enveloppe en orange, points intérieurs en blanc, normales extérieures, sol qui reçoit l'ombre, rotation automatique.
- **Faces coplanaires (partie 2)** : appelle `ResolveCoplanarFaces` après l'enveloppe.
- **Vérifications** : surface fermée, orientation cohérente, normales vers l'extérieur, convexe et contient tous les points, Euler (S − A + F = 2), F = 2S − 4, sommets extrêmes comparés à une enveloppe 3D de référence en JS, critère de Delaunay 2D entre faces coplanaires voisines. La batterie et la courbe du banc d'essai marchent aussi en 3D.

L'enveloppe est appelée par réflexion (`GeomHull3DCall`) : la scène n'inclut aucun en-tête de `ConvexHull3D` et compile avec ou sans lui. Tant que la fonction n'est pas dans le module, le panneau l'indique et n'affiche que les points.

### Tétraèdres (touche `7`)

*Tétraèdres* appelle `UDelaunay3D::ComputeDelaunay3D` sur le même nuage.

- **Construction** : tétraèdre de départ sur 4 points non coplanaires, puis insertion de chaque point par Bowyer-Watson. Les tétraèdres dont la sphère circonscrite contient le point forment une cavité, remplacée par des tétraèdres qui relient le point au bord de la cavité. Tous les tétraèdres sont gardés, avec leurs voisins par face.
- **Extérieur** : chaque face de l'enveloppe porte un tétraèdre « fantôme » relié à un sommet à l'infini. Un point hors de l'enveloppe est en conflit avec les fantômes des faces qu'il voit (ou dont il est dans le plan et dans le cercle circonscrit), sans super-tétraèdre.
- **Enveloppe** : les faces qui n'appartiennent qu'à un seul tétraèdre.
- **Rendu** : calque *Tétraèdres séparés* (chaque tétraèdre rétréci vers son centre) ou enveloppe extraite, arêtes de tous les tétraèdres.
- **Vérifications** : celles de l'enveloppe 3D sur les faces extraites, plus volume positif, adjacence réciproque, tous les points insérés, sphères circonscrites vides, volume total égal à celui de l'enveloppe de référence, faces d'enveloppe = faces à un seul tétraèdre.

### Rendu

La scène est dessinée en 2D sur le Canvas du HUD (`AGeomHUD`, `FGeomCanvas`) : traits d'épaisseur constante à l'écran avec bords adoucis, régions remplies en dégradé, points en disques, étiquettes qui ne se chevauchent pas. Les tailles suivent l'échelle DPI, comme le panneau. La simulation navigateur (`sim.js`) dessine la même chose avec les mêmes couleurs : on règle l'apparence dans Chrome, puis on la reporte dans `AGeomVisualizer::Paint`.

### Fichiers

| Fichier | Rôle |
|---|---|
| `Source/Maths_T1/GeomUI/GeomTestGameMode.*` | Crée tout, affiche le panneau (`SWebBrowser`) dans un rectangle à gauche |
| `Source/Maths_T1/GeomUI/GeomVisualizer.*` | Garde les points, appelle les algorithmes, dessine les résultats (`Paint`) |
| `Source/Maths_T1/GeomUI/GeomHUD.*` | HUD qui appelle `Paint` à chaque frame |
| `Source/Maths_T1/GeomUI/GeomCanvas.*` | Dessin 2D antialiasé sur le Canvas : traits, pointillés, disques, polygones, texte |
| `Source/Maths_T1/GeomUI/Geom3DViewer.*` | Vue 3D : caméra en orbite, faces (`ProceduralMeshComponent`), arêtes, points, normales, sol, lumières, tétraèdres |
| `Source/Maths_T1/GeomUI/GeomHull3DCall.*` | Appel de `UConvexHull3D` par réflexion, lecture de ses sommets et faces |
| `Source/Maths_T1/GeomUI/GeomTestPawn.*` | Caméra orthographique, X à droite et Y en haut |
| `Source/Maths_T1/GeomUI/GeomTestPlayerController.*` | Souris et clavier dans le niveau |
| `Source/Maths_T1/GeomUI/GeomBridge.*` | Pont JS ↔ C++ (`window.ue.geom`) |
| `Content/UI/Web/` | Le panneau : `index.html`, `style.css`, `app.js`, `reference.js`, `sim.js` |

### Travailler sur la page sans Unreal

Ouvrir `Content/UI/Web/index.html` dans Chrome : `sim.js` remplace le C++ (avec la référence JS) et simule le niveau, avec les outils de développement habituels. `index.html#vide` simule des fonctions pas encore écrites. Les erreurs JavaScript de la page apparaissent dans le journal Unreal (`LogMaths_T1`, préfixe `[Web]`).

### Limites connues

- Les fonctions renvoient seulement leur résultat final : pas de lecture pas à pas dans Unreal.

## Contribuer

- Ne jamais pousser directement sur `main` : une branche par sujet, puis une pull request.
- Messages de commit en français au format [Conventional Commits](https://www.conventionalcommits.org/fr/) : `feat: …`, `fix: …`, `docs: …`, `ci: …`, `chore: …`.
- Les PR sont fusionnées en **squash and merge** ; le titre de la PR devient le message du commit sur `main`, il doit donc respecter le même format.
- La CI (hygiène du dépôt, scan de secrets gitleaks, revue des dépendances) doit passer avant la fusion. Elle ne compile pas le projet Unreal : vérifier que ça compile en local avant d'ouvrir la PR.
