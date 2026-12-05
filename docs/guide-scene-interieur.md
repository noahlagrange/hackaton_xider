# Guide : entrer dans la salle créée

Objectif : après « Créer la salle », ouvrir une **nouvelle scène où l'on est
debout à l'intérieur de la salle**, à taille réelle, avec le quadrillage
25 cm au sol et sur les quatre murs. Sur casque, on est vraiment dans la
pièce ; sur PC, on s'y déplace avec W/A/S/D.

À lire avant si besoin : [le tutoriel guillaume](tutoriel-guillaume.md)
(views, boutons, mesh).

```text
Créer la salle ──► RoomInsideScene (à l'intérieur)
                     ├─ « Vue d'ensemble »          ──► RoomScene
                     └─ « Modifier les dimensions » ──► RoomSetupScene
```

| Étape | Fichier | Quoi |
| --- | --- | --- |
| 1 | `src/room/RoomModel.*` | un modèle « intérieur » : pas de rotation, les 4 murs |
| 2 | `src/AppContext.hpp` | un rappel `onFrame` pour donner la caméra à la scène |
| 3 | `platforms/desktop/main.cpp`, `platforms/android/app/cpp/main.cpp` | les hôtes appellent ce rappel à chaque image |
| 4 | `src/scenes/RoomInsideScene.*` | la nouvelle scène |
| 5 | `src/Application.hpp`, `src/CMakeLists.txt`, `src/scenes/RoomScenes.cpp` | déclarer la scène et y aller après la confirmation |
| 6 | `tests/RoomModelTest.cpp` | tester le modèle intérieur |

Le code de ce guide a été compilé avec les options strictes du projet
(`-Wall -Wextra -Wpedantic -Werror`). En revanche, **le placement dans la
salle reste à vérifier à l'écran** : voir l'[étape 7](#7-compiler-et-vérifier).

---

## Le problème à résoudre (à lire, c'est la partie importante)

1. **L'échelle.** guillaume compte en *unités* : un widget de 300 de large
   fait 300 unités. Pour que la salle soit à taille réelle, on prend
   **1 unité = 1 cm**. Une salle de 4 m fait alors 400 unités, et la caméra se
   trouve naturellement « dans » une pièce de cette taille.
   Notre OBJ est écrit en mètres. On demande donc
   `setFitSize(max(largeur, hauteur) en cm)` : le modèle est agrandi 100 fois.

2. **Le placement automatique.** Après `onEnter()`, guillaume pose chaque
   widget racine **300 unités devant la caméra**. La salle se retrouverait
   alors *devant* nous, et pas autour. Une scène ne peut pas déplacer ses
   widgets dans `onEnter()`, parce que guillaume les replace juste après.
   → **Solution** : on déplace la salle **à l'image suivante**. Il nous faut
   pour ça la position de la caméra, que seul l'hôte connaît (le moteur
   evan). L'hôte la passe donc à la scène par un rappel (`onFrame`), comme il
   le fait déjà pour le texte de statut (`showStatus`).

3. **Ce que fait le rendu d'un mesh** (dans
   `build/_deps/guillaume-src/sources/systems/mesh_render.cpp`). Il centre
   le modèle sur `position + (largeur/2, -hauteur/2)`, puis l'avance vers la
   caméra de « demi-profondeur + 1 ». Pour mettre le centre de la salle
   exactement où on veut, on applique ces deux décalages à l'envers.

---

## 1. Le modèle « intérieur » (`src/room/RoomModel.*`)

Le modèle de l'aperçu est tourné vers le spectateur, et les murs qui le
cacheraient sont retirés. À l'intérieur, on veut **aucune rotation et les
4 murs**. On ajoute une « vue » spéciale, `kInsideView`.

**`src/room/RoomModel.hpp`** : ajouter avant `kTexturePath` :

```cpp
	/// The view of RoomInsideScene: no rotation and all four walls, to
	/// stand inside the room.
	inline constexpr int kInsideView = -1;
```

**`src/room/RoomModel.cpp`**, quatre petits changements :

