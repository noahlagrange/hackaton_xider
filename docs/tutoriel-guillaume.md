# Tutoriel : faire un écran avec guillaume (sans connaître le C++)

Ce tutoriel montre comment construire un écran de l'application : placer des
**views** (lignes et colonnes), ajouter des **textes**, des **boutons** et un
**mesh** (un modèle 3D). Il suffit de recopier les exemples et de changer
les valeurs.

À la fin, vous aurez cet écran :

```text
┌──────────────────────────────────────────────┐
│ Ma première scène                            │  ← titre
│ ┌──────────────────┐  ┌───────────────────┐  │
│ │ Compteur : 0     │  │                   │  │
│ │ [ +1 ] [ Reset ] │  │   (théière 3D)    │  │  ← une ligne : colonne
│ │ [ Retour ]       │  │                   │  │    de gauche + mesh
│ └──────────────────┘  └───────────────────┘  │
└──────────────────────────────────────────────┘
```

Le code complet est à la [fin du tutoriel](#le-code-complet).

---

## 1. Le minimum de C++ à connaître

Vous n'avez besoin que de ces quelques notions pour lire le code des scènes.

| Vous voyez… | Ça veut dire… |
| --- | --- |
| `auto titre = ...;` | Crée une variable `titre`. `auto` laisse le compilateur trouver son type tout seul. |
| `titre->setContent("x");` | Appelle une fonction de l'objet `titre`. On utilise `->` parce que `titre` est un pointeur (voir ci-dessous). |
| `std::shared_ptr<Text>` | Un pointeur partagé vers un `Text` : le widget reste en mémoire tant que quelqu'un le garde. Tous les builders renvoient des `shared_ptr`. |
| `_page`, `_compteur` | Par convention, le `_` indique une variable membre de la scène : elle vit aussi longtemps que la scène. On s'en sert pour modifier un widget plus tard. |
| `[this]() { ... }` | Une **lambda** : un morceau de code donné à un bouton, qui s'exécute au clic. `[this]` permet d'utiliser la scène (`_compteur`, `goToScene`…) à l'intérieur. |
| `{ a, b, c }` | Une liste. On l'utilise pour donner les enfants d'une view. |
| `entities::View::Axis::Vertical` | Une valeur rangée dans des « boîtes » (namespaces et classes), séparées par `::`. |
| `20.0f` | Un nombre à virgule (`float`). Mettez toujours le `.0f` pour les tailles. |
| `;` | Termine chaque instruction. Si vous l'oubliez, la compilation échoue. |
| `// texte` | Un commentaire, ignoré par le compilateur. |

**Un fichier `.hpp`** (header) *déclare* ce qui existe : la scène et ses
variables. **Un fichier `.cpp`** contient le code qui crée les widgets.

---

## 2. Comment fonctionne une scène

Une **scène** est un écran. guillaume appelle deux fonctions de la scène :

- `onEnter()` quand on arrive sur l'écran : c'est là qu'on **crée les
  widgets** ;
- `onExit()` quand on le quitte : on **efface tout**.

Chaque widget se crée avec un **Builder** et se place sous un **parent**. Le
parent de tous les widgets est une view « page ». Ensuite, on dit à chaque
view **dans quel ordre** afficher ses enfants avec `setEntities({ ... })`.

> **La règle à retenir :** créer un widget ne suffit pas pour qu'il
> s'affiche. Il faut le mettre dans le `setEntities` de sa view parente.

---

## 3. Les views : placer les éléments

Une **view** est une boîte qui range ses enfants :

- `Axis::Vertical` : en **colonne** (de haut en bas) ;
- `Axis::Horizontal` : en **ligne** (de gauche à droite).

On imbrique des lignes dans des colonnes, et inversement, pour faire n'importe
quelle mise en page.

### La page (la view racine)

```cpp
entities::View::Builder pageBuilder(getComponentRegistry(), getEntityRegistry());
_page = pageBuilder.makeColorView(
    nullptr,                                              // pas de parent : c'est la racine
    PoseF(),                                              // position par défaut (devant la caméra)
    guillaume::getActiveColor(SchemeColorRole::Surface),  // couleur de fond du thème
    {});                                                  // enfants : ajoutés plus tard
_page->setAxis(entities::View::Axis::Vertical)            // une colonne
    .setSpacing(20.0f)                                    // 20 px entre les enfants
    .setPadding(32.0f)                                    // 32 px de marge intérieure
    .setBorderRadius(28.0f);                              // coins arrondis
```

Les `set...` s'enchaînent avec des points : chacun renvoie la view.

### Une view à l'intérieur d'une autre

Pour une view qui n'est pas la racine, le builder reçoit le **parent**
(`*_page`) et `makeDefaultView` crée une view sans fond :

```cpp
entities::View::Builder rowBuilder(getComponentRegistry(), *_page);
auto ligne = rowBuilder.makeDefaultView(_page, PoseF(), {});
ligne->setAxis(entities::View::Axis::Horizontal)
    .setSpacing(40.0f);
```

### Les réglages d'une view

| Fonction | Effet | Valeurs |
| --- | --- | --- |
| `setAxis(...)` | ligne ou colonne | `Axis::Horizontal`, `Axis::Vertical` |
| `setSpacing(x)` | espace entre les enfants | en px, ex. `12.0f` |
| `setPadding(x)` | marge intérieure | en px |
| `setMainAxisAlignment(...)` | position **dans le sens** de la view | `Start`, `Center`, `End`, `SpaceBetween` |
| `setCrossAxisAlignment(...)` | position **en travers** de la view | `Start`, `Center`, `End` |
| `setFixedWidth(x)` / `setFixedHeight(x)` | impose une taille | en px |
| `setBorderRadius(x)` | arrondi des coins (view avec couleur) | en px |
| `setEntities({ a, b, c })` | **les enfants, dans l'ordre d'affichage** | une liste de widgets |

Pour les alignements, on écrit le nom complet, par exemple
`entities::View::CrossAxisAlignment::Center`. Dans une **ligne**, « en
travers » veut dire verticalement. Mettez `Center` pour aligner les boutons
et les textes sur leur milieu.

---

## 4. Les textes

```cpp
entities::Text::Builder textBuilder(getComponentRegistry(), *_page);
auto titre = textBuilder.makeText(
    _page,                                                  // parent
    "Ma première scène",                                    // contenu
    theme::TypeRole::HeadlineMedium,                        // style (taille)
    guillaume::getActiveColor(SchemeColorRole::OnSurface)); // couleur
```

Pour changer le texte plus tard : `titre->setContent("Nouveau texte");`.

Styles fréquents, du plus gros au plus petit : `HeadlineMedium`,
`TitleMedium`, `BodyLarge`, `BodyMedium`, `LabelLarge`, `BodySmall`.

> ⚠️ **Piège :** ne créez jamais un texte vide (`""`) en comptant le remplir
> plus tard. guillaume n'arrive pas à le mettre à jour ensuite. Donnez tout
> de suite le vrai contenu, par exemple `"Compteur : 0"`.

---

## 5. Les boutons

```cpp
using Button = guillaume::entities::Button;

Button::Builder buttonBuilder(getComponentRegistry(), *ligne);
auto plusUn = buttonBuilder.makeButton(
    ligne,                         // parent
    "+1",                          // texte du bouton
    [this]() {                     // ce qui se passe au clic
        ++_clics;
        _compteur->setContent("Compteur : " + std::to_string(_clics));
    },
    Button::Color::Filled,         // style
    Button::Shape::Round,          // forme
    Button::Size::Small,           // taille
    false);                        // toujours false ici
```

### Un bouton avec une icône

```cpp
auto retour = buttonBuilder.makeIconButton(
    ligne, "Retour",
    "arrow_back",                                  // nom de l'icône
    guillaume::components::Glyph::Style::Outlined, // style de l'icône
    [this]() { goToScene<HomeScene>(); },           // change d'écran
    Button::Color::Outlined, Button::Shape::Round, Button::Size::Small, false);
```

Les noms d'icônes sont ceux de [Material Symbols](https://fonts.google.com/icons),
par exemple `home`, `check`, `edit`, `delete`, `add`, `rotate_right` ou
`arrow_back`.

| Option | Valeurs |
| --- | --- |
| `Button::Color` | `Filled` (plein, action principale), `Tonal`, `Outlined` (contour), `Elevated`, `Text` |
| `Button::Shape` | `Round`, `Square` |
| `Button::Size` | `ExtraSmall`, `Small`, `Medium`, `Large`, `ExtraLarge` |

Autres réglages : `plusUn->setDisabled(true);` grise le bouton, et
`plusUn->setMinWidth(120.0f);` impose une largeur minimale.

> Dans la lambda, `goToScene<AutreScene>()` change d'écran. La scène
> d'arrivée doit être déclarée dans `src/Application.hpp` (voir l'étape 8).

