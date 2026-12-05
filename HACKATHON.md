# Hackathon XIDER — repo de travail

Ce dépôt part de [getting-started](https://github.com/etib-corp/getting-started)
(commit `5937238`), l'application de démarrage officielle qui relie les
bibliothèques XIDER. Le sujet complet est dans
[docs/hackathon/hackathon-xider.pdf](docs/hackathon/hackathon-xider.pdf).

## Le sujet en bref

Construire une application XR avec le toolkit XIDER, pour **un secteur** :

| Secteur | Solution attendue | Métiers | Problématique |
| --- | --- | --- | --- |
| BTP | suivi virtuel de chantier | maçon, conducteur de travaux, architecte | prévenir les mauvaises constructions, suivre l'avancement |
| Santé | copilote immersif | médecin, infirmier, secrétaire médical | fiabiliser les opérations, simplifier l'information |
| Formation | appli immersive pour métiers manuels | formateur, ingénieur pédagogique | fiabiliser l'apprentissage des métiers manuels |
| Commerce | supermarchés interactifs | vendeur, responsable de magasin | améliorer la gestion des rayons |
| Industrie | virtualisation des machines et composants | technicien de maintenance, opérateur | faciliter conception et maintenance |
| Tourisme | parcours avec point de vue immersif | guide, agent d'accueil | améliorer les parcours touristiques |

**Règlement**

1. **Stack** : libs XIDER obligatoires ; C/C++ et Python ; libs externes
   autorisées ; repo open-source.
2. **Équipes** : 2-3 personnes, bonus inter-promos.
3. **IA** : autorisée, mais **il faut savoir expliquer le code**.
4. **Bonus** : +1 par issue *pertinente* sur un repo XIDER ; +1 si toute
   l'équipe poste sur LinkedIn.

**Planning** : vendredi 18h30 lancement → dimanche 18h30 clôture.

## Les bibliothèques

| Lib | Rôle | Doc |
| --- | --- | --- |
| evan | rendu Vulkan (fenêtre GLFW sur desktop, OpenXR sur casque Meta) | [docs/evan.md](docs/evan.md) |
| guillaume | UI : scènes, widgets, layout, événements, thème, stockage | [docs/guillaume.md](docs/guillaume.md) |
| maïs | Python embarqué : hooks `configure/on_start/on_update/on_shutdown` | [docs/mais.md](docs/mais.md) |
| utility | utilitaires communs à evan et guillaume | — |

Seul l'hôte (`platforms/desktop/main.cpp`, `platforms/android/app/cpp/main.cpp`)
connaît les trois libs. Vue d'ensemble : [docs/README.md](docs/README.md).

## Mise en place (Ubuntu / WSL2)

**Vulkan** : SDK LunarG (méthode du README getting-started), version archive,
sans sudo, extraite dans `~/vulkan/<version>`. `tools/build.sh` la charge
tout seul ; dans un autre shell : `source ~/vulkan/1.4.363.1/setup-env.sh`.

**Python** : `sudo apt install python3-dev` (fichiers `Python.h`).

```sh
./tools/setup_hackathon.sh          # apt (sudo) + clang-format + hook git
cmake --preset default              # télécharge les libs aux révisions figées
cmake --build --preset default --parallel 8
ctest --preset default
cmake --build --preset default --target run
```

Ou, en une commande, depuis n'importe quel dossier :

```sh
./tools/build.sh                    # debug
./tools/build.sh release            # optimisé
./tools/build.sh --test --run       # build + tests + lancement
./tools/build.sh --clean            # repart de zéro
```

Sans écran (ou pour vérifier vite) :
`GETTING_STARTED_MAX_FRAMES=120 ./build/bin/getting_started`.

Les libs sont **téléchargées** dans `build/_deps/` à la révision figée dans
[cmake/Dependencies.cmake](cmake/Dependencies.cmake). On n'utilise pas le
preset `siblings` : il compilerait contre les dossiers voisins
(`../evan`, `../guillaume`, `../mais`), qui ne doivent pas être touchés.

## Outil « Créer une salle » (scène de démarrage)

1. `RoomSetupScene` : largeur, longueur, hauteur par pas de 25 cm ou 1 m,
   prévisualisation 3D mise à jour à chaque clic.
2. « Créer la salle » → `RoomInsideScene` : on est dans la salle (taille
   réelle) et on range des blocs (25 cm à 1 m) posés sur le quadrillage et
   empilables, des meubles, des cloisons et des colonnes (du sol au
   plafond). La 2ᵉ ligne d'icônes pose des portes, fenêtres et étagères sur
   les murs (flèches : le long du mur et en hauteur ; ⇄ : mur suivant).
   Clavier (desktop, AZERTY) : Z/Q/S/D marcher, A/E tourner, Espace/Maj
   monter/descendre, clic droit maintenu pour regarder, I ramène le panneau
   devant la vue.
3. `RoomScene` : vue d'ensemble avec les blocs, « Tourner la vue » (4 vues).

| Fichier | Rôle |
| --- | --- |
| `src/room/RoomModel.*` | génère l'OBJ (sol + murs découpés en carreaux de 25 cm) dans `build/bin/generated/` |
| `src/room/Blocks.*` | objets (cube, chaise, canapé, pot de fleur, cloison, colonne) : placement sur le quadrillage, rotation, empilement, volume |
| `src/room/WallItems.*` | portes, fenêtres, étagères sur les murs : position, chevauchement |
| `src/room/Layout.hpp` | tout ce qui est posé (objets, éléments muraux, curseurs, couleur) → modèle 3D |
| `src/scenes/RoomScenes.*` | formulaire et vue d'ensemble |
| `src/scenes/RoomInsideScene.*` | dans la salle : panneau pour poser et empiler des blocs |
| `platforms/desktop/RoomCameraEngine.*` | caméra de la salle (touches ci-dessus), côté hôte desktop |
| `src/scenes/RoomWidgets.*` | fonctions communes pour créer page, ligne, texte, bouton |
| `assets/textures/room_grid.png` | texture du quadrillage, générée par `tools/make_room_grid_texture.py` |
| `tests/RoomModelTest.cpp` | test `room.model` (sans fenêtre) |

L'ancienne démo reste accessible par le bouton « Exemple getting-started ».

## Où coder

| Pour… | Fichier |
| --- | --- |
| l'écran d'accueil | `src/scenes/HomeScene.cpp` |
| ajouter une scène | `src/scenes/` + `src/Application.hpp` + `src/CMakeLists.txt` |
| la logique Python | `scripts/app.py` (rebuild = simple copie, pas de recompilation) |
| exposer une valeur à Python | `src/scripting/Services.hpp` + `Scripting.cpp` + test |
| modèles 3D / images | `assets/` (chargés par chemin relatif) |
| renommer l'app | `APP_NAME` dans `CMakeLists.txt` |

Débutant en C++ ? Commencer par le
[tutoriel guillaume](docs/tutoriel-guillaume.md) (views, boutons, mesh).
Pour la scène « dans la salle » : [docs/guide-scene-interieur.md](docs/guide-scene-interieur.md).

Exemples de widgets : `GETTING_STARTED_PAGE=1..11 ./build/bin/getting_started`
(galerie dans `src/scenes/gallery/`).

Règles à respecter : voir [AGENTS.md](AGENTS.md) (pas de moteur ni de widget
exposé à Python, hooks non bloquants, code partagé compilable pour Android…).

## Bugs dans les libs = points bonus

Un problème qui vient d'evan / guillaume / maïs / utility se signale **sur le
repo de la lib** (`etib-corp/<lib>`), pas en patchant ici. Voir la section
*Reporting problems* d'[AGENTS.md](AGENTS.md).