```cpp
		Vec3 rotate(Vec3 v, int view)
		{
			if (view == kInsideView) {	  // ← ajouté : pas de rotation
				return v;
			}
			const double degree = std::numbers::pi / 180.0;
			// ... (inchangé)
```

```cpp
		/// The view, wrapped into 0 to kViewCount - 1 (kInsideView is
		/// kept).
		int wrapView(int view)
		{
			if (view == kInsideView) {	  // ← ajouté
				return view;
			}
			return ((view % kViewCount) + kViewCount) % kViewCount;
		}
```

Dans `buildObj`, la boucle des murs :

```cpp
			// A wall whose outer side faces the viewer would hide the inside.
			if (view != kInsideView && rotate(wall.outward, view).z > 1e-6) {
				continue;
			}
```

Dans `writeModel`, le nom du fichier, pour que le modèle intérieur ne
remplace pas celui de l'aperçu :

```cpp
		const std::string path = "generated/room_"
			+ std::to_string(room.widthCentimetres) + "x"
			+ std::to_string(room.lengthCentimetres) + "x"
			+ std::to_string(room.heightCentimetres)
			+ (view == kInsideView ? std::string("_inside")
								   : "_v" + std::to_string(wrapView(view)))
			+ ".obj";
```

Pensez à mettre à jour la doc `@param view` de `buildObj` et de `writeModel`
dans le `.hpp` : « 0 to kViewCount - 1 (wrapped), or kInsideView ».

---

## 2. Le rappel `onFrame` (`src/AppContext.hpp`)

En haut du fichier, avec les autres `#include` :

```cpp
#include <utility/graphic/view.hpp>
```

Dans `struct Context`, après `int roomView = 0;` :

```cpp
		/// Set by the active scene when it needs the camera: the host calls
		/// it once per frame, before the guillaume frame, with the engine's
		/// view. Empty when no scene needs it.
		std::function<void(const utility::graphic::ViewF &)> onFrame;
```