---

## 6. Le mesh (modèle 3D)

```cpp
entities::Mesh::Builder meshBuilder(getComponentRegistry(), *ligne);
_modele = meshBuilder.makeMesh(
    ligne,                    // parent
    "models/teapot.obj",      // le modèle, relatif au dossier assets/
    "");                      // texture : "" pour aucune
_modele->setFitSize(250.0f);  // le modèle tient dans 250 px
```

- **Formats** : fichiers `.obj`. `models/teapot.obj` est fourni par la lib
  evan. Rangez vos propres modèles dans `assets/models/` (créez le dossier) :
  le contenu de `assets/` est copié à côté de l'exécutable à chaque build.
- **Texture** : une image de `assets/textures/`, par exemple
  `"textures/room_grid.png"`.
- **`setFitSize(x)`** : agrandit ou réduit le modèle pour que sa plus grande
  dimension fasse `x` px. Sans cet appel, le modèle garde sa taille d'origine,
  souvent minuscule ou énorme.
- **Changer de modèle** : `_modele->setMeshPath("models/autre.obj");`.

> guillaume garde en mémoire chaque modèle chargé, **par nom de fichier**. Si
> vous réécrivez un `.obj` sous le même nom, l'ancien modèle reste affiché.
> Donnez un nouveau nom à chaque version, comme le fait `src/room/RoomModel.cpp`.

