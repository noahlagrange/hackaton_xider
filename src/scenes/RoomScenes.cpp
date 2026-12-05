/*
 Copyright (c) 2026 ETIB Corporation

 Permission is hereby granted, free of charge, to any person obtaining a copy of
 this software and associated documentation files (the "Software"), to deal in
 the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do
 so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include "scenes/RoomScenes.hpp"

#include <cstdlib>
#include <functional>
#include <vector>

#include <guillaume/theme.hpp>

#include <guillaume/entities/button.hpp>

#include <utility/graphic/pose.hpp>

#include "AppContext.hpp"
#include "scenes/HomeScene.hpp"

namespace app::scenes
{
	namespace entities = guillaume::entities;
	namespace theme	   = guillaume::theme;

	using guillaume::SchemeColorRole;
	using utility::graphic::PoseF;
	using Axis	 = guillaume::entities::View::Axis;
	using Button = guillaume::entities::Button;
	using Glyph	 = guillaume::components::Glyph;
	using Entities = std::vector<std::shared_ptr<guillaume::ecs::Entity>>;

	namespace
	{
		constexpr const char *kLabels[] = { "Largeur", "Longueur", "Hauteur" };
		constexpr int room::Dimensions::*kFields[] = {
			&room::Dimensions::widthCentimetres,
			&room::Dimensions::lengthCentimetres,
			&room::Dimensions::heightCentimetres,
		};

		/// The root column of a scene, like HomeScene's.
		std::shared_ptr<entities::View> makePage(guillaume::Scene &scene)
		{
			entities::View::Builder builder(scene.getComponentRegistry(),
											scene.getEntityRegistry());
			auto page = builder.makeColorView(
				nullptr, PoseF(),
				guillaume::getActiveColor(SchemeColorRole::Surface), {});
			page->setAxis(Axis::Vertical)
				.setCrossAxisAlignment(
					entities::View::CrossAxisAlignment::Start)
				.setSpacing(20.0f)
				.setPadding(32.0f)
				.setBorderRadius(28.0f);
			return page;
		}

		std::shared_ptr<entities::View>
			makeNested(guillaume::Scene &scene,
					   const std::shared_ptr<entities::View> &parent,
					   Axis axis, float spacing)
		{
			entities::View::Builder builder(scene.getComponentRegistry(),
											*parent);
			auto view = builder.makeDefaultView(parent, PoseF(), {});
			view->setAxis(axis)
				.setCrossAxisAlignment(
					axis == Axis::Horizontal
						? entities::View::CrossAxisAlignment::Center
						: entities::View::CrossAxisAlignment::Start)
				.setSpacing(spacing);
			return view;
		}

		/// A text. guillaume cannot update a text created empty (its GPU
		/// mesh has no vertices), so always give the real content.
		std::shared_ptr<entities::Text>
			makeText(guillaume::Scene &scene,
					 const std::shared_ptr<entities::View> &parent,
					 const std::string &content, theme::TypeRole role,
					 SchemeColorRole color = SchemeColorRole::OnSurface)
		{
			entities::Text::Builder builder(scene.getComponentRegistry(),
											*parent);
			return builder.makeText(parent, content, role,
									guillaume::getActiveColor(color));
		}

		/// A small round button.
		std::shared_ptr<Button>
			makeButton(guillaume::Scene &scene,
					   const std::shared_ptr<entities::View> &parent,
					   const std::string &label, const std::string &icon,
					   Button::Color color, std::function<void(void)> onClick)
		{
			Button::Builder builder(scene.getComponentRegistry(), *parent);
			if (icon.empty()) {
				return builder.makeButton(parent, label, std::move(onClick),
										  color, Button::Shape::Round,
										  Button::Size::Small, false);
			}
			return builder.makeIconButton(
				parent, label, icon, Glyph::Style::Outlined, std::move(onClick),
				color, Button::Shape::Round, Button::Size::Small, false);
		}

		/// "Vue 2 / 4".
		std::string viewText(int view)
		{
			return "Vue " + std::to_string(view + 1) + " / "
				+ std::to_string(room::kViewCount);
		}
	}	 // namespace

	// --- RoomSetupScene ---------------------------------------------------

	void RoomSetupScene::onEnter(void)
	{
		_dimensions = context().room;
		_page		= makePage(*this);

		auto title	  = makeText(*this, _page, "Créer une salle",
								 theme::TypeRole::HeadlineMedium);
		auto subtitle = makeText(
			*this, _page,
			"Choisissez la largeur, la longueur et la hauteur (pas de 25 cm), "
			"puis confirmez.",
			theme::TypeRole::BodyLarge, SchemeColorRole::OnSurfaceVariant);

		// Form on the left, preview on the right.
		auto body = makeNested(*this, _page, Axis::Horizontal, 40.0f);
		auto form = makeNested(*this, body, Axis::Vertical, 16.0f);

		Entities formRows;
		for (std::size_t index = 0; index < _values.size(); ++index) {
			formRows.push_back(makeDimensionRow(form, index));
		}
		_summary = makeText(*this, form, room::describe(_dimensions),
							theme::TypeRole::BodyMedium,
							SchemeColorRole::OnSurfaceVariant);
		formRows.push_back(_summary);

		auto actions = makeNested(*this, form, Axis::Horizontal, 12.0f);
		actions->setEntities(
			{ makeButton(*this, actions, "Créer la salle", "check",
						 Button::Color::Filled,
						 [this]() {
							 context().room		= _dimensions;
							 context().roomView = 0;
							 goToScene<RoomScene>();
						 }),
			  makeButton(*this, actions, "Exemple getting-started", "widgets",
						 Button::Color::Outlined, [this]() {
							 goToScene<HomeScene>();
						 }) });
		formRows.push_back(actions);
		form->setEntities(formRows);

		auto preview = makeNested(*this, body, Axis::Vertical, 12.0f);
		entities::Mesh::Builder meshBuilder(getComponentRegistry(), *preview);
		_preview = meshBuilder.makeMesh(
			preview, room::writeModel(_dimensions, 0), room::kTexturePath);
		_preview->setFitSize(320.0f);
		preview->setEntities({ makeText(*this, preview, "Prévisualisation",
										theme::TypeRole::TitleMedium),
							   _preview });

		body->setEntities({ form, preview });
		_page->setEntities({ title, subtitle, body });
	}

	void RoomSetupScene::onExit(void)
	{
		getEntityRegistry().clearEntities();
		_values = {};
		_summary.reset();
		_preview.reset();
		_page.reset();
	}

	std::shared_ptr<entities::View> RoomSetupScene::makeDimensionRow(
		const std::shared_ptr<entities::View> &parent, std::size_t index)
	{
		auto row = makeNested(*this, parent, Axis::Horizontal, 8.0f);
		_values[index] =
			makeText(*this, row, room::formatMetres(_dimensions.*kFields[index]),
					 theme::TypeRole::TitleMedium);

		const auto step = [&](const char *label, int delta) {
			return makeButton(*this, row, label, "",
							  std::abs(delta) == 100 ? Button::Color::Outlined
													 : Button::Color::Tonal,
							  [this, index, delta]() {
								  _dimensions.*kFields[index] += delta;
								  _dimensions = room::clamp(_dimensions);
								  refresh();
							  });
		};

		row->setEntities({ makeText(*this, row, kLabels[index],
									theme::TypeRole::TitleMedium),
						   step("-1 m", -100), step("-25 cm", -25),
						   _values[index], step("+25 cm", 25),
						   step("+1 m", 100) });
		return row;
	}

	void RoomSetupScene::refresh(void)
	{
		for (std::size_t index = 0; index < _values.size(); ++index) {
			_values[index]->setContent(
				room::formatMetres(_dimensions.*kFields[index]));
		}

		const std::string path = room::writeModel(_dimensions, 0);
		if (path.empty()) {
			_summary->setContent("Impossible d'écrire le modèle 3D");
			return;
		}
		_summary->setContent(room::describe(_dimensions));
		_preview->setMeshPath(path);
	}

	// --- RoomScene --------------------------------------------------------

	void RoomScene::onEnter(void)
	{
		const room::Dimensions &dimensions = context().room;
		_page						 = makePage(*this);

		auto title = makeText(
			*this, _page,
			"Salle " + room::formatMetres(dimensions.widthCentimetres) + " x "
				+ room::formatMetres(dimensions.lengthCentimetres) + " x "
				+ room::formatMetres(dimensions.heightCentimetres),
			theme::TypeRole::HeadlineMedium);
		auto details = makeText(*this, _page, room::describe(dimensions),
								theme::TypeRole::BodyLarge,
								SchemeColorRole::OnSurfaceVariant);

		entities::Mesh::Builder meshBuilder(getComponentRegistry(), *_page);
		_model = meshBuilder.makeMesh(
			_page, room::writeModel(dimensions, context().roomView),
			room::kTexturePath);
		_model->setFitSize(520.0f);

		auto actions = makeNested(*this, _page, Axis::Horizontal, 12.0f);
		_viewLabel	 = makeText(*this, actions, viewText(context().roomView),
								theme::TypeRole::LabelLarge,
								SchemeColorRole::OnSurfaceVariant);
		actions->setEntities(
			{ makeButton(*this, actions, "Tourner la vue", "rotate_right",
						 Button::Color::Filled,
						 [this]() {
							 context().roomView = (context().roomView + 1)
								 % room::kViewCount;
							 showModel();
						 }),
			  makeButton(*this, actions, "Modifier les dimensions", "edit",
						 Button::Color::Outlined,
						 [this]() {
							 goToScene<RoomSetupScene>();
						 }),
			  _viewLabel });

		auto hint = makeText(
			*this, _page,
			"Caméra : W/A/S/D, Q/E, flèches et clic droit maintenu pour se "
			"déplacer.",
			theme::TypeRole::BodySmall, SchemeColorRole::OnSurfaceVariant);

		_page->setEntities({ title, details, _model, actions, hint });
	}

	void RoomScene::onExit(void)
	{
		getEntityRegistry().clearEntities();
		_viewLabel.reset();
		_model.reset();
		_page.reset();
	}

	void RoomScene::showModel(void)
	{
		const std::string path =
			room::writeModel(context().room, context().roomView);
		if (path.empty()) {
			_viewLabel->setContent("Impossible d'écrire le modèle 3D");
			return;
		}
		_model->setMeshPath(path);
		_viewLabel->setContent(viewText(context().roomView));
	}

}	 // namespace app::scenes