> `ViewF` vient de la lib **utility**, et pas d'evan. Le code de `src/` a le
> droit de l'utiliser, parce qu'il doit rester compilable pour le casque
> (règle d'AGENTS.md).

---

## 3. Les hôtes appellent le rappel

### Desktop (`platforms/desktop/main.cpp`)

Le pointeur `evanEngine` existe déjà. Dans la boucle, juste **avant**
`application.routine();` :

```cpp
			app::presentStatus(context);

			// The scene that needs the camera (RoomInsideScene) gets it
			// before the frame is drawn.
			if (context.onFrame) {
				context.onFrame(evanEngine->getView());
			}

			// One guillaume frame: events, layout, render, present.
			application.routine();
```

### Casque (`platforms/android/app/cpp/main.cpp`)

Ici, le moteur est créé directement dans l'application. Il faut d'abord
garder un pointeur dessus, comme sur desktop. Remplacer :

```cpp
		app::Application application(
			resources, std::make_unique<evan::Engine>(resources, platform));
```

par :

```cpp
		auto engine = std::make_unique<evan::Engine>(resources, platform);
		// guillaume owns the engine from the next statement on; the pointer
		// stays valid as long as the application.
		evan::Engine *evanEngine = engine.get();
		app::Application application(resources, std::move(engine));
```

Puis, dans la boucle, ajouter le même bloc `if (context.onFrame) { ... }`
juste avant `application.routine();`.

> Règle du projet : ce que fait un hôte, l'autre le fait aussi. Sinon la
> scène marche sur PC mais pas sur le casque.

---

## 4. La nouvelle scène

Créer deux fichiers. Ils commencent par **l'en-tête de licence MIT**,
recopié d'un autre fichier, comme tous les fichiers source.

### `src/scenes/RoomInsideScene.hpp`

```cpp
#pragma once

#include <memory>

#include <guillaume/scene.hpp>

#include <guillaume/entities/mesh.hpp>
#include <guillaume/entities/view.hpp>

#include <utility/graphic/view.hpp>

namespace app::scenes
{
	/**
	 * @brief Inside the room of context().room, at real scale (1 unit =
	 * 1 cm), with a panel to leave.
	 *
	 * guillaume places the room in front of the camera like any widget; on
	 * the first frame, placeAround() moves it around the camera so the
	 * viewer stands inside, at eye height.
	 */
	class RoomInsideScene: public guillaume::Scene
	{
		public:
		using guillaume::Scene::Scene;

		/**
		 * @brief Build the room and the panel, and ask the host for the
		 * camera.
		 */
		void onEnter(void) override;

		/**
		 * @brief Remove the widgets and stop asking for the camera.
		 */
		void onExit(void) override;

		private:
		/**
		 * @brief Put the room around the camera and the panel in front of
		 * it.
		 * @param view The engine's view (the camera).
		 */
		void placeAround(const utility::graphic::ViewF &view);

		bool _placed = false;	 ///< True once placeAround() has run
		std::shared_ptr<guillaume::entities::Mesh> _room;	 ///< The room
		std::shared_ptr<guillaume::entities::View> _panel;	 ///< Panel
	};

}	 // namespace app::scenes
```

### `src/scenes/RoomInsideScene.cpp`

```cpp
#include "scenes/RoomInsideScene.hpp"

#include <algorithm>

#include <guillaume/theme.hpp>

#include <guillaume/components/bound.hpp>
#include <guillaume/components/transform.hpp>
#include <guillaume/entities/button.hpp>
#include <guillaume/entities/text.hpp>

#include <utility/graphic/pose.hpp>

#include "AppContext.hpp"
#include "scenes/RoomScenes.hpp"

namespace app::scenes
{
	namespace entities	 = guillaume::entities;
	namespace components = guillaume::components;
	namespace theme		 = guillaume::theme;

	using guillaume::SchemeColorRole;
	using utility::graphic::PoseF;
	using utility::graphic::PositionF;
	using Button = entities::Button;
	using Glyph	 = guillaume::components::Glyph;

	namespace
	{
		/// The point `distance` units from `start` in `direction`.
		template<typename Direction>
		PositionF move(const PositionF &start, const Direction &direction,
					   float distance)
		{
			return PositionF(start.x + direction[0] * distance,
							 start.y + direction[1] * distance,
							 start.z + direction[2] * distance);
		}
	}	 // namespace

	void RoomInsideScene::onEnter(void)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		auto &registry					  = getComponentRegistry();
		_placed							  = false;

		// 1. The room. The OBJ is in metres: a fit size equal to the
		// longest of width and height, in centimetres, scales it by 100,
		// so 1 unit = 1 cm, the unit of the widgets.
		entities::Mesh::Builder meshBuilder(registry, getEntityRegistry());
		_room = meshBuilder.makeMesh(
			nullptr, room::writeModel(dimensions, room::kInsideView),
			room::kTexturePath);
		_room->setFitSize(static_cast<float>(std::max(
			dimensions.widthCentimetres, dimensions.heightCentimetres)));

		// 2. A panel: a title and two buttons.
		entities::View::Builder panelBuilder(registry, getEntityRegistry());
		_panel = panelBuilder.makeColorView(
			nullptr, PoseF(),
			guillaume::getActiveColor(SchemeColorRole::Surface), {});
		_panel->setAxis(entities::View::Axis::Vertical)
			.setSpacing(8.0f)
			.setPadding(16.0f)
			.setBorderRadius(16.0f);

		entities::Text::Builder textBuilder(registry, *_panel);
		auto title = textBuilder.makeText(
			_panel,
			"Dans la salle " + room::formatMetres(dimensions.widthCentimetres)
				+ " x " + room::formatMetres(dimensions.lengthCentimetres),
			theme::TypeRole::TitleMedium,
			guillaume::getActiveColor(SchemeColorRole::OnSurface));

		Button::Builder buttonBuilder(registry, *_panel);
		auto overview = buttonBuilder.makeIconButton(
			_panel, "Vue d'ensemble", "view_in_ar", Glyph::Style::Outlined,
			[this]() {
				goToScene<RoomScene>();
			},
			Button::Color::Filled, Button::Shape::Round, Button::Size::Small,
			false);
		auto edit = buttonBuilder.makeIconButton(
			_panel, "Modifier les dimensions", "edit", Glyph::Style::Outlined,
			[this]() {
				goToScene<RoomSetupScene>();
			},
			Button::Color::Outlined, Button::Shape::Round, Button::Size::Small,
			false);
		_panel->setEntities({ title, overview, edit });

		// 3. Ask the host for the camera. guillaume places the room and
		// the panel in front of the camera after onEnter(); the first call
		// comes after that, and moves them.
		context().onFrame = [this](const utility::graphic::ViewF &view) {
			if (!_placed) {
				placeAround(view);
				_placed = true;
			}
		};
	}

	void RoomInsideScene::onExit(void)
	{
		context().onFrame = nullptr;
		getEntityRegistry().clearEntities();
		_room.reset();
		_panel.reset();
	}

	void RoomInsideScene::placeAround(const utility::graphic::ViewF &view)
	{
		const room::Dimensions dimensions = room::clamp(context().room);
		const float width  = static_cast<float>(dimensions.widthCentimetres);
		const float length = static_cast<float>(dimensions.lengthCentimetres);
		const float height = static_cast<float>(dimensions.heightCentimetres);

		const PoseF camera		= view.getPose();
		const auto orientation	= camera.getOrientation();
		const auto forward		= orientation.getForward();
		const auto up			= orientation.getUp();
		const auto right		= orientation.getRight();
		const PositionF eye		= camera.getPosition();

		// Where the viewer stands: centred across, eyes at 1,60 m (lower
		// under a low ceiling), 50 cm in front of the wall behind them.
		const float eyeHeight = std::min(160.0f, height - 20.0f);
		const float behind	  = std::min(50.0f, length / 2.0f);

		// The centre of the room, from the eye.
		PositionF centre = move(eye, up, height / 2.0f - eyeHeight);
		centre			 = move(centre, forward, length / 2.0f - behind);

		// guillaume draws a mesh centred on (pose + width/2, pose - height/2)
		// and pushed toward the viewer by half its depth + 1: undo both.
		PositionF position(centre.x - width / 2.0f, centre.y + height / 2.0f,
						   centre.z);
		position = move(position, forward, length / 2.0f + 1.0f);

		auto &transform =
			getComponentRegistry().getComponent<components::Transform>(
				_room->getIdentifier());
		PoseF pose = transform.getPose();
		pose.setPosition(position);
		pose.setOrientation(orientation);
		transform.setPose(pose);

		// The panel: in front of the viewer, before the far wall, a bit
		// low. Its position is its top-left corner.
		const auto &bound =
			getComponentRegistry().getComponent<components::Bound>(
				_panel->getIdentifier());
		const float distance =
			std::clamp(length - behind - 30.0f, 30.0f, 150.0f);
		PositionF corner = move(eye, forward, distance);
		corner			 = move(corner, right, -bound.getWidth() / 2.0f);
		corner			 = move(corner, up, bound.getHeight() / 2.0f - 40.0f);
		_panel->setPose(PoseF(corner, orientation));
	}

}	 // namespace app::scenes
```

### Comprendre `placeAround`

Schéma vu de dessus, la caméra regarde vers le haut de la page :

```text
            mur du fond (à « longueur - 50 cm » devant vous)
        ┌──────────────────────────────┐
        │                              │
        │        [ panneau ]  ← 1,50 m devant (ou moins si la salle est courte)
        │                              │
        │            centre ×          │
        │                              │
        │              👁  ← vous : au milieu, yeux à 1,60 m
        └──────────────────────────────┘
            mur derrière vous (à 50 cm)
```

- `forward`, `up` et `right` sont les directions « devant », « haut » et
  « droite » **de la caméra**. Parce qu'on les utilise, la salle s'aligne sur
  la direction où l'on regarde.
- `move(p, direction, d)` renvoie le point situé à `d` unités de `p` dans
  cette direction.
- `_placed` garantit qu'on ne place la salle **qu'une fois**. Sinon elle
  suivrait la caméra, et on ne pourrait jamais s'y déplacer.
- Pour régler la vue, changez `160.0f` (hauteur des yeux), `50.0f`
  (distance au mur de derrière) ou `150.0f` (distance du panneau).

---

## 5. Brancher la scène

**`src/CMakeLists.txt`** : ajouter `scenes/RoomInsideScene.cpp` à côté de
`scenes/RoomScenes.cpp`.

**`src/Application.hpp`** : ajouter l'include et la scène dans la liste :

```cpp
#include "scenes/RoomInsideScene.hpp"
// ...
	scenes::RoomSetupScene, scenes::RoomScene, scenes::RoomInsideScene,
	scenes::HomeScene, // ...
```

**`src/scenes/RoomScenes.cpp`** : ajouter `#include
"scenes/RoomInsideScene.hpp"` en haut. Dans le bouton « Créer la salle » de
`RoomSetupScene::onEnter`, remplacer la scène de destination :

```cpp
							 [this]() {
								 context().room		= _dimensions;
								 context().roomView = 0;
								 goToScene<RoomInsideScene>();	  // ← avant : RoomScene
							 }),
```

Optionnel : dans `RoomScene::onEnter`, ajouter dans la liste `actions` un
bouton pour revenir à l'intérieur :

```cpp
				  makeButton(*this, actions, "Entrer dans la salle",
							 "meeting_room", Button::Color::Tonal,
							 [this]() {
								 goToScene<RoomInsideScene>();
							 }),
```

---

## 6. Le test du modèle (`tests/RoomModelTest.cpp`)

Avant le bloc `if (failures == 0)` :

```cpp
	// Inside view: no cut-away, the four walls.
	{
		ModelStats stats;
		buildObj(room, kInsideView, &stats);
		expect(stats.wallsDrawn == 4, "inside: four walls");
		expect(stats.wallCells == 2 * (16 * 10) + 2 * (20 * 10),
			   "inside: two width walls and two length walls");
	}
```

(Vérifié sur un prototype : 4 murs et 720 carreaux pour 4 × 5 × 2,5 m.)

---

## 7. Compiler et vérifier

```sh
./tools/build.sh --test --run
```

Dans l'appli : réglez les dimensions, cliquez « Créer la salle ». Vous
devez vous retrouver **debout dans la pièce**, face au mur du fond, avec le
panneau devant vous.

Contrôles caméra sur PC : W/A/S/D, Q/E, les flèches, et le clic droit
maintenu.

| Ce que vous voyez | Cause probable | Que faire |
| --- | --- | --- |
| La salle est devant vous, comme un objet | `onFrame` n'est jamais appelé | vérifier l'étape 3 (le bloc `if (context.onFrame)` dans la boucle) |
| Vous êtes dans la salle, mais décalé vers un mur | le décalage du rendu n'est pas celui prévu | ajuster `position` dans `placeAround` (par exemple sans le `+ 1.0f`, ou avec un signe différent sur `width / 2`) |
| Un mur est invisible | ancien fichier `generated/room_*_inside.obj` | supprimer `build/bin/generated/` |
| Le panneau est invisible | il est derrière un mur, ou hors de l'écran | baisser `150.0f`, ou retirer `- 40.0f` |
| Les boutons ne réagissent pas | le panneau est trop près | augmenter la distance minimale `30.0f` |

Test rapide sans fenêtre (vérifie seulement que ça ne plante pas) :

```sh
GETTING_STARTED_MAX_FRAMES=120 ./build/bin/getting_started
```

---

## Pour aller plus loin

- **Plafond** : ajouter un `writeSurface` à la hauteur `height`, sur le
  modèle du sol, mais seulement quand `view == kInsideView`.
- **Porte ou fenêtre** : ne pas écrire certaines cellules d'un mur (par
  exemple, sauter les cellules `u` de 100 à 175 cm et `v` de 0 à 200 cm).
- **Meubles** : charger d'autres `.obj` avec `makeMesh`, puis les placer
  dans `placeAround` avec `move(centre, ...)`, comme le panneau.
- **Casque Meta** : la caméra suit la tête, donc on est vraiment dans la
  pièce. C'est l'argument « suivi de chantier » pour le secteur BTP.