---

## 7. Assembler l'écran

On crée d'abord les widgets, puis on remplit les views **de l'intérieur vers
l'extérieur** :

```cpp
boutons->setEntities({ plusUn, reset });          // la ligne de boutons
gauche->setEntities({ _compteur, boutons, retour }); // la colonne de gauche
ligne->setEntities({ gauche, _modele });          // la ligne : colonne + mesh
_page->setEntities({ titre, ligne });             // la page
```

L'arbre obtenu :

```text
_page (colonne)
├── titre
└── ligne (ligne)
    ├── gauche (colonne)
    │   ├── _compteur
    │   ├── boutons (ligne)
    │   │   ├── plusUn
    │   │   └── reset
    │   └── retour
    └── _modele (mesh)
```

> Le builder d'un widget reçoit **son parent direct** : `*gauche` pour un
> widget rangé dans `gauche`, `*boutons` pour un widget rangé dans `boutons`,
> et ainsi de suite.

---

## 8. Ajouter la scène à l'application

Trois fichiers à toucher :

1. **Créer** `src/scenes/DemoScene.hpp` et `src/scenes/DemoScene.cpp` (le
   code ci-dessous), avec l'en-tête de licence MIT en haut, comme les autres
   fichiers.
2. **`src/CMakeLists.txt`** : ajouter `scenes/DemoScene.cpp` à côté de
   `scenes/RoomScenes.cpp`.
3. **`src/Application.hpp`** : ajouter `#include "scenes/DemoScene.hpp"` et
   `scenes::DemoScene` dans la liste des scènes. **La première scène de la
   liste est celle qui s'ouvre au démarrage.**

Pour y aller depuis un autre écran, ajoutez un bouton avec
`[this]() { goToScene<DemoScene>(); }`, sans oublier
`#include "scenes/DemoScene.hpp"` en haut du `.cpp`.

Pour compiler et tester :

```sh
./tools/build.sh --run                         # compile et ouvre la fenêtre
GETTING_STARTED_MAX_FRAMES=120 ./build/bin/getting_started   # test rapide
```

---

## Le code complet

### `src/scenes/DemoScene.hpp`

```cpp
#pragma once

#include <memory>

#include <guillaume/scene.hpp>

#include <guillaume/entities/mesh.hpp>
#include <guillaume/entities/text.hpp>
#include <guillaume/entities/view.hpp>

namespace app::scenes
{
	/**
	 * @brief Exemple : un compteur, des boutons et un modèle 3D.
	 */
	class DemoScene: public guillaume::Scene
	{
		public:
		using guillaume::Scene::Scene;

		/// Crée les widgets.
		void onEnter(void) override;

		/// Efface les widgets.
		void onExit(void) override;

		private:
		int _clics = 0;	   ///< Nombre de clics sur +1
		std::shared_ptr<guillaume::entities::View> _page;	   ///< La page
		std::shared_ptr<guillaume::entities::Text> _compteur;	///< "Compteur : N"
		std::shared_ptr<guillaume::entities::Mesh> _modele;	///< Le modèle 3D
	};
}	 // namespace app::scenes
```

### `src/scenes/DemoScene.cpp`

```cpp
#include "scenes/DemoScene.hpp"

#include <string>

#include <guillaume/theme.hpp>

#include <guillaume/entities/button.hpp>

#include <utility/graphic/pose.hpp>

#include "scenes/HomeScene.hpp"

namespace app::scenes
{
	// Des raccourcis, pour écrire moins.
	namespace entities = guillaume::entities;
	namespace theme	   = guillaume::theme;
	using guillaume::SchemeColorRole;
	using utility::graphic::PoseF;
	using Axis	 = entities::View::Axis;
	using Button = entities::Button;
	using Glyph	 = guillaume::components::Glyph;

	void DemoScene::onEnter(void)
	{
		auto &registry = getComponentRegistry();
		const auto texteCouleur =
			guillaume::getActiveColor(SchemeColorRole::OnSurface);

		// --- La page : une colonne avec un fond ---------------------------
		entities::View::Builder pageBuilder(registry, getEntityRegistry());
		_page = pageBuilder.makeColorView(
			nullptr, PoseF(),
			guillaume::getActiveColor(SchemeColorRole::Surface), {});
		_page->setAxis(Axis::Vertical)
			.setSpacing(20.0f)
			.setPadding(32.0f)
			.setBorderRadius(28.0f);

		// --- Le titre -----------------------------------------------------
		entities::Text::Builder titreBuilder(registry, *_page);
		auto titre = titreBuilder.makeText(_page, "Ma première scène",
										   theme::TypeRole::HeadlineMedium,
										   texteCouleur);

		// --- Une ligne : colonne de gauche + modèle 3D --------------------
		entities::View::Builder ligneBuilder(registry, *_page);
		auto ligne = ligneBuilder.makeDefaultView(_page, PoseF(), {});
		ligne->setAxis(Axis::Horizontal)
			.setCrossAxisAlignment(entities::View::CrossAxisAlignment::Center)
			.setSpacing(40.0f);

		// --- La colonne de gauche -----------------------------------------
		entities::View::Builder gaucheBuilder(registry, *ligne);
		auto gauche = gaucheBuilder.makeDefaultView(ligne, PoseF(), {});
		gauche->setAxis(Axis::Vertical).setSpacing(12.0f);

		entities::Text::Builder compteurBuilder(registry, *gauche);
		_compteur = compteurBuilder.makeText(gauche, "Compteur : 0",
											 theme::TypeRole::TitleMedium,
											 texteCouleur);

		// Une ligne de deux boutons.
		entities::View::Builder boutonsBuilder(registry, *gauche);
		auto boutons = boutonsBuilder.makeDefaultView(gauche, PoseF(), {});
		boutons->setAxis(Axis::Horizontal).setSpacing(8.0f);

		Button::Builder buttonBuilder(registry, *boutons);
		auto plusUn = buttonBuilder.makeButton(
			boutons, "+1",
			[this]() {
				++_clics;
				_compteur->setContent("Compteur : " + std::to_string(_clics));
			},
			Button::Color::Filled, Button::Shape::Round, Button::Size::Small,
			false);
		auto reset = buttonBuilder.makeButton(
			boutons, "Reset",
			[this]() {
				_clics = 0;
				_compteur->setContent("Compteur : 0");
			},
			Button::Color::Tonal, Button::Shape::Round, Button::Size::Small,
			false);
		boutons->setEntities({ plusUn, reset });

		// Un bouton avec icône qui change d'écran.
		Button::Builder retourBuilder(registry, *gauche);
		auto retour = retourBuilder.makeIconButton(
			gauche, "Retour", "arrow_back", Glyph::Style::Outlined,
			[this]() {
				goToScene<HomeScene>();
			},
			Button::Color::Outlined, Button::Shape::Round, Button::Size::Small,
			false);

		gauche->setEntities({ _compteur, boutons, retour });

		// --- Le modèle 3D -------------------------------------------------
		entities::Mesh::Builder meshBuilder(registry, *ligne);
		_modele = meshBuilder.makeMesh(ligne, "models/teapot.obj", "");
		_modele->setFitSize(250.0f);

		// --- Assemblage ---------------------------------------------------
		ligne->setEntities({ gauche, _modele });
		_page->setEntities({ titre, ligne });
	}

	void DemoScene::onExit(void)
	{
		getEntityRegistry().clearEntities();	// efface tous les widgets
		_compteur.reset();						// oublie les pointeurs gardés
		_modele.reset();
		_page.reset();
	}
}	 // namespace app::scenes
```

---

## Erreurs fréquentes

| Symptôme | Cause probable |
| --- | --- |
| Un widget n'apparaît pas | Il manque dans le `setEntities({ ... })` de sa view parente. |
| Un texte ne change pas | Il a été créé vide (`""`) : donnez-lui un vrai contenu dès le départ. |
| `goToScene<X>` ne compile pas | `X` n'est pas dans la liste de `src/Application.hpp`, ou il manque son `#include`. |
| `undefined reference to DemoScene::onEnter` | Le `.cpp` n'est pas ajouté dans `src/CMakeLists.txt`. |
| Le modèle 3D est invisible ou énorme | Il manque `setFitSize(...)`, ou le chemin du `.obj` est faux (il est relatif à `assets/`). |
| Le modèle ne se met pas à jour | Même nom de fichier qu'avant : guillaume garde l'ancien en mémoire. |
| `expected ';'` | Il manque un `;` à la fin de la ligne précédente. |
| Plein d'erreurs incompréhensibles | Lisez **seulement la première** : les suivantes en découlent souvent. |

## Pour aller plus loin

- La **galerie** montre tous les widgets (listes, cartes, cases à cocher,
  champs texte…) : `GETTING_STARTED_PAGE=1 ./build/bin/getting_started`
  (pages 1 à 11). Le code de chaque page est dans `src/scenes/gallery/`.
- Un exemple réel complet : `src/scenes/RoomScenes.cpp` (formulaire,
  aperçu 3D, changement d'écran).
- La doc de la lib : [docs/guillaume.md](guillaume.md).
